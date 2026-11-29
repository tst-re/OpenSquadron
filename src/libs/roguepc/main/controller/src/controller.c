/**
 * @file controller.c
 * @brief Controller layer: demo playback, binding configuration, the
 *        per-frame input sampler and the event query API.
 *
 * Reads the device poll output owned by input.lib
 * (input_JoystickStates_7048C0, game_MouseState_7041F0,
 * game_KeyboardState_704980) and maps it through
 * controller_BindingMap_706CA0 onto 34 game events and five smoothed
 * analog axes.
 *
 * Original source file: controller.c (RoguePC/src/main).
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>
#include <objbase.h>            /* StringFromGUID2, OLECHAR */

#include "controller/controller.h"
#include "input/game_state.h"       /* input_JoystickStates_7048C0 + mirror */
#include "input/types.h"            /* struct input_device_info */
#include "registry/registry_app.h"

#include "internal/controller_internal.h"

/* ================================================================== */
/*  Assert strings (.rdata)                                            */
/* ================================================================== */

const char CONTROLLER_C_5F80DC[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char CURRENT_DEMO_DATA_NEQ_NULL_5F810C[] = "current_demo_data != NULL";
const char CONTROLLER_C_5F8128[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char ZERO_LTEQ_PLAYER_5F8158[]           = "0 <= player";
const char CONTROLLER_C_5F8164[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char ZERO_LTEQ_SET_5F8194[]              = "0 <= set";
const char CONTROLLER_C_5F81A0[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char SET_LT_MAX_CONTROL_SETS_5F81D0[]    = "set < MAX_CONTROL_SETS";
const char CONTROLLER_C_5F81E8[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char ZERO_LTEQ_PLAYER_5F8218[]           = "0 <= player";
const char CONTROLLER_C_5F8224[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char PLAYER_LT_MAX_PLAYERS_5F8254[]      = "player < MAX_PLAYERS";
const char CONTROLLER_C_5F826C[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char BUTTON_AND_0XFFFF_NEQ_ZERO_5F829C[] = "(button & 0xffff) != 0";
const char CONTROLLER_C_5F82C4[]               = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c";
const char GUIDSTRLEN_5F82F4[]                 = "guidStrLen";

/* ================================================================== */
/*  Owned globals                                                      */
/* ================================================================== */

/** @brief Demo playback state @ 0x64AEC0 (zero-initialised). */
struct controller_demo_state controller_DemoState_64AEC0;

/**
 * @brief Device configuration @ 0x5F7FC8.
 *
 * Initial value (bytes of the original .data): joystick, mouse and keyboard
 * enabled; invertJoyY = 1 and invertMouse[1] = 1, every other invert flag
 * 0; mouse sensitivity 200 on each axis.
 */
struct controller_device_config controller_DeviceConfig_5F7FC8 = {
    /* joystickEnabled  */ 1, { 0, 0, 0 },
    /* mouseEnabled     */ 1, { 0, 0, 0 },
    /* keyboardEnabled  */ 1, { 0, 0, 0 },
    /* invertJoyX/Y/Z   */ 0, 1, 0, /* _pad4 */ 0,
    /* invertMouse[3]   */ { 0, 1, 0 }, { 0, 0, 0, 0, 0 },
    /* mouseSensitivity */ { 200, 200, 200 },
    /* _pad6            */ 0,
};

/* ================================================================== */
/*  Control-set presets (.rdata @ 0x5FB3B0, 4 blocks x 72 bytes)        */
/* ================================================================== */

/* Each block is 36 int16 (72 bytes); only the first 34 are used as
 * event -> binding entries. Block addresses: 0x5FB3B0, 0x5FB3F8, 0x5FB440,
 * 0x5FB488. */
static const int16_t controller_preset_5FB3B0[36] = {
    0x0200, 0x0004, 0x0020, 0x0020, 0x0020, 0x0020, 0x0020, 0x0020,
    0x0020, 0x0080, 0x0080, 0x0080, 0x0040, 0x0001, 0x0002, 0x0010,
    0x0020, 0x0008, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0
};
static const int16_t controller_preset_5FB3F8[36] = {
    0x0200, 0x0004, (int16_t)0x8000, 0x0020, (int16_t)0x8000, (int16_t)0x8000, (int16_t)0x8000, (int16_t)0x8000,
    (int16_t)0x8000, 0x0080, 0x0080, 0x0080, 0x0040, 0x0001, 0x0002, 0x0010,
    0x0020, 0x0008, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0
};
static const int16_t controller_preset_5FB440[36] = {
    0x0200, 0x0010, 0x0010, 0x0010, 0x0010, 0x0010, 0x0010, 0x0010,
    0x0010, 0x0080, 0x0080, 0x0080, 0x0040, 0x0001, 0x0002, 0x0004,
    0x0008, 0x0010, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0
};
static const int16_t controller_preset_5FB488[36] = {
    0x0200, 0x0010, 0x0010, 0x0010, 0x0010, 0x0010, 0x0010, 0x0010,
    0x0010, 0x0080, 0x0080, 0x0080, 0x0040, 0x0001, 0x0002, 0x0004,
    0x0008, 0x0010, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0
};

/* Pointer order @ 0x5F7FF0. */
const int16_t *controller_ControlSetPresets_5F7FF0[4] = {
    controller_preset_5FB440,
    controller_preset_5FB3B0,
    controller_preset_5FB3F8,
    controller_preset_5FB488
};

char *controller_DemoDataName_5F8048[6] = { "c1_l1", "c2_l1", "c2_l3", "c3_l1", "c3_l2", "c5_l2" };

struct controller_event_pair controller_ConflictCheckPairs_5F8060[16] = {
    { 7u, 8u },   { 12u, 9u },  { 9u, 10u },  { 9u, 11u },
    { 18u, 19u }, { 20u, 21u }, { 4u, 5u },   { 5u, 6u },
    { 6u, 4u },   { 1u, 2u },   { 26u, 27u }, { 26u, 28u },
    { 26u, 29u }, { 27u, 28u }, { 27u, 29u }, { 28u, 29u }
};

float                              controller_KeyboardRampedX_64AEE0;
float                              controller_KeyboardRampedY_64AEE4;
float                              controller_MouseDeltaAccum_64AEE8[3];
float                              controller_MouseRampTime_64AEF8[3];
struct controller_mouse_shadow     controller_MouseShadow_7068A0;
struct controller_ramp_state       controller_DeviceRampState_7068C0[4];
float                              controller_DeviceSmoothedAxes_706920[3][5];
uint8_t                            controller_KeyboardConsumed_706961[256];
int16_t                            controller_DeviceActiveState_706C68[3];
uint16_t                           controller_AxisMapA_706C80[5];
uint16_t                           controller_AxisMapB_706C8A[5];
uint16_t                           controller_BindingMap_706CA0[5][34];
uint16_t                           controller_KeyboardEventConsumed_706E00[34];
/* Five rows: the keyboard sampler walks rows 2..4 and GetEventAxisValue /
 * SetEventAxisValue address rows [kbSlot + 2] for kbSlot 0..2. The gap to
 * the next global (0x707120 - 0x706E60 = 704 bytes) holds 5 * 34 floats. */
float                              controller_DeviceEventAxisShadow_706E60[5][34];
struct controller_joystick_shadow  controller_JoystickShadow_707120[4];

/* ================================================================== */
/*  Demo playback                                                      */
/* ================================================================== */

void __cdecl controller_SaveOptionsForDemo_4661A0(void)
{
    if ( (game_Options_704240 & 0x20) != 0 || (game_Options_704240 & 0x40) != 0 )
    {
        controller_DemoState_64AEC0.savedOptions = (int32_t)game_Options_704240;
        game_Options_704240 |= 1u;
        game_AssetVariant_704FE0 = (int16_t)((game_Options_704240 & 1) != 0);
        game_opkgType_704FF4 = game_AssetVariant_704FE0;
    }
}

void __cdecl controller_RestoreOptionsAfterDemo_46620C(void)
{
    loadsave_Flags_70423C[0] = (uint32_t)controller_DemoState_64AEC0.savedLoadSaveFlags;
    game_Options_704240 = (uint32_t)controller_DemoState_64AEC0.savedOptions;
    game_ControlPreset_704225 = (uint8_t)controller_DemoState_64AEC0.savedLanguage;
    game_Volumes_704250[GAME_VOLUME_MUSIC] = (uint8_t)controller_DemoState_64AEC0.savedSpeechVolume;
    game_Volumes_704250[GAME_VOLUME_SFX] = (uint8_t)controller_DemoState_64AEC0.savedSfxVolume;
    game_Volumes_704250[GAME_VOLUME_SPEECH] = (uint8_t)controller_DemoState_64AEC0.savedMusicVolume;
    game_InitAudio_43BD11();
}

void __cdecl controller_LoadDemoFile_46625A(int index)
{
    char buffer[32];

    sprintf(buffer, "demo/%s_DEM", controller_DemoDataName_5F8048[index]);
    controller_DemoState_64AEC0.currentDemoData =
        (struct controller_demo_frame *)data_LoadRawDataDefault_469116(buffer);
    if ( !controller_DemoState_64AEC0.currentDemoData )
        _assert(CURRENT_DEMO_DATA_NEQ_NULL_5F810C, CONTROLLER_C_5F80DC, 493);
    controller_StartDemoPlayback_4662C5();
    game_Options_704240 |= 0x20u;
}

void __cdecl controller_StartDemoPlayback_4662C5(void)
{
    controller_DemoState_64AEC0.savedLoadSaveFlags = (int32_t)loadsave_Flags_70423C[0];
    controller_DemoState_64AEC0.savedSpeechVolume = (int8_t)game_Volumes_704250[GAME_VOLUME_MUSIC];
    controller_DemoState_64AEC0.savedSfxVolume = (int8_t)game_Volumes_704250[GAME_VOLUME_SFX];
    controller_DemoState_64AEC0.savedMusicVolume = (int8_t)game_Volumes_704250[GAME_VOLUME_SPEECH];
    loadsave_Flags_70423C[0] = 567;
    if ( (controller_DemoState_64AEC0.savedLoadSaveFlags & 0x2000000) != 0 )
        loadsave_Flags_70423C[0] |= 0x2000000u;
    game_Options_704240 = 17;           /* 0x10 | 1; the caller sets bit 0x20 again */
    game_Volumes_704250[GAME_VOLUME_MUSIC] = 127;
    game_Volumes_704250[GAME_VOLUME_SFX] = 127;
    game_Volumes_704250[GAME_VOLUME_SPEECH] = 127;
    game_InitAudio_43BD11();
    srand(1u);
    controller_DemoState_64AEC0.demoFrameIndex = 0;
    input_JoystickStates_7048C0[0].axisX = 0;   /* fixed slot 0, not preferredJoystick */
    input_JoystickStates_7048C0[0].axisY = 0;
    input_JoystickStates_7048C0[0].buttons = 0;
    controller_DemoState_64AEC0.currentDemoData->axisX = 0;
    controller_DemoState_64AEC0.currentDemoData->axisY = 0;
    controller_DemoState_64AEC0.currentDemoData->buttons = 0;
    controller_DemoState_64AEC0.currentDemoData->frameDt = 0.033333335f;  /* 0x3D088889 */
}

void __cdecl controller_TickDemoJoystick_4663C8(int player, struct controller_demo_frame *demo)
{
    if ( controller_DemoState_64AEC0.demoFrameIndex == 840
      || (input_JoystickStates_7048C0[player].buttons && (uint8_t)input_JoystickStates_7048C0[player].active == 1) )
    {
        /* Low byte |= 1, dword store. */
        mission_ModeFlags_704D38 |= 1;
        /* game_KeyboardState_704980 +0x101 is the keyboard event count. */
        if ( input_JoystickStates_7048C0[player].buttons
          || game_MouseState_7041F0.buttons
          || game_KeyboardState_704980[0x101] )
        {
            game_MenuEntryState_704944 = 5;
        }
        else
        {
            game_MenuEntryState_704944 = 4;
        }
    }
    if ( controller_DemoState_64AEC0.demoFrameIndex >= 900 )
    {
        input_JoystickStates_7048C0[player].axisX = 0;
        input_JoystickStates_7048C0[player].axisY = 0;
        input_JoystickStates_7048C0[player].buttons = 0;
    }
    else
    {
        input_JoystickStates_7048C0[player].axisX = demo[controller_DemoState_64AEC0.demoFrameIndex].axisX;
        input_JoystickStates_7048C0[player].axisY = demo[controller_DemoState_64AEC0.demoFrameIndex].axisY;
        /* uint16 frame buttons, zero-extended into the int field */
        input_JoystickStates_7048C0[player].buttons = demo[controller_DemoState_64AEC0.demoFrameIndex++].buttons;
    }
    /* byte write of the active byte (+0x1A) */
    input_JoystickStates_7048C0[player].active = 1;
    input_JoystickStates_7048C0[player].axisZ = 0;
    input_JoystickStates_7048C0[player].axisRx = 0;
    input_JoystickStates_7048C0[player].axisRy = 0;
    input_JoystickStates_7048C0[player].axisRz = 0;
    input_JoystickStates_7048C0[player].pov[0] = -1;
    input_JoystickStates_7048C0[player].axisMask = 3;
}

float __cdecl controller_GetDemoFrameDt_466549(float liveDt)
{
    if ( controller_DemoState_64AEC0.demoFrameIndex >= 900 )
        return liveDt;
    else
        return controller_DemoState_64AEC0.currentDemoData[controller_DemoState_64AEC0.demoFrameIndex].frameDt;
}

/* ================================================================== */
/*  Configuration / reset                                              */
/* ================================================================== */

void __cdecl controller_ResetDeviceState_466570(int device)
{
    int bindingIdx;
    int axisIdx;
    int eventIdx;

    if ( device )
    {
        if ( device == 1 )
        {
            game_MouseState_7041F0.delta.x = 0;
            game_MouseState_7041F0.delta.y = 0;
            game_MouseState_7041F0.delta.z = 0;
            game_MouseState_7041F0.buttons = 0;
            controller_MouseShadow_7068A0.previousConsumed = (char)controller_DeviceActiveState_706C68[1];
            controller_MouseShadow_7068A0.previousDeltaX = 0;
            controller_MouseShadow_7068A0.previousDeltaY = 0;
            controller_MouseShadow_7068A0.previousDeltaZ = 0;
        }
        else if ( device == 2 )
        {
            for ( bindingIdx = 0; bindingIdx < 34; ++bindingIdx )
            {
                game_KeyboardState_704980[controller_BindingMap_706CA0[2][bindingIdx] + 1] = 0;
                controller_KeyboardConsumed_706961[controller_BindingMap_706CA0[2][bindingIdx]] = 0;
            }
        }
    }
    else
    {
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX = 0;
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY = 0;
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisZ = 0;
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisRx = 0;
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisRy = 0;
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisRz = 0;
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].buttons = 0;
        /* movzx: zero-extend the 16-bit mask */
        controller_JoystickShadow_707120[0].previousButtons = (uint16_t)controller_DeviceActiveState_706C68[0];
        controller_JoystickShadow_707120[0].axisX = 0;
        controller_JoystickShadow_707120[0].axisY = 0;
        controller_JoystickShadow_707120[0].axisZ = 0;
        controller_JoystickShadow_707120[0].axisRx = 0;
        controller_JoystickShadow_707120[0].axisRy = 0;
        controller_JoystickShadow_707120[0].axisRz = 0;
    }
    controller_DeviceRampState_7068C0[device].axisRampZ = 0.0f;
    controller_DeviceRampState_7068C0[device].axisRampRx = 0.0f;
    controller_DeviceRampState_7068C0[device].axisRampRy = 0.0f;
    controller_DeviceRampState_7068C0[device].axisRampRz = 0.0f;
    for ( axisIdx = 0; axisIdx < 5; ++axisIdx )
        controller_DeviceSmoothedAxes_706920[device][axisIdx] = 0.0f;
    for ( eventIdx = 0; eventIdx < 34; ++eventIdx )
        controller_DeviceEventAxisShadow_706E60[device][eventIdx] = 0.0f;
    controller_DeviceRampState_7068C0[device].axisRampX = 0.0f;
    controller_DeviceRampState_7068C0[device].axisRampY = 0.0f;
}

void __cdecl controller_LoadDevicePreset_4667F7(int device, int set)
{
    int eventIdx;
    const int16_t *preset;

    if ( device < 0 )
        _assert(ZERO_LTEQ_PLAYER_5F8158, CONTROLLER_C_5F8128, 744);
    if ( set < 0 )
        _assert(ZERO_LTEQ_SET_5F8194, CONTROLLER_C_5F8164, 746);
    if ( set >= 4 )
        _assert(SET_LT_MAX_CONTROL_SETS_5F81D0, CONTROLLER_C_5F81A0, 747);
    controller_DeviceActiveState_706C68[device] = 0;
    controller_ResetDeviceState_466570(device);
    preset = controller_ControlSetPresets_5F7FF0[set];
    for ( eventIdx = 0; eventIdx < 34; ++eventIdx )
        controller_BindingMap_706CA0[device][eventIdx] = (uint16_t)preset[eventIdx];
}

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
        const struct controller_mouse_config_src *mouseCfg)
{
    int device;
    int eventIdx;
    int axisIdx;

    if ( player < 0 )
        _assert(ZERO_LTEQ_PLAYER_5F8218, CONTROLLER_C_5F81E8, 785);
    if ( player >= 1 )
        _assert(PLAYER_LT_MAX_PLAYERS_5F8254, CONTROLLER_C_5F8224, 786);
    for ( device = 0; device < 3; ++device )
    {
        controller_DeviceActiveState_706C68[device] = 0;
        controller_ResetDeviceState_466570(device);
    }
    for ( eventIdx = 0; eventIdx < 34; ++eventIdx )
    {
        controller_BindingMap_706CA0[0][eventIdx] = (uint16_t)bindingsJoystick[eventIdx];
        controller_BindingMap_706CA0[1][eventIdx] = (uint16_t)bindingsMouse[eventIdx];
        controller_BindingMap_706CA0[2][eventIdx] = (uint16_t)bindingsKeyboardPrimary[eventIdx];
        controller_BindingMap_706CA0[3][eventIdx] = (uint16_t)bindingsKeyboardSecondary[eventIdx];
        controller_BindingMap_706CA0[4][eventIdx] = (uint16_t)bindingsKeyboardTertiary[eventIdx];
    }
    for ( axisIdx = 0; axisIdx < 5; ++axisIdx )
    {
        controller_AxisMapA_706C80[axisIdx] = (uint16_t)axisMapJoystick[axisIdx];
        controller_AxisMapB_706C8A[axisIdx] = (uint16_t)axisMapMouse[axisIdx];
    }
    controller_DeviceConfig_5F7FC8.joystickEnabled = (uint8_t)joyCfg->joystickEnabled;
    controller_DeviceConfig_5F7FC8.invertJoyX = joyCfg->invertJoyX;
    controller_DeviceConfig_5F7FC8.invertJoyY = joyCfg->invertJoyY;
    controller_DeviceConfig_5F7FC8.invertJoyZ = joyCfg->invertJoyZ;
    controller_DeviceConfig_5F7FC8.mouseEnabled = mouseCfg->mouseEnabled;
    controller_DeviceConfig_5F7FC8.invertMouse[0] = mouseCfg->invertMouseX;
    controller_DeviceConfig_5F7FC8.invertMouse[1] = mouseCfg->invertMouseY;
    controller_DeviceConfig_5F7FC8.invertMouse[2] = mouseCfg->invertMouseZ;
    controller_DeviceConfig_5F7FC8.mouseSensitivity[2] = mouseCfg->mouseSensitivity;
    controller_DeviceConfig_5F7FC8.mouseSensitivity[0] = controller_DeviceConfig_5F7FC8.mouseSensitivity[2];
    controller_DeviceConfig_5F7FC8.mouseSensitivity[1] = controller_DeviceConfig_5F7FC8.mouseSensitivity[2];
}

void __cdecl controller_InitLevelPlayerState_466A73(void)
{
    int slot;

    if ( (game_Options_704240 & 0x20) != 0 || (game_Options_704240 & 0x40) != 0 )
    {
        controller_DemoState_64AEC0.savedLanguage = (int8_t)game_ControlPreset_704225;
        game_ControlPreset_704225 = 0;
    }
    for ( slot = 0; slot < 1; ++slot )
    {
        world_CraftSlots_704D40[slot].cv.field_294 = 0;
        world_CraftSlots_704D40[slot].cv.field_298 = 30;
    }
}

/* ================================================================== */
/*  Per-frame sampler                                                  */
/* ================================================================== */

void __cdecl controller_PerFrameUpdate_466AE7(float dt)
{
    /* .rdata dead-zone bound dbl_5C0328 and cheat factor flt_5C0320. */
    const double deadZone = (double)0.015f;
    const double cheatFactor = (double)0.7f;

    int preferredJoystick;
    int joyIdxX;
    int joyIdxY;
    int joyIdxZ;
    double clampedAccum;
    double kbTargetX;
    double kbRampedX;
    double kbTargetY;
    double kbRampedY;
    float clampAxis3;
    float clampAxis3Hi;
    float clampAxis4;
    float clampAxis4Hi;
    float clampAxis2;
    float clampAxis2Hi;
    float clampAxis0;
    float clampAxis0Hi;
    float cheatAxis1;
    float cheatAxis1Lo;
    float clampAxis1;
    float clampAxis1Hi;
    float clampKbY;
    float clampKbYHi;
    int targetSignY;
    int prevSignY;
    int newSignY;
    double dirY;
    BOOL orKbYPos;
    BOOL orKbYNeg;
    float clampKbX;
    float clampKbXHi;
    int targetSignX;
    int prevSignX;
    int newSignX;
    double dirX;
    BOOL orKbXNeg;
    BOOL orKbXPos;
    bool keyEdge;
    double mouseInvert;
    float clampedAccumF;
    double invertZ;
    double invertY;
    double invertX;
    int kbSlot;
    BOOL kbXNeg;
    BOOL kbYNeg;
    BOOL kbXPos;
    uint8_t keyDown;
    BOOL kbYPos;
    float mouseNorm[3];
    float zeroBias;
    uint16_t consumedMask;
    uint16_t edgeButtons;
    int i;
    uint16_t mergedButtons;
    int player;
    uint8_t savedJoystickEnabled;
    char savedKeyboardEnabled;
    char savedMouseEnabled;
    float kbTarget;
    float kbPrevRamped;

    /* The original leaves these uninitialised outside demo playback; they
     * are only read back when demo playback saved them. */
    savedJoystickEnabled = 0;
    savedMouseEnabled = 0;
    savedKeyboardEnabled = 0;

    if ( (game_Options_704240 & 0x20) != 0 )
    {
        savedJoystickEnabled = controller_DeviceConfig_5F7FC8.joystickEnabled;
        savedMouseEnabled = controller_DeviceConfig_5F7FC8.mouseEnabled;
        savedKeyboardEnabled = controller_DeviceConfig_5F7FC8.keyboardEnabled;
        controller_DeviceConfig_5F7FC8.joystickEnabled = 1;
        controller_DeviceConfig_5F7FC8.mouseEnabled = 0;
        controller_DeviceConfig_5F7FC8.keyboardEnabled = 0;
        controller_TickDemoJoystick_4663C8(
            controller_DemoState_64AEC0.preferredJoystick,
            controller_DemoState_64AEC0.currentDemoData);
    }

    /* ---- Joystick (device 0) ---- */
    player = 0;
    if ( controller_DeviceConfig_5F7FC8.joystickEnabled
      && (uint8_t)input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].active == 1 )
    {
        pcCifr_ApplyAxisRamp_4DE6DE(0, -1);
        preferredJoystick = controller_DemoState_64AEC0.preferredJoystick;
        mergedButtons = (uint16_t)(controller_GetPovDirectionBits_46893F() | input_JoystickStates_7048C0[preferredJoystick].buttons);
        consumedMask = (uint16_t)(controller_DeviceActiveState_706C68[player] & controller_JoystickShadow_707120[player].previousButtons);
        edgeButtons = (uint16_t)(mergedButtons & ~consumedMask);
        input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].buttons = edgeButtons;
        controller_JoystickShadow_707120[player].previousButtons = mergedButtons;
        if ( controller_DeviceConfig_5F7FC8.invertJoyX )
            invertX = -1.0;
        else
            invertX = 1.0;
        joyIdxX = controller_DemoState_64AEC0.preferredJoystick;
        input_JoystickStates_7048C0[joyIdxX].axisX = (int16_t)(long)((double)input_JoystickStates_7048C0[joyIdxX].axisX * invertX);
        if ( controller_DeviceConfig_5F7FC8.invertJoyY )
            invertY = -1.0;
        else
            invertY = 1.0;
        joyIdxY = controller_DemoState_64AEC0.preferredJoystick;
        input_JoystickStates_7048C0[joyIdxY].axisY = (int16_t)(long)((double)input_JoystickStates_7048C0[joyIdxY].axisY * invertY);
        if ( controller_DeviceConfig_5F7FC8.invertJoyZ )
            invertZ = -1.0;
        else
            invertZ = 1.0;
        joyIdxZ = controller_DemoState_64AEC0.preferredJoystick;
        input_JoystickStates_7048C0[joyIdxZ].axisZ = (int16_t)(long)((double)input_JoystickStates_7048C0[joyIdxZ].axisZ * invertZ);
        /* The shadow copy indexes the joystick states by player (0), not by
         * preferredJoystick. */
        controller_JoystickShadow_707120[player].axisX = input_JoystickStates_7048C0[player].axisX;
        controller_JoystickShadow_707120[player].axisY = input_JoystickStates_7048C0[player].axisY;
        controller_JoystickShadow_707120[player].axisZ = input_JoystickStates_7048C0[player].axisZ;
        controller_JoystickShadow_707120[player].axisRx = input_JoystickStates_7048C0[player].axisRx;
        controller_JoystickShadow_707120[player].axisRy = input_JoystickStates_7048C0[player].axisRy;
        controller_JoystickShadow_707120[player].axisRz = input_JoystickStates_7048C0[player].axisRz;
        if ( (game_Options_704240 & 0x20) != 0 )
        {
            controller_DeviceSmoothedAxes_706920[player][1] =
                (float)((double)input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX / 75.0);
            controller_DeviceSmoothedAxes_706920[player][0] =
                (float)((double)input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY / 80.0);
            controller_DeviceSmoothedAxes_706920[player][2] = 0.0f;
            controller_DeviceSmoothedAxes_706920[player][3] = 0.0f;
            controller_DeviceSmoothedAxes_706920[player][4] = 0.0f;
        }
        else
        {
            controller_DeviceSmoothedAxes_706920[player][1] = (float)((double)controller_GetAxisRawInt16_46884A(0, 1) / 1024.0);
            controller_DeviceSmoothedAxes_706920[player][0] = (float)((double)controller_GetAxisRawInt16_46884A(0, 0) / 1024.0);
            controller_DeviceSmoothedAxes_706920[player][2] = (float)((double)controller_GetAxisRawInt16_46884A(player, 2) / 1024.0);
            controller_DeviceSmoothedAxes_706920[player][3] = (float)((double)controller_GetAxisRawInt16_46884A(player, 3) / 1024.0);
            controller_DeviceSmoothedAxes_706920[player][4] = (float)((double)controller_GetAxisRawInt16_46884A(player, 4) / 1024.0);
        }
        /* Ramp timers count down while > 0 (NaN: no change). */
        if ( controller_DeviceRampState_7068C0[player].axisRampX > 0.0 )
            controller_DeviceRampState_7068C0[player].axisRampX = controller_DeviceRampState_7068C0[player].axisRampX - dt;
        if ( controller_DeviceRampState_7068C0[player].axisRampY > 0.0 )
            controller_DeviceRampState_7068C0[player].axisRampY = controller_DeviceRampState_7068C0[player].axisRampY - dt;
        if ( (input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].axisMask & 4) != 0
          && controller_DeviceRampState_7068C0[player].axisRampZ > 0.0 )
        {
            controller_DeviceRampState_7068C0[player].axisRampZ = controller_DeviceRampState_7068C0[player].axisRampZ - dt;
        }
        if ( (input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].axisMask & 8) != 0
          && controller_DeviceRampState_7068C0[player].axisRampRx > 0.0 )
        {
            controller_DeviceRampState_7068C0[player].axisRampRx = controller_DeviceRampState_7068C0[player].axisRampRx - dt;
        }
        if ( (input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].axisMask & 0x10) != 0
          && controller_DeviceRampState_7068C0[player].axisRampRy > 0.0 )
        {
            controller_DeviceRampState_7068C0[player].axisRampRy = controller_DeviceRampState_7068C0[player].axisRampRy - dt;
        }
        if ( (input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].axisMask & 0x20) != 0
          && controller_DeviceRampState_7068C0[player].axisRampRz > 0.0 )
        {
            controller_DeviceRampState_7068C0[player].axisRampRz = controller_DeviceRampState_7068C0[player].axisRampRz - dt;
        }
        for ( i = 0; i < 34; ++i )
        {
            /* shl uses the count mod 32 and mergedButtons is 16-bit: events
             * 16..31 never fire, events 32 / 33 follow bits 0 / 1. */
            if ( ((1u << (i & 31)) & mergedButtons) != 0 )
                controller_DeviceEventAxisShadow_706E60[player][i] = controller_DeviceEventAxisShadow_706E60[player][i] + dt;
            else
                controller_DeviceEventAxisShadow_706E60[player][i] = 0.0f;
        }
    }
    else
    {
        controller_ResetDeviceState_466570(player);
    }

    /* ---- Mouse (device 1) ---- */
    player = 1;
    if ( controller_DeviceConfig_5F7FC8.mouseEnabled && game_MouseState_7041F0.dataReady == 1 )
    {
        mergedButtons = game_MouseState_7041F0.buttons;
        consumedMask = (uint8_t)(controller_DeviceActiveState_706C68[player] & controller_MouseShadow_7068A0.previousConsumed);
        edgeButtons = (uint16_t)(game_MouseState_7041F0.buttons & ~consumedMask);
        (void)edgeButtons;
        game_MouseState_7041F0.buttons &= (uint8_t)~consumedMask;
        controller_MouseShadow_7068A0.previousConsumed = (char)mergedButtons;
        if ( game_MouseState_7041F0.delta.x )
            controller_MouseDeltaAccum_64AEE8[0] = (float)((double)game_MouseState_7041F0.delta.x
                                                         + controller_MouseDeltaAccum_64AEE8[0]);
        if ( game_MouseState_7041F0.delta.y )
            controller_MouseDeltaAccum_64AEE8[1] = (float)((double)game_MouseState_7041F0.delta.y
                                                         + controller_MouseDeltaAccum_64AEE8[1]);
        if ( game_MouseState_7041F0.delta.z )
            controller_MouseDeltaAccum_64AEE8[2] = (float)((double)game_MouseState_7041F0.delta.z
                                                         + controller_MouseDeltaAccum_64AEE8[2]);
        for ( i = 0; i < 3; ++i )
        {
            zeroBias = 0.0f;
            /* Clamp to [-sens, +sens]: -sens > accum -> -sens (NaN: no);
             * sens < accum or NaN -> +sens; else accum. */
            if ( (double)-controller_DeviceConfig_5F7FC8.mouseSensitivity[i] > (double)controller_MouseDeltaAccum_64AEE8[i] + 0.0 )
            {
                clampedAccumF = (float)-controller_DeviceConfig_5F7FC8.mouseSensitivity[i];
            }
            else
            {
                if ( CONTROLLER_X87_LT_OR_UNORD((double)controller_DeviceConfig_5F7FC8.mouseSensitivity[i],
                                                (double)controller_MouseDeltaAccum_64AEE8[i] + zeroBias) )
                    clampedAccum = (double)controller_DeviceConfig_5F7FC8.mouseSensitivity[i];
                else
                    clampedAccum = (double)controller_MouseDeltaAccum_64AEE8[i] + zeroBias;
                clampedAccumF = (float)clampedAccum;
            }
            controller_MouseDeltaAccum_64AEE8[i] = clampedAccumF;
            if ( controller_DeviceConfig_5F7FC8.invertMouse[i] )
                mouseInvert = -1.0;
            else
                mouseInvert = 1.0;
            mouseNorm[i] = (float)((double)controller_MouseDeltaAccum_64AEE8[i]
                                   * mouseInvert
                                   / (double)controller_DeviceConfig_5F7FC8.mouseSensitivity[i]);
        }
        /* AxisMapB: 1-based mouse axis, 0 = unmapped. */
        if ( (int16_t)(controller_AxisMapB_706C8A[1] - 1) >= 0 )
            controller_DeviceSmoothedAxes_706920[player][1] = mouseNorm[(int16_t)(controller_AxisMapB_706C8A[1] - 1)];
        if ( (int16_t)(controller_AxisMapB_706C8A[0] - 1) >= 0 )
            controller_DeviceSmoothedAxes_706920[player][0] = mouseNorm[(int16_t)(controller_AxisMapB_706C8A[0] - 1)];
        if ( (int16_t)(controller_AxisMapB_706C8A[2] - 1) >= 0 )
            controller_DeviceSmoothedAxes_706920[player][2] = mouseNorm[(int16_t)(controller_AxisMapB_706C8A[2] - 1)];
        if ( (int16_t)(controller_AxisMapB_706C8A[3] - 1) >= 0 )
            controller_DeviceSmoothedAxes_706920[player][3] = mouseNorm[(int16_t)(controller_AxisMapB_706C8A[3] - 1)];
        if ( (int16_t)(controller_AxisMapB_706C8A[4] - 1) >= 0 )
            controller_DeviceSmoothedAxes_706920[player][4] = mouseNorm[(int16_t)(controller_AxisMapB_706C8A[4] - 1)];
        controller_MouseAxisRamp_46811F(
            dt,
            (int16_t)game_MouseState_7041F0.delta.x,
            controller_MouseDeltaAccum_64AEE8,
            controller_MouseRampTime_64AEF8);
        controller_MouseAxisRamp_46811F(
            dt,
            (int16_t)game_MouseState_7041F0.delta.y,
            &controller_MouseDeltaAccum_64AEE8[1],
            &controller_MouseRampTime_64AEF8[1]);
        controller_MouseAxisRamp_46811F(
            dt,
            (int16_t)game_MouseState_7041F0.delta.z,
            &controller_MouseDeltaAccum_64AEE8[2],
            &controller_MouseRampTime_64AEF8[2]);
        if ( controller_DeviceRampState_7068C0[player].axisRampX > 0.0 )
            controller_DeviceRampState_7068C0[player].axisRampX = controller_DeviceRampState_7068C0[player].axisRampX - dt;
        if ( controller_DeviceRampState_7068C0[player].axisRampY > 0.0 )
            controller_DeviceRampState_7068C0[player].axisRampY = controller_DeviceRampState_7068C0[player].axisRampY - dt;
        if ( controller_DeviceRampState_7068C0[player].axisRampZ > 0.0 )
            controller_DeviceRampState_7068C0[player].axisRampZ = controller_DeviceRampState_7068C0[player].axisRampZ - dt;
        for ( i = 0; i < 34; ++i )
        {
            if ( ((1u << (i & 31)) & mergedButtons) != 0 )
                controller_DeviceEventAxisShadow_706E60[player][i] = controller_DeviceEventAxisShadow_706E60[player][i] + dt;
            else
                controller_DeviceEventAxisShadow_706E60[player][i] = 0.0f;
        }
    }
    else
    {
        controller_ResetDeviceState_466570(player);
        controller_MouseDeltaAccum_64AEE8[2] = 0.0f;
        controller_MouseDeltaAccum_64AEE8[1] = 0.0f;
        controller_MouseDeltaAccum_64AEE8[0] = 0.0f;
    }

    /* ---- Keyboard (device 2) ---- */
    player = 2;
    /* game_KeyboardState_704980[0] is the active flag; key bytes start at +1. */
    if ( controller_DeviceConfig_5F7FC8.keyboardEnabled && game_KeyboardState_704980[0] == 1 )
    {
        kbXPos = 0;
        kbXNeg = 0;
        kbYNeg = 0;
        kbYPos = 0;
        for ( i = 0; i < 34; ++i )
        {
            keyDown = game_KeyboardState_704980[controller_BindingMap_706CA0[player][i] + 1];
            keyEdge = ((uint8_t)controller_KeyboardEventConsumed_706E00[i] & controller_KeyboardConsumed_706961[controller_BindingMap_706CA0[player][i]]) == 0
                   && keyDown;
            game_KeyboardState_704980[controller_BindingMap_706CA0[player][i] + 1] = keyEdge;
            controller_KeyboardConsumed_706961[controller_BindingMap_706CA0[player][i]] = keyDown;
        }

        kbPrevRamped = controller_KeyboardRampedX_64AEE0;
        kbTarget = 0.0f;
        for ( i = 0; i < 3; ++i )
        {
            orKbXPos = kbXPos || game_KeyboardState_704980[controller_BindingMap_706CA0[i + 2][19] + 1];
            kbXPos = orKbXPos;
            orKbXNeg = kbXNeg || game_KeyboardState_704980[controller_BindingMap_706CA0[i + 2][18] + 1];
            kbXNeg = orKbXNeg;
        }
        kbTargetX = (double)(kbXPos - kbXNeg) + kbTarget;
        kbTarget = (float)kbTargetX;
        /* dir: target > ramped ? 1 : -1 (NaN -> -1). */
        if ( CONTROLLER_X87_LE_OR_UNORD((double)kbTarget, (double)controller_KeyboardRampedX_64AEE0) )
            dirX = -1.0;
        else
            dirX = 1.0;
        /* moving: target != ramped (NaN -> 0); one rounding to float. */
        kbRampedX = (double)controller_KeyboardRampedX_64AEE0
                  + (double)dt * 12.0
                    * (double)(kbTargetX < controller_KeyboardRampedX_64AEE0 || kbTargetX > controller_KeyboardRampedX_64AEE0)
                    * dirX;
        controller_KeyboardRampedX_64AEE0 = (float)kbRampedX;
        if ( kbRampedX >= 0.0 )
            newSignX = 1;
        else
            newSignX = -1;
        if ( kbPrevRamped >= 0.0 )
            prevSignX = 1;
        else
            prevSignX = -1;
        if ( kbTarget >= 0.0 )
            targetSignX = kbTarget > 0.0;
        else
            targetSignX = -1;
        if ( (targetSignX || newSignX == prevSignX) && (!targetSignX || newSignX == targetSignX) )
        {
            /* < -1 or NaN -> -1; > 1 -> 1; else unchanged. */
            if ( CONTROLLER_X87_LT_OR_UNORD(controller_KeyboardRampedX_64AEE0, -1.0) )
            {
                clampKbX = -1.0f;
            }
            else
            {
                if ( controller_KeyboardRampedX_64AEE0 > 1.0 )
                    clampKbXHi = 1.0f;
                else
                    clampKbXHi = controller_KeyboardRampedX_64AEE0;
                clampKbX = clampKbXHi;
            }
            controller_KeyboardRampedX_64AEE0 = clampKbX;
        }
        else
        {
            controller_KeyboardRampedX_64AEE0 = 0.0f;
        }

        kbPrevRamped = controller_KeyboardRampedY_64AEE4;
        kbTarget = 0.0f;
        for ( i = 0; i < 3; ++i )
        {
            orKbYNeg = kbYNeg || game_KeyboardState_704980[controller_BindingMap_706CA0[i + 2][20] + 1];
            kbYNeg = orKbYNeg;
            orKbYPos = kbYPos || game_KeyboardState_704980[controller_BindingMap_706CA0[i + 2][21] + 1];
            kbYPos = orKbYPos;
        }
        kbTargetY = (double)(kbYPos - kbYNeg) + kbTarget;
        kbTarget = (float)kbTargetY;
        if ( CONTROLLER_X87_LE_OR_UNORD((double)kbTarget, (double)controller_KeyboardRampedY_64AEE4) )
            dirY = -1.0;
        else
            dirY = 1.0;
        kbRampedY = (double)controller_KeyboardRampedY_64AEE4
                  + (double)dt * 10.0
                    * (double)(kbTargetY < controller_KeyboardRampedY_64AEE4 || kbTargetY > controller_KeyboardRampedY_64AEE4)
                    * dirY;
        controller_KeyboardRampedY_64AEE4 = (float)kbRampedY;
        if ( kbRampedY >= 0.0 )
            newSignY = 1;
        else
            newSignY = -1;
        if ( kbPrevRamped >= 0.0 )
            prevSignY = 1;
        else
            prevSignY = -1;
        if ( kbTarget >= 0.0 )
            targetSignY = kbTarget > 0.0;
        else
            targetSignY = -1;
        if ( (targetSignY || newSignY == prevSignY) && (!targetSignY || newSignY == targetSignY) )
        {
            if ( CONTROLLER_X87_LT_OR_UNORD(controller_KeyboardRampedY_64AEE4, -1.0) )
            {
                clampKbY = -1.0f;
            }
            else
            {
                if ( controller_KeyboardRampedY_64AEE4 > 1.0 )
                    clampKbYHi = 1.0f;
                else
                    clampKbYHi = controller_KeyboardRampedY_64AEE4;
                clampKbY = clampKbYHi;
            }
            controller_KeyboardRampedY_64AEE4 = clampKbY;
        }
        else
        {
            controller_KeyboardRampedY_64AEE4 = 0.0f;
        }
        controller_DeviceSmoothedAxes_706920[player][1] = controller_KeyboardRampedX_64AEE0;
        controller_DeviceSmoothedAxes_706920[player][0] = controller_KeyboardRampedY_64AEE4;
        for ( kbSlot = player; kbSlot < 5; ++kbSlot )
        {
            for ( i = 0; i < 34; ++i )
            {
                if ( game_KeyboardState_704980[controller_BindingMap_706CA0[kbSlot][i] + 1] )
                    controller_DeviceEventAxisShadow_706E60[kbSlot][i] = controller_DeviceEventAxisShadow_706E60[kbSlot][i] + dt;
                else
                    controller_DeviceEventAxisShadow_706E60[kbSlot][i] = 0.0f;
            }
        }
    }
    else
    {
        controller_ResetDeviceState_466570(player);
        controller_KeyboardRampedY_64AEE4 = 0.0f;
        controller_KeyboardRampedX_64AEE0 = 0.0f;
    }

    /* ---- Sum and post-process (single x87 sum, one float rounding) ---- */
    controller_DeviceSmoothedAxes_706920[0][1] = (float)((double)controller_DeviceSmoothedAxes_706920[0][1]
                                                       + controller_DeviceSmoothedAxes_706920[1][1]
                                                       + controller_DeviceSmoothedAxes_706920[2][1]);
    controller_DeviceSmoothedAxes_706920[0][0] = (float)((double)controller_DeviceSmoothedAxes_706920[0][0]
                                                       + controller_DeviceSmoothedAxes_706920[1][0]
                                                       + controller_DeviceSmoothedAxes_706920[2][0]);
    controller_DeviceSmoothedAxes_706920[0][2] = (float)((double)controller_DeviceSmoothedAxes_706920[0][2]
                                                       + controller_DeviceSmoothedAxes_706920[1][2]);
    controller_DeviceSmoothedAxes_706920[0][4] = (float)((double)controller_DeviceSmoothedAxes_706920[0][4]
                                                       + controller_DeviceSmoothedAxes_706920[1][4]);
    controller_DeviceSmoothedAxes_706920[0][3] = (float)((double)controller_DeviceSmoothedAxes_706920[0][3]
                                                       + controller_DeviceSmoothedAxes_706920[1][3]);
    if ( game_CheatFlags_704248[0] < 0 )
    {
        /* 0.7f * x; x == 0 or NaN stays unchanged. */
        if ( cheatFactor * controller_DeviceSmoothedAxes_706920[0][1] > controller_DeviceSmoothedAxes_706920[0][1] )
        {
            cheatAxis1 = (float)(cheatFactor * controller_DeviceSmoothedAxes_706920[0][1]);
        }
        else
        {
            if ( cheatFactor * controller_DeviceSmoothedAxes_706920[0][1] < controller_DeviceSmoothedAxes_706920[0][1] )
                cheatAxis1Lo = (float)(cheatFactor * controller_DeviceSmoothedAxes_706920[0][1]);
            else
                cheatAxis1Lo = controller_DeviceSmoothedAxes_706920[0][1];
            cheatAxis1 = cheatAxis1Lo;
        }
        controller_DeviceSmoothedAxes_706920[0][1] = cheatAxis1;
    }
    else
    {
        if ( CONTROLLER_X87_LT_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][1], -1.0) )
        {
            clampAxis1 = -1.0f;
        }
        else
        {
            if ( controller_DeviceSmoothedAxes_706920[0][1] > 1.0 )
                clampAxis1Hi = 1.0f;
            else
                clampAxis1Hi = controller_DeviceSmoothedAxes_706920[0][1];
            clampAxis1 = clampAxis1Hi;
        }
        controller_DeviceSmoothedAxes_706920[0][1] = clampAxis1;
    }
    /* Dead zone: |x| < (double)0.015f or NaN -> 0. */
    if ( CONTROLLER_X87_LT_OR_UNORD(fabs(controller_DeviceSmoothedAxes_706920[0][1]), deadZone) )
        controller_DeviceSmoothedAxes_706920[0][1] = 0.0f;
    if ( game_CheatFlags_704248[0] < 0 )
    {
        controller_DeviceSmoothedAxes_706920[0][0] = (float)((double)controller_DeviceSmoothedAxes_706920[0][0] * 1.5);
    }
    else
    {
        if ( CONTROLLER_X87_LT_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][0], -1.0) )
        {
            clampAxis0 = -1.0f;
        }
        else
        {
            if ( controller_DeviceSmoothedAxes_706920[0][0] > 1.0 )
                clampAxis0Hi = 1.0f;
            else
                clampAxis0Hi = controller_DeviceSmoothedAxes_706920[0][0];
            clampAxis0 = clampAxis0Hi;
        }
        controller_DeviceSmoothedAxes_706920[0][0] = clampAxis0;
    }
    if ( CONTROLLER_X87_LT_OR_UNORD(fabs(controller_DeviceSmoothedAxes_706920[0][0]), deadZone) )
        controller_DeviceSmoothedAxes_706920[0][0] = 0.0f;
    if ( CONTROLLER_X87_LT_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][2], -1.0) )
    {
        clampAxis2 = -1.0f;
    }
    else
    {
        if ( controller_DeviceSmoothedAxes_706920[0][2] > 1.0 )
            clampAxis2Hi = 1.0f;
        else
            clampAxis2Hi = controller_DeviceSmoothedAxes_706920[0][2];
        clampAxis2 = clampAxis2Hi;
    }
    controller_DeviceSmoothedAxes_706920[0][2] = clampAxis2;
    if ( CONTROLLER_X87_LT_OR_UNORD(fabs(clampAxis2), deadZone) )
        controller_DeviceSmoothedAxes_706920[0][2] = 0.0f;
    if ( CONTROLLER_X87_LT_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][4], -1.0) )
    {
        clampAxis4 = -1.0f;
    }
    else
    {
        if ( controller_DeviceSmoothedAxes_706920[0][4] > 1.0 )
            clampAxis4Hi = 1.0f;
        else
            clampAxis4Hi = controller_DeviceSmoothedAxes_706920[0][4];
        clampAxis4 = clampAxis4Hi;
    }
    controller_DeviceSmoothedAxes_706920[0][4] = clampAxis4;
    if ( CONTROLLER_X87_LT_OR_UNORD(fabs(clampAxis4), deadZone) )
        controller_DeviceSmoothedAxes_706920[0][4] = 0.0f;
    if ( CONTROLLER_X87_LT_OR_UNORD(controller_DeviceSmoothedAxes_706920[0][3], -1.0) )
    {
        clampAxis3 = -1.0f;
    }
    else
    {
        if ( controller_DeviceSmoothedAxes_706920[0][3] > 1.0 )
            clampAxis3Hi = 1.0f;
        else
            clampAxis3Hi = controller_DeviceSmoothedAxes_706920[0][3];
        clampAxis3 = clampAxis3Hi;
    }
    controller_DeviceSmoothedAxes_706920[0][3] = clampAxis3;
    if ( CONTROLLER_X87_LT_OR_UNORD(fabs(clampAxis3), deadZone) )
        controller_DeviceSmoothedAxes_706920[0][3] = 0.0f;
    controller_CheckBindingConflicts_468AC5();
    if ( (game_Options_704240 & 0x20) != 0 )
    {
        controller_DeviceConfig_5F7FC8.joystickEnabled = savedJoystickEnabled;
        controller_DeviceConfig_5F7FC8.mouseEnabled = savedMouseEnabled;
        controller_DeviceConfig_5F7FC8.keyboardEnabled = savedKeyboardEnabled;
    }
}

void __cdecl controller_MouseAxisRamp_46811F(float dt, int16_t rawDelta, float *accum, float *rampTime)
{
    float prevRampTime;

    prevRampTime = *rampTime;
    if ( rawDelta )
    {
        *rampTime = 1.5f;
    }
    else if ( mission_PauseFlag_704D28 == 5 )
    {
        prevRampTime = 0.0f;
        *rampTime = 0.0f;
    }
    else if ( prevRampTime > 0.0 )
    {
        *rampTime = *rampTime - dt;
    }
    /* Bounds are the .rdata doubles 0.6000000000000001, 0.8999999999999999
     * and 0.30000000000000004. */
    if ( prevRampTime >= 0.6000000000000001 && prevRampTime <= 0.8999999999999999 )
    {
        *accum = (float)(*accum * 0.75);
    }
    else if ( prevRampTime >= 0.30000000000000004 && prevRampTime <= 0.6000000000000001 )
    {
        *accum = (float)(*accum * 0.5);
    }
    else if ( prevRampTime >= 0.0 && prevRampTime <= 0.30000000000000004 )
    {
        *accum = (float)(*accum * 0.25);
    }
    else if ( CONTROLLER_X87_LE_OR_UNORD(prevRampTime, 0.0) )
    {
        *accum = 0.0f;      /* <= 0 or NaN */
    }
}

/* ================================================================== */
/*  Event query API                                                    */
/* ================================================================== */

int __cdecl controller_GetAxisIndex_46829C(uint16_t button)
{
    int bitIndex;

    if ( !button )
        _assert(BUTTON_AND_0XFFFF_NEQ_ZERO_5F829C, CONTROLLER_C_5F826C, 1420);
    if ( (uint8_t)button )
    {
        bitIndex = 0;
        while ( (button & 1u) == 0 )
        {
            button >>= 1;
            ++bitIndex;
        }
    }
    else
    {
        bitIndex = 15;
        while ( (button & 0x8000u) == 0 )
        {
            button = (uint16_t)(button << 1);
            --bitIndex;
        }
    }
    return bitIndex;
}

int __cdecl controller_IsEventActive_46833E(int deviceFilter, enum controller_keyfn eventCode)
{
    int kbSlot;

    if ( deviceFilter >= 0
      && controller_DeviceConfig_5F7FC8.joystickEnabled
      && controller_IsJoystickButtonDown_4688EC(deviceFilter, controller_BindingMap_706CA0[0][eventCode]) )
    {
        return 1;
    }
    if ( deviceFilter >= -1
      && controller_DeviceConfig_5F7FC8.mouseEnabled
      && ((uint8_t)controller_BindingMap_706CA0[1][eventCode] & game_MouseState_7041F0.buttons) != 0 )
    {
        return 1;
    }
    if ( (deviceFilter >= 0 || deviceFilter == -2) && controller_DeviceConfig_5F7FC8.keyboardEnabled )
    {
        for ( kbSlot = 0; kbSlot < 3; ++kbSlot )
        {
            if ( game_KeyboardState_704980[controller_BindingMap_706CA0[kbSlot + 2][eventCode] + 1] )
                return 1;
        }
    }
    return 0;
}

float __cdecl controller_GetEventAxisValue_46841C(int deviceFilter, int eventCode)
{
    float joyMouseMax;
    int kbSlot;
    float keyboardMax;
    float mouseValue;
    float joystickValue;

    (void)deviceFilter;

    joystickValue = 0.0f;
    mouseValue = 0.0f;
    keyboardMax = 0.0f;
    if ( controller_DeviceConfig_5F7FC8.joystickEnabled && controller_BindingMap_706CA0[0][eventCode] )
        joystickValue = controller_DeviceEventAxisShadow_706E60[0][controller_GetAxisIndex_46829C(controller_BindingMap_706CA0[0][eventCode])];
    if ( controller_DeviceConfig_5F7FC8.mouseEnabled && controller_BindingMap_706CA0[1][eventCode] )
        mouseValue = controller_DeviceEventAxisShadow_706E60[1][controller_GetAxisIndex_46829C(controller_BindingMap_706CA0[1][eventCode])];
    if ( controller_DeviceConfig_5F7FC8.keyboardEnabled && eventCode )
    {
        for ( kbSlot = 0; kbSlot < 3; ++kbSlot )
        {
            /* NaN: no update */
            if ( controller_DeviceEventAxisShadow_706E60[kbSlot + 2][eventCode] > (double)keyboardMax )
                keyboardMax = controller_DeviceEventAxisShadow_706E60[kbSlot + 2][eventCode];
        }
    }
    /* joystickValue > mouseValue false or NaN -> mouseValue */
    if ( joystickValue > (double)mouseValue )
        joyMouseMax = joystickValue;
    else
        joyMouseMax = mouseValue;
    /* joyMouseMax > keyboardMax false or NaN -> keyboardMax */
    if ( joyMouseMax > (double)keyboardMax )
    {
        if ( joystickValue > (double)mouseValue )
            return joystickValue;
        else
            return mouseValue;
    }
    return keyboardMax;
}

void __cdecl controller_SetEventAxisValue_46855C(int deviceFilter, int eventCode, int value)
{
    int kbSlot;

    (void)deviceFilter;

    if ( controller_DeviceConfig_5F7FC8.joystickEnabled && controller_BindingMap_706CA0[0][eventCode] )
        controller_DeviceEventAxisShadow_706E60[0][controller_GetAxisIndex_46829C(controller_BindingMap_706CA0[0][eventCode])] = (float)value;
    if ( controller_DeviceConfig_5F7FC8.mouseEnabled && controller_BindingMap_706CA0[1][eventCode] )
        controller_DeviceEventAxisShadow_706E60[1][controller_GetAxisIndex_46829C(controller_BindingMap_706CA0[1][eventCode])] = (float)value;
    if ( controller_DeviceConfig_5F7FC8.keyboardEnabled && eventCode )
    {
        for ( kbSlot = 0; kbSlot < 3; ++kbSlot )
            controller_DeviceEventAxisShadow_706E60[kbSlot + 2][eventCode] = (float)value;
    }
}

int __cdecl controller_ConsumeEvent_46861E(int deviceFilter, int eventCode)
{
    (void)deviceFilter;

    if ( controller_DeviceConfig_5F7FC8.joystickEnabled )
        controller_DeviceActiveState_706C68[0] |= (int16_t)controller_BindingMap_706CA0[0][eventCode];
    if ( controller_DeviceConfig_5F7FC8.mouseEnabled )
        controller_DeviceActiveState_706C68[1] |= (int16_t)controller_BindingMap_706CA0[1][eventCode];
    if ( controller_DeviceConfig_5F7FC8.keyboardEnabled )
        controller_KeyboardEventConsumed_706E00[eventCode] = 1;
    return 1;
}

int __cdecl controller_ReleaseEvent_468688(int deviceFilter, int eventCode)
{
    (void)deviceFilter;

    if ( controller_DeviceConfig_5F7FC8.joystickEnabled )
        controller_DeviceActiveState_706C68[0] &= (int16_t)~controller_BindingMap_706CA0[0][eventCode];
    if ( controller_DeviceConfig_5F7FC8.mouseEnabled )
        controller_DeviceActiveState_706C68[1] &= (int16_t)~controller_BindingMap_706CA0[1][eventCode];
    if ( controller_DeviceConfig_5F7FC8.keyboardEnabled )
        controller_KeyboardEventConsumed_706E00[eventCode] = 0;
    return 1;
}

int16_t *__cdecl controller_ResolveAxisSource_468700(int device, int axisIndex)
{
    int16_t *result;
    int mouseAxisSel;

    if ( !controller_DeviceConfig_5F7FC8.joystickEnabled || device )
    {
mouse_branch:
        if ( !controller_DeviceConfig_5F7FC8.mouseEnabled || device != 1 )
            return NULL;
        mouseAxisSel = controller_AxisMapB_706C8A[axisIndex];
        switch ( mouseAxisSel )
        {
            case 1:
                return (int16_t *)&game_MouseState_7041F0.delta.x;
            case 2:
                return (int16_t *)&game_MouseState_7041F0.delta.y;
            case 3:
                return (int16_t *)&game_MouseState_7041F0.delta.z;
            default:
                return NULL;
        }
    }
    else
    {
        switch ( controller_AxisMapA_706C80[axisIndex] )
        {
            case 1:
                result = &input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX;
                break;
            case 2:
                result = &input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY;
                break;
            case 3:
                result = &input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisZ;
                break;
            case 4:
                result = &input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisRx;
                break;
            case 5:
                result = &input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisRy;
                break;
            case 6:
                result = &input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisRz;
                break;
            case 7:
                result = input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].pov;
                break;
            default:
                goto mouse_branch;
        }
    }
    return result;
}

int16_t __cdecl controller_GetAxisRawInt16_46884A(int device, int axisIndex)
{
    int16_t *axisSrc;

    axisSrc = controller_ResolveAxisSource_468700(device, axisIndex);
    if ( !axisSrc )
        return 0;
    if ( !device )
        return *axisSrc;
    if ( device == 1 )
        return *axisSrc;
    else
        return 0;
}

bool __cdecl controller_IsAxisEngaged_46888A(int device, int axisIndex)
{
    double absRaw;
    int raw;
    int16_t magnitude;

    raw = controller_GetAxisRawInt16_46884A(device, axisIndex);
    absRaw = fabs((double)raw);
    magnitude = (int16_t)(long)absRaw;
    if ( !device && magnitude > 20 )
        return 1;
    return device == 1 && magnitude > 5;
}

BOOL __cdecl controller_IsJoystickButtonDown_4688EC(int slot, int buttonMask)
{
    return (buttonMask & input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].buttons) != 0
        || (~controller_JoystickShadow_707120[slot].previousButtons & (uint16_t)(buttonMask & controller_GetPovDirectionBits_46893F())) != 0;
}

uint16_t __cdecl controller_GetPovDirectionBits_46893F(void)
{
    uint16_t pov;

    if ( !controller_DeviceConfig_5F7FC8.joystickEnabled || (uint8_t)input_JoystickStates_7048C0[0].active != 1 )
        return 0;

    pov = (uint16_t)input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].pov[0];
    if ( pov == 0xFFFFu )
        return 0;
    if ( pov <= 0x1C1u )
        return 0x1000u;
    if ( pov >= 0xC4Eu && pov <= 0xE10u )
        return 0x1000u;
    else if ( pov >= 0x1C2u && pov <= 0x545u )
        return 0x2000u;
    else if ( pov >= 0x546u && pov <= 0x8C9u )
        return 0x4000u;
    else if ( pov >= 0x8CAu && pov <= 0xC4Du )
        return 0x8000u;
    /* 3601..0xFFFE: no branch writes the result */
    return pov;
}

char __cdecl controller_CheckBindingConflicts_468AC5(void)
{
    int deviceFilter;
    uint16_t eventB;
    uint16_t eventA;
    int pairIndex;
    int crossPairIndex;
    int row;
    int conflictCount;

    conflictCount = 0;
    for ( row = 0; row < 5; ++row )
    {
        if ( row <= 2 )
            conflictCount = 0;  /* rows 3, 4 and pass 2 keep accumulating */
        for ( pairIndex = 0; pairIndex < 16; ++pairIndex )
        {
            if ( controller_BindingMap_706CA0[row][controller_ConflictCheckPairs_5F8060[pairIndex].eventA] )
            {
                if ( controller_BindingMap_706CA0[row][controller_ConflictCheckPairs_5F8060[pairIndex].eventA] == controller_BindingMap_706CA0[row][controller_ConflictCheckPairs_5F8060[pairIndex].eventB]
                  && ++conflictCount >= 10 )
                {
                    /* 0: all devices (joystick slot 0), -1: mouse only,
                     * -2: keyboard only */
                    deviceFilter = row <= 2 ? row : 2;
                    if ( controller_IsEventActive_46833E(-deviceFilter, controller_ConflictCheckPairs_5F8060[pairIndex].eventA) )
                        goto destroy_player;
                }
            }
        }
    }
    for ( crossPairIndex = 0; ; ++crossPairIndex )
    {
        if ( crossPairIndex >= 16 )
            return 1;
        eventA = controller_ConflictCheckPairs_5F8060[crossPairIndex].eventA;
        eventB = controller_ConflictCheckPairs_5F8060[crossPairIndex].eventB;
        if ( (controller_BindingMap_706CA0[2][eventA]
              && controller_BindingMap_706CA0[3][eventA]
              && (controller_BindingMap_706CA0[2][eventA] == controller_BindingMap_706CA0[3][eventB]
               || controller_BindingMap_706CA0[2][eventB] == controller_BindingMap_706CA0[3][eventA]))
          || (controller_BindingMap_706CA0[2][eventA]
              && controller_BindingMap_706CA0[4][eventA]
              && (controller_BindingMap_706CA0[2][eventA] == controller_BindingMap_706CA0[4][eventB]
               || controller_BindingMap_706CA0[2][eventB] == controller_BindingMap_706CA0[4][eventA]))
          || (controller_BindingMap_706CA0[3][eventA]
              && controller_BindingMap_706CA0[4][eventA]
              && (controller_BindingMap_706CA0[3][eventA] == controller_BindingMap_706CA0[4][eventB]
               || controller_BindingMap_706CA0[3][eventB] == controller_BindingMap_706CA0[4][eventA])) )
        {
            if ( ++conflictCount >= 10 )
            {
                /* deviceFilter 2: all devices, joystick slot 2 */
                if ( controller_IsEventActive_46833E(2, eventA) )
                    break;
            }
        }
    }
destroy_player:
    /* Kills the local player craft (slot 0). */
    craft_ForceFatalDestroy_4143FF(&world_CraftSlots_704D40[0].cv);
    return 0;
}

/* ================================================================== */
/*  Joystick enumeration helpers                                       */
/* ================================================================== */

void controller_UpdateJoystickAxisMask_468E90(void)
{
    int16_t axisMask;
    uint8_t joystickIndex;

    for ( joystickIndex = 0; joystickIndex < di_JoystickCount_7ACFA9; ++joystickIndex )
    {
        if ( input_DeviceInfo_704280.joystick[joystickIndex].povCount )
        {
            axisMask = input_DeviceInfo_704280.joystick[joystickIndex].axisMask;
            axisMask = (int16_t)((axisMask & 0xFF00) | ((axisMask | 0x40) & 0xFF));
            input_DeviceInfo_704280.joystick[joystickIndex].axisMask = axisMask;
        }
    }
}

void controller_SelectPreferredJoystick_468F07(void)
{
    static const CHAR JOYSTICK_GUID_5F82B4[] = "JoystickGUID";

    size_t narrowLen;
    char savedGuid[256];
    int joystickIndex;
    int srcIndex;
    char guidNarrow[256];
    OLECHAR guidWide[128];
    const GUID *guidInstance;

    /* The original does not check the read result and leaves savedGuid
     * uninitialised when the value is missing; start from an empty string
     * so a missing value matches no joystick deterministically. */
    savedGuid[0] = '\0';
    registry_ReadAppValue_4D9F40((LPBYTE)savedGuid, JOYSTICK_GUID_5F82B4, 256);

    joystickIndex = 0;
    while ( (uint8_t)joystickIndex < di_JoystickCount_7ACFA9 )
    {
        guidInstance = input_GetJoystickGuidInstance_585320((uint8_t)joystickIndex);
        if ( guidInstance == NULL )
        {
            joystickIndex = (uint8_t)(joystickIndex + 1);
            continue;
        }
        /* cchMax 256 counts characters; the buffer is 256 bytes, as in the
         * original. A GUID string is 39 characters. */
        if ( !StringFromGUID2(guidInstance, guidWide, 256) )
            _assert(GUIDSTRLEN_5F82F4, CONTROLLER_C_5F82C4, 1770);
        narrowLen = 0;
        srcIndex = 0;
        do
        {
            if ( ((const char *)guidWide)[srcIndex] )
                guidNarrow[narrowLen++] = ((const char *)guidWide)[srcIndex];
            ++srcIndex;
        }
        while ( ((const char *)guidWide)[srcIndex - 1] != '}' );   /* byte just examined */
        if ( !strncmp(savedGuid, guidNarrow, narrowLen) )
        {
            controller_DemoState_64AEC0.preferredJoystick = (uint8_t)joystickIndex;
            input_PreferredJoystick_64AED4_Mirror         = (uint8_t)joystickIndex;
            return;
        }
        joystickIndex = (uint8_t)(joystickIndex + 1);
    }
    controller_DemoState_64AEC0.preferredJoystick = 0;
    input_PreferredJoystick_64AED4_Mirror         = 0;
}
