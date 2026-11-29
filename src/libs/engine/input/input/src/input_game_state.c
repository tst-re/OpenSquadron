/**
 * @file input_game_state.c
 * @brief Pro-tem storage for the game-side state buffers + the
 *        @c preferredJoystick mirror. Relocate to game.lib when
 *        that milestone lands.
 *
 * Original source file: synthesised at port time -- the binary
 * owns these in scattered game-side BSS regions (@c 0x7048C0 /
 * @c 0x704980 / @c 0x7041F0 / @c 0x64AED4).
 */

#include "input/game_state.h"

struct di_joystick_state input_JoystickStates_7048C0[4];
/* Full input_keyboard_state overlay (active + buttons[256] + eventCount +
 * events[64]); the DI keyboard poll drains the WndProc queue into events[]
 * through di_KeyboardStatePtr_6DEDE4, so this MUST cover the whole struct. */
uint8_t                  game_KeyboardState_704980[sizeof(struct input_keyboard_state)];
struct input_mouse_state game_MouseState_7041F0;
uint8_t                  input_PreferredJoystick_64AED4_Mirror;
