/**
 * @file title_mainmenu.c
 * @brief Top-level title-screen main-menu loop -- the per-frame craft
 *        carousel + 3D logo + menu-page state machine.
 *
 * Faithful 1:1 port of title_RunBonusMenu_45B880 from the binary's title
 * module. Drives the front-end title screen: one-shot subsystem / audio
 * pipeline bring-up, music-backdrop load (team / music room), the menu
 * page state (page id 0xB), the decorative fly-by craft animation, and
 * the per-frame fade-in / page-transition / music-room state machine,
 * running ~60 FPS until the chosen menu action exits the loop.
 *
 * Control flow, struct field order, magic constants, and the goto label
 * structure match the binary verbatim (NO helper extraction). The
 * CRT helpers helpers map to the standard C library (ftol = truncating
 * cast, sin = <math.h>, strcpy/memset = libc, rand = <stdlib.h>),
 * exactly as title_menu.c (C1) + title_orchestrator.c (C2).
 *
 * Out-of-scope callees -- the one-shot subsystem / audio bring-up
 * (title_InitSubsystem_45C823, title_PrimeAudioPipeline_45C786), the
 * fly-by-craft allocation + per-frame 3D animation (title_AllocCraft_45C9B9,
 * title_CraftAnimation_45CA82), the debug hooks, and the music-room
 * audio re-arm primitives -- are real-named stubs (title_stubs.c)
 * carrying a /* STUB: <later slice> *\/ note. This slice does not bring
 * up the 3D craft carousel, the logo mesh, or the music-room audio.
 *
 * Original source file: title.c (binary), title_RunBonusMenu_45B880.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "layers/layers.h"
#include "math/misc.h"
#include "hal/view.h"
#include "hal/command.h"
#include "hal/backend.h"
#include "hal/scene.h"      /* hal_PresentFrame_56E7E0 */
#include "hal/surface.h"
#include "game/game.h"      /* game_shadowPool_6493E0, title_ScreenElapsed_64A978, game_CalcDeltaTime, game_PollFrontendInput */
#include "game/state.h"     /* game_CheatFlags_704248 */
#include "input/device.h"   /* input_PollAll_586180 */
#include "snd/snd.h"        /* snd_StopAll_592E45, snd_PollMixer_593788 */
#include "snd/snd_songpage.h" /* snd_StartSongPageLocked_597258, snd_PageSetVolumeLocked_594EE1 */
#include "snd/snd_registry.h" /* snd_UninitInstrument_596F38 */
#include "gsys/thread.h"    /* gsys_GetMsg_588D30 */

/* The main-menu loop drives game.lib's front-end layer pool + the
 * resource-thread worker index. Declared in game.h (or provisionally
 * here when the owning lib is unported), matching title_orchestrator.c. */
extern struct layers_pool *layerPool_6493F0;
extern int game_ThreadIndex_704FF0;

/* CHEATF_DEV_TEAM_PIC / CHEATF_CONCERT_HALL / CHEATF_AT_THE_MOVIES come
 * from enum game_cheat_mask (game/cheats.h, pulled in via game/state.h). */

/* Cursor-advance "next" button mask. The binary spells this as
 * (&loc_500500 & buttons): loc_500500's address is the literal mask
 * value 0x500500 used by the forward-cursor test. */
#define TITLE_CURSOR_NEXT_MASK 0x500500

/* String literals from .rdata (decoded by value -- ASCII only). The
 * JPEG-loader name args are non-const in the binary's signature, so
 * keep TEAM / MUSIC writable to match the char* parameter. */
static char       TEAM_5F4C30[]     = "team";
static char       MUSIC_5F4C38[]    = "music";
static const char MEDAL_SH_5F4C40[] = "medal_sh";

void title_RunBonusMenu_45B880(uint8_t controllerIndex)
{
    struct backdrop *v1;
    struct layer *Layer_42839E;
    struct layer *v3;
    struct backdrop *v4;
    void *SongData_45D6C0;
    double v6;
    uint8_t v7;
    uint8_t v8;
    uint8_t v9;
    double v10;
    double v11;
    int v12;
    double v13;
    double v14;
    void *v15;
    void *v16;
    double v17;
    double v18;
    double v19;
    double v20;
    float Xb;
    char v24;
    uint8_t v25;
    char v26;
    uint8_t v27;
    char v28;
    uint8_t v29;
    double v30;
    double v31;
    double v32;
    char v33;
    int16_t v34;
    int16_t v35;
    int16_t v36;
    struct hal_color_rgba rgb;
    int v38;
    struct layer *v39;
    unsigned int i;
    struct hal_scene_node **sceneRoot;
    float deltaTime;
    int pageSubFamily;
    float v45;
    int v46;
    float t;
    float v48;
    struct title_flyby *mb;
    int v50;
    uint16_t pageId[2];
    int v52;
    int v53;
    int v54;
    uint16_t program[2];
    float v56;
    float v57;
    int v58;
    int v59;
    struct title_menu_state *page;

    *program = 0;
    *pageId = 0;
    v48 = 0.0;
    title_MusicSelected_649858 = 0;
    title_MusicCursor_649854 = 0;
    title_InitSubsystem_45C823();
    title_PrimeAudioPipeline_45C786();
    if ((game_CheatFlags_704248[0] & CHEATF_DEV_TEAM_PIC) != 0)
        v1 = backdrop_LoadFromJPEG_427070(TEAM_5F4C30, 2, 64, 30, 0, game_ThreadIndex_704FF0);
    else
        v1 = backdrop_LoadFromJPEG_427070(MUSIC_5F4C38, 2, 64, 30, 0, game_ThreadIndex_704FF0);
    title_Background_64A474 = v1;
    Layer_42839E = backdrop_GetLayer_42839E(v1);
    layers_Insert_43A665(layerPool_6493F0, Layer_42839E, 0xAu);
    v3 = backdrop_GetLayer_42839E(title_Background_64A474);
    layers_SetVisible_43A922(layerPool_6493F0, v3, 1);
    backdrop_SetPosition_4283A9(title_Background_64A474, -320, -150);
    v4 = backdrop_CreateFromNative_427CBC(MEDAL_SH_5F4C40, 64, 64, 1);
    title_IrisLayer_6493F4 = backdrop_GetLayer_42839E(v4);
    title_IrisLayer_6493F4->properties |= 0x2400003u;
    title_IrisLayer_6493F4->color.r = 0;
    title_IrisLayer_6493F4->color.g = 0;
    title_IrisLayer_6493F4->color.b = 0;
    title_IrisLayer_6493F4->color.a = (uint8_t)-1;
    layers_Insert_43A665(game_shadowPool_6493E0, title_IrisLayer_6493F4, 0xFu);
    page = title_LoadMenuPage_45085A(0xBu, controllerIndex, 0);
    mb = title_AllocCraft_45C9B9();
    SongData_45D6C0 = audio_GetSongData_45D6C0(59);
    title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(0x1Du, 0x3Bu, SongData_45D6C0, 0);
    title_DebugHookEnter_45D066();
    v50 = -1;
    v58 = 0;
    v57 = 0.0;
    title_ScreenElapsed_64A978 = 0.0;
    t = 1.0;
    v45 = 1.0;
    v53 = 0;
    v54 = 0; /* LOBYTE(v54) = 0 */
    v59 = 0; /* LOBYTE(v59) = 0 */
    pageSubFamily = 0;
    v52 = 0; /* LOBYTE(v52) = 0 */
    v56 = 0.0;
    v46 = 0;
    while (1)
    {
        deltaTime = (float)game_CalcDeltaTime_43D4FB();
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        title_ScreenElapsed_64A978 = title_ScreenElapsed_64A978 + deltaTime;
        if (!v52)
        {
            v6 = deltaTime * 3.0 + v56;
            v56 = (float)v6;
            if (v6 > 1.0)
                v56 = 1.0;
            v39 = backdrop_GetLayer_42839E(title_Background_64A474);
            v39->properties |= 2u;
            v7 = (uint8_t)(int)(v56 * 255.0f);
            v39->color.r = v7;
            v8 = (uint8_t)(int)(v56 * 255.0f);
            v39->color.g = v8;
            v9 = (uint8_t)(int)(v56 * 255.0f);
            v39->color.b = v9;
            v39->color.a = (uint8_t)-1;
            if (v56 == 1.0f)
                v52 = 1; /* LOBYTE(v52) = 1 */
        }
        title_SceneContext_64A5A8.sceneRoot = 0;
        switch (v46)
        {
            case 0:
                v10 = t - deltaTime / 2.0f;
                t = (float)v10;
                if (v10 < 0.0)
                {
                    t = 0.0;
                    v46 = 1;
                }
                break;
            case 1:
                if ((game_CheatFlags_704248[0] & CHEATF_DEV_TEAM_PIC) != 0)
                {
                    if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0xD000) != 0)
                    {
                        snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                        v46 = 3;
                    }
                }
                else
                {
                    v48 = v57;
                    v11 = v57 + deltaTime;
                    v57 = (float)v11;
                    if (v11 > 1.0)
                    {
                        v38 = page->cursorIndex; /* LOBYTE(v38) */
                        v57 = 1.0;
                        if ((TITLE_CURSOR_NEXT_MASK & input_GetButtonsPressed_43E4BE(controllerIndex)) != 0)
                        {
                            do
                            {
                                if (++page->cursorIndex == page->entryCount)
                                    page->cursorIndex = 0;
                            } while (((1 << page->cursorIndex) & page->visibilityMask) == 0
                                     || !page->entryActions[page->cursorIndex]
                                     || page->entryActions[page->cursorIndex] == 13);
                        }
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0xA00A00) != 0)
                        {
                            do
                            {
                                if (--page->cursorIndex == 255)
                                    page->cursorIndex = page->entryCount - 1;
                            } while (((1 << page->cursorIndex) & page->visibilityMask) == 0
                                     || !page->entryActions[page->cursorIndex]
                                     || page->entryActions[page->cursorIndex] == 13);
                        }
                        if (page->cursorIndex != (uint8_t)v38)
                        {
                            snd_KeyOnPageLocked_58EE59(23, 63, 0x40u);
                            page->shadowOffset = 0.0f;
                            page->highlightPhase = 0.5;
                        }
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x4000) != 0)
                        {
                            if (page->pageFamily == 11)
                            {
LABEL_50:
                                snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                snd_PageSetVolumeLocked_594EE1(0, 0x3E8u, title_MusicVoice_64A47C, 1);
                                v46 = 3;
                                break;
                            }
                            snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                            pageSubFamily = page->pageSubFamily;
                            v46 = 2;
                        }
                        if ((input_GetButtonsPressed_43E4BE(controllerIndex) & 0x9000) != 0)
                        {
                            switch (page->entryActions[page->cursorIndex])
                            {
                                case 1u:
                                    pageSubFamily = page->entryArgs[page->cursorIndex];
                                    if ((pageSubFamily != 12 || (game_CheatFlags_704248[0] & CHEATF_CONCERT_HALL) != 0)
                                        && (pageSubFamily != 13 || (game_CheatFlags_704248[0] & CHEATF_AT_THE_MOVIES) != 0))
                                    {
                                        if (pageSubFamily == 13)
                                        {
                                            snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                            v12 = game_Options_704240;
                                            v12 = (v12 & ~0xFF00) | ((unsigned int)(((game_Options_704240 >> 8) & 0xFF) | 4) << 8);
                                            game_Options_704240 = v12;
                                            v46 = 3;
                                        }
                                        else
                                        {
                                            snd_KeyOnPageLocked_58EE59(24, 110, 0x40u);
                                            v46 = 2;
                                        }
                                    }
                                    else
                                    {
                                        snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
                                    }
                                    goto LABEL_70;
                                case 2u:
                                    snd_KeyOnPageLocked_58EE59(68, 110, 0x40u);
                                    snd_PageSetVolumeLocked_594EE1(0, 0x6D6u, title_MusicVoice_64A47C, 1);
                                    glide_sub_573D40();
                                    v46 = 3;
                                    goto LABEL_70;
                                case 0x19u:
                                    goto LABEL_50;
                                case 0x1Cu:
                                    snd_KeyOnPageLocked_58EE59(109, 55, 0x40u);
                                    if (title_MusicCursor_649854)
                                    {
                                        --title_MusicCursor_649854;
                                    }
                                    else
                                    {
                                        do
                                            ++title_MusicCursor_649854;
                                        while (*title_MusicTracks_5F2F28[(uint8_t)title_MusicCursor_649854].name);
                                        --title_MusicCursor_649854;
                                    }
                                    goto LABEL_59;
                                case 0x1Du:
                                    snd_KeyOnPageLocked_58EE59(109, 55, 0x40u);
                                    if (!*title_MusicTracks_5F2F28[(uint8_t)++title_MusicCursor_649854].name)
                                        title_MusicCursor_649854 = 0;
LABEL_59:
                                    strcpy((char *)page->entryLabels[1], title_MusicTracks_5F2F28[(uint8_t)title_MusicCursor_649854].name);
                                    title_InstallMenuEntries_451EE6(page, 2, 0);
                                    break;
                                case 0x1Eu:
                                    snd_KeyOnPageLocked_58EE59(109, 55, 0x40u);
                                    if (!v58)
                                    {
                                        v50 = (uint8_t)title_MusicCursor_649854;
                                        title_MusicSelected_649858 = title_MusicCursor_649854;
                                    }
                                    break;
                                default:
                                    /* _assert(FALSE_5F4C7C, TITLE_C_5F4C4C, 7226); */
                                    break;
                            }
                        }
                    }
                }
                break;
            case 2:
                v13 = v57 - deltaTime;
                v57 = (float)v13;
                if (v13 < 0.0)
                {
                    v57 = 0.0;
                    title_LoadMenuPage_45085A((uint8_t)pageSubFamily, controllerIndex, 0);
                    v46 = 1;
                }
                break;
            case 3:
                v14 = deltaTime / 2.0f + t;
                t = (float)v14;
                if (v14 > 1.0)
                {
                    t = 1.0;
                    v59 = 1; /* LOBYTE(v59) = 1 */
                }
                break;
            default:
                break;
        }
LABEL_70:
        if (v58)
        {
            if (v58 == 1)
            {
                if (gsys_GetMsg_588D30(game_ThreadIndex_704FF0))
                {
                    v16 = audio_GetSongData_45D6C0(*pageId);
                    /* The options pointer is the high dword of the
                     * zero-extended song id: always NULL. */
                    title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(program[0], pageId[0], v16, NULL);
                    snd_PageSetVolumeLocked_594EE1(0x78u, 0xAu, title_MusicVoice_64A47C, 0);
                    v50 = -1;
                    v58 = 0;
                }
            }
            else if (v58 == 2 && !snd_IsPageHandleValid_59471A(title_MusicVoice_64A47C))
            {
                snd_SongPageStopLocked_594A6A(title_MusicVoice_64A47C);
                *program = (uint16_t)-1;
                *pageId = (uint16_t)title_MusicTracks_5F2F28[v50].songId;
                for (i = 0; i < 0x5E; ++i)
                {
                    if (title_SongPrograms_5F3118[i][0] == *pageId)
                    {
                        *program = title_SongPrograms_5F3118[i][1];
                        break;
                    }
                }
                if (*program == (uint16_t)-1)
                    /* _assert(GROUP_NEQ_MIN1L_5F4CB4, TITLE_C_5F4C84, 7288); */
                    ;
                audio_FreeSongs_45D624(-1);
                snd_UninitInstrument_596F38();
                audio_SetInstrument_45D488(program[0]);
                audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, *pageId);
                v15 = audio_GetSongData_45D6C0(*pageId);
                title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(program[0], pageId[0], v15, NULL);
                snd_PageSetVolumeLocked_594EE1(0x78u, 0xAu, title_MusicVoice_64A47C, 0);
                v50 = -1;
                v58 = 0;
            }
        }
        else if (v50 != -1)
        {
            snd_PageSetVolumeLocked_594EE1(0, 0x7D0u, title_MusicVoice_64A47C, 1);
            v58 = 2;
        }
        v33 = v57 != v48;
        if ((game_CheatFlags_704248[0] & CHEATF_DEV_TEAM_PIC) != 0)
            title_StepMenuPage_4521D2(page, deltaTime, 0.0, v33, 1);
        else
            title_StepMenuPage_4521D2(page, deltaTime, v57, v33, 1);
        if (page->pageFamily == 12 && page->cursorIndex != 1 && title_MusicSelected_649858 == title_MusicCursor_649854)
        {
            v32 = app_CopyrightColor_5F29BC.r - 10.0;
            v17 = sin(page->highlightPhase * (double)3.1415927f + (double)3.1415927f);
            v35 = (int16_t)(int)(v17 * 10.0 + v32 - 10.0);
            v31 = app_CopyrightColor_5F29BC.g - 10.0;
            v18 = sin(page->highlightPhase * (double)3.1415927f + (double)3.1415927f);
            v34 = (int16_t)(int)(v18 * 10.0 + v31 - 10.0);
            v30 = app_CopyrightColor_5F29BC.b - 10.0;
            v19 = sin(page->highlightPhase * (double)3.1415927f + (double)3.1415927f);
            v36 = (int16_t)(int)(v19 * 25.0 + v30 - 25.0);
            if (v35 >= 0)
            {
                if (v35 <= 255)
                    v28 = (char)v35;
                else
                    v28 = (char)-1;
                v29 = v28;
            }
            else
            {
                v29 = 0;
            }
            if (v34 >= 0)
            {
                if (v34 <= 255)
                    v26 = (char)v34;
                else
                    v26 = (char)-1;
                v27 = v26;
            }
            else
            {
                v27 = 0;
            }
            if (v36 >= 0)
            {
                if (v36 <= 255)
                    v24 = (char)v36;
                else
                    v24 = (char)-1;
                v25 = v24;
            }
            else
            {
                v25 = 0;
            }
            rgb.r = v29;
            rgb.g = v27;
            rgb.b = v25;
            fonts_SetLayerColor_433C82(5u, 1u, &rgb);
        }
        if (t > 0.050000001f)
        {
            title_IrisLayer_6493F4->xScale = (float)(math_SmoothStep_43D9C4(t) * 5.0);
            title_IrisLayer_6493F4->yScale = (float)(math_SmoothStep_43D9C4(t) * 5.0);
            title_IrisLayer_6493F4->left = -128.0f * title_IrisLayer_6493F4->xScale;
            title_IrisLayer_6493F4->top = -128.0f * title_IrisLayer_6493F4->yScale;
        }
        layers_SetVisible_43A922(game_shadowPool_6493E0, title_IrisLayer_6493F4, t > 0.050000001f);
        if (!v54 && !snd_IsPageHandleValid_59471A(title_MusicVoice_64A47C))
        {
            v20 = v45 - deltaTime;
            v45 = (float)v20;
            if (v20 < 0.0)
            {
                v50 = 0;
                if ((game_CheatFlags_704248[0] & CHEATF_DEV_TEAM_PIC) != 0)
                    v50 = 18;
                v54 = 1; /* LOBYTE(v54) = 1 */
            }
        }
        if ((game_CheatFlags_704248[0] & CHEATF_DEV_TEAM_PIC) == 0)
        {
            Xb = 1.0f - t;
            title_CraftAnimation_45CA82(&title_SceneContext_64A5A8.sceneRoot, mb, Xb, deltaTime);
            title_FlybyNode_64A830.nextSibling = title_SceneContext_64A5A8.sceneRoot;
            if (title_SceneContext_64A5A8.sceneRoot)
                title_FlybyNode_64A830.nextSibling->prev_scene_node = &title_FlybyNode_64A830.nextSibling;
            title_FlybyNode_64A830.prev_scene_node = 0;
            title_SceneContext_64A5A8.sceneRoot = &title_FlybyNode_64A830;
        }
        if (v59 == 1)
            break;
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        sceneRoot = (struct hal_scene_node **)title_SceneContext_64A5A8.sceneRoot;
        title_SceneContext_64A5A8.sceneRoot = 0;
        title_SceneContext_64A5A8.overlayPass0 = layers_BuildRenderList_43AA6F(layerPool_6493F0);
        title_SceneContext_64A5A8.overlayPass1 = 0;
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_FlushPass_56E330();
        title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(game_shadowPool_6493E0);
        title_SceneContext_64A5A8.overlayPass0 = 0;
        title_SceneContext_64A5A8.sceneRoot = (struct hal_scene_node *)sceneRoot;
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
    }
    snd_StopAll_592E45();
    while (!snd_PollMixer_593788())
        ;
    hal_WaitForIdle_56E7C0();
    title_CleanupScreen_45032D(1);
    title_DebugHookLeave_45D06B();
}
