/**
 * @file input_wndproc.c
 * @brief Win32 message-pump entry for keyboard / mouse events.
 *
 * Ports one function body from the binary:
 *   - input_HandleKeyEvent_585F10  append (data, code, flags) to
 *                                   the shared 64-entry event ring
 *                                   under @c di_EventCriticalSection.
 *                                   No-op when the master enable
 *                                   flag is clear or the ring is
 *                                   full.
 *
 * Original source file: input.c (binary).
 */

#include "input/wndproc.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Public entry point (via input/wndproc.h)                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Thin wrapper routing the public name to the internal
 *        address-suffixed body.
 *
 * Keeps the exported symbol stable across future renames, and lets
 * boot.lib / app.lib call @c input_HandleKeyEvent without pulling
 * in the internal header.
 */
void input_HandleKeyEvent(int data, int16_t code, int8_t flags) {
    input_HandleKeyEvent_585F10(data, code, flags);
}

/* ------------------------------------------------------------------ */
/*  input_HandleKeyEvent_585F10                                         */
/* ------------------------------------------------------------------ */

/** @brief Append a key event to di_EventBuffer_6DEBD8 under the critical section; dropped if the queue is disabled or full (head >= 64).
 *  Original: input.c */
void input_HandleKeyEvent_585F10(int data, int16_t code, int8_t flags) {
    int head;

    if (!di_EventQueueEnabled_6DEDE8) {
        return;
    }
    EnterCriticalSection(&di_EventCriticalSection_6DE5B0);
    head = di_EventQueueHead_6DEDE0;
    if (head < 64) {
        di_EventBuffer_6DEBD8[head].data  = data;
        di_EventBuffer_6DEBD8[head].code  = code;
        di_EventBuffer_6DEBD8[head].flags = flags;
        di_EventQueueHead_6DEDE0 = (uint8_t)(head + 1);
    }
    LeaveCriticalSection(&di_EventCriticalSection_6DE5B0);
}
