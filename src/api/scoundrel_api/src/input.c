/**
 * @file input.c
 * @brief scoundrel_api input group: DirectInput keyboard, mouse and joystick polling plus force-feedback triggers
 *        over input.lib, as flat __cdecl exports.
 *
 * Ported 1:1 from the obsolete input_wrapper.c (entry points renamed; the private copy of game_LevelState_704220 is gone,
 * the state library provides it). The group owns the keyboard and mouse state buffers registered with input.lib; they
 * stay at fixed addresses for the lifetime of the DLL. Single-instance, not thread-safe; scoundrel_input_Shutdown releases
 * DirectInput. Declarations: scoundrel_api_input.h.
 */

#include <string.h>
#include <stdint.h>

/* WIN32_LEAN_AND_MEAN is supplied via the project-level
 * PreprocessorDefinitions. */
#include <windows.h>

#include "scoundrel_api.h"
#include "input/input.h"
#include "input/game_state.h"
#include "input/menu.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Private state buffers registered with input_RegisterDevice_5860F0         */
/* ------------------------------------------------------------------ */

/* One copy per wrapper process -- the InputDemo / tests don't need
 * to allocate + pin managed buffers; the wrapper owns them, they
 * stay at fixed addresses for the lifetime of the DLL, and polling
 * always writes here. */
/* The 0x704220 block (game_LevelState_704220, read by input.lib as input_Locked_704246) is defined by the state library.
 * (The old wrapper defined its own copy here.) */

static struct input_keyboard_state s_keyboardState;
static struct input_mouse_state    s_mouseState;

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the input subsystem.
 *
 * Stashes the caller-supplied HWND for subsequent SetCooperativeLevel
 * calls (consumed in 9.2 + 9.3), derives HINSTANCE from the HWND via
 * @c GetWindowLongPtr(GWLP_HINSTANCE), and invokes @c input_Init_586050.
 *
 * @param hwnd Top-level window handle of the caller process.
 * @return 1 on success, 0 on DirectInputCreateA failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_Init(HWND hwnd) {
    HINSTANCE hInstance = NULL;
    int rv;

    input_SetAppWindow(hwnd);

    if (hwnd != NULL) {
        /* GWLP_HINSTANCE returns the module that registered the
         * window class -- for WinForms that's the managed host, which
         * DirectInputCreateA is happy to accept. */
        hInstance = (HINSTANCE)(LONG_PTR)GetWindowLongPtrA(hwnd, GWLP_HINSTANCE);
    }
    if (hInstance == NULL) {
        /* Fall back to the current process module. */
        hInstance = GetModuleHandleA(NULL);
    }
    input_SetAppInstance(hInstance);

    rv = input_Init_586050();

    /* On successful init, auto-register the wrapper's private
     * keyboard + mouse state buffers. M9.1 callers did a manual
     * RegisterDevice(3, dummy) from C#; M9.2 promotes that to a
     * wrapper-side default so the GetKeyboardState / GetMouseState
     * exports can read live data without explicit C#-side pinning. */
    if (rv) {
        memset(&s_keyboardState,         0, sizeof s_keyboardState);
        memset(&s_mouseState,            0, sizeof s_mouseState);
        memset(input_JoystickStates_7048C0, 0, sizeof input_JoystickStates_7048C0);
        input_RegisterDevice_5860F0(INPUT_DEVICE_TYPE_KEYBOARD, &s_keyboardState);
        input_RegisterDevice_5860F0(INPUT_DEVICE_TYPE_MOUSE,    &s_mouseState);
        /* M9.3: also register the joystick state buffer so
         * input_PollJoysticks fills it. The buffer lives in
         * input.lib (input_game_state.c) -- pro-tem owner until
         * game.lib lands. Also fill input_DeviceInfo + apply
         * the axisMask "has buttons" fixup so per-joystick
         * gameplay paths see consistent state. */
        input_RegisterDevice_5860F0(INPUT_DEVICE_TYPE_JOYSTICK, input_JoystickStates_7048C0);
        input_DetectDevices_5861B0(&input_DeviceInfo_704280);
    }
    return rv;
}

/**
 * @brief Release the DirectInput factory. Idempotent.
 */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_input_Shutdown(void) {
    input_Shutdown_5860C0();
}

/* ------------------------------------------------------------------ */
/*  Device registration                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Thin passthrough to @c input_RegisterDevice_5860F0.
 *
 * The C# side can pass a pinned managed byte[] here. 9.1 does
 * not verify buffer size -- that's the caller's contract.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_RegisterDevice(int deviceType,
                                                               void *stateBuffer) {
    return input_RegisterDevice_5860F0((uint8_t)deviceType, stateBuffer);
}

/* ------------------------------------------------------------------ */
/*  Device detection                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Call @c input_DetectDevices_5861B0 and marshal the results into
 *        C#-friendly flat buffers.
 *
 * Buffer layout:
 *   - @p keyboardName: writable char[256].
 *   - @p mouseName:    writable char[256].
 *   - @p joystickNames: flat char[4][256] = 1024 bytes.
 *   - @p joystickCount: out; 0..4.
 *
 * @return 1 always (detection can succeed with zero devices).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_DetectDevices(char *keyboardName,
                                                              char *mouseName,
                                                              char *joystickNames,
                                                              int  *joystickCount) {
    int i;
    int foundJoysticks = 0;

    input_DetectDevices_5861B0(&input_DeviceInfo_704280);

    if (keyboardName != NULL) {
        memset(keyboardName, 0, 256);
        if (input_DeviceInfo_704280.keyboard.present) {
            /* Copy at most 255 chars; reserve 1 for NUL. */
            memcpy(keyboardName, input_DeviceInfo_704280.keyboard.name, 255);
        }
    }

    if (mouseName != NULL) {
        memset(mouseName, 0, 256);
        if (input_DeviceInfo_704280.mouse.present) {
            memcpy(mouseName, input_DeviceInfo_704280.mouse.name, 255);
        }
    }

    if (joystickNames != NULL) {
        memset(joystickNames, 0, 4 * 256);
    }

    for (i = 0; i < 4; ++i) {
        if (input_DeviceInfo_704280.joystick[i].present) {
            ++foundJoysticks;
            if (joystickNames != NULL) {
                memcpy(joystickNames + i * 256,
                       input_DeviceInfo_704280.joystick[i].name, 255);
            }
        }
    }

    if (joystickCount != NULL) {
        *joystickCount = foundJoysticks;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Per-frame poll                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Thin passthrough to @c input_PollAll_586180. 9.1 is a near-no-op
 *        (all four sub-calls are stubbed); 9.2 + 9.3 will populate
 *        the per-frame state.
 *
 * @return 1 on success. 9.1 never reports failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_PollAll(void) {
    input_PollAll_586180();
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Per-device poll helpers (M9.2)                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Poll the keyboard once, bypassing input_PollAll_586180's
 *        joystick-gated chain.
 *
 * At 9.2 the @c input_PollAll_586180 chain skips keyboard + mouse when
 * @c input_PollJoysticks (stubbed) returns 0. Direct per-device
 * exports let the InputDemo + tests exercise the live poll path
 * without waiting for the 9.3 joystick milestone.
 *
 * @return Always 1 (matches the underlying body).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_PollKeyboard(void) {
    return input_PollKeyboard_585DB0();
}

/**
 * @brief Poll the mouse once, bypassing input_PollAll_586180's chain.
 *
 * @return Always 1.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_PollMouse(void) {
    return input_PollMouse_585B80();
}

/**
 * @brief Copy the wrapper's private keyboard state out to the
 *        caller.
 *
 * @param keyState     Out: 256 bytes = per-DIK pressed bit (1 = down).
 * @param modifiers    Out: packed bitmask -- bit 0 = LCTRL (DIK 29),
 *                     bit 1 = RCTRL (DIK 157), bit 2 = LSHIFT
 *                     (DIK 42), bit 3 = RSHIFT (DIK 54),
 *                     bit 4 = LALT (DIK 56),  bit 5 = RALT (DIK 184).
 *                     Pass NULL to skip.
 * @return 1 always.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetKeyboardState(
    uint8_t *keyState,
    uint8_t *modifiers)
{
    if (keyState != NULL) {
        memcpy(keyState, s_keyboardState.buttons, 256);
    }
    if (modifiers != NULL) {
        uint8_t m = 0;
        if (s_keyboardState.buttons[29])  m |= 0x01;   /* DIK_LCONTROL */
        if (s_keyboardState.buttons[157]) m |= 0x02;   /* DIK_RCONTROL */
        if (s_keyboardState.buttons[42])  m |= 0x04;   /* DIK_LSHIFT   */
        if (s_keyboardState.buttons[54])  m |= 0x08;   /* DIK_RSHIFT   */
        if (s_keyboardState.buttons[56])  m |= 0x10;   /* DIK_LMENU    */
        if (s_keyboardState.buttons[184]) m |= 0x20;   /* DIK_RMENU    */
        *modifiers = m;
    }
    return 1;
}

/**
 * @brief Copy the wrapper's private mouse state out to the caller.
 *
 * @param dx         Out: relative X delta (this poll).
 * @param dy         Out: relative Y delta.
 * @param dz         Out: relative Z delta (wheel).
 * @param buttons    Out: packed button mask (bit i = button i down).
 * @param dataReady  Out: 1 if the last poll delivered fresh data.
 * @return 1 always.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetMouseState(
    int     *dx,
    int     *dy,
    int     *dz,
    uint8_t *buttons,
    uint8_t *dataReady)
{
    if (dx        != NULL) *dx        = s_mouseState.delta.x;
    if (dy        != NULL) *dy        = s_mouseState.delta.y;
    if (dz        != NULL) *dz        = s_mouseState.delta.z;
    if (buttons   != NULL) *buttons   = s_mouseState.buttons;
    if (dataReady != NULL) *dataReady = s_mouseState.dataReady;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Version reporting                                                  */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  Joystick + menu + FF accessors (M9.3)                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Number of detected joysticks (0..4).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetJoystickCount(void) {
    return di_JoystickCount_7ACFA9;
}

/**
 * @brief Copy one joystick's polled state out to the caller.
 *
 * @param index    0..@c GetJoystickCount() - 1.
 * @param axes     @c int[6]: X, Y, Z, Rx, Ry, Rz. Range +-1024.
 *                 Pass NULL to skip.
 * @param buttons  @c uint32_t: bit i = button i pressed.
 *                 Pass NULL to skip.
 * @param povs     @c uint16_t[4]: centidegrees 0..3599; @c 0xFFFF
 *                 when centered. Pass NULL to skip.
 *
 * @return 1 on success, 0 if @p index out of range.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetJoystickState(
    int       index,
    int      *axes,
    uint32_t *buttons,
    uint16_t *povs)
{
    int i;
    if ((unsigned)index >= 4u) {
        return 0;
    }
    if (axes != NULL) {
        axes[0] = input_JoystickStates_7048C0[index].axisX;
        axes[1] = input_JoystickStates_7048C0[index].axisY;
        axes[2] = input_JoystickStates_7048C0[index].axisZ;
        axes[3] = input_JoystickStates_7048C0[index].axisRx;
        axes[4] = input_JoystickStates_7048C0[index].axisRy;
        axes[5] = input_JoystickStates_7048C0[index].axisRz;
    }
    if (buttons != NULL) {
        *buttons = (uint32_t)input_JoystickStates_7048C0[index].buttons;
    }
    if (povs != NULL) {
        for (i = 0; i < 4; ++i) {
            int16_t pov = input_JoystickStates_7048C0[index].pov[i];
            povs[i] = (pov < 0) ? (uint16_t)0xFFFFu : (uint16_t)pov;
        }
    }
    return 1;
}

/**
 * @brief Read @c controller_DemoState_64AEC0.preferredJoystick via
 *        the input-side mirror. Range 0..3.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetPreferredJoystick(void) {
    return (int)input_PreferredJoystick_64AED4_Mirror;
}

/**
 * @brief Aggregate the current frame's joystick + keyboard + mouse
 *        state into a unified menu-action bitmask.
 *
 * @param controller Reserved -- 4-controller split is in the
 *                   binary's design but not exposed at this entry
 *                   point. Pass 0; non-zero is currently a no-op.
 * @return Bitmask. See @c input/menu.h for bit layout.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetMenuButtons(int controller) {
    return (int)input_GetMenuButtons_43E4D2((uint8_t)controller);
}

/**
 * @brief Trigger a 500-ms FF rumble on the target joystick.
 *
 * Allocates a fresh FF effect slot via @c input_StartFFEffect with
 * @c effectId=500 (-> 500ms duration), then calls @c Start on the
 * underlying template effect. The slot's keyCode is returned so the
 * caller can later @c StopFFEffect.
 *
 * @param joystickIndex 0..@c GetJoystickCount() - 1.
 * @return Slot keyCode on success (>=0), or -1 on failure
 *         (no FF support / slot exhaustion / invalid index).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_TriggerFFEffect(int joystickIndex) {
    int keyCode;
    if ((unsigned)joystickIndex >= 4u) {
        return -1;
    }
    static const uint16_t durationMs[1] = { 500 };
    keyCode = input_StartFFEffect_584C50((uint8_t)joystickIndex, durationMs);
    if (keyCode == -1) {
        return -1;
    }
    /* Start the template effect explicitly. SetParameters with
     * DIEP_NODOWNLOAD does not auto-start; we need an explicit
     * Start to get a perceptible rumble. */
    if (di_JoystickData_7ACFAC[joystickIndex].ffState.hasEffect) {
        LPDIRECTINPUTEFFECT eff =
            di_JoystickData_7ACFAC[joystickIndex].ffState.effect;
        if (eff != NULL) {
            (void)eff->lpVtbl->Start(eff, 1, 0);
        }
    }
    return keyCode;
}

/**
 * @brief Stop the most recent FF effect on @p joystickIndex.
 *
 * Linear-scans @c di_ActiveKeySlots for any slot bound to the given
 * joystick; calls @c input_StopFFKey on the first one found. No-op
 * if the joystick has no active FF slot.
 */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_input_StopFFEffect(int joystickIndex) {
    int slot;
    if ((unsigned)joystickIndex >= 4u) {
        return;
    }
    for (slot = 0; slot < 16; ++slot) {
        struct di_ff_binding *bl = di_ActiveKeySlots_7ACEE0[slot].key.ffBinding;
        if (di_ActiveKeySlots_7ACEE0[slot].key.keyCode != -1
            && bl != NULL
            && bl->joystickIndex == (uint8_t)joystickIndex) {
            (void)input_StopFFKey_584D50(di_ActiveKeySlots_7ACEE0[slot].key.keyCode);
            return;
        }
    }
}

/**
 * @brief Report the DirectInput version negotiated by @c input_Init_586050.
 *
 * M9.1 hardcodes DI5 (0x0500); so this always reports 5 / 0.
 * Exposed because the WinForms demo's status bar displays it.
 *
 * @param major Out; major version digit (5).
 * @param minor Out; minor version digit (0).
 * @return 1 always.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetVersion(int *major, int *minor) {
    if (major != NULL) {
        *major = (int)((di_Version_7ACFA4 >> 8) & 0xFF);
    }
    if (minor != NULL) {
        *minor = (int)(di_Version_7ACFA4 & 0xFF);
    }
    return 1;
}
