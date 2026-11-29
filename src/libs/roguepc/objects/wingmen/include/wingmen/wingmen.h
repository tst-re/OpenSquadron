#pragma once

/**
 * @file wingmen.h
 * @brief Public API for wingmen.lib -- the AI-flown player-wingman craft driver
 *        (X-Wing / Y-Wing / A-Wing / V-Wing / Snowspeeder / Falcon / TIE / T-16).
 *
 * Original module: Wingmen.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;
struct wingman_state;       /* defined in wingmen_internal.h */

/**
 * @brief Wingman entity message dispatcher.
 * @param self Owning message_object; self->vars is a wingman_state.
 * @param eventType message_event_type enum value.
 * @param data Per-event payload.
 * @return Always 1.
 *
 * Original: Wingmen.c
 */
int __cdecl wingmen_HandleMessage_4B5AC0(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Post-attach AI callback for newly-spawned wingmen.
 * @param self Owning message_object (state lives in self->vars).
 * @param initData Forwarded aiSys init payload (unused).
 * @param reserved Reserved aiSys slot (unused).
 */
void __cdecl wingmen_AiPostAttachCallback_4B6930(struct message_object *self, void *initData, int reserved);

/**
 * @brief Bind the per-class AI behavior callback for a wingman.
 * @param wman Owning wingman state.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_RegisterBehaviorCallback_4B6ABE(struct wingman_state *wman);

/**
 * @brief Play the wingman's per-hit reaction one-shot.
 * @param xform World transform of the wingman.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_PlayHitSfx_4B6DE6(math_pose *xform);

/**
 * @brief Play the wingman's explosion one-shot on destruction.
 * @param xform World transform of the wingman.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_PlayExplosionSfx_4B6E0E(math_pose *xform);

/**
 * @brief AI fire-callback for the X-Wing wingman (behaviorClass 0).
 * @param self Owning message_object.
 * @return Always 0.
 */
int __cdecl wingmen_FireXWing_4B6E36(struct message_object *self);

/**
 * @brief Shared projectile-fire worker for all wingman AI callbacks.
 * @param wman Owning wingman state.
 * @param axes Muzzle anchor world transform.
 * @param reserved Reserved (always 0).
 * @param weaponMode Weapon-mode discriminator.
 * @return 1 if fired, 0 if line-of-fire blocked.
 *
 * Original: Wingmen.c
 */
char __cdecl wingmen_FireProjectileWorker_4B6FFB(struct wingman_state *wman, math_pose *axes,
                                                 int reserved, int weaponMode);

/**
 * @brief AI fire-callback for the Y-Wing wingman (behaviorClass 1).
 * @param self Owning message_object.
 * @param tickIdx AI callback tick index.
 * @return Always 0.
 */
int __cdecl wingmen_FireYWing_4B727E(struct message_object *self, int tickIdx);

/**
 * @brief AI fire-callback for the A-Wing wingman (behaviorClass 2).
 * @param self Owning message_object.
 * @return Always 0.
 */
int __cdecl wingmen_FireAWing_4B7488(struct message_object *self);

/**
 * @brief AI fire-callback for the V-Wing wingman (behaviorClass 3).
 * @param self Owning message_object.
 * @return Always 0.
 */
int __cdecl wingmen_FireVWing_4B7567(struct message_object *self);

/**
 * @brief AI fire-callback for the Snowspeeder wingman (behaviorClass 4).
 * @param self Owning message_object.
 * @return Always 0.
 */
int __cdecl wingmen_FireSpeeder_4B7646(struct message_object *self);

/**
 * @brief AI fire-callback for the Millennium Falcon wingman (behaviorClass 5).
 * @param self Owning message_object.
 * @return Always 0.
 */
int __cdecl wingmen_FireFalcon_4B7714(struct message_object *self);

/**
 * @brief AI fire-callback for the TIE Fighter wingman (behaviorClass 6).
 * @return Always 1.
 */
int __cdecl wingmen_FireTie_4B781D(void);

/**
 * @brief AI fire-callback for the T-16 Skyhopper wingman (behaviorClass 7).
 * @param self Owning message_object.
 * @return Always 0.
 */
int __cdecl wingmen_FireT16_4B7827(struct message_object *self);

/**
 * @brief Trigger one of four per-craft pilot chatter events.
 * @param wman Owning wingman state.
 * @param a2_unused Unused; preserved per calling convention.
 * @param chatterEvent Event-kind discriminator.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_PlayPilotChatter_4B7906(struct wingman_state *wman, int a2_unused, int chatterEvent);

/**
 * @brief Spawn the layered death-FX particle emitters.
 * @param wman Owning wingman state.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_SpawnDeathFx_4B80F4(struct wingman_state *wman);

/**
 * @brief Per-frame tick for the wingman's post-shot-down crash sequence.
 * @param wman Owning wingman state.
 * @param dt Tick delta in seconds.
 * @return Always 0.
 *
 * Original: Wingmen.c
 */
int __cdecl wingmen_TickCrashSequence_4B83D4(struct wingman_state *wman, float dt);

/**
 * @brief Play the wingman's repeating crash-spiral one-shot.
 * @param xform World transform of the wingman.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_PlayCrashLoopSfx_4B88D8(math_pose *xform);

/**
 * @brief Play the wingman's ground-impact one-shot.
 * @param xform World transform of the wingman.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_PlayGroundImpactSfx_4B8900(math_pose *xform);

/**
 * @brief Per-frame wing-bank animation and engine audio update.
 * @param wman Owning wingman state.
 * @param dt Tick delta in seconds.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_TickWingsAndAudio_4B8928(struct wingman_state *wman, float dt);

/**
 * @brief Stop the wingman's 3D engine loop on destruction.
 * @param wman Owning wingman state.
 *
 * Original: Wingmen.c
 */
void __cdecl wingmen_HandleDestroy_4B8B10(struct wingman_state *wman);

#ifdef __cplusplus
}
#endif
