/**
 * @file keyboard.h
 * @brief Public keyboard surface for the input library.
 *
 * The keyboard device is brought up inside @c input_Init_586050 -- there is
 * no separate public @c di_InitKeyboard entry point. Consumers
 * interact with keyboard state in two ways:
 *
 *   1. Register a state buffer (@c input_keyboard_state, see
 *      @c input/types.h) via @c input_RegisterDevice_5860F0 with
 *      @c INPUT_DEVICE_TYPE_KEYBOARD (= 3). @c input_PollAll_586180 (or the
 *      internal @c input_PollKeyboard sub-call) fills that buffer
 *      every frame.
 *
 *   2. Forward @c WM_KEY{DOWN,UP} messages via
 *      @c input_HandleKeyEvent (declared in @c input/wndproc.h);
 *      those events are drained into the registered state buffer's
 *      @c events[] ring on each poll.
 *
 * No helper / translation functions live here -- the higher-level
 * VK -> game-code mapping, modifier handling, and ASCII feed live in
 * the @c rogueKeyboard_* namespace (@c rogue.lib).
 */

#pragma once

#include "input/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* No entry points of its own; this header carries the keyboard-specific
 * docs. */

#ifdef __cplusplus
}
#endif
