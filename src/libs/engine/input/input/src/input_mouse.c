/**
 * @file input_mouse.c
 * @brief DirectInput mouse device -- init, acquire, poll, detect.
 *
 * Ports four function bodies verbatim from the binary + one rdata
 * blob:
 *   - di_InitMouse_585AC0          create / format / coop-level /
 *                                   device-info / caps
 *   - input_AcquireMouse_585C40    Acquire() wrapper
 *   - input_PollMouse_585B80       GetDeviceState(16) + button bit
 *                                   pack
 *   - input_DetectMouse_585C60     DIDEVTYPEMOUSE_* subtype map +
 *                                   name + button-count copy
 *   - di_MouseDataFormat_5BB400    DIDATAFORMAT wrapper around
 *                                   DIMOUSESTATE (16 B, 7 objects)
 *
 * Note on data format: the binary carries a private 16-byte /
 * 7-object copy of @c c_dfDIMouse at @c 0x5BB400 (pointing at a
 * private @c DIOBJECTDATAFORMAT[7] at @c 0x5BB390). The content is
 * byte-identical to the SDK's @c c_dfDIMouse in @c dinput.lib. The
 * port passes @c &c_dfDIMouse directly to @c SetDataFormat -- our
 * binary already links @c dinput.lib for @c DirectInputCreateA, so
 * there is no cost, and it saves ~130 B of manual transcription.
 *
 * Original source file: input.c (binary).
 */

#include <string.h>

#include "boot/log.h"

#include "input/mouse.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Global storage                                                     */
/* ------------------------------------------------------------------ */

LPDIRECTINPUTDEVICEA di_MouseDevice_7BEFB4;
DIDEVICEINSTANCE_DX3A di_MouseDeviceInfo_7BEFB8;
DIDEVCAPS            di_MouseCaps_7BF1EC;
uint8_t              di_MouseInitialized_7BF1E8;
uint8_t              di_MouseAcquired_7BF1E9;

struct input_mouse_state *di_MouseStatePtr_6DEDDC;

/* ------------------------------------------------------------------ */
/*  di_InitMouse_585AC0                                                 */
/* ------------------------------------------------------------------ */

/** @brief Create the DirectInput mouse device and query its info and capabilities. */
void di_InitMouse_585AC0(void) {
    HWND hwnd;

    di_MouseInitialized_7BF1E8 = 0;
    di_MouseStatePtr_6DEDDC    = NULL;

    if (di_Interface_7ACFA0 == NULL) {
        return;
    }

    hwnd = input_GetAppWindow();

    /* Chain-guarded HRESULT check: each step must succeed before
     * the next fires. Matches the binary's short-circuit && chain. */
    if (di_Interface_7ACFA0->lpVtbl->CreateDevice(
            di_Interface_7ACFA0,
            &GUID_SysMouse,
            &di_MouseDevice_7BEFB4,
            NULL) < 0) {
        return;
    }
    if (di_MouseDevice_7BEFB4->lpVtbl->SetDataFormat(
            di_MouseDevice_7BEFB4,
            &c_dfDIMouse) < 0) {
        return;
    }
    /* DISCL_FOREGROUND | DISCL_NONEXCLUSIVE = 2 | 4 = 6. */
    if (di_MouseDevice_7BEFB4->lpVtbl->SetCooperativeLevel(
            di_MouseDevice_7BEFB4,
            hwnd,
            DISCL_FOREGROUND | DISCL_NONEXCLUSIVE) < 0) {
        return;
    }

    /* The SDK prototype takes LPDIDEVICEINSTANCEA (580 bytes); the binary
     * passes a 560-byte DX3-layout record with dwSize = 560, which DirectInput
     * accepts, so the record is cast. */
    di_MouseDeviceInfo_7BEFB8.dwSize = sizeof(DIDEVICEINSTANCE_DX3A);
    if (di_MouseDevice_7BEFB4->lpVtbl->GetDeviceInfo(
            di_MouseDevice_7BEFB4,
            (LPDIDEVICEINSTANCEA)&di_MouseDeviceInfo_7BEFB8) < 0) {
        return;
    }

    di_MouseCaps_7BF1EC.dwSize = sizeof(DIDEVCAPS);
    if (di_MouseDevice_7BEFB4->lpVtbl->GetCapabilities(
            di_MouseDevice_7BEFB4,
            &di_MouseCaps_7BF1EC) < 0) {
        return;
    }

    /* All six HRESULT gates passed. Flag as live; the first poll
     * will call Acquire() on demand. */
    di_MouseInitialized_7BF1E8 = 1;
    di_MouseAcquired_7BF1E9    = 1;
    app_LogMessage_587A10("Mouse detected and initialized.");
}

/* ------------------------------------------------------------------ */
/*  input_AcquireMouse_585C40                                           */
/* ------------------------------------------------------------------ */

/** @brief Acquire the mouse device; non-zero on success. */
int input_AcquireMouse_585C40(void) {
    /* Deviation: NULL guard the binary lacks (it calls through the
     * device pointer unconditionally). */
    if (di_MouseDevice_7BEFB4 == NULL) {
        return 0;
    }
    return di_MouseDevice_7BEFB4->lpVtbl->Acquire(di_MouseDevice_7BEFB4) == DI_OK;
}

/* ------------------------------------------------------------------ */
/*  input_PollMouse_585B80                                              */
/* ------------------------------------------------------------------ */

/** @brief Poll the mouse: axes into delta, button high bits into buttons 0..3, re-acquire on failure;
 *  always returns 1 (it gates the keyboard poll). */
int input_PollMouse_585B80(void) {
    DWORD v3[4];    /* 16-byte DIMOUSESTATE buffer: lX/lY/lZ + 4 button bytes. */
    unsigned int i;
    int acquireOk;

    if (di_MouseStatePtr_6DEDDC == NULL) {
        return 1;
    }
    di_MouseStatePtr_6DEDDC->dataReady = 0;
    if (!di_MouseInitialized_7BF1E8) {
        return 1;
    }
    /* Optimistic-acquire: at first entry after init, the flag is 1
     * so the Acquire attempt happens. Binary code:
     *     if (acquired) { ok = Acquire(); acquired = !ok;
     *                     if (!ok) return 1; }
     * i.e. on success @c acquired stays 0 afterwards (so subsequent
     * frames skip the Acquire call); on failure @c acquired flips
     * back to 1 to keep retrying next frame, and the frame is
     * skipped. Port preserves both the inversion and the early
     * return. */
    if (di_MouseAcquired_7BF1E9) {
        acquireOk = input_AcquireMouse_585C40();
        di_MouseAcquired_7BF1E9 = (uint8_t)!acquireOk;
        if (!acquireOk) {
            return 1;
        }
    }

    if (di_MouseDevice_7BEFB4->lpVtbl->GetDeviceState(
            di_MouseDevice_7BEFB4,
            sizeof v3,
            v3) != DI_OK) {
        /* DIERR_INPUTLOST or similar -- flip @c acquired so next
         * frame retries, and bail. */
        di_MouseAcquired_7BF1E9 = (uint8_t)!input_AcquireMouse_585C40();
        return 1;
    }

    di_MouseStatePtr_6DEDDC->delta.x = (int32_t)v3[0];
    di_MouseStatePtr_6DEDDC->delta.y = (int32_t)v3[1];
    di_MouseStatePtr_6DEDDC->delta.z = (int32_t)v3[2];
    di_MouseStatePtr_6DEDDC->buttons = 0;
    for (i = 0; i < 4; ++i) {
        /* High bit of each of the 4 button bytes in v3[3] -> bit i
         * of the packed @c buttons field. */
        uint8_t b = ((const uint8_t *)&v3[3])[i];
        if (b & 0x80u) {
            di_MouseStatePtr_6DEDDC->buttons |= (uint8_t)(1u << i);
        }
    }
    di_MouseStatePtr_6DEDDC->dataReady = 1;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  input_DetectMouse_585C60                                            */
/* ------------------------------------------------------------------ */

/** @brief Fill an input_mouse_info (subtype -1..3, product name, button count); present is cleared if
 *  the device was not initialised. */
void input_DetectMouse_585C60(struct input_mouse_info *info) {
    if (!di_MouseInitialized_7BF1E8) {
        info->present = 0;
        return;
    }

    switch ((di_MouseDeviceInfo_7BEFB8.dwDevType >> 8) & 0xFF) {
    case 1:  /* DIDEVTYPEMOUSE_UNKNOWN     */ info->subtype = -1; break;
    case 2:  /* DIDEVTYPEMOUSE_TRADITIONAL */ info->subtype =  0; break;
    case 3:  /* DIDEVTYPEMOUSE_FINGERSTICK */ info->subtype =  1; break;
    case 4:  /* DIDEVTYPEMOUSE_TOUCHPAD    */ info->subtype =  2; break;
    case 5:  /* DIDEVTYPEMOUSE_TRACKBALL   */ info->subtype =  3; break;
    default:
        /* Binary leaves @c subtype untouched -- caller supplies
         * zero-initialised memory, but preserve verbatim. */
        break;
    }

    strncpy(info->name, di_MouseDeviceInfo_7BEFB8.tszProductName, 255);
    info->name[255]   = 0;
    info->buttonCount = (char)di_MouseCaps_7BF1EC.dwButtons;
    info->present     = 1;
}

/* ------------------------------------------------------------------ */
/*  di_ShutdownMouse_585B70                                            */
/* ------------------------------------------------------------------ */

/** @brief Release the mouse device. */
void di_ShutdownMouse_585B70(void) {
    (void)di_MouseDevice_7BEFB4->lpVtbl->Release(di_MouseDevice_7BEFB4);
}
