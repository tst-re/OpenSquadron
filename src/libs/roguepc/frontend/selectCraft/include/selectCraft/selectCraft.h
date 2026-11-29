#pragma once

/**
 * @file selectCraft.h
 * @brief Public API for the selectCraft module -- the craft-selection
 *        "hangar" frontend screen of Star Wars: Rogue Squadron 3D.
 *
 * The frontend dispatcher (game_RunCraftSelect_43CAB5) drives this screen through the
 * three lifecycle entry points below: Init builds the hangar scene,
 * Tick advances one frame and returns a screen-exit sentinel, and
 * Shutdown tears the screen down.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Build the craft-select hangar scene (screen entry).
 * @param screenMode input-device selector, stored in selectCraft_ScreenMode_6482F0.
 * @param initialCraftId craft id preselected for the level (matched against
 *       selectCraft_CraftIdToTextIdx_5F1A58).
 * @param enabledCraftMask selectable-craft bit mask (bit = text index), stored in
 *       selectCraft_Context_648600.
 * @param levelIndex mission index: selects the decor model, decor side / scale, the Falcon / TIE unlock
 *       mask and the weapon label.
 * @details Loads the hangar level data, adds and places the 48 hangar objects (craft, props,
 *          transports, stars and the per-level decor), loads the models, camera routes / points, starts
 *          the hangar music and the looping craft engine sounds, runs the selection state machine once,
 *          builds the craft shadows and sets up the title / craft-name / weapon labels.
 *
 * Original: select_craft.c
 */
void __cdecl selectCraft_Init_4413D5(char screenMode, char initialCraftId, int enabledCraftMask, unsigned __int8 levelIndex);

/**
 * @brief Per-frame tick of the craft-select screen: input, labels, selection state machine, two render
 *        passes and the exit check.
 * @param levelIndex mission index (forwarded to the label and the selection state machine).
 * @return 0xFFFFFF to keep ticking; once the backdrop fade completes, selectCraft_ExitResult_6482F4
 *         (0xFFFFFE = back, otherwise the chosen craft's text index).
 */
int __cdecl selectCraft_Tick_443070(char levelIndex);

/**
 * @brief Tear down the hangar screen: stop all sound voices, wait for the mixer to drain and the HAL to
 *        go idle, remove the backdrop layer and shut down speech.
 * @details Nothing allocated by Init is freed.
 */
void __cdecl selectCraft_Shutdown_4435E3(void);

#ifdef __cplusplus
}
#endif
