#pragma once

/**
 * @file game_mission_infra.h
 * @brief Mission/frontend infrastructure cluster: per-level environment-table
 *        getters, mission state shared with the cutscene player, high-score
 *        persistence, cutscene-seen bookkeeping, save-slot access, the LOD /
 *        dev-hotkey utilities, and a handful of frontend misc utilities.
 *
 * The per-level getters (game_GetLevel*) all index the same 20-entry
 * environment table (game_LevelEnvTable_5F8EA8, game/level_env.h) by
 * @c game_LevelState_704220.currentLevel. The in-mission loop is
 * gameLoop_RunMissionLoop_46A3E4 (gameLoop.lib); the cutscene player loop is
 * cutscene_Play_429778 (cutscene.lib).
 *
 * Original source file: game.c (D:\Scoundrel\Code\Fett\source\game.c).
 */

#include <stdbool.h>
#include <stdint.h>
#include "game/config.h"   /* game_SaveHighScores_4DBA0B / game_LoadHighScores_4DBAD0 */

#ifdef __cplusplus
extern "C" {
#endif

struct hal_color_rgba;

/* ------------------------------------------------------------------ */
/*  Per-level environment-table getters (main.c; table in             */
/*  game/level_env.h).                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Empty function called once before the mission settings are applied.
 */
void __cdecl game_Noop_46C920(void);
/**
 * @brief Per-level hal draw flags of the world's first draw object.
 */
unsigned int __cdecl game_GetLevelWorldDrawFlagsA_46C925(void);
/**
 * @brief Per-level hal draw flags of the world's second draw object.
 */
unsigned int __cdecl game_GetLevelWorldDrawFlagsB_46C971(void);
/**
 * @brief Per-level hal flags of the 8 sky-dome octant segments.
 */
unsigned int __cdecl game_GetLevelSkyDomeFlags_46C9B0(void);
/**
 * @brief Per-level hal flags of the 8 sky horizon-skirt segments.
 */
unsigned int __cdecl game_GetLevelSkySkirtFlags_46C9C5(void);
/**
 * @brief Per-level sky camera Y offset.
 */
float __cdecl game_GetLevelSkyCameraYOffset_46C9DA(void);
/**
 * @brief Per-level sky camera Y divisor.
 */
float __cdecl game_GetLevelSkyCameraYDivisor_46C9EF(void);
/**
 * @brief Copy the current level's clear (background) colour.
 * @param color Destination colour; r, g, b written.
 * @details Copies clearColor r, g, b of the level entry into @p color; alpha is left untouched.
 *          Consumer: world_LoadLevel_4D7BE6 fills world_ClearColor_703F88, which
 *          gameLoop_RunMissionLoop_46A3E4 uses as the frame clear colour.
 */
void __cdecl game_GetLevelClearColor_46CA04(struct hal_color_rgba *color);
/**
 * @brief Copy the current level's horizon (sky skirt) vertex colour.
 * @param color Destination colour; all 4 bytes written.
 * @details Copies the RGBA dword horizonColor of the level entry into @p color (one 32-bit move).
 *          Consumer: sky_BuildDomeGeometry_4CDF16 writes it into the skirt quads' vertex colours.
 */
void __cdecl game_GetLevelHorizonColor_46CA4A(struct hal_color_rgba *color);
/**
 * @brief Per-level depth of the sky horizon skirt (0 or 8).
 */
int __cdecl game_GetLevelSkySkirtDepth_46CA64(void);
/**
 * @brief World tile-cache capacity for the level load (always 2048).
 */
int __cdecl game_GetWorldMaxTiles_46CAF9(void);

/* ------------------------------------------------------------------ */
/*  Mission / cutscene state shared with the cutscene player           */
/*  (cutscene_Play_429778, cutscene.lib).                              */
/* ------------------------------------------------------------------ */

/** @brief Active mission level id. Original: game_levelId_704264 (game_shared_globals.c). */
extern int     game_levelId_704264;
/** @brief Difficulty index of the running mission. Original: game_DifficultyIndex_705508. */
extern int     game_DifficultyIndex_705508;
/** @brief Mission / cutscene elapsed seconds. Original: game_ElapsedSeconds_704268. */
extern float   game_ElapsedSeconds_704268;
/** @brief Set while a cutscene plays. Original: game_CutsceneActive_7041CF. */
extern uint8_t game_CutsceneActive_7041CF;
/** @brief [0] set while the Corellia medal ceremony plays. Original: game_CorelliaMedalCutscene_70426C. */
extern uint8_t game_CorelliaMedalCutscene_70426C[20];

/**
 * @brief Empty hook at the end of a frontend or cutscene session (game_session_hooks.c).
 */
void __cdecl game_SessionEndHook_48886A(void);

/* ------------------------------------------------------------------ */
/*  High-score / save-slot / cutscene-seen bookkeeping (game.c).       */
/* ------------------------------------------------------------------ */

struct game_save_slot;
struct game_high_score;

/**
 * @brief Fetch + clamp a save-game slot record.
 * @param slotId Save slot index (0-10).
 * @return Pointer to the 68-byte save slot record.
 * @details Validates slotId < MAX_SAVE_SLOT (11), clamps the level field to 16. Source:
 *          LOAD_SAVE.C:461.
 *
 * Original: LOAD_SAVE.C
 */
struct game_save_slot *__cdecl loadsave_GetSaveSlot_43B145(uint8_t slotId);
/**
 * @brief Sort key of high-score entry @p entryIndex.
 * @param entryIndex High-score entry 0..9.
 * @return Sort key (larger ranks higher).
 * @details The packed medals hold three 5-bit medal counts (bits 0-4 tier 1, bits 5-9 tier 2, bits
 *          10-14 tier 3, as packed by title_RecordHighScore_43B55F). Returns 2 * (t1 + 2 * t2 + 4 *
 *          t3), plus 1 when the entry marker equals loadsave_ProfileId_704964, so the current profile
 *          wins ties. The 16-bit value is zero-extended.
 */
int __cdecl game_GetHighScoreValue_43B820(uint8_t entryIndex);
/**
 * @brief Write high-score entry @p entryIndex for the current profile.
 * @param entryIndex High-score entry 0..9.
 * @param packedMedals Three 5-bit medal counts (see game_GetHighScoreValue_43B820).
 * @param level Level byte stored in the entry.
 * @details Upper-cases loadsave_PlayerName_704227 in place (strupr) and copies it to the entry name,
 *          then stores @p level, @p packedMedals and loadsave_ProfileId_704964 as the entry marker.
 */
void __cdecl game_SetHighScoreEntry_43B88D(uint8_t entryIndex, uint16_t packedMedals, uint8_t level);
/**
 * @brief Test whether cutscene @p cutsceneId has been seen.
 * @param cutsceneId Cutscene index.
 * @return true if seen.
 * @details Bit (id & 7) of game_SavedSettings_6477F0.cutsceneSeenBits[id / 8].
 */
bool __cdecl game_HasSeenCutscene_43BC6F(uint8_t cutsceneId);
/**
 * @brief Mark cutscene @p cutsceneId as seen.
 * @param cutsceneId Cutscene index.
 * @details If the bit is not yet set: sets it, calls game_FrontendCleanup_43B48E and the empty
 *          loadsave_Stub_43B47D flush.
 */
void __cdecl game_MarkCutsceneSeen_43BCAA(uint8_t cutsceneId);
/* game_SaveHighScores_4DBA0B / game_LoadHighScores_4DBAD0 (game_config.c):
 * game/config.h, included above. */

/* ------------------------------------------------------------------ */
/*  Settings / unlock / craft-roster misc utilities (game.c).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Clear the saved-settings block + default high scores (game_settings.c).
 *
 * Original: load_save.c
 */
void game_ResetSavedSettings_43BE4F(void);
/**
 * @brief Starting secondary-weapon ammo of a craft.
 * @param craftKind Player craft kind (game_PlayerCraftKind_704221).
 * @param secondaryType Secondary-weapon selection (craft_SecondaryWeaponSelection_704223).
 * @return Ammo count, 0xFF for the two special cases above.
 * @details Switch over @p craftKind (jump table at 0x43BEE4, 9 cases): X-wing 6 (0xFF when @p
 *          secondaryType is 1 = ion cannon), Y-wing 20, A-wing 8, V-wing 6, snowspeeder 6, Falcon 15,
 *          TIE 8, T-16 0xFF, Koelsch 10, other 0. gameLoop_ResetMissionObjectives_43AFED stores the
 *          result in craft_SecondaryWeaponCount_704943. Both arguments are zero-extended.
 */
uint8_t __cdecl game_GetCraftSecondaryCount_43BE72(uint8_t craftKind, uint8_t secondaryType);
/**
 * @brief Revoke the unlock bits gained since the level start (game_settings.c).
 */
void game_RestoreUnlockFlags_43BF1C(void);
/**
 * @brief Step the attract-mode demo index (game_settings.c).
 */
void game_AdvanceDemoIndex_43C1D9(void);
/**
 * @brief Craft shown for a mission on the level-select diorama.
 * @param level Mission id.
 * @return craft_select_mask.
 * @details Like game_GetEnabledCraftMask_43CEC8 without the campaign-progress tests: base craft bit;
 *          X|A|V (0xD) all set when the base is one of them; loadsave 0x100000 -> |= 0x7F; Falcon / TIE
 *          grants; Naboo (0x100) whenever the X-wing bit is set; same per-mission limits (10, 17, 8,
 *          3/6/11/18, 16).
 */
int __cdecl game_GetLevelCraftMask_43D04A(int level);
/**
 * @brief Hardwired difficulty of a level for the debug menu.
 * @param level Level id (unused).
 * @return 0.
 * @details The caller pushes the level byte; the body ignores it and returns 0.
 *
 * Original: main_frontend.c
 */
int __cdecl game_GetHardwiredDifficulty_43D4F4(uint8_t level);
/** @brief Return the current save-game slot / profile index. Original: 0x43B145 companion. */

/* ------------------------------------------------------------------ */
/*  LOD / dev-hotkey / quality utilities (game_lod.c).                 */
/* ------------------------------------------------------------------ */

/**
 * @brief cdecl adapter for the fastcall hal_DrawDebugString_56F5C0.
 * @param str NUL-terminated text to draw on the debug overlay.
 * @return The hal_DrawDebugString_56F5C0 result.
 */
char __cdecl game_DrawDebugString_474DE0(const char *str);
/**
 * @brief Nudge the near/far LOD distance pair toward the current framerate.
 * @param frameTime Last frame time in seconds.
 * @return True when near or far differs from the saved value; equal or unordered (NaN) compares count
 *         as unchanged.
 */
bool __cdecl game_AdjustLODForFramerate_474DED(float frameTime);
/**
 * @brief Write a "snap_" BMP screenshot on a fresh F12 press.
 */
void __cdecl game_PollScreenshotKey_475037(void);
/**
 * @brief Per-frame developer hotkeys: F12 screenshot, Ctrl+J joystick, Ctrl+M mouse.
 */
void __cdecl game_PollDevHotkeys_475082(void);
/**
 * @brief Pick FX quality, texture package and LOD level from the CPU clock.
 */
void __cdecl game_AutoDetectQuality_475368(void);
/**
 * @brief Probe whether the renderer creates textures with >= 24 bpp.
 */
char game_TestColorDepth_47542F(void);

#ifdef __cplusplus
}
#endif
