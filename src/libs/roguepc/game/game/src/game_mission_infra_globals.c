/**
 * @file game_mission_infra_globals.c
 * @brief Mission clock / settle / frame-counter globals and the mission
 *        difficulty index, read and written by gameLoop.lib and the
 *        cutscene player.
 *
 * Original source file: game.c (D:\Scoundrel\Code\Fett\source\game.c).
 */

#include "game/game_mission_infra.h"


#include <stddef.h>

/* ------------------------------------------------------------------ */
/*  Attract-mode demo playback indices. Original: 0x704244 / 0x704245.  */
/* ------------------------------------------------------------------ */
/* game_DemoIndex_704244 / game_DemoAdvanceCounter_704245 are fields of
 * game_LevelState_704220 (+0x24 / +0x25; game/level_state.h). */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */

/* ------------------------------------------------------------------ */
/*  Mission-loop elapsed-time / settle / frame counters.                */
/*  Original: 0x704268 / 0x704CDC / 0x704CE0 / 0x705504.                */
/*  game_MissionClockSeconds_704CDC is the mission clock read by        */
/*  mission_GetMissionClockSeconds_40B491 and zeroed by                 */
/*  gameLoop_InitLevel_469FA0 (single definition for both libs).        */
/* ------------------------------------------------------------------ */
float    game_ElapsedSeconds_704268 = 0.0f;
float    game_MissionClockSeconds_704CDC = 0.0f;
int      game_MissionSettleFrames_704CE0 = 0;
unsigned int game_MissionFrameCounter_705504 = 0;

/* ------------------------------------------------------------------ */
/*  Active player-craft roster index. Original: 0x705508.               */
/* ------------------------------------------------------------------ */
int game_DifficultyIndex_705508 = 0;

/* The cutscene camera matrix (0x647680) is cutscene_CameraState_647658.matrix
 * (cutscene.lib, cutscene_globals.c). */
