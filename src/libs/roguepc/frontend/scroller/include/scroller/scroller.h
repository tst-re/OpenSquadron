#pragma once

/**
 * @file scroller.h
 * @brief Public API for scroller.lib -- the frontend mission-briefing screen
 *        (planet backdrop, receding STAR WARS logo, 3D text crawl, hyperspace
 *        lift, squadron fly-in, 3D briefing audio).
 *
 * Original module: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 *
 * scroller_BeginBriefing_43EC30 is the top-level frame-loop driver; the
 * remaining entry points are the helpers it calls.
 *
 * Every @c crawlIdx parameter is the crawl index 0..3 returned by
 * game_GetScrollerTextIndex_43D15C (Mos Eisley, Jade Moon, Taloraan,
 * Calamari). It selects the planet backdrop, the crawl text, the fly-by craft
 * roster and the fly-by craft count.
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct hal_scene_node;      /* shadows/shadows_types.h */
struct scroller_letter;     /* scroller_internal.h */
struct scroller_trow;       /* scroller_internal.h */
struct hal_color_rgba;      /* hal/types.h */

/**
 * @brief Runs the mission briefing screen in its own frame loop and returns when the closing fade has
 *        finished.
 * @param playerIdx Controller whose buttons (mask 0x9000) skip the briefing.
 * @param crawlIdx Crawl index 0..3; crawlIdx + 1 is the cutscene id marked as seen.
 *
 * Original: scroller.c
 */
void __cdecl scroller_BeginBriefing_43EC30(uint8_t playerIdx, uint8_t crawlIdx);

/**
 * @brief Sets up the briefing camera, render state, both layer pools, font definition 3 and the
 *        briefing level "frontend/starwars".
 *
 * Original: scroller.c
 */
void scroller_SetupCamera_43F809(void);

/**
 * @brief Frees what scroller_SetupCamera_43F809 allocated: the briefing level, font definition 3, the
 *        fade pool and the main layer pool.
 */
void scroller_FreeResources_43F8EF(void);

/**
 * @brief Places the briefing camera: world matrix = scale (0.625, 0.625, 1) then translate (0, cameraY,
 *        0); its inverse becomes the view matrix of the briefing camera.
 * @param cameraY Camera height (the hyperspace lift; 0 until it starts).
 * @return The camera world matrix (scroller_cameraMatrix_647D28).
 */
math_matrix4x3 *__cdecl scroller_SetTextPerspective_43F921(float cameraY);

/**
 * @brief Lays out the crawl text as one HAL object per row (4 vertices per glyph) chained on @p
 *        sceneNode->renderList. A character the font lacks leaves a gap.
 * @param crawlIdx Crawl index 0..3; selects the text key.
 * @param sceneNode Text node (zeroed and filled by this call).
 * @return The crawl height: row count * 1.2.
 *
 * Original: scroller.c
 */
float __cdecl scroller_BuildTextRows_43F965(uint8_t crawlIdx, struct hal_scene_node *sceneNode);

/**
 * @brief Fills one glyph: its HOB quad face record and its four vertices.
 * @param letter Destination letter record.
 * @param materialId Font-3 material of the glyph.
 * @param cx Quad centre x (pen position).
 * @param cy Quad centre y (row baseline).
 * @param w Quad width.
 * @param h Quad height.
 * @param vbuf Four vertices to fill.
 * @param baseIdx Index of vbuf[0] in the row's vertex buffer.
 * @param color Glyph colour (copied as a dword).
 *
 * Original: scroller.c
 */
void __cdecl scroller_BuildTextQuad_440135(struct scroller_letter *letter,
                                           uint16_t materialId,
                                           float cx, float cy, float w, float h,
                                           math_vec3 *vbuf, int16_t baseIdx,
                                           struct hal_color_rgba *color);

/**
 * @brief Calls hal_UncacheObject_56E970 on every HAL object chained on @p node->renderList.
 * @param node The briefing text node.
 */
void __cdecl scroller_UncacheObjectChain_4402CB(struct hal_scene_node *node);

/**
 * @brief Frees the text rows on @p sceneNode->renderList (vertex buffer, then row) and the letter
 *        table.
 * @param sceneNode The briefing text node.
 */
void __cdecl scroller_FreeObjectChain_4402F4(struct hal_scene_node *sceneNode);

/**
 * @brief Appends @p letter to the tail of the row's face chain (trow->base.meshGroupList).
 * @param trow Text row.
 * @param letter Glyph to append (links already NULL).
 *
 * Original: scroller.c
 */
void __cdecl scroller_AppendListAtOffset32_440346(struct scroller_trow *trow, struct scroller_letter *letter);

/**
 * @brief Appends @p trow to the tail of @p sceneNode->renderList.
 * @param sceneNode The briefing text node.
 * @param trow Text row to append (links already NULL).
 *
 * Original: scroller.c
 */
void __cdecl scroller_AppendListAtOffset16_44038E(struct hal_scene_node *sceneNode, struct scroller_trow *trow);

/**
 * @brief Starts the briefing audio: briefing song, one 3D engine source per fly-by craft, and the sound
 *        listener.
 * @param crawlIdx Crawl index 0..3.
 */
void __cdecl scroller_InitAudio_4403D6(uint8_t crawlIdx);

/**
 * @brief Per-frame briefing audio update: fade-in, listener pose and the fly-by craft engine sources.
 * @param deltaTime Frame time in seconds.
 * @param textY Camera height passed to scroller_SetTextPerspective_43F921.
 * @param crawlIdx Crawl index 0..3.
 */
void __cdecl scroller_UpdateAudio_44089D(float deltaTime, float textY, uint8_t crawlIdx);

/**
 * @brief Ticks the shared sound layer once (snd_LecShareTick_593BAB).
 */
void __cdecl scroller_TickShareSnd_440B36(void);

/**
 * @brief Builds the briefing 3D objects: the two STAR WARS logo instances and the fly-by craft
 *        instances with their route splines.
 * @param crawlIdx Crawl index 0..3.
 *
 * Original: scroller.c
 */
void __cdecl scroller_BuildScene_440B40(uint8_t crawlIdx);

/**
 * @brief Disposes the logo instances (each when non-NULL) and the fly-by craft instances.
 * @param crawlIdx Crawl index 0..3.
 */
void __cdecl scroller_DisposeObjects_44112F(uint8_t crawlIdx);

/**
 * @brief Puts the player's craft at the head of the crawl's fly-by roster and registers its model path
 *        for preloading.
 * @param crawlIdx Crawl index 0..3.
 */
void __cdecl scroller_RegisterCraftAsset_4411CF(uint8_t crawlIdx);

#ifdef __cplusplus
}
#endif
