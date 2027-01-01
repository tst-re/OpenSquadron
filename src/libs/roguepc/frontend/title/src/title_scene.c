/**
 * @file title_scene.c
 * @brief Faithful 1:1 ports of the title module's scene-teardown, music
 *        bring-up, prompt-format, warning-overlay and debug-hook helpers.
 *
 * Covers:
 *   - title_CleanupScreen_45032D          (backdrop pool + speech teardown)
 *   - title_StartMenuMusic_450348         (menu music + DSP/EQ profile)
 *   - title_PrimeAudioPipeline_45C786     (main-menu audio pipeline arm)
 *   - title_DrawNoControllerWarning_456EE0(no-controller warning overlay)
 *   - title_FormatControlPresetTitle_45D070(language-switch hint text)
 *   - title_DebugHookEnter_45D066         (compiled-out debug marker)
 *   - title_DebugHookLeave_45D06B         (compiled-out debug marker)
 *
 * Original source file: title.c (binary).
 */

#include <stdio.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "snd/snd.h"
#include "audio/audio.h"
#include "layers/layers.h"     /* layers_CreatePool_43A5B0 / layers_SetPriority_43A9D7 */
#include "math/matrix.h"       /* math_SetIdentity_568550 */
#include "hal/state.h"         /* hal_SetClearEnabled_56EA90 / hal_SetDitherMode_56E9C0 */
#include "game/game.h"         /* game_shadowPool_6493E0 */
#include "message/message.h"   /* message_InitGroupIds_466160 */
#include "rogue/menu_screen.h"

/* _ftol: truncating double -> int (standard CRT). */

#include "speech/speech.h"   /* speech_Startup_48AF00 / speech_Shutdown_48B0D8 */

/* Cross-lib callees for the scene bring-up (craftFx / object / texAnim are
 * not on title.lib's include path -- declared here with their faithful binary
 * signatures, resolved at the final exe link). */
extern void            __cdecl object_InitDirectory_46F820(void);
extern void            __cdecl texAnim_AllocTable_48C380(int count);
extern void            __cdecl message_InitNodePool_46D250(void);
extern void            __cdecl message_InitObjectPool_46D9C8(void);
extern void            __cdecl particle_Init_4731E0(void);

/* input_Locked_704246 (input.lib) -- non-zero while the front-end has a
 * live controller; the warning overlay only shows when it is set. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/* ------------------------------------------------------------------ */
/*  title_CleanupScreen_45032D (0x45032D)                              */
/* ------------------------------------------------------------------ */

void title_CleanupScreen_45032D(char stopSpeech)
{
    backdrop_null_428A72();
    if (stopSpeech)
        speech_Shutdown_48B0D8();
}

/* ------------------------------------------------------------------ */
/*  title_InitMenuScene_4500A3 (0x4500A3)                              */
/* ------------------------------------------------------------------ */

/** Frontend gold-glyph FX material path (title.c @ 0x5F3F68). */
static const char FRONTEND_GOLD_TM_PATH_5F3F68[] = "frontend/gold_TM";

void title_InitMenuScene_4500A3(void)
{
    struct layer *Layer_434254;
    struct layer *v1;
    struct layer *v2;

    title_SceneContext_64A5A8.lightList = 0;
    title_SceneContext_64A5A8.overlayPass1 = 0;
    title_SceneContext_64A5A8.overlayPass0 = 0;
    title_SceneContext_64A5A8.viewportWidth = MENU_SCREEN_WIDTH;   /* +0x10 */
    title_SceneContext_64A5A8.viewportHeight = MENU_SCREEN_HEIGHT; /* +0x14 */
    title_SceneContext_64A5A8.centerX = MENU_SCREEN_CENTER_X;
    title_SceneContext_64A5A8.centerY = MENU_SCREEN_CENTER_Y;
    title_SceneContext_64A5A8.fov = 45.0f;
    title_SceneContext_64A5A8.nearClip = 0.1171875f;
    title_SceneContext_64A5A8.farClip = 93.75f;
    hal_SetClearEnabled_56EA90(0);
    hal_SetDitherMode_56E9C0(0);
    glide_sub_573D40();
    math_SetIdentity_568550(&title_SceneContext_64A5A8.matrix);
    game_shadowPool_6493E0 = layers_CreatePool_43A5B0(0x40u);
    layerPool_6493F0 = layers_CreatePool_43A5B0(8u);
    title_GlyphLayerPool_649708 = layers_CreatePool_43A5B0(8u);
    render_FrameCounter_704FE4 = 0;
    texAnim_AllocTable_48C380(4);
    title_RebelLogoMatId_64A974 =
        craftFx_LoadMaterialFromPath_414850((char *)FRONTEND_GOLD_TM_PATH_5F3F68);
    /* _assert(REF_MAT_NEQ_HAL_MATERR_5F3FAC, TITLE_C_5F3F7C, 2972); */
    fonts_LoadFxMaterials_4339A3(1);
    fonts_LoadDefinition_432E5A(game_shadowPool_6493E0, 5u, 0xDu, 0x20u);
    fonts_LoadDefinition_432E5A(game_shadowPool_6493E0, 8u, 0x11u, 0x400u);
    fonts_LoadDefinition_432E5A(title_GlyphLayerPool_649708, 0xBu, 8u, 0x200u);
    fonts_InsertLayers_43429A(0xBu, 0x14u);
    fonts_SetLayerColor_433C82(5u, 8u, &title_Color_5F29B8);
    fonts_SetLayerColor_433C82(5u, 0xAu, &title_Color_5F29B8);
    fonts_SetLayerColor_433C82(5u, 0xCu, &title_Color_5F29B8);
    fonts_InsertLayers_43429A(8u, 0x14u);
    fonts_InsertLayers_43429A(5u, 0x14u);
    Layer_434254 = fonts_GetLayer_434254(5u, 8u);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, Layer_434254, 0x19u);
    v1 = fonts_GetLayer_434254(5u, 0xAu);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, v1, 0x19u);
    v2 = fonts_GetLayer_434254(5u, 0xCu);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, v2, 0x19u);
    fonts_SetLineStartCallback_436309(title_LineStartCallback_4548E0);
    title_BioGlyphLayer_6493EC =
        fonts_CreateGlyphLayer_434F0D(8u, 0x28u, 0xEu, -264, 0xFF80u, 0xB4u, 1.35f);
    fonts_SetLayerColor_433C82(8u, 0xEu, &app_CopyrightColor_5F29BC);
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    object_InitDirectory_46F820();
    speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
    title_TallyScroller_64A960 = 0;
    backdrop_CreateGradientMaterials_428AA1(150.0f);
    backdrop_null_428A6D();
}

/* ------------------------------------------------------------------ */
/*  title_InitSubsystem_45C823 (0x45C823)                              */
/* ------------------------------------------------------------------ */

/** Level-5 reference craft-FX material path (title.c @ 0x5F4CC4). */
static const char LEVEL_LV_5_REF_TM_PATH_5F4CC4[] = "level/lv_5/ref_TM";

/** @brief One-shot title-main-menu subsystem bring-up.
 *  Original: title.c */
void title_InitSubsystem_45C823(void)
{
    struct layer *layer;
    struct layer *l1;
    struct layer *l2;

    title_SceneContext_64A5A8.lightList = 0;
    title_SceneContext_64A5A8.overlayPass1 = 0;
    title_SceneContext_64A5A8.overlayPass0 = 0;
    title_SceneContext_64A5A8.viewportWidth = MENU_SCREEN_WIDTH;        /* +0x10 */
    title_SceneContext_64A5A8.viewportHeight = MENU_SCROLL_VIEW_HEIGHT; /* +0x14 */
    title_SceneContext_64A5A8.centerX = MENU_SCREEN_CENTER_X;
    title_SceneContext_64A5A8.centerY = MENU_SCROLL_VIEW_HEIGHT / 2;
    title_SceneContext_64A5A8.fov = 45.0f;
    title_SceneContext_64A5A8.nearClip = 0.1171875f;
    title_SceneContext_64A5A8.farClip = 93.75f;
    hal_SetClearEnabled_56EA90(1);
    hal_SetClearColorEnabled_56EAB0(0);
    hal_SetClearDepthEnabled_56EAA0(1);
    hal_SetDitherMode_56E9C0(1);
    glide_sub_573D40();
    math_SetIdentity_568550(&title_SceneContext_64A5A8.matrix);
    game_shadowPool_6493E0 = layers_CreatePool_43A5B0(0x10);
    layerPool_6493F0 = layers_CreatePool_43A5B0(0x10);
    render_FrameCounter_704FE4 = 0;
    fonts_LoadDefinition_432E5A(game_shadowPool_6493E0, 5u, 0xDu, 0x80u);
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    fonts_InsertLayers_43429A(5u, 0x14u);
    layer = fonts_GetLayer_434254(5u, 8u);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, layer, 0x19u);
    l1 = fonts_GetLayer_434254(5u, 0xAu);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, l1, 0x19u);
    l2 = fonts_GetLayer_434254(5u, 0xCu);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, l2, 0x19u);
    object_InitDirectory_46F820();
    speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
    backdrop_null_428A6D();
    texAnim_AllocTable_48C380(32);
    craftFx_LoadMaterialFromPath_414850((char *)LEVEL_LV_5_REF_TM_PATH_5F4CC4);
    message_InitNodePool_46D250();
    message_InitObjectPool_46D9C8();
    message_InitGroupIds_466160();
    particle_Init_4731E0();
}

/* ------------------------------------------------------------------ */
/*  title_StartMenuMusic_450348 (0x450348)                             */
/* ------------------------------------------------------------------ */

/** @brief Begin title-screen music playback + initialise the DSP/EQ profile.
 *  Original: title.c */
void title_StartMenuMusic_450348(void)
{
    audio_SetInstrument_45D488(1u);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 1);
    snd_SendCommand_5933DA(0x7Fu, 0x32u, 0xFEu);
    snd_SendCommand_5933DA(0x78u, 0x32u, 0xFDu);
    title_MenuEqParams_64A980.hardGain0 = 160;
    title_MenuEqParams_64A980.hardEnable = 1;
    title_MenuEqParams_64A980.hardGain1 = 155;
    title_MenuEqParams_64A980.freqHigh = 120;
    title_MenuEqParams_64A980.hardCutoff = 65;
    title_MenuEqParams_64A980.softEnable = 1;
    title_MenuEqParams_64A980.softGain0 = 1310;
    title_MenuEqParams_64A980.softGain1 = 3932;
    title_MenuEqParams_64A980.softGain2 = 6553;
    title_MenuEqParams_64A980.softGain3 = 2048;
    snd_Cleanup_593B8D(&title_MenuEqParams_64A980);
}

/* ------------------------------------------------------------------ */
/*  title_PrimeAudioPipeline_45C786 (0x45C786)                         */
/* ------------------------------------------------------------------ */

/** @brief Prime the main-menu audio pipeline (instrument + song + EQ).
 *  Original: title.c */
void title_PrimeAudioPipeline_45C786(void)
{
    audio_SetInstrument_45D488(0x1Du);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 59);
    snd_SendCommand_5933DA(0x7Fu, 0x32u, 0xFEu);
    snd_SendCommand_5933DA(0x78u, 0x32u, 0xFDu);
    title_AudioPipelineEqParams_64A808.hardGain0 = 160;
    title_AudioPipelineEqParams_64A808.hardEnable = 1;
    title_AudioPipelineEqParams_64A808.hardGain1 = 155;
    title_AudioPipelineEqParams_64A808.freqHigh = 120;
    title_AudioPipelineEqParams_64A808.hardCutoff = 65;
    title_AudioPipelineEqParams_64A808.softEnable = 1;
    title_AudioPipelineEqParams_64A808.softGain0 = 1310;
    title_AudioPipelineEqParams_64A808.softGain1 = 3932;
    title_AudioPipelineEqParams_64A808.softGain2 = 6553;
    title_AudioPipelineEqParams_64A808.softGain3 = 2048;
    snd_Cleanup_593B8D(&title_AudioPipelineEqParams_64A808);
}

/* ------------------------------------------------------------------ */
/*  title_DrawNoControllerWarning_456EE0 (0x456EE0)                    */
/* ------------------------------------------------------------------ */

/** @brief Draw / hide the "no controller" warning prompt overlay.
 *  Original: title.c */
void title_DrawNoControllerWarning_456EE0(char highlight)
{
    char *text;
    int16_t v2;
    float scale;
    struct layer *layer;
    uint8_t layerIndex;
    float v6;
    uint8_t fontId;

    fontId = (highlight != 0) + 8;
    layerIndex = highlight != 0 ? 10 : 16;
    if (highlight)
        scale = 0.47999999f;
    else
        scale = 1.0f;
    if (input_Locked_704246)
    {
        layer = fonts_GetLayer_434254(fontId, layerIndex);
        fonts_SetLayoutFlags_434B08(2, 640, 0);
        v6 = (float)(highlight != 0 ? 212 : 160);
        v2 = (int16_t)(int32_t)(v6 + -320.0);
        text = text_GetString_48CD2A(193);
        fonts_SetupLayer_43432A(fontId, text, layerIndex, v2, 190);
        fonts_SetLayerColor_433C82(fontId, layerIndex, &ui_PromptColor_5F29C4);
        fonts_SetLayerScale_434073(fontId, layerIndex, scale);
        if (highlight)
            layer->yScale = layer->yScale * 1.2f;
        fonts_SetLayerAlpha_433D0E(fontId, layerIndex, 0xFEu);
    }
    else
    {
        fonts_SetLayerAlpha_433D0E(fontId, layerIndex, 0);
    }
}

/* ------------------------------------------------------------------ */
/*  title_FormatControlPresetTitle_45D070 (0x45D070)                   */
/* ------------------------------------------------------------------ */

/** @brief Format the localized "Press B / [Language Name]" hint text.
 *  Original: title.c */
void title_FormatControlPresetTitle_45D070(char *buffer)
{
    char *v1;
    char *v2;
    char *String_48CD2A;
    char *v4;

    if (text_LanguageId_704226 == TEXT_LANGUAGE_FRENCH)
    {
        String_48CD2A = text_GetString_48CD2A(game_ControlPreset_704225 + 127);
        v1 = text_GetString_48CD2A(180);
        sprintf(buffer, "%s %s", v1, String_48CD2A);
    }
    else
    {
        v4 = text_GetString_48CD2A(180);
        v2 = text_GetString_48CD2A(game_ControlPreset_704225 + 127);
        sprintf(buffer, "%s %s", v2, v4);
    }
}

/* ------------------------------------------------------------------ */
/*  title_DebugHookEnter_45D066 / title_DebugHookLeave_45D06B          */
/* ------------------------------------------------------------------ */

/** @brief Compiled-out debug / profiling hook -- main-menu enter.
 *  Original: title.c */
void title_DebugHookEnter_45D066(void)
{
    ;
}

/** @brief Compiled-out debug / profiling hook -- main-menu leave.
 *  Original: title.c */
void title_DebugHookLeave_45D06B(void)
{
    ;
}
