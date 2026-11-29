/**
 * @file weapons_laser.c
 * @brief Laser-class projectile message handler and its homing step.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"
#include "object/object.h"

/** @brief Message handler of laser-class projectiles (types 0..6 and the ion cannon, type 12).
 *  Original: weapons.c */
int __cdecl weapons_LaserHandler_4C418F(struct message_object *self, enum message_event_type eventType, void *data)
{
  struct message_object *lockedTarget;
  uint16_t hitIdPhase0;
  uint16_t hitIdPhase1;
  uint16_t hitIdPhase2;
  uint16_t flagsRephase;
  int shooterId;
  double groundY;
  double camDx;
  double camDy;
  double camDz;
  double hpProduct;
  struct message_object *newTarget;
  int command;
  enum weapons_ProjectileType spawnTypeBits;
  int cmdTypeBits;
  float scaledHp;
  math_vec3 impactVec;
  uint8_t impactNow;
  uint8_t surfaceHit;
  float maxDistance;
  int typeBits;
  unsigned int framePhase;
  float *dtPtr;
  uint16_t kindQuery[4];
  struct weapons_ProjectileSpawnData *spawn;
  struct weapons_ProjectileCommand *cmd;
  uint16_t playerMsgId;
  float noseOffset;
  struct damage_event hit;
  uint16_t hitTargetId;
  struct weapons_LaserInstance *instance;
  struct tileLight_SpawnInit lightInit;
  float camDistSq;
  struct world_query_result outResult;
  float camDelta;

  instance = (struct weapons_LaserInstance *)self->vars;
  switch ( eventType )
  {
    case MSG_EVENT_INIT:
      spawn = (struct weapons_ProjectileSpawnData *)data;
      playerMsgId = world_GetPlayerCraftMsgId_4D9D7D(0);
      if ( weapons_LaserPhaseCounter_64C5F4 == 1 )
        self->flagWord |= WPN_LASER_PHASE_1;
      else if ( weapons_LaserPhaseCounter_64C5F4 == 2 )
        self->flagWord |= WPN_LASER_PHASE_2;
      weapons_LaserPhaseCounter_64C5F4 = (uint8_t)((weapons_LaserPhaseCounter_64C5F4 + 1) % 3);
      /* and eax,1Fh on the whole weaponType dword, written back into the
       * caller's spawn block. */
      spawn->weaponType = (enum weapons_ProjectileType)((int)spawn->weaponType & (int)WPN_LASER_TYPE_MASK);
      spawnTypeBits = spawn->weaponType;
      if ( spawnTypeBits == WPN_TYPE_LASER_BASIC_HOMING
        || (spawnTypeBits > WPN_TYPE_LASER_VARIANT_3 && spawnTypeBits <= WPN_TYPE_LASER_VARIANT_5) )
      {
        /* Homing types malloc the full 0x108-byte vars (spawned with flag 4). */
        self->vars = gsys_Malloc_5846F0(0x108u, 0);
        instance = (struct weapons_LaserInstance *)self->vars;
        if ( !self->vars )
          gsys_ReportFatalAssert(OBJ_DATA_NEQ_NULL_601E3C, WEAPONS_C_601E0C, 328);
      }
      else if ( (self->flagWord & 1) != 0 )
      {
        /* The asserted condition sizeof(LASER_VARS) <= OBJ_UMEM_SMALL_SIZE is
         * constant-false: asserts whenever flag 1 (128-byte pool) is set. */
        gsys_ReportFatalAssert(SIZEOF_LASER_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_601E80, WEAPONS_C_601E50, 331);
      }
      object_AllocSimpleInstance_470B6F(weapons_ModelData_64C5B8[spawn->weaponType], instance);
      /* lodDepths = LOD distance table read by object_QueueIfVisible_4715B2.
       * The player's table starts at [2] and its last two entries are
       * weapons_WorldDown_601D30.x / .y (original memory layout). */
      if ( spawn->sourceMsgId == playerMsgId )
        instance->inst.header.lodDepths = (float *)&weapons_LaserLodDistances_601D20[2];
      else
        instance->inst.header.lodDepths = (float *)weapons_LaserLodDistances_601D20;
      /* Pose copy; pose.velocity is overwritten with the velocity right after. */
      memcpy(&instance->pose, spawn->xform, sizeof(instance->pose));
      instance->pose.velocity.x = instance->pose.axisX.x * spawn->speed;
      instance->pose.velocity.y = instance->pose.axisX.y * spawn->speed;
      instance->pose.velocity.z = instance->pose.axisX.z * spawn->speed;
      instance->scale.x = spawn->scale.x;
      instance->scale.y = spawn->scale.y;
      instance->scale.z = spawn->scale.z;
      self->positionPtr = &instance->pose.position;
      /* noseOffset = model bounding radius * scale.z (stored as float). */
      noseOffset = (float)(sqrt(instance->inst.header.modelData->boundingRadiusSquared) * instance->scale.z);
      instance->pose.position.x = instance->pose.axisX.x * noseOffset
                                + spawn->xform->position.x
                                + instance->pose.velocity.x * 1.0f / 30.0f;
      instance->pose.position.y = instance->pose.axisX.y * noseOffset
                                + spawn->xform->position.y
                                + instance->pose.velocity.y * 1.0f / 30.0f;
      instance->pose.position.z = instance->pose.axisX.z * noseOffset
                                + spawn->xform->position.z
                                + instance->pose.velocity.z * 1.0f / 30.0f;
      instance->hp = spawn->power;
      instance->sourceMsgId = spawn->sourceMsgId;
      instance->ageTimer = 0.0f;
      instance->maxLifetime = 1.5f;
      if ( instance->sourceMsgId == playerMsgId )
        instance->maxLifetime = 1.875f;
      instance->soundChIdx = 0xFF;
      instance->weaponTypeAndFlags = (uint8_t)spawn->weaponType;
      switch ( instance->weaponTypeAndFlags )
      {
        case 1u:
        case 4u:
        case 5u:
          instance->lockGroupId = 0xFFFF;
          instance->hasLockOn = 0;
          instance->homingSpeed = spawn->speed;
          goto LABEL_22;
        case 2u:
        case 3u:
        case 6u:
LABEL_22:
          message_AddToGroupSorted_46D459(message_GroupIds_7071A0[4], self);
          break;
        default:
          message_AddToGroupSorted_46D459(message_GroupIds_7071A0[3], self);
          break;
      }
      if ( game_levelId_704264 == 10 )
        spawn->emitTileLight = 0;
      if ( spawn->emitTileLight )
      {
        /* weapons_WorldDown_601D30 = (0, 1, 0), Y is down: dot > -0.1736481
         * (cos 100 deg) means aimed at most ~10 degrees above level. */
        if ( instance->sourceMsgId == playerMsgId
          || math_Vec3Dot_568B00(&weapons_WorldDown_601D30, &instance->pose.axisX) > -0.1736481f )
        {
          /* MSG_EVENT_INIT payload: struct tileLight_SpawnInit (radius 1.3,
           * palette band weapons_LightPaletteBand_601CD0[type] .. +16,
           * animSpeed 60.0, updateFlags 0x100). */
          lightInit.position[0] = instance->pose.position.x;
          lightInit.position[1] = instance->pose.position.y;
          lightInit.position[2] = instance->pose.position.z;
          lightInit.radius = 1.3f;
          lightInit.palette = weapons_LightsPalette_704070;
          lightInit.animFrameStart = weapons_LightPaletteBand_601CD0[instance->weaponTypeAndFlags];
          lightInit.animFrameEnd = (uint8_t)(weapons_LightPaletteBand_601CD0[instance->weaponTypeAndFlags] + 16);
          lightInit.animSpeed = 60.0f;
          lightInit.updateFlags = 0x100;
          instance->tileLightId = message_NewObject_46DB96(
                                    tileLight_HandleMessage_4D40E1,
                                    &lightInit,
                                    (enum message_FlagWord)2,
                                    (uint8_t)(self->priority + 10));
        }
        else
        {
          /* MSG_EVENT_QUERY_HP reply block (8 bytes, the first two words
           * seeded 0xFFFF): kindQuery[1] = s16 kind code (read with movsx);
           * some responders also write a dword at +0x04. */
          kindQuery[0] = 0xFFFF;
          kindQuery[1] = 0xFFFF;
          message_PingTarget_46D80A(instance->sourceMsgId, MSG_EVENT_QUERY_HP, kindQuery);
          if ( (int16_t)kindQuery[1] == 13 )
            weapons_SpawnTileLightColored_4C3CC8(&instance->pose.position, 0xB0u);
          instance->tileLightId = 0xFFFF;
        }
      }
      else
      {
        instance->tileLightId = 0xFFFF;
      }
      return 1;
    case MSG_EVENT_DESTROY:
      if ( ((instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK) == 1
         || ((instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK) > 3
          && (instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK) <= 5))
        && instance->lockGroupId != 0xFFFF
        && message_FirstByCategory_46E464(instance->lockGroupId, 0) != 0xFFFF )
      {
        lockedTarget = message_GetById_46E422(instance->lockLinkId);
        message_RemoveFromGroup_46D679(instance->lockLinkId, lockedTarget);
      }
      if ( instance->tileLightId != 0xFFFF )
        message_DestroyObject_46E051(instance->tileLightId);
      if ( instance->soundChIdx != 0xFF )
      {
        snd_StopSource_58ADA8(&weapons_LaserSources_64C4A8[instance->soundChIdx]);
        weapons_LaserChannelStack_64C474[weapons_LaserChannelStackTop_64C460++] = instance->soundChIdx;
      }
      return 1;
    case MSG_EVENT_TICK:
      dtPtr = (float *)data;
      impactNow = 0;
      surfaceHit = 0;
      instance->ageTimer = instance->ageTimer + *dtPtr;
      /* x87 test ah,1 / jnz: NaN takes the < (still alive) branch. */
      if ( !(instance->ageTimer >= instance->maxLifetime) )
        goto LABEL_55;
      /* End of life: WPN_LASER_IMPACT_AT_EXPIRY -> impact now; otherwise fade
       * (flags cleared, light killed, scale.z -= 0.2, hp down to 1). */
      if ( (instance->weaponTypeAndFlags & WPN_LASER_IMPACT_AT_EXPIRY) != 0 )
      {
        impactNow = 1;
      }
      else
      {
        instance->weaponTypeAndFlags &= WPN_LASER_TYPE_MASK;
        if ( instance->tileLightId != 0xFFFF )
        {
          message_DestroyObject_46E051(instance->tileLightId);
          instance->tileLightId = 0xFFFF;
        }
        instance->scale.z = instance->scale.z - 0.2f;
        if ( instance->hp > 1u )
          --instance->hp;
        /* x87 test ah,41h / jz: NaN takes the <= (destroy) branch. */
        if ( !(instance->scale.z > 0.0f) )
        {
          message_DestroyObject_46E051(self->Id);
          return 1;
        }
LABEL_55:
        /* Staggered hit test: runs when render_FrameCounter_704FE4 % 3 equals
         * the weapons_LaserPhase in flagWord; the probe covers dt * 3.5. */
        framePhase = render_FrameCounter_704FE4 % 3;
        if ( render_FrameCounter_704FE4 % 3 || (self->flagWord & WPN_LASER_PHASE_MASK) != 0 )
        {
          if ( framePhase == 1 && (self->flagWord & WPN_LASER_PHASE_MASK) == WPN_LASER_PHASE_1 )
          {
            maxDistance = *dtPtr * 3.5f;
            if ( instance->ageTimer >= 1.0f )
              hitIdPhase1 = weapons_FindNearestTargetHit_4C3A70(
                              &instance->pose,
                              maxDistance,
                              0xFFFFu,
                              message_GroupIds_7071A0[14],
                              &outResult);
            else
              hitIdPhase1 = weapons_FindNearestTargetHit_4C3A70(
                              &instance->pose,
                              maxDistance,
                              instance->sourceMsgId,
                              message_GroupIds_7071A0[14],
                              &outResult);
            hitTargetId = hitIdPhase1;
            if ( hitIdPhase1 != 0xFFFF && outResult.fraction > 0.34f )
            {
              hitTargetId = 0xFFFF;
              if ( outResult.fraction > 0.67000002f )
              {
                flagsRephase = (uint16_t)(self->flagWord & 0xF9FF);
              }
              else
              {
                self->flagWord &= (uint16_t)~WPN_LASER_PHASE_1;
                flagsRephase = (uint16_t)(self->flagWord | WPN_LASER_PHASE_2);
              }
              self->flagWord = flagsRephase;
            }
          }
          else if ( framePhase == 2 && (self->flagWord & WPN_LASER_PHASE_MASK) == WPN_LASER_PHASE_2 )
          {
            maxDistance = *dtPtr * 3.5f;
            if ( instance->ageTimer >= 1.0f )
              hitIdPhase2 = weapons_FindNearestTargetHit_4C3A70(
                              &instance->pose,
                              maxDistance,
                              0xFFFFu,
                              message_GroupIds_7071A0[14],
                              &outResult);
            else
              hitIdPhase2 = weapons_FindNearestTargetHit_4C3A70(
                              &instance->pose,
                              maxDistance,
                              instance->sourceMsgId,
                              message_GroupIds_7071A0[14],
                              &outResult);
            hitTargetId = hitIdPhase2;
            if ( hitIdPhase2 != 0xFFFF && outResult.fraction > 0.34f )
            {
              hitTargetId = 0xFFFF;
              if ( outResult.fraction > 0.67000002f )
              {
                self->flagWord |= WPN_LASER_PHASE_1;
                flagsRephase = (uint16_t)(self->flagWord & 0xFBFF);
              }
              else
              {
                flagsRephase = (uint16_t)(self->flagWord & 0xF9FF);
              }
              self->flagWord = flagsRephase;
            }
          }
          else
          {
            hitTargetId = 0xFFFF;
          }
        }
        else
        {
          maxDistance = *dtPtr * 3.5f;
          /* Shooter excluded from the probe while ageTimer < 1.0. */
          if ( instance->ageTimer >= 1.0f )
            hitIdPhase0 = weapons_FindNearestTargetHit_4C3A70(
                            &instance->pose,
                            maxDistance,
                            0xFFFFu,
                            message_GroupIds_7071A0[14],
                            &outResult);
          else
            hitIdPhase0 = weapons_FindNearestTargetHit_4C3A70(
                            &instance->pose,
                            maxDistance,
                            instance->sourceMsgId,
                            message_GroupIds_7071A0[14],
                            &outResult);
          hitTargetId = hitIdPhase0;
          /* A hit beyond 0.34 of the probe is deferred to the frame that
           * reaches it (+1 phase up to 0.67, else +2). */
          if ( hitIdPhase0 != 0xFFFF && outResult.fraction > 0.34f )
          {
            if ( outResult.fraction > 0.67000002f )
            {
              hitTargetId = 0xFFFF;
              self->flagWord |= WPN_LASER_PHASE_2;
            }
            else
            {
              hitTargetId = 0xFFFF;
              self->flagWord |= WPN_LASER_PHASE_1;
            }
          }
        }
        if ( hitTargetId != 0xFFFF )
        {
          shooterId = instance->sourceMsgId;
          if ( shooterId == world_GetPlayerCraftMsgId_4D9D7D(0) )
            ++mission_RunStats_7041D0.shotsHit;
          /* MSG_EVENT_HIT payload: struct damage_event (projectileMsgId is
           * in/out, weaponClass = type & 0x1F, damageAmount = hp,
           * impactOrigin = &outResult). */
          hit.projectileMsgId = self->Id;
          hit.senderTargetMsgId = instance->sourceMsgId;
          hit.weaponClass = instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK;
          hit.damageAmount = instance->hp;
          hit.impactOrigin = &outResult;
          message_PingTarget_46D80A(hitTargetId, MSG_EVENT_HIT, &hit);
          /* Receiver wrote 0xFFFF into the projectile id: burst at the hit
           * point and destroy the shot. */
          if ( hit.projectileMsgId == 0xFFFF )
          {
            explosions_SpawnFireBurst_4C2D50(&outResult.position);
LABEL_100:
            memset(&impactVec, 0, sizeof(impactVec));
            if ( surfaceHit )
              snd_PlayOneShot3D_58A6E3(0, &instance->pose.position, &impactVec, 18.0f, 0.5f, 0, 116, 0x78u, 0x1Eu);
            else
              snd_PlayOneShot3D_58A6E3(0, &instance->pose.position, &impactVec, 24.0f, 0.5f, 0, 12, 0x78u, 0x1Eu);
            message_DestroyObject_46E051(self->Id);
            return 1;
          }
        }
        if ( (instance->weaponTypeAndFlags & WPN_LASER_NO_TERRAIN_HIT) == 0 )
        {
          groundY = world_QueryHeightAndNormal_4C8BA0(
                      instance->pose.position.x,
                      instance->pose.position.z,
                      camera_QueryHeightAndNormalContext_7064A4,
                      0);
          /* x87 test ah,41h / jz: NaN takes the <= (impact) branch. */
          impactNow = !(groundY > instance->pose.position.y);
        }
      }
      if ( impactNow )
      {
        /* impactVec = position - velocity * dt (back-stepped impact origin);
         * reused as the zero velocity of the one-shot sound. */
        impactVec.x = instance->pose.position.x - instance->pose.velocity.x * *dtPtr;
        impactVec.y = instance->pose.position.y - instance->pose.velocity.y * *dtPtr;
        impactVec.z = instance->pose.position.z - instance->pose.velocity.z * *dtPtr;
        surfaceHit = (uint8_t)sfxJens_DispatchSurfaceImpact_4839D9(&impactVec, &instance->pose.axisX.x,
                                                                   instance->sourceMsgId);
        goto LABEL_100;
      }
      typeBits = instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK;
      if ( typeBits == WPN_TYPE_LASER_VARIANT_4
        || typeBits == WPN_TYPE_LASER_VARIANT_5
        || typeBits == WPN_TYPE_LASER_BASIC_HOMING )
      {
        weapons_LaserHomingStep_4C546F(instance, *dtPtr);
      }
      instance->pose.position.x = instance->pose.velocity.x * *dtPtr + instance->pose.position.x;
      instance->pose.position.y = instance->pose.velocity.y * *dtPtr + instance->pose.position.y;
      instance->pose.position.z = instance->pose.velocity.z * *dtPtr + instance->pose.position.z;
      if ( instance->tileLightId != 0xFFFF )
      {
        /* MSG_EVENT_PRIVATE payload: struct tileLight_SpawnInit (position,
         * radius 1.3, updateFlags 1; the other fields are not read). */
        lightInit.position[0] = instance->pose.position.x;
        lightInit.position[1] = instance->pose.position.y;
        lightInit.position[2] = instance->pose.position.z;
        lightInit.radius = 1.3f;
        lightInit.updateFlags = 1;
        message_PingTarget_46D80A(instance->tileLightId, MSG_EVENT_PRIVATE, &lightInit);
      }
      /* camDistSq: each difference is rounded to float (fst) and multiplied
       * by the unrounded value; the loop channel is kept inside 1.5 units. */
      camDx = (double)instance->pose.position.x - (double)audio_ListenerPos_707A80.x;
      camDelta = (float)camDx;
      camDistSq = (float)(camDx * camDelta);
      camDy = (double)instance->pose.position.y - (double)audio_ListenerPos_707A80.y;
      camDelta = (float)camDy;
      camDistSq = (float)(camDy * camDelta + camDistSq);
      camDz = (double)instance->pose.position.z - (double)audio_ListenerPos_707A80.z;
      camDelta = (float)camDz;
      camDistSq = (float)(camDz * camDelta + camDistSq);
      if ( instance->soundChIdx == 0xFF )
      {
        /* x87 test ah,1 / jz: NaN takes the < (start) branch. */
        if ( weapons_LaserChannelStackTop_64C460 && !(camDistSq >= 2.25f) )
        {
          instance->soundChIdx = weapons_LaserChannelStack_64C474[--weapons_LaserChannelStackTop_64C460];
          snd_StartLoopSource3D_58AD55(
            &weapons_LaserSources_64C4A8[instance->soundChIdx],
            &instance->pose.position,
            &instance->pose.velocity,
            1.5f,
            0.5f,
            15,
            41,
            0xAu,
            0x50u,
            0x14u);
        }
      }
      /* x87 test ah,41h / jnz: NaN takes the <= (update) branch. */
      else if ( !(camDistSq > 2.25f) )
      {
        snd_Update3DSource_58A620(
          &weapons_LaserSources_64C4A8[instance->soundChIdx],
          &instance->pose.position,
          &instance->pose.velocity,
          0x50u);
      }
      else
      {
        snd_StopSource_58ADA8(&weapons_LaserSources_64C4A8[instance->soundChIdx]);
        weapons_LaserChannelStack_64C474[weapons_LaserChannelStackTop_64C460++] = instance->soundChIdx;
        instance->soundChIdx = 0xFF;
      }
      return 1;
    case MSG_EVENT_RENDER:
      /* data: first dword is the hal_scene_view *. */
      math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&instance->inst.part0.matrix, &instance->pose, &instance->scale);
      object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &instance->inst.header,
                                   &instance->pose.position, 1.0f);
      return 1;
    case MSG_EVENT_PROJECTILE_COMMAND:
      cmd = (struct weapons_ProjectileCommand *)data;
      command = cmd->command;
      if ( cmd->command )
      {
        if ( command == 1 )
        {
          /* hp * value: the 65535 clamp compares the x87 product, ftol reads
           * the float-rounded copy. */
          hpProduct = (double)instance->hp * (double)cmd->value;
          scaledHp = (float)hpProduct;
          if ( hpProduct > 65535.0 )
            scaledHp = 65535.0f;
          instance->hp = (uint16_t)(int32_t)scaledHp;
        }
        else if ( command == 2 )
        {
          /* lifetime = range / speed (x87 quotient, no rounding of the
           * length) when the range is non-zero. */
          /* x87 test ah,40h / jnz: NaN takes the == 0 (skip) branch. */
          if ( cmd->value != 0.0f && !isnan(cmd->value) )
            instance->maxLifetime = (float)(cmd->value / math_Vec3Length_568A50(&instance->pose.velocity));
          if ( cmd->mode )
          {
            instance->weaponTypeAndFlags |= WPN_LASER_NO_TERRAIN_HIT;
            if ( cmd->mode == 1 )
              instance->weaponTypeAndFlags |= WPN_LASER_IMPACT_AT_EXPIRY;
          }
        }
      }
      else
      {
        cmdTypeBits = instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK;
        if ( cmdTypeBits == WPN_TYPE_LASER_VARIANT_4
          || cmdTypeBits == WPN_TYPE_LASER_VARIANT_5
          || cmdTypeBits == WPN_TYPE_LASER_BASIC_HOMING )
        {
          instance->hasLockOn = 0;
          /* x87 test ah,40h / jnz: a NaN cone angle takes the == 0 (no lock) branch. */
          if ( cmd->targetMsgId != 0xFFFF && cmd->lockParam10 != 0.0f && !isnan(cmd->lockParam10) )
          {
            /* lockGroupId = private node used as a one-member group holding
             * the target; lockLinkId = the target's membership node. */
            if ( instance->lockGroupId == 0xFFFF )
              instance->lockGroupId = message_AllocNode_46D35C(self);
            if ( instance->lockGroupId != 0xFFFF )
            {
              newTarget = message_GetById_46E422(cmd->targetMsgId);
              instance->lockLinkId = message_AddToGroupSorted_46D459(instance->lockGroupId, newTarget);
              if ( instance->lockLinkId != 0xFFFF )
              {
                instance->hasLockOn = 1;
                instance->lockOnForward = instance->pose.axisX;
                /* fmul m32 then fstp m64 argument: the product is not
                 * rounded to float. */
                instance->lockOnConeCos = (float)cos((double)cmd->lockParam10 * (double)0.017453292f);
                instance->homingTurnRateDeg = cmd->lockParam0C;
              }
            }
          }
        }
      }
      return 1;
    case MSG_EVENT_QUERY_HP:
      /* data[1] = kind code: 0x1000 laser, 0x1001 ion cannon (type 12). */
      ((uint16_t *)data)[1] = (uint16_t)(((instance->weaponTypeAndFlags & WPN_LASER_TYPE_MASK) == 12) + 0x1000);
      return 1;
    default:
      return 1;
  }
}

/** @brief Turn a locked homing laser toward its target for one tick.
 *  Original: weapons.c */
void __cdecl weapons_LaserHomingStep_4C546F(struct weapons_LaserInstance *inst, float dt)
{
  double angleDeg;
  float cosAngle;
  float turnDeg;
  float coneDot;
  float maxTurnDeg;
  math_quat q;
  struct message_object *targetObj;
  math_vec3 turnAxis;
  math_pose aimPose;
  math_vec3 toTarget;
  uint16_t targetId;

  if ( inst->hasLockOn == 1 )
  {
    targetId = message_FirstByCategory_46E464(inst->lockGroupId, 0);
    if ( targetId == 0xFFFF )
    {
      inst->hasLockOn = 0;
    }
    else
    {
      targetObj = message_GetById_46E422(targetId);
      /* Copies the target pose (0x30 bytes); with an instance, its world
       * bounding centre replaces the position. */
      memcpy(&aimPose, targetObj->positionPtr, sizeof(aimPose));
      if ( targetObj->target )
        raytest_GetWorldBoundingCenter_466142(targetObj->target, &aimPose.position);
      toTarget.x = aimPose.position.x - inst->pose.position.x;
      toTarget.y = aimPose.position.y - inst->pose.position.y;
      toTarget.z = aimPose.position.z - inst->pose.position.z;
      math_Vec3Cross_568B20(&turnAxis, &inst->pose.axisX, &toTarget);
      if ( math_Vec3Length_568A50(&turnAxis) > 0.0000099999997f )
      {
        maxTurnDeg = inst->homingTurnRateDeg * 30.0f * dt;
        math_Vec3Normalize_568A80(&toTarget);
        cosAngle = (float)math_Vec3Dot_568B00(&toTarget, &inst->pose.axisX);
        /* acos * rad-to-deg (float constant); the compare uses the unrounded
         * x87 value, turnDeg keeps the float-rounded copy. */
        angleDeg = math_Acos_568110(cosAngle) * (double)57.29578f;
        turnDeg = (float)angleDeg;
        /* x87 test ah,41h / jnz: NaN takes the <= (use turnDeg) branch. */
        if ( !(angleDeg > maxTurnDeg) )
        {
          if ( -maxTurnDeg > turnDeg )
            turnDeg = -maxTurnDeg;
          math_QuatFromAxisAngle_568C50(&q, &turnAxis, turnDeg);
        }
        else
        {
          math_QuatFromAxisAngle_568C50(&q, &turnAxis, maxTurnDeg);
        }
        /* toTarget is reused as the output of both rotations. */
        math_QuatRotateVector_568D90(&q, &inst->pose.axisX, &toTarget);
        inst->pose.axisX = toTarget;
        math_QuatRotateVector_568D90(&q, &inst->pose.axisY, &toTarget);
        inst->pose.axisY = toTarget;
        math_MatrixOrthonormalize_46F4C8(&inst->pose);
        coneDot = (float)math_Vec3Dot_568B00(&inst->lockOnForward, &inst->pose.axisX);
        /* x87 test ah,41h / jz: NaN takes the <= (drop lock) branch. */
        if ( !(coneDot > inst->lockOnConeCos) )
          inst->hasLockOn = 0;
      }
      inst->pose.velocity.x = inst->pose.axisX.x * inst->homingSpeed;
      inst->pose.velocity.y = inst->pose.axisX.y * inst->homingSpeed;
      inst->pose.velocity.z = inst->pose.axisX.z * inst->homingSpeed;
    }
  }
}
