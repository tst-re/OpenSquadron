/**
 * @file init_app.h
 * @brief The application object file (game_init_app.c): FCode constant
 *        table merging and the LecShare application bring-up / teardown,
 *        plus the main.c game loop entry (game_main.c).
 *
 * FettMain_Initialize_4DBF00 (game/menu.h) drives game_InitLecShare_4EA42C
 * and game_InitApplication_4EA726. game_InitFettModules_4EA9F0 and
 * game_PostInit_4EC466 are declared in game/roguepc.h,
 * game_ApplicationRun_4DD07C in game/game.h, game_InitFettDefaults_4DA876 and
 * game_RegisterScriptConstants_4DAA83 in game/config.h.
 *
 * Original source file: unknown (application object file, no assert string).
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/** @brief FCode constant entry {name, value} (script/types.h). */
struct script_builtin_const;

/**
 * @brief Append a NULL-terminated constant table to game_ScriptConstants_658844.
 * @param constants NULL-name-terminated table to append.
 */
void __cdecl game_AppendScriptConstants_4EA2F0(struct script_builtin_const *constants);

/**
 * @brief First-run application entry: bring up LecShare, run GAME.app, tear down.
 * @param argc Command line argument count.
 * @param argv Command line arguments.
 */
void __cdecl game_InitLecShare_4EA42C(int argc, char **argv);

/**
 * @brief LecShare teardown after game_InitApplication_4EA726.
 */
void __cdecl game_Shutdown_4EA707(void);

/**
 * @brief Restart-path application bring-up (game or editor).
 * @param argc Command line argument count.
 * @param argv Command line arguments.
 * @param editorMode Non-zero runs GAME.app ApplicationRun instead of the game modules.
 */
void __cdecl game_InitApplication_4EA726(int argc, char **argv, int editorMode);

/**
 * @brief Top-level game loop: frontend, cutscenes, mission, and the post-mission dispatch.
 * @param ebxParam Context value handed unchanged to game_RunFrontend_43C230.
 * @details Never returns. Body in game_main.c.
 *
 * Original: main.c
 */
void __cdecl game_MainLoop_46CC75(int ebxParam);

/** @brief Merged FCode constant table (0x658844). */
extern struct script_builtin_const *game_ScriptConstants_658844;

#ifdef __cplusplus
}
#endif
