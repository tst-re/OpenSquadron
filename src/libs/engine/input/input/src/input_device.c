/**
 * @file input_device.c
 * @brief Device-registration + detection + per-frame poll
 *        dispatchers.
 *
 * Ports 4 function bodies verbatim from @c input.c:
 *   - @c input_RegisterDevice_5860F0 -- switch on deviceType.
 *   - @c input_DetectDevices_5861B0  -- pure dispatcher.
 *   - @c input_SetForceFeedbackLock_5861E0 -- FF lock setter.
 *   - @c input_PollAll_586180        -- short-circuit chain.
 *
 * 9.2 status: keyboard + mouse sub-calls are now real bodies
 * (see @c input_keyboard.c / @c input_mouse.c). Joystick + FF
 * stay stubbed until 9.3.
 *
 * Original source file: input.c (binary).
 */

#include <string.h>

#include "input/device.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Global storage                                                     */
/* ------------------------------------------------------------------ */

struct input_device_info input_DeviceInfo_704280;
/* input_Locked_704246 is game_LevelState_704220.inputLocked (game/level_state.h). */
uint8_t                  input_FFLocked_7ACFA8;

/* Per-type state-buffer pointers written by input_RegisterDevice_5860F0.
 * Post-M9.2 naming -- the pointers at these addresses hold what
 * the names claim (keyboard pointer -> keyboard scan buffer; mouse
 * pointer -> mouse state). Definition lives here so the type-2
 * joystick branch can stash its pointer alongside. */
void   *di_JoystickState_6DEDD8;  /* di_joystick_state[4] buffer */
uint8_t di_JoystickCount_7ACFA9;  /* written by di_EnumJoysticksCallback_585320 */

/* ------------------------------------------------------------------ */
/*  input_RegisterDevice_5860F0                                               */
/* ------------------------------------------------------------------ */

bool input_RegisterDevice_5860F0(uint8_t deviceType, void *stateBuffer) {
    char *p;
    int   i;
    bool  result = false;

    switch (deviceType) {
    case INPUT_DEVICE_TYPE_VESTIGIAL:
        /* Vestigial path: memset 24 bytes, then byte-clear at
         * offsets +4 / +10 / +16 / +22 (stride 6, 4 iterations).
         * No caller in the shipped binary. Preserve verbatim. */
        memset(stateBuffer, 0, 24);
        p = (char *)stateBuffer + 4;
        for (i = 0; i < 4; ++i) {
            *p = 0;
            p += 6;
        }
        result = false;
        break;

    case INPUT_DEVICE_TYPE_JOYSTICK:
        di_JoystickState_6DEDD8 = stateBuffer;
        /* Clear the .active byte (+0x1A) of all 4 joystick slots. */
        for (i = 0; i < 4; ++i) {
            ((struct di_joystick_state *)stateBuffer)[i].active = 0;
        }
        result = (di_JoystickCount_7ACFA9 != 0);
        break;

    case INPUT_DEVICE_TYPE_KEYBOARD:
        /* Caller passes an @c input_keyboard_state buffer; clear
         * @c .active at offset 0. */
        di_KeyboardStatePtr_6DEDE4 = (struct input_keyboard_state *)stateBuffer;
        *(char *)stateBuffer = 0;
        result = true;
        break;

    case INPUT_DEVICE_TYPE_MOUSE:
        /* Caller passes an @c input_mouse_state buffer (16 B);
         * clear @c .dataReady at offset +13. */
        di_MouseStatePtr_6DEDDC = (struct input_mouse_state *)stateBuffer;
        ((char *)stateBuffer)[13] = 0;
        result = true;
        break;

    default:
        result = false;
        break;
    }

    return result;
}

/* ------------------------------------------------------------------ */
/*  input_DetectDevices_5861B0                                                */
/* ------------------------------------------------------------------ */

bool input_DetectDevices_5861B0(struct input_device_info *info) {
    input_DetectMouse_585C60(&info->mouse);
    input_DetectJoysticks_585990(info->joystick);
    input_DetectKeyboard_585F80(&info->keyboard);
    return true;
}

/* ------------------------------------------------------------------ */
/*  input_SetForceFeedbackLock_5861E0                                         */
/* ------------------------------------------------------------------ */

char __fastcall input_SetForceFeedbackLock_5861E0(char locked) {
    if (!input_FFLocked_7ACFA8 && locked)
        input_StopPendingFFEffectsForLock_586200();
    input_FFLocked_7ACFA8 = (uint8_t)locked;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  input_PollAll_586180                                                      */
/* ------------------------------------------------------------------ */

bool input_PollAll_586180(void) {
    bool result;

    input_PollActiveKeys_584ED0();
    result = input_PollJoysticks_585770();
    if (result) {
        result = input_PollKeyboard_585DB0();
        if (result) {
            result = input_PollMouse_585B80();
        }
    }
    return result;
}

/* M9.3 -- joystick + FF + active-key bodies are now real (in
 * input_joystick.c / input_ff.c). The 9.2 stubs that lived here
 * have been removed; @c input_PollAll_586180 above now reaches into the
 * full polling chain. */
