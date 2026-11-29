/**
 * @file game_main.c
 * @brief Game-thread entry and top-level game loop, plus the per-level
 *        environment table and its getters.
 *
 * game_ThreadProc_46CC00 registers the input devices, seeds fonts and the
 * CRT RNG, initialises the display and the quality settings and enters
 * FettMain_Initialize_4DBF00, whose chain ends in game_MainLoop_46CC75: the
 * non-returning frontend / cutscene / mission loop. The getters read the
 * per-level environment table game_LevelEnvTable_5F8EA8 for the world, sky
 * and gameLoop modules.
 *
 * Original source file: main.c (D:\Scoundrel\Code\RoguePC\src\main\main.c).
 */

#include <stdint.h>
#include <stdlib.h>     /* srand */
#include <string.h>

#include <windows.h>    /* LPVOID */

#include "boot/app_state.h"     /* app_CmdLineConfig_5F8870 */
#include "boot/log.h"           /* app_LogPrintf_587A50 */
#include "gsys/log.h"           /* gsys_ReportFatalAssert */
#include "gsys/resource.h"      /* gsys_RegisterResource_586B90 */
#include "hal/types.h"          /* struct hal_color_rgba */
#include "fonts/fonts.h"
#include "game/game.h"          /* game_DataResourceId_7051F0, game_ThreadProc_46CC00 */
#include "game/settings.h"      /* game_InitDisplay_43AC40, game_PlayerCount_703968 */
#include "game/config.h"        /* game_ResetToDefaults_4DA5BB, game_SetConfig_4DCF42 */
#include "game/init_app.h"      /* game_MainLoop_46CC75 */
#include "game/menu.h"          /* FettMain_Initialize_4DBF00, game_MenuEntryState_704944 */
#include "game/state.h"
#include "game/level_state.h"   /* game_LevelState_704220, game_LevelBaseCraft_5F8498 */
#include "game/level_env.h"     /* struct game_level_env, game_LevelEnvTable_5F8EA8 */
#include "game/frontend.h"      /* game_RunFrontend_43C230, game_ResolveSecondaryWeapon_43D1BD */
#include "game/game_mission_infra.h" /* getters, game_AutoDetectQuality_475368, loadsave_GetSaveSlot_43B145 */
#include "cutscene/cutscene.h"  /* cutscene_Play_429778, enum cutscene_type */
#include "controller/controller.h" /* controller_SaveOptionsForDemo / RestoreOptionsAfterDemo */
#include "input/device.h"       /* input_RegisterDevice_5860F0 */
#include "gameLoop/gameLoop.h"  /* gameLoop_InitLevel / RunMissionLoop / ShutdownMission */

/** Original _assert(msg, file, line): reports and returns, execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Cross-module edges (resolved at the final EXE link).               */
/* ------------------------------------------------------------------ */

/* app.lib (app.c): empty mode hook. */
extern void __cdecl app_Noop_46C2C4(int unusedArg);
/* app exe: static launch configuration (main.c). */
extern struct app_launch_config app_settings_5F8898;

/* input.lib-owned device state buffers (opaque here). */
extern unsigned char input_JoystickStates_7048C0[]; /* di_joystick_state[4] @ 0x7048C0 */
extern unsigned char game_KeyboardState_704980[];
extern int           game_MouseState_7041F0;

extern int  game_ThreadIndex_704FF0;            /* thread index (data_resource.c-shared) */
extern void fonts_InitDefinitions_432D40(void);

/* game.lib globals (game_thread.c) */
extern int16_t       game_AssetVariant_704FE0;   /* 0x704FE0 */
extern int16_t       game_opkgType_704FF4;       /* 0x704FF4 */

/* Cross-lib globals the game loop touches. */
extern uint8_t mission_FreshEntryFlag_704FEC;           /* 0x704FEC (mission_globals.c) */
extern void    loadsave_ResetPlayerLives_43AE82(void);  /* game_loadsave.c */
extern void __cdecl loadsave_LoadProfile_43AEB8(uint8_t slotIndex); /* game_loadsave.c */

/* ------------------------------------------------------------------ */
/*  Data (main.c .data / .rdata).                                      */
/* ------------------------------------------------------------------ */

/**
 * Original: game_LevelEnvTable (0x5F8EA8). Per-level environment records
 * indexed by game_level_id 0..19. Field order: field_00, field_04, field_06,
 * field_08, worldDrawFlags, worldDrawFlagsCopy, skyDomeFlags, skySkirtFlags,
 * skyCameraYOffset, skyCameraYDivisor, horizonColor, clearColor,
 * skySkirtDepth, field_2E.
 */
struct game_level_env game_LevelEnvTable_5F8EA8[20] = {
    /* GAME_LV_MOS_EISLEY */
    { 0, 470, 550, 100, 0u, 0u, 0u, 0u, 0.0f, 2.0f, { 206u, 192u, 164u, 255u }, { 200u, 192u, 160u, 255u }, 8, 0 },
    /* GAME_LV_BARKHESH */
    { 0, 450, 560, 64, 0u, 0u, 0u, 0u, 1.0f, 2.0f, { 130u, 182u, 211u, 255u }, { 128u, 184u, 208u, 255u }, 8, 0 },
    /* GAME_LV_NONNAH */
    { 1, 455, 440, 64, 0x01000000u, 0x01000000u, 0u, 0u, -2.0f, 2.0f, { 120u, 128u, 96u, 255u }, { 120u, 128u, 96u, 255u }, 8, 0 },
    /* GAME_LV_CORELLIA */
    { 193, 495, 448, 64, 0x01000000u, 0x01000000u, 0u, 0x01000000u, 0.0f, 3.0f, { 13u, 15u, 19u, 255u }, { 16u, 16u, 16u, 255u }, 8, 0 },
    /* GAME_LV_GERRARD_V */
    { 1, 400, 460, 64, 0u, 0u, 0u, 0u, 0.0f, 2.0f, { 157u, 107u, 99u, 255u }, { 160u, 104u, 96u, 255u }, 8, 0 },
    /* GAME_LV_JADE_MOON */
    { 0, 470, 500, 64, 0u, 0u, 0x00400000u, 0x00400000u, 4.0f, 2.0f, { 8u, 8u, 8u, 255u }, { 8u, 8u, 8u, 255u }, 8, 0 },
    /* GAME_LV_CONSTRUCTION_YARDS */
    { 25, 490, 480, 56, 0x01000000u, 0x01000000u, 0u, 0u, 0.0f, 1.5f, { 168u, 152u, 128u, 255u }, { 168u, 152u, 128u, 255u }, 0, 0 },
    /* GAME_LV_KILE_II */
    { 1, 425, 450, 64, 0x00400000u, 0x00400000u, 0u, 0u, 0.0f, 1.5f, { 74u, 89u, 114u, 255u }, { 72u, 88u, 112u, 255u }, 8, 0 },
    /* GAME_LV_KESSEL_RESCUE */
    { 1, 500, 520, 64, 0u, 0u, 0u, 0u, 0.0f, 2.0f, { 136u, 48u, 8u, 255u }, { 136u, 48u, 8u, 255u }, 8, 0 },
    /* GAME_LV_KESSEL_PRISONS */
    { 25, 455, 460, 56, 0u, 0u, 0u, 0u, 0.0f, 1.2f, { 136u, 48u, 8u, 255u }, { 136u, 48u, 8u, 255u }, 8, 0 },
    /* GAME_LV_TALORAAN */
    { 0, 530, 550, 128, 0u, 0u, 0u, 0u, 0.0f, 1.0f, { 179u, 138u, 92u, 255u }, { 176u, 136u, 88u, 255u }, 8, 0 },
    /* GAME_LV_FEST */
    { 1, 450, 475, 64, 0x01000000u, 0x01000000u, 0u, 0u, 0.0f, 1.8f, { 96u, 96u, 104u, 255u }, { 96u, 96u, 104u, 255u }, 8, 0 },
    /* GAME_LV_CHANDRILA */
    { 1, 480, 450, 64, 0x01000000u, 0x01000000u, 0u, 0u, 0.0f, 2.0f, { 143u, 175u, 165u, 255u }, { 144u, 176u, 168u, 255u }, 8, 0 },
    /* GAME_LV_SULLUST */
    { 153, 485, 480, 56, 0x00400000u, 0x00400000u, 0x01000000u, 0x01000000u, 0.0f, 1.0f, { 16u, 8u, 8u, 255u }, { 16u, 8u, 8u, 255u }, 8, 0 },
    /* GAME_LV_SEERDON */
    { 1, 450, 480, 64, 0x00400000u, 0x00400000u, 0u, 0u, 0.0f, 2.0f, { 198u, 205u, 211u, 255u }, { 200u, 208u, 208u, 255u }, 8, 0 },
    /* GAME_LV_CALAMARI */
    { 129, 470, 400, 64, 0u, 0u, 0u, 0u, 4.0f, 3.0f, { 171u, 226u, 249u, 255u }, { 168u, 224u, 248u, 255u }, 8, 0 },
    /* GAME_LV_BEGGARS_CANYON */
    { 0, 350, 500, 128, 0u, 0u, 0u, 0u, 0.0f, 2.0f, { 206u, 192u, 164u, 255u }, { 200u, 192u, 160u, 255u }, 8, 0 },
    /* GAME_LV_DEATH_STAR */
    { 0, 400, 460, 64, 0u, 0u, 0x00400000u, 0x00400000u, 10.0f, 3.0f, { 8u, 8u, 8u, 255u }, { 8u, 8u, 8u, 255u }, 8, 0 },
    /* GAME_LV_HOTH */
    { 1, 480, 500, 64, 0u, 0u, 0u, 0u, 0.0f, 2.0f, { 209u, 231u, 245u, 255u }, { 208u, 224u, 240u, 255u }, 8, 0 },
    /* GAME_LV_LEC_LOGO */
    { 0, 550, 600, 64, 0x00400000u, 0x00400000u, 0u, 0u, 0.0f, 1.0f, { 219u, 221u, 241u, 255u }, { 216u, 224u, 240u, 255u }, 8, 0 },
};

/** Original: 0x5F9268 -- resource name registered before the mission. */
static const char DATA_5F9268[] = "data";
/** Original: 0x5F9270 -- second mission resource name. */
static const char DATA2_5F9270[] = "data2";
/** Original: 0x5F9278 -- assertion source-file name. */
static const char MAIN_C_5F9278[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\main.c";
/** Original: 0x5F92A4 -- assertion condition text. */
static const char FALSE_5F92A4[] = "FALSE";

/* ------------------------------------------------------------------ */
/*  Functions (address order).                                         */
/* ------------------------------------------------------------------ */

void __cdecl game_Noop_46C920(void)
{
    ;
}

unsigned int __cdecl game_GetLevelWorldDrawFlagsA_46C925(void)
{
    if ( (game_Options_704240 & 1) != 0
      && (game_LevelState_704220.currentLevel == GAME_LV_SULLUST
       || game_LevelState_704220.currentLevel == GAME_LV_CONSTRUCTION_YARDS
       || game_LevelState_704220.currentLevel == GAME_LV_KILE_II) )
    {
        return 0;
    }
    else
    {
        return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].worldDrawFlags;
    }
}

unsigned int __cdecl game_GetLevelWorldDrawFlagsB_46C971(void)
{
    if ( (game_Options_704240 & 1) != 0
      && (game_LevelState_704220.currentLevel == GAME_LV_SULLUST
       || game_LevelState_704220.currentLevel == GAME_LV_CONSTRUCTION_YARDS) )
    {
        return 0;
    }
    else
    {
        return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].worldDrawFlags;
    }
}

unsigned int __cdecl game_GetLevelSkyDomeFlags_46C9B0(void)
{
    return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].skyDomeFlags;
}

unsigned int __cdecl game_GetLevelSkySkirtFlags_46C9C5(void)
{
    return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].skySkirtFlags;
}

float __cdecl game_GetLevelSkyCameraYOffset_46C9DA(void)
{
    return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].skyCameraYOffset;
}

float __cdecl game_GetLevelSkyCameraYDivisor_46C9EF(void)
{
    return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].skyCameraYDivisor;
}

void __cdecl game_GetLevelClearColor_46CA04(struct hal_color_rgba *color)
{
    color->r = game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].clearColor.r;
    color->g = game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].clearColor.g;
    color->b = game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].clearColor.b;
}

void __cdecl game_GetLevelHorizonColor_46CA4A(struct hal_color_rgba *color)
{
    *color = game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].horizonColor;
}

int __cdecl game_GetLevelSkySkirtDepth_46CA64(void)
{
    return game_LevelEnvTable_5F8EA8[game_LevelState_704220.currentLevel].skySkirtDepth;
}

int __cdecl game_GetWorldMaxTiles_46CAF9(void)
{
    return 2048;
}

int __stdcall game_ThreadProc_46CC00(LPVOID threadParam)
{
    game_ThreadIndex_704FF0 = *(int *)threadParam;
    input_RegisterDevice_5860F0(2, input_JoystickStates_7048C0);
    input_RegisterDevice_5860F0(3, game_KeyboardState_704980);
    input_RegisterDevice_5860F0(4, &game_MouseState_7041F0);
    fonts_InitDefinitions_432D40();
    srand(1u);
    app_Noop_46C2C4(1);
    game_InitDisplay_43AC40();
    game_AutoDetectQuality_475368();
    game_AssetVariant_704FE0 = 0;
    game_opkgType_704FF4 = (int16_t)app_CmdLineConfig_5F8870.opkgType;
    FettMain_Initialize_4DBF00();
    return 0;
}

void __cdecl game_MainLoop_46CC75(int ebxParam)
{
    uint8_t newHighestLevel;
    uint8_t highestLevelBefore;
    uint8_t cutsceneLevel;
    uint8_t frontendEntryMode;

    for (;;) {
        /* Options bits 0x20, 0x200 and 0x400: three separate load/and/store
         * sequences. */
        game_Options_704240 &= ~0x20u;
        game_Options_704240 &= ~0x200u;
        game_Options_704240 &= ~0x400u;
        game_CheatFlags_704248[0] &= ~0x20u;
        app_Noop_46C2C4(1);
        if (game_FirstBootPass_704960) {
            if (app_CmdLineConfig_5F8870.showFrontend)
                game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 10u, 0);
            /* N64 only: app_IsN64Platform_43C1C2 is 0 on PC. */
            if (app_IsN64Platform_43C1C2() && !game_HasSeenCutscene_43BC6F(5u)) {
                app_Noop_46C2C4(1);
                game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 3u, 11);
                game_MarkCutsceneSeen_43BCAA(5u);
            }
        }
        if (!game_ProfileLoaded_704961
            && game_MenuEntryState_704944 != 6
            && game_MenuEntryState_704944 != 5
            && game_MenuEntryState_704944 != 3) {
            app_Noop_46C2C4(2);
            cutscene_Play_429778(19u, CUTSCENE_SPECIAL, 0);
        }
        while (1) {
            while (1) {
                frontendEntryMode = (game_FrontendReentry_704962 != 0) ? 4 : 0;
                app_Noop_46C2C4(1);
                if (game_ProfileLoaded_704961 == 1)
                    game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 1u, frontendEntryMode);
                else
                    game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 2u, frontendEntryMode);
                if ((game_Options_704240 & 0x400) == 0)
                    break;
                /* Attract loop: intro + extro cutscenes of missions 0..15
                 * until a skip (0x800) interrupts. */
                game_Options_704240 &= ~0x800u;
                app_Noop_46C2C4(2);
                for (cutsceneLevel = 0; cutsceneLevel <= 0xFu; ++cutsceneLevel) {
                    game_PlayerCraftKind_704221 = (unsigned char)game_LevelBaseCraft_5F8498[cutsceneLevel];
                    cutscene_Play_429778(cutsceneLevel, CUTSCENE_INTRO, 0);
                    if ((game_Options_704240 & 0x800) != 0)
                        break;
                    game_PlayerCraftKind_704221 = (unsigned char)game_LevelBaseCraft_5F8498[cutsceneLevel];
                    cutscene_Play_429778(cutsceneLevel, CUTSCENE_EXTRP, 0);
                    if ((game_Options_704240 & 0x800) != 0)
                        break;
                }
                /* bits 0x800 then 0x400 cleared (two stores) */
                game_Options_704240 &= ~0x800u;
                game_Options_704240 &= ~0x400u;
                game_LevelState_704220.currentLevel = GAME_LV_MOS_EISLEY;
                game_ProfileLoaded_704961 = 0;
                FettMain_Initialize_4DBF00();
            }
            mission_FreshEntryFlag_704FEC = 1;
intro_check:
            if ((game_Options_704240 & 0x100) != 0)
                break;
            app_Noop_46C2C4(2);
            cutscene_Play_429778(game_LevelState_704220.currentLevel, CUTSCENE_INTRO, 0);
            if ((game_Options_704240 & 0x20) == 0 || (game_Options_704240 & 0x800) == 0)
                break;
            /* Demo playback (0x20) skipped during the intro cutscene (0x800):
             * clear 0x800 then 0x20, next demo. */
            game_Options_704240 &= ~0x800u;
            game_Options_704240 &= ~0x20u;
            game_MenuEntryState_704944 = 5;
            game_ProfileLoaded_704961 = 0;
            game_AdvanceDemoIndex_43C1D9();
        }
        /* ---- Mission launch ---- */
        app_Noop_46C2C4(0);
        controller_SaveOptionsForDemo_4661A0();
        game_Noop_46C920();
        app_ApplySettings_588070(&app_settings_5F8898.display, &app_settings_5F8898.graphics,
                                 &app_settings_5F8898.sound);
        game_DataResourceId_7051F0 = gsys_RegisterResource_586B90(DATA_5F9268);
        gsys_RegisterResource_586B90(DATA2_5F9270);
        gameLoop_InitLevel_469FA0();
        gameLoop_RunMissionLoop_46A3E4();
        gameLoop_ShutdownMission_46ADB5();
        gsys_UnregisterResource_586D40(game_DataResourceId_7051F0);
        gsys_UnregisterResource_586D40(0xFFFFFFFF);   /* the id of "data2" was not kept */
        if (game_MenuEntryState_704944 != 4 && game_MenuEntryState_704944 != 5
            && game_MenuEntryState_704944 != 1)
            game_RestoreUnlockFlags_43BF1C();
        switch (game_MenuEntryState_704944) {
            case 0u:   /* abort level: one life spent; tally mode 2 */
                if (--game_PlayerLives_704940[0] <= 0)
                    goto game_over;
                app_Noop_46C2C4(1);
                game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 4u, 2);
                continue;
            case 1u:   /* complete: extro cutscene, unlock the next level, refill lives */
                app_Noop_46C2C4(2);
                cutscene_Play_429778(game_LevelState_704220.currentLevel, CUTSCENE_EXTRP, 0);
                highestLevelBefore = (uint8_t)game_HighestLevelUnlocked_70495F;
                loadsave_ResetPlayerLives_43AE82();
                /* int compare of currentLevel + 1 (no 8-bit wrap) */
                if ((int)game_LevelState_704220.currentLevel + 1 <= (int)(uint8_t)game_HighestLevelUnlocked_70495F)
                    newHighestLevel = (uint8_t)game_HighestLevelUnlocked_70495F;
                else
                    newHighestLevel = (uint8_t)(game_LevelState_704220.currentLevel + 1);
                game_HighestLevelUnlocked_70495F = (char)newHighestLevel;
                app_Noop_46C2C4(1);
                game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 4u, 0);
                if (game_LevelState_704220.currentLevel < GAME_LV_BEGGARS_CANYON) {
                    if ((game_LevelState_704220.currentLevel == GAME_LV_CALAMARI && highestLevelBefore <= 0xFu)
                        || title_CampaignMedalTierReached_704965) {
                        app_Noop_46C2C4(2);
                        cutscene_PlaySpecial_4296A0(title_medalCounts_70494C, 0);
                        app_Noop_46C2C4(1);
                        game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 9u, 0);
                        game_ProfileLoaded_704961 = 0;
                        game_FrontendReentry_704962 = 1;
                        game_MenuEntryState_704944 = 3;
                    } else {
                        ++game_LevelState_704220.currentLevel;
                    }
                }
                continue;
            case 2u:   /* restart: not a fresh entry; one life spent; tally mode 1; replay the intro */
                mission_FreshEntryFlag_704FEC = 0;
                if (--game_PlayerLives_704940[0] <= 0)
                    goto game_over;
                app_Noop_46C2C4(1);
                game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 4u, 1);
                goto intro_check;
            case 3u:   /* game over */
game_over:
                game_ProfileLoaded_704961 = 0;
                game_MenuEntryState_704944 = 3;
                app_Noop_46C2C4(1);
                game_RunFrontend_43C230((unsigned int)ebxParam, &game_LevelState_704220, 4u, 3);
                game_FrontendReentry_704962 = 1;
                continue;
            case 4u:   /* demo ended */
            case 5u:
                controller_RestoreOptionsAfterDemo_46620C();
                game_ProfileLoaded_704961 = 0;
                game_AdvanceDemoIndex_43C1D9();
                continue;
            case 6u:   /* abort game: back to the menu, re-entry latch cleared */
                game_ProfileLoaded_704961 = 0;
                game_FrontendReentry_704962 = 0;
                continue;
            default:
                _assert(FALSE_5F92A4, MAIN_C_5F9278, 623);
                goto intro_check;
        }
    }
}
