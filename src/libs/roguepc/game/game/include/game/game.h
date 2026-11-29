#pragma once

/**
 * @file game.h
 * @brief Public surface for the binary's @c game_ namespace.
 *
 * M14.1 seeded the lib with 4 zero-init globals (resource handle ids,
 * Expansion Pak flag, per-frame counter). M14.2 adds the copyright
 * splash + per-frame helpers (delta-time + frontend-input
 * aggregation), the canonical app-side copyright text data, and the
 * splash-scene shadow-pool global.
 *
 * Globals (M14.1):
 *   - @c game_ThreadIndex_704FF0     (int = -1)   gsys thread handle
 *   - @c game_DataResourceId_7051F0  (int = -1)   resource manager id for DATA archive
 *   - @c game_ExpansionPak_704253    (char = 0)   N64 stereo / Expansion Pak flag (PC: 0)
 *   - @c render_FrameCounter_704FE4  (int = 0)    per-frame counter
 *
 * Globals (M14.2):
 *   - @c game_shadowPool_6493E0      (layers_pool *)   16-layer overlay pool seeded by InitSplashScene
 *   - @c title_ScreenElapsed_64A978          (float)           splash animation clock (resets in InitSplashScene)
 *   - @c game_ButtonsPressed_647CF8  (int[4])          per-controller rising-edge bitmask
 *   - @c game_ButtonsHeld_647D08     (int[4])          per-controller held-state bitmask
 *
 * Original namespace: game.c (binary, frontend tree).
 */

#include <stdint.h>

#include <windows.h>     /* BOOL */
#include "game/level_state.h" /* game_ExpansionPak_704253 (field of game_LevelState_704220) */

struct layers_pool;
struct lec_share;
struct lec_module_vtable;
struct game_vtable;

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  GAME.app module-table object file (game_module.c): LECMODULE=game   */
/*  lifecycle, the GAME=game service slots and the FCode helpers that   */
/*  follow them.                                                        */
/* ------------------------------------------------------------------ */

/** @brief LECMODULE=game lifecycle vtable. Original: game_ModuleVtable (0x608D90). */
extern struct lec_module_vtable game_ModuleVtable_608D90;
/** @brief GAME=game service vtable. Original: game_GameVtable (0x608DA0). */
extern struct game_vtable       game_GameVtable_608DA0;

/** @brief Cached LecShare. Original: game_Share (0x6530B8). */
extern struct lec_share *game_Share_6530B8;
/** @brief Module parameter stored by game_Init_4DC980. Original: game_Config (0x6530BC). */
extern void             *game_Config_6530BC;

/**
 * @brief LECMODULE Init: store the share and the parameter, register "LECMODULE=game" and "GAME=game".
 * @param share LecShare interface.
 * @param param Module parameter (stored, not read).
 * @return 0.
 */
int __cdecl game_Init_4DC980(struct lec_share *share, void *param);
/**
 * @brief LECMODULE Shutdown: unregister "GAME=game" and "LECMODULE=game".
 */
int __cdecl game_Shutdown_4DC9C1(void);
/**
 * @brief LECMODULE Startup: clear the three menu-loop flags.
 */
int __cdecl game_Startup_4DC9E7(void);
/**
 * @brief LECMODULE Cleanup: empty.
 */
void __cdecl game_Cleanup_4DCA03(void);
/**
 * @brief GAME slot 0: leave the menu with the active player's profile loaded.
 */
int __cdecl game_StartGame_4DCA08(void);
/**
 * @brief GAME slot 1: toggle the in-mission pause menu.
 */
int __cdecl game_TogglePause_4DCA3A(void);
/**
 * @brief GAME slot 2 -- FCode GetSavedGames (1 argument): empty.
 * @param unused0 Pushed by the script wrapper; not read.
 * @return 0.
 */
int __cdecl game_GetSavedGames_4DCA6C(int unused0);
/**
 * @brief GAME slot 3 -- FCode SetSavedGame (3 arguments): empty.
 * @param unused0 Pushed by the script wrapper; not read.
 * @param unused1 Pushed by the script wrapper; not read.
 * @param unused2 Pushed by the script wrapper; not read.
 * @return 0.
 */
int __cdecl game_SetSavedGame_4DCA73(int unused0, int unused1, int unused2);
/**
 * @brief GAME slot 4 -- FCode GetHighScores (1 argument): empty.
 * @param unused0 Pushed by the script wrapper; not read.
 * @return 0.
 */
int __cdecl game_GetHighScores_4DCA7A(int unused0);
/**
 * @brief GAME slot 5 -- FCode SetHighScore (4 arguments): empty.
 * @param unused0 Pushed by the script wrapper; not read.
 * @param unused1 Pushed by the script wrapper; not read.
 * @param unused2 Pushed by the script wrapper; not read.
 * @param unused3 Pushed by the script wrapper; not read.
 * @return 0.
 */
int __cdecl game_SetHighScore_4DCA81(int unused0, int unused1, int unused2, int unused3);
/* GAME slots 6 / 7 (game_QueryConfig_4DCA88 / game_SetConfig_4DCF42): game/config.h. */
/**
 * @brief GAME slot 8: application run -- InitFettDefaults, the Fett module bring-up, then the game main
 *        loop.
 * @param argc Argument count for game_InitFettModules_4EA9F0.
 * @param argv Argument vector for game_InitFettModules_4EA9F0.
 * @details Logs "ApplicationRun, start", game_InitFettDefaults_4DA876(), logs "ApplicationRun, after
 *          InitFettDefaults", game_InitFettModules_4EA9F0(argc, argv), logs "ApplicationRun, after
 *          fett_module_initialize, before game_start_part2", then game_MainLoop_46CC75.
 */
void __cdecl game_ApplicationRun_4DD07C(int argc, char **argv);
/**
 * @brief GAME slot 9: request application quit.
 */
int __cdecl game_RequestExit_4DD0C4(void);
/**
 * @brief GAME slot 10: update the "expline" help line for the highlighted menu object.
 * @param objectName Highlighted object name, or NULL.
 * @return 0.
 */
int __cdecl game_UpdateExplanationLine_4DD0D2(char *objectName);
/**
 * @brief Title-case a string in place: the first capital letter after the start or after a space stays,
 *        every further 'A'..'Z' is lowered.
 * @param str NUL-terminated string to modify.
 * @details Characters are compared signed; only ' ' re-arms the capital, any other character keeps the
 *          current state, and non-letters do not consume it.
 */
void __cdecl game_ToTitleCase_4DD400(char *str);
/**
 * @brief FCode EnableExplanationLine(enable).
 * @param enable Non-zero enables the help line (initial value 1).
 * @return 0.
 */
int __cdecl game_EnableExplanationLine_4DD46B(int enable);
/**
 * @brief FCode GotoCredits.
 */
int __cdecl game_GotoCredits_4DD47A(void);
/**
 * @brief FCode GotoBiographies.
 */
int __cdecl game_GotoBiographies_4DD498(void);
/**
 * @brief FCode GotoHighScores(flag): leave the menu to the high-score screen (state 12) or, when the
 *        concert-hall or at-the-movies cheat is active, to the bonus menu (state 11).
 * @param unusedFlag The script passes TRUE (builtin arity 1); not read.
 * @return 0.
 */
int __cdecl game_GotoHighScores_4DD4B6(int unusedFlag);

/**
 * @brief Main game-thread entry (the app's gameThreadProc).
 * @param threadParam gsys_thread* (first DWORD = thread index).
 * @return 0 (only reached at shutdown).
 */
int __stdcall game_ThreadProc_46CC00(LPVOID threadParam);

/**
 * @brief gsys thread handle owned by the front-end / mission loop.
 *
 * Original: 0x704FF0 (.data). Initial value: -1 (INVALID_HANDLE).
 *
 * Populated at runtime by @c gsys_CreateThread when the front-end
 * music + cutscene threads come up; consumed by @c data_LoadRawData
 * + @c gsys_LoadResource / @c gsys_GetData / @c gsys_UnloadResource
 * for resource I/O routing. M14.1 declares only; writers land in
 * later milestones.
 */
extern int game_ThreadIndex_704FF0;

/**
 * @brief Registered-resource id for the DATA archive (DATA.HDR/DAT).
 *
 * Original: 0x7051F0 (.data). Initial value: -1 (INVALID_HANDLE).
 *
 * Populated by @c gsys_RegisterResource when the front-end-state
 * machine activates the DATA archive (see @c game_RunFrontend_43C230).
 * Consumed by @c data_LoadRawData (and indirectly all
 * @c data_LoadRawDataDefault callers including @c fonts_LoadDefinition
 * / @c fonts_LoadFxMaterials).
 */
extern int game_DataResourceId_7051F0;

/**
 * @brief N64 Expansion Pak / stereo-3D flag.
 *
 * Original: 0x704253 (.bss; @c // weak in the decompilation; no writer in the
 * PC binary). Initial value: 0.
 *
 * Read by @c game_ShowIntroSplash (3 s vs 2 s splash hold) and
 * @c app_SetupCopyrightScreen (stereoOffset 100 vs 20). PC builds
 * leave this at 0 for the entire process lifetime; the N64 build
 * (separate binary) sets it during boot. M14.1 declares the PC value;
 * no writer needed.
 *
 * NB: the original data shows @c 0xFF for the
 * byte but that is decompiler pad-fill for an untyped @c .bss byte, not a
 * real initialiser. Verified during M14.0 recon.
 */

/**
 * @brief Per-frame counter. Original: 0x704FE4 (.bss).
 *
 * @c // weak in the decompilation. Reset to 0 by @c title_InitSplashScene_45B612
 * (M14 splash entry). Incremented by ~2 per-frame call sites in the
 * binary (deferred mission code). M14.1 declares only.
 */
extern int render_FrameCounter_704FE4;

/* ------------------------------------------------------------------ */
/*  M14.2 globals                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Splash + front-end overlay pool. Original: 0x6493E0.
 *
 * Allocated by @c title_InitSplashScene_45B612 via
 * @c layers_CreatePool(0x10) (16-layer capacity). Re-used downstream
 * by @c title_sub_45B880 (M15 menu driver) and other front-end screens.
 */
extern struct layers_pool *game_shadowPool_6493E0;

/**
 * @brief Splash animation clock. Original: 0x6493DC.
 *
 * Reset to 0.0 by @c title_InitSplashScene_45B612, accumulated each
 * frame in @c title_ShowIntroSplash_45B1F2's per-frame loop. Drives
 * Expansion Pak rotating-logo math; PC path reads it for the
 * trademark-shimmer effect on completed pages.
 */
extern float title_ScreenElapsed_64A978;

/**
 * @brief Per-controller rising-edge button bitmask (4 controllers).
 *
 * Original: 0x647CF8. Populated each frame by
 * @c game_PollFrontendInput_43E424. PC build only consumes index [0]
 * (4-controller layout is N64 heritage from the shared codebase).
 */
extern int game_ButtonsPressed_647CF8[4];

/**
 * @brief Per-controller held-state button bitmask (4 controllers).
 *
 * Original: 0x647D08. Used by @c game_PollFrontendInput_43E424 to
 * mask off held bits when computing @c game_ButtonsPressed.
 */
extern int game_ButtonsHeld_647D08[4];

/* ------------------------------------------------------------------ */
/*  M14.2 functions                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Check if running on N64 platform.
 * @return TRUE if N64, FALSE on Windows.
 * @details Returns TRUE if @c gsys_GetPlatformId_584570 == 1 (N64). Always FALSE on this Windows build;
 *          dead N64 code paths remain from the shared Factor 5 codebase.
 */
BOOL app_IsN64Platform_43C1C2(void);

/**
 * @brief Frontend frame delta, snapped to whole vsync intervals.
 * @return Delta time in seconds.
 * @details Reads the frame timing (hal_GetFrameTiming_56A0F0), increments render_FrameCounter_704FE4,
 *          snaps renderTime to a whole multiple of the vsync interval (rounding up when the remainder
 *          is at least half an interval), then replaces a non-positive or NaN result with 1/60 s and
 *          caps it at 1/6 s.
 */
float game_CalcDeltaTime_43D4FB(void);

/**
 * @brief Poll input for all 4 controllers, compute press edges.
 * @details For each controller index, reads current menu-button state via @c
 *          input_GetMenuButtons_43E4D2, computes the rising edge into @c game_ButtonsPressed_647CF8[i],
 *          updates @c game_ButtonsHeld_647D08[i]. 4-controller layout from N64 heritage; PC build only
 *          consumes [0].
 */
void game_PollFrontendInput_43E424(void);

/**
 * @brief Return a controller's rising-edge (just-pressed) button mask.
 * Thin accessor over @c game_ButtonsPressed_647CF8; defined in input.lib
 * (input_menu.c, declared in input/menu.h) and re-declared here for the
 * frontend callers that include only this header.
 * @param controllerIndex Controller slot 0..3.
 * @return The controller's just-pressed button bitmask.
 */
int input_GetButtonsPressed_43E4BE(unsigned char controllerIndex);

/**
 * @brief Consume (clear) the given button bits from a controller's
 *        just-pressed mask so they are not re-dispatched next frame.
 * @param controllerIndex Controller slot 0..3.
 * @param clearMask       Bits to clear in the pressed mask.
 * Defined in input.lib (input_menu.c).
 */
void input_ClearButtonsPressed_43E500(unsigned char controllerIndex, int clearMask);

/**
 * @brief Per-frame renderer-ready predicate; always reports ready.
 * @return 1 always.
 * Defined in glide.lib (glide_ready.c, declared in glide/glide.h);
 * re-declared here for the frame-loop callers.
 */
char glide_sub_573D40(void);

#ifdef __cplusplus
}
#endif
