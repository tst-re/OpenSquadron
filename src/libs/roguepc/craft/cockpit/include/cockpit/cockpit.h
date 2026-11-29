#pragma once

/**
 * @file cockpit.h
 * @brief Public API for cockpit.lib -- the player craft cockpit model: collision
 *        sway kick, the cockpit message handler, the blinking dashboard lamp
 *        quads, mesh lookup / transform copy-out for the HUD modules, the
 *        cockpit-pass near/far clip planes and the damage-shake timer mirror.
 *
 * cockpit is mutually coupled with craft / camera / radar / score (they call
 * cockpit_*, cockpit calls craft / camera / score code), so those callees are
 * declared @c extern in the internal header and resolve at the final EXE link.
 * Only math.lib is a ProjectReference.
 *
 * Original source file: cockpit.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module types consumers pass by pointer. */
struct craft_state;                  /* defined in craft/craft.h */
struct message_object;               /* mirrored in cockpit_internal.h */
struct cockpit_state;                /* defined in cockpit_internal.h */
struct object_mesh_dir_entry;        /* mirrored in cockpit_internal.h */
enum message_event_type;             /* cross-module enum (message/message.h) */

/* ================================================================== */
/*  Public data                                                       */
/* ================================================================== */

/**
 * @brief Cockpit model resource key per selected craft index (0..8):
 *        c_xwg c_ywg c_awg c_vwg c_spdr c_fal c_tie c_t16 c_kolsch.
 *        Also read by gameLoop (player craft model preload).
 */
extern char *cockpit_PerCraftAssetKey_5E8D48[9];

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Nudge the player's cockpit sway offset after a craft hit.
 * @param cv Player craft state (worldSlot, xform.axisX, xform.axisY).
 * @param contactDir Unit vector from the impact point to the craft.
 *
 * Original: cockpit.c
 */
void __cdecl cockpit_ApplyCollisionShake_40D660(struct craft_state *cv, math_vec3 *contactDir);

/**
 * @brief Message handler of the player cockpit object (INIT / DESTROY / TICK / RENDER).
 * @param obj Owning message object; obj->vars is the cockpit_state.
 * @param eventId Message event (low 16 bits used).
 * @param payload Per-event payload.
 * @return Always 1.
 *
 * Original: cockpit.c
 */
int __cdecl cockpit_HandleMessage_40D762(struct message_object *obj, enum message_event_type eventId, void *payload);

/**
 * @brief Bind the per-craft dashboard lamp quads of the cockpit model.
 * @param ckpt Cockpit state being initialised.
 * @param craftAssetIdx Row of cockpit_MeshNameDispatch_5E9080 (0..8).
 *
 * Original: cockpit.c
 */
void __cdecl cockpit_BindCraftMeshes_40DF80(struct cockpit_state *ckpt, uint8_t craftAssetIdx);

/**
 * @brief Per-frame blink animation of the dashboard lamp quads.
 * @param ckpt Cockpit state.
 * @param craftAssetIdx Row of cockpit_MeshNameDispatch_5E9080 (0..8).
 * @param dt Frame time in seconds.
 *
 * Original: cockpit.c
 */
void __cdecl cockpit_TickCraftMeshes_40E09D(struct cockpit_state *ckpt, uint8_t craftAssetIdx, float dt);

/**
 * @brief Find a named mesh in the active cockpit model instance.
 * @param meshName Mesh name in the cockpit HOB.
 * @return Mesh directory entry, or NULL when not present.
 *
 * Original: cockpit.c
 */
struct object_mesh_dir_entry *__cdecl cockpit_LookupMesh_40E33A(const char *meshName);

/**
 * @brief Copy the cockpit model instance transform (part0.matrix).
 * @param outMatrix Receives the 48-byte matrix.
 */
void __cdecl cockpit_CopyMeshTransform_40E354(math_matrix4x3 *outMatrix);

/**
 * @brief Return the near/far clip planes used for the cockpit 3D pass.
 * @param outNearClip Receives the near clip distance.
 * @param outFarClip Receives the far clip distance.
 */
void __cdecl cockpit_GetClipPlanes_40E371(float *outNearClip, float *outFarClip);

/**
 * @brief Return the cockpit damage-shake timer mirror.
 * @return cockpit_DamageShakeTimer_645A40 in seconds (x87 return value).
 */
double __cdecl cockpit_GetDamageShakeTimer_40E438(void);

#ifdef __cplusplus
}
#endif
