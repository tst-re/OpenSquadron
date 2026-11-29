#pragma once

/**
 * @file falcon.h
 * @brief Public API for falcon.lib -- the Millennium Falcon flyable-craft
 *        driver (craft type 5).
 *
 * Original module: falcon.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum message_event_type;             /* defined in message/message.h */
struct falcon_vars;                  /* defined in falcon_internal.h */
struct message_object;               /* defined in message/message.h */
struct object_part;                  /* defined in object/object_types.h */
struct hob_node;                     /* defined in object/object_types.h */
struct craft_state;                  /* defined in craft/craft.h */

/**
 * @brief Begin a Millennium Falcon player session (flight model, health, laser timing, turret rig).
 * @param fv Per-craft falcon_vars.
 * @param cv_slot Index into world_CraftSlots_704D40.
 * @param initStateFlags Initial craft_state.stateFlags.
 */
void __cdecl falcon_BeginSession_416690(struct falcon_vars *fv, int cv_slot, int16_t initStateFlags);

/**
 * @brief Per-frame Falcon flight tick (throttle band, speed slew, trail FX, integration, chase camera).
 * @param fv Per-craft falcon_vars.
 * @param dt Frame time step.
 */
void __cdecl falcon_TickFlight_41692F(struct falcon_vars *fv, float dt);

/**
 * @brief Fire a twin laser volley from anchor "a_b" or "c_d".
 * @param fv Per-craft falcon_vars.
 * @param anchorIdx Index into falcon_LaserAnchorTable_5E9740 (0 or 1).
 */
void __cdecl falcon_FireLasers_416D5E(struct falcon_vars *fv, uint8_t anchorIdx);

/**
 * @brief Slew an angle toward a target at 70 deg/s along the shorter arc.
 * @param currentDeg Current angle, degrees.
 * @param targetDeg Target angle, degrees.
 * @param dt Frame time step.
 * @return The new angle, degrees.
 */
double __cdecl falcon_SmoothAngleToward_416E8A(float currentDeg, float targetDeg, float dt);

/**
 * @brief Resolve the four turret parts, compose both turret base transforms and reset the turret aim
 *        state.
 * @param cv Craft state (cv->inst is searched).
 * @param fv Per-craft falcon_vars receiving the part pointers.
 *
 * Original: falcon.c
 */
void __cdecl falcon_BindGunNodes_416F79(struct craft_state *cv, struct falcon_vars *fv);

/**
 * @brief Compose the product of the parent-part matrices above startNode, stopping at stopNode
 *        (exclusive) or at the root.
 * @param m Output matrix (starts as identity).
 * @param startNode Part whose ancestors are composed.
 * @param stopNode Part where the walk stops.
 *
 * Original: falcon.c
 */
void __cdecl falcon_ComposeParentChainTransform_4171EB(math_matrix4x3 *m, struct object_part *startNode, struct object_part *stopNode);

/**
 * @brief Per-frame aim solver for both Falcon turrets.
 * @param cv Craft state.
 * @param fv Per-craft falcon_vars.
 * @param dt Frame time step.
 */
void __cdecl falcon_AimTurrets_417244(struct craft_state *cv, struct falcon_vars *fv, float dt);

/**
 * @brief Rebuild a turret part's local matrix from its rest node plus a rotation about Y (rotateAxis 0)
 *        or X (rotateAxis 1).
 * @param gunNode Instance part whose matrix is written.
 * @param gunRefNode HOB rest node supplying translate / scale / quat.
 * @param degrees Rotation angle, degrees.
 * @param rotateAxis 0 = Y, 1 = X, other = no rotation.
 *
 * Original: falcon.c
 */
void __cdecl falcon_ComposeGunNodeTransform_417542(struct object_part *gunNode, struct hob_node *gunRefNode, float degrees, uint8_t rotateAxis);

/**
 * @brief Per-frame Falcon weapons tick (laser volley, secondary weapon, fire mode key), turret aim and
 *        trail tick.
 * @param fv Per-craft falcon_vars.
 * @param dt Frame time step.
 */
void __cdecl falcon_TickTurretAndSecondary_4176C6(struct falcon_vars *fv, float dt);

/**
 * @brief Millennium Falcon player-craft message handler.
 * @param message Owning message object.
 * @param eventType Event code.
 * @param data Event payload.
 * @return Always 1.
 *
 * Original: falcon.c
 */
int __cdecl falcon_HandleMessage_41787F(struct message_object *message, enum message_event_type eventType, void *data);

#ifdef __cplusplus
}
#endif
