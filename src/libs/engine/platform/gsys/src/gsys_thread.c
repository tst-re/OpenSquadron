/**
 * @file gsys_thread.c
 * @brief GSYS Thread Manager: threads of Windows with a queue of messages each.
 *
 * Every thread has a ring of message pointers and two named semaphores: "SA%08x" is the lock of the queue, "SM%08x"
 * counts the messages in it.
 *
 * Locks. The list of threads has a lock of its own. Every call that uses a thread takes it, and holds it until it is
 * done with the thread, so a thread is not freed in the middle of a call. The lock of a queue is taken under it. No
 * call waits for a message, for room in a queue or for the end of a thread while it holds one of them.
 *
 * Count. A message is in the queue before "SM%08x" is raised, and "SM%08x" is lowered before a message is taken. So the
 * thread that lowered it finds a message.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/thread.h"
#include "internal/gsys_thread_internal.h"

/** Pause of a sender between two tries to put a message into a full queue (ms). */
#define GSYS_THREAD_RETRY_SLEEP_MS 1

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/** Protects the list of threads, the counters below and, with the lock of each queue, the queues. */
static CRITICAL_SECTION gsys_ThreadCriticalSection_6DFBB0;

/** Number of the last thread created. */
static int gsys_NextThreadId_6DFBA4;

/** Number of the next message. */
static int16_t gsys_MessageSequence_6DFBA0;

/** First thread of the list. */
static struct gsys_thread *gsys_Threads_6DFBA8;

/** 1 while the manager is live. */
static char gsys_ThreadManagerInitialized_6DFBC8;

/** What became of a message that was to go into a queue. */
enum gsys_thread_put_result
{
    GSYS_THREAD_PUT_OK,       /**< It is in the queue. */
    GSYS_THREAD_PUT_FULL,     /**< The queue has no room for it. */
    GSYS_THREAD_PUT_NO_SIGNAL /**< The semaphore could not be raised. The message is not in the queue. */
};

/* ------------------------------------------------------------------ */
/*  Private helpers. The caller holds the lock of the list.           */
/* ------------------------------------------------------------------ */

static struct gsys_thread *gsys_FindThreadByIndex(int threadIndex)
{
    for (struct gsys_thread *thread = gsys_Threads_6DFBA8; thread != NULL; thread = thread->next_thread)
    {
        if (thread->index == threadIndex)
        {
            return thread;
        }
    }

    return NULL;
}

/** Appends a thread to the list. */
static void gsys_AppendThread(struct gsys_thread *thread)
{
    struct gsys_thread **link = &gsys_Threads_6DFBA8;

    while (*link != NULL)
    {
        link = &(*link)->next_thread;
    }

    *link = thread;
}

/** Takes a thread out of the list. */
static void gsys_UnlinkThread(struct gsys_thread *thread)
{
    struct gsys_thread **link = &gsys_Threads_6DFBA8;

    while (*link != NULL)
    {
        if (*link == thread)
        {
            *link = thread->next_thread;
            return;
        }

        link = &(*link)->next_thread;
    }
}

/** Closes the handles a thread has and frees it. It is not in the list. False when a semaphore could not be closed. */
static bool gsys_thread_free(struct gsys_thread *thread)
{
    bool isClosed = true;

    /* Port change: the original keeps the handle of the thread open. */
    if (thread->handle != NULL)
    {
        CloseHandle(thread->handle);
    }

    if (thread->semaphore_access != NULL && !CloseHandle(thread->semaphore_access))
    {
        isClosed = false;
    }

    if (thread->semaphore_message != NULL && !CloseHandle(thread->semaphore_message))
    {
        isClosed = false;
    }

    gsys_free_584960(thread);

    return isClosed;
}

/** Appends a message to a queue that holds fewer than @p limit. Gives the new number, or GSYS_THREAD_ENQUEUE_FULL. */
static int gsys_EnqueueMsg_588CE0(struct gsys_thread_queue *queue, struct gsys_job_message *message, int limit)
{
    /* Guard: a full queue is reported. The original overwrites the oldest message. */
    if (queue->count >= limit)
    {
        return GSYS_THREAD_ENQUEUE_FULL;
    }

    queue->items[(queue->read_index + queue->count) % queue->capacity].value = message;

    return ++queue->count;
}

/** Puts a message into the queue of a thread and raises its semaphore. @p limit as in gsys_EnqueueMsg_588CE0. */
static enum gsys_thread_put_result gsys_thread_put(struct gsys_thread *thread, struct gsys_job_message *message,
                                                   int limit)
{
    enum gsys_thread_put_result result = GSYS_THREAD_PUT_OK;

    WaitForSingleObject(thread->semaphore_access, INFINITE);

    if (gsys_EnqueueMsg_588CE0(&thread->queue, message, limit) == GSYS_THREAD_ENQUEUE_FULL)
    {
        result = GSYS_THREAD_PUT_FULL;
    }
    else if (!ReleaseSemaphore(thread->semaphore_message, 1, NULL))
    {
        /* Guard: a message that failed is not in the queue. The original leaves it there. */
        --thread->queue.count;
        result = GSYS_THREAD_PUT_NO_SIGNAL;
    }

    ReleaseSemaphore(thread->semaphore_access, 1, NULL);

    return result;
}

/** Takes the oldest message of a queue, or NULL when it is empty. The semaphore for it is lowered already. */
static struct gsys_job_message *gsys_thread_take(struct gsys_thread *thread)
{
    struct gsys_thread_queue *queue = &thread->queue;
    struct gsys_job_message *message = NULL;

    WaitForSingleObject(thread->semaphore_access, INFINITE);

    if (queue->count > 0)
    {
        message = queue->items[queue->read_index].value;
        queue->read_index = (queue->read_index + 1) % queue->capacity;
        --queue->count;
    }

    ReleaseSemaphore(thread->semaphore_access, 1, NULL);

    return message;
}

/** Room for messages that are no replies: the places kept for replies do not count. */
static int gsys_thread_message_limit(const struct gsys_thread *thread)
{
    return thread->queue.capacity - thread->reserved_replies;
}

/** Fills in what a message says about its sender. */
static void gsys_thread_stamp(struct gsys_job_message *message, struct gsys_thread *sender)
{
    message->reserved_04 = 0;
    message->sequence = gsys_MessageSequence_6DFBA0++;
    message->sender_queue = &sender->queue;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

int gsys_InitializeThreadManager_588760(void)
{
    InitializeCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    gsys_NextThreadId_6DFBA4 = 0;
    gsys_MessageSequence_6DFBA0 = 0;
    gsys_Threads_6DFBA8 = NULL;
    gsys_ThreadManagerInitialized_6DFBC8 = 1;

    return 1;
}

char gsys_ShutdownThreadManager_5887A0(void)
{
    DeleteCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    gsys_ThreadManagerInitialized_6DFBC8 = 0;

    return 1;
}

char gsys_GetThreadManagerInitialized_588F50(void)
{
    return gsys_ThreadManagerInitialized_6DFBC8;
}

/* ------------------------------------------------------------------ */
/*  Threads.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl gsys_GetWindowsThreadPriority_5889A0(uint8_t priority)
{
    if (priority == 0)
    {
        return THREAD_PRIORITY_IDLE; /* -15 */
    }

    if (priority < 5)
    {
        return THREAD_PRIORITY_LOWEST; /*  -2 */
    }

    if (priority < 10)
    {
        return THREAD_PRIORITY_BELOW_NORMAL; /*  -1 */
    }

    if (priority < 15)
    {
        return THREAD_PRIORITY_NORMAL; /*   0 */
    }

    if (priority < 20)
    {
        return THREAD_PRIORITY_ABOVE_NORMAL; /*   1 */
    }

    if (priority != 255)
    {
        return THREAD_PRIORITY_HIGHEST; /*   2 */
    }

    return THREAD_PRIORITY_TIME_CRITICAL; /*  15 */
}

/** Creates the semaphores and the thread of Windows. False when that fails (logged). */
static bool gsys_thread_create_objects(struct gsys_thread *thread)
{
    sprintf(thread->sem_name_access, GSYS_THREAD_SEM_ACCESS_FORMAT, thread->index);
    thread->semaphore_access = CreateSemaphoreA(NULL, 1, 1, thread->sem_name_access);

    if (thread->semaphore_access == NULL)
    {
        gsys_log_588F60("gsys_CreateThread(): could not create a new message queue semaphore!\n");
        return false;
    }

    sprintf(thread->sem_name_message, GSYS_THREAD_SEM_MESSAGE_FORMAT, thread->index);
    thread->semaphore_message = CreateSemaphoreA(NULL, 0, thread->queue.capacity, thread->sem_name_message);

    if (thread->semaphore_message == NULL)
    {
        gsys_log_588F60("gsys_CreateThread(): could not create a new message queue semaphore!\n");
        return false;
    }

    thread->handle = CreateThread(NULL, (SIZE_T)thread->stack_size, thread->start_routine, thread, CREATE_SUSPENDED,
                                  &thread->thread_id_win32);

    /* Guard: the original does not check the handle. */
    if (thread->handle == NULL)
    {
        gsys_log_588F60("gsys_CreateThread(): could not create the thread!\n");
        return false;
    }

    if (!SetThreadPriority(thread->handle, gsys_GetWindowsThreadPriority_5889A0((uint8_t)thread->priority)))
    {
        gsys_log_588F60("gsys_CreateThread(): failed to set thread priority!\n");
        TerminateThread(thread->handle, 0);
        return false;
    }

    return true;
}

int __stdcall gsys_CreateThread_5887D0(uint16_t queueCapacity, int stackSize, char priority,
                                       LPTHREAD_START_ROUTINE startRoutine)
{
    struct gsys_thread *thread;
    int index = 0;

    if (queueCapacity == 0)
    {
        gsys_log_588F60("gsys_CreateThread(): please specify a size for the message queue!\n");
        return 0;
    }

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    /* The items of the queue follow the thread in the same block. */
    thread = gsys_Malloc_5846F0(
        (unsigned int)(sizeof(struct gsys_thread) + queueCapacity * sizeof(struct gsys_thread_queue_item)),
        GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT2);

    if (thread == NULL)
    {
        gsys_log_588F60("gsys_CreateThread(): no memory for thread structure!\n");
        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        return 0;
    }

    memset(thread, 0, sizeof(*thread));
    thread->index = ++gsys_NextThreadId_6DFBA4;
    thread->priority = priority;
    thread->state = (char)GSYS_THREAD_STATE_CREATED;
    thread->start_routine = startRoutine;
    thread->stack_size = stackSize;
    thread->queue.capacity = queueCapacity;
    thread->queue.owner_thread_id = thread->index;
    thread->queue.items = thread->queue_items;

    if (gsys_thread_create_objects(thread))
    {
        gsys_AppendThread(thread);
        index = thread->index;
    }
    else
    {
        /* Guard: a thread that failed keeps nothing. The original keeps it in the list and its semaphores open. */
        gsys_thread_free(thread);
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    return index;
}

char __stdcall gsys_StartThread_5889E0(int threadIndex)
{
    struct gsys_thread *thread;
    char result = 0;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadIndex);

    if (thread == NULL)
    {
        gsys_log_588F60("gsys_StartThread(): There is no thread #%d!\n", threadIndex);
    }
    else if (thread->state != (char)GSYS_THREAD_STATE_CREATED)
    {
        gsys_log_588F60("gsys_StartThread(): Cannot start thread #%d. It is not in a startable state!\n", threadIndex);
    }
    else if (ResumeThread(thread->handle) == (DWORD)-1)
    {
        gsys_log_588F60("gsys_CreateThread(): Failed to resume thread #%d!\n", threadIndex);
    }
    else
    {
        thread->state = (char)GSYS_THREAD_STATE_RUNNING;
        result = 1;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    return result;
}

bool gsys_WaitThreadEnd(int threadIndex, DWORD limitMs)
{
    struct gsys_thread *thread;
    HANDLE handle = NULL;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadIndex);

    if (thread != NULL)
    {
        handle = thread->handle;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    /* Without the lock: the thread may need it to send its last messages. */
    return handle != NULL && WaitForSingleObject(handle, limitMs) == WAIT_OBJECT_0;
}

char __stdcall gsys_DeleteThread_588A70(int threadIndex)
{
    struct gsys_thread *thread;
    bool isEnded;
    bool isClosed;

    /* A thread that is terminated here holds neither this lock nor that of a queue, which is taken only under it. */
    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadIndex);

    if (thread == NULL)
    {
        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        gsys_log_588F60("gsys_DeleteThread(): Cannot kill thread #%d. It does not exist!\n", threadIndex);
        return 0;
    }

    thread->state = (char)GSYS_THREAD_STATE_DEAD;

    /* Port change: a thread that has ended is not terminated. */
    isEnded = WaitForSingleObject(thread->handle, 0) == WAIT_OBJECT_0 || TerminateThread(thread->handle, 0);
    gsys_UnlinkThread(thread);
    isClosed = gsys_thread_free(thread);
    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    if (!isEnded)
    {
        gsys_log_588F60("gsys_DeleteThread(): Failed to terminate thread #%d.\n"
                        "\tIt might have been system terminated!\n",
                        threadIndex);
        return 0;
    }

    if (!isClosed)
    {
        gsys_log_588F60("gsys_DeleteThread(): Failed to close semaphore on thread #%d!\n", threadIndex);
        return 0;
    }

    return 1;
}

char __stdcall gsys_YieldThread_588B80(int thread)
{
    (void)thread;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Messages.                                                         */
/* ------------------------------------------------------------------ */

char __stdcall gsys_SendMsg_588B90(int senderThreadId, int recipientThreadId, struct gsys_job_message *message,
                                   int flags)
{
    /* Guard: a thread does not wait for room in its own queue. Only the thread itself takes messages out of it. */
    bool canRetry = (flags & GSYS_SEND_MSG_FLAG_RETRY_ON_FULL) != 0 && senderThreadId != recipientThreadId;

    for (;;)
    {
        enum gsys_thread_put_result result = GSYS_THREAD_PUT_FULL;
        struct gsys_thread *recipient;
        struct gsys_thread *sender;

        EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        recipient = gsys_FindThreadByIndex(recipientThreadId);
        sender = gsys_FindThreadByIndex(senderThreadId);

        if (recipient != NULL && sender != NULL)
        {
            gsys_thread_stamp(message, sender);
            result = gsys_thread_put(recipient, message, gsys_thread_message_limit(recipient));
        }

        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

        if (recipient == NULL)
        {
            gsys_log_588F60("gsys_SendMsg(): Cannot send message to thread #%d. It does not exist!\n",
                            recipientThreadId);
            return 0;
        }

        if (sender == NULL)
        {
            gsys_log_588F60("gsys_SendMsg(): Cannot send message. Your thread id #%d is invalid!\n", senderThreadId);
            return 0;
        }

        if (result == GSYS_THREAD_PUT_NO_SIGNAL)
        {
            gsys_log_588F60("gsys_SendMsg(): could not set message-present semaphore!\n");
            return 0;
        }

        if (result == GSYS_THREAD_PUT_OK)
        {
            return 1;
        }

        if (!canRetry)
        {
            gsys_log_588F60("gsys_SendMsg(): The message queue of thread #%d is full!\n", recipientThreadId);
            return 0;
        }

        /* Port change: the sender pauses, without a lock. The original tries again at once. */
        Sleep(GSYS_THREAD_RETRY_SLEEP_MS);
    }
}

struct gsys_job_message *__stdcall gsys_GetMsg_588D30(int threadId)
{
    struct gsys_thread *thread;
    struct gsys_job_message *message = NULL;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadId);

    /* Guard: the semaphore is lowered with every message. The original leaves it, and a later gsys_WaitMsg_588DF0
     * takes a message from an empty queue. */
    if (thread != NULL && WaitForSingleObject(thread->semaphore_message, 0) == WAIT_OBJECT_0)
    {
        message = gsys_thread_take(thread);
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    if (thread == NULL)
    {
        gsys_log_588F60("gsys_GetMsg(): Cannot get message for thread #%d. It does not exist!\n", threadId);
    }

    return message;
}

struct gsys_job_message *__stdcall gsys_WaitMsg_588DF0(int threadId)
{
    for (;;)
    {
        struct gsys_thread *thread;
        struct gsys_job_message *message = NULL;
        HANDLE semaphore = NULL;

        EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        thread = gsys_FindThreadByIndex(threadId);

        if (thread != NULL)
        {
            semaphore = thread->semaphore_message;
        }

        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

        if (thread == NULL)
        {
            gsys_log_588F60("gsys_WaitMsg(): Cannot get message for thread #%d. It does not exist!\n", threadId);
            return NULL;
        }

        if (WaitForSingleObject(semaphore, INFINITE) != WAIT_OBJECT_0)
        {
            gsys_log_588F60("gsys_WaitMsg(): Cannot wait for a message for thread #%d!\n", threadId);
            return NULL;
        }

        /* Guard: the message is taken under the lock of the queue. */
        EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        thread = gsys_FindThreadByIndex(threadId);

        if (thread != NULL)
        {
            message = gsys_thread_take(thread);
        }

        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

        /* Guard: when something else raised the semaphore, the queue is empty and the wait goes on. */
        if (message != NULL)
        {
            return message;
        }
    }
}

char __stdcall gsys_PutbackMsg_588E50(int threadId, struct gsys_job_message *message)
{
    struct gsys_thread *thread;
    enum gsys_thread_put_result result = GSYS_THREAD_PUT_FULL;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadId);

    if (thread != NULL)
    {
        result = gsys_thread_put(thread, message, gsys_thread_message_limit(thread));
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    if (thread == NULL)
    {
        gsys_log_588F60("gsys_PutbackMsg(): Cannot send message. Your thread id #%d is invalid!\n", threadId);
    }
    else if (result == GSYS_THREAD_PUT_NO_SIGNAL)
    {
        gsys_log_588F60("gsys_PutbackMsg(): could not set message-present semaphore!\n");
    }

    /* Guard: a full queue is an error. A thread that waits for room in its own queue waits forever. */
    return result == GSYS_THREAD_PUT_OK;
}

int __stdcall gsys_GetJobMessageResult_588F40(struct gsys_job_message *message)
{
    return message->result;
}

int gsys_GetThreadSelfIndex(void *threadParam)
{
    return ((struct gsys_thread *)threadParam)->index;
}

/* ------------------------------------------------------------------ */
/*  Replies.                                                          */
/* ------------------------------------------------------------------ */

bool gsys_ReserveReply(int threadId)
{
    struct gsys_thread *thread;
    bool isReserved = false;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadId);

    if (thread != NULL)
    {
        WaitForSingleObject(thread->semaphore_access, INFINITE);

        if (thread->queue.count < gsys_thread_message_limit(thread) && thread->reserved_replies < UINT8_MAX)
        {
            ++thread->reserved_replies;
            isReserved = true;
        }

        ReleaseSemaphore(thread->semaphore_access, 1, NULL);
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    return isReserved;
}

void gsys_CancelReply(int threadId)
{
    struct gsys_thread *thread;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    thread = gsys_FindThreadByIndex(threadId);

    if (thread != NULL)
    {
        --thread->reserved_replies;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
}

void gsys_CancelAllReplies(void)
{
    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    for (struct gsys_thread *thread = gsys_Threads_6DFBA8; thread != NULL; thread = thread->next_thread)
    {
        thread->reserved_replies = 0;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
}

bool gsys_SendReply(int senderThreadId, int recipientThreadId, struct gsys_job_message *message)
{
    struct gsys_thread *recipient;
    struct gsys_thread *sender;
    bool isSent = false;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    recipient = gsys_FindThreadByIndex(recipientThreadId);
    sender = gsys_FindThreadByIndex(senderThreadId);

    if (recipient != NULL && sender != NULL)
    {
        gsys_thread_stamp(message, sender);

        /* The place is given back and used in one step, under the lock of the list. */
        --recipient->reserved_replies;
        isSent = gsys_thread_put(recipient, message, recipient->queue.capacity) == GSYS_THREAD_PUT_OK;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    if (!isSent)
    {
        gsys_log_588F60("gsys_SendMsg(): Cannot send the reply to thread #%d!\n", recipientThreadId);
    }

    return isSent;
}

/* ------------------------------------------------------------------ */
/*  Layout sanity.                                                    */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof(struct gsys_job_message) == 0x28, "gsys_job_message size must remain 40 bytes.");
