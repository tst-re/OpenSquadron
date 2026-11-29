/**
 * @file weapons_spawn.c
 * @brief Projectile spawner: picks the handler, power row and scale for a
 *        weapon type and builds the MSG_EVENT_INIT payload.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

uint16_t __cdecl weapons_SpawnProjectile_4C3D33(
        enum weapons_ProjectileType weaponType,
        uint16_t sourceMsgId,
        const math_pose *xformPtr,
        const math_vec3 *modelScaleVec,
        int16_t emitTileLight,
        float velocityScalar,
        float powerScale)
{
  uint16_t projectileMsgId;
  /* MSG_EVENT_INIT payload of the spawned handler: struct weapons_ProjectileSpawnData. */
  struct weapons_ProjectileSpawnData spawn;

  if ( !game_CutsceneActive_7041CF && sourceMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) )
    ++mission_RunStats_7041D0.shotsFired;
  spawn.speed = velocityScalar;
  spawn.xform = xformPtr;
  spawn.weaponType = weaponType;
  spawn.sourceMsgId = sourceMsgId;
  spawn.emitTileLight = emitTileLight;
  switch ( weaponType )
  {
    case WPN_TYPE_LASER_VARIANT_2:
    case WPN_TYPE_LASER_VARIANT_3:
    case WPN_TYPE_LASER_VARIANT_4:
    case WPN_TYPE_LASER_VARIANT_5:
      if ( !game_CutsceneActive_7041CF )
        nop_NonArcadeHook_48AEEF();
      goto LABEL_19;
    case WPN_TYPE_LASER_HEAVY:
      if ( !game_CutsceneActive_7041CF )
        nop_NonArcadeHook_48AEEF();
      /* No NULL check on modelScaleVec for types 6 and 14 (original). */
      spawn.scale.x = modelScaleVec->x * 0.25f;
      spawn.scale.y = modelScaleVec->y * 0.25f;
      spawn.scale.z = modelScaleVec->z * 0.25f;
      spawn.power = weapons_WeaponInfo_64C478->row[1].byDifficulty[game_DifficultyIndex_705508];
      goto LABEL_25;
    case WPN_TYPE_BOMB_FAST:
      goto LABEL_7;
    case WPN_TYPE_BOMB_HEAVY:
      if ( !game_CutsceneActive_7041CF )
        nop_NonArcadeHook_48AEEF();
LABEL_7:
      spawn.power = weapons_WeaponInfo_64C478->row[2].byDifficulty[game_DifficultyIndex_705508];
      spawn.scale.z = 0.1f;
      spawn.scale.y = 0.1f;
      spawn.scale.x = 0.1f;
      goto LABEL_25;
    case WPN_TYPE_MISSILE_FAST:
      goto LABEL_13;
    case WPN_TYPE_MISSILE_HEAVY:
      if ( !game_CutsceneActive_7041CF )
        nop_NonArcadeHook_48AEEF();
LABEL_13:
      spawn.power = weapons_WeaponInfo_64C478->row[3].byDifficulty[game_DifficultyIndex_705508];
      spawn.scale.z = 0.25f;
      spawn.scale.y = 0.25f;
      spawn.scale.x = 0.25f;
      goto LABEL_25;
    case WPN_TYPE_ION_CANNON:
      spawn.power = weapons_WeaponInfo_64C478->row[4].byDifficulty[game_DifficultyIndex_705508];
      goto LABEL_22;
    case WPN_TYPE_PROTON_TORP:
      spawn.power = weapons_WeaponInfo_64C478->row[5].byDifficulty[game_DifficultyIndex_705508];
      spawn.scale.z = 0.25f;
      spawn.scale.y = 0.25f;
      spawn.scale.x = 0.25f;
      goto LABEL_25;
    case WPN_TYPE_CLUSTER_MISSILE:
      spawn.power = weapons_WeaponInfo_64C478->row[3].byDifficulty[game_DifficultyIndex_705508];
      spawn.scale.x = modelScaleVec->x * 0.25f;
      spawn.scale.y = modelScaleVec->y * 0.25f;
      spawn.scale.z = modelScaleVec->z * 0.25f;
      goto LABEL_25;
    default:
LABEL_19:
      /* Player lasers use row 7, other lasers row 0 (row 6 is never read). */
      if ( sourceMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) )
        spawn.power = weapons_WeaponInfo_64C478->row[7].byDifficulty[game_DifficultyIndex_705508];
      else
        spawn.power = weapons_WeaponInfo_64C478->row[0].byDifficulty[game_DifficultyIndex_705508];
LABEL_22:
      if ( modelScaleVec )
      {
        spawn.scale.x = modelScaleVec->x * 0.25f;
        spawn.scale.y = modelScaleVec->y * 0.25f;
        spawn.scale.z = modelScaleVec->z * 0.25f;
      }
      else
      {
        spawn.scale.z = 0.25f;
        spawn.scale.y = 0.25f;
        spawn.scale.x = 0.25f;
      }
LABEL_25:
      /* fild power / fmul powerScale / ftol: the product stays on the x87
       * stack (no float rounding), is truncated and its low word kept. */
      spawn.power = (uint16_t)(int32_t)((double)spawn.power * (double)powerScale);
      switch ( weaponType )
      {
        case WPN_TYPE_LASER_BASIC_HOMING:
          projectileMsgId = message_NewObject_46DB96(weapons_LaserHandler_4C418F, &spawn, MSG_OMEM_SKIP, 0x23u);
          break;
        case WPN_TYPE_LASER_VARIANT_4:
        case WPN_TYPE_LASER_VARIANT_5:
          projectileMsgId = message_NewObject_46DB96(weapons_LaserHandler_4C418F, &spawn, MSG_OMEM_SKIP, 0xCu);
          break;
        case WPN_TYPE_BOMB_FAST:
          projectileMsgId = message_NewObject_46DB96(weapons_BombHandler_4C56D3, &spawn, MSG_OMEM_SKIP, 0x23u);
          break;
        case WPN_TYPE_BOMB_HEAVY:
          projectileMsgId = message_NewObject_46DB96(weapons_BombHandler_4C56D3, &spawn, MSG_OMEM_SKIP, 0xCu);
          break;
        case WPN_TYPE_MISSILE_FAST:
        case WPN_TYPE_PROTON_TORP:
        case WPN_TYPE_CLUSTER_MISSILE:
          projectileMsgId = message_NewObject_46DB96(wpnMissile_MissileHandler_4C6630, &spawn,
                                                     (enum message_FlagWord)2, 0x23u);
          break;
        case WPN_TYPE_MISSILE_HEAVY:
          projectileMsgId = message_NewObject_46DB96(wpnMissile_MissileHandler_4C6630, &spawn,
                                                     (enum message_FlagWord)2, 0xCu);
          break;
        case WPN_TYPE_ION_CANNON:
          projectileMsgId = message_NewObject_46DB96(weapons_LaserHandler_4C418F, &spawn,
                                                     (enum message_FlagWord)2, 0x23u);
          break;
        default:
          projectileMsgId = message_NewObject_46DB96(weapons_LaserHandler_4C418F, &spawn,
                                                     (enum message_FlagWord)2,
                                                     weaponType != WPN_TYPE_LASER_BASIC ? 12 : 35);
          break;
      }
      if ( projectileMsgId == WEAPONS_NODE_NIL )
        gsys_ReportFatalAssert(TMP_ID_NEQ_NODE_NIL_601DF8, WEAPONS_C_601DC8, 1280);
      return projectileMsgId;
  }
}
