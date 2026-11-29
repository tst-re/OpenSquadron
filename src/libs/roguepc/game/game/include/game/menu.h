#pragma once

/**
 * @file menu.h
 * @brief FettMain object file (FettMain.c): Fett front-end engine bring-up /
 *        shutdown, the SWE menu frame loop and the per-flag menu subsystem
 *        init / cleanup around it.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\FettMain.c.
 */

#include <stdint.h>
#include "game/level_state.h"   /* game_SessionState_704940 + field aliases */

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Menu entry-state selector (FettMain switch). Original: game_MenuEntryState (0x704944). */

/** @brief Sprite-timer-active flag (.data init 1). Original: FettMain_RunSpriteTimer (0x609A10). */
extern unsigned char FettMain_RunSpriteTimer_609A10;

/** @brief First-run latch (.data init 1). Original: game_FirstRun (0x605468). */
extern char game_FirstRun_605468;

/** @brief Restart-pending latch. Original: game_RestartPending (0x653008). */
extern char game_RestartPending_653008;

/**
 * @brief Bring up the Fett front-end engine, or restart it after a shutdown.
 * @details First call (game_FirstRun_605468): fills game_DisplayConfig_703544, sets the native
 *          module-variant flags, logs the SCOUNDREL banner, detects the input devices, registers the
 *          FCode constants and enters game_InitLecShare_4EA42C. Later calls with
 *          game_RestartPending_653008 set run game_InitApplication_4EA726.
 */
void __cdecl FettMain_Initialize_4DBF00(void);

/**
 * @brief Shut the Fett front-end engine down once (SWE view + LecShare stack).
 */
void __cdecl FettMain_MenuShutdown_4DC052(void);

/**
 * @brief Screen-2 SWE menu frame loop (the real per-frame menu driver).
 * @param a1 Context register the binary threads through (ebx).
 * @param initFlags Subsystem init mask for FettMain_MenuInit_4DC54E.
 * @param a3 Cleanup mask for FettMain_MenuCleanup_4DC4D8 on exit.
 * @return (uint16_t)game_NextState_605464 -- the next frontend screen id (binary: mov ax, [0x605464] at
 *         0x4DC45B before the epilogue).
 *
 * Original: FettMain.c
 */
uint16_t FettMain_FruteLoop_4DC09A(unsigned int a1, char initFlags, char a3);

/**
 * @brief Release the menu subsystems selected by @p cleanupFlags.
 * @param cleanupFlags 0x02 display tiles, 0x04 data volumes + audio bank, 0x08 speech, 0x10 all of
 *       them.
 *
 * Original: FettMain.c
 */
void __cdecl FettMain_MenuCleanup_4DC4D8(char cleanupFlags);

/**
 * @brief Bring up the menu subsystems selected by @p initFlags.
 * @param initFlags 0x02 display tiles, 0x04 data volumes + audio bank, 0x08 speech, 0x10 all of them.
 *
 * Original: FettMain.c
 */
void __cdecl FettMain_MenuInit_4DC54E(char initFlags);

/**
 * @brief FCode IsGameInProgress: a mission is paused into the menu.
 * @return 1 when game_PauseState_653004 == 3, else 0.
 */
int __cdecl FettMain_IsGameInProgress_4DC5D7(void);

#ifdef __cplusplus
}
#endif
