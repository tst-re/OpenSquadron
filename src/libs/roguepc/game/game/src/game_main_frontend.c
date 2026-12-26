/**
 * @file game_main_frontend.c
 * @brief Frontend screen state machine (game_RunFrontend_43C230), the level /
 *        craft select drivers, the debug text list menu, the hangar and
 *        diorama craft masks, the briefing-crawl index, the secondary-weapon
 *        resolution, the hardwired debug difficulty and the vsync-snapped
 *        frontend frame delta.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\frontend\main_frontend.c
 */

#include <stdint.h>
#include <stdio.h>            /* sprintf */
#include <stdlib.h>           /* rand */
#include <string.h>           /* memcpy */
#include <math.h>             /* fmod */

#include "game/frontend.h"
#include "game/game.h"        /* render_FrameCounter_704FE4, glide_sub_573D40, input_GetButtonsPressed_43E4BE */
#include "game/level_state.h" /* game_level_state + game_LevelState_704220 + aliases */
#include "game/state.h"       /* game_ConfigData / game_PauseState / game_CheatFlags / game_NextState */
#include "game/settings.h"
#include "game/game_mission_infra.h" /* game_GetLevelCraftMask_43D04A / game_GetHardwiredDifficulty_43D4F4 */
#include "game/menu.h"        /* FettMain_FruteLoop_4DC09A, game_MenuEntryState_704944 */
#include "game/init_app.h"
#include "title/title_splash.h" /* title_ShowIntroSplash_45B1F2 */
#include "title/title_menu.h"   /* title_RunMenuOrchestrator / RunBonusMenu / RunCreditsScreen / RunTallyScreen */
#include "selectLevel/selectLevel.h" /* selectLevel_Init / Tick / Shutdown */
#include "scroller/scroller.h"       /* scroller_BeginBriefing_43EC30 */
#include "selectCraft/selectCraft.h" /* selectCraft_Init / Tick / Shutdown */
#include "boot/app_state.h"   /* app_launch_config + app_ApplySettings_588070 */
#include "rogue/menu_screen.h" /* MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT and the menu views */
#include "hal/types.h"        /* struct hal_device_list (gfx device list) */
#include "hal/view.h"         /* hal_scene_view */
#include "hal/scene.h"        /* hal_BeginFrame_56A210 / hal_PresentFrame_56E7E0 */
#include "hal/command.h"      /* hal_BuildViewportCommands_56D110 / hal_EndCommandList_56E780 */
#include "hal/debug_font.h"   /* hal_DrawDebugString_56F5C0 */
#include "hal/surface.h"      /* hal_WaitForIdle_56E7C0 */
#include "hal/frame.h"        /* hal_GetFrameTiming_56A0F0 */
#include "input/device.h"     /* input_PollAll_586180 */
#include "snd/snd.h"          /* snd_StopAll_592E45 / snd_PollMixer_593788 */
#include "gsys/resource.h"    /* gsys_RegisterResource_586B90 / gsys_UnregisterResource_586D40 */
#include "gsys/log.h"         /* gsys_ReportFatalAssert */

/** Original _assert(msg, file, line): reports and returns, execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* app_settings_5F8898: the static launch-config (defined in the app exe, main.c). */
extern struct app_launch_config app_settings_5F8898;

/* game.lib siblings. */
extern int  game_DataResourceId_7051F0;                 /* DATA archive resource id */
extern unsigned char l3d_PrecacheModeFlag_7041E0;       /* frontend precache-mode flag (l3d_state.c, l3d.lib) */
extern struct hal_device_list *game_GfxDeviceList_704CD8; /* 0x704CD8 (game_state_block.c) */
extern int __cdecl addCraft_ValidateKoelschResource_4D9D92(int a1); /* game_frontend.c */

/* math.lib */
extern void __fastcall math_SetIdentity_568550(struct math_matrix4x3 *m);

/* Cross-lib callees resolved at the final exe link (their include dirs are
 * not on game.lib's include path). */
extern void __cdecl audio_Init_45D2B0(void);
extern void __cdecl audio_WaitAndFree_45D440(void);
extern void backdrop_CreateDefault_428840(void);
extern void text_Init_48CCF2(char *resourceName);
extern void text_Shutdown_48CE2C(void);
extern char *__cdecl text_GetString_48CD2A(int stringId);

/* ------------------------------------------------------------------ */
/*  Data (main_frontend.c .data / .rdata / .bss).                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-screen display/sound config (16 frontend screens).
 *
 * Original: game_ScreenConfigTable (0x5F0F40). Values transcribed from the
 * binary .data. Layout: xRes, yRes, viewportScaleX/Y, soundMaxChannels,
 * soundMaxMelodicVoices, soundMaxStreamingVoices, clearColor[3].
 */
/* clang-format off */
struct game_screen_config game_ScreenConfigTable_5F0F40[16] = {
    { MENU_SCREEN_WIDTH, MENU_SELECT_VIEW_HEIGHT, MENU_SELECT_BAR_HEIGHT, MENU_SELECT_BAR_HEIGHT,
      20u, 14u, 6u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SELECT_VIEW_HEIGHT, MENU_SELECT_BAR_HEIGHT, MENU_SELECT_BAR_HEIGHT,
      18u, 14u, 5u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 20u, 6u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 20u, 4u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 20u, 4u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 16u, 4u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 16u, 4u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCROLL_VIEW_HEIGHT, MENU_SCROLL_BAR_HEIGHT, MENU_SCROLL_BAR_HEIGHT,
      32u, 32u, 1u, { 0u, 34u, 86u } },
    { 320, 240,  0,  0, 20u, 16u, 4u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCROLL_VIEW_HEIGHT, MENU_SCROLL_BAR_HEIGHT, MENU_SCROLL_BAR_HEIGHT,
      32u, 32u, 1u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 17u, 16u, 1u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCROLL_VIEW_HEIGHT, MENU_SCROLL_BAR_HEIGHT, MENU_SCROLL_BAR_HEIGHT,
      17u, 16u, 1u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 20u, 4u, { 0u, 34u, 86u } },
    { MENU_SCREEN_WIDTH, MENU_SCREEN_HEIGHT, 0, 0, 20u, 20u, 4u, { 0u, 34u, 86u } },
    {   0,   0,  0,  0,  0u,  0u, 0u, {  0u,  0u,  0u } },
    {   0,   0,  0,  0,  0u,  0u, 0u, {  0u,  0u,  0u } },
};
/* clang-format on */

/** @brief Attract-demo level sequence, indexed by game_DemoIndex_704244.
 *  Original: game_DemoLevelTable (0x5F1020): missions 0, 5, 7, 10, 11, 17. */
static char game_DemoLevelTable_5F1020[8] = { 0, 5, 7, 10, 11, 17, 0, 0 };

/** @brief Scene view of the debug text list menu (320x240, half 160x120,
 *  fov 45, near 0.0390625, far 93.75; matrix set to identity on entry).
 *  Original: game_DebugMenuView (0x5F1028). */
struct hal_scene_view game_DebugMenuView_5F1028 = {
    NULL, NULL, NULL, NULL, 320, 240, 160, 120, 45.0f, 0.0390625f, 93.75f, { 0 }
};

/* Resource / text package names (0x5F1084 / 0x5F108C / 0x5F1094). "front_TXT"
 * is the archive entry name (gsys sanitises '.' to '_'). */
static char DATA_5F1084[]      = "data";
static char DATA2_5F108C[]     = "data2";
static char FRONT_TXT_5F1094[] = "front_TXT";
static const char CHOOSE_DIFFICULTY_5F10A0[]       = "CHOOSE DIFFICULTY:";
static const char CHOOSE_CONTROLLER_STYLE_5F10B4[] = "CHOOSE CONTROLLER STYLE:";
static const char CHOOSE_CUTSCENE_TYPE_5F10D0[]    = "CHOOSE CUTSCENE TYPE:";
static const char MAIN_FRONTEND_C_5F10E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\main_frontend.c";
static const char FALSE_5F1120[]   = "FALSE";
static const char ALPHA_5F1130[]   = "ALPHA";
static const char BETA_5F1140[]    = "BETA";
static const char GAMMA_5F1150[]   = "GAMMA";
static const char DELTA_5F1160[]   = "DELTA";
static const char INTRO_5F1170[]   = "INTRO";
static const char EXTRO_5F1180[]   = "EXTRO";
static const char SPECIAL_5F1190[] = "SPECIAL";
static const char ROGUE_SQUADRON_5F1198[] = "\nROGUE SQUADRON\n";
static const char COPYRIGHT_C_1998_5F11AC[] = "Copyright (C) 1998";
static const char LUCASARTS_ENTERTAINMENT_CO__LLC_5F11C0[] = "LucasArts Entertainment Co. LLC\n";
static const char S_5F11E4[] = " %s";
static const char NOTE_HARDWIRED_DIFFICULTY_FOR_S_IS_S_5F11E8[] =
    "\nNOTE: HARDWIRED DIFFICULTY FOR\n      %s\n      IS %s";

/** @brief Active frontend screen id (enum game_frontend_screen). Original: game_FrontendScreen (0x647CE4). */
uint16_t game_FrontendScreen_647CE4;

/** @brief Launch-config snapshot restored on frontend exit. Original: game_SettingsBackup (0x647C98). */
struct app_launch_config game_SettingsBackup_647C98;

/* game_MenuLaunchConfig_703580 (launch config swapped around the screen-2
 * menu frame loop): game_config.c, declared in game/config.h. */

/* ------------------------------------------------------------------ */
/*  Functions (address order).                                          */
/* ------------------------------------------------------------------ */

void game_RunFrontend_43C230(unsigned int ebxPassThrough, struct game_level_state *state,
                             uint8_t initialScreen, int entryMode)
{
    int     fruteLoopFlags;
    char    skipRestore;
    uint8_t crawlIndex;

    skipRestore = 0;
    game_FrontendScreen_647CE4 = initialScreen;
    l3d_PrecacheModeFlag_7041E0 = 1;
    memcpy(&game_SettingsBackup_647C98, &app_settings_5F8898, 0x4C);
    game_ResetFrontendInput_43E3D0();
    do {
        snd_StopAll_592E45();
        while (!(uint8_t)snd_PollMixer_593788())
            ;
        app_settings_5F8898.display.xResolution =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].xResolution;
        app_settings_5F8898.display.yResolution =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].yResolution;
        app_settings_5F8898.graphics.viewportScaleX =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].viewportScaleX;
        app_settings_5F8898.graphics.viewportScaleY =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].viewportScaleY;
        app_settings_5F8898.sound.maxChannels =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].soundMaxChannels;
        app_settings_5F8898.sound.maxMelodicVoices =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].soundMaxMelodicVoices;
        app_settings_5F8898.sound.maxStreamingVoices =
            game_ScreenConfigTable_5F0F40[game_FrontendScreen_647CE4].soundMaxStreamingVoices;
        if (game_ConfigData_7035E0.video[GAMECFG_VSYNC_ENABLED]
            && game_GfxDeviceList_704CD8->device_type[app_settings_5F8898.graphics.deviceIndex] == 1
            && (game_FrontendScreen_647CE4 == FES_LEVEL_SELECT
                || (game_FrontendScreen_647CE4 > FES_SWE_MENU
                    && game_FrontendScreen_647CE4 < FES_START_MISSION))) {
            app_settings_5F8898.graphics.flags &= 0xFE;   /* and al, 0FEh: clears graphics.flags bit 0 only */
        } else if (game_ConfigData_7035E0.video[GAMECFG_VSYNC_ENABLED]) {
            app_settings_5F8898.graphics.flags |= 1u;
        } else {
            app_settings_5F8898.graphics.flags &= ~1u;
        }
        app_ApplySettings_588070(&app_settings_5F8898.display, &app_settings_5F8898.graphics,
                                 &app_settings_5F8898.sound);
        game_SessionStartHook_488860(1);
        game_DataResourceId_7051F0 = gsys_RegisterResource_586B90(DATA_5F1084);
        gsys_RegisterResource_586B90(DATA2_5F108C);
        audio_Init_45D2B0();
        text_Init_48CCF2(FRONT_TXT_5F1094);
        game_FrontendSetup_43B482();
        backdrop_CreateDefault_428840();
        switch (game_FrontendScreen_647CE4) {
            case FES_CRAFT_SELECT:
                /* validate the Naboo (koelsch_HMT) material before the hangar */
                addCraft_KoelschResource_704258 = addCraft_ValidateKoelschResource_4D9D92(0);
                if (game_RunCraftSelect_43CAB5(state, 0, state->currentLevel))
                    goto LABEL_23;
                game_FrontendScreen_647CE4 = FES_LEVEL_SELECT;
                break;
            case FES_LEVEL_SELECT:
                FettMain_Initialize_4DBF00();
                if (game_RunLevelSelect_43C97E(state, 0)) {
                    if (state->currentLevel == GAME_LV_BEGGARS_CANYON) {
                        /* absolute store to game_LevelState_704220 + 1 (state is that
                         * global): Beggar's Canyon forces CRAFT_T16, no craft select */
                        game_PlayerCraftKind_704221 = 7;
LABEL_23:
                        crawlIndex = game_GetScrollerTextIndex_43D15C(state->currentLevel);
                        if (crawlIndex == 255)
                            game_FrontendScreen_647CE4 = FES_START_MISSION;
                        else
                            game_FrontendScreen_647CE4 = FES_BRIEFING;
                    } else {
                        game_FrontendScreen_647CE4 = FES_CRAFT_SELECT;
                    }
                } else {
                    game_FrontendScreen_647CE4 = FES_SWE_MENU;
                    game_PauseState_653004 = 2;
                }
                break;
            case FES_SWE_MENU:
                fruteLoopFlags = 0xA;   /* dword 10; its low byte is passed as both FruteLoop flag bytes */
                if (game_FirstBootPass_704960) {
                    game_PauseState_653004 = 1;
                    game_FirstBootPass_704960 = 0;
                }
                if (game_FrontendReentry_704962 == 1) {
                    game_FrontendScreen_647CE4 = FES_MENU_ENTRY6;
                } else {
                    game_CopyDisplaySettings_4DA1DB(&game_MenuLaunchConfig_703580, game_SettingsBackup_647C98);
                    /* u16 next-screen id returned by the SWE menu loop
                     * (mov word ptr [0x647CE4], ax at 0x43C486) */
                    game_FrontendScreen_647CE4 =
                        FettMain_FruteLoop_4DC09A(ebxPassThrough, (char)fruteLoopFlags, (char)fruteLoopFlags);
                    game_CopyDisplaySettings_4DA1DB(&game_SettingsBackup_647C98, game_MenuLaunchConfig_703580);
                    if ((game_Options_704240 & 0x20) != 0) {
                        /* attract demo: level from game_DemoLevelTable_5F1020, its base
                         * craft into +1, selectedDifficulty (+2) = 0 */
                        game_LevelState_704220.currentLevel =
                            (uint8_t)game_DemoLevelTable_5F1020[game_DemoIndex_704244];
                        game_PlayerCraftKind_704221 =
                            (uint8_t)game_LevelBaseCraft_5F8498[game_LevelState_704220.currentLevel];
                        game_SelectedDifficulty_704222 = 0;
                        game_FirstBootPass_704960 = 0;
                        game_FrontendScreen_647CE4 = FES_RETURN;
                    }
                }
                break;
            case FES_MENU_ORCHESTRATOR:
                title_RunMenuOrchestrator_44AEA0(0, (char)entryMode);
                game_PlayerHighScoreRank_704254[0] = 0;   /* clears the high-score highlight rank */
                if (entryMode == 11) {
                    game_FrontendScreen_647CE4 = FES_RETURN;
                } else if ((game_Options_704240 & 0x20) != 0) {
                    game_LevelState_704220.currentLevel =
                        (uint8_t)game_DemoLevelTable_5F1020[game_DemoIndex_704244];
                    game_PlayerCraftKind_704221 =
                        (uint8_t)game_LevelBaseCraft_5F8498[game_LevelState_704220.currentLevel];
                    game_SelectedDifficulty_704222 = 0;
                    game_FirstBootPass_704960 = 0;
                    game_FrontendScreen_647CE4 = FES_RETURN;
                } else if ((game_Options_704240 & 0x200) != 0) {
                    game_Options_704240 &= ~0x200u;   /* and ah, 0FDh: clears option bit 0x200 only */
                    game_FirstBootPass_704960 = 0;
                    game_FrontendScreen_647CE4 = FES_BONUS;
                } else if ((game_CheatFlags_704248[0] & CHEATF_UNK_21) != 0) {
                    game_FirstBootPass_704960 = 0;
                    game_FrontendScreen_647CE4 = FES_CREDITS;
                } else {
                    game_FirstBootPass_704960 = 0;
                    if ((game_CheatFlags_704248[0] & CHEATF_UNK_25) != 0) {
                        game_FrontendScreen_647CE4 = FES_RETURN;
                    } else {
                        game_FrontendReentry_704962 = 0;
                        game_FrontendReentryAux_704963 = 0;
                        game_FrontendScreen_647CE4 = FES_LEVEL_SELECT;
                    }
                }
                entryMode = 0;   /* dword store: entryMode is consumed once */
                break;
            case FES_TALLY:
                title_RunTallyScreen_457046(0, &mission_RunStats_7041D0, state->currentLevel, (uint8_t)entryMode);
                game_FrontendScreen_647CE4 = FES_RETURN;
                break;
            case FES_DEBUG_DIFFICULTY:
                state->selectedDifficulty =
                    (uint8_t)game_RunDebugMenu_43CB2D(3u, CHOOSE_DIFFICULTY_5F10A0);
                game_FrontendScreen_647CE4 = FES_DEBUG_CONTROLLER;
                break;
            case FES_DEBUG_CONTROLLER:
                state->controlPreset =
                    (uint8_t)game_RunDebugMenu_43CB2D(4u, CHOOSE_CONTROLLER_STYLE_5F10B4);
                game_FrontendScreen_647CE4 = FES_CRAFT_SELECT;
                break;
            case FES_BRIEFING:
                crawlIndex = game_GetScrollerTextIndex_43D15C(state->currentLevel);
                scroller_BeginBriefing_43EC30(0, crawlIndex);
                game_FrontendScreen_647CE4 = FES_START_MISSION;
                break;
            case FES_DEBUG_CUTSCENE:
                state->cutsceneType =
                    (uint8_t)game_RunDebugMenu_43CB2D(5u, CHOOSE_CUTSCENE_TYPE_5F10D0);
                game_FrontendScreen_647CE4 = FES_START_MISSION;
                break;
            case FES_CREDITS:
                title_RunCreditsScreen_459483(0);
                if (game_NextState_605464 == 9) {
                    game_FrontendScreen_647CE4 = FES_SWE_MENU;
                    game_PauseState_653004 = 2;
                } else {
                    game_FrontendScreen_647CE4 = FES_RETURN;
                }
                break;
            case FES_COPYRIGHT:
                title_ShowIntroSplash_45B1F2(0);
                game_FrontendScreen_647CE4 = FES_RETURN;
                skipRestore = 1;   /* splash path: FettMain_MenuShutdown_4DC052 is skipped on exit */
                break;
            case FES_BONUS:
                title_RunBonusMenu_45B880(0);
                game_CheatFlags_704248[0] &= ~0x20u;
                game_FrontendScreen_647CE4 = FES_MENU_ENTRY6;   /* the binary stores 3 first (0x43C807); dead store */
                if ((game_Options_704240 & 0x400) != 0)
                    game_FrontendScreen_647CE4 = FES_RETURN;
                break;
            case FES_MENU_ENTRY6:
                title_RunMenuOrchestrator_44AEA0(0, 6);
                game_PlayerHighScoreRank_704254[0] = 0;
                if (game_MenuEntryState_704944 == 3) {
                    game_FrontendReentry_704962 = 0;
                    FettMain_Initialize_4DBF00();
                }
                game_FrontendScreen_647CE4 = FES_SWE_MENU;
                game_PauseState_653004 = 2;
                break;
            case FES_MENU_ENTRY18:
                title_RunMenuOrchestrator_44AEA0(0, 18);
                game_FrontendScreen_647CE4 = FES_SWE_MENU;
                game_PauseState_653004 = 2;
                break;
            default:
                _assert(FALSE_5F1120, MAIN_FRONTEND_C_5F10E8, 606);   /* continues */
                break;
        }
        hal_WaitForIdle_56E7C0();
        audio_WaitAndFree_45D440();
        text_Shutdown_48CE2C();
        gsys_UnregisterResource_586D40(game_DataResourceId_7051F0);
        gsys_UnregisterResource_586D40(0xFFFFFFFF);
        game_FrontendCleanup_43B48E();
        game_SessionEndHook_48886A();
    } while (game_FrontendScreen_647CE4 != FES_START_MISSION && game_FrontendScreen_647CE4 != FES_RETURN);
    if (!skipRestore)
        FettMain_MenuShutdown_4DC052();
    /* +3 = secondary weapon for the chosen level/craft, pad 0 */
    state->secondaryWeaponSel =
        game_ResolveSecondaryWeapon_43D1BD(state->currentLevel, state->playerCraftKind, 0);
    memcpy(&app_settings_5F8898, &game_SettingsBackup_647C98, 0x4C);
    l3d_PrecacheModeFlag_7041E0 = 0;
}

char __cdecl game_RunLevelSelect_43C97E(struct game_level_state *state, char padId)
{
    uint8_t      initialLevel;
    int          tickResult;
    unsigned int maxLevel;

    maxLevel = (uint8_t)game_HighestLevelUnlocked_70495F;
    if ((uint8_t)game_HighestLevelUnlocked_70495F > 0xFu)
        maxLevel = GAME_LV_CALAMARI;
    if ((game_CheatFlags_704248[0] & CHEATF_BONUS_MISSION_A) != 0)
        maxLevel = GAME_LV_CALAMARI;
    if ((loadsave_Flags_70423C[0] & 0x200000) != 0
        || (game_CheatFlags_704248[0] & CHEATF_BONUS_MISSION_16) != 0)
        maxLevel = GAME_LV_BEGGARS_CANYON;
    if ((loadsave_Flags_70423C[0] & 0x400000) != 0
        || (game_CheatFlags_704248[0] & CHEATF_BONUS_MISSION_17) != 0)
        maxLevel = GAME_LV_DEATH_STAR;
    if ((loadsave_Flags_70423C[0] & 0x800000) != 0
        || (game_CheatFlags_704248[0] & CHEATF_BONUS_MISSION_18) != 0)
        maxLevel = GAME_LV_HOTH;
    if (state->currentLevel <= maxLevel)
        initialLevel = state->currentLevel;
    else
        initialLevel = (uint8_t)maxLevel;
    selectLevel_Init_447680(padId, 1 << initialLevel, (1 << (maxLevel + 1)) - 1);
    do {
        tickResult = selectLevel_Tick_447F9F();
        game_PollScreenshotKey_475037();
    } while (tickResult == 0xFFFFFF);
    selectLevel_Shutdown_44828A();
    if (tickResult == 0xFFFFFE)
        return 0;
    state->currentLevel = (uint8_t)tickResult;   /* low byte of the Tick result */
    state->selectedDifficulty = 0;
    return 1;
}

char __cdecl game_RunCraftSelect_43CAB5(struct game_level_state *state, char padId, int level)
{
    int enabledMask;
    int tickResult;

    enabledMask = game_GetEnabledCraftMask_43CEC8(level);
    selectCraft_Init_4413D5(padId, (char)game_LevelBaseCraft_5F8498[level], enabledMask, (unsigned char)level);
    do {
        tickResult = selectCraft_Tick_443070((char)level);
        game_PollScreenshotKey_475037();
    } while (tickResult == 0xFFFFFF);
    selectCraft_Shutdown_4435E3();
    if (tickResult == 0xFFFFFE)
        return 0;
    state->playerCraftKind = (uint8_t)tickResult;   /* byte store: low byte of the Tick result */
    return 1;
}

int __cdecl game_RunDebugMenu_43CB2D(uint8_t menuCategory, const char *titleText)
{
    char         *levelNameText;
    char         *craftNameText;
    char         *difficultyNameText;
    int           hardwiredDifficulty;
    char         *noteLevelName;
    char         *noteDifficultyName;
    int           nextSelection;
    unsigned int  prevSelection;
    char          noteText[128];
    const char   *controllerStyleNames[8];
    char          lineText[128];
    const char   *itemText[32] = { 0 };
    unsigned int  itemIndex;
    const char   *cutsceneTypeNames[3];
    int           selection;
    unsigned int  lastItem;

    controllerStyleNames[0] = ALPHA_5F1130;
    controllerStyleNames[1] = BETA_5F1140;
    controllerStyleNames[2] = GAMMA_5F1150;
    controllerStyleNames[3] = DELTA_5F1160;
    memset(&controllerStyleNames[4], 0, 16);
    cutsceneTypeNames[0] = INTRO_5F1170;
    cutsceneTypeNames[1] = EXTRO_5F1180;
    cutsceneTypeNames[2] = SPECIAL_5F1190;
    lastItem = 0;
    selection = 0;
    math_SetIdentity_568550(&game_DebugMenuView_5F1028.matrix);   /* view matrix at 0x5F1054 (+0x2C) */
    switch (menuCategory) {
        case 1u:
            lastItem = 18;
            for (itemIndex = 0; itemIndex <= lastItem; ++itemIndex) {
                levelNameText = text_GetString_48CD2A((int)itemIndex);
                itemText[itemIndex] = levelNameText;
            }
            break;
        case 2u:
            lastItem = 8;
            for (itemIndex = 0; itemIndex <= lastItem; ++itemIndex) {
                craftNameText = text_GetString_48CD2A((int)itemIndex + 24);
                itemText[itemIndex] = craftNameText;
            }
            break;
        case 3u:
            lastItem = 3;
            for (itemIndex = 0; itemIndex <= lastItem; ++itemIndex) {
                difficultyNameText = text_GetString_48CD2A((int)itemIndex + 20);
                itemText[itemIndex] = difficultyNameText;
            }
            selection = game_GetHardwiredDifficulty_43D4F4(game_LevelState_704220.currentLevel);
            break;
        case 4u:
            lastItem = 3;
            for (itemIndex = 0; itemIndex <= lastItem; ++itemIndex)
                itemText[itemIndex] = controllerStyleNames[itemIndex];
            break;
        case 5u:
            lastItem = 2;
            for (itemIndex = 0; itemIndex <= lastItem; ++itemIndex)
                itemText[itemIndex] = cutsceneTypeNames[itemIndex];
            break;
        default:
            break;
    }
    while (1) {
        rand();   /* result discarded */
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        hal_DrawDebugString_56F5C0(ROGUE_SQUADRON_5F1198);
        hal_DrawDebugString_56F5C0(COPYRIGHT_C_1998_5F11AC);
        hal_DrawDebugString_56F5C0(LUCASARTS_ENTERTAINMENT_CO__LLC_5F11C0);
        hal_DrawDebugString_56F5C0(titleText);
        for (itemIndex = 0; itemIndex <= lastItem; ++itemIndex) {
            sprintf(lineText, S_5F11E4, itemText[itemIndex]);
            if (itemIndex == (unsigned int)selection)
                lineText[0] = '>';   /* marks the selected entry */
            hal_DrawDebugString_56F5C0(lineText);
        }
        if (menuCategory == 3) {
            hardwiredDifficulty = game_GetHardwiredDifficulty_43D4F4(game_LevelState_704220.currentLevel);
            noteDifficultyName = text_GetString_48CD2A(hardwiredDifficulty + 20);
            noteLevelName = text_GetString_48CD2A(game_LevelState_704220.currentLevel);
            sprintf(noteText, NOTE_HARDWIRED_DIFFICULTY_FOR_S_IS_S_5F11E8, noteLevelName, noteDifficultyName);
            hal_DrawDebugString_56F5C0(noteText);
        }
        if ((input_GetButtonsPressed_43E4BE(0) & 0x200800) != 0) {
            if (selection)
                prevSelection = (unsigned int)selection - 1;
            else
                prevSelection = lastItem;
            selection = (int)prevSelection;
        }
        if ((input_GetButtonsPressed_43E4BE(0) & 0x100400) != 0) {
            if ((unsigned int)selection == lastItem)
                nextSelection = 0;
            else
                nextSelection = selection + 1;
            selection = nextSelection;
        }
        if ((input_GetButtonsPressed_43E4BE(0) & 0x5000) != 0)
            break;
        hal_BuildViewportCommands_56D110(&game_DebugMenuView_5F1028);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
    }
    hal_WaitForIdle_56E7C0();
    return selection;
}

int __cdecl game_GetEnabledCraftMask_43CEC8(int level)
{
    int mask;

    mask = 1 << game_LevelBaseCraft_5F8498[level];
    if ((uint8_t)game_HighestLevelUnlocked_70495F >= 5u
        && (unsigned int)level < (unsigned int)(uint8_t)game_HighestLevelUnlocked_70495F
        && (mask & 0xD) != 0)
        mask |= 4;   /* or al, 4 on the dword: mask | CRAFTSEL_AWING */
    if ((uint8_t)game_HighestLevelUnlocked_70495F >= 0xAu
        && (unsigned int)level < (unsigned int)(uint8_t)game_HighestLevelUnlocked_70495F
        && (mask & 0xD) != 0)
        mask |= 8;   /* CRAFTSEL_VWING */
    if ((uint8_t)game_HighestLevelUnlocked_70495F >= 0xFu
        && (unsigned int)level < (unsigned int)(uint8_t)game_HighestLevelUnlocked_70495F
        && (mask & 0xD) != 0)
        mask |= 1;   /* CRAFTSEL_XWING */
    if ((loadsave_Flags_70423C[0] & 0x100000) != 0)
        mask |= 0x7F;
    if ((game_CheatFlags_704248[0] & CHEATF_FALCON) != 0
        || (loadsave_Flags_70423C[0] & 0x40000) != 0)
        mask |= 0x20;
    if ((game_CheatFlags_704248[0] & CHEATF_TIE_INTERCEPTOR) != 0
        || (loadsave_Flags_70423C[0] & 0x80000) != 0)
        mask |= 0x40;
    if ((uint8_t)game_HighestLevelUnlocked_70495F > (unsigned int)level)
        mask |= 0x100;   /* or ah, 1 on the dword: mask | CRAFTSEL_NABOO */
    if (level == 10)
        mask &= 0xFFFFFFE7;
    if (level == 17)
        mask &= 0x101;
    if (level == 8)
        mask &= 3;
    if (level == 3 || level == 6 || level == 11 || level == 18)
        mask &= 0x10;
    if (level == 16)
        return (uint8_t)mask & 0x80;
    return mask;
}

int __cdecl game_GetLevelCraftMask_43D04A(int level)
{
    unsigned int mask = 1u << game_LevelBaseCraft_5F8498[level];

    if ((mask & 0xDu) != 0)
        mask |= 0xDu;
    if ((loadsave_Flags_70423C[0] & 0x100000u) != 0)
        mask |= 0x7Fu;   /* or al, 7Fh */
    if ((game_CheatFlags_704248[0] & CHEATF_FALCON) != 0 || (loadsave_Flags_70423C[0] & 0x40000u) != 0)
        mask |= 0x20u;   /* or al, 20h: CRAFTSEL_FALCON */
    if ((game_CheatFlags_704248[0] & CHEATF_TIE_INTERCEPTOR) != 0 || (loadsave_Flags_70423C[0] & 0x80000u) != 0)
        mask |= 0x40u;   /* or al, 40h: CRAFTSEL_TIE */
    if ((mask & 1u) != 0)
        mask |= 0x100u;  /* or dh, 1: CRAFTSEL_NABOO */
    if (level == 10)
        mask &= ~(0x08u | 0x10u);   /* clears V-wing and speeder */
    if (level == GAME_LV_DEATH_STAR)
        mask &= 0x101u;
    if (level == GAME_LV_KESSEL_RESCUE)
        mask &= 3u;
    if (level == GAME_LV_CORELLIA
        || level == GAME_LV_CONSTRUCTION_YARDS
        || level == GAME_LV_FEST
        || level == GAME_LV_HOTH)
        mask &= 0x10u;
    if (level == 16)
        return (int)(mask & 0x80u);
    return (int)mask;
}

uint8_t __cdecl game_GetScrollerTextIndex_43D15C(uint8_t level)
{
    uint8_t crawlIndex;

    switch (level) {
        case GAME_LV_MOS_EISLEY:
            crawlIndex = 0;
            break;
        case GAME_LV_JADE_MOON:
            crawlIndex = 1;
            break;
        case GAME_LV_TALORAAN:
            crawlIndex = 2;
            break;
        case GAME_LV_CALAMARI:
            crawlIndex = 3;
            break;
        default:
            crawlIndex = 0xFF;
            break;
    }
    return crawlIndex;
}

uint8_t __cdecl game_ResolveSecondaryWeapon_43D1BD(uint8_t levelId, uint8_t craftKind, uint8_t padId)
{
    uint8_t weapon;

    weapon = 0xFF;   /* SECWPN_NONE */
    switch (craftKind) {
        case 0:  weapon = 5;    break;   /* X-wing: SECWPN_TORP_HVY */
        case 1:  weapon = 4;    break;   /* Y-wing: SECWPN_BOMB */
        case 2:  weapon = 2;    break;   /* A-wing: SECWPN_MISSILE */
        case 3:  weapon = 7;    break;   /* V-wing: SECWPN_CLUSTER */
        case 4:  weapon = 6;    break;   /* snowspeeder: tow cable */
        case 5:  weapon = 8;    break;   /* Falcon: SECWPN_TORP_HVY_SEEK */
        case 6:  weapon = 0xFF; break;   /* TIE: none */
        case 7:  weapon = 0xFF; break;   /* T-16: none */
        case 8:  weapon = 8;    break;   /* Koelsch (Naboo): SECWPN_TORP_HVY_SEEK */
        default: break;
    }
    if (levelId == GAME_LV_KESSEL_RESCUE && craftKind == 0)
        weapon = 1;   /* SECWPN_ION_CANNON */
    if (weapon == 2 && (loadsave_Flags_70423C[padId] & 0x1000) != 0)
        weapon = 3;   /* SECWPN_MISSILE_SEEK */
    if (weapon == 5 && (loadsave_Flags_70423C[padId] & 0x4000) != 0)
        weapon = 8;   /* SECWPN_TORP_HVY_SEEK */
    if (weapon == 7 && (loadsave_Flags_70423C[padId] & 0x8000) != 0)
        return 9;
    return weapon;
}

int __cdecl game_GetHardwiredDifficulty_43D4F4(uint8_t level)
{
    (void)level;
    return 0;
}

float __cdecl game_CalcDeltaTime_43D4FB(void)
{
    double                  remainder;
    double                  snapped;
    float                   snappedF;
    float                   deltaTime;
    float                   remainderF;
    struct hal_frame_timing frameTiming;

    hal_GetFrameTiming_56A0F0(&frameTiming);
    deltaTime = frameTiming.renderTime;
    ++render_FrameCounter_704FE4;
    remainder = fmod((double)frameTiming.renderTime, (double)frameTiming.vsyncInterval);
    remainderF = (float)remainder;   /* fst: the > 0 test uses the unrounded double; only this copy is float */
    if (remainder > 0.0) {
        /* fdiv / fcomp; test ah,1: a NaN quotient takes the round-down branch */
        if ((double)remainderF / (double)frameTiming.vsyncInterval >= 0.5)
            snapped = (double)deltaTime + (double)frameTiming.vsyncInterval - (double)remainderF;
        else
            snapped = (double)deltaTime - (double)remainderF;
        snappedF = (float)snapped;   /* the single rounding to float (fstp) */
        deltaTime = snappedF;
    }
    if (!(deltaTime > 0.0f))
        deltaTime = 0.016666668f;    /* 0x3C888889; test ah,41h / jz: also taken for NaN */
    if (deltaTime > 0.16666667f)
        deltaTime = 0.16666667f;     /* 0x3E2AAAAB */
    return deltaTime;
}
