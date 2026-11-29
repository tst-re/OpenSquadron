/**
 * @file game_display.c
 * @brief The Fett display object file: a full-screen tile layer drawn through
 *        one scene view, with one HAL material per tile.
 *
 * game_InitDisplay_4DC5F0 builds the layer (tilesX x tilesY tiles centred on
 * the screen), the scene view that carries it as overlayPass1 and one
 * tileWidth x tileHeight material per tile; game_PresentDisplayLayer_4DC896
 * renders and presents the view once; game_FreeMaterialTable_4DC91A releases
 * the materials. FettMain_MenuInit_4DC54E / FettMain_MenuCleanup_4DC4D8 call
 * the init and free functions (flag 0x02).
 *
 * Nothing in the executable writes tileWidth, tileHeight, tileCount or the
 * tile table pointer (all .bss zero), so the material loop runs zero times and
 * the layer map is a zero-byte block.
 *
 * Original source file: the display object file at 0x4DC5F0 (source name
 * unknown; RoguePC tree).
 */

#include <math.h>     /* floor */
#include <stdio.h>    /* sprintf */
#include <stdlib.h>   /* exit */

#include "game/display.h"
#include "game/game.h"        /* glide_sub_573D40 */

#include "gsys/memory.h"      /* gsys_Malloc_5846F0 / gsys_free_584960 */
#include "hal/material.h"     /* hal_CreateMaterial_5698B0 / hal_FreeMaterial_5697E0 */
#include "hal/command.h"      /* hal_BuildViewportCommands_56D110 / hal_EndCommandList_56E780 */
#include "hal/scene.h"        /* hal_BeginFrame_56A210 / hal_PresentFrame_56E7E0 */
#include "hal/types.h"        /* struct hal_material / hal_tex_info */
#include "math/matrix.h"      /* math_SetIdentity_568550 */
#include "rogue/video.h"      /* rogueVideo_Screen_708580 / rogueVideo_Lock / Unlock */

/* ------------------------------------------------------------------ */
/*  Globals.                                                           */
/* ------------------------------------------------------------------ */

/** @brief Full-screen tile layer. Original: game_DisplayLayer (0x653028). */
struct layer game_DisplayLayer_653028;
/** @brief Scene view of the display layer. Original: game_DisplayView (0x653058). */
struct hal_scene_view game_DisplayView_653058;
/** @brief Tile materials allocated. Original: game_MaterialHandlesAllocated (0x6530B4). */
bool game_MaterialHandlesAllocated_6530B4;

/** @brief Display geometry, written by FettMain_Initialize_4DBF00. Original: game_DisplayConfig (0x703544). */
struct game_display_config game_DisplayConfig_703544;

/* Material name format. Original: TILE_D_6056E0. */
static const char TILE_D_6056E0[] = "Tile%d";

/* ------------------------------------------------------------------ */
/*  Functions.                                                         */
/* ------------------------------------------------------------------ */

void __cdecl game_InitDisplay_4DC5F0(void)
{
    double halfWidthFloor;
    double halfHeightFloor;
    uint16_t materialHandle;
    struct hal_tex_info *texInfo;
    struct hal_material *material;
    int tileIndex;

    game_DisplayLayer_653028.prev = NULL;
    game_DisplayLayer_653028.next = game_DisplayLayer_653028.prev;
    game_DisplayLayer_653028.xTileCount = (uint16_t)game_DisplayConfig_703544.tilesX;
    game_DisplayLayer_653028.yTileCount = (uint16_t)game_DisplayConfig_703544.tilesY;
    /* One u16 material handle per tile; tileCount is 0 -> gsys_Malloc(0, 0). */
    game_DisplayLayer_653028.layerMap = (uint16_t *)gsys_Malloc_5846F0(2 * game_DisplayConfig_703544.tileCount, 0);
    game_DisplayLayer_653028.offsets = NULL;
    game_DisplayLayer_653028.properties = 0;
    /* Integer /2 truncates toward zero; floor on the double, negate, float store. */
    game_DisplayLayer_653028.left = (float)-floor((double)(game_DisplayConfig_703544.screenWidth / 2));
    game_DisplayLayer_653028.top = (float)-floor((double)(game_DisplayConfig_703544.screenHeight / 2));
    game_DisplayLayer_653028.zOffset = 0.0f;
    game_DisplayLayer_653028.yScale = 1.0f;
    game_DisplayLayer_653028.xScale = game_DisplayLayer_653028.yScale;
    game_DisplayView_653058.sceneRoot = NULL;
    game_DisplayView_653058.lightList = NULL;
    game_DisplayView_653058.overlayPass1 = &game_DisplayLayer_653028;
    game_DisplayView_653058.overlayPass0 = NULL;
    game_DisplayView_653058.viewportWidth = game_DisplayConfig_703544.screenWidth;
    game_DisplayView_653058.viewportHeight = game_DisplayConfig_703544.screenHeight;
    halfWidthFloor = floor((double)(game_DisplayView_653058.viewportWidth / 2));
    game_DisplayView_653058.centerX = (int)halfWidthFloor;
    halfHeightFloor = floor((double)(game_DisplayView_653058.viewportHeight / 2));
    game_DisplayView_653058.centerY = (int)halfHeightFloor;
    game_DisplayView_653058.fov = 45.0f;
    game_DisplayView_653058.nearClip = 1.0f;
    game_DisplayView_653058.farClip = 2.0f;
    math_SetIdentity_568550(&game_DisplayView_653058.matrix);
    for (tileIndex = 0; tileIndex < game_DisplayConfig_703544.tileCount; ++tileIndex) {
        /* Only the name of the material and the fields below of the texture
         * descriptor are written; the rest of both blocks is heap content. */
        material = (struct hal_material *)gsys_Malloc_5846F0(0x24u, 0);
        sprintf(material->name, TILE_D_6056E0, tileIndex);
        texInfo = (struct hal_tex_info *)gsys_Malloc_5846F0(0x34u, 0);
        texInfo->name = material->name;
        texInfo->width = (int16_t)game_DisplayConfig_703544.tileWidth;
        texInfo->height = (int16_t)game_DisplayConfig_703544.tileHeight;
        texInfo->texture_format.level = 1;
        texInfo->texture_format.formatWord = 2;
        texInfo->data = (uint8_t *)gsys_Malloc_5846F0(
            (unsigned int)(game_DisplayConfig_703544.bytesPerPixel
                           * game_DisplayConfig_703544.tileWidth
                           * game_DisplayConfig_703544.tileHeight),
            0);
        materialHandle = (uint16_t)hal_CreateMaterial_5698B0(material, texInfo, 1);
        if (materialHandle == 0xFFFFu)   /* compared as 16 bits */
            exit(1);
        game_DisplayLayer_653028.layerMap[tileIndex] = materialHandle;
        game_DisplayTiles_703540[tileIndex].materialHandle = materialHandle;
        gsys_free_584960(texInfo->data);
        gsys_free_584960(texInfo);
        gsys_free_584960(material);
    }
    game_MaterialHandlesAllocated_6530B4 = true;
}

void __cdecl game_PresentDisplayLayer_4DC896(void)
{
    int tileIndex;

    if (!rogueVideo_Screen_708580.blitNesting) {
        /* The executable pushes no caller name; the callee does not read it. */
        if (rogueVideo_Lock_4E7867(NULL)) {
            for (tileIndex = 0; tileIndex < game_DisplayConfig_703544.tileCount; ++tileIndex) {
                if (game_DisplayTiles_703540[tileIndex].dirty)
                    game_DisplayTiles_703540[tileIndex].dirty = 0;
            }
            glide_sub_573D40();
            hal_BeginFrame_56A210();
            hal_BuildViewportCommands_56D110(&game_DisplayView_653058);
            hal_EndCommandList_56E780();
            hal_PresentFrame_56E7E0();
        }
        rogueVideo_Unlock_4E78AC(NULL);
    }
}

void __cdecl game_FreeMaterialTable_4DC91A(void)
{
    int tileIndex;

    if (game_MaterialHandlesAllocated_6530B4) {
        game_MaterialHandlesAllocated_6530B4 = false;
        for (tileIndex = 0; tileIndex < game_DisplayConfig_703544.tileCount; ++tileIndex)
            hal_FreeMaterial_5697E0(game_DisplayLayer_653028.layerMap[tileIndex]);
        gsys_free_584960(game_DisplayLayer_653028.layerMap);
    }
}
