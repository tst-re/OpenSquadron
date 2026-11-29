/**
 * @file input_joystick.c
 * @brief DirectInput joystick subsystem -- enumerate / acquire /
 *        poll / detect / shutdown (M9.3).
 *
 * Ports six function bodies + one new accessor:
 *   - di_InitJoystick_585700           EnumDevices(JOYSTICK).
 *   - di_EnumJoysticksCallback_585320  Per-joystick: CreateDevice ->
 *                                       QueryInterface(IID_IDirectInputDevice2A) ->
 *                                       SetDataFormat(c_dfDIJoystick) ->
 *                                       SetCooperativeLevel(EXCLUSIVE|BACKGROUND) ->
 *                                       SetProperty(RANGE +-1024) ->
 *                                       SetProperty(DEADZONE 512) per axis ->
 *                                       SetProperty(AUTOCENTER) ->
 *                                       di_InitJoystickFF.
 *   - input_AcquireJoystick_585970     Re-acquire wrapper.
 *   - input_PollJoysticks_585770       Per-frame Poll + GetDeviceState.
 *   - input_DetectJoysticks_585990     Fill input_joystick_info[4].
 *   - di_ShutdownJoysticks_585730      Release FF + device per slot.
 *   - input_GetJoystickGuidInstance_585320 NEW: opaque GUID accessor
 *                                       for controller.lib (M9.3.0).
 *
 * Verbatim port of the binary's quirks:
 *   - Cooperative level is @c 0x9 = @c DISCL_EXCLUSIVE|DISCL_BACKGROUND
 *     (NOT FOREGROUND|EXCLUSIVE -- common doc misconception).
 *   - Deadzone is 512 (5.12 percent of the 10000-unit scale), NOT 50%.
 *   - Both v1 (LPDIRECTINPUTDEVICEA) and v2 (LPDIRECTINPUTDEVICE2A)
 *     pointers are kept; v1 is NOT released after QI.
 *   - Error path during enumeration releases v1 but leaks v2 if QI
 *     succeeded; preserved verbatim for fidelity.
 *
 * Original source file: input.c (binary).
 */

#include <string.h>

#include "boot/app_state.h"
#include "boot/log.h"

#include "input/joystick.h"
#include "input/game_state.h"        /* struct di_joystick_state */
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Global storage                                                     */
/* ------------------------------------------------------------------ */

struct di_joystick_data di_JoystickData_7ACFAC[4];

/* di_JoystickCount_7ACFA9 is defined in input_device.c (9.2 storage
 * placeholder); it gains writers here. */

/* M11.1: input_FFSettings_AppMirror deleted. The canonical source is
 * app_Settings_7905C8->graphics.forceFeedback (boot.lib). The helper
 * below NULL-guards the read so test contexts (where settings haven't
 * been parsed yet) see the same default-0 behaviour the mirror used
 * to provide.
 *
 * Bit layout (matches binary):
 *   bit 0 = FF disabled
 *   bit 1 = auto-center enabled
 */
static uint32_t input_GetFFSettings(void) {
    return app_Settings_7905C8 != NULL
        ? app_Settings_7905C8->graphics.forceFeedback
        : 0u;
}

/* ------------------------------------------------------------------ */
/*  di_EnumJoysticksCallback_585320                                    */
/* ------------------------------------------------------------------ */

/** @brief EnumDevices callback: create and configure a joystick (exclusive|background, deadzone 512),
 *  up to 4; always continues. */
static BOOL CALLBACK di_EnumJoysticksCallback_585320(
    LPCDIDEVICEINSTANCEA lpddi,
    LPVOID               pvRef)
{
    LPDIRECTINPUTDEVICEA  inputDevice = NULL;
    LPDIRECTINPUTDEVICE2A device      = NULL;
    DIPROPRANGE           propRange;
    DIPROPDWORD           propDword;
    int16_t               axisMask;
    DWORD                 slot;

    (void)pvRef;

    if ((unsigned)di_JoystickCount_7ACFA9 >= 4u) {
        return DIENUM_CONTINUE;
    }

    if (di_Interface_7ACFA0->lpVtbl->CreateDevice(
            di_Interface_7ACFA0,
            &lpddi->guidInstance,
            &inputDevice,
            NULL) != DI_OK) {
        return DIENUM_CONTINUE;
    }

    /* QueryInterface to IDirectInputDevice2A. v1 + v2 are both kept;
     * binary does NOT release v1 after the QI. */
    if (inputDevice->lpVtbl->QueryInterface(
            inputDevice,
            &IID_IDirectInputDevice2A,
            (LPVOID *)&device) != DI_OK) {
        device = NULL;
    }

    if (inputDevice->lpVtbl->SetDataFormat(
            inputDevice,
            &c_dfDIJoystick) != DI_OK) {
        goto fail_release_v1;
    }

    /* Cooperative level: DISCL_EXCLUSIVE | DISCL_BACKGROUND = 0x9.
     * The v2 device receives SetCooperativeLevel if QI succeeded
     * (binary uses whichever pointer is non-null). */
    {
        IUnknown *p = (device != NULL)
                      ? (IUnknown *)device
                      : (IUnknown *)inputDevice;
        /* Both vtables share the same SetCooperativeLevel slot
         * layout (slot index 13 = +52 bytes). The binary calls
         * through this slot via raw vtable arithmetic; we use the
         * v1 vtable directly since both interfaces inherit the
         * same method on the same offset. */
        if (((LPDIRECTINPUTDEVICEA)p)->lpVtbl->SetCooperativeLevel(
                (LPDIRECTINPUTDEVICEA)p,
                input_GetAppWindow(),
                DISCL_EXCLUSIVE | DISCL_BACKGROUND) != DI_OK) {
            goto fail_release_v1;
        }
    }

    slot = (DWORD)di_JoystickCount_7ACFA9;
    /* The SDK prototype takes LPDIDEVICEINSTANCEA (580 bytes); the binary
     * passes a 560-byte DX3-layout record with dwSize = 560, which DirectInput
     * accepts, so the record is cast. */
    di_JoystickData_7ACFAC[slot].deviceInfo.dwSize = sizeof(DIDEVICEINSTANCE_DX3A);
    if (inputDevice->lpVtbl->GetDeviceInfo(
            inputDevice,
            (LPDIDEVICEINSTANCEA)&di_JoystickData_7ACFAC[slot].deviceInfo) < 0) {
        goto fail_release_v1;
    }
    di_JoystickData_7ACFAC[slot].caps.dwSize = sizeof(DIDEVCAPS);
    if (inputDevice->lpVtbl->GetCapabilities(
            inputDevice,
            &di_JoystickData_7ACFAC[slot].caps) < 0) {
        goto fail_release_v1;
    }

    /* Range: -1024..+1024 on X (dwObj=0) + Y (dwObj=4). Both must
     * succeed; failure releases + bails. Success is exactly DI_OK
     * (DI_PROPNOEFFECT, an S_FALSE success code, counts as failure). */
    propRange.diph.dwSize       = sizeof(DIPROPRANGE);
    propRange.diph.dwHeaderSize = sizeof(DIPROPHEADER);
    propRange.diph.dwObj        = 0;
    propRange.diph.dwHow        = DIPH_BYOFFSET;
    propRange.lMin              = -1024;
    propRange.lMax              =  1024;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_RANGE, &propRange.diph) != DI_OK) {
        goto fail_release_v1;
    }
    propRange.diph.dwObj = 4;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_RANGE, &propRange.diph) != DI_OK) {
        goto fail_release_v1;
    }

    /* Deadzone: 512 (5.12% of the 10000-unit scale). Same X + Y. */
    propDword.diph.dwSize       = sizeof(DIPROPDWORD);
    propDword.diph.dwHeaderSize = sizeof(DIPROPHEADER);
    propDword.diph.dwObj        = 0;
    propDword.diph.dwHow        = DIPH_BYOFFSET;
    propDword.dwData            = 512;
    axisMask = 3;   /* X | Y bits initial */
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_DEADZONE, &propDword.diph) != DI_OK) {
        goto fail_release_v1;
    }
    propDword.diph.dwObj = 4;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_DEADZONE, &propDword.diph) != DI_OK) {
        goto fail_release_v1;
    }

    /* Optional axes Z (offset 8), Rx (12), Ry (16), Rz (20).
     * Each gated on RANGE-then-DEADZONE both returning DI_OK. */
    propRange.diph.dwObj = 8;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_RANGE, &propRange.diph) == DI_OK) {
        propDword.diph.dwObj = 8;
        if (inputDevice->lpVtbl->SetProperty(
                inputDevice, DIPROP_DEADZONE, &propDword.diph) == DI_OK) {
            axisMask = 7;   /* 3 | 4 -- binary uses literal assign. */
        }
    }
    propRange.diph.dwObj = 12;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_RANGE, &propRange.diph) == DI_OK) {
        propDword.diph.dwObj = 12;
        if (inputDevice->lpVtbl->SetProperty(
                inputDevice, DIPROP_DEADZONE, &propDword.diph) == DI_OK) {
            axisMask = (int16_t)(axisMask | 0x08);
        }
    }
    propRange.diph.dwObj = 16;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_RANGE, &propRange.diph) == DI_OK) {
        propDword.diph.dwObj = 16;
        if (inputDevice->lpVtbl->SetProperty(
                inputDevice, DIPROP_DEADZONE, &propDword.diph) == DI_OK) {
            axisMask = (int16_t)(axisMask | 0x10);
        }
    }
    propRange.diph.dwObj = 20;
    if (inputDevice->lpVtbl->SetProperty(
            inputDevice, DIPROP_RANGE, &propRange.diph) == DI_OK) {
        propDword.diph.dwObj = 20;
        if (inputDevice->lpVtbl->SetProperty(
                inputDevice, DIPROP_DEADZONE, &propDword.diph) == DI_OK) {
            axisMask = (int16_t)(axisMask | 0x20);
        }
    }

    /* Auto-center: bit 1 of forceFeedback settings. */
    propDword.diph.dwSize       = sizeof(DIPROPDWORD);
    propDword.diph.dwHeaderSize = sizeof(DIPROPHEADER);
    propDword.diph.dwObj        = 0;
    propDword.diph.dwHow        = DIPH_DEVICE;
    propDword.dwData            = (input_GetFFSettings() >> 1) & 1u;
    (void)inputDevice->lpVtbl->SetProperty(
        inputDevice, DIPROP_AUTOCENTER, &propDword.diph);

    app_LogPrintf_587A50("Joystick #%d detected and initialized.\n",
                         di_JoystickCount_7ACFA9);

    /* Slot is now committed. */
    di_JoystickData_7ACFAC[slot].device   = inputDevice;
    di_JoystickData_7ACFAC[slot].device2  = device;
    di_JoystickData_7ACFAC[slot].axisMask = axisMask;
    di_JoystickData_7ACFAC[slot].active   = 1;

    /* Deliberate deviation: the binary calls di_InitJoystickFF_585230
     * unconditionally and dereferences a NULL device2 when the
     * IDirectInputDevice2A query failed. The port skips FF init in that
     * case instead of crashing. */
    if (device != NULL) {
        di_InitJoystickFF_585230(
            device,
            &di_JoystickData_7ACFAC[slot].ffState);
    }

    ++di_JoystickCount_7ACFA9;
    return DIENUM_CONTINUE;

fail_release_v1:
    /* Failure path: Release v1 only. Leaks v2 if QI
     * succeeded, matching the binary. */
    inputDevice->lpVtbl->Release(inputDevice);
    return DIENUM_CONTINUE;
}

/* ------------------------------------------------------------------ */
/*  di_InitJoystick_585700                                             */
/* ------------------------------------------------------------------ */

/** @brief Enumerate joysticks (EnumDevices) into di_JoystickData_7ACFAC, up to 4; resets the count
 *  first. */
void di_InitJoystick_585700(void) {
    di_JoystickCount_7ACFA9   = 0;
    di_JoystickState_6DEDD8   = NULL;

    if (di_Interface_7ACFA0 == NULL) {
        return;
    }

    (void)di_Interface_7ACFA0->lpVtbl->EnumDevices(
        di_Interface_7ACFA0,
        DIDEVTYPE_JOYSTICK,
        di_EnumJoysticksCallback_585320,
        NULL,
        DIEDFL_ATTACHEDONLY);
}

/* ------------------------------------------------------------------ */
/*  di_ShutdownJoysticks_585730                                        */
/* ------------------------------------------------------------------ */

/** @brief Release all enumerated joysticks and their FF effects. */
void di_ShutdownJoysticks_585730(void) {
    int i;

    for (i = 0; i < di_JoystickCount_7ACFA9; ++i) {
        struct di_joystick_data *jd = &di_JoystickData_7ACFAC[i];
        di_ReleaseJoystickFF_5852A0(jd->device2, &jd->ffState);
        if (jd->device != NULL) {
            (void)jd->device->lpVtbl->Release(jd->device);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  input_AcquireJoystick_585970                                       */
/* ------------------------------------------------------------------ */

int input_AcquireJoystick_585970(int joystickIndex) {
    LPDIRECTINPUTDEVICEA dev;

    /* Deviation: index range and NULL device guards the binary lacks
     * (it calls Acquire through di_JoystickData_7ACFAC[i].device
     * unconditionally). */
    if (joystickIndex < 0 || joystickIndex >= di_JoystickCount_7ACFA9) {
        return 0;
    }
    dev = di_JoystickData_7ACFAC[joystickIndex].device;
    if (dev == NULL) {
        return 0;
    }
    return dev->lpVtbl->Acquire(dev) == DI_OK;
}

/* ------------------------------------------------------------------ */
/*  input_PollJoysticks_585770                                         */
/* ------------------------------------------------------------------ */

/** @brief Poll all joysticks into the registered state buffer (axes, 4 POV hats, 32-button mask); 0 if
 *  no buffer is registered, which makes PollAll skip keyboard and mouse. */
int input_PollJoysticks_585770(void) {
    struct di_joystick_state *state = (struct di_joystick_state *)di_JoystickState_6DEDD8;
    int                       i;
    DIJOYSTATE                js;

    if (state == NULL) {
        return 0;
    }

    /* Clear the .active byte (+0x1A) of all 4 slots up-front. */
    for (i = 0; i < 4; ++i) {
        state[i].active = 0;
    }

    for (i = 0; i < di_JoystickCount_7ACFA9; ++i) {
        struct di_joystick_data *jd = &di_JoystickData_7ACFAC[i];
        int                      bit;

        /* di_joystick_data.active is a NEEDS-ACQUIRE latch, not an
         * "is live" flag -- the decompiler field name is a misnomer. The
         * enumeration callback seeds it to 1 (device created but not
         * yet acquired) and every acquire attempt stores !success, so
         * 0 means "already acquired, just poll".
         *
         * Binary (0x5857A2):
         *   if ( !needsAcquire
         *     || (v5 = input_AcquireJoystick_585970(i),
         *         needsAcquire = !v5,
         *         v5) )
         *   { ...poll... }
         *
         * i.e. Acquire is called ONLY while the latch is set. */
        if (jd->active) {
            int acquired = input_AcquireJoystick_585970(i);
            jd->active = (uint8_t)!acquired;
            if (!acquired) {
                continue;
            }
        }

        if (jd->device2 != NULL) {
            (void)jd->device2->lpVtbl->Poll(jd->device2);
        }

        if (jd->device->lpVtbl->GetDeviceState(
                jd->device,
                sizeof(DIJOYSTATE),
                &js) != DI_OK) {
            jd->active = (uint8_t)!input_AcquireJoystick_585970(i);
            continue;
        }

        state[i].active = 1;
        state[i].axisX  = (int16_t)js.lX;
        state[i].axisY  = (int16_t)js.lY;
        state[i].axisZ  = (jd->axisMask & 0x04) ? (int16_t)js.lZ  : 0;
        state[i].axisRx = (jd->axisMask & 0x08) ? (int16_t)js.lRx : 0;
        state[i].axisRy = (jd->axisMask & 0x10) ? (int16_t)js.lRy : 0;
        state[i].axisRz = (jd->axisMask & 0x20) ? (int16_t)js.lRz : 0;
        state[i].axisMask = jd->axisMask;

        for (bit = 0; bit < 4; ++bit) {
            DWORD pov = js.rgdwPOV[bit];
            if ((uint16_t)pov == 0xFFFFu) {
                state[i].pov[bit] = -1;
            } else {
                state[i].pov[bit] = (int16_t)(pov / 10u);
            }
        }

        state[i].buttons = 0;
        for (bit = 0; bit < 32; ++bit) {
            if ((int8_t)js.rgbButtons[bit] < 0) {
                state[i].buttons |= (1 << bit);
            }
        }
    }

    return 1;
}

/* ------------------------------------------------------------------ */
/*  input_DetectJoysticks_585990                                       */
/* ------------------------------------------------------------------ */

/** @brief Fill info[0..3] with subtype, name, axes, buttons, POV and FF capability per enumerated
 *  joystick. */
void input_DetectJoysticks_585990(struct input_joystick_info info[4]) {
    int i;

    for (i = 0; i < di_JoystickCount_7ACFA9; ++i) {
        struct di_joystick_data *jd     = &di_JoystickData_7ACFAC[i];
        struct input_joystick_info *out = &info[i];
        int                       sub   = (jd->deviceInfo.dwDevType >> 8) & 0xFF;

        switch (sub) {
        case 1: out->subtype = -1; break;
        case 2: out->subtype =  0; break;
        case 3: out->subtype =  1; break;
        case 4: out->subtype =  2; break;
        case 5: out->subtype =  3; break;
        case 6: out->subtype =  4; break;
        case 7: out->subtype =  5; break;
        default: break;
        }

        strncpy(out->name, jd->deviceInfo.tszProductName, 255);
        out->name[255]   = 0;
        out->axisMask    = jd->axisMask;
        out->buttonCount = (char)jd->caps.dwButtons;
        {
            char povs = (char)jd->caps.dwPOVs;
            out->povCount = (uint8_t)povs > 4u ? (char)4 : povs;
        }
        out->present          = 1;
        out->hasForceFeedback = (char)((jd->caps.dwFlags >> 8) & 1);
    }

    for (; i < 4; ++i) {
        info[i].present = 0;
    }
}

/* ------------------------------------------------------------------ */
/*  input_GetJoystickGuidInstance_585320                               */
/* ------------------------------------------------------------------ */

const GUID *input_GetJoystickGuidInstance_585320(unsigned index) {
    if (index >= (unsigned)di_JoystickCount_7ACFA9) {
        return NULL;
    }
    return &di_JoystickData_7ACFAC[index].deviceInfo.guidInstance;
}
