/**
 * @file shadows.h
 * @brief Public API of the shadows module -- terrain-projected blob shadows
 *        and scorch decals.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 *
 * Owners that carry their own shadow allocate a @ref shadows_state with
 * shadows_AllocState_48785B and call shadows_TickAndProject_487B58 from their
 * render event. Two spawners create self-contained message objects:
 *   - shadows_SpawnStaticDecal_488456    -- decal projected once at a pose.
 *   - shadows_SpawnGroundAnchored_4885F3 -- scorch at a world XZ that fades
 *                                           out over two seconds.
 */
#pragma once

#include <stdint.h>

#include "shadows/shadows_types.h"
#include "math/types.h"       /* math_pose, math_vec3 */
#include "message/message.h"  /* struct message_object, enum message_event_type */

#ifdef __cplusplus
extern "C" {
#endif

struct hal_scene_view;

/**
 * @brief Make sure the HAL material of a shadow texture class exists.
 * @param slotIdx Texture class slot (0..15).
 * @details Loads the pl_crafts/shadows_TM blob when the slot is still 0xFFFF, creates the material of
 *          chunk @p slotIdx and then also every one of slots 9..12 that is still unloaded.
 */
void __cdecl shadows_EnsureMaterialLoaded_487710(int slotIdx);

/**
 * @brief Allocate a blob-shadow state with default shape factors.
 * @param dimX Half-extent along the pose side axis cross(axisY, axisX).
 * @param dimY Half-extent along pose axisX.
 * @param textureClass Shadow texture class; the low 4 bits index shadows_MaterialByClass_704CA0.
 * @return The new state; release it with gsys_free_584960.
 *
 * Original: shadows.c
 */
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);

/**
 * @brief Initialise the render part of a state (scene node, HAL object, quads).
 * @param self State being initialised.
 * @param unusedScale1 Not read.
 * @param unusedScale2 Not read.
 * @param materialId HAL material id applied to all four quads.
 *
 * Original: shadows.c
 */
void __cdecl shadows_InitInterior_487927(struct shadows_state *self,
                                         float unusedScale1,
                                         float unusedScale2,
                                         uint16_t materialId);

/**
 * @brief Per-tick shadow update: land on terrain, occlusion fade, alpha, scene-list insert.
 * @param chainHead Scene-node list head of the view (NULL = no frustum test, no insert).
 * @param camera View camera for the frustum test.
 * @param xform Owner pose; NULL keeps the last landing point.
 * @param self Shadow to update.
 */
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead,
                                           struct hal_scene_view *camera,
                                           math_pose *xform,
                                           struct shadows_state *self);

/**
 * @brief Fill the 3x3 terrain-offset grid of a shadow around its landing point.
 * @param worldPos Landing point.
 * @param self Shadow; dimX/dimY read, gridVertices written.
 * @param xform Owner pose; axisX and axisY are read.
 * @param reserved14 Not read (the caller passes 0.5f).
 * @param reserved18 Not read (the caller passes 0.5f).
 *
 * Original: shadows.c
 */
void __cdecl shadows_ProjectCornersToTerrain_487F49(math_vec3 *worldPos,
                                                    struct shadows_state *self,
                                                    math_pose *xform,
                                                    float reserved14,
                                                    float reserved18);

/**
 * @brief Store one alpha byte into every quad record of a face chain.
 * @param ramp Face-chain header.
 * @param alpha Alpha (0..255).
 *
 * Original: shadows.c
 */
void __cdecl shadows_ApplyRampAlpha_488412(struct shadows_RampHdr *ramp, uint8_t alpha);

/**
 * @brief Spawn a static decal projected once at a pose.
 * @param xform Pose the decal is placed at (read during creation only).
 * @param dimX Half-extent along the side axis.
 * @param dimY Half-extent along axisX.
 * @param textureClass Texture class.
 * @return Message object id.
 */
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform,
                                                 float dimX,
                                                 float dimY,
                                                 uint16_t textureClass);

/**
 * @brief Message handler of the static decal object.
 * @param self Owning message object.
 * @param eventType Message event.
 * @param data Per-event payload.
 * @return 1.
 */
int __cdecl shadows_HandlerStaticDecal_48848F(struct message_object *self,
                                              enum message_event_type eventType,
                                              void *data);

/**
 * @brief Spawn a fading scorch anchored at a world XZ position.
 * @param originX World X.
 * @param originZ World Z.
 * @param dimX Half-extent along the side axis.
 * @param dimY Half-extent along axisX.
 * @param textureClass Texture class.
 * @return Message object id.
 */
uint16_t __cdecl shadows_SpawnGroundAnchored_4885F3(float originX,
                                                    float originZ,
                                                    float dimX,
                                                    float dimY,
                                                    uint16_t textureClass);

/**
 * @brief Message handler of the ground-anchored scorch object.
 * @param self Owning message object.
 * @param eventType Message event.
 * @param data Per-event payload.
 * @return 1.
 */
int __cdecl shadows_HandlerGroundAnchored_488632(struct message_object *self,
                                                 enum message_event_type eventType,
                                                 void *data);

/**
 * @brief Mark every entry of the shadow material cache as not loaded.
 */
void __cdecl shadows_ResetMaterialCache_48882E(void);

/* ------------------------------------------------------------------ */
/*  Module globals                                                     */
/* ------------------------------------------------------------------ */

/** @brief HAL material id per shadow texture class (0xFFFF = not loaded). Original: 0x704CA0. */
extern uint16_t shadows_MaterialByClass_704CA0[14];

#ifdef __cplusplus
}
#endif
