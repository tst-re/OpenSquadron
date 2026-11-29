/**
 * @file game_state.h
 * @brief Pro-tem game-side state buffers (registered with
 *        @c input_RegisterDevice_5860F0). Owned by input.lib until
 *        @c game.lib lands; relocate then.
 *
 * The binary owns these at @c 0x7048C0 / @c 0x704980 / @c 0x7041F0
 * (game.lib-adjacent). They are the buffers that input.lib's poll
 * machinery writes through the registered-pointer globals
 * (@c di_JoystickState_6DEDD8 / @c di_KeyboardStatePtr_6DEDE4 /
 * @c di_MouseStatePtr_6DEDDC).
 *
 * Exposed publicly so:
 *   - controller.lib can read joystick state (cluster-C bodies).
 *   - InputDemo can register them via @c input_RegisterDevice_5860F0 and
 *     display the polled values.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "input/types.h"

/**
 * @brief Joystick state array. 4 slots * 28 B (@c di_joystick_state).
 *        Original address: @c 0x7048C0. decompiler module: input.
 *
 * The DirectInput joystick poll (input.lib) writes through the
 * pointer registered via @c input_RegisterDevice_5860F0 type 2;
 * controller.lib + input menu paths + rogue.lib read the same
 * storage. Single canonical symbol -- do not re-alias.
 */
extern struct di_joystick_state input_JoystickStates_7048C0[4];

/**
 * @brief Game-side keyboard state buffer. Overlays the full
 *        @c input_keyboard_state layout (active flag + 256 DIK
 *        pressed-bits + eventCount + drained @c events[64]).
 *        Original address: @c 0x704980.
 *
 * Declared as a raw byte array (not the struct) because the
 * binary's many consumers (controller bindings, input_PollMenu*,
 * rogueKeyboard_Update) index it both as bytes @c [vk+1] and as
 * the struct overlay -- the registered DI keyboard pointer
 * (@c di_KeyboardStatePtr_6DEDE4) casts this same memory to
 * @c input_keyboard_state* and the per-frame poll drains the
 * WndProc event queue into @c events[]. The array MUST be at
 * least @c sizeof(struct input_keyboard_state) so those drained
 * writes stay in bounds.
 */
extern uint8_t game_KeyboardState_704980[]; /* sizeof(struct input_keyboard_state) */

/**
 * @brief Per-controller just-pressed masks of the frontend (int[4]),
 *        filled by game_PollFrontendInput_43E424 (game.lib); storage in
 *        input_menu.c.
 *        Original address: @c 0x647CF8.
 */
extern int game_ButtonsPressed_647CF8[4];

/**
 * @brief Game-side mouse state. 16 bytes.
 *        Original address: @c 0x7041F0.
 */
extern struct input_mouse_state game_MouseState_7041F0;

/**
 * @brief Mirror of @c controller_DemoState_64AEC0.preferredJoystick
 *        (M9.3.0 absorbed the former @c input_PreferredJoystick_64AED4
 *        standalone byte). Written by
 *        @c controller_SelectPreferredJoystick_468F07; read by
 *        @c input_PollMenuButtons_43E5A7. Default 0.
 *
 * Keeping the mirror at the input.lib layer avoids a reverse
 * @c input -> @c controller dependency (the canonical lives in the
 * controller_demo_state struct on the controller side).
 */
extern uint8_t input_PreferredJoystick_64AED4_Mirror;

#ifdef __cplusplus
}
#endif
