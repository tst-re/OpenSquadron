/**
 * @file controller.h
 * @brief Controller layer: maps joystick, mouse and keyboard input onto
 *        34 game events and five smoothed analog axes, and plays back
 *        recorded demo streams.
 *
 * Event codes 0..33 index the binding table (one row per device: joystick,
 * mouse, keyboard primary / secondary / tertiary). Each row entry is a
 * 16-bit button mask (joystick, mouse) or a key index (keyboard).
 *
 * Original source file: controller.c (RoguePC/src/main).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <windows.h>   /* BOOL */

/* ================================================================== */
/*  Types                                                              */
/* ================================================================== */

/**
 * @brief Game event (key function) codes: the slots of a binding table and
 *        the eventCode of @c controller_IsEventActive_46833E. Names are the
 *        game's own config constants (game_GameConstants_602F10, KEYFN_*).
 */
enum controller_keyfn {
    KEYFN_PAUSE               = 0,
    KEYFN_CAMERA_CYCLE        = 1,
    KEYFN_CAMERA_DROP         = 2,
    KEYFN_CAMERA_ROTATE       = 3,
    KEYFN_CAMERA_0            = 4,
    KEYFN_CAMERA_1            = 5,
    KEYFN_CAMERA_2            = 6,
    KEYFN_UP                  = 7,
    KEYFN_DOWN                = 8,
    KEYFN_BRAKES              = 9,
    KEYFN_LEFT_BRAKE          = 10,
    KEYFN_RIGHT_BRAKE         = 11,
    KEYFN_THRUST              = 12,
    KEYFN_FIRE_MAIN           = 13,
    KEYFN_FIRE_SECONDARY      = 14,
    KEYFN_FIRE_MODE           = 15,
    KEYFN_ROLL                = 16,
    KEYFN_SPECIAL             = 17,
    KEYFN_YAW_LEFT            = 18,
    KEYFN_YAW_RIGHT           = 19,
    KEYFN_PITCH_UP            = 20,
    KEYFN_PITCH_DOWN          = 21,
    KEYFN_PAN_CAM_LEFT        = 22,
    KEYFN_PAN_CAM_RIGHT       = 23,
    KEYFN_PAN_CAM_UP          = 24,
    KEYFN_PAN_CAM_DOWN        = 25,
    KEYFN_PRESET_PITCAM_LEFT  = 26,
    KEYFN_PRESET_PITCAM_RIGHT = 27,
    KEYFN_PRESET_PITCAM_FRONT = 28,
    KEYFN_PRESET_PITCAM_BACK  = 29,
    KEYFN_MAX                 = 34
};

/**
 * @brief Axis function codes: the second index of
 *        controller_DeviceSmoothedAxes_706920[slot][axis]. Names are the
 *        game's own config constants (AXISFN_*).
 */
enum controller_axisfn {
    AXISFN_PITCH         = 0,
    AXISFN_TURN          = 1,
    AXISFN_ACCEL         = 2,
    AXISFN_PAN_CAM_VERT  = 3,
    AXISFN_PAN_CAM_HORIZ = 4,
    AXISFN_MAX           = 5
};

/**
 * @brief One recorded demo frame. 12 bytes.
 *
 * A demo stream loaded by @c controller_LoadDemoFile_46625A is an array of
 * these. @c controller_TickDemoJoystick_4663C8 feeds axisX / axisY /
 * buttons into a joystick slot; @c controller_GetDemoFrameDt_466549
 * returns @c frameDt.
 */
struct controller_demo_frame {
    float    frameDt;        /* +0x00 recorded frame time, seconds */
    uint16_t buttons;        /* +0x04 */
    int16_t  axisX;          /* +0x06 */
    int16_t  axisY;          /* +0x08 */
    uint16_t _reserved;      /* +0x0A */
};
_Static_assert(sizeof(struct controller_demo_frame) == 12, "controller_demo_frame must be 12 bytes");
_Static_assert(offsetof(struct controller_demo_frame, buttons) == 0x04, "controller_demo_frame.buttons at +0x04");
_Static_assert(offsetof(struct controller_demo_frame, axisX) == 0x06, "controller_demo_frame.axisX at +0x06");

/**
 * @brief A pair of event codes that must not share a physical binding.
 *        4 bytes. Table @c controller_ConflictCheckPairs_5F8060[16].
 */
struct controller_event_pair {
    uint16_t eventA;
    uint16_t eventB;
};
_Static_assert(sizeof(struct controller_event_pair) == 4, "controller_event_pair must be 4 bytes");

/**
 * @brief Per-device axis ramp timers (force-feedback ramp). 24 bytes.
 *        Array @c controller_DeviceRampState_7068C0[4].
 */
struct controller_ramp_state {
    float axisRampX;
    float axisRampY;
    float axisRampZ;
    float axisRampRx;
    float axisRampRy;
    float axisRampRz;
};
_Static_assert(sizeof(struct controller_ramp_state) == 24, "controller_ramp_state must be 24 bytes");

/**
 * @brief Previous-frame joystick mirror used for edge detection. 28 bytes.
 *        Array @c controller_JoystickShadow_707120[4].
 */
struct controller_joystick_shadow {
    int     previousButtons;
    int16_t axisX;
    int16_t axisY;
    int16_t axisZ;
    int16_t axisRx;
    int16_t axisRy;
    int16_t axisRz;
    int16_t _reserved[6];
};
_Static_assert(sizeof(struct controller_joystick_shadow) == 28, "controller_joystick_shadow must be 28 bytes");

/**
 * @brief Previous-frame mouse mirror used for edge detection. 16 bytes.
 *        Singleton @c controller_MouseShadow_7068A0.
 */
struct controller_mouse_shadow {
    int  previousDeltaX;
    int  previousDeltaY;
    int  previousDeltaZ;
    char previousConsumed;
    char _pad[3];
};
_Static_assert(sizeof(struct controller_mouse_shadow) == 16, "controller_mouse_shadow must be 16 bytes");

/**
 * @brief Joystick block of a stored configuration record, read by
 *        @c controller_ApplyPlayerConfig_4668B5 (low byte of each word).
 */
struct controller_joystick_config_src {
    char joystickEnabled;
    char _pad0;
    char invertJoyX;
    char _pad1;
    char invertJoyY;
    char _pad2;
    char invertJoyZ;
    char _pad3;
};
_Static_assert(sizeof(struct controller_joystick_config_src) == 8, "controller_joystick_config_src must be 8 bytes");

/**
 * @brief Mouse block of a stored configuration record, read by
 *        @c controller_ApplyPlayerConfig_4668B5.
 */
struct controller_mouse_config_src {
    char     mouseEnabled;
    char     _pad0;
    char     invertMouseX;
    char     _pad1;
    char     invertMouseY;
    char     _pad2;
    char     invertMouseZ;
    char     _pad3;
    uint16_t mouseSensitivity;
};
_Static_assert(sizeof(struct controller_mouse_config_src) == 10, "controller_mouse_config_src must be 10 bytes");

/**
 * @brief Demo playback state: settings saved while a demo or replay runs,
 *        the demo stream cursor and the preferred joystick slot. 32 bytes.
 *        Singleton @c controller_DemoState_64AEC0.
 */
struct controller_demo_state {
    int32_t                       savedLoadSaveFlags;   /* +0x00 */
    int8_t                        savedSpeechVolume;    /* +0x04 */
    int8_t                        savedSfxVolume;       /* +0x05 */
    int8_t                        savedMusicVolume;     /* +0x06 */
    int8_t                        _pad1;                /* +0x07 */
    int32_t                       savedOptions;         /* +0x08 */
    struct controller_demo_frame *currentDemoData;      /* +0x0C */
    int8_t                        savedLanguage;        /* +0x10 */
    int8_t                        _pad2[3];             /* +0x11 */
    uint8_t                       preferredJoystick;    /* +0x14 */
    int8_t                        _pad3[7];             /* +0x15 */
    int32_t                       demoFrameIndex;       /* +0x1C */
};
_Static_assert(sizeof(struct controller_demo_state) == 32, "controller_demo_state must be 32 bytes");
_Static_assert(offsetof(struct controller_demo_state, currentDemoData) == 0x0C, "controller_demo_state.currentDemoData at +0x0C");
_Static_assert(offsetof(struct controller_demo_state, preferredJoystick) == 0x14, "controller_demo_state.preferredJoystick at +0x14");
_Static_assert(offsetof(struct controller_demo_state, demoFrameIndex) == 0x1C, "controller_demo_state.demoFrameIndex at +0x1C");

/**
 * @brief Device enable flags and per-axis invert / sensitivity settings.
 *        40 bytes. Singleton @c controller_DeviceConfig_5F7FC8.
 *
 * Mouse arrays are indexed by mouse axis 0..2 (X, Y, Z).
 */
struct controller_device_config {
    uint8_t  joystickEnabled;    /* +0x00 */
    int8_t   _pad1[3];           /* +0x01 */
    int8_t   mouseEnabled;       /* +0x04 */
    int8_t   _pad2[3];           /* +0x05 */
    int8_t   keyboardEnabled;    /* +0x08 */
    int8_t   _pad3[3];           /* +0x09 */
    int8_t   invertJoyX;         /* +0x0C */
    int8_t   invertJoyY;         /* +0x0D */
    int8_t   invertJoyZ;         /* +0x0E */
    int8_t   _pad4;              /* +0x0F */
    int8_t   invertMouse[3];     /* +0x10 */
    int8_t   _pad5[5];           /* +0x13 */
    int32_t  mouseSensitivity[3];/* +0x18 */
    int32_t  _pad6;              /* +0x24 */
};
_Static_assert(sizeof(struct controller_device_config) == 40, "controller_device_config must be 40 bytes");
_Static_assert(offsetof(struct controller_device_config, mouseEnabled) == 0x04, "controller_device_config.mouseEnabled at +0x04");
_Static_assert(offsetof(struct controller_device_config, keyboardEnabled) == 0x08, "controller_device_config.keyboardEnabled at +0x08");
_Static_assert(offsetof(struct controller_device_config, invertJoyX) == 0x0C, "controller_device_config.invertJoyX at +0x0C");
_Static_assert(offsetof(struct controller_device_config, invertMouse) == 0x10, "controller_device_config.invertMouse at +0x10");
_Static_assert(offsetof(struct controller_device_config, mouseSensitivity) == 0x18, "controller_device_config.mouseSensitivity at +0x18");

/* ================================================================== */
/*  Globals (definitions in controller.c)                              */
/* ================================================================== */

/** @brief Demo playback state @ 0x64AEC0. */
extern struct controller_demo_state controller_DemoState_64AEC0;

/**
 * @brief Device configuration @ 0x5F7FC8. Initial value: all three devices
 *        enabled, joystick Y and mouse Y inverted, mouse sensitivity 200 on
 *        every axis.
 */
extern struct controller_device_config controller_DeviceConfig_5F7FC8;

/** @brief The four built-in binding presets (uint16[36] each, 34 used). */
extern const uint16_t                     *controller_ControlSetPresets_5F7FF0[4];
/** @brief Demo stream base names, "demo/<name>_DEM". */
extern char                               *controller_DemoDataName_5F8048[6];
/** @brief Event pairs checked by @c controller_CheckBindingConflicts_468AC5. */
extern struct controller_event_pair        controller_ConflictCheckPairs_5F8060[16];
extern float                               controller_KeyboardRampedX_64AEE0;
extern float                               controller_KeyboardRampedY_64AEE4;
extern float                               controller_MouseDeltaAccum_64AEE8[3];
extern float                               controller_MouseRampTime_64AEF8[3];
extern struct controller_mouse_shadow      controller_MouseShadow_7068A0;
extern struct controller_ramp_state        controller_DeviceRampState_7068C0[4];
/** @brief Smoothed axes per device [joystick, mouse, keyboard][axis 0..4]; row 0 holds the sum after each frame. */
extern float                               controller_DeviceSmoothedAxes_706920[3][5];
extern uint8_t                             controller_KeyboardConsumed_706961[256];
/** @brief Consumed-button masks (joystick, mouse); set by ConsumeEvent, cleared by ReleaseEvent. */
extern int16_t                             controller_DeviceActiveState_706C68[3];
/** @brief Joystick axis map: 1..6 axisX..axisRz, 7 POV, other = unmapped. */
extern uint16_t                            controller_AxisMapA_706C80[5];
/** @brief Mouse axis map: 1..3 delta x/y/z, 0 = unmapped. */
extern uint16_t                            controller_AxisMapB_706C8A[5];
/** @brief Binding table [joystick, mouse, keyboard x3][event 0..33]. */
extern uint16_t                            controller_BindingMap_706CA0[5][34];
extern uint16_t                            controller_KeyboardEventConsumed_706E00[34];
/** @brief Per-event hold timers (seconds) [binding row][column]. */
extern float                               controller_DeviceEventAxisShadow_706E60[5][34];
extern struct controller_joystick_shadow   controller_JoystickShadow_707120[4];

/* ================================================================== */
/*  Demo playback                                                      */
/* ================================================================== */

/**
 * @brief Before a demo or replay session: save game_Options and force option bit 0 on.
 * @details Only when game_Options has bit 0x20 (demo playback) or 0x40: saves the options into the demo
 *          state, sets bit 0 and sets game_AssetVariant and game_opkgType to 1.
 */
void __cdecl controller_SaveOptionsForDemo_4661A0(void);

/**
 * @brief After a demo or replay session: restore the saved load/save flags, options, language and
 *        volumes, then re-initialise audio.
 */
void __cdecl controller_RestoreOptionsAfterDemo_46620C(void);

/**
 * @brief Load demo stream @p index and start demo playback.
 * @param index Demo number 0..5 (not range-checked).
 *
 * Original: controller.c
 */
void __cdecl controller_LoadDemoFile_46625A(int index);

/**
 * @brief Save the live audio / load-save settings and install the fixed demo-playback settings; rewinds
 *        the demo stream.
 *
 * Original: controller.c
 */
void __cdecl controller_StartDemoPlayback_4662C5(void);

/**
 * @brief Feed one recorded demo frame into a joystick slot and detect the end of the demo.
 * @param player Joystick slot index into input_JoystickStates_7048C0[4].
 * @param demo Demo frame array.
 */
void __cdecl controller_TickDemoJoystick_4663C8(int player, struct controller_demo_frame *demo);

/**
 * @brief Return the recorded frame time of the current demo frame, or @p liveDt once the stream has run
 *        out (frame index >= 900).
 * @param liveDt Frame time measured this tick, seconds.
 * @return Recorded frame time or @p liveDt.
 */
float __cdecl controller_GetDemoFrameDt_466549(float liveDt);

/* ================================================================== */
/*  Configuration / reset                                              */
/* ================================================================== */

/**
 * @brief Clear the live and filtered input state of one device class.
 * @param device 0 = joystick, 1 = mouse, 2 = keyboard.
 */
void __cdecl controller_ResetDeviceState_466570(int device);

/**
 * @brief Load one of the four built-in binding presets into a binding row.
 * @param device Binding row index (no upper bound check).
 * @param set Preset index 0..3.
 *
 * Original: controller.c
 */
void __cdecl controller_LoadDevicePreset_4667F7(int device, int set);

/**
 * @brief Install a complete control configuration (bindings, axis maps, device options).
 * @param player Must be 0.
 * @param bindingsJoystick int16[34], binding row 0.
 * @param bindingsMouse int16[34], binding row 1.
 * @param bindingsKeyboardPrimary int16[34], binding row 2.
 * @param bindingsKeyboardSecondary int16[34], binding row 3.
 * @param bindingsKeyboardTertiary int16[34], binding row 4.
 * @param axisMapJoystick int16[5] joystick axis map.
 * @param axisMapMouse int16[5] mouse axis map.
 * @param joyCfg Joystick enable + invert flags.
 * @param mouseCfg Mouse enable + invert flags + sensitivity.
 *
 * Original: controller.c
 */
void __cdecl controller_ApplyPlayerConfig_4668B5(
        int player,
        const int16_t *bindingsJoystick,
        const int16_t *bindingsMouse,
        const int16_t *bindingsKeyboardPrimary,
        const int16_t *bindingsKeyboardSecondary,
        const int16_t *bindingsKeyboardTertiary,
        const int16_t *axisMapJoystick,
        const int16_t *axisMapMouse,
        const struct controller_joystick_config_src *joyCfg,
        const struct controller_mouse_config_src *mouseCfg);

/**
 * @brief Per-level setup: force language 0 during demo or replay and reset two craft-slot fields.
 */
void __cdecl controller_InitLevelPlayerState_466A73(void);

/* ================================================================== */
/*  Per-frame sampler                                                  */
/* ================================================================== */

/**
 * @brief Per-frame controller sampler: reads joystick, mouse and keyboard, maps them through the
 *        binding tables and updates the smoothed axes, the per-event hold timers and the ramp timers.
 * @param dt Frame delta time in seconds.
 */
void __cdecl controller_PerFrameUpdate_466AE7(float dt);

/**
 * @brief Mouse axis momentum fade: scales one accumulated mouse delta by the time since the last motion
 *        and advances the fade timer.
 * @param dt Frame delta time in seconds.
 * @param rawDelta Mouse delta of this axis (only tested for != 0).
 * @param accum [in,out] Accumulated delta of this axis.
 * @param rampTime [in,out] Fade timer of this axis.
 *
 * Original: controller.c
 */
void __cdecl controller_MouseAxisRamp_46811F(float dt, int16_t rawDelta, float *accum, float *rampTime);

/* ================================================================== */
/*  Event query API                                                    */
/* ================================================================== */

/**
 * @brief Convert a single-bit 16-bit binding mask to its bit index.
 * @param button Binding mask with one bit set.
 * @return Bit index 0..15.
 * @details Low byte non-zero: lowest set bit; otherwise highest set bit of the high byte. @p button
 *          must be non-zero.
 *
 * Original: controller.c
 */
int __cdecl controller_GetAxisIndex_46829C(uint16_t button);

/**
 * @brief Test whether a game event is currently held on the selected devices.
 * @param deviceFilter >= 0: joystick shadow slot, all devices; -1: mouse only; -2: keyboard only; <=
 *       -3: none.
 * @param eventCode Event code 0..33.
 * @return 1 if held on any selected and enabled device, else 0.
 */
int __cdecl controller_IsEventActive_46833E(int deviceFilter, enum controller_keyfn eventCode);

/**
 * @brief Largest per-event hold timer across the enabled devices.
 * @param deviceFilter Not used.
 * @param eventCode Event code 0..33.
 * @return Hold time in seconds (never negative).
 */
float __cdecl controller_GetEventAxisValue_46841C(int deviceFilter, int eventCode);

/**
 * @brief Store @p value (converted to float) into the per-event hold timer of every enabled device
 *        bound to @p eventCode.
 * @param deviceFilter Not used.
 * @param eventCode Event code 0..33.
 * @param value Integer value stored as float.
 */
void __cdecl controller_SetEventAxisValue_46855C(int deviceFilter, int eventCode, int value);

/**
 * @brief Mark an event consumed on every enabled device until it is released.
 * @param deviceFilter Not used.
 * @param eventCode Event code 0..33.
 * @return Always 1.
 */
int __cdecl controller_ConsumeEvent_46861E(int deviceFilter, int eventCode);

/**
 * @brief Clear the consumed mark of an event on every enabled device.
 * @param deviceFilter Not used.
 * @param eventCode Event code 0..33.
 * @return Always 1.
 */
int __cdecl controller_ReleaseEvent_468688(int deviceFilter, int eventCode);

/**
 * @brief Resolve an analog axis slot to the address of its raw source value.
 * @param device 0 = joystick, 1 = mouse.
 * @param axisIndex Axis slot 0..4.
 * @return Address of the raw axis value, or NULL.
 */
int16_t *__cdecl controller_ResolveAxisSource_468700(int device, int axisIndex);

/**
 * @brief Read the raw signed 16-bit value of an analog axis slot.
 * @param device 0 = joystick, 1 = mouse.
 * @param axisIndex Axis slot 0..4.
 * @return Raw axis value, or 0 when unmapped or disabled.
 *
 * Original: controller.c
 */
int16_t __cdecl controller_GetAxisRawInt16_46884A(int device, int axisIndex);

/**
 * @brief Test whether an analog axis is deflected past the device threshold (20 joystick, 5 mouse).
 * @param device 0 = joystick, 1 = mouse.
 * @param axisIndex Axis slot 0..4.
 * @return true if engaged.
 */
bool __cdecl controller_IsAxisEngaged_46888A(int device, int axisIndex);

/**
 * @brief Test a joystick button / POV mask against the preferred joystick.
 * @param slot Joystick shadow slot.
 * @param buttonMask 16-bit binding mask.
 * @return TRUE if a requested button is held or a requested POV direction is newly pressed.
 */
BOOL __cdecl controller_IsJoystickButtonDown_4688EC(int slot, int buttonMask);

/**
 * @brief Map the preferred joystick's POV hat to a direction bit (up 0x1000, right 0x2000, down 0x4000,
 *        left 0x8000; 0 centred).
 * @return Direction bit, 0, or the raw out-of-range POV value.
 * @details The POV value is in tenths of a degree (0xFFFF centred). A value above 3600 is returned
 *          unchanged. Returns 0 when the joystick is disabled or slot 0 is not active.
 *
 * Original: controller.c
 */
uint16_t __cdecl controller_GetPovDirectionBits_46893F(void);

/**
 * @brief Count event pairs that share one physical binding; when the count reaches 10 while the event
 *        is held, destroy the local player craft.
 * @return 1 when nothing fired, 0 after the player craft was destroyed.
 *
 * Original: controller.c
 */
char __cdecl controller_CheckBindingConflicts_468AC5(void);

/* ================================================================== */
/*  Joystick enumeration helpers                                       */
/* ================================================================== */

/**
 * @brief Set bit 0x40 in the axis mask of every enumerated joystick that reports at least one button.
 */
void controller_UpdateJoystickAxisMask_468E90(void);

/**
 * @brief Select the preferred joystick by matching the GUID saved under the registry value
 *        "JoystickGUID" against the enumerated devices; slot 0 when nothing matches.
 *
 * Original: controller.c
 */
void controller_SelectPreferredJoystick_468F07(void);

#ifdef __cplusplus
}
#endif
