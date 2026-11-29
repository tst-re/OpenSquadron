/**
 * @file game_shared_globals.c
 * @brief Canonical definitions for game-layer globals that multiple sibling
 *        libs used to define pro-tem. Kept in a clean TU so pulling the
 *        definition does not drag any game-cluster function objects.
 *
 * Original: game.c (binary).
 */

#include <stdint.h>

/**
 * @brief Current level id (game_level_id, 0..0x13).
 *
 * Original: game_levelId_704264 (.data). Four-byte int: every access in the
 * shipped image is dword-wide -- stores are `89 0d` (the mission path at
 * 0x0046A05D, the cutscene path at 0x0042981C, and those are the only two in
 * the binary), reads are `a1` / `8b 0d` / `8b 15` with signed `jge`/`jl`
 * branches. Declare it `int` in consumers; a `uint8_t` mirror makes the
 * publisher emit a byte store and is only value-preserving by luck.
 *
 * The "init 0xFF = no level" once documented here was never real -- see the
 * load-image note below: 0xFF is the export's phantom fill for bytes past the
 * .data raw end, which the loader actually zero-fills.
 */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
int game_levelId_704264 = 0;

/** Cutscene-active latch: set/cleared by cutscene_Play_429778 (cutscene.lib), read by the AI and craft libs. */
uint8_t game_CutsceneActive_7041CF = 0;

/* game_PlayerCraftKind_704221 has no storage of its own: 0x704221 is
 * game_LevelState_704220 + 1 (game_level_state.playerCraftKind). See
 * game/level_state.h for the alias. */

/**
 * @brief Per-medal "Corellia" cutscene-seen flags (20 bytes), FF = unseen.
 * Original: game_CorelliaMedalCutscene_70426C (.data; init all 0xFF).
 */
uint8_t game_CorelliaMedalCutscene_70426C[20] = { 0 };
