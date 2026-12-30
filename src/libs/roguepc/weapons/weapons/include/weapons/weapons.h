/**
 * @file weapons.h
 * @brief Public API for the weapons subsystem: projectile spawn, tile-light
 *        flashes, ray queries against message categories, and the module
 *        init / shutdown lifecycle.
 *
 * Reimplementation of the binary's weapons.c module
 * (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c). The subsystem owns the
 * per-type model table, the weapon power table, the explosion light palette
 * and the laser sound-channel pool.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "math/types.h"

/* Forward-declared incomplete cross-module types (passed by pointer). */
struct message_object;
struct world_query_result;

/**
 * @brief Projectile / weapon class selector. Spawned by
 *        weapons_SpawnProjectile_4C3D33 and carried as
 *        damage_event::weaponClass in MSG_EVENT_HIT payloads.
 *
 * Original: weapons_ProjectileType.
 */
enum weapons_ProjectileType
{
    WPN_TYPE_LASER_BASIC        = 0x0,
    WPN_TYPE_LASER_BASIC_HOMING = 0x1,
    WPN_TYPE_LASER_VARIANT_2    = 0x2,
    WPN_TYPE_LASER_VARIANT_3    = 0x3,
    WPN_TYPE_LASER_VARIANT_4    = 0x4,
    WPN_TYPE_LASER_VARIANT_5    = 0x5,
    WPN_TYPE_LASER_HEAVY        = 0x6,
    /** Never spawned: weapon class of collision, crash and scripted damage. */
    WPN_TYPE_NON_PROJECTILE     = 0x7,
    WPN_TYPE_BOMB_FAST          = 0x8,
    WPN_TYPE_BOMB_HEAVY         = 0x9,
    WPN_TYPE_MISSILE_FAST       = 0xA,
    WPN_TYPE_MISSILE_HEAVY      = 0xB,
    /** Model "ion_laser", driven by the laser handler. */
    WPN_TYPE_ION_CANNON         = 0xC,
    /** Model "ph_torp", driven by the missile handler. */
    WPN_TYPE_PROTON_TORP        = 0xD,
    WPN_TYPE_CLUSTER_MISSILE    = 0xE,
};

/* ------------------------------------------------------------------ */
/*  Public API                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Find the target whose bounding sphere the ray from sourcePos hits at the smallest fraction,
 *        scanning every message_object of a category.
 * @param sourcePos Ray pose: position = origin, velocity = direction.
 * @param maxDistance Ray length scalar applied to sourcePos->velocity.
 * @param selfId Message id skipped by the scan; 0xFFFF skips nothing.
 * @param targetCategory Message category to enumerate.
 * @param outResult Receives the sphere-test result of the last hit tested (not necessarily the
 *       nearest); must not be NULL.
 * @return Message id of the nearest target hit; 0xFFFF when none.
 */
uint16_t __cdecl weapons_FindNearestTargetHit_4C3A70(const math_pose *sourcePos,
                                                     float maxDistance,
                                                     uint16_t selfId,
                                                     uint16_t targetCategory,
                                                     struct world_query_result *outResult);

/**
 * @brief Return the first target (category iteration order) whose bounding sphere the ray from
 *        sourcePos hits.
 * @param sourcePos Ray pose: position = origin, velocity = direction.
 * @param selfId Message id always skipped.
 * @param maxDistance Ray length scalar applied to sourcePos->velocity.
 * @param alsoSkipId Second message id to skip (0xFFFF = none).
 * @param targetCategory Message category to enumerate.
 * @param outResult Receives the first hit's result, or NULL.
 * @return Message id of the first target hit; 0xFFFF when none.
 */
uint16_t __cdecl weapons_FindFirstTargetHit_4C3B73(const math_pose *sourcePos,
                                                   uint16_t selfId,
                                                   float maxDistance,
                                                   uint16_t alsoSkipId,
                                                   uint16_t targetCategory,
                                                   struct world_query_result *outResult);

/**
 * @brief Spawn a short-lived tile-light flash (lights_PAL rows 0..16) 1.0 above worldPos.
 * @param worldPos Flash centre.
 * @return Message id of the tile-light object.
 */
uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos);

/**
 * @brief Spawn a short-lived tile-light flash using lights_PAL rows colorBaseIdx .. colorBaseIdx + 16.
 * @param worldPos Flash centre.
 * @param colorBaseIdx First palette row of the animation range.
 * @return Message id of the tile-light object.
 */
uint16_t __cdecl weapons_SpawnTileLightColored_4C3CC8(const math_vec3 *worldPos, uint8_t colorBaseIdx);

/**
 * @brief Spawn one projectile message object of the given type.
 * @param weaponType Projectile type (0..14).
 * @param sourceMsgId Message id of the shooter.
 * @param xformPtr Spawn pose, copied by the handler.
 * @param modelScaleVec Per-axis model scale (times 0.25); may be NULL except for types 6 and 14.
 * @param emitTileLight Non-zero lets the laser handler attach a moving tile light.
 * @param velocityScalar Speed along the pose's forward axis.
 * @param powerScale Multiplier applied to the table power.
 * @return Message id of the new projectile.
 *
 * Original: weapons.c
 */
uint16_t __cdecl weapons_SpawnProjectile_4C3D33(enum weapons_ProjectileType weaponType,
                                                uint16_t sourceMsgId,
                                                const math_pose *xformPtr,
                                                const math_vec3 *modelScaleVec,
                                                int16_t emitTileLight,
                                                float velocityScalar,
                                                float powerScale);

/**
 * @brief Initialise the weapons module (models, palette, power table, sound-channel pools).
 * @details Pair with weapons_ShutdownModule_4C64C8. A file "lights_PAL" that is missing, cannot be read or has less than
 *          1024 bytes ends the program.
 *
 * Original: weapons.c
 */
void __cdecl weapons_InitModule_4C632F(void);

/**
 * @brief Release the weapons module's heap allocations.
 */
void __cdecl weapons_ShutdownModule_4C64C8(void);

#ifdef __cplusplus
}
#endif
