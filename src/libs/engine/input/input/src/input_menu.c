/**
 * @file input_menu.c
 * @brief Menu-button aggregator.
 *
 * Ports the bodies below + the interleaved @c input_ButtonOutputMap_5F13D0
 * rdata table verbatim:
 *   - input_GetButtonsPressed_43E4BE / input_ClearButtonsPressed_43E500
 *     -- accessors of the frontend just-pressed masks.
 *   - input_GetMenuButtons_43E4D2  -- guarded wrapper.
 *   - input_PollMenuButtons_43E5A7 -- full body.
 *   - input_GetJoystickAxisX_43E932 / input_GetJoystickAxisY_43E969.
 *
 * Aggregates the current frame's joystick + keyboard + mouse state
 * into a single N64-style bitmask used by the front-end menu
 * navigation: A 0x8000, B 0x4000, Z 0x2000, START 0x1000, C-up 8,
 * C-down 4, C-left 2, C-right 1, plus the direction bits DOWN
 * 0x100000, UP 0x200000, RIGHT 0x400000, LEFT 0x800000 (callers test
 * them together with the D-pad bits: UP 0x200800, DOWN 0x100400,
 * LEFT 0x800200, RIGHT 0x400100).
 *
 * Direction mapping:
 *   - Keyboard arrows are conventional: DIK_DOWN -> DOWN (0x100000),
 *     DIK_UP -> UP (0x200000).
 *   - Joystick and mouse vertical use the flight-stick inversion:
 *     stick forward (axisY < -256) and mouse moved up (delta.y < -30)
 *     -> DOWN (0x100000); the opposite directions -> UP (0x200000).
 *   - game_KeyboardState[0] is the active flag and
 *     game_KeyboardState[1 + dik] the per-DIK pressed byte.
 *   - Mouse axis paths use a 500 ms debounce re-arm so one sustained
 *     motion does not repeat menu navigations every frame.
 *
 * Constants: -256.0 / 256.0 (joystick thresholds), 500.0 (debounce
 * re-arm, ms), 30.0 (mouse threshold), 1024.0 (axis divisor).
 *
 * Cross-lib reads (game-side state) go through the
 * @c input/game_state.h public surface; canonical owners migrate
 * to @c game.lib in a future milestone.
 *
 * Original source file: input.c (binary).
 */

#include <math.h>
#include <stdint.h>

#include <windows.h>
#include <mmsystem.h>

#include "input/menu.h"
#include "input/device.h"
#include "input/game_state.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  rodata: interleaved (output, input) joystick-button pairs          */
/* ------------------------------------------------------------------ */

/**
 * @brief Joystick-button -> menu-bit pair table. 16 entries = 8
 *        @c (output_bit, button_mask) pairs.
 *
 * Original address: @c 0x5F13D0 (a single interleaved 16-int array).
 *
 * Layout: [out, in, out, in, ...].
 *   out 0x8000 / in 1   -- button 0 -> A
 *   out 0x4000 / in 2   -- button 1 -> B
 *   out 0x2000 / in 4   -- button 2 -> Z
 *   out 0x1000 / in 512 -- button 9 -> START
 *   out 8      / in 16  -- button 4 -> C-up
 *   out 4      / in 32  -- button 5 -> C-down
 *   out 2      / in 64  -- button 6 -> C-left
 *   out 1      / in 8   -- button 3 -> C-right
 */
static const int input_ButtonOutputMap_5F13D0[16] = {
    32768, 1, 16384, 2, 8192, 4, 4096, 512,
        8, 16,     4, 32,    2, 64,    1, 8
};

/* ------------------------------------------------------------------ */
/*  Mouse-debounce timer state                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Last @c timeGetTime() at which a mouse-X pulse was emitted
 *        (0 = armed). Re-armed once more than 500 ms have passed, so
 *        sustained mouse motion yields discrete menu navigations.
 *
 * Original address: @c 0x647D18.
 */
static int input_MouseDebounceX_647D18;

/**
 * @brief Same as X, for the Y axis. Original address: @c 0x647D1C.
 */
static int input_MouseDebounceY_647D1C;

/* ------------------------------------------------------------------ */
/*  input_GetButtonsPressed_43E4BE                                     */
/* ------------------------------------------------------------------ */

/** Per-controller just-pressed masks of the frontend, written by
 *  game_PollFrontendInput_43E424 (game.lib) and read through the two
 *  accessors below. Original address: 0x647CF8. */
int game_ButtonsPressed_647CF8[4] = {0, 0, 0, 0};

int input_GetButtonsPressed_43E4BE(uint8_t controllerIndex) {
    return game_ButtonsPressed_647CF8[controllerIndex];
}

/* ------------------------------------------------------------------ */
/*  input_GetMenuButtons_43E4D2                                        */
/* ------------------------------------------------------------------ */

unsigned int input_GetMenuButtons_43E4D2(uint8_t controllerIndex) {
    (void)controllerIndex;
    if (input_Locked_704246) {
        return 0;
    }
    return input_PollMenuButtons_43E5A7(controllerIndex);
}

/* ------------------------------------------------------------------ */
/*  input_ClearButtonsPressed_43E500                                   */
/* ------------------------------------------------------------------ */

void input_ClearButtonsPressed_43E500(uint8_t controllerIndex, int clearMask) {
    game_ButtonsPressed_647CF8[controllerIndex] &= ~clearMask;
}

/* ------------------------------------------------------------------ */
/*  input_PollMenuButtons_43E5A7                                       */
/* ------------------------------------------------------------------ */

unsigned int input_PollMenuButtons_43E5A7(uint8_t controllerIndex) {
    unsigned int  v8 = 0;
    unsigned      i;
    DWORD         now;
    const uint8_t pref = input_PreferredJoystick_64AED4_Mirror;

    (void)controllerIndex;

    /* ---- Joystick path ----------------------------------------- */
    if ((uint8_t)input_JoystickStates_7048C0[pref].active == 1) {
        for (i = 0; i < 16; i += 2) {
            if ((input_ButtonOutputMap_5F13D0[i + 1]
                 & input_JoystickStates_7048C0[pref].buttons) != 0) {
                v8 |= (unsigned int)input_ButtonOutputMap_5F13D0[i];
            }
        }
        if ((double)input_JoystickStates_7048C0[pref].axisX < -256.0) v8 |= 0x800000;  /* LEFT */
        if ((double)input_JoystickStates_7048C0[pref].axisX >  256.0) v8 |= 0x400000;  /* RIGHT */
        if ((double)input_JoystickStates_7048C0[pref].axisY < -256.0) v8 |= 0x100000;  /* forward -> DOWN */
        if ((double)input_JoystickStates_7048C0[pref].axisY >  256.0) v8 |= 0x200000;  /* back -> UP */
    }

    /* ---- Keyboard path ----------------------------------------- */
    if (game_KeyboardState_704980[0] == 1) {
        /* Binary reads raw byte offsets into game_KeyboardState_704980
         * (layout: [0]=active, [1+dik]=key state), i.e. offsets 29 / 157 /
         * 2 / 58 / 204 / 206 / 209 / 201 = DIK_RETURN(28) /
         * DIK_NUMPADENTER(156) / DIK_ESCAPE(1) / DIK_SPACE(57) /
         * DIK_LEFT(203) / DIK_RIGHT(205) / DIK_DOWN(208) / DIK_UP(200). */
        if (game_KeyboardState_704980[1 + 28] || game_KeyboardState_704980[1 + 156]) {
            v8 |= 0x8000;                                             /* ENTER / NUMPAD ENTER -> A */
        }
        if (game_KeyboardState_704980[1 +   1]) v8 |= 0x4000;         /* DIK_ESCAPE -> B */
        if (game_KeyboardState_704980[1 +  57]) v8 |= 0x000001;       /* DIK_SPACE -> C-right */

        if (game_KeyboardState_704980[1 + 203]) v8 |= 0x800000;       /* DIK_LEFT -> LEFT */
        if (game_KeyboardState_704980[1 + 205]) v8 |= 0x400000;       /* DIK_RIGHT -> RIGHT */
        if (game_KeyboardState_704980[1 + 208]) v8 |= 0x100000;       /* DIK_DOWN -> DOWN */
        if (game_KeyboardState_704980[1 + 200]) v8 |= 0x200000;       /* DIK_UP -> UP */
    }

    /* ---- Mouse path -------------------------------------------- */
    if (game_MouseState_7041F0.dataReady == 1) {
        if (game_MouseState_7041F0.buttons & 1) v8 |= 0x8000;   /* A */
        if (game_MouseState_7041F0.buttons & 2) v8 |= 0x4000;   /* B */

        /* Debounce re-arm after 500 ms. */
        if (input_MouseDebounceX_647D18 != 0) {
            now = timeGetTime();
            if (fabs((double)(now - (DWORD)input_MouseDebounceX_647D18)) > 500.0) {
                input_MouseDebounceX_647D18 = 0;
            }
        }
        if (input_MouseDebounceY_647D1C != 0) {
            now = timeGetTime();
            if (fabs((double)(now - (DWORD)input_MouseDebounceY_647D1C)) > 500.0) {
                input_MouseDebounceY_647D1C = 0;
            }
        }

        if (fabs((double)game_MouseState_7041F0.delta.x) > 30.0
            && input_MouseDebounceX_647D18 == 0) {
            input_MouseDebounceX_647D18 = (int)timeGetTime();
            if (game_MouseState_7041F0.delta.x < -30) {
                v8 |= 0x800000;
            } else if (game_MouseState_7041F0.delta.x > 30) {
                v8 |= 0x400000;
            }
        }
        if (fabs((double)game_MouseState_7041F0.delta.y) > 30.0
            && input_MouseDebounceY_647D1C == 0) {
            input_MouseDebounceY_647D1C = (int)timeGetTime();
            if (game_MouseState_7041F0.delta.y < -30) {
                v8 |= 0x100000;   /* mouse up -> DOWN */
            }
            if (game_MouseState_7041F0.delta.y > 30) {
                /* Binary's tail-return short-circuit. */
                return v8 | 0x200000;
            }
        }
    }

    return v8;
}

/* ------------------------------------------------------------------ */
/*  input_GetJoystickAxisX_43E932 / input_GetJoystickAxisY_43E969      */
/* ------------------------------------------------------------------ */

double input_GetJoystickAxisX_43E932(uint8_t controllerIndex) {
    (void)controllerIndex;
    return (double)input_JoystickStates_7048C0[input_PreferredJoystick_64AED4_Mirror].axisX
           / 1024.0;
}

double input_GetJoystickAxisY_43E969(uint8_t controllerIndex) {
    (void)controllerIndex;
    return (double)input_JoystickStates_7048C0[input_PreferredJoystick_64AED4_Mirror].axisY
           / 1024.0;
}

/* ------------------------------------------------------------------ */
/*  input_WaitMenuButtonsReleased_43E52A / input_GetMenuAxisX_43E54B / */
/*  input_GetMenuAxisY_43E579   (no callers in the executable)         */
/* ------------------------------------------------------------------ */

void input_WaitMenuButtonsReleased_43E52A(uint8_t controllerIndex) {
    while (input_GetMenuButtons_43E4D2(controllerIndex) & 0xFFFFu) {
        input_PollAll_586180();
    }
}

float input_GetMenuAxisX_43E54B(uint8_t controllerIndex) {
    float value;
    if (input_Locked_704246) {
        value = 0.0f;
    } else {
        value = (float)input_GetJoystickAxisX_43E932(controllerIndex);
    }
    return value;
}

float input_GetMenuAxisY_43E579(uint8_t controllerIndex) {
    float value;
    if (input_Locked_704246) {
        value = 0.0f;
    } else {
        value = (float)input_GetJoystickAxisY_43E969(controllerIndex);
    }
    return value;
}
