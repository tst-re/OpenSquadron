/**
 * @file tieFighter.c
 * @brief TIE-family AI craft: fighter, interceptor, bomber, TIE-D and the
 *        cloud car (v_tcc_hi).
 *
 * Spawn and variant selection, AI attach and behaviour registration, per-tick
 * flight / bomb run / death-spin integrators, the crash cascades, the primary
 * laser behaviour callback, the death-mode classifier and the one-shot sounds.
 *
 * Original source: TIE_Fighter.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/tieFighter_internal.h"

int __cdecl tieFighter_HandleMessage_4AE850(struct message_object *self,
                                            tieFighter_message_event_type eventType, void *data)
{
  int hitPoints; // eax
  int randVal; // eax
  uint16_t pitchWheel14; // si
  unsigned int voiceId; // eax
  long double strafeLen; // st7
  float debrisScale; // [esp+0h] [ebp-FCh]
  float splashDebrisScale; // [esp+0h] [ebp-FCh]
  struct tieFighter_def *destroyDef; // [esp+4h] [ebp-F8h]
  float currentSpeed; // [esp+4h] [ebp-F8h]
  float roamMaxTurnDeg; // [esp+8h] [ebp-F4h]
  struct worldObjects_game_event *deathFx; // [esp+Ch] [ebp-F0h]
  float fireBurstSize; // [esp+Ch] [ebp-F0h]
  int roamAggressiveness; // [esp+Ch] [ebp-F0h]
  uint8_t flyState; // [esp+1Ch] [ebp-E0h] tieFighter_flyState
  float splashSpawnRate; // [esp+20h] [ebp-DCh]
  int splashRand3; // [esp+24h] [ebp-D8h]
  float splashChunkScale; // [esp+28h] [ebp-D4h]
  int splashRand2; // [esp+2Ch] [ebp-D0h]
  float splashLifetime; // [esp+30h] [ebp-CCh]
  int splashRand1; // [esp+34h] [ebp-C8h]
  float debrisSpawnRate; // [esp+38h] [ebp-C4h]
  int debrisRand3; // [esp+3Ch] [ebp-C0h]
  float debrisChunkScale; // [esp+40h] [ebp-BCh]
  int debrisRand2; // [esp+44h] [ebp-B8h]
  float debrisLifetime; // [esp+48h] [ebp-B4h]
  int debrisRand1; // [esp+4Ch] [ebp-B0h]
  int16_t roamSetMask; // [esp+64h] [ebp-98h]
  char *roamZoneName; // [esp+68h] [ebp-94h]
  struct damage_event selfHit; // [esp+6Ch] [ebp-90h] BYREF
  struct tieFighter_subEvent_payload *cmd; // [esp+78h] [ebp-84h]
  struct damage_event *hit; // [esp+7Ch] [ebp-80h]
  math_vec3 worldStrafeVec; // [esp+80h] [ebp-7Ch] BYREF
  math_pose *shoverPose; // [esp+8Ch] [ebp-70h]
  float strafeLenF; // [esp+90h] [ebp-6Ch]
  uint16_t *shoverMsgId; // [esp+94h] [ebp-68h]
  struct view_render_context *renderCtx; // [esp+98h] [ebp-64h]
  int splashCount; // [esp+9Ch] [ebp-60h]
  int splashIdx; // [esp+A0h] [ebp-5Ch]
  math_vec3 splashVel; // [esp+A4h] [ebp-58h] BYREF
  math_vec3 splashOrigin; // [esp+B0h] [ebp-4Ch] BYREF
  int debrisCount; // [esp+BCh] [ebp-40h]
  int debrisIdx; // [esp+C0h] [ebp-3Ch]
  math_vec3 debrisVel; // [esp+C4h] [ebp-38h] BYREF
  math_vec3 debrisOrigin; // [esp+D0h] [ebp-2Ch] BYREF
  float dt; // [esp+DCh] [ebp-20h]
  void *spline; // [esp+E0h] [ebp-1Ch]
  int16_t setMask[2]; // [esp+E4h] [ebp-18h]
  struct tieFighter_init_args *args; // [esp+E8h] [ebp-14h]
  char *name; // [esp+ECh] [ebp-10h]
  uint16_t variant; // [esp+F0h] [ebp-Ch] tieFighter_variant
  struct tieFighter_def *def; // [esp+F4h] [ebp-8h]
  struct tieFighter_state *state; // [esp+F8h] [ebp-4h]

  debrisScale = 0.0f;
  (void)debrisScale;
  splashSpawnRate = 0.0f;
  (void)splashSpawnRate;
  variant = 0;
  spline = 0;
  args = 0;
  name = 0;
  (void)variant;
  state = self->vars;
  switch ( eventType )
  {
    case MSG_EVENT_INIT:
    case MSG_EVENT_INIT_FLOAT:
      args = data;
      def = data;
      if ( (self->flagWord & 1) != 0 )
        _assert(SIZEOF_TIE_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FF7E8, TIE_FIGHTER_C_5FF7B4, 692);
      if ( (self->flagWord & 0x20) != 0 )
        def = args->def;
      state->def = def;
      switch ( def->base.base.header.typeCode )
      {
        case 0x12u:
          variant = TIE_VARIANT_INTERCEPTOR;
          state->base.inst = object_LookupAndAllocInstance_4706D7(TIE_INTER_5FF824);
          break;
        case 0x13u:
          variant = TIE_VARIANT_BOMBER;
          state->base.inst = object_LookupAndAllocInstance_4706D7(TIE_BOMBER_5FF818);
          break;
        case 0x29u:
          variant = TIE_VARIANT_DEFENDER;
          state->base.inst = object_LookupAndAllocInstance_4706D7(TIE_D_5FF830);
          break;
        case 0x43u:
          variant = TIE_VARIANT_V_TCC_HI;
          state->base.inst = object_LookupAndAllocInstance_4706D7(V_TCC_HI_5FF838);
          break;
        default:
          variant = TIE_VARIANT_FIGHTER;
          state->base.inst = object_LookupAndAllocInstance_4706D7(TIE_FIGHTER_5FF844);
          break;
      }
      if ( !state->base.inst )
        _assert(TIE_INST_NEQ_NULL_5FF884, TIE_FIGHTER_C_5FF850, 725);
      state->base.inst->header.lodDepths = (float *)tieFighter_InstMetaBlock_5FF7A0;
      if ( eventType == MSG_EVENT_INIT )
      {
        state->base.pose.position.x = def->base.base.header.spawnPosition.x;
        state->base.pose.position.y = def->base.base.header.spawnPosition.y;
        state->base.pose.position.z = def->base.base.header.spawnPosition.z;
        name = (char *)def + def->base.pathNameOffset;
      }
      else if ( ((const uint8_t *)args->appearObj)[2] == 3 /* low byte of l3d_object.kind */ )
      {
        state->base.pose.position = *args->position;
        name = (char *)args->name;
      }
      else
      {
        name = (char *)def + def->base.pathNameOffset;
        if ( name && *name == 43 )
        {
          state->base.pose.position = *args->position;
        }
        else
        {
          state->base.pose.position.x = 0.0f;
          state->base.pose.position.y = 0.0f;
          state->base.pose.position.z = 0.0f;
          name = tieFighter_FallbackCraftName_5FF898;
        }
      }
      math_SetRotationAxesFromAngles_46F626(
        &state->base.pose,
        def->base.base.header.spawnEulerXYZ.x,
        def->base.base.header.spawnEulerXYZ.y,
        def->base.base.header.spawnEulerXYZ.z);
      state->base.pose.velocity.z = 0.000099999997f;
      state->base.pose.velocity.y = 0.000099999997f;
      state->base.pose.velocity.x = 0.000099999997f;
      math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&state->base.inst->part0.matrix, &state->base.pose, &def->base.base.header.scaleXYZ);
      self->positionPtr = &state->base.pose.position;
      self->target = state->base.inst;
      state->msgGroups[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
      state->msgGroups[1] = message_AddToGroupSorted_46D459(
                              message_GroupIds_7071A0[23 - (def->faction != 1)],
                              self);
      state->msgGroups[2] = message_AddToGroupSorted_46D459(
                              message_GroupIds_7071A0[def->faction != 1 ? 0 : 5],
                              self);
      if ( def->joinsSecondaryAttackGroup )
        state->msgGroups[3] = message_AddToGroupSorted_46D459(
                                message_GroupIds_7071A0[13 - (def->faction != 1)],
                                self);
      else
        state->msgGroups[3] = (uint16_t)-1;
      aiSys_AttachToCraft_40AC10(
        &state->aiVars,
        0,
        self,
        (void (__cdecl *)(struct message_object *, void *, int *))tieFighter_OnInit_4AFE18,
        (int *)(eventType != MSG_EVENT_INIT ? args : 0));
      state->variantId = variant;
      state->motorLoopActive = 0;
      if ( *name == 43 )
      {
        setMask[0] = 0;
        aiMovement_BeginStateRoamZone_407690(
          state->aiVars,
          name + 1,
          (&state->def->base.followParams.moveSpeed)[game_DifficultyIndex_705508],
          state->def->roamMaxTurnDeg,
          state->def->roamAggressiveness);
        if ( state->def->roamSkipTerrainRays )
          setMask[0] |= 0x40u;
        if ( state->def->roamSkipObjectRays )
          setMask[0] |= 0x80u;
        aiMovement_SetClearModeFlags_4066DC(state->aiVars, setMask[0], ~setMask[0]);
        if ( variant == TIE_VARIANT_V_TCC_HI )
        {
LABEL_37:
          tieFighter_StartEngineLoopHi_4AFCE4(state);
          goto LABEL_38;
        }
      }
      else
      {
        if ( *name == 45 )
        {
LABEL_38:
          switch ( state->variantId )
          {
            case TIE_VARIANT_INTERCEPTOR:
            case TIE_VARIANT_DEFENDER:
              state->shadow = shadows_AllocState_48785B(0.22f, 0.34999999f, 9);
              break;
            case TIE_VARIANT_BOMBER:
              state->shadow = shadows_AllocState_48785B(0.34999999f, 0.23f, 13);
              break;
            case TIE_VARIANT_V_TCC_HI:
              state->shadow = 0;
              break;
            default:
              state->shadow = shadows_AllocState_48785B(0.23999999f, 0.23999999f, 9);
              break;
          }
          if ( state->shadow )
          {
            state->shadow->fadeHeight = 7.0f;
            state->shadow->lightSlant = 1.0f;
          }
          state->outOfCameraTimer = 0;
          state->drawnScale = state->base.inst->header.modelData->boundingRadius * state->def->base.base.header.scaleXYZ.x;
          return 1;
        }
        spline = l3d_FindBoxByName_4CBA48(name);
        if ( !spline )
          _assert(SPLINE_NEQ_NULL_5FF8D0, TIE_FIGHTER_C_5FF89C, 815);
        aiMovement_BeginSplineFollow_403C70(
          state->aiVars,
          spline,
          (&state->def->base.followParams.moveSpeed)[game_DifficultyIndex_705508],
          state->def->splineStartProgress,
          state->def->base.followParams.aiSplineParam_b,
          state->def->base.followParams.aiSplineParam_c,
          2.0f);
        aiMovement_ConfigureSway_403FBE(
          state->aiVars,
          state->def->base.followParams.aiSplineParam_a,
          2.0f,   /* 0x4AEDC1 push 40000000h */
          10.0f);
        if ( variant == TIE_VARIANT_V_TCC_HI )
          goto LABEL_37;
      }
      tieFighter_StartEngineLoopNonHi_4AFCA0(state);
      goto LABEL_38;
    case MSG_EVENT_DESTROY:
      deathFx = &state->def->base.base.deathFx;
      destroyDef = state->def;
      hitPoints = ai_GetTierParam_40108C(state->aiVars);
      ai_ReleaseLevelObjectSlot_401718(state->aiVars, hitPoints <= 0, &destroyDef->base.base.header, 0, deathFx);
      if ( state->motorLoopActive )
        snd_StopSource_58ADA8(&state->engineSource);
      if ( state->shadow )
        gsys_free_584960(state->shadow);
      aiSys_DetachAiVars_40B096(&state->aiVars);
      object_DisposeInstance_4710E0(&state->base.inst->header);
      return 1;
    case MSG_EVENT_TICK:
      dt = *(float *)data;
      l3d_RaycastSplineNodeList_4CC520(&state->base.pose.position.x, dt, state->def->base.base.header.objCfg.eventTriggerNodes);
      switch ( state->flyState )
      {
        case TIE_FLY_STATE_INITIAL:
          state->flyState = TIE_FLY_STATE_NORMAL;
          goto LABEL_53;
        case TIE_FLY_STATE_NORMAL:
LABEL_53:
          aiMovement_TickByState_404198(state->aiVars, dt);
          ai_PickTargetFromCategories_401A6A(state->aiVars, state->def->primaryTargetCategory, 6, dt);
          tieFighter_TickSecondaryFire_4B0520(state, dt);
          goto LABEL_70;
        case TIE_FLY_STATE_RAMMING:
          tieFighter_TickRamming_4B036C(state, dt);
          goto LABEL_70;
        case TIE_FLY_STATE_EXPLODED:
          if ( state->wantsDebris )
          {
            randVal = rand();
            debrisCount = randVal % 2 + 3;
            for ( debrisIdx = 0; debrisIdx < debrisCount; ++debrisIdx )
            {
              debrisScale = state->drawnScale / 2.0f;
              sfxImpact_BuildRandomDirVec_47F7D4(&debrisOrigin, &debrisVel, debrisScale, 90, 0, 0);
              debrisOrigin.x = debrisOrigin.x + state->base.pose.position.x;
              debrisOrigin.y = debrisOrigin.y + state->base.pose.position.y;
              debrisOrigin.z = debrisOrigin.z + state->base.pose.position.z;
              sfxImpact_ScaleVecByRandomFactor_47F95D(&debrisVel, 3.0f, 4.0f);
              debrisRand1 = rand() & 0x7F;
              debrisLifetime = (float)(fabs((debrisRand1 - 64.0) / 213.33333f) + 0.2000000029802322);
              debrisRand2 = rand() & 0x7F;
              debrisChunkScale = (float)(fabs((debrisRand2 - 64.0) / 160.0) + 0.5);
              debrisRand3 = rand() & 0x7F;
              debrisSpawnRate = (float)(fabs((debrisRand3 - 64.0) / 12.8f) + 27.0);
              sfxImpact_SpawnDebrisChunk_47F124(&debrisOrigin, &debrisVel, debrisSpawnRate, debrisChunkScale, debrisLifetime);
            }
          }
          sfxImpact_SpawnShockRingOrientedTiny_47FF7D(&state->base.pose.position, 0, 0, 1.0f, 1.0f);
          fireBurstSize = state->drawnScale * 4.0f;
          explosions_SpawnFireBurstSized_4C300B(&state->base.pose.position, fireBurstSize);
          weapons_SpawnDeathLight_4C3C64(&state->base.pose.position);
          if ( state->variantId == TIE_VARIANT_V_TCC_HI )
            tieFighter_PlayLandImpactSfxHi_4AFD78(&state->base.pose);
          else
            tieFighter_PlayLandImpactSfxNonHi_4AFD28(&state->base.pose);
          message_DestroyObject_46E051(self->Id);
          return 1;
        case TIE_FLY_STATE_SPLASHED:
          splashCount = rand() % 3 + 5;
          for ( splashIdx = 0; splashIdx < splashCount; ++splashIdx )
          {
            splashDebrisScale = state->drawnScale / 2.0f;
            sfxImpact_BuildRandomDirVec_47F7D4(&splashOrigin, &splashVel, splashDebrisScale, 80, 0, 0);
            splashOrigin.x = splashOrigin.x + state->base.pose.position.x;
            splashOrigin.y = splashOrigin.y + state->base.pose.position.y;
            splashOrigin.z = splashOrigin.z + state->base.pose.position.z;
            sfxImpact_ScaleVecByRandomFactor_47F95D(&splashVel, 1.5f, 3.5f);
            splashRand1 = rand() & 0x7F;
            splashLifetime = (float)(fabs((splashRand1 - 64.0) / 213.33333f) + 0.300000011920929);
            splashRand2 = rand() & 0x7F;
            splashChunkScale = (float)(fabs((splashRand2 - 64.0) / 64.0) + 1.0);
            splashRand3 = rand() & 0x7F;
            splashSpawnRate = (float)(fabs((splashRand3 - 64.0) / 12.8f) + 12.0);
            sfxImpact_SpawnDebrisChunk_47F124(&splashOrigin, &splashVel, splashSpawnRate, splashChunkScale, splashLifetime);
            sfxJens_SpawnSplashGlowEmitter_48373C(&splashOrigin, 0.1f, 0.40000001f);
          }
          sfxJens_SpawnWaterImpact_4830A1(&state->base.pose.position, 0.2f, 2.0f, 2.0f, 4.0f, 1.0f);
          weapons_SpawnDeathLight_4C3C64(&state->base.pose.position);
          if ( state->variantId == TIE_VARIANT_V_TCC_HI )
            tieFighter_PlayWaterImpactSfxHi_4AFDA0(&state->base.pose);
          else
            tieFighter_PlayWaterImpactSfxNonHi_4AFD50(&state->base.pose);
          message_DestroyObject_46E051(self->Id);
          return 1;
        case TIE_FLY_STATE_DESPAWNING:
          goto LABEL_74;
        default:
LABEL_70:
          if ( state->def->base.despawnOffCamera && !l3d_IsActiveCameraInRangeOf_4CC03B(&state->base.pose.position) )
          {
            if ( (int8_t)++state->outOfCameraTimer > 20 )
            {
LABEL_74:
              message_DestroyObject_46E051(self->Id);
              return 1;
            }
          }
          else
          {
            state->outOfCameraTimer = 0;
          }
          aiSys_DestroyAiCraftAtPathEnd_40B24C(state->aiVars);
          break;
      }
      return 1;
    case MSG_EVENT_RENDER:
      renderCtx = data;
      flyState = state->flyState;
      if ( flyState == TIE_FLY_STATE_RAMMING )
      {
        math_BuildMatrix4x3FromPose_46F260(&state->base.inst->part0.matrix, &state->base.pose, state->def->base.base.header.scaleXYZ.x);
        if ( state->motorLoopActive )
        {
          snd_Update3DSource_58A620(&state->engineSource, &state->base.pose.position, &state->base.pose.velocity, 0x7Fu);
          pitchWheel14 = state->pitchWheel14;
          voiceId = snd_GetVoiceId_58AE40(&state->engineSource);
          snd_BroadcastPitchWheel14Locked_58F4A0(voiceId, pitchWheel14);
        }
      }
      else if ( flyState != TIE_FLY_STATE_EXPLODED )
      {
        math_BuildMatrix4x3FromPose_46F260(&state->base.inst->part0.matrix, &state->base.pose, state->def->base.base.header.scaleXYZ.x);
        if ( state->motorLoopActive )
          snd_Update3DSource_58A620(&state->engineSource, &state->base.pose.position, &state->base.pose.velocity, 0x7Fu);
      }
      object_QueueIfVisible_4715B2(renderCtx->camera, &state->base.inst->header, &state->base.pose.position, state->drawnScale);
      if ( state->shadow )
        shadows_TickAndProject_487B58((struct hal_scene_node **)renderCtx->shadowList, renderCtx->camera, &state->base.pose, state->shadow);
      return 1;
    case MSG_EVENT_HIT:
      hit = data;
      if ( ai_GetTierParam_40108C(state->aiVars) > 0 )
      {
        sfxJens_SpawnProjectileImpactByType_485A4A(hit);
        if ( state->variantId == TIE_VARIANT_V_TCC_HI )
          tieFighter_PlayHitSfxHi_4AFDF0(&state->base.pose);
        else
          tieFighter_PlayHitSfxNonHi_4AFDC8(&state->base.pose);
        if ( ai_GetFaction_4019AF(state->aiVars) == 1 && !game_CutsceneActive_7041CF )
          nop_NonArcadeHook_48AEEF();
        if ( ai_SubtractTierParam_4010BD(state->aiVars, hit->damageAmount) <= 0 )
        {
          message_RemoveFromGroup_46D679(state->msgGroups[0], self);
          message_RemoveFromGroup_46D679(state->msgGroups[1], self);
          message_RemoveFromGroup_46D679(state->msgGroups[2], self);
          if ( state->msgGroups[3] != 0xFFFF )
            message_RemoveFromGroup_46D679(state->msgGroups[3], self);
          message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
          tieFighter_HandleProjectileImpact_4B0747(state, hit->projectileMsgId, hit->senderTargetMsgId, hit->weaponClass);
          worldObjects_ApplyGameEvent_4C1717(
            state->def->base.base.deathFx.flagId,
            state->def->base.base.deathFx.flagValue,
            state->def->base.base.deathFx.counterAId,
            state->def->base.base.deathFx.counterADelta,
            state->def->base.base.deathFx.counterBId,
            state->def->base.base.deathFx.counterBDelta);
          ai_CountEnemyDestroyed_403BB9(self);
          ai_MarkMessageUntargetable_402644(self);
        }
      }
      if ( hit->projectileMsgId != 0xFFFF )
        message_DestroyObject_46E051(hit->projectileMsgId);
      return 1;
    case MSG_EVENT_COLLISION_SHOVE:
      shoverMsgId = data;
      if ( *shoverMsgId != 0xFFFF )
      {
        shoverPose = message_GetPositionById_46E438(*shoverMsgId);
        worldStrafeVec.x = state->base.pose.position.x - shoverPose->position.x;
        worldStrafeVec.y = state->base.pose.position.y - shoverPose->position.y;
        worldStrafeVec.z = state->base.pose.position.z - shoverPose->position.z;
        strafeLen = math_Vec3Length_568A50(&worldStrafeVec);
        strafeLenF = (float)strafeLen;
        if ( strafeLen > 0.0 )
        {
          worldStrafeVec.x = worldStrafeVec.x / strafeLenF * 0.5f;
          worldStrafeVec.y = worldStrafeVec.y / strafeLenF * 0.5f;
          worldStrafeVec.z = worldStrafeVec.z / strafeLenF * 0.5f;
          aiMovement_RequestStrafeOffset_40406B(state->aiVars, &worldStrafeVec);
        }
      }
      return 1;
    case MSG_EVENT_7:
      ai_RelayEvent7AsHit_403C00(self, data);
      return 1;
    case MSG_EVENT_COMMAND:
      cmd = data;
      switch ( cmd->kind )
      {
        case 0:
          if ( !((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->allegiance && state->variantId == TIE_VARIANT_BOMBER )
          {
            state->fireArmed = 1;
            state->fireMuzzleFromUp = !(((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->muzzleHint < 0.0f || ((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->muzzleHint > 0.0f);
            state->fireTimer = 0.0f;
            state->fireInterval = ((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->interval;
            state->fireShotsLeft = (int16_t)(int32_t)(((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->shots);
            state->firePowerScale = ((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->powerScale;
            state->firePingArg = ((const struct tieFighter_subEvent_payload_fireArm *)cmd->args)->pingArg;
          }
          break;
        case 6:
          selfHit.projectileMsgId   = ((const struct tieFighter_subEvent_payload_hitRelay *)cmd->args)->hitMsgId;
          selfHit.senderTargetMsgId = (uint16_t)-1;
          selfHit.weaponClass       = 7;
          selfHit.damageAmount      = ((const struct tieFighter_subEvent_payload_hitRelay *)cmd->args)->attackerMsgId;
          selfHit.impactOrigin      = 0;
          message_PingTarget_46D80A(self->Id, MSG_EVENT_HIT, &selfHit);
          break;
        case 7:
          roamZoneName = (char *)((const struct tieFighter_subEvent_payload_roamZone *)cmd->args)->splineName;
          if ( *((const struct tieFighter_subEvent_payload_roamZone *)cmd->args)->splineName == 43 )
          {
            roamSetMask = 0;
            roamAggressiveness = state->def->roamAggressiveness;
            roamMaxTurnDeg = state->def->roamMaxTurnDeg;
            currentSpeed = (float)aiMovement_GetCurrentSpeed_406830(state->aiVars);
            aiMovement_BeginStateRoamZone_407690(state->aiVars, roamZoneName + 1, currentSpeed, roamMaxTurnDeg, roamAggressiveness);
            if ( state->def->roamSkipTerrainRays )
              roamSetMask = 64;
            if ( state->def->roamSkipObjectRays )
              roamSetMask |= 0x80u;
            aiMovement_SetClearModeFlags_4066DC(state->aiVars, roamSetMask, ~roamSetMask);
          }
          break;
        case 8:
          if ( ai_GetTierParam_40108C(state->aiVars) > 0 )
          {
            message_RemoveFromGroup_46D679(state->msgGroups[1], self);
            state->msgGroups[1] = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[23 - (((const struct tieFighter_subEvent_payload_factionChange *)cmd->args)->faction != 1)],
                                    self);
            message_RemoveFromGroup_46D679(state->msgGroups[2], self);
            state->msgGroups[2] = message_AddToGroupSorted_46D459(
                                    message_GroupIds_7071A0[((const struct tieFighter_subEvent_payload_factionChange *)cmd->args)->faction != 1 ? 9 : 7],
                                    self);
            if ( state->msgGroups[3] != 0xFFFF )
            {
              message_RemoveFromGroup_46D679(state->msgGroups[3], self);
              if ( state->def->joinsSecondaryAttackGroup )
                state->msgGroups[3] = message_AddToGroupSorted_46D459(
                                        message_GroupIds_7071A0[13 - (((const struct tieFighter_subEvent_payload_factionChange *)cmd->args)->faction != 1)],
                                        self);
            }
            ai_SetFaction_401954(state->aiVars, (int)((const struct tieFighter_subEvent_payload_factionChange *)cmd->args)->faction);
          }
          break;
        default:
          return 1;
      }
      return 1;
    default:
      return 1;
  }
}

void __cdecl tieFighter_StartEngineLoopNonHi_4AFCA0(struct tieFighter_state *self)
{
  self->motorLoopActive = 1;
  self->pitchWheel14 = 0x2000;
  snd_StartLoopSource3D_58AD55(
    &self->engineSource,
    &self->base.pose.position,
    &self->base.pose.velocity,
    21.0f,
    0.60000002f,
    15,
    7,
    1u,
    0x7Fu,
    0x28u);
}

void __cdecl tieFighter_StartEngineLoopHi_4AFCE4(struct tieFighter_state *self)
{
  self->motorLoopActive = 1;
  self->pitchWheel14 = 0x2000;
  snd_StartLoopSource3D_58AD55(
    &self->engineSource,
    &self->base.pose.position,
    &self->base.pose.velocity,
    12.0f,
    0.60000002f,
    15,
    81,
    1u,
    0x7Fu,
    0x3Cu);
}

void __cdecl tieFighter_PlayLandImpactSfxNonHi_4AFD28(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.80000001f, 0, 33, 0x7Fu, 0x50u);
}

void __cdecl tieFighter_PlayWaterImpactSfxNonHi_4AFD50(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 20.0f, 0.80000001f, 0, 115, 0x7Fu, 0x50u);
}

void __cdecl tieFighter_PlayLandImpactSfxHi_4AFD78(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.80000001f, 0, 33, 0x7Fu, 0x50u);
}

void __cdecl tieFighter_PlayWaterImpactSfxHi_4AFDA0(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 20.0f, 0.80000001f, 0, 115, 0x7Fu, 0x50u);
}

void __cdecl tieFighter_PlayHitSfxNonHi_4AFDC8(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 24.0f, 0.5f, 0, 42, 0x7Du, 0x5Au);
}

void __cdecl tieFighter_PlayHitSfxHi_4AFDF0(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 12.0f, 0.5f, 0, 42, 0x6Eu, 0x50u);
}

void __cdecl tieFighter_OnInit_4AFE18(struct message_object *self)
{
  struct tieFighter_state *state; // [esp+0h] [ebp-8h]
  struct tieFighter_def *def; // [esp+4h] [ebp-4h]

  state = self->vars;
  def = state->def;
  state->flyState = TIE_FLY_STATE_INITIAL;
  state->fireArmed = 0;
  state->field88 = 0;
  ai_LoadOrCacheTierParam_401000(state->aiVars, &state->def->base.base.hitPoints, &state->def->base.base.header);
  ai_BeginTargetSearch_4019BE(
    state->aiVars,
    def->searchAngleDegPrim[game_DifficultyIndex_705508],
    def->searchRangePrim[game_DifficultyIndex_705508],
    def->searchAngleDegSec[game_DifficultyIndex_705508],
    def->searchRangeSec[game_DifficultyIndex_705508]);
  ai_SetFaction_401954(state->aiVars, state->def->faction);
  ai_RegisterBehaviorCallback_402761(
    state->aiVars,
    def->fireIntervalBase,
    def->fireIntervalAfterTrigger,
    def->fireMaxCounter,
    def->fireIntervalJitterScale,
    tieFighter_PrimaryFire_4AFF2D,
    0,
    10.0f,
    15.0f,
    0.0f);
}

int __cdecl tieFighter_PrimaryFire_4AFF2D(struct message_object *self, int phase)
{
  uint16_t laserMsgIdL; // ax
  uint16_t laserMsgId; // [esp+4h] [ebp-B8h]
  uint16_t laserMsgIdR; // [esp+4h] [ebp-B8h]
  struct weapons_ProjectileCommand lockCmd; // [esp+8h] [ebp-B4h] BYREF
  struct tieFighter_state *state; // [esp+28h] [ebp-94h]
  math_pose muzzleR; // [esp+2Ch] [ebp-90h] BYREF
  math_pose muzzle; // [esp+5Ch] [ebp-60h] BYREF
  math_matrix4x3 outMatrix; // [esp+8Ch] [ebp-30h] BYREF

  state = self->vars;
  lockCmd.command = 0;
  lockCmd.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(state->aiVars);
  lockCmd.lockParam0C = mission_TieLaserTurnRate_70406C;
  switch ( state->variantId )
  {
    case TIE_VARIANT_FIGHTER:
    case TIE_VARIANT_BOMBER:
    case TIE_VARIANT_DEFENDER:
      if ( phase )
      {
        object_GetAnchorTransform_471F3F(state->base.inst, tieFighter_AnchorFireSingle_5FF8E4, 1, &muzzle.position, 0, 0);
      }
      else
      {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.033333335f, 0);
        object_GetAnchorTransform_471F3F(state->base.inst, tieFighter_AnchorPreAimSingle_5FF8E0, 0, &muzzle.position, 0, 0);
      }
      lockCmd.lockParam10 = state->def->laserLockParam[game_DifficultyIndex_705508];
      if ( ai_TestForwardLineForFactionHit_403509(state->aiVars, &muzzle.position, 0, 0) == 1 )
      {
        laserMsgId = ai_FireProjectile_402A26(
               state->aiVars,
               WPN_TYPE_LASER_VARIANT_4,
               &muzzle,
               &tieFighter_ProjectileScaleUnit_5FF7A8,
               1u,
               10.0f,
               -1.0f);
        message_PingTarget_46D80A(laserMsgId, MSG_EVENT_PROJECTILE_COMMAND, &lockCmd);
        tieFighter_PlayPrimaryFireSfx_4B031C(&state->base.pose);
      }
      break;
    case TIE_VARIANT_INTERCEPTOR:
      if ( phase )
      {
        object_GetAnchorTransform_471F3F(
          state->base.inst,
          tieFighter_AnchorFireDualL_5FF8F0,
          0,
          &muzzle.position,
          &outMatrix,
          0);
        object_GetAnchorTransform_471F3F(
          state->base.inst,
          tieFighter_AnchorFireDualR_5FF8F4,
          1,
          &muzzleR.position,
          &outMatrix,
          1);
      }
      else
      {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.16666667f, 0);
        object_GetAnchorTransform_471F3F(
          state->base.inst,
          tieFighter_AnchorPreAimDualL_5FF8E8,
          0,
          &muzzle.position,
          &outMatrix,
          0);
        object_GetAnchorTransform_471F3F(
          state->base.inst,
          tieFighter_AnchorPreAimDualR_5FF8EC,
          1,
          &muzzleR.position,
          &outMatrix,
          1);
      }
      lockCmd.lockParam10 = state->def->laserLockParam[game_DifficultyIndex_705508];
      if ( ai_TestForwardLineForFactionHit_403509(state->aiVars, &muzzle.position, 0, 0) == 1 )
      {
        laserMsgIdL = ai_FireProjectile_402A26(
               state->aiVars,
               WPN_TYPE_LASER_VARIANT_4,
               &muzzle,
               &tieFighter_ProjectileScaleUnit_5FF7A8,
               1u,
               10.0f,
               -1.0f);
        message_PingTarget_46D80A(laserMsgIdL, MSG_EVENT_PROJECTILE_COMMAND, &lockCmd);
        laserMsgIdR = ai_FireProjectile_402A26(
                state->aiVars,
                WPN_TYPE_LASER_VARIANT_4,
                &muzzleR,
                &tieFighter_ProjectileScaleUnit_5FF7A8,
                1u,
                10.0f,
                -1.0f);
        message_PingTarget_46D80A(laserMsgIdR, MSG_EVENT_PROJECTILE_COMMAND, &lockCmd);
        tieFighter_PlayPrimaryFireSfx_4B031C(&state->base.pose);
      }
      break;
    case TIE_VARIANT_V_TCC_HI:
      if ( phase )
      {
        object_GetAnchorTransform_471F3F(state->base.inst, tieFighter_AnchorFireHi_5FF8FC, 1, &muzzle.position, 0, 0);
      }
      else
      {
        ai_SetCallbackSubTimerByIdx_402AE9(state->aiVars, 0.06666667f, 0);
        object_GetAnchorTransform_471F3F(state->base.inst, tieFighter_AnchorPreAimHi_5FF8F8, 0, &muzzle.position, 0, 0);
      }
      if ( ai_TestForwardLineForFactionHit_403509(state->aiVars, &muzzle.position, 0, 0) == 1 )
      {
        ai_FireProjectile_402A26(
          state->aiVars,
          WPN_TYPE_LASER_BASIC,
          &muzzle,
          &tieFighter_ProjectileScaleUnit_5FF7A8,
          1u,
          10.0f,
          -1.0f);
        tieFighter_PlaySecondaryFireSfx_4B0344(&state->base.pose);
      }
      break;
    default:
      return 0;
  }
  return 0;
}

void __cdecl tieFighter_PlayPrimaryFireSfx_4B031C(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 10.0f, 0.40000001f, 0, 11, 0x6Eu, 0x3Cu);
}

void __cdecl tieFighter_PlaySecondaryFireSfx_4B0344(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 15.0f, 0.2f, 0, 49, 0x6Eu, 0x3Cu);
}

void __cdecl tieFighter_TickRamming_4B036C(struct tieFighter_state *self, float dt)
{
  float groundHeightSt; // st7
  float spinDeg; // [esp+0h] [ebp-28h]
  math_vec3 rotated; // [esp+8h] [ebp-20h] BYREF
  math_quat q; // [esp+14h] [ebp-14h] BYREF
  float groundHeight; // [esp+24h] [ebp-4h]

  if ( self->flyState == TIE_FLY_STATE_RAMMING )
  {
    self->base.pose.position.x = self->base.pose.velocity.x * dt + self->base.pose.position.x;
    self->base.pose.position.y = self->base.pose.velocity.y * dt + self->base.pose.position.y;
    self->base.pose.position.z = self->base.pose.velocity.z * dt + self->base.pose.position.z;
    if ( aiMovement_SweepShoveFirstCraft_40AA5C(self->aiVars, dt, 100) == 1 )
      self->flyState = TIE_FLY_STATE_EXPLODED;
    self->base.pose.velocity.y = 2.2f * dt + self->base.pose.velocity.y;
    groundHeightSt = world_QueryHeightAndNormal_4C8BA0(
                               self->base.pose.position.x,
                               self->base.pose.position.z,
                               &camera_QueryHeightAndNormalContext_7064A4,
                               0);
    groundHeight = groundHeightSt;
    if ( groundHeightSt < self->base.pose.position.y )
    {
      self->base.pose.position.y = groundHeight;
      self->flyState = (uint8_t)(world_IsWaterAt_4CA7E6(self->base.pose.position.x, self->base.pose.position.z) + 3);
    }
    spinDeg = -self->ramSpinSpeed;
    math_QuatFromUnitAxisAngle_568CE0(&q, &self->ramSpinAxis, spinDeg);
    math_QuatRotateVector_568D90(&q, &self->base.pose.axisX, &rotated);
    self->base.pose.axisX = rotated;
    math_QuatRotateVector_568D90(&q, &self->base.pose.axisY, &rotated);
    self->base.pose.axisY = rotated;
    self->pitchWheel14 += (uint16_t)(int32_t)((double)dt * 2497.561f);
    if ( self->pitchWheel14 > 0x3FFFu )
      self->pitchWheel14 = 0x3FFF;
  }
}

void __cdecl tieFighter_TickSecondaryFire_4B0520(struct tieFighter_state *self, float dt)
{
  uint16_t bombMsgId; // [esp+0h] [ebp-5Ch]
  struct weapons_ProjectileCommand splashCmd; // [esp+4h] [ebp-58h] BYREF
  float savedPowerScale; // [esp+24h] [ebp-38h]
  math_pose muzzle; // [esp+28h] [ebp-34h] BYREF
  int *bombCount; // [esp+58h] [ebp-4h]

  if ( ai_TargetInSecondaryCone_402230(self->aiVars) )
    ai_TickBehaviorCallbackByIdx_4029DF(self->aiVars, dt, 0, 0);
  if ( self->fireArmed )
  {
    self->fireTimer = self->fireTimer - dt;
    if ( !(self->fireTimer > 0.0f) )
    {
      bombCount = self->def->bombCount;
      if ( bombCount[game_DifficultyIndex_705508] <= 0 )
      {
        self->fireArmed = 0;
      }
      else
      {
        --bombCount[game_DifficultyIndex_705508];
        self->fireTimer = self->fireInterval;
        object_GetAnchorTransform_471F3F(self->base.inst, tieFighter_AnchorBomberMuzzle_5FF900, 0, &muzzle.position, 0, 0);
        if ( self->fireMuzzleFromUp == 1 )
        {
          muzzle.velocity.x = 0.0f;
          muzzle.velocity.y = 4.0f;
          muzzle.velocity.z = 0.0f;
        }
        else
        {
          muzzle.velocity.x = self->base.pose.velocity.x;
          muzzle.velocity.y = self->base.pose.velocity.y + 4.0f;
          muzzle.velocity.z = self->base.pose.velocity.z;
        }
        savedPowerScale = (float)ai_GetWeaponPowerScale_402B28(self->aiVars);
        ai_SetWeaponPowerScale_402B36(self->aiVars, self->firePowerScale);
        bombMsgId = ai_FireProjectile_402A26(self->aiVars, WPN_TYPE_BOMB_HEAVY, &muzzle, 0, 0, 0.0f, -1.0f);
        ai_SetWeaponPowerScale_402B36(self->aiVars, savedPowerScale);
        splashCmd.command = 6;
        splashCmd.value = self->firePingArg;
        message_PingTarget_46D80A(bombMsgId, MSG_EVENT_PROJECTILE_COMMAND, &splashCmd);
        tieFighter_PlayBomberFireSfx_4B071F(&self->base.pose);
        if ( --self->fireShotsLeft <= 0 )
          self->fireArmed = 0;
      }
    }
  }
}

void __cdecl tieFighter_PlayBomberFireSfx_4B071F(math_pose *xform)
{
  snd_PlayOneShot3D_58A6E3(0, &xform->position, &xform->velocity, 14.0f, 0.80000001f, 0, 48, 0x6Eu, 0x3Cu);
}

void __cdecl tieFighter_HandleProjectileImpact_4B0747(
        struct tieFighter_state *self,
        uint16_t projectileMsgId,
        uint16_t attackerMsgId,
        int weaponClass)
{
  int randVal; // eax
  float debrisScale; // [esp+0h] [ebp-68h]
  float fireBurstSize; // [esp+Ch] [ebp-5Ch]
  int spinRand; // [esp+14h] [ebp-54h]
  int trailKind; // [esp+24h] [ebp-44h]
  float debrisSpawnRate; // [esp+28h] [ebp-40h]
  int debrisRand3; // [esp+2Ch] [ebp-3Ch]
  float debrisChunkScale; // [esp+30h] [ebp-38h]
  int debrisRand2; // [esp+34h] [ebp-34h]
  float debrisLifetime; // [esp+38h] [ebp-30h]
  int debrisRand1; // [esp+3Ch] [ebp-2Ch]
  math_vec3 debrisOrigin; // [esp+44h] [ebp-24h] BYREF
  math_vec3 *vecPtr; // [esp+50h] [ebp-18h]
  math_vec3 dir; // [esp+54h] [ebp-14h] BYREF
  int debrisCount; // [esp+60h] [ebp-8h]
  int modeOrIdx; // [esp+64h] [ebp-4h]

  debrisScale = 0.0f;
  (void)debrisScale;
  modeOrIdx = 1;
  if ( !weaponClass && attackerMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) )
  {
    vecPtr = world_GetCraftPositionVec_4D9D30(0);
    dir.x = vecPtr->x - self->base.pose.position.x;
    dir.y = vecPtr->y - self->base.pose.position.y;
    dir.z = vecPtr->z - self->base.pose.position.z;
    if ( math_Vec3Length_568A50(&dir) < 3.0 )
    {
      vecPtr = &message_GetPositionById_46E438(projectileMsgId)->axisX;
      if ( math_Vec3Dot_568B00(vecPtr, &self->base.pose.axisX) < -0.93969262f )
        modeOrIdx = 0;
    }
  }
  if ( weaponClass == WPN_TYPE_ION_CANNON )
    modeOrIdx = 2;
  if ( modeOrIdx )
  {
    if ( modeOrIdx == 1 )
    {
      self->flyState = TIE_FLY_STATE_RAMMING;
      self->wantsDebris = 1;
      trailKind = rand() % 3;
      if ( trailKind )
      {
        if ( trailKind == 1 )
        {
          sfxImpact_SpawnDebrisFireEmitter_47EFC0(self->aiVars->craftMsgId, &self->base.pose, 0.60000002f, 20.0f, 3.0f);
        }
        else if ( trailKind == 2 )
        {
          sfxJens_SpawnSmokePuffEmitter_48351C(&self->base.pose.position, self->aiVars->craftMsgId, 1.0f, 0.5f, 0.0f, 5.0f);
        }
      }
      else
      {
        sfxJens_SpawnWaterMistEmitter_483197(&self->base.pose.position, self->aiVars->craftMsgId, 2.0f, 0.69999999f, 1.2f, 1.5f);
      }
    }
    else
    {
      self->flyState = TIE_FLY_STATE_RAMMING;
      self->wantsDebris = 1;
    }
  }
  else
  {
    fireBurstSize = self->drawnScale * 4.0f;
    explosions_SpawnFireBurstSized_4C300B(&self->base.pose.position, fireBurstSize);
    sfxJens_BuildCameraAlignedRandomVec_484BE7(0, &dir, 0.0f, 0, 5, 1);
    sfxImpact_SpawnShockRingWithFf_47FE00(
      SHOCK_RING_BIG,
      &self->base.pose.position,
      &dir,
      0,
      0.1f,
      0.69999999f,
      0.15000001f,
      1.0f);
    self->flyState = TIE_FLY_STATE_DESPAWNING;
    if ( (rand() & 1) != 0 )
    {
      randVal = rand();
      debrisCount = randVal % 2 + 3;
      for ( modeOrIdx = 0; modeOrIdx < debrisCount; ++modeOrIdx )
      {
        debrisScale = self->drawnScale / 2.0f;
        sfxImpact_BuildRandomDirVec_47F7D4(&debrisOrigin, &dir, debrisScale, 135, 0, 0);
        debrisOrigin.x = debrisOrigin.x + self->base.pose.position.x;
        debrisOrigin.y = debrisOrigin.y + self->base.pose.position.y;
        debrisOrigin.z = debrisOrigin.z + self->base.pose.position.z;
        sfxImpact_ScaleVecByRandomFactor_47F95D(&dir, 3.0f, 4.0f);
        debrisRand1 = rand() & 0x7F;
        debrisLifetime = (float)(fabs((debrisRand1 - 64.0) / 213.33333f) + 0.300000011920929);
        debrisRand2 = rand() & 0x7F;
        debrisChunkScale = (float)(fabs((debrisRand2 - 64.0) / 106.66666f) + 0.8999999761581421);
        debrisRand3 = rand() & 0x7F;
        debrisSpawnRate = (float)(fabs((debrisRand3 - 64.0) / 12.8f) + 16.0);
        sfxImpact_SpawnDebrisChunk_47F124(&debrisOrigin, &dir, debrisSpawnRate, debrisChunkScale, debrisLifetime);
      }
    }
  }
  do
  {
    self->ramSpinAxis.x = (float)(((rand() & 0x7F) - 64.0) / 64.0);
    self->ramSpinAxis.y = (float)(((rand() & 0x7F) - 64.0) / 64.0);
    self->ramSpinAxis.z = (float)(((rand() & 0x7F) - 64.0) / 64.0);
  }
  while ( math_Vec3Length_568A50(&self->ramSpinAxis) == 0.0 );
  math_Vec3Normalize_568A80(&self->ramSpinAxis);
  spinRand = rand() & 0x7F;
  self->ramSpinSpeed = (float)(fabs((spinRand - 64.0) / 6.4f) + 8.0);
  if ( self->variantId != TIE_VARIANT_V_TCC_HI )
    tieFighter_PlayLateMotorSfx_4B0BB9(self);
}

void __cdecl tieFighter_PlayLateMotorSfx_4B0BB9(struct tieFighter_state *self)
{
  unsigned int VoiceId_58AE40; // eax

  if ( self->motorLoopActive )
  {
    snd_PlayOneShot3D_58A6E3(0, &self->base.pose.position, &self->base.pose.velocity, 24.0f, 0.80000001f, 0, 1, 0x7Fu, 0x50u);
    VoiceId_58AE40 = snd_GetVoiceId_58AE40(&self->engineSource);
    snd_BroadcastVolumeLocked_58F6C6(VoiceId_58AE40, 127);
  }
}
