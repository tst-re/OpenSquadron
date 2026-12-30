#pragma once

/**
 * @file frontend.h
 * @brief Frontend state-machine surface (game_RunFrontend cluster).
 *
 * game_main_frontend.c (original frontend\main_frontend.c): the screen state
 * machine, the level / craft select drivers, the debug list menu, the craft
 * masks, briefing-crawl index, secondary-weapon resolution and the frame
 * delta. game_settings.c (frontend\load_save.c): the per-screen setup /
 * cleanup markers. game_frontend_input.c: the frontend controller edge
 * tracking. game_frontend.c: the launch-config copy helper.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Per-screen display/sound configuration row. Original: game_screen_config.
 *
 * game_RunFrontend copies the active screen's row into app_settings before
 * applying the display/sound config. The trailing 3 bytes hold the screen's
 * clear-colour triple (the decompiler typed them as @c _pad[3]).
 */
struct game_screen_config {
    int16_t  xResolution;
    int16_t  yResolution;
    int16_t  viewportScaleX;
    int16_t  viewportScaleY;
    uint8_t  soundMaxChannels;
    uint8_t  soundMaxMelodicVoices;
    uint8_t  soundMaxStreamingVoices;
    uint8_t  clearColor[3];
};
_Static_assert(sizeof(struct game_screen_config) == 14, "game_screen_config must be 14 bytes");

/** @brief Per-screen config table (16 frontend screens). Original: game_ScreenConfigTable (0x5F0F40). */
extern struct game_screen_config game_ScreenConfigTable_5F0F40[16];

/** @brief Write-only frontend flag (game_settings.c). Original: game_FrontendFlag (0x647C90). */
extern char game_FrontendFlag_647C90;
/** @brief Write-only frontend marker, .data init -1 (game_settings.c). Original: game_FrontendLastScreen (0x5F0C98). */
extern int  game_FrontendLastScreen_5F0C98;

/**
 * @brief Checks the texture table of the material resource of the Naboo N-1, "koelsch_HMT" (game_frontend.c).
 * @param tint Given back when the table is valid. The only caller passes NULL.
 * @return @p tint, or NULL when the table is not valid or the file is missing or cannot be read.
 *
 * Original: add_craft.c
 */
float *__cdecl addCraft_ValidateKoelschResource_4D9D92(float *tint);

/**
 * @brief Clear game_FrontendFlag_647C90 (game_settings.c).
 */
void game_FrontendSetup_43B482(void);

/**
 * @brief Set game_FrontendLastScreen_5F0C98 to -1 (game_settings.c).
 */
void game_FrontendCleanup_43B48E(void);

/**
 * @brief Clear the 4-controller frontend button edge/held state (game_frontend_input.c).
 */
void game_ResetFrontendInput_43E3D0(void);

/**
 * @brief Always returns true; the argument is ignored.
 * @param controllerIndex Controller index (unused).
 * @return true.
 */
bool __cdecl game_AlwaysTrue_43E41D(uint8_t controllerIndex);

struct app_launch_config;

/* game_CopyDisplaySettings_4DA1DB (launch-config copy around the screen-2
 * menu loop): game/config.h. */

/** @brief Frontend screen ids (game_FrontendScreen_647CE4, RunFrontend jump
 *  table 0x43C946 covers 0..13). Original: game_frontend_screen. */
enum game_frontend_screen {
    FES_CRAFT_SELECT       = 0,
    FES_LEVEL_SELECT       = 1,
    FES_SWE_MENU           = 2,
    FES_MENU_ORCHESTRATOR  = 3,
    FES_TALLY              = 4,
    FES_DEBUG_DIFFICULTY   = 5,
    FES_DEBUG_CONTROLLER   = 6,
    FES_BRIEFING           = 7,
    FES_DEBUG_CUTSCENE     = 8,
    FES_CREDITS            = 9,
    FES_COPYRIGHT          = 10,
    FES_BONUS              = 11,
    FES_MENU_ENTRY6        = 12,
    FES_MENU_ENTRY18       = 13,
    FES_START_MISSION      = 14,
    FES_RETURN             = 15
};

/** @brief Active frontend screen id (u16, every access is a word). Original: game_FrontendScreen (0x647CE4). */
extern uint16_t game_FrontendScreen_647CE4;

struct game_level_state;

/**
 * @brief Drive the frontend (menu / copyright / select) state machine to completion.
 * @param ebxPassThrough Register value (ebx in the original) only forwarded to
 *       FettMain_FruteLoop_4DC09A.
 * @param state Level state (always &game_LevelState_704220).
 * @param initialScreen Screen id to enter at (0..13).
 * @param entryMode Menu orchestrator entry id (screen 3) or tally mode (screen 4).
 *
 * Original: main_frontend.c
 */
void game_RunFrontend_43C230(unsigned int ebxPassThrough, struct game_level_state *state,
                             uint8_t initialScreen, int entryMode);

/**
 * @brief Run the level-select (mission diorama) screen to completion.
 * @param state Level state; on success receives the level (low byte of the Tick result) and
 *       selectedDifficulty = 0.
 * @param padId Controller index forwarded to selectLevel_Init (0 here).
 * @return 0 when Tick returned 0xFFFFFE (cancel), else 1.
 */
char __cdecl game_RunLevelSelect_43C97E(struct game_level_state *state, char padId);
/**
 * @brief Run the craft-select (hangar) screen to completion.
 * @param state Level state; on success +1 playerCraftKind = low byte of the Tick result.
 * @param padId Controller index (selectCraft calls it screenMode; 0 here).
 * @param level Mission id.
 * @return 0 when Tick returned 0xFFFFFE (cancel), else 1.
 * @details selectCraft_Init_4413D5(padId, game_LevelBaseCraft_5F8498[level],
 *          game_GetEnabledCraftMask_43CEC8(level), level), then selectCraft_Tick(level) +
 *          game_PollScreenshotKey_475037 while Tick returns 0xFFFFFF, then selectCraft_Shutdown_4435E3.
 *
 * Original: main_frontend.c
 */
char __cdecl game_RunCraftSelect_43CAB5(struct game_level_state *state, char padId, int level);
/**
 * @brief Debug text list menu: pick one entry with the menu buttons.
 * @param menuCategory Entry set 1..5 (the frontend uses 3, 4, 5).
 * @param titleText Header line ("CHOOSE DIFFICULTY:" etc.).
 * @return Selected entry index (0..lastItem).
 *
 * Original: main_frontend.c
 */
int __cdecl game_RunDebugMenu_43CB2D(uint8_t menuCategory, const char *titleText);
/**
 * @brief Craft the player may pick in the hangar for a mission.
 * @param level Mission id (compared unsigned against the unlock byte).
 * @return craft_select_mask of selectable craft.
 * @details mask = 1 << game_LevelBaseCraft_5F8498[level]. When the base craft is in X|A|V (0xD) and
 *          level < game_HighestLevelUnlocked_70495F (unsigned): add A-wing if unlocked >= 5, V-wing if
 *          >= 10, X-wing if >= 15. loadsave 0x100000 -> |= 0x7F; cheat FALCON or loadsave 0x40000 ->
 *          Falcon; cheat TIE_INTERCEPTOR or 0x80000 -> TIE; level < unlocked -> Naboo (0x100).
 *          Per-mission limits: 10 clears V-wing|speeder (0x18), 17 -> X|Naboo, 8 -> X|Y, 3/6/11/18 ->
 *          speeder, 16 -> T-16 (0x80).
 *
 * Original: main_frontend.c
 */
int __cdecl game_GetEnabledCraftMask_43CEC8(int level);
/**
 * @brief Briefing text-crawl index of a level.
 * @param level Level id (byte).
 * @return Crawl index 0..3 or 0xFF.
 * @details Mos Eisley 0, Jade Moon 1, Taloraan 2, Calamari 3 (chapter openers); every other level 0xFF
 *          = no crawl. Byte index table 0x43D1AD (16 entries, levels > 15 take the default) into the
 *          jump table 0x43D199.
 *
 * Original: main_frontend.c
 */
uint8_t __cdecl game_GetScrollerTextIndex_43D15C(uint8_t level);

/**
 * @brief Secondary weapon a craft carries on a mission.
 * @param levelId Mission id.
 * @param craftKind Craft kind (0..8).
 * @param padId Index of the dword in loadsave_Flags_70423C.
 * @return Weapon code 1..9, or 0xFF for none.
 * @details X-wing proton torpedoes (5), Y-wing bombs (4), A-wing missiles (2), V-wing cluster missiles
 *          (7), snowspeeder tow cable (6), Falcon and Naboo seeker torpedoes (8), TIE / T-16 / other
 *          none (0xFF). Kessel rescue (level 8) with the X-wing: ion cannon (1). Upgrades from
 *          loadsave_Flags_70423C[padId]: missiles -> seeker missiles 3 (0x1000), torpedoes -> seeker
 *          torpedoes 8 (0x4000), cluster -> seeker cluster missiles 9 (0x8000). The frontend stores the
 *          result in game_level_state.secondaryWeaponSel (0x704223).
 *
 * Original: main_frontend.c
 */
uint8_t __cdecl game_ResolveSecondaryWeapon_43D1BD(uint8_t levelId, uint8_t craftKind, uint8_t padId);

/* FettMain_MenuShutdown_4DC052 (ShutdownFett): game/menu.h. */

/**
 * @brief Empty hook at the start of a frontend or cutscene session.
 * @param sessionKind 1 = frontend, 2 = cutscene (not read).
 */
void __cdecl game_SessionStartHook_488860(int sessionKind);

#ifdef __cplusplus
}
#endif
