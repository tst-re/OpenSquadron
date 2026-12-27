#pragma once

/**
 * @file thread.h
 * @brief GSYS Thread Manager -- Win32 thread wrapper with per-thread message
 *        queues and named semaphores.
 *
 * Namespace prefix: gsys_
 * Original source file group: gsys.c (thread manager sub-group, 0x588760-0x588F50)
 *
 * Every managed thread gets:
 *   - a Win32 thread created @b suspended (@c CREATE_SUSPENDED),
 *   - a circular message queue with a caller-chosen capacity,
 *   - two named semaphores:
 *       - an @em access mutex that serialises queue edits,
 *       - a @em message counter that the owning thread blocks on.
 *
 * A thread sends a @ref gsys_job_message to another one with @ref gsys_SendMsg_588B90. The owner of a queue takes its
 * messages with @ref gsys_WaitMsg_588DF0, which waits, or @ref gsys_GetMsg_588D30, which does not, and may put one back
 * with @ref gsys_PutbackMsg_588E50. A message is not copied: it must stay valid until it is taken.
 *
 * Every function may be called from any thread, except the start and the stop of the Thread Manager. Only the owner of
 * a queue takes messages from it.
 *
 * The Thread Manager fills in the number and the sender of a message. All other fields belong to the threads that use
 * it.
 */

#include <stdint.h>

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Named constants and enums.                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Suggested priority values passed to @ref gsys_CreateThread_5887D0.
 *
 * The underlying parameter is a byte. @ref gsys_GetWindowsThreadPriority_5889A0
 * maps ranges to Win32 @c THREAD_PRIORITY_* constants, so any byte is valid.
 * These named values pick representative values inside each range.
 */
enum gsys_thread_priority {
    GSYS_THREAD_PRIORITY_IDLE          = 0,    /**< -> THREAD_PRIORITY_IDLE          */
    GSYS_THREAD_PRIORITY_LOWEST        = 1,    /**< -> THREAD_PRIORITY_LOWEST        */
    GSYS_THREAD_PRIORITY_BELOW_NORMAL  = 5,    /**< -> THREAD_PRIORITY_BELOW_NORMAL  */
    GSYS_THREAD_PRIORITY_NORMAL        = 10,   /**< -> THREAD_PRIORITY_NORMAL        */
    GSYS_THREAD_PRIORITY_ABOVE_NORMAL  = 15,   /**< -> THREAD_PRIORITY_ABOVE_NORMAL  */
    GSYS_THREAD_PRIORITY_HIGHEST       = 20,   /**< -> THREAD_PRIORITY_HIGHEST       */
    GSYS_THREAD_PRIORITY_TIME_CRITICAL = 255   /**< -> THREAD_PRIORITY_TIME_CRITICAL */
};

/**
 * @brief Values stored in the @c state field of a managed thread.
 */
enum gsys_thread_state {
    GSYS_THREAD_STATE_DEAD     = 0, /**< Set by @ref gsys_DeleteThread_588A70. */
    GSYS_THREAD_STATE_CREATED  = 1, /**< Created and still suspended.          */
    GSYS_THREAD_STATE_RUNNING  = 2  /**< Resumed by @ref gsys_StartThread_5889E0. */
};

/**
 * @brief @c flags bit for @ref gsys_SendMsg_588B90.
 *
 * When set, SendMsg waits until the queue has room. When clear, it returns 0 for a full queue.
 *
 * @warning Two threads that send to each other this way can wait for each other. The engine does not use the flag.
 */
#define GSYS_SEND_MSG_FLAG_RETRY_ON_FULL  0x1

/* ------------------------------------------------------------------ */
/*  Message struct (public -- callers construct it).                  */
/* ------------------------------------------------------------------ */

/* Forward declaration. Callers never dereference this type. */
struct gsys_thread_queue;

/* Forward -- defined by the Resource Manager. */
struct gsys_resource_entry;

/**
 * @brief Transport envelope exchanged between threads.
 *
 * The Thread Manager fills in @c sequence, @c reserved_04 and @c sender_queue. The Resource Manager uses the rest for
 * its requests; in a reply only @c result matters.
 *
 * @c sizeof(gsys_job_message) must remain 0x28 (40 bytes) to match the
 * original binary; verified by a static assertion in the implementation.
 */
struct gsys_job_message
{
    uint16_t id;                            /**< Request: @ref gsys_resource_msg. Reply: 0xFFFF. */
    int16_t sequence;                       /**< Sequence number, stamped by SendMsg. */
    char reserved_04;                       /**< Zeroed by SendMsg. */
    char reserved_05;                       /**< Reserved.                         */
    int16_t reserved_06;                    /**< Reserved.                         */
    struct gsys_thread_queue *sender_queue; /**< Sender's queue, stamped by SendMsg. */
    int result;                             /**< Read by @ref gsys_GetJobMessageResult_588F40. */
    struct gsys_job_message *status_ptr;    /**< Request: the message for the reply. */
    int thread_id;                          /**< Request: thread that gets the reply, 0 for a synchronous one. */
    struct gsys_resource_entry *resource;   /**< Load: the file (NULL: of a source). Unload, read: the handle. */
    int resource_index;                     /**< Load: the package. Read: the offset in the file. */
    int data_size;                          /**< Load: the load flags. Read: the number of bytes. */
    void *data;                             /**< Read: the buffer of the caller. */
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the Thread Manager.
 * @return Always 1.
 * @details Must be called after @c gsys_InitializeMemoryManager. Safe to call exactly once until paired
 *          @ref gsys_ShutdownThreadManager_5887A0.
 */
int gsys_InitializeThreadManager_588760(void);

/**
 * @brief Shut down the Thread Manager.
 * @return Always 1.
 * @details Releases the manager's critical section. Does @b not terminate or free live threads --
 *          callers must walk their own list and call @ref gsys_DeleteThread_588A70 before shutdown.
 */
char gsys_ShutdownThreadManager_5887A0(void);

/**
 * @brief Whether @ref gsys_InitializeThreadManager_588760 has been called.
 */
char gsys_GetThreadManagerInitialized_588F50(void);

/* ------------------------------------------------------------------ */
/*  Thread lifecycle.                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a managed thread (suspended).
 * @param queueCapacity Number of ring-buffer slots; must be > 0.
 * @param stackSize Win32 stack size (0 = default).
 * @param priority @ref gsys_thread_priority (or any byte value).
 * @param startRoutine Entry point; Win32 passes it the internal @c gsys_thread* as @c LPVOID.
 * @return Thread index (>= 1) on success, 0 on failure.
 * @details Allocates the descriptor + inline queue slots from the persistent heap, assigns a fresh
 *          1-based @c index, creates two named semaphores, spawns the Win32 thread in @c
 *          CREATE_SUSPENDED state, and applies the mapped Win32 priority. The thread starts executing
 *          only after @ref gsys_StartThread_5889E0.
 */
int __stdcall gsys_CreateThread_5887D0(
    uint16_t queueCapacity,
    int stackSize,
    char priority,
    LPTHREAD_START_ROUTINE startRoutine);

/**
 * @brief Resume a thread created by @ref gsys_CreateThread_5887D0.
 * @param threadIndex Index returned by CreateThread.
 * @return 1 on success; 0 if the thread does not exist, is not in the @c CREATED state, or if @c
 *         ResumeThread failed.
 */
char __stdcall gsys_StartThread_5889E0(int threadIndex);

/**
 * @brief Remove a thread and free its queue. A thread that still runs is terminated.
 * @param threadIndex The thread.
 * @return 1 on success, 0 when there is no such thread, or when it could not be terminated or a semaphore not be
 *         closed. The thread is removed in the last two cases, too.
 * @warning A thread that is terminated keeps the locks it holds, except those of the queues. Let it end by itself
 *          first.
 */
char __stdcall gsys_DeleteThread_588A70(int threadIndex);

/**
 * @brief Cooperative yield -- a stub in the original binary, kept for API parity.
 * @param thread Thread index; ignored by the stub but typed @c int for consistency with the rest of the
 *       Thread Manager API.
 */
char __stdcall gsys_YieldThread_588B80(int thread);

/**
 * @brief Convert a @ref gsys_thread_priority byte to a Win32 priority.
 * @details Mapping (inclusive ranges): - 0 -> @c THREAD_PRIORITY_IDLE (-15) - 1..4 -> @c
 *          THREAD_PRIORITY_LOWEST ( -2) - 5..9 -> @c THREAD_PRIORITY_BELOW_NORMAL ( -1) - 10..14 -> @c
 *          THREAD_PRIORITY_NORMAL ( 0) - 15..19 -> @c THREAD_PRIORITY_ABOVE_NORMAL ( 1) - 20..254 -> @c
 *          THREAD_PRIORITY_HIGHEST ( 2) - 255 -> @c THREAD_PRIORITY_TIME_CRITICAL ( 15)
 */
int __cdecl gsys_GetWindowsThreadPriority_5889A0(uint8_t priority);

/* ------------------------------------------------------------------ */
/*  Messaging.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Send @p message to @p recipientThreadId.
 * @param senderThreadId Index of the sending thread (must be live).
 * @param recipientThreadId Index of the target thread.
 * @param message Envelope; caller retains ownership.
 * @param flags @ref GSYS_SEND_MSG_FLAG_RETRY_ON_FULL supported.
 * @return 1 when the message is in the queue. 0 when it is not: one of the threads does not exist, the semaphore could
 *         not be raised, or the queue is full (all logged).
 * @details Fills in the number and the sender of the message. A queue is full also when the places left are kept for
 *          replies of the Resource Manager. A thread never waits for room in its own queue, whatever @p flags says.
 */
char __stdcall gsys_SendMsg_588B90(int senderThreadId, int recipientThreadId, struct gsys_job_message *message,
                                   int flags);

/**
 * @brief Non-blocking dequeue from @p threadId's queue.
 * @return The next message or @c NULL when the queue is empty (or the thread index is invalid).
 */
struct gsys_job_message *__stdcall gsys_GetMsg_588D30(int threadId);

/**
 * @brief Blocking dequeue -- waits on the thread's message semaphore.
 * @param threadId The owner of the queue.
 * @return The oldest message, or @c NULL when @p threadId does not exist (logged).
 */
struct gsys_job_message *__stdcall gsys_WaitMsg_588DF0(int threadId);

/**
 * @brief Re-queue a previously-received @p message at the back of @p threadId's queue and re-signal the
 *        message semaphore.
 * @param threadId The owner of the queue.
 * @param message The message.
 * @return 1 when the message is in the queue, 0 when the queue is full or the thread does not exist. The message then
 *         stays with the caller.
 */
char __stdcall gsys_PutbackMsg_588E50(int threadId, struct gsys_job_message *message);

/**
 * @brief Read the @c result field of a completed message.
 */
int __stdcall gsys_GetJobMessageResult_588F40(struct gsys_job_message *message);

/* ------------------------------------------------------------------ */
/*  Reflection helper -- used by thread start routines.               */
/* ------------------------------------------------------------------ */

/**
 * @brief Extract a managed thread's index from the opaque pointer that
 *        @c CreateThread passes to the start routine.
 *
 * @ref gsys_CreateThread_5887D0 hands the internal @c gsys_thread* as the
 * Win32 @c lpParameter. Start routines can use this helper to learn
 * their own index without touching the private struct layout.
 *
 * @param threadParam The @c LPVOID the start routine received.
 * @return            Thread index (1-based).
 */
int gsys_GetThreadSelfIndex(void *threadParam);

#ifdef __cplusplus
}
#endif
