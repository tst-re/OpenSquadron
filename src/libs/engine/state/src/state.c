/**
 * @file state.c
 * @brief Storage of the campaign / level-select block game_LevelState_704220 (library engine/state).
 *
 * The block used to be defined in game_state_block.c (library game). Both the game and the input
 * library read it (input_Locked_704246 is its inputLocked field), so its definition lives in this small
 * library below both. Symbol name, layout and initial value (zero, .bss) are unchanged.
 */
#include "game/level_state.h"   /* game_level_state (game_LevelState_704220) */

/** @brief Campaign / level-select / player-settings block. Original:
 *  game_LevelState (0x704220, 0x40 B, .bss). The only storage for every
 *  0x704220..0x70425F name (game_Options_704240, loadsave_Flags_70423C,
 *  game_CheatFlags_704248, game_Volumes_704250, ...); those names are field
 *  aliases in game/level_state.h. */
struct game_level_state game_LevelState_704220;
