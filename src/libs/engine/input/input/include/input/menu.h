/**
 * @file menu.h
 * @brief Menu-button aggregator.
 *
 * Functions consumed by the front-end menu navigation path.
 * Aggregate joystick + keyboard + mouse current-frame state into a
 * single N64-style bitmask (A / B / Z / START / C-buttons / four
 * directions); see input_PollMenuButtons_43E5A7.
 *
 * Original source file: input.c (binary).
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Return a controller's rising-edge (just-pressed) button mask.
 * @param controllerIndex Controller slot 0..3.
 * @return @c game_ButtonsPressed_647CF8[controllerIndex].
 */
int input_GetButtonsPressed_43E4BE(uint8_t controllerIndex);

/**
 * @brief Clear @p clearMask from a controller's just-pressed mask.
 * @param controllerIndex Controller slot 0..3.
 * @param clearMask Bits to clear.
 */
void input_ClearButtonsPressed_43E500(uint8_t controllerIndex, int clearMask);

/**
 * @brief Guarded wrapper: returns 0 when @c input_Locked_704246 is set, otherwise tail-calls @c
 *        input_PollMenuButtons_43E5A7.
 * @param controllerIndex Controller slot 0..3. Forwarded to input_PollMenuButtons_43E5A7, which
 *       overwrites the argument slot with the preferred joystick before reading it, so every slot polls
 *       the same devices.
 * @return Menu-action bitmask (0 while locked).
 */
unsigned int input_GetMenuButtons_43E4D2(uint8_t controllerIndex);

/**
 * @brief Aggregate the current frame's joystick + keyboard + mouse
 *        state into a unified menu-action bitmask.
 *
 * @param controllerIndex Ignored (the preferred joystick is polled).
 * @return Bitmask: 0x8000 A, 0x4000 B, 0x2000 Z, 0x1000 START,
 *         8 C-up, 4 C-down, 2 C-left, 1 C-right, 0x100000 DOWN,
 *         0x200000 UP, 0x400000 RIGHT, 0x800000 LEFT. Joystick
 *         forward / mouse up map to DOWN (flight-stick inversion);
 *         keyboard arrows map conventionally.
 *
 * Original: input.c
 */
unsigned int input_PollMenuButtons_43E5A7(uint8_t controllerIndex);

/**
 * @brief Read the preferred joystick's analog X axis, scaled by 1/1024 (about -1.0 .. +1.0).
 * @param controllerIndex Ignored (the preferred joystick is read).
 * @return Normalized X deflection; feeds the frontend menu analog cursor.
 */
double input_GetJoystickAxisX_43E932(uint8_t controllerIndex);

/**
 * @brief Read the preferred joystick's normalized analog Y axis.
 * @param controllerIndex Ignored (the preferred joystick is read).
 * @return Normalized analog Y deflection of the preferred joystick.
 */
double input_GetJoystickAxisY_43E969(uint8_t controllerIndex);

/**
 * @brief Polls until no menu button of the controller is held.
 */
void input_WaitMenuButtonsReleased_43E52A(uint8_t controllerIndex);

/**
 * @brief Menu X axis as float (0 while locked).
 */
float input_GetMenuAxisX_43E54B(uint8_t controllerIndex);

/**
 * @brief Menu Y axis as float (0 while locked).
 */
float input_GetMenuAxisY_43E579(uint8_t controllerIndex);

#ifdef __cplusplus
}
#endif
