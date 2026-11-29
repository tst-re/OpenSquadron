#pragma once

/**
 * @file aiMovement.h
 * @brief Public API of aiMovement.lib, the AI movement layer of the craft
 *        cluster: the per-tick movement state machine (spline follow, chase
 *        point, patrol box, roam zone), the spline event dispatch, the
 *        spline-follow sway and lean, the forward obstacle scan with its
 *        clearance grid, and the contact sweep.
 *
 * Every function works on the AI block of a craft (aiSys_AiVars, owned by
 * aiSys.lib) by pointer. The header only forward-declares the structures, so
 * libraries that keep their own partial layout mirror of aiSys_AiVars can
 * include it; the full definitions are in aiSys/aiSys_types.h.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\ai\ai_movement.c.
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct aiSys_AiVars;
struct aiSys_SplineDef;
struct aiSys_MoveSplineView;
struct aiSys_ClearanceGrid;
struct aiMovement_spline_event_node;
struct l3d_spline_node;
struct l3d_box_record;

/* ------------------------------------------------------------------ */
/*  Spline follow (movement state 1)                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Start spline following with a full reset of the sway and lean state.
 * @param aiVars AI block of the craft.
 * @param splineDef Path to follow.
 * @param speed Travel speed; progressRate = speed / splineDef->speedReference.
 * @param startProgress Start value, multiplied by progressRate.
 * @param followParamA Offset (0, followParamA * 0.25f, 0) added to the spline point by the tick.
 * @param followParamB Rotation of that offset about pose axis m[3..5], degrees (negated).
 * @param bankGain Bank gain for mathUtility_ComputeSplineFollowOrientation_43D62A.
 * @return 1.
 * @details Calls aiMovement_BeginSplineFollowImpl_403C9B with clearAux = 1 (sway amplitude and timers,
 *          lean quaternion, leanLimitDeg = 360, followParamA/B, refPosition and strafeDistance are
 *          (re)initialised).
 */
char   __cdecl aiMovement_BeginSplineFollow_403C70(struct aiSys_AiVars *aiVars, struct aiSys_SplineDef *splineDef, float speed, float startProgress, float followParamA, float followParamB, float bankGain);
/**
 * @brief Put an AI block into spline-follow mode and initialise moveView.
 * @param aiVars AI block of the craft.
 * @param splineDef Path to follow.
 * @param speed Travel speed (moveView.speed / targetSpeed).
 * @param startProgress Start value, multiplied by progressRate.
 * @param followParamA Offset (0, followParamA * 0.25f, 0) used by the tick (clearAux only).
 * @param followParamB Rotation of that offset, degrees (clearAux only).
 * @param bankGain Stored in moveView.bankGain.
 * @param clearAux Non-zero: full reset; 0: keep sway/lean/follow state.
 * @return 1.
 *
 * Original: ai_movement.c
 */
char   __cdecl aiMovement_BeginSplineFollowImpl_403C9B(struct aiSys_AiVars *aiVars, struct aiSys_SplineDef *splineDef, float speed, float startProgress, float followParamA, float followParamB, float bankGain, char clearAux);
/**
 * @brief Start spline following but keep the sway, lean and follow-offset state.
 * @param aiVars AI block of the craft.
 * @param splineDef Path to follow.
 * @param speed Travel speed; progressRate = speed / splineDef->speedReference.
 * @param startProgress Start value, multiplied by progressRate.
 * @param followParamA Ignored (clearAux = 0).
 * @param followParamB Ignored (clearAux = 0).
 * @param bankGain Bank gain for mathUtility_ComputeSplineFollowOrientation_43D62A.
 * @return 1.
 * @details Calls aiMovement_BeginSplineFollowImpl_403C9B with clearAux = 0: the sway amplitude fields,
 *          moveScratch, leanQuat, leanLimitDeg, followParamA/B, refPosition and strafeDistance keep
 *          their values, so followParamA/B passed here are NOT stored. Used to chain onto another path
 *          without resetting the motion.
 */
char   __cdecl aiMovement_BeginSplineFollowKeepAux_403F93(struct aiSys_AiVars *aiVars, struct aiSys_SplineDef *splineDef, float speed, float startProgress, float followParamA, float followParamB, float bankGain);
/**
 * @brief Set the sway amplitude, sway bank attenuation and lean rate limit of a spline-following craft.
 * @param aiVars AI block of the craft.
 * @param maxVariance Sway amplitude (>= 0).
 * @param scratchField0C Bank attenuation factor of the sway.
 * @param turnLimitDeg Lean rate limit, 0..360 degrees.
 * @return 1, or 0 when not spline-following (nothing written, no asserts).
 *
 * Original: ai_movement.c
 */
char   __cdecl aiMovement_ConfigureSway_403FBE(struct aiSys_AiVars *aiVars, float maxVariance, float scratchField0C, float turnLimitDeg);
/**
 * @brief Start a sideways strafe offset toward a world-space vector (spline follow only).
 * @param aiVars AI block of the craft.
 * @param worldStrafeVec Strafe vector in world space (direction and length).
 */
void   __cdecl aiMovement_RequestStrafeOffset_40406B(struct aiSys_AiVars *aiVars, struct math_vec3 *worldStrafeVec);
/**
 * @brief Per-tick movement dispatcher on aiVars->movementState.
 * @param aiVars AI block of the craft.
 * @param dt Frame time in seconds, forwarded unchanged.
 * @details movementState (u8) - 1 indexes the jump table at 0x40420D (4 entries): 1
 *          AIMOVE_SPLINE_FOLLOW -> aiMovement_TickStateSplineFollow_40421D(aiVars, dt) 2
 *          AIMOVE_CHASE_POINT -> aiMovement_TickStateChasePoint_4069C9(aiVars, dt) 3 AIMOVE_PATROL_BOX
 *          -> aiMovement_TickStatePatrolBox_406FEA(aiVars, dt) 4 AIMOVE_ROAM_ZONE ->
 *          aiMovement_TickStateRoamZone_407AA4(aiVars, dt) 0 (AIMOVE_INACTIVE) and values > 4 do
 *          nothing.
 */
void   __cdecl aiMovement_TickByState_404198(struct aiSys_AiVars *aiVars, float dt);
/**
 * @brief Movement state 1 (spline follow) per-tick handler: hold on the path-switch gate, ramp the
 *        speed, advance along the current spline, chain to the next spline at the end, fire attachment
 *        events, and write position, velocity and basis into the craft xform.
 * @param aiVars AI block in movement state 1 (AIMOVE_SPLINE_FOLLOW).
 * @param dt Frame time in seconds.
 *
 * Original: ai_movement.c
 */
void   __cdecl aiMovement_TickStateSplineFollow_40421D(struct aiSys_AiVars *aiVars, float dt);
/* moveBase is aiVars + 8 (&aiVars->moveView); the original passes the AI block pointer shifted by 8. */
/**
 * @brief Pick the spline that follows the one just finished, from the up to 8 event entries of the
 *        current aiSys_SplineDef.
 * @param aiVars AI block (destroyOnDeathFlag, flag lookup).
 * @param moveBase aiVars + 8 (&aiVars->moveView).
 * @return 1 when nextSplineDef is set (jump or repeat), 0 for type 6 (path ends).
 */
char   __cdecl aiMovement_DispatchSplineEvents_405339(struct aiSys_AiVars *aiVars, struct aiSys_MoveSplineView *moveBase);
/**
 * @brief Read a mission game-system flag as 0/1, with flag 0 always set.
 * @param aiVars Unused.
 * @param flagIdx Flag index, 0..128.
 * @return 1 when the flag is set or flagIdx is 0, else 0.
 * @details Assert "flag >= 0" at line 223, continues. flagIdx == 0 returns 1; flagIdx > 128 returns 0
 *          (via ai_null_401711); otherwise mission_GameSystemFlags_70547F[flagIdx] != 0. A negative
 *          index (after the assert) is read from the table unchecked.
 *
 * Original: ai_movement.c
 */
char   __cdecl aiMovement_GetGameSystemFlag_40572E(struct aiSys_AiVars *aiVars, int flagIdx);
/* splineCursorAlias is aiVars + 8 (&aiVars->moveView), as for aiMovement_DispatchSplineEvents_405339. */
/**
 * @brief Apply the spline-follow sway (vertical bob and heading wobble) and lean the craft into its
 *        change of motion.
 * @param aiVars AI block (not read).
 * @param splineCursorAlias &aiVars->moveView (aiVars + 8).
 * @param axes Craft pose, modified in place.
 * @param dt Frame time in seconds (timers and amplitude ramp only).
 *
 * Original: ai_movement.c
 */
void   __cdecl aiMovement_ApplySwayAndLean_405788(struct aiSys_AiVars *aiVars, struct aiSys_MoveSplineView *splineCursorAlias, math_matrix4x3 *axes, float dt);
/**
 * @brief Run one spline attachment node (aiMovement_spline_event_node) reached by the spline-follow
 *        tick: test its gate, apply its effects, then act on its opcode.
 * @param aiVars AI block of the craft on the spline.
 * @param eventEntry Attachment node from l3d_LevelData_704040->splines[].
 * @return 1 for opcode 0x4E, 0 otherwise (also when the gate fails).
 *
 * Original: ai_movement.c
 */
char   __cdecl aiMovement_HandleSplineEvent_406104(struct aiSys_AiVars *aiVars, struct aiMovement_spline_event_node *eventEntry);
/**
 * @brief Arm a delayed or condition-gated path switch on a spline-following craft.
 * @param aiVars AI block of the craft.
 * @param delay Delay in seconds.
 * @param flagIdx Mission flag index of the condition.
 * @param flagValue Required flag value.
 * @param counterIdx Mission counter index of the condition.
 * @param counterThreshold Counter threshold.
 * @return 1, or 0 when not spline-following (callers ignore it).
 * @details Only in AIMOVE_SPLINE_FOLLOW. Stores pathSwitchDelay = delay (float seconds),
 *          pathSwitchFlagIdx / pathSwitchFlagValue / pathSwitchCounterIdx (u8) and
 *          pathSwitchCounterThreshold (int). The spline tick (aiMovement_TickStateSplineFollow_40421D)
 *          holds the path while the delay or the mission flag / counter condition is pending.
 */
char   __cdecl aiMovement_RequestPathSwitch_40667C(struct aiSys_AiVars *aiVars, float delay, uint8_t flagIdx, uint8_t flagValue, uint8_t counterIdx, int counterThreshold);
/**
 * @brief Set, then clear, bits of aiVars->modeFlags272.
 * @param aiVars AI block of the craft.
 * @param setMask Bits to set.
 * @param clearMask Bits to clear.
 * @details modeFlags272 = (modeFlags272 | setMask) & ~clearMask; a bit present in both masks ends
 *          cleared. Readers of the bits: 0x1, 0x2 and 0x8 (basis levelled against world up) the spline
 *          tick; 0x4 terrain-stick (spline, chase and patrol ticks); 0x10 smoothed height and normal
 *          query (spline tick); 0x20 blocks spline events 0x1B, 0x1C and 0x22
 *          (aiMovement_HandleSplineEvent_406104); 0x40 and 0x80 aiMovement_ScanForwardObstacles_408F2A.
 */
void   __cdecl aiMovement_SetClearModeFlags_4066DC(struct aiSys_AiVars *aiVars, int16_t setMask, int16_t clearMask);
/**
 * @brief Complete the spline-follow roll transition at once (rollRate = 0, rollPhase = 1.0f).
 * @param aiVars AI block of the craft.
 * @details Only in AIMOVE_SPLINE_FOLLOW. The spline tick rotates the pose axes by acos(cos(rollPhase *
 *          pi)) * 57.29578 / 2 degrees (= rollPhase * 90) about cross(m[6..8], m[3..5]), sign from
 *          splineDef->bankDirFlag, and spline event 0x23 ("nupf->Time > 0.0f") starts the transition
 *          with rate +-1 / time. Phase 1.0 with rate 0 leaves the craft fully rolled. The speed ramp is
 *          not touched.
 */
void   __cdecl aiMovement_CompleteRollTransition_40671A(struct aiSys_AiVars *aiVars);
/**
 * @brief Request a speed change on a spline-following craft, immediate or ramped.
 * @param aiVars AI block of the craft.
 * @param speedMultiplier Factor (isMultiplier == 1) or absolute speed.
 * @param minSpeed Lower bound for the target speed.
 * @param transitionTime Ramp time in seconds; <= 0 switches at once.
 * @param isMultiplier 1: relative to the current speed; other: absolute.
 * @details Only in AIMOVE_SPLINE_FOLLOW: targetSpeed = isMultiplier == 1 ? speed * speedMultiplier :
 *          speedMultiplier; targetSpeed < minSpeed (or NaN) -> minSpeed; rampStartSpeed = speed;
 *          speedDelta = targetSpeed - speed. If speedDelta != 0 (NaN counts as 0): rampPhase = 0 and
 *          either rampRate = 1.0f / transitionTime (transitionTime > 0) or, for <= 0 or NaN, speed =
 *          targetSpeed and progressRate = speed / splineDef->speedReference. With speedDelta == 0
 *          rampPhase and rampRate are left unchanged.
 */
void   __cdecl aiMovement_RequestSpeedChange_406749(struct aiSys_AiVars *aiVars, float speedMultiplier, float minSpeed, float transitionTime, char isMultiplier);
/**
 * @brief Return the current travel speed of the movement mode.
 * @param aiVars AI block of the craft.
 * @return Speed in world units per second.
 */
double __cdecl aiMovement_GetCurrentSpeed_406830(struct aiSys_AiVars *aiVars);
/**
 * @brief Set movementState = AIMOVE_INACTIVE; nothing else is changed.
 * @param aiVars AI block of the craft.
 * @details aiMovement_TickByState_404198 then does nothing for the craft.
 */
void   __cdecl aiMovement_SetStateInactive_406874(struct aiSys_AiVars *aiVars);
/**
 * @brief Set the terrain clearance of a spline-following craft (moveView.groundClearance, aiVars +
 *        0x40).
 * @param aiVars AI block of the craft.
 * @param newValue New clearance.
 * @return Previous value, or 0 when not spline-following (nothing written).
 * @details Only in AIMOVE_SPLINE_FOLLOW. In terrain-stick mode (modeFlags272 & 4) the spline tick
 *          places the craft at y = ground height - groundClearance * 0.25f (Y-down: above the ground).
 *          All callers discard the result.
 */
float  __cdecl aiMovement_SetSplineFollowField64_406883(struct aiSys_AiVars *aiVars, float newValue);

/* ------------------------------------------------------------------ */
/*  Chase point (state 2) and patrol box (state 3)                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Enter movement state 2 (chase point): wander inside the sphere of a kind-7 level node.
 * @param aiVars AI state of the craft (craftMsgId selects the pose).
 * @param targetNode Kind-7 level node: position is the sphere centre, radius the sphere radius.
 * @param speed Forward speed (world units per second; velocity = axisX * speed each tick).
 * @param turnRate Turn rate in degrees per 1/30 s (the tick turns at most turnRate * 30 * dt deg).
 * @return 1 always.
 * @details Sets aiVars->movementState = AIMOVE_CHASE_POINT and initialises the aiSys_MoveChaseView at
 *          &aiVars->moveView: steerDir = current craft axisX, turnRateBase = activeTurnRate = turnRate,
 *          speed = speed, targetNode = targetNode, turning = turnDone = 0, wander timer, wander angle
 *          base/spread, wander interval base/spread and wander turn rate = 0 (an interval base of 0
 *          disables wandering until aiMovement_UpdateChasePointParams_40696B sets it).
 */
char __cdecl aiMovement_BeginStateChasePoint_4068B7(struct aiSys_AiVars *aiVars, struct l3d_spline_node *targetNode, float speed, float turnRate);
/**
 * @brief Set the wander parameters of a craft in movement state 2 (chase point).
 * @param aiVars AI state of the craft.
 * @param wanderIntervalBase Minimum seconds between wander turns; 0 disables wandering.
 * @param wanderIntervalSpread Extra random seconds, |(r - 64) * spread / 64| with r = rand() & 0x7F.
 * @param wanderAngleBase Minimum wander yaw in degrees.
 * @param wanderAngleSpread Extra random yaw in degrees, same formula as the interval.
 * @param wanderTurnRate Turn rate (deg per 1/30 s) used while a wander turn is executed.
 * @return 1 when the craft is in state 2, else 0.
 * @details Returns 0 without writing when aiVars->movementState is not AIMOVE_CHASE_POINT. Otherwise
 *          wander timer = 0 (the first wander fires on the next tick inside the sphere) and the five
 *          parameters are stored.
 */
char __cdecl aiMovement_UpdateChasePointParams_40696B(struct aiSys_AiVars *aiVars, float wanderIntervalBase, float wanderIntervalSpread, float wanderAngleBase, float wanderAngleSpread, float wanderTurnRate);
/**
 * @brief Per-tick handler of movement state 2 (chase point): keep the craft inside a node sphere.
 * @param aiVars AI state of the craft.
 * @param dt Frame time in seconds.
 */
void __cdecl aiMovement_TickStateChasePoint_4069C9(struct aiSys_AiVars *aiVars, float dt);
/**
 * @brief Enter movement state 3 (patrol box): wander inside a kind-6 corner-anchored level box.
 * @param aiVars AI state of the craft.
 * @param box Kind-6 box: minCorner and full size (x and z are used).
 * @param speed Forward speed (world units per second).
 * @param turnRate Turn rate in degrees per 1/30 s.
 * @return 1 always.
 * @details Same body as aiMovement_BeginStateChasePoint_4068B7 except movementState =
 *          AIMOVE_PATROL_BOX: steerDir = current axisX, turnRateBase = activeTurnRate = turnRate,
 *          speed, box, turning / turnDone and all wander fields cleared (wandering disabled until
 *          aiMovement_UpdatePatrolBoxParams_406F8C).
 */
char __cdecl aiMovement_BeginStatePatrolBox_406ED8(struct aiSys_AiVars *aiVars, struct l3d_box_record *box, float speed, float turnRate);
/**
 * @brief Set the wander parameters of a craft in movement state 3 (patrol box).
 * @param aiVars AI state of the craft.
 * @param wanderIntervalBase Minimum seconds between wander turns; 0 disables wandering.
 * @param wanderIntervalSpread Extra random seconds (|(r - 64) * spread / 64|, r = rand() & 0x7F).
 * @param wanderAngleBase Minimum wander yaw in degrees.
 * @param wanderAngleSpread Extra random yaw in degrees.
 * @param wanderTurnRate Turn rate (deg per 1/30 s) used for wander turns.
 * @return 1 when the craft is in state 3, else 0.
 * @details Same body as aiMovement_UpdateChasePointParams_40696B with the gate movementState ==
 *          AIMOVE_PATROL_BOX: wander timer = 0 and the five parameters stored.
 */
char __cdecl aiMovement_UpdatePatrolBoxParams_406F8C(struct aiSys_AiVars *aiVars, float wanderIntervalBase, float wanderIntervalSpread, float wanderAngleBase, float wanderAngleSpread, float wanderTurnRate);
/**
 * @brief Per-tick handler of movement state 3 (patrol box): keep the craft inside a level box (XZ).
 * @param aiVars AI state of the craft.
 * @param dt Frame time in seconds.
 */
void __cdecl aiMovement_TickStatePatrolBox_406FEA(struct aiSys_AiVars *aiVars, float dt);

/* ------------------------------------------------------------------ */
/*  Roam zone (state 4), forward obstacle scan, contact sweep          */
/* ------------------------------------------------------------------ */

/**
 * @brief Enter movement state 4 (roam zone): roam inside a named L3D zone box.
 * @param aiVars AI block of the craft.
 * @param zoneBoxName L3D box name of the zone; an empty string selects no zone.
 * @param initialSpeed Cruise and start speed (units per second).
 * @param maxTurnDeg Turn-rate limit in degrees per second, clamped to [10, 180].
 * @param agressiveness 0..10: shortens the obstacle scan range and the evade reach, raises the turn
 *       rate toward a player behind.
 * @return 1 always.
 */
char __cdecl aiMovement_BeginStateRoamZone_407690(struct aiSys_AiVars *aiVars, char *zoneBoxName, float initialSpeed, float maxTurnDeg, int agressiveness);
/**
 * @brief Movement state 4 (roam zone) tick: obstacle evasion, zone containment, player pursuit, speed
 *        ramp, steering and banking.
 * @param aiVars AI block of the craft (movementState AIMOVE_ROAM_ZONE).
 * @param dt Frame time in seconds.
 */
void __cdecl aiMovement_TickStateRoamZone_407AA4(struct aiSys_AiVars *aiVars, float dt);
/**
 * @brief Forward obstacle scan for the roam-zone state: fill the clearance grid and the forward object
 *        hit id.
 * @param aiVars AI block of a roam-zone craft.
 *
 * Original: ai_movement.c
 */
void __cdecl aiMovement_ScanForwardObstacles_408F2A(struct aiSys_AiVars *aiVars);
/**
 * @brief Estimate the clearance-grid cells around a hit level probe from the hit surface normal.
 * @param mode Probe that hit: 0 = row 3, 1 = row 1, 2 = row 5; any other value writes nothing.
 * @param targetDir Hit vector in the craft-local frame (only x and z are read).
 * @param distance Hit distance of the probe (divisor; 0 gives inf/NaN).
 * @param clearanceGrid Roam-mode clearance grid.
 *
 * Original: ai_movement.c
 */
void __cdecl aiMovement_EstimateClearanceA_409A08(int mode, struct math_vec3 *targetDir, float distance, struct aiSys_ClearanceGrid *clearanceGrid);
/**
 * @brief Estimate the clearance-grid cells next to a hit pitched (column 2) probe from the hit surface
 *        normal.
 * @param mode Probe that hit: 0 = row 3, 1 = row 1, 2 = row 5; any other value writes nothing.
 * @param targetDir Hit vector in the craft-local frame (only x and z are read).
 * @param distance Hit distance of the probe (divisor).
 * @param clearanceGrid Roam-mode clearance grid.
 * @details Grid layout as in aiMovement_EstimateClearanceA_409A08.
 *
 * Original: ai_movement.c
 */
void __cdecl aiMovement_EstimateClearanceB_409FF0(int mode, struct math_vec3 *targetDir, float distance, struct aiSys_ClearanceGrid *clearanceGrid);
/**
 * @brief Pick an avoidance direction from the roam-mode clearance grid; returns a 9-way code plus pitch
 *        / yaw offsets.
 * @param aiVars Roam-mode AI block.
 * @param unused Not read (the caller passes the bits of its dt).
 * @param outX Receives the pitch offset in degrees.
 * @param outY Receives the yaw offset in degrees.
 * @return Direction code 0..8; 8 = keep heading.
 * @details Grid: row r = yaw (r - 3) * coneFullAngleDeg / 3, column 0 / 1 / 2 = pitch +sweep / level /
 *          -sweep; cell distance = byte / 255 * maxScanDistance.
 *
 * Original: ai_movement.c
 */
int  __cdecl aiMovement_PickClearDirection_40A37C(struct aiSys_AiVars *aiVars, int unused, float *outX, float *outY);
/**
 * @brief Sweep the craft along its velocity for maxDistance time; shove the first craft hit and
 *        optionally send it a HIT.
 * @param aiVars AI block of the moving craft.
 * @param maxDistance Sweep time applied to the pose velocity.
 * @param damageAmount Damage sent in the HIT payload (low 16 bits); 0 = shove only.
 * @return 1 when a craft was hit, else 0.
 */
char __cdecl aiMovement_SweepShoveFirstCraft_40AA5C(struct aiSys_AiVars *aiVars, float maxDistance, int damageAmount);

#ifdef __cplusplus
}
#endif
