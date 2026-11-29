/**
 * @file device.h
 * @brief Device-layer dispatchers -- RegisterDevice + DetectDevices +
 *        PollAll.
 *
 * @c input_DetectDevices_5861B0 dispatches to DetectMouse /
 * DetectJoysticks / DetectKeyboard; @c input_PollAll_586180 chains
 * PollActiveKeys, PollJoysticks, PollKeyboard and PollMouse.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "input/types.h"

/**
 * @brief Register a state buffer for one device type.
 * @param deviceType 2 joystick (di_joystick_state[4], active flags cleared), 3 keyboard (raw scan-code
 *       buffer, buffer[0] cleared), 4 mouse (input_mouse_state, dataReady cleared); 1 is a vestigial
 *       path. Only the low byte is used; other values return false.
 * @param stateBuffer Caller-owned buffer whose layout depends on deviceType.
 * @return true for a keyboard or mouse registration, and for a joystick registration while at least one
 *         joystick is enumerated; false otherwise.
 */
bool input_RegisterDevice_5860F0(uint8_t deviceType, void *stateBuffer);

/**
 * @brief Fill a caller-owned input_device_info with mouse, up to 4 joysticks and keyboard detection
 *        results.
 * @param info Caller-owned buffer (1574 bytes).
 * @return Always true.
 * @details Delegates to input_DetectMouse_585C60 (+0x000), input_DetectJoysticks_585990 (+0x104) and
 *          input_DetectKeyboard_585F80 (+0x524), in that order.
 */
bool input_DetectDevices_5861B0(struct input_device_info *info);

/**
 * @brief Set the force-feedback lock flag; stops the pending effects on an unlocked -> locked
 *        transition.
 * @param locked Non-zero locks force feedback.
 * @return Always 1.
 */
char __fastcall input_SetForceFeedbackLock_5861E0(char locked);

/**
 * @brief Per-frame input poll: a short-circuit chain, not a fan-out.
 * @return Result of the last poll reached in the chain (callers ignore it).
 * @details input_PollActiveKeys(); then input_PollJoysticks() (0 when no joystick buffer is registered)
 *          gates input_PollKeyboard(), which gates input_PollMouse().
 */
bool input_PollAll_586180(void);

#ifdef __cplusplus
}
#endif
