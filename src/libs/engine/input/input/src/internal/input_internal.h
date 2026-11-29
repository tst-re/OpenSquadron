/**
 * @file input_internal.h
 * @brief Library-private shared state + forward declarations for
 *        the M9.2 keyboard + mouse bodies and the 9.3 joystick /
 *        FF bodies.
 *
 * Do NOT include from outside @c src/libs/input/ -- the public
 * surface is @c input/input.h.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <windows.h>

#define DIRECTINPUT_VERSION 0x0500
#include <dinput.h>

#include "input/types.h"
#include "input/init.h"   /* input_GetAppWindow -- consumed by di_Init* bodies */

/* ================================================================== */
/*  DirectInput factory + version cell                                 */
/* ================================================================== */

/**
 * @brief Root DirectInput factory. NULL until @c input_Init_586050
 *        succeeds, NULL again after @c input_Shutdown_5860C0.
 *
 * Original address: 0x7ACFA0.
 */
extern LPDIRECTINPUTA di_Interface_7ACFA0;

/**
 * @brief Version cell passed to @c DirectInputCreateA (binary: 0x0300
 *        on NT, 0x0500 otherwise; the port always writes
 *        @c DIRECTINPUT_VERSION).
 *
 * Original address: 0x7ACFA4. Its address is ALSO reused as the
 * loop-end marker for @c di_ActiveKeySlots_7ACEE0 (16 slots * 12 B
 * = 192 B, end exactly at 0x7ACFA0; +4 pad = 0x7ACFA4).
 */
extern DWORD di_Version_7ACFA4;

/* ================================================================== */
/*  Menu / FF lock flags                                               */
/* ================================================================== */

/* input_Locked_704246: menu polling lock flag. Non-zero blocks keyboard /
 * joystick menu-button polling. game_LevelState_704220.inputLocked (+0x26). */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/**
 * @brief Force-feedback lock flag (unsigned byte). Non-zero blocks
 *        FF-effect start / stop. Cleared by @c di_InitJoystickFF_585230,
 *        set from the config by @c input_SetForceFeedbackLock_5861E0.
 *
 * Original address: 0x7ACFA8.
 */
extern uint8_t input_FFLocked_7ACFA8;

/* ================================================================== */
/*  Detection-result struct (caller-owned)                              */
/* ================================================================== */

/**
 * @brief The single @c input_device_info instance filled by
 *        @c input_DetectDevices_5861B0.
 *
 * Original address: 0x704280 (1574 bytes).
 */
extern struct input_device_info input_DeviceInfo_704280;

/* ================================================================== */
/*  Per-type state-buffer pointers (written by input_RegisterDevice_5860F0)   */
/* ================================================================== */

/**
 * @brief Pointer to the caller's @c di_joystick_state[4] buffer.
 *        Written by @c input_RegisterDevice_5860F0 type 2; consumed by
 *        @c input_PollJoysticks_585770 (9.3).
 *
 * Original address: 0x6DEDD8.
 */
extern void *di_JoystickState_6DEDD8;

/**
 * @brief Pointer to the caller's @c input_keyboard_state buffer.
 *        Written by @c input_RegisterDevice_5860F0 type 3; consumed by
 *        @c input_PollKeyboard_585DB0 on every poll.
 *
 * Original address: 0x6DEDE4.
 */
extern struct input_keyboard_state *di_KeyboardStatePtr_6DEDE4;

/**
 * @brief Pointer to the caller's @c input_mouse_state buffer.
 *        Written by @c input_RegisterDevice_5860F0 type 4; consumed by
 *        @c input_PollMouse_585B80 on every poll.
 *
 * Original address: 0x6DEDDC.
 */
extern struct input_mouse_state *di_MouseStatePtr_6DEDDC;

/**
 * @brief Count of populated entries in @c di_JoystickData_7ACFAC
 *        (unsigned byte, 0..4). Written by
 *        @c di_EnumJoysticksCallback_585320.
 *
 * Original address: 0x7ACFA9.
 */
extern uint8_t di_JoystickCount_7ACFA9;

/* ================================================================== */
/*  Joystick + FF struct layouts (M9.3)                                 */
/* ================================================================== */

/**
 * @brief Per-effect record populated by
 *        @c di_EnumEffectsCallback_584F30. 276 bytes.
 *
 * @c gameType is an internal 1..7 enum derived from
 * @c DIEFFECTINFOA.dwEffType low byte; @c gameFlags packs 6 capability
 * bits from the high bits of @c dwEffType.
 */
struct di_ff_effect_entry {
    uint8_t gameType;
    uint8_t _pad1;
    uint8_t gameFlags;
    uint8_t _pad2;
    GUID    guid;
    char    name[256];
};
_Static_assert(sizeof(struct di_ff_effect_entry) == 276, "di_ff_effect_entry must be 276 bytes");

/**
 * @brief Header + fixed-capacity 64-entry effect array. 17668 bytes.
 *
 * Latent: if @c EnumEffects reports >64 effects, the callback writes
 * past @c entries[63] for guid / gameFlags / name (only @c gameType
 * is guarded). Unreached on consumer hardware (<= 20 effects per
 * driver).
 */
struct di_ff_effect_list {
    DWORD                     count;
    struct di_ff_effect_entry entries[64];
};
_Static_assert(sizeof(struct di_ff_effect_list) == 17668, "di_ff_effect_list must be 17668 bytes");

/**
 * @brief Per-joystick FF state composite. 17676 bytes.
 *
 * Replaces the opaque @c di_joystick_data.field_0264 buffer used
 * pre-M9.0.
 */
struct di_ff_state {
    struct di_ff_effect_list effects;
    uint8_t                  hasEffect;
    uint8_t                  _pad[3];
    LPDIRECTINPUTEFFECT      effect;
};
_Static_assert(sizeof(struct di_ff_state) == 17676, "di_ff_state must be 17676 bytes");

/**
 * @brief Per-joystick aggregated state record.
 *
 * Original address: @c di_JoystickData_7ACFAC[4] @ 0x7ACFAC.
 */
struct di_joystick_data {
    LPDIRECTINPUTDEVICEA   device;
    LPDIRECTINPUTDEVICE2A  device2;
    DIDEVICEINSTANCE_DX3A  deviceInfo;
    DIDEVCAPS              caps;
    struct di_ff_state     ffState;
    int16_t                axisMask;
    uint8_t                active;
    uint8_t                field_4773;
};
/* deviceInfo uses the SDK's 560-byte DIDEVICEINSTANCE_DX3A (dinput.h, defined
 * for DIRECTINPUT_VERSION >= 0x0500). The shipped binary calls GetDeviceInfo
 * with dwSize = 560; the 580-byte DIDEVICEINSTANCEA of the DX5+ headers would
 * shift every later field. Layout: device @0, device2 @4, deviceInfo @8,
 * caps @0x238, ffState @0x264, axisMask @0x4770, active @0x4772. */
_Static_assert(sizeof(DIDEVICEINSTANCE_DX3A) == 560, "DIDEVICEINSTANCE_DX3A must be 560 bytes");
_Static_assert(sizeof(DIDEVCAPS) == 44, "DIDEVCAPS must be 44 bytes");
_Static_assert(offsetof(struct di_joystick_data, caps) == 0x238, "di_joystick_data.caps offset");
_Static_assert(offsetof(struct di_joystick_data, ffState) == 0x264, "di_joystick_data.ffState offset");
_Static_assert(offsetof(struct di_joystick_data, axisMask) == 0x4770, "di_joystick_data.axisMask offset");
_Static_assert(offsetof(struct di_joystick_data, active) == 0x4772, "di_joystick_data.active offset");
_Static_assert(sizeof(struct di_joystick_data) == 18292, "di_joystick_data must be 18292 bytes");

/**
 * @brief Per-joystick records. Up to 4 slots, populated by
 *        @c di_EnumJoysticksCallback_585320.
 *
 * Original address: 0x7ACFAC.
 */
extern struct di_joystick_data di_JoystickData_7ACFAC[4];

/**
 * @brief Pointer to the active FF effect list during
 *        @c IDirectInputDevice2A::EnumEffects callback dispatch.
 *        Set by @c di_InitJoystickFF, read by
 *        @c di_EnumEffectsCallback.
 *
 * Original address: 0x6DEBD0.
 */
extern struct di_ff_effect_list *di_CurrentFFEffectList_6DEBD0;

/**
 * @brief Per-effect binding allocated by @c input_StartFFEffect_584C50.
 *        12 bytes; lifetime: from FindFreeKeySlot success until
 *        ReleaseKey frees it. Pointed to by @c di_key_entry.ffBinding.
 *
 * @c effectDesc is the caller's effect descriptor (WORD[0] = duration
 * in milliseconds). @c device2 is stored but never read;
 * @c joystickIndex selects the joystick whose template effect the
 * stop / poll loops query.
 */
struct di_ff_binding {
    const uint16_t *effectDesc;
    void           *device2;
    uint8_t         joystickIndex;
    char            _pad[3];
};
_Static_assert(sizeof(struct di_ff_binding) == 12, "di_ff_binding must be 12 bytes");

/* ================================================================== */
/*  Mouse device globals (M9.2)                                        */
/* ================================================================== */

/**
 * @brief @c IDirectInputDeviceA pointer for the system mouse.
 *        Filled by @c di_InitMouse_585AC0 via
 *        @c IDirectInput::CreateDevice.
 *
 * Original address: 0x7BEFB4.
 */
extern LPDIRECTINPUTDEVICEA di_MouseDevice_7BEFB4;

/**
 * @brief Mouse @c DIDEVICEINSTANCEA record, populated by
 *        @c GetDeviceInfo inside @c di_InitMouse_585AC0.
 *
 * Original address: 0x7BEFB8. Size: 560 bytes (DIDEVICEINSTANCE_DX3A);
 * the binary writes @c dwSize = 560 before the call.
 */
extern DIDEVICEINSTANCE_DX3A di_MouseDeviceInfo_7BEFB8;

/**
 * @brief Mouse @c DIDEVCAPS record, populated by
 *        @c GetCapabilities inside @c di_InitMouse_585AC0.
 *        @c input_DetectMouse reads @c dwButtons from here.
 *
 * Original address: 0x7BF1EC.
 */
extern DIDEVCAPS di_MouseCaps_7BF1EC;

/**
 * @brief Mouse "device created + queried OK" flag. Set to 1 at the
 *        tail of @c di_InitMouse_585AC0; cleared on early return.
 *        Gates @c PollMouse and @c DetectMouse.
 *
 * Original address: 0x7BF1E8.
 */
extern uint8_t di_MouseInitialized_7BF1E8;

/**
 * @brief Mouse "acquired / first-poll-will-re-acquire" flag.
 *        Set to 1 by @c di_InitMouse; toggled to 0 when an Acquire
 *        attempt fails. The optimistic set at init means the first
 *        @c PollMouse skips the initial Acquire call.
 *
 * Original address: 0x7BF1E9.
 */
extern uint8_t di_MouseAcquired_7BF1E9;

/* ================================================================== */
/*  Keyboard device globals (M9.2)                                     */
/* ================================================================== */

/**
 * @brief @c IDirectInputDeviceA pointer for the system keyboard.
 *        Filled by @c di_InitKeyboard_585CF0.
 *
 * Original address: 0x7BED7C.
 */
extern LPDIRECTINPUTDEVICEA di_KeyboardDevice_7BED7C;

/**
 * @brief Keyboard @c DIDEVICEINSTANCE_DX3A record (560 bytes).
 *
 * Original address: 0x7BED80.
 */
extern DIDEVICEINSTANCE_DX3A di_KeyboardDeviceInfo_7BED80;

/**
 * @brief Keyboard "device created OK" flag. Does NOT cover
 *        @c GetCapabilities (keyboards have no useful caps);
 *        @c DetectKeyboard only consults this + the DeviceInfo
 *        record.
 *
 * Original address: 0x7BEFB0.
 */
extern uint8_t di_KeyboardInitialized_7BEFB0;

/**
 * @brief Keyboard "acquired" flag. Same optimistic semantics as
 *        the mouse counterpart.
 *
 * Original address: 0x7BEFB1.
 */
extern uint8_t di_KeyboardAcquired_7BEFB1;

/* ================================================================== */
/*  Shared WndProc event queue (owned by keyboard init)                */
/* ================================================================== */

/**
 * @brief Critical section guarding the shared event queue.
 *        Initialised inside @c di_InitKeyboard_585CF0; used by
 *        @c input_HandleKeyEvent_585F10 (producer) and
 *        @c input_PollKeyboard_585DB0 / @c input_PollMouse_585B80
 *        (consumers -- the mouse poll drains too on platforms that
 *        funnel mouse events through the same queue).
 *
 * Original address: 0x6DE5B0.
 */
extern CRITICAL_SECTION di_EventCriticalSection_6DE5B0;

/**
 * @brief Number of events currently queued in
 *        @c di_EventBuffer_6DEBD8 (unsigned byte). Bounded at 64;
 *        additional producer calls drop the event silently.
 *
 * Original address: 0x6DEDE0.
 */
extern uint8_t di_EventQueueHead_6DEDE0;

/**
 * @brief Master enable for the shared event queue. Set by
 *        @c di_InitKeyboard; @c HandleKeyEvent bails out when
 *        clear. Never cleared in the shipped binary; exists so the
 *        WndProc can be hooked before DirectInput bring-up without
 *        crashing.
 *
 * Original address: 0x6DEDE8.
 */
extern uint8_t di_EventQueueEnabled_6DEDE8;

/**
 * @brief The shared 64-entry event ring. Written by
 *        @c input_HandleKeyEvent; drained by
 *        @c input_PollKeyboard into the per-device state's
 *        @c events[] slot.
 *
 * Original address: 0x6DEBD8. Total: 64 * 8 B = 512 B.
 */
extern struct di_event di_EventBuffer_6DEBD8[64];

/* ================================================================== */
/*  FF active-key slots + 128-entry key map                             */
/* ================================================================== */

/**
 * @brief 16 active force-feedback key slots (192 bytes). Cleared
 *        by @c input_InitKeyState_5852C0 on startup; entries with
 *        @c key.keyCode == -1 are empty.
 *
 * Original address: 0x7ACEE0.
 */
extern struct di_key_slot di_ActiveKeySlots_7ACEE0[16];

/**
 * @brief FF key-code generator. @c input_FindFreeKeySlot_584B20
 *        pre-increments it and stores the result as the claimed
 *        slot's @c keyCode (wrapping -1 to 0); cleared by
 *        @c input_InitKeyState_5852C0.
 *
 * Original address: 0x6DE5C8.
 */
extern int di_NextFFKeyCode_6DE5C8;

/**
 * @brief 128-entry key map, 12 bytes per entry. Flat
 *        @c int[384] for stride-3 walking to match the binary.
 *
 * Original address: 0x6DE5D0.
 */
extern int di_KeyMap_6DE5D0[128 * 3];

/**
 * @brief Number of populated entries in @c di_KeyMap_6DE5D0.
 *
 * Original address: 0x6DEBD4.
 */
extern int di_KeyMapCount_6DEBD4;

/* ================================================================== */
/*  Scan-code display table (rodata)                                   */
/* ================================================================== */

/**
 * @brief 118-entry DIK -> display-name table. 117 real rows plus
 *        one @c { -1, <padding> } sentinel.
 *
 * Original address: 0x609ED8 (rodata).
 */
extern const struct input_scancode_entry input_ScanCodeTable_609ED8[118];

/* ================================================================== */
/*  DirectInput data-format blobs                                      */
/* ================================================================== */

/* The binary carries private copies of @c c_dfDIMouse (@c 0x5BB400)
 * and @c c_dfDIKeyboard (@c 0x5BC420); the port passes the SDK
 * globals @c &c_dfDIMouse + @c &c_dfDIKeyboard (exposed by
 * @c dinput.lib) to @c SetDataFormat directly. Byte-identical per
 * DX5 spec; see input_{mouse,keyboard}.c for the full rationale. */

/* ================================================================== */
/*  Function forward decls                                             */
/* ================================================================== */

/* Init sub-calls, fired by input_Init_586050 on success. */
void di_InitMouse_585AC0(void);
void di_InitJoystick_585700(void);
void di_InitKeyboard_585CF0(void);

/* Device teardown -- counterparts to di_Init*, fired by input_Shutdown_5860C0. */
void di_ShutdownJoysticks_585730(void);
void di_ShutdownMouse_585B70(void);
void di_ShutdownKeyboard_585DA0(void);

/* DetectDevices sub-calls (9.2 keyboard + mouse, 9.3 joystick). */
void input_DetectKeyboard_585F80(struct input_keyboard_info *info);
void input_DetectJoysticks_585990(struct input_joystick_info info[4]);
void input_DetectMouse_585C60(struct input_mouse_info *info);

/* PollAll sub-calls (9.2 keyboard + mouse, 9.3 joystick + FF). */
void input_PollActiveKeys_584ED0(void);
int  input_PollJoysticks_585770(void);
int  input_PollMouse_585B80(void);
int  input_PollKeyboard_585DB0(void);

/* Per-device Acquire helpers (9.2 / 9.3 joystick). */
int  input_AcquireMouse_585C40(void);
int  input_AcquireKeyboard_585EF0(void);
int  input_AcquireJoystick_585970(int joystickIndex);

/* WndProc seam (9.2). */
void input_HandleKeyEvent_585F10(int data, int16_t code, int8_t flags);

/* FF lifecycle (M9.3 -- input_ff.c). */
void          di_InitJoystickFF_585230(LPDIRECTINPUTDEVICE2A device,
                                       struct di_ff_state *ff);
void          di_ReleaseJoystickFF_5852A0(void *unused,
                                          struct di_ff_state *ff);
int           di_CreateJoystickSineEffect_584BA0(LPDIRECTINPUTDEVICE2A device,
                                                 LPDIRECTINPUTEFFECT *effectOut);
BOOL CALLBACK di_EnumEffectsCallback_584F30(LPCDIEFFECTINFOA pdei, LPVOID pvRef);

/* FF runtime helpers (M9.3 -- input_ff.c). */
int  input_FindFreeKeySlot_584B20(void);
void input_ReleaseKey_584B70(int keyCode);
int  __fastcall input_StartFFEffect_584C50(uint8_t joystickIndex, const uint16_t *effectDesc);
int  __fastcall input_StopFFKey_584D50(int keyCode);
int  __fastcall input_IsFFKeyActive_584DF0(int keyCode);
void input_StopAllActiveFFEffects_584E20(void);
void input_StopAllPendingFFEffects_5852F0(void);
void input_StopPendingFFEffectsForLock_586200(void);

/* Console single-char input (CRT _getch / _getch_nolock -- input_console.c). */
int  crt_lib_getch_5A4340(void);
int  crt_lib_getch_lk_5A4370(void);

/* Menu dispatcher (input_menu.c). */
unsigned int input_GetMenuButtons_43E4D2(uint8_t controllerIndex);
unsigned int input_PollMenuButtons_43E5A7(uint8_t controllerIndex);

/* M9.3 controller.lib reads through this accessor; defined in
 * input_joystick.c. Kept at the public surface in input/joystick.h
 * but also forward-declared here for in-lib callers. */
const GUID *input_GetJoystickGuidInstance_585320(unsigned index);

#ifdef __cplusplus
}
#endif
