#pragma once

/**
 * @file tieFighter.h
 * @brief Public API for tieFighter.lib -- the TIE-family AI craft driver.
 *
 * Covers the 5 TIE-family variants (fighter / interceptor / bomber / TIE-D /
 * cloud car v_tcc_hi): spawn + AI attach, per-tick flight / secondary-fire /
 * ramming integrators, the death / splash cascades, the primary-fire AI
 * behaviour callback, the projectile-impact classifier, and the family of SFX
 * one-shot helpers.
 *
 * Original source: TIE_Fighter.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct tieFighter_state;             /* mirrored in tieFighter_internal.h */
struct message_object;               /* mirrored in tieFighter_internal.h */
struct math_pose;           /* from math/types.h */

/** @brief message_event_type code (mirrors engine enum). */
typedef uint16_t tieFighter_message_event_type;

/**
 * @brief Message handler of the TIE family (fighter, interceptor, bomber, TIE-D, cloud car).
 * @param self Message object; vars = tieFighter_state.
 * @param eventType Event code.
 * @param data Event payload (see cases).
 * @return Always 1.
 *
 * Original: TIE_Fighter.c
 */
int __cdecl tieFighter_HandleMessage_4AE850(struct message_object *self,
                                            tieFighter_message_event_type eventType, void *data);

/**
 * @brief Start the looping engine sound (non cloud-car variants).
 * @param self TIE state.
 * @details Sets motorLoopActive = 1, pitchWheel14 = 0x2000, then snd_StartLoopSource3D(engineSource,
 *          position, velocity, maxDist 21.0f, falloff 0.6f, sourceFlags 15, soundId 7, loopFlags 1,
 *          minVol 0x7F, maxVol 0x28).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_StartEngineLoopNonHi_4AFCA0(struct tieFighter_state *self);

/**
 * @brief Start the looping engine sound of the cloud car (v_tcc_hi).
 * @param self TIE state.
 * @details Sets motorLoopActive = 1, pitchWheel14 = 0x2000, then snd_StartLoopSource3D(engineSource,
 *          position, velocity, maxDist 12.0f, falloff 0.6f, sourceFlags 15, soundId 81, loopFlags 1,
 *          minVol 0x7F, maxVol 0x3C).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_StartEngineLoopHi_4AFCE4(struct tieFighter_state *self);

/**
 * @brief Play the land crash one-shot (non cloud-car variants).
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 24.0f, falloff 0.8f, flags 0, soundId
 *          33, minVol 0x7F, maxVol 0x50).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayLandImpactSfxNonHi_4AFD28(math_pose *xform);

/**
 * @brief Play the water crash one-shot (non cloud-car variants).
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 20.0f, falloff 0.8f, flags 0, soundId
 *          115, minVol 0x7F, maxVol 0x50).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayWaterImpactSfxNonHi_4AFD50(math_pose *xform);

/**
 * @brief Play the land crash one-shot of the cloud car.
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 24.0f, falloff 0.8f, flags 0, soundId
 *          33, minVol 0x7F, maxVol 0x50; same values as the non cloud-car copy).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayLandImpactSfxHi_4AFD78(math_pose *xform);

/**
 * @brief Play the water crash one-shot of the cloud car.
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 20.0f, falloff 0.8f, flags 0, soundId
 *          115, minVol 0x7F, maxVol 0x50; same values as the non cloud-car copy).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayWaterImpactSfxHi_4AFDA0(math_pose *xform);

/**
 * @brief Play the hit one-shot (non cloud-car variants).
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 24.0f, falloff 0.5f, flags 0, soundId
 *          42, minVol 0x7D, maxVol 0x5A).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayHitSfxNonHi_4AFDC8(math_pose *xform);

/**
 * @brief Play the hit one-shot of the cloud car.
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 12.0f, falloff 0.5f, flags 0, soundId
 *          42, minVol 0x6E, maxVol 0x50).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayHitSfxHi_4AFDF0(math_pose *xform);

/**
 * @brief AI attach callback (onInit of aiSys_AttachToCraft_40AC10).
 * @param self Message object of the craft.
 * @details flyState = 0, fireArmed = 0, field88 = 0; caches the hit points (def+0x6C); target search
 *          with def->searchAngleDegPrim/RangePrim/AngleDegSec/RangeSec [difficulty];
 *          ai_SetFaction(def->faction, full dword); registers tieFighter_PrimaryFire_4AFF2D in the
 *          primary behaviour slot with the def's fire interval parameters, scalar 10.0f, maxRange
 *          15.0f, initAngle 0.
 */
void __cdecl tieFighter_OnInit_4AFE18(struct message_object *self);

/**
 * @brief Primary laser behaviour callback.
 * @param self Message object of the craft.
 * @param phase 0 = pre-aim, other = fire.
 * @return 0.
 */
int __cdecl tieFighter_PrimaryFire_4AFF2D(struct message_object *self, int phase);

/**
 * @brief Play the laser fire one-shot.
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 10.0f, falloff 0.4f, flags 0, soundId
 *          11, minVol 0x6E, maxVol 0x3C).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayPrimaryFireSfx_4B031C(math_pose *xform);

/**
 * @brief Play the cloud-car laser fire one-shot.
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 15.0f, falloff 0.2f, flags 0, soundId
 *          49, minVol 0x6E, maxVol 0x3C).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlaySecondaryFireSfx_4B0344(math_pose *xform);

/**
 * @brief Death-spin integration (fly state 2, RAMMING).
 * @param self TIE state.
 * @param dt Frame time in seconds.
 * @details position += velocity * dt; ram sweep (damage 100) -> state 3; velocity.y += 2.2f * dt (Y
 *          down); if the terrain height is below the craft (height < position.y): clamp and state = 3 +
 *          world_IsWaterAt; rotate axisX and axisY by -ramSpinSpeed degrees about ramSpinAxis (per
 *          tick, not dt scaled); pitchWheel14 += (int)(dt * 2497.561f) as a 16-bit add, clamped to
 *          0x3FFF.
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_TickRamming_4B036C(struct tieFighter_state *self, float dt);

/**
 * @brief Tick the primary fire slot and the bomber bomb run.
 * @param self TIE state.
 * @param dt Frame time in seconds.
 * @details Ticks behaviour slot 0 while ai_TargetInSecondaryCone is true. When fireArmed: fireTimer -=
 *          dt; at <= 0 (or NaN): if def->bombCount[difficulty] <= 0 disarm, else decrement it in the
 *          def record, reload the timer, take anchor "c", bomb velocity (0, 4, 0) or craft velocity +
 *          (0, 4, 0), fire WPN_TYPE_BOMB_HEAVY with the weapon power scale temporarily set to
 *          firePowerScale, send PROJECTILE_COMMAND 6 (value = firePingArg), play the bomb sound, disarm
 *          when --fireShotsLeft <= 0.
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_TickSecondaryFire_4B0520(struct tieFighter_state *self, float dt);

/**
 * @brief Play the bomb drop one-shot.
 * @param xform Pose; position and velocity feed the 3D source.
 * @details snd_PlayOneShot3D(slot 0, position, velocity, maxDist 14.0f, falloff 0.8f, flags 0, soundId
 *          48, minVol 0x6E, maxVol 0x3C).
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayBomberFireSfx_4B071F(math_pose *xform);

/**
 * @brief Pick the death mode of a TIE that has just lost its last hit point.
 * @param self TIE state.
 * @param projectileMsgId damage_event.projectileMsgId (its pose axisX is the shot direction).
 * @param attackerMsgId damage_event.senderTargetMsgId.
 * @param weaponClass damage_event.weaponClass (zero-extended).
 * @details Mode 1 (default): RAMMING, wantsDebris, one trail emitter by rand() % 3 (0 water mist, 1
 *          debris fire, 2 smoke puff). Mode 0: weaponClass 0 from the player craft within 3.0 units and
 *          dot(projectile axisX, own axisX) < -0.9397f: fire burst, big shock ring, DESPAWNING and, on
 *          rand() & 1, 3..4 debris chunks. Mode 2 (WPN_TYPE_ION_CANNON): RAMMING + wantsDebris only.
 *          All modes: random unit ramSpinAxis, ramSpinSpeed = fabs((r - 64) / 6.4f) + 8, and
 *          tieFighter_PlayLateMotorSfx_4B0BB9 except for the cloud car.
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_HandleProjectileImpact_4B0747(struct tieFighter_state *self,
                                                      uint16_t projectileMsgId, uint16_t attackerMsgId,
                                                      int weaponClass);

/**
 * @brief Death-spin sound: one-shot plus full engine volume.
 * @param self TIE state.
 * @details If motorLoopActive: snd_PlayOneShot3D(slot 0, position, velocity, maxDist 24.0f, falloff
 *          0.8f, flags 0, soundId 1, minVol 0x7F, maxVol 0x50), then broadcast volume 127 on the engine
 *          voice.
 *
 * Original: TIE_Fighter.c
 */
void __cdecl tieFighter_PlayLateMotorSfx_4B0BB9(struct tieFighter_state *self);

#ifdef __cplusplus
}
#endif
