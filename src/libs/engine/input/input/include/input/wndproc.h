/**
 * @file wndproc.h
 * @brief Win32 message-pump seam for the input library (M9.2).
 *
 * @c input_HandleKeyEvent should be called from the top-level
 * @c WindowProc on @c WM_KEYDOWN / @c WM_KEYUP (and potentially
 * @c WM_{L,R,M}BUTTON{DOWN,UP} on hosts that funnel mouse events
 * through the same queue).
 *
 * The binary's wiring: @c app_MainWndProc (boot.lib, future M11) on
 * a key message builds a @c (data, code, flags) triple and calls
 * this function. The event is appended to a shared 64-entry ring
 * buffer, protected by a critical section, and drained into the
 * registered @c input_keyboard_state buffer on the next
 * @c input_PollKeyboard.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Append one keyboard / mouse event to the shared queue.
 *
 * No-op if the queue is full (64 entries) or disabled (the master
 * @c di_EventQueueEnabled flag is cleared on startup until
 * @c input_Init_586050 completes the keyboard bring-up).
 *
 * Safe to call from any thread -- the critical section lives in
 * the input library.
 *
 * @param data   Virtual-key code (wParam).
 * @param code   Scan code plus extended-key bit ((lParam >> 16) & 0x1FF).
 * @param flags  Key-down flag (1 = key down, 0 = key up); the drained
 *               event carries it as 0x200 in its @c code.
 *
 * Original: input.c
 */
void input_HandleKeyEvent(int data, int16_t code, int8_t flags);

#ifdef __cplusplus
}
#endif
