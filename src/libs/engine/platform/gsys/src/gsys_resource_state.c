/**
 * @file gsys_resource_state.c
 * @brief Storage of the id of the DATA archive in the resource manager (gsys).
 *
 * game_DataResourceId_7051F0 is the id returned by gsys_RegisterResource for the "data" archive. The
 * game registers it at start-up, and every module that loads game data (gsys_LoadResource / GetResourceLength
 * with this id) reads it, including the JPEG decoder (ijg) which sits below the game. Its definition used to be
 * in game_state.c (library game); it lives next to the resource manager now so that the low-level libraries do not
 * depend on the game. Symbol name, type and initial value (0, .bss) are unchanged.
 *
 * Original: game_DataResourceId_7051F0 (0x7051F0).
 */

/** @brief Resource manager id of the DATA archive. Original: game_DataResourceId_7051F0. */
int game_DataResourceId_7051F0 = 0;
