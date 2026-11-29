/**
 * @file input_keyboard.c
 * @brief DirectInput keyboard device -- init, acquire, poll, detect.
 *
 * Ports four function bodies verbatim from the binary:
 *   - di_InitKeyboard_585CF0       create / format / coop-level /
 *                                   device-info. ALSO initialises
 *                                   the shared event queue (critical
 *                                   section + head counter + enable
 *                                   flag). Does NOT call
 *                                   GetCapabilities -- keyboards
 *                                   expose no useful DIDEVCAPS.
 *   - input_AcquireKeyboard_585EF0 Acquire() wrapper.
 *   - input_PollKeyboard_585DB0    GetDeviceState(256) + per-DIK
 *                                   pressed-bit copy + event-queue
 *                                   drain under the critical section.
 *   - input_DetectKeyboard_585F80  DIDEVTYPEKEYBOARD_* subtype map
 *                                   (13 cases) + name copy. No
 *                                   button-count (no caps).
 *
 * Uses the SDK @c c_dfDIKeyboard from @c dinput.lib directly --
 * see input_mouse.c's header comment for the data-format rationale.
 *
 * Original source file: input.c (binary).
 */

#include <string.h>

#include "boot/log.h"

#include "input/keyboard.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Global storage                                                     */
/* ------------------------------------------------------------------ */

LPDIRECTINPUTDEVICEA di_KeyboardDevice_7BED7C;
DIDEVICEINSTANCE_DX3A di_KeyboardDeviceInfo_7BED80;
uint8_t              di_KeyboardInitialized_7BEFB0;
uint8_t              di_KeyboardAcquired_7BEFB1;

struct input_keyboard_state *di_KeyboardStatePtr_6DEDE4;

/* Shared event queue (owned by keyboard init). */
CRITICAL_SECTION di_EventCriticalSection_6DE5B0;
uint8_t          di_EventQueueHead_6DEDE0;
uint8_t          di_EventQueueEnabled_6DEDE8;
struct di_event  di_EventBuffer_6DEBD8[64];

/* [WINDOWED-DEV] 1 = acquire the keyboard with DISCL_BACKGROUND instead of the
 * binary's DISCL_FOREGROUND, so the device stays acquired when the WS_POPUP
 * render window is not the foreground window and input_PollKeyboard keeps
 * draining the WM event buffer every frame. The app sets this from
 * d3d_WindowedMode_dev before input_Init_586050; owning it here avoids link-dragging
 * d3d.lib into the input tests / wrapper. Default 0 = faithful fullscreen. */
int input_WindowedKeyboardCoop_dev = 0;

/* ------------------------------------------------------------------ */
/*  di_InitKeyboard_585CF0                                              */
/* ------------------------------------------------------------------ */

/** @brief Create the DirectInput keyboard device and enable the shared event queue (only after
 *  GetDeviceInfo succeeds). */
void di_InitKeyboard_585CF0(void) {
    HWND hwnd;

    di_KeyboardInitialized_7BEFB0 = 0;
    di_KeyboardStatePtr_6DEDE4    = NULL;

    if (di_Interface_7ACFA0 == NULL) {
        return;
    }

    hwnd = input_GetAppWindow();

    if (di_Interface_7ACFA0->lpVtbl->CreateDevice(
            di_Interface_7ACFA0,
            &GUID_SysKeyboard,
            &di_KeyboardDevice_7BED7C,
            NULL) < 0) {
        return;
    }
    if (di_KeyboardDevice_7BED7C->lpVtbl->SetDataFormat(
            di_KeyboardDevice_7BED7C,
            &c_dfDIKeyboard) < 0) {
        return;
    }
    /* [WINDOWED-DEV] The binary uses DISCL_FOREGROUND, which is correct for the
     * exclusive-fullscreen window: DirectInput auto-unacquires a FOREGROUND
     * device whenever its window is not the foreground window. In windowed-dev
     * the render window is a WS_POPUP that does not reliably hold foreground
     * activation, so the keyboard device keeps getting unacquired -> every
     * input_PollKeyboard bails at the GetDeviceState guard BEFORE draining the
     * WM di_EventBuffer -> keystrokes only register while the mouse is moving
     * over the window (which momentarily re-activates it). Acquiring with
     * DISCL_BACKGROUND keeps the device acquired regardless of focus so the
     * WM event buffer drains every frame. Faithful fullscreen keeps FOREGROUND. */
    {
        /* Owned by input.lib (set by the app from d3d_WindowedMode_dev before
         * input_Init_586050) so the keyboard TU does not link-drag d3d.lib into the
         * input tests / wrapper. */
        DWORD coopLevel = input_WindowedKeyboardCoop_dev
                            ? (DISCL_BACKGROUND | DISCL_NONEXCLUSIVE)
                            : (DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
        if (di_KeyboardDevice_7BED7C->lpVtbl->SetCooperativeLevel(
                di_KeyboardDevice_7BED7C,
                hwnd,
                coopLevel) < 0) {
            return;
        }
    }

    /* The SDK prototype takes LPDIDEVICEINSTANCEA (580 bytes); the binary
     * passes a 560-byte DX3-layout record with dwSize = 560, which DirectInput
     * accepts, so the record is cast. */
    di_KeyboardDeviceInfo_7BED80.dwSize = sizeof(DIDEVICEINSTANCE_DX3A);
    if (di_KeyboardDevice_7BED7C->lpVtbl->GetDeviceInfo(
            di_KeyboardDevice_7BED7C,
            (LPDIDEVICEINSTANCEA)&di_KeyboardDeviceInfo_7BED80) < 0) {
        return;
    }

    di_KeyboardInitialized_7BEFB0 = 1;
    di_KeyboardAcquired_7BEFB1    = 1;

    /* Shared queue bring-up (only reachable after full device
     * bring-up succeeds). */
    InitializeCriticalSection(&di_EventCriticalSection_6DE5B0);
    di_EventQueueHead_6DEDE0    = 0;
    di_EventQueueEnabled_6DEDE8 = 1;
    app_LogMessage_587A10("Keyboard detected and initialized.");
}

/* ------------------------------------------------------------------ */
/*  input_AcquireKeyboard_585EF0                                        */
/* ------------------------------------------------------------------ */

/** @brief Acquire the keyboard device; non-zero on success. */
int input_AcquireKeyboard_585EF0(void) {
    /* Deviation: NULL guard the binary lacks (it calls through the
     * device pointer unconditionally). */
    if (di_KeyboardDevice_7BED7C == NULL) {
        return 0;
    }
    return di_KeyboardDevice_7BED7C->lpVtbl->Acquire(di_KeyboardDevice_7BED7C) == DI_OK;
}

/* ------------------------------------------------------------------ */
/*  input_PollKeyboard_585DB0                                           */
/* ------------------------------------------------------------------ */

/** @brief Poll the keyboard: key states into buttons[], then drain the event buffer into the registered
 *  state (key-down sets 0x200 in code); always returns 1. */
int input_PollKeyboard_585DB0(void) {
    uint8_t state[256];
    int acquireOk;
    int i;
    int count;

    if (di_KeyboardStatePtr_6DEDE4 == NULL) {
        return 1;
    }
    di_KeyboardStatePtr_6DEDE4->active = 0;
    if (!di_KeyboardInitialized_7BEFB0) {
        return 1;
    }
    if (di_KeyboardAcquired_7BEFB1) {
        acquireOk = input_AcquireKeyboard_585EF0();
        di_KeyboardAcquired_7BEFB1 = (uint8_t)!acquireOk;
        if (!acquireOk) {
            return 1;
        }
    }

    if (di_KeyboardDevice_7BED7C->lpVtbl->GetDeviceState(
            di_KeyboardDevice_7BED7C,
            sizeof state,
            state) != DI_OK) {
        di_KeyboardAcquired_7BEFB1 = (uint8_t)!input_AcquireKeyboard_585EF0();
        return 1;
    }

    for (i = 0; i < 256; ++i) {
        di_KeyboardStatePtr_6DEDE4->buttons[i] = (uint8_t)((state[i] >> 7) & 1u);
    }
    di_KeyboardStatePtr_6DEDE4->active = 1;

    EnterCriticalSection(&di_EventCriticalSection_6DE5B0);
    count = di_EventQueueHead_6DEDE0;
    di_KeyboardStatePtr_6DEDE4->eventCount = (uint8_t)count;
    for (i = 0; i < count; ++i) {
        di_KeyboardStatePtr_6DEDE4->events[i].data = di_EventBuffer_6DEBD8[i].data;
        /* 0x200 in the drained .code marks a key-down event; the
         * drained .flags / ._pad bytes are left untouched. */
        di_KeyboardStatePtr_6DEDE4->events[i].code =
            (int16_t)(di_EventBuffer_6DEBD8[i].code
                    | (di_EventBuffer_6DEBD8[i].flags ? 0x200 : 0));
    }
    di_EventQueueHead_6DEDE0 = 0;
    LeaveCriticalSection(&di_EventCriticalSection_6DE5B0);

    return 1;
}

/* ------------------------------------------------------------------ */
/*  input_DetectKeyboard_585F80                                         */
/* ------------------------------------------------------------------ */

/** @brief Fill an input_keyboard_info (subtype 0..12, product name; no button count). */
void input_DetectKeyboard_585F80(struct input_keyboard_info *info) {
    if (!di_KeyboardInitialized_7BEFB0) {
        info->present = 0;
        return;
    }

    switch ((di_KeyboardDeviceInfo_7BED80.dwDevType >> 8) & 0xFF) {
    case  0: /* DIDEVTYPEKEYBOARD_UNKNOWN     */ info->subtype = -1; break;
    case  1: /* DIDEVTYPEKEYBOARD_PCXT        */ info->subtype =  0; break;
    case  2: /* DIDEVTYPEKEYBOARD_OLIVETTI    */ info->subtype =  1; break;
    case  3: /* DIDEVTYPEKEYBOARD_PCAT        */ info->subtype =  2; break;
    case  4: /* DIDEVTYPEKEYBOARD_PCENH       */ info->subtype =  3; break;
    case  5: /* DIDEVTYPEKEYBOARD_NOKIA1050   */ info->subtype =  4; break;
    case  6: /* DIDEVTYPEKEYBOARD_NOKIA9140   */ info->subtype =  5; break;
    case  7: /* DIDEVTYPEKEYBOARD_NEC98       */ info->subtype =  6; break;
    case  8: /* DIDEVTYPEKEYBOARD_NEC98LAPTOP */ info->subtype =  7; break;
    case  9: /* DIDEVTYPEKEYBOARD_NEC98106    */ info->subtype =  8; break;
    case 10: /* DIDEVTYPEKEYBOARD_JAPAN106    */ info->subtype =  9; break;
    case 11: /* DIDEVTYPEKEYBOARD_JAPANAX     */ info->subtype = 10; break;
    case 12: /* DIDEVTYPEKEYBOARD_J3100       */ info->subtype = 11; break;
    default:
        break;
    }

    strncpy(info->name, di_KeyboardDeviceInfo_7BED80.tszProductName, 255);
    info->name[255] = 0;
    info->present   = 1;
}

/* ------------------------------------------------------------------ */
/*  di_ShutdownKeyboard_585DA0                                         */
/* ------------------------------------------------------------------ */

/** @brief Release the keyboard device. */
void di_ShutdownKeyboard_585DA0(void) {
    (void)di_KeyboardDevice_7BED7C->lpVtbl->Release(di_KeyboardDevice_7BED7C);
}
