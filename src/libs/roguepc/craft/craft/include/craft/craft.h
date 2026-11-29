#pragma once

/**
 * @file craft.h
 * @brief Public API for craft.lib -- the flyable-craft base class (the Tier-C
 *        hub for all player craft: xwing, ywing, awing, vwing, snowspeeder,
 *        falcon, tie, t16, koelsch).
 *
 * craft.lib owns the shared craft_state flight/physics/state-machine, the
 * engine 3D-sound handler, terrain interaction, damage / death sequencing and the
 * per-session speech callouts. Every per-craft driver (awing.c, ywing.c ...)
 * calls into these entry points.
 *
 * Original source files: craft.c / craft_fx.c / craft2.c
 * (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "math/types.h"
#include "message/message_events.h"  /* struct damage_event (MSG_EVENT_HIT payload) */

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Forward declarations of cross-module structs craft touches         */
/* ================================================================== */

struct message_object;
struct object_simple_instance;
struct l3d_object;
struct view_render_context;
struct shadows_state;
struct craft_state;
struct world_query_result;
struct craft_engine_sound_initData;

/* ================================================================== */
/*  craft-owned enums                                                  */
/* ================================================================== */

/**
 * @brief Primary-laser multi-barrel fire mode (craft_state.laser_fire_mode).
 *
 * Toggled by KEYFN_FIRE_MODE in each craft's fire tick; selects single,
 * dual (linked pairs) or quad (all barrels) laser volleys.
 */
enum craft_laser_fire_mode
{
    CRAFT_LASER_FIRE_SINGLE     = 0x0,
    CRAFT_LASER_FIRE_DUAL       = 0x1,
    CRAFT_LASER_FIRE_QUAD       = 0x2,
    CRAFT_LASER_FIRE_RESERVED_3 = 0x3,
};

/* ================================================================== */
/*  craft-owned structs                                                */
/* ================================================================== */

/** @brief Per-frame flight/physics/state record for one player craft. Original: craft_state. */
struct craft_state
{
    struct object_simple_instance *inst;         /* +0x000 */
    math_pose pose;                              /* +0x004 (48 B) */
    uint16_t playerSplineIds[64];                /* +0x034 (128 B) */
    uint16_t craftType;                          /* +0x0B4 */
    uint16_t msgObjectId;                        /* +0x0B6 */
    uint32_t worldSlot;                          /* +0x0B8 */
    struct shadows_state *shadow;                /* +0x0BC */
    float    health;                             /* +0x0C0 */
    float    maxHealth;                          /* +0x0C4 */
    float    postSpawnTimer;                     /* +0x0C8 */
    math_vec3 angDeltaEuler;                     /* +0x0CC */
    math_vec3 angAccumEuler;                     /* +0x0D8 */
    float    landingLoopPitchRate;               /* +0x0E4 +-6.0 deg/s, set on CRAFT_STATE_FLAG_LANDING_LOOP entry */
    float    velMag;                             /* +0x0E8 */
    float    targetSpeed;                        /* +0x0EC velMag steps toward it */
    float    speedAccelStep;                     /* +0x0F0 */
    float    speedDecelStep;                     /* +0x0F4 */
    float    stickInputScale;                    /* +0x0F8 */
    float    steerRateScale;                     /* +0x0FC */
    float    altitude;                           /* +0x100 -position.y (world is Y-down) */
    float    field_104;                          /* +0x104 */
    float    groundFollowClearance;              /* +0x108 ground craft only */
    float    field_10C;                          /* +0x10C */
    float    rollInputGain;                      /* +0x110 stick X -> roll rate */
    float    pitchInputGain;                     /* +0x114 stick Y -> pitch rate */
    float    yawInputGain;                       /* +0x118 stick X -> yaw rate */
    float    field_11C;                          /* +0x11C */
    float    bankLimitDeg;                       /* +0x120 */
    float    pitchLimitDeg;                      /* +0x124 */
    float    stickXDeadzone;                     /* +0x128 */
    float    stickYDeadzone;                     /* +0x12C */
    float    autoLevelPitchRate;                 /* +0x130 */
    float    autoLevelRollRate;                  /* +0x134 */
    float    hitRollKick;                        /* +0x138 */
    float    rollVel;                            /* +0x13C added to angDeltaEuler.z */
    float    rollDecay;                          /* +0x140 also the tumble spin rate */
    float    field_144;                          /* +0x144 */
    float    hitPitchKick;                       /* +0x148 */
    float    pitchVel;                           /* +0x14C added to angDeltaEuler.y */
    float    pitchDecay;                         /* +0x150 */
    float    field_154;                          /* +0x154 */
    uint16_t primaryWeaponAnchor;                /* +0x158 laser barrel / side index; also the secondary launcher anchor */
    uint16_t _pad_15A;                           /* +0x15A */
    enum craft_laser_fire_mode laser_fire_mode;  /* +0x15C (4 B) */
    float    laser_cooldown;                     /* +0x160 counts down by dt; fire when <= 0 */
    float    laser_cooldown_base;                /* +0x164 refire period, single-barrel volley */
    float    laser_cooldown_dual_or_quad;        /* +0x168 refire period, dual / quad volley */
    float    laserPowerScale;                    /* +0x16C */
    float    field_170;                          /* +0x170 */
    float    field_174;                          /* +0x174 written, never read */
    int      secondaryWeaponType;             /* +0x178 */
    int      field_17C;                          /* +0x17C */
    uint16_t stateFlags;                         /* +0x180 */
    int16_t  field_182;                          /* +0x182 */
    float    phaseTimer;                         /* +0x184 */
    int      field_188;                          /* +0x188 */
    float    tumbleTimer;                        /* +0x18C */
    float    boostTimer;                         /* +0x190 V-wing boost */
    int      field_194;                          /* +0x194 */
    math_vec3 impulseVec3;                        /* +0x198 */
    math_vec3 surfaceNormalCurrent;               /* +0x1A4 */
    math_vec3 surfaceNormalAhead;                 /* +0x1B0 */
    uint8_t  surfaceNormalsSeeded;               /* +0x1BC */
    uint8_t  _pad_1BD[3];
    int      ffEffectHandle;                     /* +0x1C0 */
    int      ffEffectIdx;                        /* +0x1C4 */
    int      defaultCamRingIdx;                  /* +0x1C8 */
    uint16_t msgNodeId;                          /* +0x1CC */
    uint8_t  _pad_1CE[58];                        /* +0x1CE .. +0x208 */
    uint8_t  soundSource[68];                    /* +0x208 struct snd_3dSource (68 B), opaque here */
    uint8_t  soundActive;                        /* +0x24C */
    uint8_t  _pad_24D[3];
    math_matrix4x3 matrixSlot;                    /* +0x250 */
    math_vec3 lastAngDeltaEuler;                  /* +0x280 */
    uint8_t  _pad_28C[2];
    uint16_t cockpitMsgId;                       /* +0x28E */
    int      selectedCraftIdx;                   /* +0x290 */
    int      field_294;
    int      field_298;
};
_Static_assert(sizeof(struct craft_state) == 668, "craft_state must be 668 bytes");
_Static_assert(offsetof(struct craft_state, landingLoopPitchRate) == 0x0E4, "craft_state.landingLoopPitchRate @ +0x0E4");
_Static_assert(offsetof(struct craft_state, rollInputGain) == 0x110, "craft_state.rollInputGain @ +0x110");
_Static_assert(offsetof(struct craft_state, hitRollKick) == 0x138, "craft_state.hitRollKick @ +0x138");
_Static_assert(offsetof(struct craft_state, pitchVel) == 0x14C, "craft_state.pitchVel @ +0x14C");
_Static_assert(offsetof(struct craft_state, laser_fire_mode) == 0x15C, "craft_state.laser_fire_mode @ +0x15C");
_Static_assert(offsetof(struct craft_state, stateFlags) == 0x180, "craft_state.stateFlags @ +0x180");
_Static_assert(offsetof(struct craft_state, boostTimer) == 0x190, "craft_state.boostTimer @ +0x190");
_Static_assert(offsetof(struct craft_state, surfaceNormalsSeeded) == 0x1BC, "craft_state.surfaceNormalsSeeded @ +0x1BC");
_Static_assert(offsetof(struct craft_state, soundSource) == 0x208, "craft_state.soundSource @ +0x208");
_Static_assert(offsetof(struct craft_state, matrixSlot) == 0x250, "craft_state.matrixSlot @ +0x250");
_Static_assert(offsetof(struct craft_state, cockpitMsgId) == 0x28E, "craft_state.cockpitMsgId @ +0x28E");
_Static_assert(sizeof(enum craft_laser_fire_mode) == 4, "craft_laser_fire_mode is a dword");

/** @brief Init-data for the engine-sound message-object. Original: craft_engine_sound_initData. */
struct craft_engine_sound_initData
{
    uint16_t msgTargetId;
    uint16_t craftType;
};
_Static_assert(sizeof(struct craft_engine_sound_initData) == 4, "craft_engine_sound_initData must be 4 bytes");

/* ================================================================== */
/*  Public function prototypes                                    */
/* ================================================================== */

/**
 * @brief Choose a target inside the forward cone of a pose, optionally on one side of its axisY plane,
 *        with optional lead prediction.
 * @param pose Source pose (position, axisX forward, axisY up).
 * @param outLeadPos Receives the (lead) point of the returned target; untouched when none qualifies.
 * @param currTgt Current target id; returned when it qualifies.
 * @param maxDist Nominal range.
 * @param dotMin Cone threshold (cosine).
 * @param leadFactor Projectile speed used for the lead; 0 = no lead.
 * @param hemisphere 0 any side, 1 only axisY . dir <= 0, 2 only axisY . dir >= 0.
 * @return Target message id, or 0xFFFF.
 */
uint16_t __cdecl craft_AcquireTargetLockOn_40C5D6(math_pose *pose, math_vec3 *outLeadPos, uint16_t currTgt, float maxDist, float dotMin, float leadFactor, char hemisphere);
/**
 * @brief craft_AcquireTargetLockOn_40C5D6 with hemisphere 0 (no side filter).
 * @param pose Source pose (position, axisX forward, axisY up).
 * @param outLeadPos Receives the (lead) point of the returned target.
 * @param currTgt Current target id; returned when it qualifies.
 * @param maxDist Nominal range.
 * @param dotMin Cone threshold (cosine).
 * @param leadFactor Projectile speed used for the lead; 0 = no lead.
 * @return Target message id, or 0xFFFF.
 */
uint16_t __cdecl craft_AcquireTargetForward_40C8FC(math_pose *pose, math_vec3 *outLeadPos, uint16_t currTgt, float maxDist, float dotMin, float leadFactor);
/**
 * @brief Add an offset given in a craft's local frame to a world position.
 * @param position In/out world position.
 * @param localOffsetVec3 Offset: x along side, y along axisY, z along axisX.
 * @param cs Craft state supplying pose.axisX and pose.axisY.
 */
void     __cdecl craft_OffsetPositionInCraftFrame_40E38B(math_vec3 *position, math_vec3 *localOffsetVec3, struct craft_state *cs);
/**
 * @brief Destroy every message object linked to the craft's session node, release the node and stop the
 *        craft sound.
 * @param cv Per-craft state slot.
 */
void     __cdecl craft_EndPlayerSession_40E450(struct craft_state *cv);
/**
 * @brief Stop the craft's looping 3D skim source if it is flagged active.
 * @param cv Per-craft state.
 * @details If cv->soundActive is set, clears it and stops cv->soundSource (the source started by
 *          craft_StartTerrainSkimSound_412441). Does nothing otherwise, so it is safe to call
 *          repeatedly.
 */
void     __cdecl craft_StopCraftSound_40E4CE(struct craft_state *cv);
/**
 * @brief Start a DirectInput force-feedback effect from the local descriptor table (no callers).
 * @param cv Per-craft state.
 * @param effectIdx Index into the 12-byte effect descriptors at unk_645EB8; also the strength rank.
 */
void     __cdecl craft_TriggerForceFeedback_40E4FC(struct craft_state *cv, int effectIdx);
/**
 * @brief Stop every force-feedback effect bound in the pcCifr context (no callers).
 * @details Thin wrapper over pcCifr_StopAllEffects_4DE423, which stops the effect bound to each of the
 *          6 pcCifr slots. Affects force feedback only, not audio. Dead code: nothing references this
 *          wrapper; the live paths (craft_StartDeathSequence_41263F, craft_EnterStuckState_412B6D,
 *          craft_BeginPlayerSession_413601) call pcCifr_StopAllEffects_4DE423 directly.
 */
void     __cdecl craft_StopAllForceFeedback_40E5A6(void);
/**
 * @brief Queue a pilot speech line unless it repeats the last one, and arm the 5 s speech cooldown.
 * @param speechId Speech cue, or 652 for "no line" (ignored).
 * @param flag speech_QueueFlag bits for the speech queue (16-bit on the stack).
 * @details Ignored when speechId equals craft_LastSpokenSpeechId_5E9380 or is 652 (the sentinel used
 *          for "no line on this level"; it is not a named speech_cue). Otherwise calls
 *          speech_PlayConditional_48B44B(speechId, volume 115, delay 0.0, flag), sets
 *          craft_SpeechCooldown_645F68 = 5.0 and records the id as the last spoken one.
 */
void     __cdecl craft_SaySpeechLine_40E5B0(int speechId, uint16_t flag);
/**
 * @brief Speak a pilot line at most once per level, using the 14-entry level speech table.
 * @param speechId Speech cue (or 652 sentinel).
 * @param flag speech_QueueFlag bits (16-bit on the stack).
 * @return true if the line was queued, false if it was suppressed.
 */
bool     __cdecl craft_SaySpeechLineOnce_40E5F2(int speechId, uint16_t flag);
/**
 * @brief Clear the "already spoken" flag of a level speech line so it can be spoken again.
 * @param speechId Speech cue to re-arm.
 * @details Does nothing for 652 ("no line on this level"). Otherwise finds speechId in
 *          craft_LevelSpeechTable_645E80[0..13] and zeroes the matching entry of
 *          craft_LevelSpeechSpokenFlags_645F58 (first match only).
 */
void     __cdecl craft_ClearSpokenFlag_40E6B7(int speechId);
/**
 * @brief Count down the 5 s pilot-speech cooldown.
 * @param cv Per-craft state (ignored).
 * @param dt Frame time in seconds.
 * @details If craft_SpeechCooldown_645F68 > 0, subtracts dt (computed in double, stored as float). A
 *          cooldown of 0, negative or NaN is left untouched. The cv parameter is not used.
 */
void     __cdecl craft_TickSpeechCooldown_40E706(struct craft_state *cv, float dt);
/**
 * @brief Overwrite the pending impulse vector of a craft slot.
 * @param slot Craft slot index (0 = player 1).
 * @param impulse New impulse vector.
 * @details Copies the three components (bitwise) of *impulse into
 *          world_CraftSlots_704D40[slot].cv.impulseVec3, which craft_ApplyImpulseAndShake_411244
 *          consumes.
 */
void     __cdecl craft_SetImpulseVec3_40E72D(uint8_t slot, math_vec3 *impulse);
/**
 * @brief Return the player-area Y limit craft_PlayAreaMinY_645E7C.
 * @return craft_PlayAreaMinY_645E7C, as the x87 return value.
 * @details The value is set by craft_PlaceAtSpawnPoint_40E765 from the player start box's spawnYFloor
 *          (or -15.0 when the box is missing or its floor is not below its ceiling).
 *          craft_TickCollisionRaycast_415750 uses it as a bound on the terrain Y it collides against:
 *          the larger of terrain Y and this value wins (world Y is down).
 */
double   __cdecl craft_GetSpawnYFloor_40E75A(void);
/**
 * @brief Place the craft at the nearest open restart point, at the level's player_StartPosition box, or
 *        at the world centre; build its world matrix and pose and mark its message object targetable.
 * @param cv Per-craft state slot.
 * @param spawnRef World position to search the nearest restart point from, or NULL to use the
 *       player_StartPosition box.
 */
void     __cdecl craft_PlaceAtSpawnPoint_40E765(struct craft_state *cv, math_vec3 *spawnRef);
/**
 * @brief Find the open restart point nearest to a world position.
 * @param origin World position to measure from.
 * @return Nearest open restart point, or NULL when none qualifies.
 */
struct l3d_object *__cdecl craft_FindNearestStartPosBox_40EAEA(math_vec3 *origin);
/**
 * @brief Regenerate health for craft types 0, 1, 5 and 8 at maxHealth/180 per second.
 * @param cv Per-craft state.
 * @param dt Frame delta in seconds.
 * @details Runs only while health > 0, game_DifficultyIndex_705508 != 3, health != maxHealth (NaN
 *          counts as equal) and craft_CriticalDamageVoicePending_5E9384 is non-zero; clamps to
 *          maxHealth.
 */
void     __cdecl craft_TickHealthRegen_40EBE8(struct craft_state *cv, float dt);
/**
 * @brief Per-frame flight integrator and state dispatcher for a player craft.
 * @param cv Per-craft state (the world-slot record of cv->worldSlot).
 * @param dt Frame delta in seconds.
 */
void     __cdecl craft_IntegrateFrame_40ECCE(struct craft_state *cv, float dt);
/**
 * @brief Play the 3D crash-impact sound at the craft, with a terrain or non-terrain sample.
 * @param cv Per-craft state (position at +4, velocity at +0x28).
 * @param isNonTerrainHit false when the craft hit terrain, true when it hit something else.
 * @details Both variants call snd_PlayOneShot3D_58A6E3 with no owning source, the craft position and
 *          velocity, flags 0 and falloff 0.2: - isNonTerrainHit == false (terrain hit): sound 12,
 *          maxDist 24.0, volume args 0x73/0x28. - isNonTerrainHit == true: sound 62, maxDist 20.0,
 *          volume args 0x7A/0x28. Callers pass !outIsTerrainHit from the raycast in
 *          craft_IntegrateFrame_40ECCE (4 sites) and craft_TickTumblingPhysics_412DE0 (4 sites).
 */
void     __cdecl craft_PlayImpactSfx_410EE7(struct craft_state *cv, bool isNonTerrainHit);
/**
 * @brief Play the heavy 3D crash sound (sound 34) at the craft.
 * @param cv Per-craft state.
 * @details snd_PlayOneShot3D_58A6E3 with no owning source, the craft position and velocity, maxDist
 *          24.0, falloff 0.5, flags 0, sound 34, volume args 0x7E/0x32. Played by
 *          craft_IntegrateFrame_40ECCE on raycast result 2 (fatal impact), in addition to
 *          craft_PlayImpactSfx_410EE7.
 */
void     __cdecl craft_PlayFatalImpactSfx_410F46(struct craft_state *cv);
/**
 * @brief Out-of-bounds auto-turn: yaw the craft back toward the world centre.
 * @param cv Per-craft state.
 * @param dt Frame delta in seconds.
 * @details The distance outside the play area (craft_PlayAreaMin/MaxX/Z) is taken from the last axis
 *          test that fails. Outside: sets stateFlags bit 0x2 and, when the craft is not already facing
 *          the centre (cos >= 0.9961946, about 5 deg) and its bank is under 10 deg, writes a heading
 *          step angAccumEuler.x = +-(90 - asin(dot))*dt toward gameLoop_WorldCenter_705460. Inside:
 *          clears bit 0x2.
 *
 * Original: craft.c
 */
void     __cdecl craft_AutoYawTowardWorldCenter_410F71(struct craft_state *cv, float dt);
/**
 * @brief Speak a random "going down" pilot scream (3 cues) with stuck-queue flags.
 */
void     __cdecl craft_SayStuckLine_4111D3(void);
/**
 * @brief Apply the per-frame impulse to the position, drive the impulse force-feedback, clear the
 *        impulse.
 * @param cv Per-craft state.
 * @param dt Frame delta in seconds.
 * @details position += impulseVec3 * dt. With a non-zero impulse, plays FF effect 0xF at gain 100 / 80
 *          / 60 for |impulse| < 0.4 / < 0.8 / otherwise and re-arms craft_HapticRampTimer_645F74 to 40;
 *          with no impulse, replays the effect at the ramp value and lowers it by 10 per frame,
 *          stopping the effect at 0. The impulse is zeroed on every call.
 *
 * Original: craft.c
 */
void     __cdecl craft_ApplyImpulseAndShake_411244(struct craft_state *cv, float dt);
/**
 * @brief Per-frame terrain interaction: skim wake/sound, ceiling and floor clamps, ground-follow for
 *        speeders.
 * @param cv Per-craft state slot.
 * @param dt Frame delta in seconds.
 * @param outPitch In/out pitch delta (deg); blended toward the surface pitch / scaled by the clamps.
 * @param outYaw In: yaw (deg) that defines the heading for the surface angles; not written.
 * @param outRoll In/out roll delta (deg); blended toward the surface roll.
 * @param outPitchLevelFlag Set to 0 while the pitch terrain blend runs (caller passes
 *       craft_PitchAutoLevelFlag_645F70).
 * @param outRollLevelFlag Set to 0 while the roll terrain blend runs (caller's roll auto-level flag).
 */
void     __cdecl craft_TickTerrainPhysics_4113B5(struct craft_state *cv, float dt, float *outPitch, float *outYaw, float *outRoll, uint8_t *outPitchLevelFlag, uint8_t *outRollLevelFlag);
/**
 * @brief Start the craft's skim sound (3D one-shot on cv->soundSource) if it is not already playing.
 * @param cv Per-craft state slot.
 * @details Gated on !cv->soundActive, !mission_PauseFlag_704D28 and slot stateFlags &
 *          CRAFT_STATE_FLAG_ALIVE. Sets cv->soundActive = 1 and calls snd_PlayOneShot3D_58A6E3 at
 *          pose.position / pose.velocity (maxDist 18.0, falloff 0.6, flags 15, vol 0x7D..0x50) with
 *          sample 127 when world_IsWaterAt_4CA7E6 returns 1 (over water) and 126 otherwise.
 */
void     __cdecl craft_StartTerrainSkimSound_412441(struct craft_state *cv);
/**
 * @brief Per-frame update of the skim sound source while it plays.
 * @param cv Per-craft state slot.
 * @details Gated on cv->soundActive, !mission_PauseFlag_704D28 and slot stateFlags &
 *          CRAFT_STATE_FLAG_ALIVE. Calls snd_Update3DSource_58A620(&cv->soundSource, &pose.position,
 *          &pose.axisX, 0x7D); the forward axis goes into the velocity argument.
 */
void     __cdecl craft_TickTerrainSkimSound_412514(struct craft_state *cv);
/**
 * @brief Publish the craft pose into the world-slot matrix and the HOB part-0 render matrix.
 * @param cv Per-craft state.
 * @details Copies position into matrixSlot row 3 (m[9..11]), writes inst->part0.matrix = matrixSlot *
 *          uniform scale (0.021875 for the Falcon, type 5; 0.0125 otherwise) and snapshots
 *          angDeltaEuler into the world-slot lastAngDeltaEuler.
 *
 * Original: craft.c
 */
void     __cdecl craft_SyncMatrixToHobInstance_412571(struct craft_state *cv);
/**
 * @brief Start the craft death sequence: settle state, death camera, force feedback, and splash or
 *        fireball/debris effects.
 * @param cv Per-craft state slot.
 * @param isTerrainImpact 1 when the fatal hit was terrain (enables the water splash); 0 otherwise.
 */
void     __cdecl craft_StartDeathSequence_41263F(struct craft_state *cv, char isTerrainImpact);
/**
 * @brief Keep the craft above the ground: if the ground surface is at or above the craft, put it 0.125
 *        above the surface.
 * @param cv Per-craft state slot.
 * @details world_QueryHeightAndNormal_4C8BA0 at pose.position.{x,z} fills a world_query_result; when
 *          result.position.y <= pose.position.y (Y-down: craft at or below the surface) or the compare
 *          is unordered, pose.position.y = result.position.y - 0.125.
 */
void     __cdecl craft_ClampToGround_412B23(struct craft_state *cv);
/**
 * @brief Put the craft into the tumbling state: random spin, scenic camera, stuck speech line,
 *        fire/debris emitter.
 * @param cv Per-craft state slot.
 */
void     __cdecl craft_EnterStuckState_412B6D(struct craft_state *cv);
/**
 * @brief Lay the wreck flat on land and leave a ground decal; does nothing over water.
 * @param cv Per-craft state slot.
 * @details If world_IsWaterAt_4CA7E6 is not 1: axisX.y = 0 and normalise, axisY = (0,1,0),
 *          math_MatrixOrthonormalize_46F4C8, rebuild the slot matrixSlot from the pose and
 *          shadows_SpawnStaticDecal_488456(&pose, 0.375, 0.46875, textureClass 0xC).
 */
void     __cdecl craft_LayWreckFlatOnLand_412D2D(struct craft_state *cv);
/**
 * @brief Per-frame integrator of the tumbling state (stateFlags 0x8): nose drop, spin, accelerating
 *        fall, impact handling.
 * @param cv Per-craft state slot.
 * @param dt Frame delta in seconds.
 */
void     __cdecl craft_TickTumblingPhysics_412DE0(struct craft_state *cv, float dt);
/**
 * @brief Per-frame integrator of the post-crash settle state (stateFlags 0x10): wreck drift, ground
 *        clamp, orbit-cam damping.
 * @param cv Per-craft state slot.
 * @param dt Frame delta in seconds.
 * @details phaseTimer -= dt. While > 0: if velocity.x > 0 or velocity.z > 0 the wreck moves by
 *          velocity*dt in x/z, velocity *= 0.75 and is zeroed (with velMag) below length 0.025; then
 *          craft_ClampToGround_412B23, a 0-degree quaternion rotate of axisY, orthonormalise,
 *          matrixSlot rebuild and craft_SyncMatrixToHobInstance_412571; with an active camera of
 *          subtype 4 its orbitYawRate moves 0.5 per frame toward 0. When the timer runs out (<= 0 or
 *          unordered): stateFlags |= 0x100 and craft_EnterFinalExplosion_4134BC.
 */
void     __cdecl craft_TickPostCrashSettle_4131B8(struct craft_state *cv, float dt);
/**
 * @brief Enter the final-explosion state (stateFlags 0x20) and report the player death to the game
 *        loop.
 * @param cv Per-craft state slot.
 * @details Returns at once if the slot stateFlags has 0x20. Otherwise stateFlags = (flags & ~0x19) |
 *          0x20, phaseTimer = 20.0, health = 0, orthonormalise, craft_ClampToGround_412B23. When
 *          !mission_PauseFlag_704D28: gameLoop_DeadPlayerSlot_704D34 = worldSlot (byte) and
 *          mission_ModeFlags_704D38 |= 0x2; the game loop reads that slot for the lives count and the
 *          respawn target.
 *
 * Original: craft.c
 */
void     __cdecl craft_EnterFinalExplosion_4134BC(struct craft_state *cv);
/**
 * @brief Per-frame handler for the FINAL_EXPLOSION craft state; empty.
 * @param cv Per-craft state (ignored).
 * @param dt Frame time in seconds (ignored).
 * @details craft_IntegrateFrame_40ECCE calls it with (cv, dt) while stateFlags has
 *          CRAFT_STATE_FLAG_FINAL_EXPLOSION (0x20) set and then ends the frame. The body does nothing;
 *          the arguments are pushed by the caller and ignored.
 */
void     __cdecl craft_Nop_TickFinalExplosion_41356E(struct craft_state *cv, float dt);
/**
 * @brief Report whether the craft is still inside its post-spawn damage grace period.
 * @param cv Per-craft state.
 * @return true while the grace period lasts.
 */
bool     __cdecl craft_IsInPostSpawnGrace_413576(struct craft_state *cv);
/**
 * @brief Count down the training-grace phase timer and return the craft to plain flight when it
 *        expires.
 * @param cv Per-craft state.
 * @param dt Frame time in seconds.
 * @details Dispatched by craft_IntegrateFrame_40ECCE while stateFlags has
 *          CRAFT_STATE_FLAG_TRAINING_GRACE (0x40) set; craft_BeginPlayerSession_413601 starts
 *          cv->phaseTimer at 2.0 in that state. Subtracts dt (double math, float store); when the timer
 *          is <= 0 (NaN counts as expired), sets cv->stateFlags = CRAFT_STATE_FLAG_ALIVE (0x1), which
 *          clears the grace bit and every other flag.
 */
void     __cdecl craft_TickTrainingGrace_4135C5(struct craft_state *cv, float dt);
/**
 * @brief Reset a player craft for a new session or a respawn: speech state, velocity, session message
 *        node, boost and grace timers, camera, force-feedback effect set.
 * @param cv Per-craft state slot (world_CraftSlots_704D40[slot].cv).
 */
void     __cdecl craft_BeginPlayerSession_413601(struct craft_state *cv);
/**
 * @brief Clear the 14 spoken flags and fill the 14-entry craft speech-cue table for the current level.
 */
void     __cdecl craft_InitLevelSpeechTable_41384E(void);
/**
 * @brief Zero the craft's pending impulse vector (cv->impulseVec3).
 * @param cv Per-craft state.
 * @details Writes z, y, x in that order.
 *
 * Original: craft.c
 */
void     __cdecl craft_ClearImpulseVec3_413A19(struct craft_state *cv);
/**
 * @brief Reset the two terrain-follow blend trackers (craft_TerrainPitchBlend_645A48,
 *        craft_TerrainRollBlend_645C60) to 0.
 * @details Both globals are blended by craft_TickTerrainPhysics_4113B5.
 *
 * Original: craft.c
 */
void     __cdecl craft_ResetTerrainLerp_413A45(void);
/**
 * @brief Discard pending controller events 0, 2, 1, 15 and 33 for the craft's input device.
 * @param cv Per-craft state (cv->worldSlot selects the device filter).
 * @details Calls controller_ConsumeEvent_46861E(cv->worldSlot, code) for each code, in that order, so
 *          stale input from before the session start does not fire.
 *
 * Original: craft.c
 */
void     __cdecl craft_FlushControllerEvents_413A5E(struct craft_state *cv);
/**
 * @brief Craft MSG_EVENT_HIT handler body: impact FX, damage, force-feedback pulse, roll/pitch kick,
 *        cockpit shake and the "leader hit" command to the wingmen.
 * @param cv Per-craft state slot.
 * @param collisionEvent MSG_EVENT_HIT payload (damage_event): weaponClass, damageAmount, impactOrigin
 *       (world_query_result: position + normal, or NULL).
 */
void     __cdecl craft_HandleCollision_413AD6(struct craft_state *cv, struct damage_event *collisionEvent);
/**
 * @brief Play the 3D "hit by something" damage sound (sound 27) at the craft.
 * @param cv Per-craft state.
 * @details snd_PlayOneShot3D_58A6E3 with no owning source, craft position and velocity, maxDist 24.0,
 *          falloff 0.6, flags 0, sound 27, volume args 0x7F/0x5A.
 */
void     __cdecl craft_PlayDamageSound_413E8E(struct craft_state *cv);
/**
 * @brief Subtract damage from cv->health; when the craft survives play a craft-specific damage line or
 *        a random callout, otherwise enter the stuck/death state.
 * @param cv Per-craft state slot.
 * @param damageAmount Damage to subtract from cv->health.
 * @return 0 if the craft survived, 1 if the stuck/death path was taken.
 *
 * Original: craft.c
 */
char     __cdecl craft_ApplyDamage_413EB9(struct craft_state *cv, float damageAmount);
/**
 * @brief Maybe play a random pilot callout after a hit, gated by the speech cooldown and a 50% roll.
 * @param cv Per-craft state slot (craftType, health, maxHealth).
 */
void     __cdecl craft_SayRandomCallout_41416D(struct craft_state *cv);
/**
 * @brief Kill a craft outright: health -1, scream cue 249, then enter the stuck (crash) state.
 * @param cv Per-craft state.
 * @details Sets cv->health = -1.0, speaks cue 249 (CUE_HEY_249) at volume 115 with SUBTITLES_SHOW |
 *          PREEMPT, sets craft_SuppressStuckLinePreempt_645F6C = 1 (so the stuck line spoken by
 *          craft_EnterStuckState_412B6D does not preempt cue 249) and calls
 *          craft_EnterStuckState_412B6D(cv).
 */
void     __cdecl craft_ForceFatalDestroy_4143FF(struct craft_state *cv);
/**
 * @brief Register the force-feedback target craft (cv != NULL) or play the proximity force-feedback
 *        effect when a blast is near it (cv == NULL).
 * @param cv Craft to register, or NULL for the proximity test.
 * @param origin Blast position (proximity test only).
 * @param strength Shock-ring strength from the caller; unused.
 * @param radiusScale Multiplier on the 5.0 / 7.0 base radius.
 * @param lifetime Shock-ring lifetime from the caller; unused.
 * @return 1 when registered or the effect was played, 0 otherwise.
 * @details Both callers push 5 arguments; strength and lifetime are not read.
 */
char     __cdecl craft_FfProximityPing_414437(struct craft_state *cv, math_vec3 *origin, float strength, float radiusScale, float lifetime);
/**
 * @brief Message handler of the engine-sound child object of a craft: plays a looping 3D engine sample
 *        on the target craft and bends its pitch with nose attitude and speed.
 * @param obj Engine-sound message object.
 * @param eventType Message event (low 16 bits used).
 * @param data MSG_EVENT_INIT payload; not read for the other events.
 * @return Always 1.
 */
int      __cdecl craft_EngineSoundHandler_414510(struct message_object *obj, uint16_t eventType, struct craft_engine_sound_initData *data);
/**
 * @brief Sweep the craft's per-frame motion from six body points against objects and the heightmap,
 *        then deflect, stop or floor-clamp the craft.
 * @param cv Craft state; pose, velMag and angAccumEuler are updated.
 * @param dt Frame time step; scales the ray and the rotation steps.
 * @param outPitchAccum In/out pitch accumulator (degrees).
 * @param outYawAccum In/out yaw accumulator (degrees).
 * @param outRollAccum Not used.
 * @param outIsTerrainHit Written only for a non-zero result: 1 terrain, 0 object.
 * @return 0 no collision, 1 deflected, 2 stopped (velocity zeroed).
 * @details Ray = cv->pose.velocity * dt. Returns 0 at once when dt == 0 (an unordered dt also returns
 *          0). A zero ray (an unordered component counts as zero) skips to the floor clamp.
 */
char     __cdecl craft_TickCollisionRaycast_415750(struct craft_state *cv, float dt, float *outPitchAccum, float *outYawAccum, float *outRollAccum, uint8_t *outIsTerrainHit);
/**
 * @brief Return the first object of a message category, other than the caller, whose bounding volume
 *        the ray hits.
 * @param origin Ray start.
 * @param rayDir Ray vector (end = origin + rayDir).
 * @param selfMsgId Message id to skip.
 * @param unused Not read (craft_TickCollisionRaycast_415750 passes the dt bits).
 * @param outResult Filled by the ray test of the returned object.
 * @param category Group id to scan (a message_GroupIds_7071A0 entry).
 * @return Message id of the hit object, or 0xFFFF.
 */
uint16_t __cdecl craft_FindTargetByRay_4165BC(math_vec3 *origin, math_vec3 *rayDir, uint16_t selfMsgId, int unused, struct world_query_result *outResult, uint16_t category);
/**
 * @brief Store the session throttle tuning of the active craft.
 * @param minThrottle Target at axis -0.95 and below.
 * @param neutralThrottle Target with the axis inside the deadzone.
 * @param maxThrottle Target at axis +0.9 and above.
 * @param accumulatorGain Gain of axis -> *accumulator in craft_InterpolateThrottle_419FB3.
 * @param boostDecayStep Twice the per-call decrease while the boost timer runs.
 * @param riseStep Per-call increase toward a higher target.
 * @param cv Craft state (craftType, speedAccelStep, speedDecelStep).
 * @details craft_LastThrottleInt_708158 = -65535 (no previous value). In craft_FlightModel_646150: both
 *          axis deadzones (+0x10 negative side, +0x20 positive side) = 0.2f, rangeBelowCenter = neutral
 *          - min, rangeAboveCenter = max - neutral, the six parameters copied (plain moves),
 *          ffKickThresholdPos = cv->speedAccelStep, ffKickThresholdNeg = cv->speedDecelStep.
 *          craft_ThrottleStepScale_708154 = (int)(5500.0f / (max - neutral)), the difference not
 *          rounded to float, the quotient truncated. craft_FlightModelCraftType_5E9BC4 = cv->craftType.
 *          Each craft BeginSession calls it, e.g. A-wing (2.25, 3.0, 5.625, 0.375, 0.09375, 0.09375).
 */
void     __cdecl craft_ConfigureFlightModel_419F00(float minThrottle, float neutralThrottle, float maxThrottle, float accumulatorGain, float boostDecayStep, float riseStep, struct craft_state *cv);
/**
 * @brief Move *throttle toward the throttle-axis target and integrate the axis into *accumulator.
 * @param throttle In/out throttle value.
 * @param accumulator In/out accumulator.
 * @param boostActive Low byte non-zero re-arms the 2 s timer.
 * @param dt Frame time step.
 */
void     __cdecl craft_InterpolateThrottle_419FB3(float *throttle, float *accumulator, char boostActive, float dt);
/**
 * @brief Classify player 1's throttle axis as forward (1), neutral (0) or reverse (-1).
 * @return 1 forward, 0 neutral, -1 reverse.
 */
int      __cdecl craft_ClassifyThrottleAxis_41A148(void);
/**
 * @brief Drive the engine force-feedback effects from this frame's throttle change.
 * @param newThrottle Throttle value of this frame (the caller's throttle after interpolation).
 * @param prevThrottle Value the change is measured against (callers pass cv->velMag).
 * @param throttleScale Divisor of prevThrottle in the range and parameter math (1.0, or a per-craft
 *       scale).
 * @param snapFlag Low byte non-zero enables effects 1 and 2.
 * @param useStallFx Low byte non-zero sends 0x251C instead of the computed parameter.
 */
void     __cdecl craft_TickThrottleFfAndPitch_41A183(float newThrottle, float prevThrottle, float throttleScale, char snapFlag, char useStallFx);

/* ================================================================== */
/*  craft-owned globals -- definitions in craft_globals.c              */
/* ================================================================== */

extern uint16_t craft_TargetableCategories_5E8A00[8];
extern int      craft_RandomChatterIds_5E9350[6];
extern int      craft_CalamariChatterIds_5E9368[6];
extern int      craft_LastSpokenSpeechId_5E9380;
extern uint8_t  craft_CriticalDamageVoicePending_5E9384;
extern int16_t  craft_OrphanedTuningTable_5E9388[62];
extern math_vec3 craft_WorldUpVec3_5E9700;
extern uint16_t craft_CollisionCategoryList_5E970C[2];
extern char    *craft_CollisionAnchorNames_5E9710[5];
extern uint16_t craft_FlightModelCraftType_5E9BC4;
extern uint8_t  craft_EngineFxDirty_5E9BC8;
extern float    craft_TerrainPitchBlend_645A48;
extern float    craft_PlayAreaMaxX_645A4C;
extern float    craft_PlayAreaMaxZ_645A50;
extern float    craft_TerrainRollBlend_645C60;
extern float    craft_PlayAreaMaxY_645E70;
extern float    craft_PlayAreaMinX_645E74;
extern float    craft_PlayAreaMinZ_645E78;
extern float    craft_PlayAreaMinY_645E7C;
extern int      craft_LevelSpeechTable_645E80[14];
/* One flag per craft_LevelSpeechTable_645E80 entry. */
extern char     craft_LevelSpeechSpokenFlags_645F58[14];
extern float    craft_SpeechCooldown_645F68;
extern uint8_t  craft_SuppressStuckLinePreempt_645F6C;
extern uint8_t  craft_PitchAutoLevelFlag_645F70;
extern int      craft_HapticRampTimer_645F74;
extern struct craft_state *craft_FfPingTargetCv_645F78;
extern float    craft_BoostTimer_646180;
extern float    craft_LastFxThrottle_646184;
extern char     craft_ThrottleLimitLatch_646188;
extern char     craft_EngineFfActive_64618C;
/* 0x704223 (the mission secondary-weapon selection) is a field of
 * game_LevelState_704220, not a craft.lib global -- see game/level_state.h.
 * craft_SecondaryWeaponType_704942 / craft_SecondaryWeaponCount_704943 are
 * fields of game_SessionState_704940 (same header). */
extern int      craft_ThrottleStepScale_708154;
extern int      craft_LastThrottleInt_708158;

#ifdef __cplusplus
}
#endif
