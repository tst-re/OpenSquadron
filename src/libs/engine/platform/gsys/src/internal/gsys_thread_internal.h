#pragma once

/**
 * @file gsys_thread_internal.h
 * @brief Private Thread Manager layouts -- not part of the public API.
 *
 * Struct sizes match the original Win32 build:
 *   sizeof(gsys_thread_queue_item) == 0x04 (single void* slot)
 *   sizeof(gsys_thread_queue)      == 0x14 (20 bytes)
 *   offsetof(gsys_thread, queue_items) == 0x50 -- the flexible array starts
 *                                        right after the Win32 thread-id field,
 *                                        so `sizeof(gsys_thread)` itself is
 *                                        80 bytes (the header) and each
 *                                        gsys_Malloc allocates header + 4*capacity.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>
#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/*  Named constants.                                                  */
/* ------------------------------------------------------------------ */

/** Thread-queue semaphore name format -- access (serialises queue edits). */
#define GSYS_THREAD_SEM_ACCESS_FORMAT   "SA%08x"

/** Thread-queue semaphore name format -- message (counts pending messages). */
#define GSYS_THREAD_SEM_MESSAGE_FORMAT  "SM%08x"

/** Length of each formatted semaphore name, including the NUL terminator. */
#define GSYS_THREAD_SEM_NAME_SIZE       12

/**
 * @brief Sentinel returned by @c gsys_EnqueueMsg_588CE0 when the queue is
 *        full. The pseudocode compares against @c -1 after a cast to a
 *        pointer type (decompiler type confusion); in the port the helper simply
 *        returns @c int.
 */
#define GSYS_THREAD_ENQUEUE_FULL        (-1)

/* ------------------------------------------------------------------ */
/*  Types.                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief A single slot in a @ref gsys_thread_queue. Holds one message
 *        pointer (opaque @c void* because the Thread Manager is transport-
 *        only; the Resource Manager casts it to @c gsys_job_message*).
 */
struct gsys_thread_queue_item {
    void *value;
};

/**
 * @brief Circular message queue owned by exactly one @ref gsys_thread.
 *
 * @c items points at a flexible array allocated inline with the parent
 * thread descriptor -- see @ref gsys_thread.queue_items.
 */
struct gsys_thread_queue {
    int capacity;                          /**< Slot count (set at creation).        */
    int count;                             /**< Number of messages currently queued. */
    int read_index;                        /**< Next slot to consume (wraps).        */
    int owner_thread_id;                   /**< Copy of the parent's @c index field. */
    struct gsys_thread_queue_item *items;  /**< Points at the inline flex array.     */
};

/**
 * @brief Descriptor for one managed Win32 thread plus its message queue.
 *
 * The trailing @c queue_items array is a C99 flexible array member. Memory
 * for the descriptor is obtained from @c gsys_Malloc with size
 * `sizeof(gsys_thread) + capacity * sizeof(gsys_thread_queue_item)`, which
 * matches the original allocator's `80 + 4 * capacity` arithmetic.
 */
struct gsys_thread {
    int                    index;                       /**< Assigned 1-based ID.          */
    char                   priority;                    /**< @ref gsys_thread_priority.   */
    char                   state;                       /**< @ref gsys_thread_state.      */
    char                   reserved_06;                 /**< Unused.                       */
    char                   reserved_07;                 /**< Unused.                       */
    LPTHREAD_START_ROUTINE start_routine;               /**< Win32 start-routine pointer. */
    int                    stack_size;                  /**< Win32 stack size argument.   */
    struct gsys_thread    *next_thread;                 /**< Next node in global list.    */
    struct gsys_thread_queue queue;                     /**< Owned message queue.         */
    HANDLE                 semaphore_access;            /**< Serialises queue edits.      */
    HANDLE                 semaphore_message;           /**< Counts pending messages.     */
    char                   sem_name_access[GSYS_THREAD_SEM_NAME_SIZE];
    char                   sem_name_message[GSYS_THREAD_SEM_NAME_SIZE];
    HANDLE                 handle;                      /**< Win32 thread handle.         */
    DWORD                  thread_id_win32;             /**< Win32 thread id.             */
#ifdef _MSC_VER
#  pragma warning(push)
#  pragma warning(disable: 4200) /* zero-sized array: accepted C99 feature. */
#endif
    struct gsys_thread_queue_item queue_items[];        /**< Flex array: capacity slots.  */
#ifdef _MSC_VER
#  pragma warning(pop)
#endif
};
/* No sizeof guard: this record ends in a true C99 flexible array, so sizeof is
 * the 80-byte header alone while the decompiler reports 84 -- the decompiler typed the first slot of
 * the inline queue_items array as an `int` and counted it. The invariant that
 * matters is where the array starts, which gsys_CreateThread relies on when it
 * allocates sizeof(header) + capacity*sizeof(item) and points queue.items at it. */
_Static_assert(offsetof(struct gsys_thread, queue_items) == 0x50,
               "gsys_thread.queue_items must start at +0x50");

/* Layout sanity -- guard against regressions. */
_Static_assert(sizeof(struct gsys_thread_queue_item) == 0x04,
               "gsys_thread_queue_item size changed.");
_Static_assert(sizeof(struct gsys_thread_queue) == 0x14,
               "gsys_thread_queue size changed.");
_Static_assert(offsetof(struct gsys_thread, queue_items) == 0x50,
               "gsys_thread header size must remain 80 bytes (flex array follows).");
