#pragma once

/**
 * @file selectLevel.h
 * @brief Public API of the 3D mission-select screen.
 *
 * The caller runs Init once, calls Tick every frame until it returns
 * something other than 0xFFFFFF, then calls Shutdown.
 *
 * Original source: D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Enter the mission-select screen: pick the start level, start the menu music and build the
 *        scene, fonts, backdrop and layers.
 * @param padId Controller index used for every input poll of the screen.
 * @param levelMask Preselect mask; the lowest set bit among mission ids 0..18 becomes the cursor. When
 *       it shares no bit with @p unlockMask, mission 0 is used.
 * @param unlockMask Mask of selectable missions; gates the cursor-right move.
 *
 * Original: select_level.c
 */
void __cdecl selectLevel_Init_447680(char padId, int levelMask, int unlockMask);

/**
 * @brief Run one frame of the mission-select screen.
 * @return 0xFFFFFF while the screen stays open (also while the exit backdrop fade has not finished),
 *         otherwise the mission id to start or 0xFFFFFE when the player backed out.
 */
int __cdecl selectLevel_Tick_447F9F(void);

/**
 * @brief Leave the mission-select screen: stop all sounds, wait for the mixer and the renderer, shut
 *        the backdrop and speech down.
 * @details The layer pool, object instances and fonts are not released.
 */
void __cdecl selectLevel_Shutdown_44828A(void);

#ifdef __cplusplus
}
#endif
