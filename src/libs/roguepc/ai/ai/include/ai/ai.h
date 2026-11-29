#pragma once

/**
 * @file ai.h
 * @brief Public API of ai.lib, the shared AI helper layer used by every AI
 *        driven entity: hit points per difficulty, cone and angle geometry,
 *        the pipe-string tokeniser, level object slot release, faction, the
 *        aim-lock target search, the two timed behaviour-callback slots,
 *        projectile spawn and aim helpers, and the category raycasts.
 *
 * The per-craft AI state (aiSys_AiVars) is owned by aiSys.lib and only passed
 * by pointer here; this header needs forward declarations only. The
 * spline-follow entry points (0x403C70..0x403FBE) belong to aiMovement.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\ai\ai.c.
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Forward declarations                                               */
/* ================================================================== */

struct message_object;
struct aiSys_AiVars;
struct aiSys_AimLockState;
struct aiSys_CandidateListState;
struct ai_behavior_callback_slot;
struct ai_event7_relay_payload;
struct ai_MultiCategorySearch;
struct l3d_object_def_header;
struct worldObjects_game_event;

/** @brief Projectile type passed to weapons_SpawnProjectile_4C3D33.
 *         Original: weapons_ProjectileType. */
enum weapons_ProjectileType
{
    WPN_TYPE_LASER_BASIC        = 0x0,
    WPN_TYPE_LASER_BASIC_HOMING = 0x1,
    WPN_TYPE_LASER_VARIANT_2    = 0x2,
    WPN_TYPE_LASER_VARIANT_3    = 0x3,
    WPN_TYPE_LASER_VARIANT_4    = 0x4,
    WPN_TYPE_LASER_VARIANT_5    = 0x5,
    WPN_TYPE_LASER_HEAVY        = 0x6,
    WPN_TYPE_BOMB_FAST          = 0x8,
    WPN_TYPE_BOMB_HEAVY         = 0x9,
    WPN_TYPE_MISSILE_FAST       = 0xA,
    WPN_TYPE_MISSILE_HEAVY      = 0xB,
    WPN_TYPE_ION_CANNON         = 0xC,
    WPN_TYPE_PROTON_TORP        = 0xD,
    WPN_TYPE_CLUSTER_MISSILE    = 0xE,
};

/* ================================================================== */
/*  Public API (ai.c)                                                  */
/* ================================================================== */

/* --- hit points per difficulty --- */
/**
 * @brief Bind an AI craft's per-difficulty hit points and record their maximum.
 * @param aiVars AI state of the craft.
 * @param paramArray Per-difficulty hit-point array (signed values).
 * @param def Level object def header; unused in forced mode.
 * @return paramArray[game_DifficultyIndex_705508].
 * @details Forced mode (aiVars->forcedOverrideFlag423 != 0, generator-spawned craft): hitPointsRef
 *          receives the value paramArray[difficulty] itself (the field is used as a plain 32-bit int)
 *          and maxHitPoints the same value; def is not read. Normal mode: hitPointsRef = paramArray
 *          (damage persists in the level def); def->objCfg.maxHitPoints is filled from
 *          paramArray[difficulty] only while it still holds the sentinel 0x80000000 (first attach) and
 *          becomes maxHitPoints.
 */
int    __cdecl ai_LoadOrCacheTierParam_401000(struct aiSys_AiVars *aiVars, unsigned int *paramArray, struct l3d_object_def_header *def);
/**
 * @brief Current hit points of an AI craft.
 * @param aiVars AI state of the craft.
 * @return Current hit points (signed 32-bit).
 * @details Forced mode: the dword at hitPointsRef is the value. Normal mode:
 *          hitPointsRef[game_DifficultyIndex_705508].
 */
int    __cdecl ai_GetTierParam_40108C(struct aiSys_AiVars *aiVars);
/**
 * @brief Subtract damage from an AI craft's hit points and return the new value.
 * @param aiVars AI state of the craft.
 * @param delta Damage amount (signed).
 * @return Hit points after the subtraction (signed 32-bit).
 * @details Forced mode: 32-bit integer subtraction on the field itself. Normal mode:
 *          hitPointsRef[difficulty] -= delta, written into the level def's array. No clamping; a
 *          negative delta adds hit points.
 */
int    __cdecl ai_SubtractTierParam_4010BD(struct aiSys_AiVars *aiVars, int delta);
/**
 * @brief Hit points lost so far: maxHitPoints minus the current value.
 * @param aiVars AI state of the craft.
 * @return maxHitPoints - current hit points (32-bit integer subtraction).
 */
int    __cdecl ai_GetTierParamConsumed_40112A(struct aiSys_AiVars *aiVars);
/**
 * @brief Current hit points as a percentage of the recorded maximum.
 * @param aiVars AI state of the craft.
 * @return current * 100 / maximum.
 * @details Computed as (current / maximum) * 100.0 on signed 32-bit values and returned without
 *          rounding to float. A zero maximum gives inf or NaN.
 */
double __cdecl ai_GetTierParamPercent_401171(struct aiSys_AiVars *aiVars);

/* --- cone / angle / frustum geometry --- */
/**
 * @brief Test whether a point lies inside a cone of horizontal range and minimum cosine.
 * @param origin Pose of the looking craft; the cone axis is origin->axisX.
 * @param maxRange Horizontal (X/Z) range.
 * @param minDot Cosine of the cone half-angle.
 * @param target Point to test.
 * @return 1 when inside, 0 otherwise.
 * @details Rejects when maxRange^2 < delta.x^2 + delta.z^2 (X/Z only). cosAngle = dot(axisX, delta) /
 *          (|delta| * |axisX|), Y included, stored as float. Near field: distance^2 < 1.0 and cosAngle
 *          >= 0.0 gives true; otherwise true when cosAngle >= minDot. target == origin->position gives
 *          NaN and false.
 */
uint8_t __cdecl ai_PointInCone_4011BF(math_pose *origin, float maxRange, float minDot, math_vec3 *target);
/**
 * @brief Cone test without the near-field rule; writes the 3D distance on a hit.
 * @param origin Pose of the looking craft; the cone axis is origin->axisX.
 * @param maxRange Horizontal (X/Z) range.
 * @param minDot Cosine of the cone half-angle.
 * @param target Point to test.
 * @param outDist Receives |target - origin->position| on a hit.
 * @return 1 inside, 0 otherwise.
 * @details Same range test as ai_PointInCone_4011BF. The cosine dot(axisX, delta) / (|delta| * |axisX|)
 *          is compared with minDot unrounded; only cos >= minDot is accepted, so NaN (target ==
 *          origin->position) returns 0. On a hit *outDist = |delta|; *outDist is not written on a miss.
 */
char    __cdecl ai_PointInConeWithDist_40127F(math_pose *origin, float maxRange, float minDot, math_vec3 *target, float *outDist);
/**
 * @brief Cone test on the normalised direction; writes the rotation axis on a hit.
 * @param origin Pose of the looking craft; the cone axis is origin->axisX.
 * @param maxRange Horizontal (X/Z) range.
 * @param minDot Cosine of the cone half-angle.
 * @param target Point to test.
 * @param unusedArg5 Not read.
 * @param outAxis Receives the rotation axis on a hit.
 * @return 1 inside, 0 otherwise.
 */
char    __cdecl ai_PointInConeGetAxis_401322(math_pose *origin, float maxRange, float minDot, math_vec3 *target, int unusedArg5, math_vec3 *outAxis);
/**
 * @brief Angle in degrees between a pose's axisX and the direction to a point, plus the rotation axis.
 * @param origin Pose of the turning craft; uses position and axisX.
 * @param target Point to face.
 * @param outAxis Receives cross(axisX, delta), normalised when non-zero.
 * @return Angle in degrees (0..180), float precision.
 * @details cosAngle = dot(axisX, delta) / (|delta| * |axisX|) stored as float; angle = acos(cosAngle) *
 *          57.29578f stored as float. rotAxis = cross(axisX, delta), normalised unless its length
 *          compares equal to 0 (or unordered), copied to *outAxis. target == origin->position gives
 *          NaN.
 */
double  __cdecl ai_AngleAxisToTarget_40141C(math_pose *origin, math_vec3 *target, math_vec3 *outAxis);
/**
 * @brief As ai_AngleAxisToTarget_40141C, also writes the 3D distance first.
 * @param origin Pose of the turning craft; uses position and axisX.
 * @param target Point to face.
 * @param outAxis Receives the rotation axis.
 * @param outDist Receives the distance from origin->position to target.
 * @return Angle in degrees (0..180), float precision.
 */
double  __cdecl ai_AngleAxisDistToTarget_4014DB(math_pose *origin, math_vec3 *target, math_vec3 *outAxis, float *outDist);
/**
 * @brief Test whether a sphere is visible in the frustum of an active viewport.
 * @param point Sphere centre.
 * @param radius Sphere radius.
 * @return 1 when visible in an active viewport, 0 otherwise.
 * @details Only viewport 0 is checked (loop bound 1). When its activeFlag is set,
 *          view_IsVisibleInFrustum_569100(&viewCamera, NULL, point, radius, &outDepth) decides; the
 *          depth is discarded.
 */
char    __cdecl ai_PointInActiveFrustum_4015A7(math_vec3 *point, float radius);

/* --- pipe-string tokeniser --- */
/**
 * @brief Copy the tokenIdx-th '|'-separated name of a count-prefixed string into outBuf.
 * @param strBase Count byte followed by the '|'-separated names.
 * @param tokenIdx Zero-based name index.
 * @param outBuf Receives the name (NUL-terminated); untouched when 0 is returned early.
 * @return tokenIdx + 1 when the copy stopped at a '|', 0 otherwise.
 * @details strBase[0] is the token count and is skipped. At each position of the scan a NUL returns 0
 *          without writing outBuf; '|' steps past the separator and counts a token; a character whose
 *          successor is NUL also counts a token; the scan stops when the counter equals tokenIdx. The
 *          name is then copied up to the next '|' or NUL and terminated. A one-character string never
 *          yields token 0, and tokenIdx == token count yields the last character of the last name when
 *          that name is longer than one character.
 */
int __cdecl ai_PipeStringTokenN_401610(const char *strBase, int tokenIdx, char *outBuf);
/**
 * @brief Copy a random name of a count-prefixed '|'-separated string into outBuf.
 * @param strBase Count byte followed by the '|'-separated names.
 * @param outBuf Receives the chosen name.
 * @return As ai_PipeStringTokenN_401610.
 * @details count = (signed char)strBase[0]. count == 0: outBuf[0] = 0 and 0 is returned without calling
 *          rand(). Otherwise one rand() call and ai_PipeStringTokenN_401610(strBase, rand() % count,
 *          outBuf) (signed remainder).
 */
int __cdecl ai_PipeStringPickRandom_4016D0(const char *strBase, char *outBuf);

/* --- level object slot / placement / faction --- */
/**
 * @brief Return 0; no other effect.
 * @return 0.
 */
char __cdecl ai_null_401711(void);
/**
 * @brief Release a destroyed or despawning AI craft from its level object slot.
 * @param aiVars AI state of the craft.
 * @param isDestroyed Non-zero when the craft was destroyed.
 * @param l3dParam Level object def header of the craft.
 * @param rebaseSpawnToOwner 1: move the def's spawn position to the craft first.
 * @param deathEvent Mission game event of the def, or NULL.
 * @details Forced mode (forcedOverrideFlag423 != 0): l3dParam->spawnedMsgId = 0xFFFF only when it
 *          equals craftMsgId. When isDestroyed, splineEndReached or scriptedReleaseFlag is set:
 *          --*lifeCounterDecPtr412 and ++*lifeCounterIncPtr416 (each only when non-NULL); otherwise
 *          only --*lifeCounterDecPtr412. Normal mode: asserts l3dParam != NULL (ai.c line 403,
 *          continues after the report); spawnedMsgId = 0xFFFF; when none of the three flags is set,
 *          copies the craft's position into l3dParam->spawnPosition if rebaseSpawnToOwner == 1 and
 *          reinserts the object into the level grid so it can spawn again.
 *
 * Original: ai.c
 */
void __cdecl ai_ReleaseLevelObjectSlot_401718(struct aiSys_AiVars *aiVars, char isDestroyed, struct l3d_object_def_header *l3dParam, char rebaseSpawnToOwner, struct worldObjects_game_event *deathEvent);
/**
 * @brief Store the craft's current position and orientation angles into its level object def.
 * @param aiVars AI state of the craft.
 * @param def Level object def header that receives the placement.
 * @details Does nothing in forced mode (forcedOverrideFlag423 != 0). Otherwise def->spawnPosition =
 *          current position and def->spawnEulerXYZ = the angles from
 *          math_ExtractPitchYawAndFlip_46F68A.
 */
void __cdecl ai_StoreSpawnPlacement_4018DF(struct aiSys_AiVars *aiVars, struct l3d_object_def_header *def);
/**
 * @brief Set an AI craft's faction in its AI state and in its message object's flagWord.
 * @param aiVars AI state of the craft.
 * @param faction Faction value, 1 = Imperial.
 * @details aiVars->faction = (int16_t)faction; flagWord = (flagWord & 0xFF3F) | ((3 - faction) << 6) as
 *          a 16-bit OR: faction 1 (Imperial) -> 0x80, 3 -> 0x00, 2 -> 0x40, 0 -> 0xC0. Values outside
 *          0..3 also set bits 8..15.
 */
void __cdecl ai_SetFaction_401954(struct aiSys_AiVars *aiVars, int faction);
/**
 * @brief Read an AI craft's faction (signed 16-bit field, sign-extended).
 * @param aiVars AI state of the craft.
 * @return Faction (1 = Imperial, 3 = the default written at attach).
 */
int  __cdecl ai_GetFaction_4019AF(struct aiSys_AiVars *aiVars);

/* --- target search and aim lock --- */
/**
 * @brief Configure the primary and secondary aim cones and arm the target search.
 * @param aiVars AI state of the craft.
 * @param angleDegPrim Primary cone half-angle in degrees.
 * @param rangePrim Primary range (stored * 0.25).
 * @param angleDegSec Secondary cone half-angle in degrees.
 * @param rangeSec Secondary range (stored * 0.25).
 * @details Stores cos(angleDeg * 0.017453292f) as the cone cosine and range * 0.25f as the range of
 *          both cones, sets the first search delay to (rand() % 30) * 0.033333335f seconds (one rand()
 *          call), sets enabledFlag = 1 and clears factionZeroTarget and retriggerFlag. The lock, the
 *          category overrides and the named target are not touched.
 */
void     __cdecl ai_BeginTargetSearch_4019BE(struct aiSys_AiVars *aiVars, float angleDegPrim, float rangePrim, float angleDegSec, float rangeSec);
/**
 * @brief Periodic target search over message groups selected by a target category.
 * @param aiVars AI state of the searching craft.
 * @param primaryCategory Target category 0..10 (6 = none).
 * @param secondaryCategory Fallback category (6 = none).
 * @param dt Frame time in seconds.
 * @return 1 when a lock was set, else 0.
 * @details Returns 0 at once when enabledFlag is 0. Subtracts dt from cooldownTimer and returns 0 while
 *          it is > 0 (NaN runs the search); otherwise sets it to 1.0f.
 *
 * Original: ai.c
 */
char     __cdecl ai_PickTargetFromCategories_401A6A(struct aiSys_AiVars *aiVars, int primaryCategory, int secondaryCategory, float dt);
/**
 * @brief Release the aim lock.
 * @param lockState Aim-lock state (&aiVars->aimLockState).
 * @details Only when activeFlag == 1 and currentTargetMsgId != 0xFFFF: while targetGroup still has a
 *          member, unlinks the lock node lockNodeId; then sets currentTargetMsgId and lockNodeId to
 *          0xFFFF and activeFlag to 0. Otherwise nothing is written.
 *
 * Original: ai.c
 */
void     __cdecl ai_TargetLockClear_40208F(struct aiSys_AimLockState *lockState);
/**
 * @brief Lock onto a target by adding its message to the lock group.
 * @param lockState Aim-lock state (&aiVars->aimLockState).
 * @param targetMsgId Message id of the target.
 * @return 1 when locked, else 0.
 * @details targetMsgId == 0xFFFF: returns 0 and writes nothing. Otherwise lockNodeId =
 *          message_AddToGroupSorted_46D459(targetGroup, message); a valid node gives currentTargetMsgId
 *          = targetMsgId, activeFlag = 1 and 1, else currentTargetMsgId = 0xFFFF, activeFlag = 0 and 0.
 *
 * Original: ai.c
 */
char     __cdecl ai_TargetLockSet_402109(struct aiSys_AimLockState *lockState, uint16_t targetMsgId);
/**
 * @brief Report whether the aim lock holds a live target.
 * @param aiVars AI state.
 * @return 1 when the locked target is live, else 0.
 * @details Returns 0 without side effect unless enabledFlag and activeFlag are set and targetGroup,
 *          lockNodeId and currentTargetMsgId are all != 0xFFFF. When the group has no member or its
 *          first member is flagged MSG_NOT_TARGETABLE, the lock is released and 0 is returned.
 */
char     __cdecl ai_HasValidTarget_40217A(struct aiSys_AiVars *aiVars);
/**
 * @brief Test whether the locked target lies inside the secondary aim cone.
 * @param aiVars AI state.
 * @return 1 when the target is inside the cone, else 0.
 * @details Same gate and lock release as ai_HasValidTarget_40217A; then ai_PointInCone_4011BF(own pose,
 *          aimRangeSecondary, aimConeCosSecondary, target position).
 */
uint8_t  __cdecl ai_TargetInSecondaryCone_402230(struct aiSys_AiVars *aiVars);
/**
 * @brief Test whether the locked target lies inside the primary aim cone.
 * @param aiVars AI state.
 * @return 1 when the target is inside the cone, else 0.
 * @details Same gate and lock release as ai_HasValidTarget_40217A; then ai_PointInCone_4011BF(own pose,
 *          aimRangePrimary, aimConeCosPrimary, target position).
 */
uint8_t  __cdecl ai_TargetInPrimaryCone_40232F(struct aiSys_AiVars *aiVars);
/**
 * @brief Test whether the locked target lies inside a caller-given cone.
 * @param aiVars AI state.
 * @param range Range (scaled by 0.25).
 * @param angleDeg Cone half-angle in degrees.
 * @return 1 when the target is inside the cone, else 0.
 * @details Same gate and lock release as ai_HasValidTarget_40217A; then ai_PointInCone_4011BF(own pose,
 *          range * 0.25f, cos(angleDeg * 0.017453292f), target position), the scaling of
 *          ai_BeginTargetSearch_4019BE.
 */
uint8_t  __cdecl ai_TargetInCustomCone_40242D(struct aiSys_AiVars *aiVars, float range, float angleDeg);
/**
 * @brief Get the pose of the first member of the aim-lock target group.
 * @param aiVars AI state.
 * @param dst Optional OUT pose (48 bytes).
 * @return dst or the target message's pose; position is the aim point.
 * @details Asserts "grp != NODE_NIL" (ai.c line 966) and continues. The first member is taken without a
 *          0xFFFF check. When dst != NULL and the message has a render instance (target != NULL), the
 *          whole 48-byte pose is copied into dst, its position replaced by the bounding centre of the
 *          instance, and dst returned. Otherwise the message's own pose is returned and dst is not
 *          written.
 *
 * Original: ai.c
 */
math_pose *__cdecl ai_GetTargetGroupPosition_402549(struct aiSys_AiVars *aiVars, math_pose *dst);
/**
 * @brief Get the message id of the first member of the aim-lock target group.
 * @param aiVars AI state.
 * @return message_FirstByCategory_46E464(targetGroup, NULL): message id or 0xFFFF.
 * @details Asserts "grp != NODE_NIL" (ai.c line 991) and continues.
 *
 * Original: ai.c
 */
uint16_t __cdecl ai_GetTargetGroupFirstMsgId_4025E1(struct aiSys_AiVars *aiVars);
/**
 * @brief Release the aim lock of an AI state (ai_TargetLockClear_40208F on &aiVars->aimLockState).
 * @param aiVars AI state.
 */
void     __cdecl ai_TargetingClearLockState_40262E(struct aiSys_AiVars *aiVars);
/**
 * @brief Set MSG_NOT_TARGETABLE (0x10) in msg->flagWord.
 * @param msg Message to mark.
 * @details Such messages are not picked by the target search, end its group walks and release aim locks
 *          that point at them. Set on death and by craft_EnterStuckState_412B6D.
 */
void     __cdecl ai_MarkMessageUntargetable_402644(struct message_object *msg);
/**
 * @brief Clear MSG_NOT_TARGETABLE (0x10) in msg->flagWord.
 * @param msg Message to unmark.
 */
void     __cdecl ai_MarkMessageTargetable_40265A(struct message_object *msg);

/* --- timed behaviour-callback slots, projectile spawn, aiming --- */
/**
 * @brief Initialise one behaviour-callback slot (timing block, callback, ranges, cone angle).
 * @param slot Slot to initialise.
 * @param intervalBase Burst period in seconds; each shot waits intervalBase / maxCounter.
 * @param intervalAfterTrigger Pause in seconds after a full burst; 0 = no pause.
 * @param maxCounter Shots per burst (truncated; 0 becomes 1).
 * @param intervalJitterScale Upper bound of the random extra delay per shot; 0 = none.
 * @param callback Behaviour callback, called as callback(self, subCounter).
 * @param scalar Stored as int16 scalar_x100.
 * @param maxRange Stored as int16 maxRange_x100 (probe length of the line tests).
 * @param initAngle Aim-jitter cone in degrees, capped at 45 (NaN not capped).
 * @details Stores intervalBase, intervalAfterTrigger and intervalJitterScale as given; maxCounter =
 *          (int16_t)ftol(maxCounter), raised to 1 when it is 0. Resets the timers and counters,
 *          powerScale = 1.0f, active = 1, rayClippedByTerrain = 0 and cachedRayDistance = 0. Encodes
 *          maxRange_x100 = ftol(maxRange * 100.0f), scalar_x100 = ftol(scalar * 100.0f) and
 *          angleEncoded = ftol(min(initAngle, 45) * 2.8222222f) as a signed byte (45 deg -> 127). The
 *          products are not rounded to float before the truncation.
 */
void __cdecl ai_InitBehaviorCallbackSlot_402672(struct ai_behavior_callback_slot *slot, float intervalBase, float intervalAfterTrigger, float maxCounter, float intervalJitterScale, int (__cdecl *callback)(struct message_object *self, int subCounter), float scalar, float maxRange, float initAngle);
/**
 * @brief Register a behaviour callback into the primary or the secondary AiVars slot.
 * @param aiVars Owning AI state.
 * @param intervalBase Burst period in seconds.
 * @param intervalAfterTrigger Pause after a full burst; 0 = none.
 * @param maxCounter Shots per burst.
 * @param intervalJitterScale Upper bound of the per-shot random extra delay.
 * @param callback Behaviour callback.
 * @param useSecondarySlot 0 = primary slot, non-zero = secondary slot.
 * @param scalar Stored x100 as int16.
 * @param maxRange Stored x100 as int16.
 * @param initAngle Aim-jitter cone in degrees (cap 45).
 * @details Picks behaviorCallbackPrimary312 (useSecondarySlot == 0) or behaviorCallbackSecondary356 and
 *          forwards the other arguments unchanged to ai_InitBehaviorCallbackSlot_402672.
 */
void __cdecl ai_RegisterBehaviorCallback_402761(struct aiSys_AiVars *aiVars, float intervalBase, float intervalAfterTrigger, float maxCounter, float intervalJitterScale, int (__cdecl *callback)(struct message_object *self, int subCounter), int useSecondarySlot, float scalar, float maxRange, float initAngle);
/**
 * @brief Advance one behaviour-callback slot by dt and fire its callback when due.
 * @param aiVars Owner; supplies craftMsgId for the self argument.
 * @param slot Slot to tick.
 * @param dt Frame time in seconds.
 * @param unusedArg Pushed by every caller; not read.
 * @details No-op while slot->callback is NULL. Every tick cooldownTimer -= dt. Sub-fire (subTimer > 0,
 *          checked first): subTimer -= dt; when it reaches <= 0 and the slot is active: subTimer = 0,
 *          ++subCounter (signed byte) and callback(self, subCounter). Main fire (cooldownTimer <= 0 and
 *          subTimer <= 0): an inactive slot is only re-armed. An active slot calls callback(self, 0)
 *          and bumps currentCounter; at maxCounter it either pauses for intervalAfterTrigger (no rand)
 *          or wraps. Then cooldownTimer = intervalBase / maxCounter plus, when intervalJitterScale !=
 *          0, fabs(((rand() & 0x7F) - 64) / (64 / intervalJitterScale)).
 */
void __cdecl ai_TickBehaviorCallback_4027BC(struct aiSys_AiVars *aiVars, struct ai_behavior_callback_slot *slot, float dt, int unusedArg);
/**
 * @brief Tick the primary or the secondary AiVars behaviour slot.
 * @param aiVars Owning AI state.
 * @param dt Frame time in seconds.
 * @param unusedArg Forwarded unchanged to ai_TickBehaviorCallback_4027BC.
 * @param useSecondarySlot 0 = primary, non-zero = secondary.
 */
void __cdecl ai_TickBehaviorCallbackByIdx_4029DF(struct aiSys_AiVars *aiVars, float dt, int unusedArg, int useSecondarySlot);
/**
 * @brief Spawn a projectile for an AI craft and optionally limit its range / terrain behaviour.
 * @param aiVars Shooter AI state.
 * @param weaponType Projectile type.
 * @param xformPtr Muzzle pose.
 * @param modelScaleVec Model scale for the projectile.
 * @param emitTileLight Byte flag forwarded zero-extended.
 * @param velocityScalar Projectile speed parameter.
 * @param clippedRange < 0: no command; 0: mode 2; > 0: range limit, mode 1.
 * @return Message id of the new projectile.
 * @details Calls weapons_SpawnProjectile_4C3D33 with the craft id and the primary slot's power scale.
 *          When clippedRange >= 0 (NaN excluded) the new projectile receives
 *          MSG_EVENT_PROJECTILE_COMMAND command 2 with value = clippedRange and mode = 2 when
 *          clippedRange == 0, else 1; the other fields of the command are not written.
 */
uint16_t __cdecl ai_FireProjectile_402A26(struct aiSys_AiVars *aiVars, enum weapons_ProjectileType weaponType, math_pose *xformPtr, math_vec3 *modelScaleVec, uint8_t emitTileLight, float velocityScalar, float clippedRange);
/**
 * @brief Arm the sub-fire timer of a behaviour slot.
 * @param slot Slot to arm.
 * @param subTimerSec Delay in seconds.
 * @details Sets slot->subTimer = subTimerSec only when slot->callback is non-NULL and slot->active is
 *          set.
 */
void   __cdecl ai_SetCallbackSubTimer_402AC6(struct ai_behavior_callback_slot *slot, float subTimerSec);
/**
 * @brief Arm the sub-fire timer of the primary or the secondary AiVars slot.
 * @param aiVars Owning AI state.
 * @param subTimerSec Delay in seconds.
 * @param useSecondarySlot 0 = primary, non-zero = secondary.
 */
void   __cdecl ai_SetCallbackSubTimerByIdx_402AE9(struct aiSys_AiVars *aiVars, float subTimerSec, int useSecondarySlot);
/**
 * @brief Return the weapon power scale of an AI (primary slot powerScale).
 * @param aiVars AI state.
 * @return Power scale (1.0f after ai_InitBehaviorCallbackSlot_402672).
 *
 * Original: ai.c
 */
double __cdecl ai_GetWeaponPowerScale_402B28(struct aiSys_AiVars *aiVars);
/**
 * @brief Set the weapon power scale of an AI (primary slot powerScale).
 * @param aiVars AI state.
 * @param powerScale New power scale.
 */
void   __cdecl ai_SetWeaponPowerScale_402B36(struct aiSys_AiVars *aiVars, float powerScale);
/**
 * @brief Turn a muzzle pose toward the lead-aim point of the AI's current target.
 * @param aiVars AI state (target group).
 * @param pose Pose turned in place (position, axisX, axisY used).
 * @param projectileSpeed Projectile speed for the lead-aim solver (<= 0 -> no lead).
 * @param maxTurnDegrees Largest turn per call in degrees.
 * @details Takes the target group's pose (ai_GetTargetGroupPosition_402549 into a local pose), the lead
 *          point for projectileSpeed from pose->position (ai_ComputeLeadAimPoint_4037D7), then the
 *          angle and rotation axis toward it (ai_AngleAxisToTarget_40141C). When |angle| > (double)0.1f
 *          the angle is clamped to [-maxTurnDegrees, maxTurnDegrees] and pose->axisX and pose->axisY
 *          are rotated by it. The clamp is per call, not scaled by time.
 */
void   __cdecl ai_TurnAxesTowardTarget_402B49(struct aiSys_AiVars *aiVars, math_pose *pose, float projectileSpeed, float maxTurnDegrees);
/**
 * @brief Add random aim jitter to a muzzle pose.
 * @param aiVars AI state (behaviorCallbackPrimary312.angleEncoded).
 * @param pose Pose whose axisX / axisY are rotated in place.
 * @param useExistingJitter 0 = roll new jitter (two rand() calls), non-zero = reuse the globals.
 * @details Does nothing when the primary slot's angleEncoded (signed) is 0. pitchAxis = cross(axisY,
 *          axisX). Unless useExistingJitter is set, re-rolls the shared globals: maxJitterDeg =
 *          angleEncoded * 0.35433072f (45/127), then ai_AimJitterPitch_645A14 and second
 *          ai_AimJitterYaw_645A10 = ((rand() & 0x7F) - 64) / (64 / maxJitterDeg). Builds pitch about
 *          pitchAxis and yaw about axisY, multiplies yaw * pitch and rotates pose->axisX and
 *          pose->axisY. useExistingJitter reuses the last roll of any AI.
 */
void   __cdecl ai_ApplyAimJitter_402C27(struct aiSys_AiVars *aiVars, math_pose *pose, uint8_t useExistingJitter);

/* --- category raycasts and target ranking --- */
/**
 * @brief Collect up to 8 messages of one category hit by a probe ray, sorted by hit fraction.
 * @param ray Origin vec3 followed by a unit direction vec3.
 * @param category Message category (a message_GroupIds_7071A0 entry).
 * @param outList Candidate list.
 * @return Number of hits (0..8).
 * @details ray[0] is the origin and ray[1] the unit direction (callers pass a pose: position, axisX).
 *          outList->rayMaxDistance holds the probe length on input and the terrain-clipped length on
 *          output. Each hit stores its id and its sphere-ray hit fraction. Sort: count > 2 ->
 *          ai_QuicksortDistIdPairs_403042; count == 2 -> one swap when distances[0] > distances[1]
 *          (ordered).
 */
int      __cdecl ai_FillTargetCandidates_402D26(math_vec3 *ray, uint16_t category, struct aiSys_CandidateListState *outList);
/**
 * @brief Start a category walk along a probe ray and return the first message whose sphere it hits.
 * @param ray Origin vec3 followed by a unit direction vec3.
 * @param category Message category.
 * @param candList Walk state; rayMaxDistance must hold the probe length.
 * @return First hit message id, or 0xFFFF.
 * @details Resets candList, copies ray[0] to rayOrigin and sets rayDir = ray[1] * rayMaxDistance. A
 *          terrain hit (world_RaycastHeightmap_4C9973) shortens the ray: rayDir becomes the vector to
 *          the hit point and rayMaxDistance the hit distance. Then walks the category and returns the
 *          first id whose target passes raytest_TestSphereVsRay_464840; the hit fraction goes to
 *          lastHitFraction. The target pointer is not NULL-checked. On exhaustion iterTerminated = 1.
 *
 * Original: ai.c
 */
uint16_t __cdecl ai_FirstHitFromCategory_402E41(math_vec3 *ray, uint16_t category, struct aiSys_CandidateListState *candList);
/**
 * @brief Continue the walk of ai_FirstHitFromCategory_402E41 and return the next message hit by the
 *        saved ray.
 * @param candList Walk state filled by ai_FirstHitFromCategory_402E41.
 * @return Next hit message id, or 0xFFFF.
 * @details Returns 0xFFFF at once when iterTerminated is set; sets it on exhaustion.
 */
uint16_t __cdecl ai_NextHitFromCategory_402F9D(struct aiSys_CandidateListState *candList);
/**
 * @brief Sort parallel arrays (float key, u16 id) ascending by key over [lo, hi].
 * @param distArray Keys.
 * @param idArray Ids parallel to distArray.
 * @param lo First index (inclusive).
 * @param hi Last index (inclusive); nothing happens when lo >= hi.
 * @details Recursive quicksort, Lomuto partition: the middle element (lo + hi) / 2 is swapped to lo and
 *          used as the pivot; element j moves left when distArray[j] < pivot (strict; an unordered
 *          compare also counts as less). Not stable.
 *
 * Original: ai.c
 */
void     __cdecl ai_QuicksortDistIdPairs_403042(float *distArray, uint16_t *idArray, int lo, int hi);
/**
 * @brief Swap entries i and j of the parallel key / id arrays.
 * @param distArray Keys.
 * @param idArray Ids.
 * @param i First index.
 * @param j Second index.
 *
 * Original: ai.c
 */
void     __cdecl ai_QuicksortSwap_403127(float *distArray, uint16_t *idArray, int i, int j);
/**
 * @brief Collect up to 32 messages from a category list that lie in a range shell and a view cone,
 *        ranked by distance plus angle.
 * @param searchBlock In: origin, coneAxis, coneHalfAngleDeg, maxRange, minRange, categoryListPtr,
 *       excludeMsgId, enforceStuckCheck. Out: resultIds[0..count - 1], best first.
 * @return Number of accepted messages (0..32).
 */
int      __cdecl ai_PickTargetFromMultiCategory_40318D(struct ai_MultiCategorySearch *searchBlock);
/**
 * @brief Faction of a message object: aiVars->faction when it has AI state, else decoded from flagWord.
 * @param msgId Message id.
 * @return Faction 0..3 (1 = Imperial).
 * @details With msg->aiVars set returns aiVars->faction (signed 16-bit); otherwise 3 - ((flagWord &
 *          0xC0) >> 6). Faction 1 is the Imperial side. The message pointer is not NULL-checked.
 */
int      __cdecl ai_GetCraftFaction_4034BB(uint16_t msgId);
/**
 * @brief Probe the line ahead of a shooter and decide whether the first non-self message on it is a
 *        valid target.
 * @param aiVars Shooter AI state.
 * @param ray Origin vec3 then unit direction vec3 (pose position, axisX).
 * @param slotSelector 0, 1, or an ai_behavior_callback_slot pointer.
 * @param outClippedDist Optional; terrain hit distance when clipped, else 0.0f.
 * @return 1 = clear to fire, 0 = blocked.
 */
char     __cdecl ai_TestForwardLineForFactionHit_403509(struct aiSys_AiVars *aiVars, math_vec3 *ray, int slotSelector, float *outClippedDist);
/**
 * @brief ai_TestForwardLineForFactionHit_403509 started lookaheadDist ahead along the pose's axisX.
 * @param aiVars Shooter AI state.
 * @param src Shooter pose (position, axisX used).
 * @param lookaheadDist Distance the probe start is moved along axisX.
 * @param slotSelector As ai_TestForwardLineForFactionHit_403509.
 * @param outClippedDist As ai_TestForwardLineForFactionHit_403509.
 * @return 1 = clear to fire, 0 = blocked.
 * @details Copies the 48-byte pose, moves its position by axisX * lookaheadDist and passes the copy as
 *          the ray (position, axisX).
 */
char     __cdecl ai_TestLookaheadLineForFactionHit_403784(struct aiSys_AiVars *aiVars, math_pose *src, float lookaheadDist, int slotSelector, float *outClippedDist);
/**
 * @brief Predict where a moving target will be when a projectile fired from origin reaches it.
 * @param origin Shooter position.
 * @param targetXform Target pose (position, velocity).
 * @param projectileSpeed Projectile speed; <= 0 disables the lead.
 * @param outLeadPoint Receives the aim point.
 * @details timeToImpact = |target.position - origin| / projectileSpeed, or 0 when projectileSpeed <= 0
 *          or NaN; outLeadPoint = target.position + target.velocity * timeToImpact.
 */
void     __cdecl ai_ComputeLeadAimPoint_4037D7(math_vec3 *origin, math_pose *targetXform, float projectileSpeed, math_vec3 *outLeadPoint);
/**
 * @brief Cast a ray against the terrain and/or the categories of ai_RaycastCategoryFilter_5E8050 and
 *        return the closest hit distance.
 * @param rayOrigin Ray start.
 * @param rayDir Unit direction.
 * @param excludeMsgId Caller's own id; also the no-hit value of *outHitMsgId.
 * @param outHitMsgId Hit id, 0xFFFF for terrain, excludeMsgId for no hit.
 * @param maxDist Ray length.
 * @param earlyOutDist Return as soon as a hit at or below this value is found.
 * @param outHitDist Optional; terrain hit distance.
 * @param outNormal Terrain normal (terrain hit only).
 * @param modeFlags 0x01 terrain, 0x02 categories.
 * @param outHitTypeFlags 0x01 terrain hit, 0x02 category hit.
 * @return closestDist: maxDist when nothing was hit, 0 when maxDist is 0.
 * @details closestDist = maxDist, *outHitMsgId = excludeMsgId, *outHitTypeFlags = 0; maxDist == 0 (or
 *          NaN) returns 0. scaledRay = rayDir * maxDist. modeFlags 0x01: terrain ray. On a hit
 *          scaledRay becomes the vector to the hit point, *outHitMsgId = 0xFFFF, *outNormal = smooth
 *          terrain normal, flag 0x01, *outHitDist (optional) and closestDist = hit distance; returns
 *          when closestDist <= earlyOutDist (NaN returns).
 */
float    __cdecl ai_CompositeRaycast_403876(math_vec3 *rayOrigin, math_vec3 *rayDir, uint16_t excludeMsgId, uint16_t *outHitMsgId, float maxDist, float earlyOutDist, float *outHitDist, math_vec3 *outNormal, uint8_t modeFlags, uint8_t *outHitTypeFlags);
/**
 * @brief Count one destroyed Imperial object into the mission's ENEMIES DESTROYED tally.
 * @param msg The destroyed object.
 * @details Decodes the faction from msg->flagWord (3 - ((flagWord & 0xC0) >> 6)) and increments
 *          mission_RunStats_7041D0.enemiesDestroyed (u16, wraps) when it is 1. msg->aiVars is not
 *          consulted; the cutscene gate is at the call sites.
 */
void     __cdecl ai_CountEnemyDestroyed_403BB9(struct message_object *msg);
/**
 * @brief Relay an MSG_EVENT_7 payload to its target as MSG_EVENT_HIT.
 * @param self Receiving object (unused).
 * @param payload MSG_EVENT_7 payload.
 * @return 1 when relayed, 0 when kind != 1.
 */
int      __cdecl ai_RelayEvent7AsHit_403C00(struct message_object *self, struct ai_event7_relay_payload *payload);

#ifdef __cplusplus
}
#endif
