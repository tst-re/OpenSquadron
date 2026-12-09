/**
 * @file gsys_thread.c
 * @brief GSYS Thread Manager -- 14 functions from the gsys.c thread
 *        sub-group (0x588760-0x588F50).
 *
 * Each managed thread gets a Win32 thread handle, a ring-buffer message
 * queue, and two named semaphores ("SA%08x" for exclusive queue access,
 * "SM%08x" for pending-message signalling). Allocation happens from the
 * GSYS persistent heap: one @c gsys_thread descriptor plus an inline
 * flexible array of @c gsys_thread_queue_item slots.
 *
 * Quirks carried over verbatim: @ref gsys_EnqueueMsg_588CE0 has no
 * overflow check. Callers such as @ref gsys_SendMsg_588B90 contain retry
 * logic that inspects a @c -1 return value which it never produces. Both
 * callers (SendMsg and PutbackMsg) pass pushFront = 0, so the front-insert
 * branch is never taken and gsys_PutbackMsg_588E50 appends at the tail. The
 * logic is ported as-is (documented on each site).
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/thread.h"
#include "internal/gsys_thread_internal.h"

/* ------------------------------------------------------------------ */
/*  Module state (names and addresses preserved).                     */
/* ------------------------------------------------------------------ */

/** Original: 0x6DFBB0 -- protects the global thread list. */
static CRITICAL_SECTION gsys_ThreadCriticalSection_6DFBB0;

/** Original: 0x6DFBA4 -- monotonically increasing thread-index allocator. */
static int gsys_NextThreadId_6DFBA4;

/** Original: 0x6DFBA0 -- stamped into every outgoing message. */
static int16_t gsys_MessageSequence_6DFBA0;

/** Original: 0x6DFBA8 -- head of the singly-linked thread list. */
static struct gsys_thread *gsys_Threads_6DFBA8;

/** Original: 0x6DFBC8 -- non-zero while the manager is live. */
static char gsys_ThreadManagerInitialized_6DFBC8;

/* ------------------------------------------------------------------ */
/*  Private helpers.                                                  */
/* ------------------------------------------------------------------ */

/**
 * Walks the global list for a thread with @p threadIndex. The caller
 * must hold @c gsys_ThreadCriticalSection_6DFBB0 for mutation, but pure
 * lookups (e.g. from the messaging path) do not take the lock in the
 * original code either.
 */
static struct gsys_thread *gsys_FindThreadByIndex(int threadIndex) {
    struct gsys_thread *t;
    for (t = gsys_Threads_6DFBA8; t != NULL; t = t->next_thread) {
        if (t->index == threadIndex) {
            return t;
        }
    }
    return NULL;
}

/**
 * @brief Append @p thread to the tail of the global list.
 *
 * Matches the original `for (... ; i ; ...) last = i; last->next = t;` idiom.
 */
static void gsys_AppendThread(struct gsys_thread *thread) {
    struct gsys_thread *last;
    if (gsys_Threads_6DFBA8 == NULL) {
        gsys_Threads_6DFBA8 = thread;
        return;
    }
    last = gsys_Threads_6DFBA8;
    for (struct gsys_thread *cur = gsys_Threads_6DFBA8->next_thread; cur != NULL; cur = cur->next_thread) {
        last = cur;
    }
    last->next_thread = thread;
}

/**
 * @brief Remove @p thread from the global list.
 */
static void gsys_UnlinkThread(struct gsys_thread *thread) {
    if (gsys_Threads_6DFBA8 == thread) {
        gsys_Threads_6DFBA8 = thread->next_thread;
        return;
    }
    for (struct gsys_thread *cur = gsys_Threads_6DFBA8; cur != NULL; cur = cur->next_thread) {
        if (cur->next_thread == thread) {
            cur->next_thread = thread->next_thread;
            return;
        }
    }
}

/** @brief Insert @p message into @p queue. */
static int __cdecl gsys_EnqueueMsg_588CE0(
    struct gsys_thread_queue *queue,
    struct gsys_job_message *message,
    int unused,
    char pushFront) {

    (void)unused;

    if (pushFront) {
        /* Never taken (both callers pass 0). Clobbers whatever currently
         * sits at read_index; the original binary has the same behaviour. */
        queue->items[queue->read_index].value = message;
        ++queue->count;
    } else {
        int slot = (queue->count + queue->read_index) % queue->capacity;
        queue->items[slot].value = message;
        ++queue->count;
    }
    return queue->count;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

int gsys_InitializeThreadManager_588760(void) {
    InitializeCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    gsys_NextThreadId_6DFBA4       = 0;
    gsys_MessageSequence_6DFBA0    = 0;
    gsys_Threads_6DFBA8            = NULL;
    gsys_ThreadManagerInitialized_6DFBC8 = 1;
    return 1;
}

char gsys_ShutdownThreadManager_5887A0(void) {
    DeleteCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    gsys_ThreadManagerInitialized_6DFBC8 = 0;
    return 1;
}

char gsys_GetThreadManagerInitialized_588F50(void) {
    return gsys_ThreadManagerInitialized_6DFBC8;
}

/* ------------------------------------------------------------------ */
/*  Thread lifecycle.                                                 */
/* ------------------------------------------------------------------ */

int __cdecl gsys_GetWindowsThreadPriority_5889A0(uint8_t priority) {
    if (priority == 0)   return THREAD_PRIORITY_IDLE;            /* -15 */
    if (priority < 5)    return THREAD_PRIORITY_LOWEST;          /*  -2 */
    if (priority < 10)   return THREAD_PRIORITY_BELOW_NORMAL;    /*  -1 */
    if (priority < 15)   return THREAD_PRIORITY_NORMAL;          /*   0 */
    if (priority < 20)   return THREAD_PRIORITY_ABOVE_NORMAL;    /*   1 */
    if (priority != 255) return THREAD_PRIORITY_HIGHEST;         /*   2 */
    return THREAD_PRIORITY_TIME_CRITICAL;                        /*  15 */
}

int __stdcall gsys_CreateThread_5887D0(
    uint16_t queueCapacity,
    int stackSize,
    char priority,
    LPTHREAD_START_ROUTINE startRoutine) {

    struct gsys_thread *t;
    size_t allocSize;
    int assignedIndex;

    if (queueCapacity == 0) {
        gsys_log_588F60("gsys_CreateThread(): please specify a size for the message queue!\n");
        return 0;
    }

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    /* 80-byte header + inline queue_items array. */
    allocSize = sizeof(struct gsys_thread)
              + (size_t)queueCapacity * sizeof(struct gsys_thread_queue_item);

    t = (struct gsys_thread *)gsys_Malloc_5846F0(
        (unsigned int)allocSize,
        GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT2);
    if (t == NULL) {
        gsys_log_588F60("gsys_CreateThread(): no memory for thread structure!\n");
        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        return 0;
    }

    t->index                 = ++gsys_NextThreadId_6DFBA4;
    t->priority              = priority;
    t->state                 = (char)GSYS_THREAD_STATE_CREATED;
    t->start_routine         = startRoutine;
    t->stack_size            = stackSize;
    t->next_thread           = NULL;
    t->queue.capacity        = queueCapacity;
    t->queue.count           = 0;
    t->queue.read_index      = 0;
    t->queue.owner_thread_id = t->index;
    t->queue.items           = t->queue_items;

    sprintf(t->sem_name_access, GSYS_THREAD_SEM_ACCESS_FORMAT, t->index);
    t->semaphore_access = CreateSemaphoreA(NULL, 1, 1, t->sem_name_access);
    if (t->semaphore_access == NULL) {
        gsys_log_588F60("gsys_CreateThread(): could not create a new message queue semaphore!\n");
        gsys_free_584960(t);
        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        return 0;
    }

    sprintf(t->sem_name_message, GSYS_THREAD_SEM_MESSAGE_FORMAT, t->index);
    t->semaphore_message = CreateSemaphoreA(NULL, 0, t->queue.capacity, t->sem_name_message);
    if (t->semaphore_message == NULL) {
        gsys_log_588F60("gsys_CreateThread(): could not create a new message queue semaphore!\n");
        CloseHandle(t->semaphore_access);
        gsys_free_584960(t);
        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        return 0;
    }

    gsys_AppendThread(t);

    t->handle = CreateThread(
        NULL,                     /* default security */
        (SIZE_T)t->stack_size,
        t->start_routine,
        t,                        /* lpParameter = gsys_thread* */
        CREATE_SUSPENDED,
        &t->thread_id_win32);

    assignedIndex = t->index;
    if (!SetThreadPriority(t->handle, gsys_GetWindowsThreadPriority_5889A0((uint8_t)priority))) {
        gsys_log_588F60("gsys_CreateThread(): failed to set thread priority!\n");
        TerminateThread(t->handle, 0);
        /* Port change: the original frees the node without unlinking it, which
         * leaves a dangling entry in the thread list (and leaks the
         * semaphores). Unlinking here avoids the use-after-free. */
        gsys_UnlinkThread(t);
        gsys_free_584960(t);
        assignedIndex = 0;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    return assignedIndex;
}

char __stdcall gsys_StartThread_5889E0(int threadIndex) {
    struct gsys_thread *t;
    char result = 0;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    t = gsys_FindThreadByIndex(threadIndex);
    if (t == NULL) {
        gsys_log_588F60("gsys_StartThread(): There is no thread #%d!\n", threadIndex);
    } else if (t->state != (char)GSYS_THREAD_STATE_CREATED) {
        gsys_log_588F60(
            "gsys_StartThread(): Cannot start thread #%d. It is not in a startable state!\n",
            threadIndex);
    } else if (ResumeThread(t->handle) == (DWORD)-1) {
        gsys_log_588F60("gsys_CreateThread(): Failed to resume thread #%d!\n", threadIndex);
    } else {
        t->state = (char)GSYS_THREAD_STATE_RUNNING;
        result = 1;
    }

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
    return result;
}

char __stdcall gsys_DeleteThread_588A70(int threadIndex) {
    struct gsys_thread *t;
    BOOL terminated;
    BOOL closedAccess;
    BOOL closedMessage;

    EnterCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    t = gsys_FindThreadByIndex(threadIndex);
    if (t == NULL) {
        gsys_log_588F60("gsys_DeleteThread(): Cannot kill thread #%d. It does not exist!\n", threadIndex);
        LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);
        return 0;
    }

    t->state      = (char)GSYS_THREAD_STATE_DEAD;
    terminated    = TerminateThread(t->handle, 0);
    closedAccess  = CloseHandle(t->semaphore_access);
    closedMessage = CloseHandle(t->semaphore_message);

    gsys_UnlinkThread(t);
    gsys_free_584960(t);

    LeaveCriticalSection(&gsys_ThreadCriticalSection_6DFBB0);

    if (!terminated) {
        gsys_log_588F60(
            "gsys_DeleteThread(): Failed to terminate thread #%d.\n"
            "\tIt might have been system terminated!\n",
            threadIndex);
        return 0;
    }
    if (!closedAccess || !closedMessage) {
        gsys_log_588F60("gsys_DeleteThread(): Failed to close semaphore on thread #%d!\n", threadIndex);
        return 0;
    }
    return 1;
}

char __stdcall gsys_YieldThread_588B80(int thread) {
    (void)thread;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Messaging.                                                        */
/* ------------------------------------------------------------------ */

char __stdcall gsys_SendMsg_588B90(
    int senderThreadId,
    int recipientThreadId,
    struct gsys_job_message *message,
    int flags) {

    struct gsys_thread *sender;
    struct gsys_thread *recipient;
    int enqueueResult;
    DWORD previousCount;

    recipient = gsys_FindThreadByIndex(recipientThreadId);
    sender    = gsys_FindThreadByIndex(senderThreadId);

    if (recipient == NULL) {
        gsys_log_588F60(
            "gsys_SendMsg(): Cannot send message to thread #%d. It does not exist!\n",
            recipientThreadId);
        return 0;
    }
    if (sender == NULL) {
        gsys_log_588F60(
            "gsys_SendMsg(): Cannot send message. Your thread id #%d is invalid!\n",
            senderThreadId);
        return 0;
    }

    message->field_4      = 0;
    message->sequence     = gsys_MessageSequence_6DFBA0++;
    message->sender_queue = &sender->queue;

    WaitForSingleObject(recipient->semaphore_access, INFINITE);
    enqueueResult = gsys_EnqueueMsg_588CE0(&recipient->queue, message, flags, 0);
    if (!ReleaseSemaphore(recipient->semaphore_access, 1, (LPLONG)&previousCount)) {
        gsys_log_588F60("gsys_SendMsg(): could not clear semaphore!\n");
        return 0;
    }

    while (enqueueResult == GSYS_THREAD_ENQUEUE_FULL) {
        if ((flags & GSYS_SEND_MSG_FLAG_RETRY_ON_FULL) == 0) {
            return 0;
        }
        WaitForSingleObject(recipient->semaphore_access, INFINITE);
        enqueueResult = gsys_EnqueueMsg_588CE0(&recipient->queue, message, flags, 0);
        if (!ReleaseSemaphore(recipient->semaphore_access, 1, (LPLONG)&previousCount)) {
            gsys_log_588F60("gsys_SendMsg(): could not clear semaphore!\n");
            return 0;
        }
    }

    if (!ReleaseSemaphore(recipient->semaphore_message, 1, (LPLONG)&previousCount)) {
        gsys_log_588F60("gsys_SendMsg(): could not set message-present semaphore!\n");
        return 0;
    }
    return 1;
}

struct gsys_job_message *__stdcall gsys_GetMsg_588D30(int threadId) {
    struct gsys_thread *t;
    struct gsys_job_message *msg;
    DWORD previousCount;

    t = gsys_FindThreadByIndex(threadId);
    if (t == NULL) {
        gsys_log_588F60(
            "gsys_GetMsg(): Cannot get message for thread #%d. It does not exist!\n",
            threadId);
        return NULL;
    }

    WaitForSingleObject(t->semaphore_access, INFINITE);

    if (t->queue.count == 0) {
        if (!ReleaseSemaphore(t->semaphore_access, 1, (LPLONG)&previousCount)) {
            gsys_log_588F60("gsys_SendMsg(): could not clear semaphore!\n");
        }
        return NULL;
    }

    msg = (struct gsys_job_message *)t->queue.items[t->queue.read_index].value;
    t->queue.read_index = (t->queue.read_index + 1) % t->queue.capacity;
    --t->queue.count;

    if (!ReleaseSemaphore(t->semaphore_access, 1, (LPLONG)&previousCount)) {
        gsys_log_588F60("gsys_SendMsg(): could not clear semaphore!\n");
        return NULL;
    }
    return msg;
}

struct gsys_job_message *__stdcall gsys_WaitMsg_588DF0(int threadId) {
    struct gsys_thread *t;
    struct gsys_job_message *msg;

    t = gsys_FindThreadByIndex(threadId);
    if (t == NULL) {
        gsys_log_588F60(
            "gsys_WaitMsg(): Cannot get message for thread #%d. It does not exist!\n",
            threadId);
        return NULL;
    }

    WaitForSingleObject(t->semaphore_message, INFINITE);

    msg = (struct gsys_job_message *)t->queue.items[t->queue.read_index].value;
    t->queue.read_index = (t->queue.read_index + 1) % t->queue.capacity;
    --t->queue.count;
    return msg;
}

char __stdcall gsys_PutbackMsg_588E50(int threadId, struct gsys_job_message *message) {
    struct gsys_thread *t;
    int enqueueResult;
    DWORD previousCount;

    t = gsys_FindThreadByIndex(threadId);
    if (t == NULL) {
        gsys_log_588F60(
            "gsys_PutbackMsg(): Cannot send message. Your thread id #%d is invalid!\n",
            threadId);
        return 0;
    }

    WaitForSingleObject(t->semaphore_access, INFINITE);
    enqueueResult = gsys_EnqueueMsg_588CE0(&t->queue, message, 1, 0);
    if (!ReleaseSemaphore(t->semaphore_access, 1, (LPLONG)&previousCount)) {
        gsys_log_588F60("gsys_PutbackMsg(): could not clear semaphore!\n");
        return 0;
    }

    while (enqueueResult == GSYS_THREAD_ENQUEUE_FULL) {
        WaitForSingleObject(t->semaphore_access, INFINITE);
        enqueueResult = gsys_EnqueueMsg_588CE0(&t->queue, message, 1, 0);
        if (!ReleaseSemaphore(t->semaphore_access, 1, (LPLONG)&previousCount)) {
            gsys_log_588F60("gsys_PutbackMsg(): could not clear semaphore!\n");
            return 0;
        }
    }

    if (!ReleaseSemaphore(t->semaphore_message, 1, (LPLONG)&previousCount)) {
        gsys_log_588F60("gsys_PutbackMsg(): could not set message-present semaphore!\n");
        return 0;
    }
    return 1;
}

int __stdcall gsys_GetJobMessageResult_588F40(struct gsys_job_message *message) {
    return message->result;
}

/**
 * Reflection helper -- not in the original binary. Exposes @c gsys_thread->index
 * so start routines can learn their own thread index without including the
 * internal header.
 */
int gsys_GetThreadSelfIndex(void *threadParam) {
    return ((struct gsys_thread *)threadParam)->index;
}

/* ------------------------------------------------------------------ */
/*  Layout sanity.                                                    */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof(struct gsys_job_message) == 0x28,
               "gsys_job_message size must remain 40 bytes.");
