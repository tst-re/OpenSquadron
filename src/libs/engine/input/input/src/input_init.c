/**
 * @file input_init.c
 * @brief DirectInput factory bring-up + top-level input lifecycle.
 *
 * Corresponds to @c input_Init_586050 in the binary.
 *
 * Every COM call goes through the C vtable style
 *   @c p->lpVtbl->Method(p, ...)
 * per the project's COM interop rules.
 *
 * Original source file: input.c (binary).
 */

#include <stddef.h>

#include "boot/app_state.h"
#include "boot/log.h"

#include "input/input.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Global storage                                                     */
/* ------------------------------------------------------------------ */

LPDIRECTINPUTA di_Interface_7ACFA0 = NULL;

/* Seed with 0xFFFFFFFF -- matches the binary's .data initialiser and
 * lets the test for "never initialised" use UINT_MAX. The real value
 * is overwritten inside @c input_Init_586050 before DirectInputCreateA. */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
DWORD di_Version_7ACFA4 = 0;

/* ------------------------------------------------------------------ */
/*  App-instance / HWND passthroughs to canonical app_Instance_796620  */
/* ------------------------------------------------------------------ */

/**
 * M11.1: the @c s_app_instance / @c s_app_window file-scope statics
 * deleted; the canonical home is @c app_Instance_796620.{instance,
 * handle} in boot.lib. These setters/getters survive as passthroughs
 * so existing callers (the input.dll wrapper, OpenSquadron.InputDemo,
 * test harnesses that don't go through WinMain) keep working
 * unchanged. WinMain itself populates the canonical fields directly.
 */
void input_SetAppInstance(HINSTANCE hInstance) {
    app_Instance_796620.instance = hInstance;
}

HINSTANCE input_GetAppInstance(void) {
    return app_Instance_796620.instance;
}

void input_SetAppWindow(HWND hwnd) {
    app_Instance_796620.handle = hwnd;
}

HWND input_GetAppWindow(void) {
    return app_Instance_796620.handle;
}

/* ------------------------------------------------------------------ */
/*  input_Init_586050 / input_Shutdown_5860C0                                        */
/* ------------------------------------------------------------------ */

bool input_Init_586050(void) {
    HRESULT hr;

    /* Deviation: always DIRECTINPUT_VERSION (0x0500), see above. */
    di_Version_7ACFA4 = DIRECTINPUT_VERSION;

    hr = DirectInputCreateA(
        app_Instance_796620.instance,
        di_Version_7ACFA4,
        &di_Interface_7ACFA0,
        NULL);

    if (FAILED(hr)) {
        app_LogMessage_587A10("*** Failed to initialize DirectInput.");
        di_JoystickCount_7ACFA9       = 0;
        di_KeyboardInitialized_7BEFB0 = 0;
        di_Interface_7ACFA0           = NULL;   /* deviation, see above */
        return false;
    }

    /* Success path: InitKeyState (self-contained) -> per-device
     * bring-ups in the binary's order: keyboard (creates the shared
     * event-queue critical section) -> joystick -> mouse. */
    input_InitKeyState_5852C0();
    di_InitKeyboard_585CF0();
    di_InitJoystick_585700();
    di_InitMouse_585AC0();
    return true;
}

void input_Shutdown_5860C0(void) {
    input_StopAllPendingFFEffects_5852F0();
    if (di_MouseDevice_7BEFB4 != NULL) {
        di_ShutdownMouse_585B70();
        di_MouseDevice_7BEFB4 = NULL;
    }
    di_ShutdownJoysticks_585730();
    if (di_KeyboardDevice_7BED7C != NULL) {
        di_ShutdownKeyboard_585DA0();
        di_KeyboardDevice_7BED7C = NULL;
    }
    if (di_Interface_7ACFA0 != NULL) {
        (void)di_Interface_7ACFA0->lpVtbl->Release(di_Interface_7ACFA0);
        di_Interface_7ACFA0 = NULL;
    }
    di_MouseInitialized_7BF1E8    = 0;
    di_KeyboardInitialized_7BEFB0 = 0;
}

/* M9.3 -- @c di_InitJoystick_585700 is now a real body in
 * input_joystick.c. */
