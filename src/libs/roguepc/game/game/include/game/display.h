#pragma once

/**
 * @file display.h
 * @brief The Fett display object file: the full-screen tile layer, its scene
 *        view and the per-tile HAL material table, plus the display
 *        configuration block that FettMain_Initialize_4DBF00 fills on the
 *        first run.
 *
 * Original source file: the display object file at 0x4DC5F0 (source name
 * unknown; RoguePC tree).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "layers/types.h"   /* struct layer */
#include "hal/view.h"       /* struct hal_scene_view */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Screen and tile geometry of the Fett display (0x20 bytes at 0x703544).
 *
 * FettMain_Initialize_4DBF00 writes screenWidth, screenHeight, tilesX, tilesY
 * and bytesPerPixel on the first run; nothing in the executable writes
 * tileWidth, tileHeight or tileCount (they stay .bss zero).
 *
 * Original: game_display_config (instance game_DisplayConfig_703544).
 */
struct game_display_config {
    int screenWidth;     /**< +0x00 app_settings display.xResolution */
    int screenHeight;    /**< +0x04 app_settings display.yResolution */
    int tileWidth;       /**< +0x08 texel width of one tile material */
    int tileHeight;      /**< +0x0C texel height of one tile material */
    int tileCount;       /**< +0x10 number of tile materials / table entries */
    int tilesX;          /**< +0x14 layer xTileCount (20) */
    int tilesY;          /**< +0x18 layer yTileCount (20) */
    int bytesPerPixel;   /**< +0x1C ceil((double)(colorDepth / 8)) */
};
_Static_assert(sizeof(struct game_display_config) == 0x20, "game_display_config must be 0x20 bytes");
_Static_assert(offsetof(struct game_display_config, tileCount) == 0x10, "game_display_config.tileCount");
_Static_assert(offsetof(struct game_display_config, bytesPerPixel) == 0x1C, "game_display_config.bytesPerPixel");

/**
 * @brief One entry of the display tile table (8 bytes).
 *
 * Original: game_display_tile.
 */
struct game_display_tile {
    uint32_t materialHandle;   /**< +0x00 HAL material handle (zero-extended u16) */
    uint8_t  dirty;            /**< +0x04 cleared by game_PresentDisplayLayer_4DC896 */
    uint8_t  pad_05[3];        /**< +0x05 */
};
_Static_assert(sizeof(struct game_display_tile) == 8, "game_display_tile must be 8 bytes");

/** @brief Display geometry. Original: game_DisplayConfig (0x703544). */
extern struct game_display_config game_DisplayConfig_703544;

/** @brief Display tile table (tileCount entries). Storage in rogue.lib
 *  (rogueVideo.c), which frees it in rogueVideo_FreeBuffers_4E7B45.
 *  Original: game_DisplayTiles (0x703540). */
extern struct game_display_tile *game_DisplayTiles_703540;

/** @brief Full-screen tile layer. Original: game_DisplayLayer (0x653028). */
extern struct layer game_DisplayLayer_653028;

/** @brief Scene view whose overlayPass1 is game_DisplayLayer_653028. Original: game_DisplayView (0x653058). */
extern struct hal_scene_view game_DisplayView_653058;

/** @brief Set by game_InitDisplay_4DC5F0, cleared by game_FreeMaterialTable_4DC91A. Original: game_MaterialHandlesAllocated (0x6530B4). */
extern bool game_MaterialHandlesAllocated_6530B4;

/**
 * @brief Build the display layer, its scene view and one HAL material per tile.
 */
void __cdecl game_InitDisplay_4DC5F0(void);

/**
 * @brief Clear the tile dirty bytes and render + present the display view once.
 * @details No caller in the executable.
 */
void __cdecl game_PresentDisplayLayer_4DC896(void);

/**
 * @brief Free the tile materials and the layer's material map.
 */
void __cdecl game_FreeMaterialTable_4DC91A(void);

#ifdef __cplusplus
}
#endif
