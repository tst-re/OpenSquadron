#pragma once

/**
 * @file sky.h
 * @brief Public API for sky.lib -- the per-level sky dome / cloud / moon
 *        rendering subsystem.
 *
 * Original module: Sky.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;                /* mirrored in sky_internal.h */
struct sky_State;                     /* mirrored in sky_internal.h */
struct hal_scene_view;                   /* mirrored in sky_internal.h */
struct object_part;                   /* mirrored in sky_internal.h */
struct game_mission_render_payload;   /* mirrored in sky_internal.h */

/**
 * @brief L3DP message handler for the per-level sky: dome, sun / moons and, on level 10, the clouds.
 * @param self Owning message_object.
 * @param eventType MSG_EVENT_INIT / MSG_EVENT_DESTROY / MSG_EVENT_RENDER.
 * @param data Event payload: a game_mission_render_payload for RENDER. Typed void * because the message
 *       layer registers every handler with that signature.
 * @return Always 1.
 * @details 3 events: INIT / DESTROY / RENDER. Per-level state (sky_State, 0xD94 = 3476 B) lives at
 *          self->vars. INIT allocates the state buffer, loads the level's sky dome model, builds the 16
 *          dome segments, creates the per-level sun / moon instances and caches the sun direction.
 *          RENDER places the dome and the moons relative to the camera, dispatches sky_UpdateClouds
 *          (level 10 only), sky_RotateDomeRenderList and sky_RenderHorizonOverlay.
 *
 * Original: Sky.c
 */
int __cdecl sky_HandleMessage_4CC990(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Allocate and initialise the Taloraan (level 10) cloud state.
 * @param sv The sky_State (sv->cloudData gets assigned).
 * @details Allocates a sky_CloudState (0x2690 B), stores it in sv->cloudData and sets up 50 render
 *          parts, 14 cloud template meshes (7 materials x 2 tints) and 4 cloud layers.
 *
 * Original: Sky.c
 */
void __cdecl sky_InitClouds_4CD254(struct sky_State *sv);

/**
 * @brief Per-frame update and render submission of the Taloraan cloud layers.
 * @param renderListHead Head pointer of the render-part list (LIFO).
 * @param camera Active view camera (for frustum culling).
 * @param sv sky_State (sv->cloudData is the sky_CloudState).
 * @param cameraMatrix Camera compact transform (axisX is the view direction).
 * @param cameraPos Camera world position.
 * @details Scrolls the four layers, picks tile types, culls the 4x4 tile grid of each layer against the
 *          view frustum and pushes the visible tiles (at most 50) on the render list.
 *
 * Original: Sky.c
 */
void __cdecl sky_UpdateClouds_4CD807(struct object_part **renderListHead, struct hal_scene_view *camera,
                                     struct sky_State *sv, math_pose *cameraMatrix,
                                     math_vec3 *cameraPos);

/**
 * @brief Build the 16 sky-dome segments from the sky HOB model.
 * @param sv sky_State (segments, segPrims, horizonPackets, horizonVerts are filled in).
 * @details Sorts the model faces into 8 azimuth octants (segments 0..7), generates a horizon skirt for
 *          each octant (segments 8..15, empty on level 10) and stores the horizon height / radius.
 *
 * Original: Sky.c
 */
void __cdecl sky_BuildDomeGeometry_4CDF16(struct sky_State *sv);

/**
 * @brief Relink the dome segments into a render chain that holds only the octants facing the camera (5
 *        of 8, or all 8 when looking steeply up or down).
 * @param cameraMatrix Camera compact transform (axisX is the view direction).
 * @param sv sky_State (sv->segments links are rewritten).
 *
 * Original: Sky.c
 */
void __cdecl sky_RotateDomeRenderList_4CE8D0(math_pose *cameraMatrix, struct sky_State *sv);

/**
 * @brief Compute the offset of a sky body (sun / moon) on the sky dome.
 * @param out Output offset from the camera.
 * @param divisor Elevation divisor (smaller = steeper elevation angle).
 * @param pitchDeg X-axis rotation (degrees).
 * @param yawDeg Y-axis rotation (degrees).
 * @param rollDeg Z-axis rotation (degrees).
 * @details The body sits towards the sun horizontally (the negated light direction) at the elevation
 *          atan(1 / divisor) above the horizon, on a sphere of radius 18, rotated by the given Euler
 *          angles.
 *
 * Original: Sky.c
 */
void __cdecl sky_ComputeMoonDirection_4CEA38(math_vec3 *out, float divisor, float pitchDeg, float yawDeg, float rollDeg);

/**
 * @brief Add the screen rectangles that must be cleared around the dome's horizon to the viewport's
 *        clip-region list.
 * @param payload Render payload (camera and clipRegionList).
 * @param sv sky_State (horizon height / radius, dome scale, dome instance position).
 * @param cameraXform Camera compact transform (axisX is the view direction).
 *
 * Original: Sky.c
 */
void __cdecl sky_RenderHorizonOverlay_4CEB01(struct game_mission_render_payload *payload, struct sky_State *sv,
                                             math_pose *cameraXform);

#ifdef __cplusplus
}
#endif
