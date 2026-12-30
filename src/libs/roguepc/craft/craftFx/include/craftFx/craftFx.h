#pragma once

/**
 * @file craftFx.h
 * @brief Public API for craftFx.lib -- the per-craft glass-glint, vapor and
 *        engine-flicker effects (child message-object of each flyable craft).
 *
 * Original module: craft_fx.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;          /* mirrored in craftFx_internal.h */
struct craftFx_state;           /* mirrored in craftFx_internal.h */
struct object_instance_hdr;     /* mirrored in craftFx_internal.h */
struct object_simple_instance;  /* mirrored in craftFx_internal.h */
struct hob_meshdef0;            /* mirrored in craftFx_internal.h */
struct hob_vertex;              /* mirrored in craftFx_internal.h */

/**
 * @brief Load a texture-record resource, register it as a HAL material and latch the index in
 *        craftFx_NewMatIdx_70815C.
 * @param path Resource name in the DATA resource set.
 * @return Material index from hal_CreateMaterial (0xFFFF on failure).
 * @details A file that is missing, cannot be read or is damaged ends the program (halHelper_LoadTexChunks).
 */
uint16_t __cdecl craftFx_LoadMaterialFromPath_414850(char *path);

/**
 * @brief Write per-vertex view-direction texture coordinates into the prim blocks of a glow mesh batch.
 * @param batch Mesh batch.
 * @param m Object matrix (instance part0.matrix).
 * @param cameraOrigin Eye point in the space of m's output.
 */
void __cdecl craftFx_TransformGlowVerts_414948(struct hob_meshdef0 *batch, math_matrix4x3 *m,
                                               math_vec3 *cameraOrigin);

/**
 * @brief Write per-vertex reflected view-direction texture coordinates into the prim blocks of a vapor
 *        mesh batch.
 * @param batch Mesh batch.
 * @param m Object matrix (instance part0.matrix).
 * @param cameraOrigin Eye point in the space of m's output.
 */
void __cdecl craftFx_TransformVaporVerts_414C25(struct hob_meshdef0 *batch, math_matrix4x3 *m,
                                                math_vec3 *cameraOrigin);

/**
 * @brief Write z = srcVerts[i].z - rand() % range into dstVerts[i] until the first source vertex with z
 *        - srcVerts[0].z >= 16.
 * @param dstVerts Vertices whose z is rewritten.
 * @param srcVerts Unmodified copy of the same vertices.
 * @param range Random range (> 0; 0 faults on the divide).
 */
void __cdecl craftFx_JitterVertexZ_414EA1(struct hob_vertex *dstVerts, struct hob_vertex *srcVerts,
                                          uint16_t range);

/**
 * @brief Initialise a craftFx_state from a craft model instance (craft type, mesh entries, engine
 *        vertex copies, glow ramp).
 * @param instance Craft model instance (modelData->name selects the craft type).
 * @param fx 0x34-byte state to fill.
 * @param msgObjId Message object id of the owner; not read.
 */
void __cdecl craftFx_InitState_414F04(struct object_instance_hdr *instance, struct craftFx_state *fx,
                                      uint16_t msgObjId);

/**
 * @brief Free the two eng_vert vertex copies of a craftFx_state (the state block itself is not freed).
 * @param fx State filled by craftFx_InitState_414F04.
 */
void __cdecl craftFx_FreeBuffers_4153AE(struct craftFx_state *fx);

/**
 * @brief Per-frame update of a craft's glass glint, vapor and engine meshes.
 * @param fx craftFx_state of the craft.
 * @param cameraOrigin World-space eye point.
 * @param speed Craft speed (drives the engine flicker range).
 */
void __cdecl craftFx_TickGlowAndVapor_4153E0(struct craftFx_state *fx, math_vec3 *cameraOrigin, float speed);

/**
 * @brief Allocate and initialise a craftFx_state for a craft instance.
 * @param instance Craft model instance.
 * @return New state, or NULL when the allocation fails.
 */
struct craftFx_state *__cdecl craftFx_AllocState_4155AD(struct object_simple_instance *instance);

/**
 * @brief Message handler of the per-craft glow / vapor child object.
 * @param obj Child message object (obj->vars is the craftFx_state).
 * @param eventType Message event id (INIT 1, DESTROY 2, RENDER 4).
 * @param data INIT: const uint16_t * parent craft message Id; unused otherwise.
 * @return Always 1.
 */
int __cdecl craftFx_GlowEmitterHandler_4155DF(struct message_object *obj, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
