/**
 * @file mouse.h
 * @brief Public mouse surface for the input library (M9.2).
 *
 * The mouse device is brought up inside @c input_Init_586050; there is no
 * separate public @c di_InitMouse entry point. Consumers attach to
 * mouse state by registering an @c input_mouse_state buffer via
 * @c input_RegisterDevice_5860F0 with @c INPUT_DEVICE_TYPE_MOUSE (= 4) --
 * the 16-byte struct's layout is defined in @c input/types.h.
 *
 * @c input_PollAll_586180 (or the internal @c input_PollMouse) fills that
 * buffer every frame:
 *   - @c delta.{x,y,z}  = DIMOUSESTATE relative-axis values
 *   - @c buttons         = packed high bits of the 4 DIMOUSESTATE
 *                          button bytes (bit 0 = button 0 down)
 *   - @c dataReady       = 1 on a successful poll, 0 on skip
 */

#pragma once

#include "input/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* No new entry points vs M9.1 umbrella. This header exists as the
 * public attach-point for mouse-specific docs + a future
 * milestone's additions (e.g. cursor clipping helpers). */

#ifdef __cplusplus
}
#endif
