/**
 * @file title_orchestrator.c
 * @brief Front-end multi-screen page sequencer -- the per-frame menu
 *        loop + page-family state machine.
 *
 * Faithful 1:1 port of title_RunMenuOrchestrator_44AEA0 from the
 * binary's title module. Drives the whole front-end: backdrop fade-in,
 * the per-frame input poll, the hal_BeginFrame / BuildViewportCommands
 * present chain, and the switch(pageFamily) dispatch covering the
 * main menu, slide transitions, tile-grid backdrop swap, pilot-bio
 * browser, save-slot carousel, name-entry ring menu, language select,
 * slider sub-pages, erase-confirm, and high-scores screens.
 *
 * Control flow, struct field order, magic constants, and the goto
 * label structure match the binary verbatim (NO helper extraction).
 * The CRT helpers helpers map to the standard C library (ftol =
 * truncating cast, fmod = <math.h>, sprintf/strcpy/memcpy = libc,
 * rand = <stdlib.h>), exactly as title_menu.c.
 *
 * Callees outside title.lib (snd / input / text / loadsave / queue /
 * audio / glide) are declared in title_internal.h or the owning library
 * headers and resolved at link time; title_stubs.c lists where each
 * group is defined.
 *
 * Original source file: title.c (binary), title_RunMenuOrchestrator_44AEA0.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "layers/layers.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "hal/view.h"
#include "hal/command.h"
#include "hal/backend.h"
#include "hal/scene.h"      /* hal_PresentFrame_56E7E0 */
#include "hal/surface.h"
#include "game/game.h"      /* game_shadowPool_6493E0, title_ScreenElapsed_64A978, game_CalcDeltaTime, game_PollFrontendInput */
#include "game/state.h"     /* game_CheatFlags_704248 */
#include "input/device.h"   /* input_PollAll_586180 */
#include "input/menu.h"     /* input_GetMenuButtons_43E4D2 */
#include "snd/snd.h"        /* snd_StopAll_592E45, snd_PollMixer_593788 */
#include "snd/snd_songpage.h" /* snd_StartSongPageLocked_597258, snd_PageSetVolumeLocked_594EE1 */

/* The orchestrator's page-family render loop drives the front-end
 * layer pool (defined in title_globals.c). */
extern struct layers_pool *layerPool_6493F0;

/* Backdrop-fade thread param (resource-manager worker index). The
 * binary stores -1 here; backdrop loaders take it by value as an int
 * threadIndex. */
extern int game_ThreadIndex_704FF0;

/* CHEATF_DEV_TEAM_PIC / CHEATF_UNK_21, read by the name-entry /
 * cheat-code branches, come from enum game_cheat_mask (game/cheats.h,
 * pulled in via game/state.h). */

/* Cursor-advance "next" button mask. The binary spells this as
 * (&loc_500500 & buttons): loc_500500's address is the literal mask
 * value 0x500500 used by the forward-cursor test. */
#define TITLE_CURSOR_NEXT_MASK 0x500500

/* String literals from .rdata (decoded by value -- ASCII only). */
static const char HILITE_5F3D08[]  = "hilite";
static const char TITLE_5F3D10[]   = "title";
static const char BACK1_5F3D20[]   = "back1";
static const char TITLE_5F3D30[]   = "title";
static const char BLACK_5F3D38[]   = "black";
static const char DASH3_5F3D40[]   = "---";
static const char DASH8_5F3D44[]   = "--------";
static const char FRONT_TXT_5F3D50[] = "front_TXT";
static const char LEVEL0_5F3D94[]  = "level0";
static const char EMPTY_5F3D9C[]   = "empty";
static const char EMPTY_5F3DA4[]   = "empty";

void title_RunMenuOrchestrator_44AEA0(uint8_t controllerIndex, char entryFlags)
{
    int properties;
    struct layer *v3;
    void *SongData_45D6C0;
    int v11;
    int v12;
    char *v13;
    char *v14;
    int v15;
    char direction;
    char *String_48CD2A;
    int v25;
    char *v30;
    struct layer *v44;
    struct layer *v45;
    char *v50;
    char *v51;
    char v56;
    struct backdrop *meshA;
    int16_t ta;
    int16_t tb;
    int16_t tc;
    int16_t td;
    int16_t te;
    struct backdrop *meshB;
    float t_4a;
    int16_t t_4b;
    int16_t t_4c;
    float t_4d;
    float v92;
    float v93;
    float v94;
    float v95;
    float v96;
    char v97;
    char v98;
    struct hal_scene_node *swapNode;
    struct hal_color_rgba rgb;
    uint8_t v101[4];
    uint8_t flagOut[4];
    int v103;
    int v104;
    struct hal_color_rgba color = { 0u, 0u, 0u, 0u };
    struct layer *Layer_434254;
    uint16_t v107;
    int a3;
    uint16_t layerIndex[2];
    /* The volume page walks game_Volumes_704250 by index, as the binary
     * does (volumeBytes[volumeIndex]). */
    uint8_t *const volumeBytes = game_Volumes_704250;
    float alpha;
    int v112;
    int v113;
    struct game_high_score *highScoreTable;
    struct layer *Layer_42839E;
    int v116;
    int v117;
    int v118;
    int v119;
    float a2;
    char v121;
    int v122;
    int pageFamily;
    float v124;
    struct title_swap_state *swap;
    int v126;
    float v127;
    struct layer *layer;
    int v129;
    int v130;
    unsigned int i;
    float v132;
    int v133;
    float v134;
    int v135;
    int v136;
    uint8_t v137;
    int v138;
    float v139;
    int v140;
    int v141;
    int v142;
    int v143;
    int v144;
    float v145;
    float v146;
    float v147;
    struct title_highscore_state *hState;
    char backFileName[64];
    float v150;
    float v151;
    int v152;
    int v153;
    char v154;
    float v155;
    float t;
    float deltaTime;
    struct title_menu_state *menuState_1;
    float scale;
    int context;
    int v161;
    struct title_menu_state *menuState;

    v140 = 0;
    v152 = 0;
    v161 = 0;
    v135 = 1;
    v133 = 0;
    v116 = 0;
    v130 = 0;
    v137 = 0;
    v117 = 0;
    v121 = 2;
    v143 = 0;
    v126 = 0;
    v118 = 0;
    v154 = 0;
    v119 = 0;
    v138 = 0;
    v144 = 0;
    v122 = 0;
    v127 = 0.0;
    scale = 0.0;
    v146 = 0.0;
    v145 = 0.0;
    a2 = 0.0;
    v147 = 0.0;
    v150 = 0.0;
    v124 = 0.0;
    menuState_1 = 0;
    hState = 0;
    title_InitMenuScene_4500A3();
    title_StartMenuMusic_450348();
    title_InitSavePanels_44F317();
    title_TL_6493E4 = title_AllocPrimaryMesh_454944();
    title_SetupSlider_456BF4(game_shadowPool_6493E0, 0xFu);
    swap = title_AllocSwapState_452FA4();
    context = title_BuildControlPresetScene_453D67();
    v136 = (char)(rand() % 7);
    title_NextBackground_64AAC0 = backdrop_CreateFromImage_42792D(2, 64, 32, 0);
    title_BioPortrait_64A97C = backdrop_CreateFromImageEx_4279F6(title_NextBackground_64AAC0, 0xC0u, 0xA0u, 0, 0, 0);
    layer = backdrop_GetLayer_42839E(title_BioPortrait_64A97C);
    layer->xScale = 1.25f;
    layers_Insert_43A665(game_shadowPool_6493E0, layer, 0x14u);
    backdrop_AddToPool_428E4F(game_shadowPool_6493E0, title_BioPortrait_64A97C, 8.0f, 0x14u);
    for (i = 0; i < 3; ++i)
    {
        title_SavePanels_64A880[i].backdrop = backdrop_CreateFromImageEx_4279F6(title_NextBackground_64AAC0, 0x100u, 0xA0u, 0, 256, 160);
        backdrop_AddToPool_428E4F(game_shadowPool_6493E0, title_SavePanels_64A880[i].backdrop, 12.0f, 0x14u);
        Layer_42839E = backdrop_GetLayer_42839E(title_SavePanels_64A880[i].backdrop);
        properties = Layer_42839E->properties;
        properties |= 0x20;
        Layer_42839E->properties = properties;
        layers_Insert_43A665(game_shadowPool_6493E0, Layer_42839E, 0x14u);
    }
    title_HiliteBackdrop_64A958 = backdrop_CreateFromNative_427CBC(HILITE_5F3D08, 128, 32, 1);
    v3 = backdrop_GetLayer_42839E(title_HiliteBackdrop_64A958);
    layers_Insert_43A665(game_shadowPool_6493E0, v3, 0x2Du);
    strcpy(backFileName, TITLE_5F3D10);
    if (entryFlags)
        sprintf(backFileName, "back%d", v136 + 1);
    title_Background_64A474 = backdrop_LoadFromJPEG_427070(backFileName, 2, 64, 32, 0, game_ThreadIndex_704FF0);
    backdrop_SetPosition_4283A9(title_Background_64A474, -320, -240);
    title_SetupTitleLogo_44ED23();
    if (entryFlags != 11)
    {
        SongData_45D6C0 = audio_GetSongData_45D6C0(1);
        title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(1u, 1u, SongData_45D6C0, 0);
    }
    pageFamily = 0;
    menuState = title_LoadMenuPage_45085A(0, controllerIndex, entryFlags);
    v155 = 0.0;
    t = 0.0;
    v134 = 0.0;
    title_CarouselPhase_64A9C8 = 0.0;
    title_CarouselVelocity_649800 = 0.0;
    title_SelectedSavePanel_64A9CC = 0;
    title_CarouselPageCursor_649C6C = 0;
    title_ScreenElapsed_64A978 = 0.0;
    v153 = 0;
    title_CarouselFadeAlpha_649C68 = 1.0;
    title_HighScoreFadeTo_649C60 = 0.0;
    title_HighScoreFadeCur_64A95C = 0.0;
    v139 = 30.0;
    deltaTime = 0.0;
    v132 = 23.2717f;
    title_SwapTrigger_649850 = 0;
    title_BackdropStayBright_6493E8 = 0;
    title_OptionSubPageGate_649C64 = 0;
    title_FadeTimer_6497FC = 0.0;
    v151 = 0.0;
    v141 = 0;
    v129 = 0;
    v142 = 0;
    if ((entryFlags & 4) != 0)
    {
        hState = title_InitHighScoreState_455DC8();
        title_HighScoreFadeTo_649C60 = 0.0;
        title_HighScoreFadeCur_64A95C = 1.0;
        title_ClearMenuEntries_4521B7(menuState);
        title_LoadMenuPage_45085A(4u, controllerIndex, entryFlags);
        title_StepMenuPage_4521D2(menuState, deltaTime, 0.0, 1, 1);
        menuState->pageSubFamily = 1;
        pageFamily = 15;
    }
    if ((entryFlags & 8) != 0)
    {
        title_ClearMenuEntries_4521B7(menuState);
        title_LoadMenuPage_45085A(9u, controllerIndex, entryFlags);
        title_StepMenuPage_4521D2(menuState, deltaTime, 0.0, 1, 1);
        pageFamily = 0;
    }
    if ((entryFlags & 0x10) != 0)
    {
        backdrop_LoadAndDecode_42719F(title_NextBackground_64AAC0, BACK1_5F3D20, game_ThreadIndex_704FF0);
        v152 = 0;
        v130 = 0;
        v117 = 8;
        title_ClearMenuEntries_4521B7(menuState);
        title_LoadMenuPage_45085A(8u, controllerIndex, entryFlags);
        title_StepMenuPage_4521D2(menuState, deltaTime, 0.0, 1, 1);
        entryFlags &= ~2u;
        pageFamily = 5;
    }
    while (1)
    {
        deltaTime = (float)game_CalcDeltaTime_43D4FB();
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        title_ScreenElapsed_64A978 = deltaTime * 30.0f + title_ScreenElapsed_64A978;
        rand();
        if (!v141)
        {
            v151 = deltaTime * 3.0f + v151;
            if (v151 > 1.0f)
                v151 = 1.0f;
            Layer_434254 = backdrop_GetLayer_42839E(title_Background_64A474);
            Layer_434254->properties |= 2u;
            Layer_434254->color.r = (uint8_t)(int)(v151 * 255.0f);
            Layer_434254->color.g = (uint8_t)(int)(v151 * 255.0f);
            Layer_434254->color.b = (uint8_t)(int)(v151 * 255.0f);
            Layer_434254->color.a = 0xFF;
            if (v151 == 1.0f)
                v141 = 1;
        }
        title_LogoSceneRoot_64970C = 0;
        title_SceneContext_64A5A8.sceneRoot = 0;
        title_SceneContext_64A5A8.lightList = 0;
        title_SceneContext_64A5A8.overlayPass1 = 0;
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        title_SceneContext_64A5A8.overlayPass0 = backdrop_GetLayer_42839E(title_Background_64A474);
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_FlushPass_56E330();
        title_SceneContext_64A5A8.overlayPass0 = 0;
        switch (pageFamily)
        {
            case 0:
                if ((entryFlags & 1) == 0)
                    goto LABEL_23;
                v139 = v139 - deltaTime;
                if (v139 >= 0.0f)
                    goto LABEL_23;
                text_LanguageId_704226 = TEXT_LANGUAGE_ENGLISH;
                goto LABEL_54;
            case 1:
                if (v155 <= 0.0f)
                {
                    if (backdrop_null_428A94(flagOut) || title_SwapTrigger_649850)
                    {
                        meshB = title_NextBackground_64AAC0;
                        meshA = title_Background_64A474;
                        direction = (char)rand();
                        title_InitSwapState_452FE3(swap, direction & 3, meshA, meshB);
                        if ((entryFlags & 2) != 0)
                            snd_PageSetVolumeLocked_594EE1(0, 0x1F4u, title_MusicVoice_64A47C, 1);
                        pageFamily = 2;
                    }
                }
                else
                {
                    v155 = v155 - deltaTime;
                    if (v155 < 0.0f)
                        v155 = 0.0f;
LABEL_117:
                    title_StepMenuPage_4521D2(menuState, deltaTime, v155, 1, 1);
                }
                goto LABEL_398;
            case 2:
                if (title_StepSwapState_453027(swap, deltaTime) || title_SwapTrigger_649850)
                {
                    if ((entryFlags & 2) != 0)
                    {
                        v161 = 1;
                    }
                    else
                    {
                        title_SwapTrigger_649850 = 0;
                        switch (v117)
                        {
                            case 0:
                                v132 = 23.2717f;
                                pageFamily = 0;
                                break;
                            case 1:
                                title_PopulateSavePanels_44F0C8();
                                title_CarouselPhase_64A9C8 = 0.0;
                                pageFamily = 6;
                                break;
                            case 4:
                                hState = title_InitHighScoreState_455DC8();
                                title_HighScoreFadeTo_649C60 = 0.0;
                                title_HighScoreFadeCur_64A95C = 1.0;
                                v129 = 0;
                                if (v142)
                                {
                                    entryFlags |= 2u;
                                    v142 = 0;
                                }
                                pageFamily = 15;
                                break;
                            case 5:
                                v134 = 0.0;
                                t = 0.0;
                                scale = 0.0;
                                title_RefreshControlPresetText_4542EA(context, game_ControlPreset_704225);
                                pageFamily = 4;
                                break;
                            case 7:
                                snd_KeyOnPageLocked_58EE59(123, 60, 0x40u);
                                title_SetRingAnim_454F5B(title_TL_6493E4, 0.14f, -2.7f);
                                v147 = 0.0;
                                v143 = 0;
                                pageFamily = 13;
                                break;
                            case 8:
                                v152 = 0;
                                v130 = 0;
                                pageFamily = 5;
                                break;
                            default:
                                pageFamily = 0;
                                break;
                        }
                        title_ClearMenuEntries_4521B7(menuState);
                        title_LoadMenuPage_45085A((uint8_t)v117, controllerIndex, entryFlags);
                        v155 = 0.0;
                    }
                }
                goto LABEL_398;
            case 3:
                v155 = v155 - deltaTime;
                if (v155 < 0.0f)
                {
                    v155 = 0.0f;
                    if (backdrop_FadeIn_42896B(layerPool_6493F0, &title_SceneContext_64A5A8, deltaTime))
                        v161 = 1;
                }
                goto LABEL_117;
            case 4:
                if (v134 != 0.0f)
                {
                    t = v134 * deltaTime + t;
                    if (t > 0.0f)
                    {
                        if (t >= 1.0f)
                        {
                            v134 = 0.0;
                            t = 0.0;
                        }
                    }
                    else
                    {
                        v134 = 0.0;
                        t = 0.0;
                    }
                    if (!v153 && ((t > 0.5f && v134 > 0.0f) || (t < 0.5f && v134 < 0.0f)))
                    {
                        title_FormatControlPresetTitle_45D070(title_Buffer_64A9A8);
                        menuState->title = title_Buffer_64A9A8;
                        fonts_SetupLayer_43432A(
                            5u,
                            (char *)menuState->title,
                            9u,
                            menuState->pageOffsetX - 320,
                            menuState->pageOffsetY + menuState->pageYBase + -72 - 36 * menuState->entryCount / 2);
                        menuState->shadowOffset = 0.0f;
                        title_RefreshControlPresetText_4542EA(context, game_ControlPreset_704225);
                        v153 = 1;
                    }
                }
                if (v134 == 0.0f)
                {
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x800200) != 0)
                    {
                        if (game_ControlPreset_704225)
                            v98 = game_ControlPreset_704225 - 1;
                        else
                            v98 = 3;
                        game_ControlPreset_704225 = v98;
                        snd_KeyOnPageLocked_58EE59(123, 65, 0x40u);
                        t = 1.0;
                        v134 = -1.0;
                        v153 = 0;
                    }
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x400100) != 0)
                    {
                        if (game_ControlPreset_704225 == 3)
                            v97 = 0;
                        else
                            v97 = game_ControlPreset_704225 + 1;
                        game_ControlPreset_704225 = v97;
                        snd_KeyOnPageLocked_58EE59(123, 65, 0x40u);
                        v134 = 1.0;
                        v153 = 0;
                    }
                }
                goto LABEL_23;
            case 5:
                Layer_434254 = backdrop_GetLayer_42839E(title_BioPortrait_64A97C);
                backdrop_UpdateShadows_428FF4(game_shadowPool_6493E0, game_shadowPool_6493E0, title_BioPortrait_64A97C, 0.0);
                fonts_UpdateGlyph_4351EF(title_BioGlyphLayer_6493EC, deltaTime);
                if ((unsigned int)v130 >= 2u)
                {
                    String_48CD2A = text_GetString_48CD2A(173);
                    fonts_SetupLayer_43432A(8u, String_48CD2A, 1u, -320, 210);
                    fonts_SetLayerColor_433C82(8u, 1u, &app_CopyrightColor_5F29BC);
                    fonts_SetLayerScale_434073(8u, 1u, 1.0);
                    if (v130 == 4)
                        v96 = 1.0f - v124;
                    else
                        v96 = v124;
                    fonts_SetLayerAlpha_433D0E(8u, 1u, (uint8_t)(int)(v96 * 254.0f));
                }
                switch (v130)
                {
                    case 0:
                        Layer_434254 = backdrop_GetLayer_42839E(title_BioPortrait_64A97C);
                        Layer_434254->xTileCount = title_PilotBios_5F29E8[title_CurrentPilot_649804].portraitWidth / 64;
                        Layer_434254->yTileCount = title_PilotBios_5F29E8[title_CurrentPilot_649804].portraitHeight / 32;
                        title_BioPortrait_64A97C->shadowInfo.imageWidth = title_PilotBios_5F29E8[title_CurrentPilot_649804].portraitWidth;
                        title_BioPortrait_64A97C->shadowInfo.imageHeight = title_PilotBios_5F29E8[title_CurrentPilot_649804].portraitHeight;
                        backdrop_CopyTilesFromSlice_427C52(title_BioPortrait_64A97C, title_NextBackground_64AAC0, 0);
                        backdrop_Load_428A77(title_BioPortrait_64A97C, title_PilotBios_5F29E8[title_CurrentPilot_649804].portraitPath);
                        backdrop_SetPosition_4283A9(
                            title_BioPortrait_64A97C,
                            title_PilotBios_5F29E8[title_CurrentPilot_649804].viewportX - 320,
                            title_PilotBios_5F29E8[title_CurrentPilot_649804].viewportY - 240);
                        snd_PageSetVolumeLocked_594EE1(0x3Cu, 0x1F4u, title_MusicVoice_64A47C, 0);
                        v130 = 1;
                        goto LABEL_398;
                    case 1:
                        if (backdrop_null_428A94(v101))
                        {
                            title_TallyScroller_64A960 = queue_Create_43E9A0(
                                                             (const uint16_t *)title_PilotBios_5F29E8[title_CurrentPilot_649804].scriptData,
                                                             0.69999999f,
                                                             125);
                            fonts_SetLayoutFlags_434B08(13, 0, 545);
                            v50 = text_GetString_48CD2A(title_PilotBios_5F29E8[title_CurrentPilot_649804].bioStringId);
                            fonts_SetGlyphText_43510B(title_BioGlyphLayer_6493EC, v50, 8);
                            fonts_SetLayoutFlags_434B08(2, 640, 0);
                            layers_SetVisible_43A922(game_shadowPool_6493E0, Layer_434254, 1);
                            Layer_434254->properties |= 3u;
                            Layer_434254->color.a = 0;
                            v124 = 0.0;
                            v130 = 2;
                        }
                        goto LABEL_398;
                    case 2:
                        v124 = v124 + deltaTime;
                        if (v124 > 1.0f)
                            v124 = 1.0f;
                        Layer_434254->color.a = (uint8_t)(int)(v124 * 255.0f);
                        if (v124 == 1.0f)
                        {
                            v25 = Layer_434254->properties;
                            v25 = (v25 & ~0xFF) | ((unsigned int)(v25 & 0xFC) & 0xFF);
                            Layer_434254->properties = v25;
                            v137 = 0;
                            v130 = 3;
                        }
                        goto LABEL_398;
                    case 3:
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x4000) != 0)
                            v137 = 6;
                        switch (v137)
                        {
                            case 6u:
                                v152 = 1;
                                v137 = 0;
                                title_BackdropStayBright_6493E8 = 0;
                                snd_KeyOnPageLocked_58EE59(109, 100, 0x40u);
                                if ((entryFlags & 0x10) != 0)
                                    entryFlags |= 2u;
                                break;
                            case 7u:
                                title_SwapTrigger_649850 = 1;
                                title_BackdropStayBright_6493E8 = 1;
                                title_BioDirection_64A470 = 0;
                                --title_CurrentPilot_649804;
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                break;
                            case 8u:
                                title_SwapTrigger_649850 = 1;
                                title_BackdropStayBright_6493E8 = 1;
                                title_BioDirection_64A470 = 2;
                                ++title_CurrentPilot_649804;
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                break;
                            default:
                                goto LABEL_196;
                        }
                        fonts_StartGlyphScroll_435CA0(title_BioGlyphLayer_6493EC);
                        Layer_434254->properties |= 3u;
                        if (title_TallyScroller_64A960)
                            queue_RequestStop_43EC20(title_TallyScroller_64A960);
                        v124 = 0.0;
                        v130 = 4;
                        v137 = 0;
                        goto LABEL_196;
                    case 4:
                        v124 = v124 + deltaTime;
                        if (v124 > 1.0f)
                            v124 = 1.0f;
                        Layer_434254->color.a = (uint8_t)(int)((1.0f - v124) * 255.0f);
                        if (v124 != 1.0f || !fonts_IsGlyphIdle_435C51(title_BioGlyphLayer_6493EC))
                            goto LABEL_398;
                        layers_SetVisible_43A922(game_shadowPool_6493E0, Layer_434254, 0);
                        if (v152)
                            v117 = menuState->pageSubFamily;
                        break;
                    default:
                        goto LABEL_398;
                }
                goto LABEL_63;
            case 6:
                title_StepCarouselRotation_44F911(menuState, deltaTime);
                if (title_CarouselVelocity_649800 == 0.0f)
                {
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x400100) != 0)
                    {
                        snd_KeyOnPageLocked_58EE59(23, 127, 0x40u);
                        title_CarouselPhase_64A9C8 = 1.0f - deltaTime;
                        title_CarouselVelocity_649800 = -1.0;
                        if (--title_CarouselPageCursor_649C6C < 0)
                            title_CarouselPageCursor_649C6C = 2;
                        title_CarouselMidGate_64A968 = 0;
                    }
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x800200) != 0)
                    {
                        snd_KeyOnPageLocked_58EE59(23, 127, 0x40u);
                        title_CarouselVelocity_649800 = 1.0;
                        if (++title_CarouselPageCursor_649C6C == 3)
                            title_CarouselPageCursor_649C6C = 0;
                        title_CarouselMidGate_64A968 = 0;
                    }
                }
                v95 = (float)fmod(title_CarouselPhase_64A9C8, 1.0);
                t_4a = math_SmoothStep_43D9C4(v95) / 3.0f + title_CarouselPageCursor_649C6C / 3.0f;
                title_PlaceCarouselPanels_44FB8C(t_4a);
                input_ClearButtonsPressed_43E500(controllerIndex, 12583680);
                if (title_CarouselPhase_64A9C8 != 0.0f && title_CarouselPhase_64A9C8 != 1.0f)
                {
                    input_ClearButtonsPressed_43E500(controllerIndex, 36864);
                    input_ClearButtonsPressed_43E500(controllerIndex, 3840);
                    input_ClearButtonsPressed_43E500(controllerIndex, 15728640);
                }
                if (!title_SavePanels_64A880[0].loadedFlag || !title_SavePanels_64A880[1].loadedFlag || !title_SavePanels_64A880[2].loadedFlag)
                {
LABEL_196:
                    input_ClearButtonsPressed_43E500(controllerIndex, 0x4000);
                    goto LABEL_23;
                }
                if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x4000) == 0)
                    goto LABEL_23;
                snd_KeyOnPageLocked_58EE59(109, 100, 0x40u);
                v150 = 1.0;
                v140 = 0;
                pageFamily = 10;
                goto LABEL_398;
            case 7:
                if (title_SavePageFade_64AAC4 > 0.0f)
                {
                    title_SavePageFade_64AAC4 = title_SavePageFade_64AAC4 - deltaTime;
                    if (title_SavePageFade_64AAC4 < 0.0f)
                        title_SavePageFade_64AAC4 = 0.0f;
                }
                if (title_SavePageFade_64AAC4 >= 0.5f)
                    v94 = title_SavePageFade_64AAC4;
                else
                    v94 = 0.5f;
                alpha = (v94 - 0.5f) * 2.0f;
                title_FadeCarouselEntries_44FDA3(alpha, 1, 1, 0, 0);
                Layer_434254 = backdrop_GetLayer_42839E(title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].backdrop);
                if (v121)
                {
                    if (v121 == 1)
                    {
                        if (title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].loadedFlag
                            && title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].animScale == 1.0f)
                        {
                            v121 = 2;
                        }
                    }
                    else if (v121 == 2 && v133 == 3)
                    {
                        title_BuildAreYouSurePrompt_452B04(menuState, 0, 1);
                        title_StepMenuPage_4521D2(menuState, deltaTime, v155, 0, 1);
                        v30 = text_GetString_48CD2A(168);
                        title_StageMenuStatus_45286E(menuState, v30);
                        pageFamily = 8;
                    }
                }
                else
                {
                    Layer_434254->properties |= 1u;
                    Layer_434254->color.a = (uint8_t)(int)(title_SavePageFade_64AAC4 * 255.0f);
                    if (title_SavePageFade_64AAC4 == 0.0f)
                    {
                        layers_SetVisible_43A922(game_shadowPool_6493E0, Layer_434254, 0);
                        title_LoadSavePanelInstant_44F472(title_SelectedSavePanel_64A9CC, LEVEL0_5F3D94);
                        v121 = 1;
                    }
                }
                if (title_SavePageFade_64AAC4 <= 0.0f)
                {
                    title_FadeTimer_6497FC = title_FadeTimer_6497FC + deltaTime;
                    if (title_FadeTimer_6497FC > 1.0f)
                        title_FadeTimer_6497FC = 1.0f;
                    ta = (int16_t)pageFamily;
                    v113 = (uint8_t)title_StepRing_454F92(
                                       &title_SceneContext_64A5A8,
                                       title_TL_6493E4,
                                       controllerIndex,
                                       math_SmoothStep_43D9C4(title_FadeTimer_6497FC),
                                       deltaTime,
                                       1,
                                       ta,
                                       1);
                    if (title_TL_6493E4->angVelocity == 0.0f)
                    {
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x9000) != 0)
                        {
                            if ((unsigned int)v133 >= 3u)
                            {
                                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                            }
                            else
                            {
                                ((char *)menuState->entryLabels[0])[v133] = title_RingChars_5F2D00[v113];
                                v133 = v133 + 1;
                                snd_KeyOnPageLocked_58EE59(49, 80, 0x40u);
                                title_InstallMenuEntries_451EE6(menuState, 1, 0);
                            }
                        }
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x4000) != 0)
                        {
                            if (v133)
                            {
                                snd_KeyOnPageLocked_58EE59(124, 127, 0x40u);
                                v133 = v133 - 1;
                                ((char *)menuState->entryLabels[0])[v133] = 45;
                                title_InstallMenuEntries_451EE6(menuState, 1, 0);
                            }
                            else
                            {
                                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                            }
                        }
                    }
                }
                goto LABEL_398;
            case 8:
                if (title_SavePageFade_64AAC4 >= 1.0f)
                    goto LABEL_23;
                title_SavePageFade_64AAC4 = title_SavePageFade_64AAC4 + deltaTime;
                if (title_SavePageFade_64AAC4 > 1.0f)
                    title_SavePageFade_64AAC4 = 1.0f;
                tb = (int16_t)pageFamily;
                title_StepRing_454F92(
                    &title_SceneContext_64A5A8,
                    title_TL_6493E4,
                    controllerIndex,
                    math_SmoothStep_43D9C4(1.0f - title_SavePageFade_64AAC4),
                    deltaTime,
                    0,   /* inputEnabled: push 0 at 0x44D244 */
                    tb,
                    0);
                title_FadeCarouselEntries_44FDA3(title_SavePageFade_64AAC4, 0, 1, 0, 0);
                goto LABEL_398;
            case 9:
                Layer_434254 = backdrop_GetLayer_42839E(title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].backdrop);
                if (v116 == 1)
                {
                    v146 = deltaTime * 2.0f + v146;
                    if (v146 > 1.0f)
                    {
                        v146 = 1.0f;
                        title_LoadSavePanelInstant_44F472(title_SelectedSavePanel_64A9CC, EMPTY_5F3D9C);
                        v116 = 2;
                    }
                }
                else if (v116 == 2
                         && title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].loadedFlag
                         && title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].animScale == 1.0f)
                {
                    v116 = 3;
                }
                if (title_SavePageFade_64AAC4 > 0.0f)
                {
                    title_SavePageFade_64AAC4 = title_SavePageFade_64AAC4 - deltaTime;
                    if (title_SavePageFade_64AAC4 < 0.0f)
                        title_SavePageFade_64AAC4 = 0.0f;
                    if (title_SavePageFade_64AAC4 <= 0.5f)
                        v93 = title_SavePageFade_64AAC4;
                    else
                        v93 = 1.0f - title_SavePageFade_64AAC4;
                    alpha = 1.0f - v93 * 2.0f;
                    v107 = title_EraseFadeSkip2_64AAD4 != 0 ? 2 : 0;
                    for (layerIndex[0] = v107; layerIndex[0] < 5u; ++layerIndex[0])
                    {
                        fonts_SetLayerAlpha_433D0E(5u, layerIndex[0], (uint8_t)(int)(alpha * 254.0f));
                    }
                    title_FadeCarouselEntries_44FDA3(1.0f - title_SavePageFade_64AAC4, 1, 0, 0, 0);
                    Layer_434254 = fonts_GetLayer_434254(5u, menuState->cursorIndex);
                    fonts_SetLayerAlpha_433D0E(5u, 8u, (uint8_t)(int)(85.0f * v155 * (Layer_434254->color.a / 255.0f)));
                    if (title_SavePageFade_64AAC4 < 0.5f && !title_RenameMenuBuilt_64AACC)
                    {
                        title_BuildSavePanelMenu_452CFD(menuState);
                        title_StepMenuPage_4521D2(menuState, deltaTime, v155, 0, 1);
                        title_RenameMenuBuilt_64AACC = 1;
                    }
                }
                if (title_SavePageFade_64AAC4 == 0.0f && (!v116 || v116 == 3))
                {
                    title_EraseFadeSkip2_64AAD4 = 0;
                    v116 = 0;
                    pageFamily = title_EraseFlowActive_64AAD0 != 0 ? 12 : 6;
                    title_EraseFlowActive_64AAD0 = 0;
                }
                goto LABEL_398;
            case 10:
                v150 = v150 - deltaTime * 3.0f;
                if (v150 < 0.0f)
                    v150 = 0.0f;
                title_FadeCarouselEntries_44FDA3(v150, 1, 0, 1, v135 == 0);
                if (v150 != 0.0f)
                    goto LABEL_398;
                if (!v140)
                {
                    menuState->pageSubFamily = 0;
                    goto LABEL_56;
                }
LABEL_77:
                if (!backdrop_IsActive_42895A())
                {
                    backdrop_Init_428856(layerPool_6493F0, &title_SceneContext_64A5A8, 16.0);
                    snd_PageSetVolumeLocked_594EE1(0, 0x190u, title_MusicVoice_64A47C, 1);
                    pageFamily = 3;
                }
                goto LABEL_113;
            case 11:
                v112 = (uint16_t)title_HandleEraseConfirm_455A08(0, (int16_t)pageFamily, deltaTime, menuState, v155, controllerIndex);
                if (v112 == 0xFFFF)
                    goto LABEL_23;
                pageFamily = v112;
                goto LABEL_398;
            case 12:
                if (title_ClearSlotState_64AAD8)
                {
                    if (title_ClearSlotState_64AAD8 == 1
                        && title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].loadedFlag
                        && title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].animScale == 1.0f)
                    {
                        pageFamily = 6;
                    }
                }
                else
                {
                    title_ClearSlotFade_64AAC8 = title_ClearSlotFade_64AAC8 + deltaTime * 2.0f;
                    if (title_ClearSlotFade_64AAC8 > 1.0f)
                        title_ClearSlotFade_64AAC8 = 1.0f;
                    Layer_434254 = backdrop_GetLayer_42839E(title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].backdrop);
                    Layer_434254->properties |= 1;
                    Layer_434254->color.a = (uint8_t)(int)((1.0f - title_ClearSlotFade_64AAC8) * 255.0f);
                    if (title_ClearSlotFade_64AAC8 == 1.0f)
                    {
                        title_LoadSavePanelInstant_44F472(title_SelectedSavePanel_64A9CC, EMPTY_5F3DA4);
                        title_ClearSlotState_64AAD8 = 1;
                    }
                }
                goto LABEL_398;
            case 13:
                v147 = v147 + deltaTime;
                if (v147 > 1.0f)
                    v147 = 1.0f;
                if (menuState->cursorIndex)
                {
                    input_ClearButtonsPressed_43E500(controllerIndex, 12583680);
                    td = (int16_t)pageFamily;
                    title_StepRing_454F92(
                        &title_SceneContext_64A5A8,
                        title_TL_6493E4,
                        controllerIndex,
                        math_SmoothStep_43D9C4(v147),
                        deltaTime,
                        0,   /* inputEnabled: push 0 at 0x44D911 */
                        td,
                        0);
                    title_TL_6493E4->highlightPhase = 0.0;
                }
                else
                {
                    tc = (int16_t)pageFamily;
                    v113 = (uint8_t)title_StepRing_454F92(
                                       &title_SceneContext_64A5A8,
                                       title_TL_6493E4,
                                       controllerIndex,
                                       math_SmoothStep_43D9C4(v147),
                                       deltaTime,
                                       1,
                                       tc,
                                       1);
                    if (title_TL_6493E4->angVelocity == 0.0f)
                    {
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x9000) != 0)
                        {
                            if ((unsigned int)v143 >= 8u)
                            {
                                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                            }
                            else
                            {
                                ((char *)menuState->entryLabels[0])[v143] = title_RingChars_5F2D00[v113];
                                v143 = v143 + 1;
                                snd_KeyOnPageLocked_58EE59(49, 80, 0x40u);
                                title_InstallMenuEntries_451EE6(menuState, 1, 0);
                            }
                        }
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x4000) != 0)
                        {
                            if (v143)
                            {
                                snd_KeyOnPageLocked_58EE59(124, 127, 0x40u);
                                v143 = v143 - 1;
                                ((char *)menuState->entryLabels[0])[v143] = 45;
                                title_InstallMenuEntries_451EE6(menuState, 1, 0);
                            }
                            else
                            {
                                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                            }
                        }
                    }
                    input_ClearButtonsPressed_43E500(controllerIndex, 12600064);
                }
                goto LABEL_23;
            case 14:
                v147 = v147 - deltaTime;
                if (v147 < 0.0f)
                    v147 = 0.0f;
                te = (int16_t)pageFamily;
                title_StepRing_454F92(
                    &title_SceneContext_64A5A8,
                    title_TL_6493E4,
                    controllerIndex,
                    math_SmoothStep_43D9C4(v147),
                    deltaTime,
                    0,   /* inputEnabled: push 0 at 0x44D976 */
                    te,
                    0);
                if (v147 != 0.0f)
                    goto LABEL_398;
                v117 = menuState->pageSubFamily;
                goto LABEL_63;
            case 15:
                title_HighScoreFadeTo_649C60 = title_HighScoreFadeCur_64A95C * deltaTime + title_HighScoreFadeTo_649C60;
                if (title_HighScoreFadeTo_649C60 > 1.0f)
                    title_HighScoreFadeTo_649C60 = 1.0f;
                if (title_HighScoreFadeTo_649C60 < 0.0f)
                    title_HighScoreFadeTo_649C60 = 0.0f;
                highScoreTable = loadsave_GetHighScoreTable_43B49D();
                title_RenderHighScoresScreen_455DEA(
                    highScoreTable,
                    hState,
                    controllerIndex,
                    deltaTime,
                    title_HighScoreFadeTo_649C60,
                    v155 == 1.0f);
                if (hState->stage != 2)
                    goto LABEL_398;
                if (v155 == 1.0f && (input_GetButtonsPressed_43E4BE(controllerIndex) & 0xD000) != 0)
                {
                    if (title_HighScoreFadeTo_649C60 == 1.0f)
                    {
                        title_HighScoreFadeCur_64A95C = -1.0;
                        snd_KeyOnPageLocked_58EE59(109, 100, 0x40u);
                    }
                    if (!menuState->cursorIndex)
                    {
                        if ((entryFlags & 2) != 0)
                        {
                            v142 = 1;
                            entryFlags &= ~2u;
                        }
                        v129 = 1;
                    }
                }
                if (title_HighScoreFadeTo_649C60 == 0.0f && title_HighScoreFadeCur_64A95C < 0.0f)
                {
                    if (v129)
                    {
                        v45 = backdrop_GetLayer_42839E(title_HiliteBackdrop_64A958);
                        layers_SetVisible_43A922(game_shadowPool_6493E0, v45, 0);
                        v117 = 10;
                    }
                    else
                    {
                        v44 = backdrop_GetLayer_42839E(title_HiliteBackdrop_64A958);
                        layers_SetVisible_43A922(game_shadowPool_6493E0, v44, 0);
                        v117 = menuState->pageSubFamily;
                    }
LABEL_63:
                    if (!title_SwapTrigger_649850)
                    {
                        v11 = v136;
                        v136 = (char)((v11 + (rand() & 3) + 1) % 7);
                    }
                    sprintf(backFileName, "back%d", v136 + 1);
                    if (!v117)
                        strcpy(backFileName, TITLE_5F3D30);
                    if ((entryFlags & 2) != 0)
                        strcpy(backFileName, BLACK_5F3D38);
                    if (!title_SwapTrigger_649850)
                        backdrop_Load_428A77(title_NextBackground_64AAC0, backFileName);
                    pageFamily = 1;
                    goto LABEL_113;
                }
                input_ClearButtonsPressed_43E500(controllerIndex, 3202048);
                if (title_HighScoreFadeCur_64A95C < 0.0f)
                    v155 = title_HighScoreFadeTo_649C60;
LABEL_23:
                v127 = v155;
                v155 = v155 + deltaTime;
                if (v155 > 1.0f)
                {
                    v104 = menuState->cursorIndex;
                    v155 = 1.0f;
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0xC00300) != 0
                        && menuState->entryActions[menuState->cursorIndex] == 5)
                    {
LABEL_80:
                        layerIndex[0] = (uint16_t)menuState->entryArgs[menuState->cursorIndex];
                        if (title_OptionTable_5F2AC0[layerIndex[0]].isGlobal == 1)
                            game_Options_704240 ^= 1u << title_OptionTable_5F2AC0[layerIndex[0]].bit;
                        else
                            loadsave_Flags_70423C[controllerIndex] ^= 1u << title_OptionTable_5F2AC0[layerIndex[0]].bit;
                        snd_KeyOnPageLocked_58EE59(106, 100, 0x40u);
                        title_RefreshOptionEntryLabels_452DB8(menuState, controllerIndex);
                        menuState->shadowOffset = 4.9899998f; /* 0x409FAE14 */
                        game_InitAudio_43BD11();
                        goto LABEL_113;
                    }
                    if ((TITLE_CURSOR_NEXT_MASK & input_GetButtonsPressed_43E4BE(controllerIndex)) != 0)
                    {
                        do
                        {
                            if (++menuState->cursorIndex == menuState->entryCount)
                                menuState->cursorIndex = 0;
                        } while ((title_OptionSubPageGate_649C64
                                  && menuState->entryActions[menuState->cursorIndex] == 5
                                  && title_OptionTable_5F2AC0[menuState->entryArgs[menuState->cursorIndex]].isGlobal
                                  && title_OptionTable_5F2AC0[menuState->entryArgs[menuState->cursorIndex]].bit == 4)
                                 || ((1 << menuState->cursorIndex) & menuState->visibilityMask) == 0
                                 || !menuState->entryActions[menuState->cursorIndex]
                                 || menuState->entryActions[menuState->cursorIndex] == 13);
                    }
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0xA00A00) != 0)
                    {
                        do
                        {
                            if (--menuState->cursorIndex == 255)
                                menuState->cursorIndex = menuState->entryCount - 1;
                        } while ((title_OptionSubPageGate_649C64
                                  && menuState->entryActions[menuState->cursorIndex] == 5
                                  && title_OptionTable_5F2AC0[menuState->entryArgs[menuState->cursorIndex]].isGlobal
                                  && title_OptionTable_5F2AC0[menuState->entryArgs[menuState->cursorIndex]].bit == 4)
                                 || ((1 << menuState->cursorIndex) & menuState->visibilityMask) == 0
                                 || !menuState->entryActions[menuState->cursorIndex]
                                 || menuState->entryActions[menuState->cursorIndex] == 13);
                    }
                    if (menuState->cursorIndex != v104)
                    {
                        snd_KeyOnPageLocked_58EE59(23, 127, 0x40u);
                        menuState->shadowOffset = 0.0f;
                        menuState->highlightPhase = 0.5;
                    }
                    if ((entryFlags & 8) != 0)
                        input_ClearButtonsPressed_43E500(controllerIndex, 0x4000);
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x4000) == 0
                        || menuState->pageSubFamily == menuState->pageFamily)
                    {
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x9000) == 0)
                            goto LABEL_113;
                        switch (menuState->entryActions[menuState->cursorIndex])
                        {
                            case 1u:
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                v117 = menuState->entryArgs[menuState->cursorIndex];
                                if (v117 == 8)
                                {
                                    title_BioDirection_64A470 = -1;
                                    title_CurrentPilot_649804 = 0;
                                }
                                goto LABEL_63;
                            case 2u:
                                goto LABEL_77;
                            case 3u:
                                if (title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].saveData)
                                {
                                    snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                                    loadsave_LoadProfile_43AEB8(title_SelectedSavePanel_64A9CC);
                                    v135 = 1;
LABEL_76:
                                    v150 = 1.0;
                                    v140 = 1;
                                    pageFamily = 10;
                                }
                                else
                                {
                                    snd_KeyOnPageLocked_58EE59(123, 60, 0x40u);
                                    v133 = 0;
                                    title_SavePageFade_64AAC4 = 1.0;
                                    v121 = 0;
                                    title_SetRingAnim_454F5B(title_TL_6493E4, 0.64999998f, -14.0f);
                                    v13 = text_GetString_48CD2A(171);
                                    title_StageMenuStatus_45286E(menuState, v13);
                                    title_FadeTimer_6497FC = 0.0;
                                    pageFamily = 7;
                                }
                                goto LABEL_113;
                            case 5u:
                                goto LABEL_80;
                            case 6u:
                            case 7u:
                            case 8u:
                                v137 = menuState->entryActions[menuState->cursorIndex];
                                goto LABEL_113;
                            case 9u:
                                if (title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].saveData)
                                {
                                    snd_KeyOnPageLocked_58EE59(106, 100, 0x40u);
                                    v14 = text_GetString_48CD2A(169);
                                    title_StageMenuStatus_45286E(menuState, v14);
                                    title_HandleEraseConfirm_455A08(1, (int16_t)pageFamily, deltaTime, menuState, v155, controllerIndex);
                                    pageFamily = 11;
                                }
                                else
                                {
                                    snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                                }
                                goto LABEL_113;
                            case 0xBu:
                                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                                loadsave_InitProfile_43AD75((char *)menuState->entryLabels[0], title_SelectedSavePanel_64A9CC);
                                v135 = 0;
                                goto LABEL_76;
                            case 0xCu:
                                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                                strcpy(title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].name, DASH3_5F3D40);
                                title_RenameMenuBuilt_64AACC = 0;
                                v116 = 1;
                                v146 = 0.0;
                                pageFamily = 9;
                                goto LABEL_113;
                            case 0xEu:
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                v145 = 0.0;
                                v154 = 0;
                                v119 = 0;
                                v122 = menuState->cursorIndex;
                                Layer_434254 = fonts_GetLayer_434254(5u, (uint16_t)v122);
                                color = Layer_434254->color;
                                pageFamily = 16;
                                goto LABEL_113;
                            case 0xFu:
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                v145 = 0.0;
                                v154 = 1;
                                v119 = 0;
                                v122 = menuState->cursorIndex;
                                Layer_434254 = fonts_GetLayer_434254(5u, (uint16_t)v122);
                                color = Layer_434254->color;
                                pageFamily = 16;
                                goto LABEL_113;
                            case 0x10u:
                                if (v154)
                                {
                                    if (v154 == 1)
                                    {
                                        game_ResetAudioDefaults_43BC1F();
                                        game_SaveSettings_43BAA8();
                                        game_InitAudio_43BD11();
                                    }
                                }
                                else
                                {
                                    v103 = game_Options_704240 & 0x80;
                                    game_ResetOptions_43BBBE();
                                    game_SaveSettings_43BAA8();
                                    if (v103)
                                    {
                                        v15 = game_Options_704240;
                                        v15 = (v15 & ~0xFF) | ((unsigned int)((game_Options_704240 & 0xFF) | 0x80) & 0xFF);
                                        game_Options_704240 = v15;
                                    }
                                    game_InitAudio_43BD11();
                                }
                                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                                v119 = 3;
                                goto LABEL_113;
                            case 0x11u:
                                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                                v119 = 3;
                                goto LABEL_113;
                            case 0x12u:
                                title_HandleCheatEntry_455D62(menuState->entryLabels[0]);
                                strcpy((char *)menuState->entryLabels[0], DASH8_5F3D44);
                                title_InstallMenuEntries_451EE6(menuState, 1, 0);
                                v143 = 0;
                                if ((game_CheatFlags_704248[0] & CHEATF_DEV_TEAM_PIC) != 0)
                                    goto LABEL_72;
                                if ((game_CheatFlags_704248[0] & CHEATF_UNK_21) == 0)
                                    goto LABEL_113;
                                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                                entryFlags |= 2u;
                                break;
                            case 0x13u:
                                snd_KeyOnPageLocked_58EE59(109, 100, 0x40u);
                                v147 = 1.0;
                                pageFamily = 14;
                                goto LABEL_113;
                            case 0x14u:
                                goto LABEL_113;
                            case 0x15u:
                                snd_KeyOnPageLocked_58EE59(106, 100, 0x40u);
                                v144 = 0;
                                v138 = 0;
                                pageFamily = 17;
                                goto LABEL_113;
                            case 0x16u:
                                snd_KeyOnPageLocked_58EE59(106, 100, 0x40u);
                                v144 = 1;
                                v138 = 0;
                                pageFamily = 17;
                                goto LABEL_113;
                            case 0x17u:
                                snd_KeyOnPageLocked_58EE59(106, 100, 0x40u);
                                v144 = 2;
                                v138 = 0;
                                pageFamily = 17;
                                goto LABEL_113;
                            case 0x18u:
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                text_Shutdown_48CE2C();
                                text_LanguageId_704226 = (uint8_t)menuState->entryArgs[menuState->cursorIndex];
                                text_Init_48CCF2((char *)FRONT_TXT_5F3D50);
                                if (text_LanguageId_704226 != TEXT_LANGUAGE_ENGLISH)
                                {
                                    game_Options_704240 &= ~0x10u;
                                }
                                goto LABEL_56;
                            case 0x19u:
                                snd_KeyOnPageLocked_58EE59(109, 100, 0x40u);
                                v117 = menuState->pageSubFamily;
                                game_SaveSettings_43BAA8();
                                goto LABEL_63;
                            case 0x1Au:
LABEL_72:
                                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                                entryFlags |= 2u;
                                v12 = game_Options_704240;
                                v12 = (v12 & ~0xFF00) | ((unsigned int)(((game_Options_704240 >> 8) & 0xFF) | 2) << 8);
                                game_Options_704240 = v12;
                                goto LABEL_63;
                            case 0x1Bu:
                                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                                loadsave_InitHighScoreDefaults_43B403();
                                v117 = menuState->pageSubFamily;
                                goto LABEL_63;
                            default:
                                /* _assert(FALSE_5F3D8C, TITLE_C_5F3D5C, 1561); */
                                break;
                        }
                    }
                    else
                    {
LABEL_54:
                        snd_KeyOnPageLocked_58EE59(109, 100, 0x40u);
                        game_SaveSettings_43BAA8();
                        if (menuState->pageFamily == 7)
                        {
                            v147 = 1.0;
                            pageFamily = 14;
                            goto LABEL_398;
                        }
LABEL_56:
                        v117 = menuState->pageSubFamily;
                    }
                    goto LABEL_63;
                }
LABEL_113:
                title_StepMenuPage_4521D2(menuState, deltaTime, v155, v155 != v127, 1);
LABEL_398:
                title_StepSavePanels_44F489(0, 0, deltaTime);
                title_AnimateRebelLogos_4505F2(&title_SceneContext_64A5A8, 1.0f);
                title_DrawNoControllerWarning_456EE0(0);
                title_StepMenuStatus_452895(menuState, deltaTime);
                Layer_434254 = backdrop_GetLayer_42839E(title_SavePanels_64A880[title_SelectedSavePanel_64A9CC].backdrop);
                if (layers_GetVisible_43A97D(game_shadowPool_6493E0, Layer_434254))
                {
                    t_4d = Layer_434254->color.a / 255.0f * title_CarouselFadeAlpha_649C68;
                    title_SetMedalCountsAlpha_45005A(t_4d);
                }
                for (layerIndex[0] = 0; layerIndex[0] < 3u; ++layerIndex[0])
                    backdrop_UpdateShadows_428FF4(
                        game_shadowPool_6493E0,
                        game_shadowPool_6493E0,
                        title_SavePanels_64A880[layerIndex[0]].backdrop,
                        -2.0);
                if (title_TallyScroller_64A960 && queue_Tick_43EA9E(title_TallyScroller_64A960, deltaTime) == 1)
                {
                    snd_PageSetVolumeLocked_594EE1(0x78u, 0x1F4u, title_MusicVoice_64A47C, 0);
                    title_TallyScroller_64A960 = 0;
                }
                if (pageFamily == 2)
                {
                    swapNode = &swap->secondary->node;
                    math_SetScaleMatrix_568670(&swap->secondary->node.localTransform, 0.26666901f, 0.13323332f, 1.0f);
                    math_TranslateMatrix_568580(&swapNode->localTransform, -0.00168f, -0.00081f, 2.4142101f);
                    swapNode->nextSibling = title_SceneContext_64A5A8.sceneRoot;
                    if (title_SceneContext_64A5A8.sceneRoot)
                        swapNode->nextSibling->prev_scene_node = (struct hal_scene_node **)swapNode;
                    swapNode->prev_scene_node = NULL;
                    title_SceneContext_64A5A8.sceneRoot = swapNode;
                }
                if ((entryFlags & 2) == 0 || v132 < 0.0f)
                {
                    Layer_434254 = backdrop_GetLayer_42839E(title_LogoBackdrop_6497F8);
                    Layer_434254->color.a = (uint8_t)(int)(v155 * 255.0f);
                    layers_SetVisible_43A922(game_shadowPool_6493E0, Layer_434254, menuState->pageFamily == 0);
                    title_LogoShadowLayer_649808.color.a = (uint8_t)(int)(v155 * 128.0f);
                    layers_SetVisible_43A922(game_shadowPool_6493E0, &title_LogoShadowLayer_649808, menuState->pageFamily == 0);
                    Layer_434254 = backdrop_GetLayer_42839E(title_HeadBackdrop_64A87C);
                    Layer_434254->color.a = (uint8_t)(int)(v155 * 255.0f);
                    layers_SetVisible_43A922(game_shadowPool_6493E0, Layer_434254, menuState->pageFamily == 0);
                    title_SetupBrandingHeader_44EBB1(menuState, v155);
                }
                if (pageFamily == 4)
                {
                    scale = scale + deltaTime;
                    if (scale > 1.0f)
                        scale = 1.0f;
                }
                else
                {
                    scale = scale - deltaTime;
                    if (scale < 0.0f)
                        scale = 0.0f;
                }
                if (t <= 0.5f)
                    v92 = t;
                else
                    v92 = 1.0f - t;
                alpha = v92;
                if (scale > 0.025f)
                {
                    title_BuildLogoSceneNodes_4503E5(&title_SceneContext_64A5A8.sceneRoot, scale, title_ScreenElapsed_64A978, t);
                    title_StepControlPresetScene_454746();
                }
                if (v161 != 1)
                {
                    title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(layerPool_6493F0);
                    title_SceneContext_64A5A8.overlayPass0 = layers_BuildRenderList_43AA6F(game_shadowPool_6493E0);
                    hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
                    if (title_LogoSceneRoot_64970C)
                    {
                        hal_FlushPass_56E330();
                        title_SceneContext_64A5A8.overlayPass1 = 0;
                        title_SceneContext_64A5A8.overlayPass0 = 0;
                        title_SceneContext_64A5A8.sceneRoot = (struct hal_scene_node *)&title_LogoSceneRoot_64970C->nextSibling;
                        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
                    }
                    hal_FlushPass_56E330();
                    title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(title_GlyphLayerPool_649708);
                    title_SceneContext_64A5A8.overlayPass0 = 0;
                    title_SceneContext_64A5A8.sceneRoot = 0;
                    hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
                    hal_EndCommandList_56E780();
                    hal_PresentFrame_56E7E0();
                    game_PollScreenshotKey_475037();
                    continue;
                }
                title_CleanupScreen_45032D(1);
                hal_WaitForIdle_56E7C0();
                backdrop_Shutdown_4289F1(layerPool_6493F0);
                snd_StopAll_592E45();
                while (!snd_PollMixer_593788())
                    ;
                snd_LecShareTick_593BAB();
                return;
            case 16:
                switch (v119)
                {
                    case 0:
                        v145 = v145 + deltaTime;
                        if (v145 > 1.0f)
                            v145 = 1.0f;
                        title_StepMenuPage_4521D2(menuState, deltaTime, 1.0f - v145, 1, 0);
                        rgb.r = (uint8_t)(int)(color.r * (1.0f - v145) + ui_PromptColor_5F29C4.r * v145);
                        rgb.g = (uint8_t)(int)(color.g * (1.0f - v145) + ui_PromptColor_5F29C4.g * v145);
                        rgb.b = (uint8_t)(int)(color.b * (1.0f - v145) + ui_PromptColor_5F29C4.b * v145);
                        rgb.a = (uint8_t)(int)(color.a * (1.0f - v145) + ui_PromptColor_5F29C4.a * v145);
                        fonts_SetLayerColor_433C82(5u, (uint16_t)v122, &rgb);
                        fonts_SetLayerAlpha_433D0E(5u, (uint16_t)v122, rgb.a);
                        fonts_SetLayerAlpha_433D0E(5u, 0xAu, 0x55u);
                        fonts_SetLayerAlpha_433D0E(5u, 9u, 0xFEu);
                        if (v145 == 1.0f)
                        {
                            menuState_1 = title_PushQuitConfirmDialog_452C01(menuState);
                            menuState->visibilityMask |= 1 << v122;
                            menuState->entryActions[v122] = 0;
                            v119 = 1;
                        }
                        break;
                    case 1:
                        v145 = v145 - deltaTime;
                        if (v145 < 0.0f)
                            v145 = 0.0f;
                        title_StepMenuPage_4521D2(menuState, deltaTime, 1.0f - v145, 1, 0);
                        fonts_SetLayerAlpha_433D0E(5u, (uint16_t)v122, 0xFEu);
                        fonts_SetLayerAlpha_433D0E(5u, 0xAu, 0x55u);
                        fonts_SetLayerAlpha_433D0E(5u, 9u, 0xFEu);
                        if (v145 == 0.0f)
                        {
                            v145 = 0.0;
                            v119 = 2;
                        }
                        break;
                    case 2:
                        goto LABEL_23;
                    case 3:
                        v145 = v145 + deltaTime;
                        if (v145 > 1.0f)
                            v145 = 1.0f;
                        title_StepMenuPage_4521D2(menuState, deltaTime, 1.0f - v145, 1, 0);
                        fonts_SetLayerAlpha_433D0E(5u, (uint16_t)v122, 0xFEu);
                        fonts_SetLayerAlpha_433D0E(5u, 0xAu, 0x55u);
                        fonts_SetLayerAlpha_433D0E(5u, 9u, 0xFEu);
                        if (v145 == 1.0f)
                        {
                            memcpy(menuState, menuState_1, 0xF8u);
                            title_InstallMenuEntries_451EE6(menuState, menuState->visibilityMask, 0);
                            title_RefreshOptionEntryLabels_452DB8(menuState, controllerIndex);
                            v145 = 0.0;
                            v119 = 4;
                        }
                        break;
                    case 4:
                        v145 = v145 + deltaTime;
                        if (v145 > 1.0f)
                            v145 = 1.0f;
                        title_StepMenuPage_4521D2(menuState, deltaTime, v145, 1, 0);
                        fonts_SetLayerAlpha_433D0E(5u, (uint16_t)v122, 0xFEu);
                        fonts_SetLayerAlpha_433D0E(5u, 0xAu, 0x55u);
                        fonts_SetLayerAlpha_433D0E(5u, 9u, 0xFEu);
                        if (v145 == 1.0f)
                        {
                            menuState->highlightPhase = 0.0;
                            pageFamily = 0;
                        }
                        break;
                    default:
                        goto LABEL_398;
                }
                goto LABEL_398;
            case 17:
                a3 = (menuState->pageYBase
                      + 36 * menuState->cursorIndex
                      - 36 * menuState->entryCount / 2
                      + menuState->entryPos[menuState->cursorIndex].y
                      + 7);
                switch (v138)
                {
                    case 0:
                        a2 = 0.0;
                        v126 = game_Volumes_704250[GAME_VOLUME_SFX];
                        v118 = game_Volumes_704250[GAME_VOLUME_SPEECH];
                        t_4b = (int16_t)(int)(a3 + 2.0f);
                        v50 = text_GetString_48CD2A(186);
                        fonts_SetupLayer_43432A(8u, v50, 1u, -405, t_4b);
                        t_4c = (int16_t)(int)(a3 + 2.0f);
                        v51 = text_GetString_48CD2A(187);
                        fonts_SetupLayer_43432A(8u, v51, 2u, -232, t_4c);
                        fonts_SetLayerColor_433C82(8u, 1u, &app_CopyrightColor_5F29BC);
                        fonts_SetLayerScale_434073(8u, 1u, 1.0);
                        fonts_SetLayerColor_433C82(8u, 2u, &app_CopyrightColor_5F29BC);
                        fonts_SetLayerScale_434073(8u, 2u, 1.0);
                        v138 = 1;
                        goto LABEL_372;
                    case 1:
LABEL_372:
                        a2 = deltaTime * 3.0f + a2;
                        if (a2 > 1.0f)
                            a2 = 1.0f;
                        title_UpdateSlider_456DDE(game_shadowPool_6493E0, a2, (float)a3, volumeBytes[v144]);
                        fonts_SetLayerAlpha_433D0E(5u, menuState->cursorIndex, (uint8_t)(int)((1.0f - a2 * 0.75f) * 254.0f));
                        fonts_SetLayerAlpha_433D0E(8u, 1u, (uint8_t)(int)(254.0f * a2));
                        fonts_SetLayerAlpha_433D0E(8u, 2u, (uint8_t)(int)(254.0f * a2));
                        if (a2 == 1.0f)
                            v138 = 2;
                        break;
                    case 2:
                        if (v126 != volumeBytes[1] && (input_GetMenuButtons_43E4D2(controllerIndex) & 0xC00300) == 0)
                        {
                            v56 = (char)rand();
                            snd_KeyOnPageLocked_58EE59((v56 & 1) != 0 ? 26 : 11, 127, 0x40u);
                            v126 = volumeBytes[1];
                        }
                        if (v118 != volumeBytes[2] && (input_GetMenuButtons_43E4D2(controllerIndex) & 0xC00300) == 0 && !title_TallyScroller_64A960)
                        {
                            title_MusicSampleCue_5F2B24[0] = (uint16_t)title_MusicSampleCues_5F2E10[rand() & 3];
                            title_TallyScroller_64A960 = queue_Create_43E9A0(title_MusicSampleCue_5F2B24, 0.69999999f, 127);
                            v118 = volumeBytes[2];
                        }
                        if ((input_GetMenuButtons_43E4D2(controllerIndex) & 0x800200) != 0 && volumeBytes[v144])
                        {
                            --volumeBytes[v144];
                            game_InitAudio_43BD11();
                        }
                        if ((input_GetMenuButtons_43E4D2(controllerIndex) & 0x400100) != 0 && volumeBytes[v144] < 0x80u)
                        {
                            ++volumeBytes[v144];
                            game_InitAudio_43BD11();
                        }
                        title_UpdateSlider_456DDE(game_shadowPool_6493E0, a2, (float)a3, volumeBytes[v144]);
                        title_OptionSubPageGate_649C64 = volumeBytes[2] == 0;
                        title_RefreshOptionEntryLabels_452DB8(menuState, controllerIndex);
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0xD000) != 0)
                        {
                            snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                            a2 = 0.0;
                            v138 = 3;
                        }
                        break;
                    case 3:
                        a2 = deltaTime * 3.0f + a2;
                        if (a2 > 1.0f)
                            a2 = 1.0f;
                        title_UpdateSlider_456DDE(game_shadowPool_6493E0, 1.0f - a2, (float)a3, volumeBytes[v144]);
                        fonts_SetLayerAlpha_433D0E(5u, menuState->cursorIndex, (uint8_t)(int)((1.0f - (1.0f - a2) * 0.75f) * 254.0f));
                        fonts_SetLayerAlpha_433D0E(8u, 1u, (uint8_t)(int)((1.0f - a2) * 254.0f));
                        fonts_SetLayerAlpha_433D0E(8u, 2u, (uint8_t)(int)((1.0f - a2) * 254.0f));
                        if (a2 == 1.0f)
                            pageFamily = 0;
                        break;
                    default:
                        break;
                }
                input_ClearButtonsPressed_43E500(controllerIndex, 53248);
                input_ClearButtonsPressed_43E500(controllerIndex, 12583680);
                input_ClearButtonsPressed_43E500(controllerIndex, 3148800);
                goto LABEL_23;
            default:
                goto LABEL_398;
        }
    }
}
