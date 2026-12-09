/**
 * @file gunTurret.c
 * @brief gunTurret.lib -- AI-driven emplaced gun-turret world entity.
 *
 * Faithful 1:1 port of GunTurret.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 * Five variants selected from the spawn node type code:
 *   0 = i_gtu, 1 = i_mtu, 2 = megaturret, 3 = r_tur, 4 = b_ttu.
 *
 * The message dispatcher runs the INIT/DESTROY/TICK/RENDER/HIT/ALLEGIANCE/
 * QUERY_HP state machine; per-tick it re-targets, slews the barrels toward the
 * AI target, and fires via a per-variant AI behavior callback. Lethal hits run
 * a debris + explosion cascade and swap the alive HOB model for the destroyed
 * variant.
 *
 * See gunTurret_internal.h for the cross-module struct mirrors, extern callee
 * declarations, and the CRT-shim primitives.
 */

#include "internal/gunTurret_internal.h"

/* ================================================================== */
/*  Bit-field lvalue helpers (LOWORD / HIWORD / LOBYTE / LODWORD)     */
/* ================================================================== */

#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)  (*((uint16_t *)&(x)))
#ifdef HIWORD
#undef HIWORD
#endif
#define HIWORD(x)  (*((uint16_t *)&(x) + 1))
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)  (*((uint8_t *)&(x)))
#ifdef LODWORD
#undef LODWORD
#endif
#define LODWORD(x) (*((uint32_t *)&(x)))

int __cdecl gunTurret_HandleMessage_49D9A0(struct message_object *self, enum message_event_type eventType, void *data)
{
  uint16_t motorPitchWheel;
  unsigned int VoiceId_58AE40;
  float scale;
  float scale_4;
  float scale_4a;
  float scale_4b;
  float scale_4c;
  float scale_4d;
  float scale_4e;
  float X;
  float Xa;
  float Xb;
  float Xc;
  float Xd;
  float Xe;
  float X_4;
  float X_4a;
  float X_4b;
  float X_4c;
  float X_4d;
  float X_4e;
  float X_4f;
  float X_4g;
  float X_4h;
  float X_4i;
  float v29;
  int v30;
  float v31;
  int v32;
  float v33;
  int v34;
  float v35;
  int v36;
  float v37;
  int v38;
  float v39;
  int v40;
  int v41;
  double y;
  int v43;
  int stateMachine;
  const char *v45;
  const char *v46;
  const char *v47;
  const char *v48;
  const char *v49;
  struct hob_node *bodyHob;
  struct hob_node *gunsHob;
  struct hob_node *barrelsHob;
  math_matrix4x3 *m;
  math_matrix4x3 *ma;
  math_matrix4x3 *mb;
  int v56;
  int i;
  math_vec3 outUnitDir;
  math_vec3 outScaled;
  math_vec3 origin;
  math_vec3 src;
  math_matrix4x3 v62;
  int v63;
  float dt;
  const char *v66;
  const char *v67;
  const char *v68;
  struct gturret_node_def *v69;
  int16_t v70;
  int v71;
  const char *name;
  float v73;
  struct gturret_object_vars *vars;
  struct damage_event *hitData;
  uint8_t *allegianceData;

  v63 = 0;
  vars = self->vars;
  switch ( eventType )
  {
    case MSG_EVENT_INIT:
      v69 = (struct gturret_node_def *)data;
      if ( ((unsigned int)self->flagWord & 1) != 0 )
        _assert(SIZEOF_GTURRET_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FE26C, GUN_TURRET_C_5FE238, 805);
      switch ( v69->base.header.typeCode )
      {
        case 0x1Eu:
          v70 = 1;
          break;
        case 0x28u:
          v70 = 2;
          break;
        case 0x41u:
          v70 = 3;
          break;
        case 0x42u:
          v70 = 4;
          break;
        default:
          v70 = 0;
          break;
      }
      vars->def = v69;
      v71 = (int)(&vars->def->base.hitPoints)[game_DifficultyIndex_705508];
      switch ( v70 )
      {
        case 1:
          if ( v71 <= 0 )
            v48 = I_GTU_HI_DST_5FE2C8;
          else
            v48 = I_MTU_HI_5FE2BC;
          name = v48;
          break;
        case 2:
          if ( v71 <= 0 )
            v47 = MEGATURDST_5FE2E4;
          else
            v47 = MEGATURRET_5FE2D8;
          name = v47;
          break;
        case 3:
          if ( v71 <= 0 )
            v46 = R_TUR_DST_5FE2FC;
          else
            v46 = R_TUR_HI_5FE2F0;
          name = v46;
          break;
        case 4:
          if ( v71 <= 0 )
            v45 = B_TTU_DST_5FE314;
          else
            v45 = B_TTU_HI_5FE308;
          name = v45;
          break;
        default:
          if ( v71 <= 0 )
            v49 = I_GTU_HI_DST_5FE2AC;
          else
            v49 = I_GTU_HI_5FE2A0;
          name = v49;
          break;
      }
      vars->base.inst = object_LookupAndAllocInstance_4706D7(name);
      if ( !vars->base.inst )
        _assert(TURRET_INST_NEQ_NULL_5FE354, GUN_TURRET_C_5FE320, 850);
      vars->base.pose.position.x = v69->base.header.spawnPosition.x;
      vars->base.pose.position.y = v69->base.header.spawnPosition.y;
      vars->base.pose.position.z = v69->base.header.spawnPosition.z;
      math_SetRotationAxesFromAngles_46F626(
        &vars->base.pose,
        v69->base.header.spawnEulerXYZ.x,
        v69->base.header.spawnEulerXYZ.y,
        v69->base.header.spawnEulerXYZ.z);
      vars->base.pose.velocity.z = 0.0f;
      vars->base.pose.velocity.y = 0.0f;
      vars->base.pose.velocity.x = 0.0f;
      v73 = 1.0f / vars->base.inst->header.modelData->alpha;
      vars->scaleRatio = v73 * v69->base.header.scaleXYZ.x;
      math_SetScaleMatrix_568670(
        &vars->base.inst->part0.matrix,
        v69->base.header.scaleXYZ.x,
        v69->base.header.scaleXYZ.y,
        v69->base.header.scaleXYZ.z);
      math_RotateMatrixX_5686B0(&vars->base.inst->part0.matrix, v69->base.header.spawnEulerXYZ.x);
      math_RotateMatrixY_568790(&vars->base.inst->part0.matrix, v69->base.header.spawnEulerXYZ.y);
      math_RotateMatrixZ_568870(&vars->base.inst->part0.matrix, v69->base.header.spawnEulerXYZ.z);
      math_TranslateMatrix_568580(
        &vars->base.inst->part0.matrix,
        vars->base.pose.position.x,
        vars->base.pose.position.y,
        vars->base.pose.position.z);
      self->positionPtr = &vars->base.pose.position;
      self->target = vars->base.inst;
      if ( v71 <= 0 )
      {
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
      }
      else
      {
        vars->msgGroupIds[0] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
        vars->msgGroupIds[1] = message_AddToGroupSorted_46D459(
                                 message_GroupIds_7071A0[23 - (v69->factionId != 1)],
                                 self);
        if ( v70 > 0 && v70 <= 2 )
        {
          v67 = TOP_TRAN_5FE390;
          v66 = BARREL_T_5FE39C;
          v68 = BARRELS_5FE3A8;
        }
        else
        {
          v67 = TOP_TRAN_5FE36C;
          v66 = BARREL_T_5FE378;
          v68 = ROHR_TRA_5FE384;
        }
        vars->bodyPart = object_FindPartByName_471C50(&vars->base.inst->header, v67, &vars->bodyHob);
        if ( !vars->bodyPart )
          _assert(TURRET_TNODE_BODY_NEQ_NULL_5FE3E4, GUN_TURRET_C_5FE3B0, 896);
        vars->gunsPart = object_FindPartByName_471C50(&vars->base.inst->header, v66, &vars->gunsHob);
        if ( !vars->gunsPart )
          _assert(TURRET_TNODE_GUNS_NEQ_NULL_5FE434, GUN_TURRET_C_5FE400, 898);
        vars->barrelsPart = object_FindPartByName_471C50(&vars->base.inst->header, v68, &vars->barrelsHob);
        if ( !vars->barrelsPart )
          _assert(TURRET_TNODE_BARRELS_NEQ_NULL_5FE484, GUN_TURRET_C_5FE450, 900);
        vars->msgGroupIds[2] = message_AddToGroupSorted_46D459(
                                 message_GroupIds_7071A0[v69->factionId != 1 ? 8 : 6],
                                 self);
        if ( v69->reAllegianceFlag )
          vars->msgGroupIds[3] = message_AddToGroupSorted_46D459(
                                   message_GroupIds_7071A0[13 - (v69->factionId != 1)],
                                   self);
        else
          vars->msgGroupIds[3] = (uint16_t)-1;
      }
      vars->scaledBoundRadius = vars->base.inst->header.modelData->boundingRadius * vars->scaleRatio;
      vars->variantId = v70;
      aiSys_AttachToCraft_40AC10(&vars->aiHandle, 0, self, gunTurret_AiInitCallback_49EFDE, 0);
      vars->yawDeg = 0.0f;
      vars->pitchDeg = 0.0f;
      vars->farTicks = 0;
      vars->motorIsPlaying = 0;
      return 1;
    case MSG_EVENT_DESTROY:
      gunTurret_StopMotorLoop_49F318(vars);
      ai_ReleaseLevelObjectSlot_401718(vars->aiHandle, 0, &vars->def->base.header, 0, &vars->def->base.deathFx);
      aiSys_DetachAiVars_40B096(&vars->aiHandle);
      object_DisposeInstance_4710E0(&vars->base.inst->header);
      return 1;
    case MSG_EVENT_TICK:
      dt = *(float *)data;
      vars->dyingBurstTimer = vars->dyingBurstTimer - dt;
      stateMachine = vars->stateMachine;
      if ( vars->stateMachine )
      {
        if ( stateMachine == 1 )
        {
          int v64 = 0;
          switch ( vars->variantId )
          {
            case 0u:
              v64 = 0;
              break;
            case 1u:
              v64 = 1;
              break;
            case 2u:
              v64 = 2;
              break;
            case 3u:
              v64 = 4;
              break;
            case 4u:
              v64 = 5;
              break;
            default:
              break;
          }
          if ( mission_ByteRegs_7041C0[v64] == 1 )
          {
            gunTurret_BeginAiTargetSearch_49FEA5(vars, dt);
            gunTurret_SlewBarrelsToTarget_49FED5(vars, dt);
            src = vars->base.pose.axisX;
            math_SetRotationMatrixX_568740(&v62, vars->pitchDeg);
            X_4 = vars->yawDeg + 180.0f;
            math_RotateMatrixY_568790(&v62, X_4);
            math_TransformPoint_568950(&v62, &src, &vars->base.pose.axisX);
            LOBYTE(v63) = (uint8_t)ai_TargetInSecondaryCone_402230(vars->aiHandle);
            vars->base.pose.axisX = src;
            if ( v63 )
              ai_TickBehaviorCallbackByIdx_4029DF(vars->aiHandle, dt, 0, 0);
          }
        }
        else if ( stateMachine == 2 )
        {
          vars->dyingBurstTimer = vars->dyingBurstTimer - dt;
          if ( !(vars->dyingBurstTimer > 0.0f) )
          {
            v43 = rand() & 0x7F;
            vars->dyingBurstTimer = (float)(fabs((v43 - 64.0) / 800.0) + (double)0.1f);
            origin.x = (float)(((double)(rand() & 0x7F) - 64.0) / 400.0 * 4.0 + (double)vars->base.pose.position.x);
            y = vars->base.pose.position.y;
            v41 = rand() & 0x7F;
            origin.y = (float)(y - fabs((v41 - 64.0) / 320.0 * 4.0));
            origin.z = (float)(((double)(rand() & 0x7F) - 64.0) / 400.0 * 4.0 + (double)vars->base.pose.position.z);
            explosions_SpawnFireBurst_4C2D50(&origin);
            gunTurret_PlayHitSfx_49F2F0(&vars->base.pose);
            if ( --vars->dyingDebrisCounter <= 0 )
            {
              X_4a = vars->scaledBoundRadius * 3.0f;
              explosions_SpawnFireBurstSized_4C300B(&vars->base.pose.position, X_4a);
              weapons_SpawnDeathLight_4C3C64(&vars->base.pose.position);
              gunTurret_PlayDeathSfx_49F2C8(&vars->base.pose);
              vars->stateMachine = 3;
              gunTurret_SwapToDestroyedModel_4A0452(vars);
              self->target = 0;
              message_RemoveFromGroup_46D679(vars->msgGroupIds[0], self);
              if ( vars->variantId == 2 )
                v56 = rand() % 3 + 5;
              else
                v56 = rand() % 4 + 3;
              for ( i = 0; i < v56; ++i )
              {
                scale = vars->scaledBoundRadius / 2.0f;
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, scale, 60, 0, 0);
                outScaled.x = outScaled.x + vars->base.pose.position.x;
                outScaled.y = outScaled.y + vars->base.pose.position.y;
                outScaled.z = outScaled.z + vars->base.pose.position.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
                if ( vars->variantId == 2 )
                {
                  v34 = rand() & 0x7F;
                  v33 = (float)(fabs((v34 - 64.0) / 128.0) + 0.5);
                  v32 = rand() & 0x7F;
                  v31 = (float)(fabs((v32 - 64.0) / (double)25.6f) + 3.0);
                  v30 = rand() & 0x7F;
                  v29 = (float)(fabs((v30 - 64.0) / 8.0) + 18.0);
                  sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v29, v31, v33);
                }
                else
                {
                  v40 = rand() & 0x7F;
                  v39 = (float)(fabs((v40 - 64.0) / (double)213.33333f) + (double)0.3f);
                  v38 = rand() & 0x7F;
                  v37 = (float)(fabs((v38 - 64.0) / (double)42.666668f) + 2.0);
                  v36 = rand() & 0x7F;
                  v35 = (float)(fabs((v36 - 64.0) / (double)12.8f) + 12.0);
                  sfxImpact_SpawnDebrisChunk_47F124(&outScaled, &outUnitDir, v35, v37, v39);
                }
              }
            }
          }
        }
      }
      else
      {
        gunTurret_BeginAiTargetSearch_49FEA5(vars, 10.0f);
      }
      if ( vars->variantId != 1 )
      {
        X_4b = dt * 4.0f;
        gunTurret_AdvanceRecoilEnvelope_4A0588(vars, X_4b);
      }
      if ( l3d_IsActiveCameraInRangeOf_4CC03B(&vars->base.pose.position) )
      {
        vars->farTicks = 0;
      }
      else if ( ++vars->farTicks > 20 )
      {
        message_DestroyObject_46E051(self->Id);
        return 1;
      }
      aiSys_DestroyAiCraftAtPathEnd_40B24C(vars->aiHandle);
      return 1;
    case MSG_EVENT_RENDER:
      if ( vars->stateMachine != 3 )
      {
        m = &vars->bodyPart->matrix;
        bodyHob = vars->bodyHob;
        math_SetIdentity_568550(m);
        if ( (bodyHob->flags & 1) != 0 )
        {
          X_4c = -bodyHob->translate.z;
          X = -bodyHob->translate.y;
          scale_4 = -bodyHob->translate.x;
          math_TranslateMatrix_568580(m, scale_4, X, X_4c);
        }
        if ( (bodyHob->flags & 2) != 0 )
          math_ScaleMatrix_5685F0(m, bodyHob->scale.x, bodyHob->scale.y, bodyHob->scale.z);
        if ( (bodyHob->flags & 4) != 0 )
          math_RotateMatrixByQuat_5690D0(m, &bodyHob->quat);
        math_RotateMatrixY_568790(m, vars->yawDeg);
        if ( (bodyHob->flags & 8) != 0 && (bodyHob->flags & 1) != 0 )
        {
          X_4d = bodyHob->altTranslate.z + bodyHob->translate.z;
          Xa = bodyHob->altTranslate.y + bodyHob->translate.y;
          scale_4a = bodyHob->altTranslate.x + bodyHob->translate.x;
          math_TranslateMatrix_568580(m, scale_4a, Xa, X_4d);
        }
        else if ( (bodyHob->flags & 8) == 0 || (bodyHob->flags & 1) != 0 )
        {
          if ( (bodyHob->flags & 1) != 0 )
            math_TranslateMatrix_568580(m, bodyHob->translate.x, bodyHob->translate.y, bodyHob->translate.z);
        }
        else
        {
          math_TranslateMatrix_568580(m, bodyHob->altTranslate.x, bodyHob->altTranslate.y, bodyHob->altTranslate.z);
        }
        ma = &vars->gunsPart->matrix;
        gunsHob = vars->gunsHob;
        math_SetIdentity_568550(ma);
        if ( (gunsHob->flags & 1) != 0 )
        {
          X_4e = -gunsHob->translate.z;
          Xb = -gunsHob->translate.y;
          scale_4b = -gunsHob->translate.x;
          math_TranslateMatrix_568580(ma, scale_4b, Xb, X_4e);
        }
        if ( (gunsHob->flags & 2) != 0 )
          math_ScaleMatrix_5685F0(ma, gunsHob->scale.x, gunsHob->scale.y, gunsHob->scale.z);
        if ( (gunsHob->flags & 4) != 0 )
          math_RotateMatrixByQuat_5690D0(ma, &gunsHob->quat);
        math_RotateMatrixX_5686B0(ma, vars->pitchDeg);
        if ( (gunsHob->flags & 8) != 0 && (gunsHob->flags & 1) != 0 )
        {
          X_4f = gunsHob->altTranslate.z + gunsHob->translate.z;
          Xc = gunsHob->altTranslate.y + gunsHob->translate.y;
          scale_4c = gunsHob->altTranslate.x + gunsHob->translate.x;
          math_TranslateMatrix_568580(ma, scale_4c, Xc, X_4f);
        }
        else if ( (gunsHob->flags & 8) == 0 || (gunsHob->flags & 1) != 0 )
        {
          if ( (gunsHob->flags & 1) != 0 )
            math_TranslateMatrix_568580(ma, gunsHob->translate.x, gunsHob->translate.y, gunsHob->translate.z);
        }
        else
        {
          math_TranslateMatrix_568580(ma, gunsHob->altTranslate.x, gunsHob->altTranslate.y, gunsHob->altTranslate.z);
        }
        mb = &vars->barrelsPart->matrix;
        barrelsHob = vars->barrelsHob;
        math_SetIdentity_568550(mb);
        if ( (barrelsHob->flags & 1) != 0 )
        {
          X_4g = -barrelsHob->translate.z;
          Xd = -barrelsHob->translate.y;
          scale_4d = -barrelsHob->translate.x;
          math_TranslateMatrix_568580(mb, scale_4d, Xd, X_4g);
        }
        if ( (barrelsHob->flags & 2) != 0 )
          math_ScaleMatrix_5685F0(mb, barrelsHob->scale.x, barrelsHob->scale.y, barrelsHob->scale.z);
        if ( (barrelsHob->flags & 4) != 0 )
          math_RotateMatrixByQuat_5690D0(mb, &barrelsHob->quat);
        X_4h = vars->recoilIntensity * 4.0f;
        math_TranslateMatrix_568580(mb, 0.0f, 0.0f, X_4h);
        if ( (barrelsHob->flags & 8) != 0 && (barrelsHob->flags & 1) != 0 )
        {
          X_4i = barrelsHob->altTranslate.z + barrelsHob->translate.z;
          Xe = barrelsHob->altTranslate.y + barrelsHob->translate.y;
          scale_4e = barrelsHob->altTranslate.x + barrelsHob->translate.x;
          math_TranslateMatrix_568580(mb, scale_4e, Xe, X_4i);
        }
        else if ( (barrelsHob->flags & 8) == 0 || (barrelsHob->flags & 1) != 0 )
        {
          if ( (barrelsHob->flags & 1) != 0 )
            math_TranslateMatrix_568580(mb, barrelsHob->translate.x, barrelsHob->translate.y, barrelsHob->translate.z);
        }
        else
        {
          math_TranslateMatrix_568580(
            mb,
            barrelsHob->altTranslate.x,
            barrelsHob->altTranslate.y,
            barrelsHob->altTranslate.z);
        }
      }
      if ( vars->motorIsPlaying )
      {
        snd_Update3DSource_58A620(&vars->motorLoopSrc, &vars->base.pose.position, &vars->base.pose.velocity, 0x64u);
        motorPitchWheel = vars->motorPitchWheel;
        VoiceId_58AE40 = (unsigned int)snd_GetVoiceId_58AE40(&vars->motorLoopSrc);
        snd_BroadcastPitchWheel14Locked_58F4A0(VoiceId_58AE40, motorPitchWheel);
      }
      object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &vars->base.inst->header, &vars->base.pose.position, vars->scaledBoundRadius);
      return 1;
    case MSG_EVENT_HIT:
      hitData = (struct damage_event *)data;
      if ( ai_GetTierParam_40108C(vars->aiHandle) > 0 )
      {
        sfxJens_SpawnProjectileImpactByType_485A4A(data);
        gunTurret_PlayHitSfx_49F2F0(&vars->base.pose);
        if ( ai_SubtractTierParam_4010BD(vars->aiHandle, hitData->damageAmount) <= 0 )
        {
          gunTurret_StopMotorLoop_49F318(vars);
          vars->stateMachine = 2;
          vars->dyingBurstTimer = 0.0f;
          vars->dyingDebrisCounter = rand() % 3 + 3;
          if ( game_levelId_704264 != 17 )
            sfxJens_SpawnWaterMistEmitter_483197(&vars->base.pose.position, 0xFFFFu, 1.6f, 0.69999999f, 1.2f, 1.5f);
          message_RemoveFromGroup_46D679(vars->msgGroupIds[1], self);
          message_RemoveFromGroup_46D679(vars->msgGroupIds[2], self);
          if ( vars->msgGroupIds[3] != 0xFFFF )
            message_RemoveFromGroup_46D679(vars->msgGroupIds[3], self);
          message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
          worldObjects_ApplyGameEvent_4C1717(
            vars->def->base.deathFx.flagId,
            vars->def->base.deathFx.flagValue,
            vars->def->base.deathFx.counterAId,
            vars->def->base.deathFx.counterADelta,
            vars->def->base.deathFx.counterBId,
            vars->def->base.deathFx.counterBDelta);
          ai_CountEnemyDestroyed_403BB9(self);
          ai_TargetingClearLockState_40262E(vars->aiHandle);
          ai_MarkMessageUntargetable_402644(self);
        }
      }
      if ( hitData->projectileMsgId != 0xFFFF )
        message_DestroyObject_46E051(hitData->projectileMsgId);
      return 1;
    case MSG_EVENT_7:
      goto LABEL_145;
    case MSG_EVENT_COMMAND:
      /* Payload: faction as a full dword at +0x00, command byte at +0x18. */
      allegianceData = (uint8_t *)data;
      if ( allegianceData[24] == 8 && ai_GetTierParam_40108C(vars->aiHandle) > 0 )
      {
        int newFaction = *(int *)data;
        message_RemoveFromGroup_46D679(vars->msgGroupIds[1], self);
        vars->msgGroupIds[1] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[23 - (newFaction != 1)], self);
        message_RemoveFromGroup_46D679(vars->msgGroupIds[2], self);
        vars->msgGroupIds[2] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[newFaction != 1 ? 9 : 7], self);
        if ( vars->msgGroupIds[3] != 0xFFFF )
        {
          message_RemoveFromGroup_46D679(vars->msgGroupIds[3], self);
          if ( vars->def->reAllegianceFlag )
            vars->msgGroupIds[3] = message_AddToGroupSorted_46D459(message_GroupIds_7071A0[13 - (newFaction != 1)], self);
        }
        ai_SetFaction_401954(vars->aiHandle, newFaction);
      }
LABEL_145:
      ai_RelayEvent7AsHit_403C00(self, (struct ai_event7_relay_payload *)data);
      return 1;
    case MSG_EVENT_QUERY_HP:
      /* Writes the spawn node type code (not the hit points) into u16 slot 1. */
      ((uint16_t *)data)[1] = vars->def->base.header.typeCode;
      return 1;
    default:
      return 1;
  }
}
// 7041C0: using guessed type unsigned __int8 mission_ByteRegs_7041C0[3];
// 705508: using guessed type int game_DifficultyIndex_705508;

void __cdecl gunTurret_AiInitCallback_49EFDE(struct message_object *self, void *typeState, int *forcedOverrideArgs)
{
  int variantId;
  struct gturret_object_vars *vars;

  (void)typeState;
  (void)forcedOverrideArgs;
  vars = self->vars;
  if ( ai_LoadOrCacheTierParam_401000(vars->aiHandle, &vars->def->base.hitPoints, &vars->def->base.header) <= 0 )
    vars->stateMachine = 3;
  else
    vars->stateMachine = 0;
  vars->dyingBurstTimer = 0.0f;
  vars->recoilPhase = 1.0f;
  vars->recoilIntensity = 0.0f;
  vars->fireToggle = 0;
  vars->trackingSpeed = vars->def->trackingSpeedPerCraft[game_DifficultyIndex_705508];
  if ( !(vars->trackingSpeed > 0.0f) )
    _assert(TURRET_TRACKINGSPEED_LT_ZERO_5FE4D8, GUN_TURRET_C_5FE4A4, 167);
  ai_BeginTargetSearch_4019BE(
    vars->aiHandle,
    vars->def->primaryConeAngleDeg[game_DifficultyIndex_705508],
    vars->def->primaryRange[game_DifficultyIndex_705508],
    vars->def->secondaryConeAngleDeg[game_DifficultyIndex_705508],
    vars->def->secondaryRange[game_DifficultyIndex_705508]);
  ai_SetFaction_401954(vars->aiHandle, vars->def->factionId);
  variantId = vars->variantId;
  switch ( variantId )
  {
    case 1:
      ai_RegisterBehaviorCallback_402761(
        vars->aiHandle,
        vars->def->callbackParams.intervalBase,
        vars->def->callbackParams.intervalAfterTrigger,
        vars->def->callbackParams.maxCounter,
        vars->def->callbackParams.intervalJitterScale,
        gunTurret_FireMissilesIMTU_49F557,
        0,
        5.0f,
        50.0f,
        vars->def->fireRatePerCraft[game_DifficultyIndex_705508]);
      break;
    case 3:
      ai_RegisterBehaviorCallback_402761(
        vars->aiHandle,
        vars->def->callbackParams.intervalBase,
        vars->def->callbackParams.intervalAfterTrigger,
        vars->def->callbackParams.maxCounter,
        vars->def->callbackParams.intervalJitterScale,
        gunTurret_FireLaserSingleRTur_49F4A4,
        0,
        10.0f,
        15.0f,
        vars->def->fireRatePerCraft[game_DifficultyIndex_705508]);
      break;
    case 4:
      ai_RegisterBehaviorCallback_402761(
        vars->aiHandle,
        vars->def->callbackParams.intervalBase,
        vars->def->callbackParams.intervalAfterTrigger,
        vars->def->callbackParams.maxCounter,
        vars->def->callbackParams.intervalJitterScale,
        gunTurret_FireMissilesBTTU_49F97A,
        0,
        10.0f,
        50.0f,
        vars->def->fireRatePerCraft[game_DifficultyIndex_705508]);
      break;
    default:
      ai_RegisterBehaviorCallback_402761(
        vars->aiHandle,
        vars->def->callbackParams.intervalBase,
        vars->def->callbackParams.intervalAfterTrigger,
        vars->def->callbackParams.maxCounter,
        vars->def->callbackParams.intervalJitterScale,
        gunTurret_FireDualLaserDefault_49F345,
        0,
        10.0f,
        15.0f,
        vars->def->fireRatePerCraft[game_DifficultyIndex_705508]);
      break;
  }
}
// 705508: using guessed type int game_DifficultyIndex_705508;

void __cdecl gunTurret_PlayDeathSfx_49F2C8(math_pose *pose)
{
  snd_PlayOneShot3D_58A6E3(0, &pose->position, &pose->velocity, 25.0f, 0.80000001f, 0, 38, 0x7Fu, 0x5Au);
}

void __cdecl gunTurret_PlayHitSfx_49F2F0(math_pose *pose)
{
  snd_PlayOneShot3D_58A6E3(0, &pose->position, &pose->velocity, 24.0f, 0.5f, 0, 42, 0x7Fu, 0x50u);
}

void __cdecl gunTurret_StopMotorLoop_49F318(struct gturret_object_vars *state)
{
  if ( state->motorIsPlaying == 1 )
  {
    state->motorIsPlaying = 0;
    snd_StopSource_58ADA8(&state->motorLoopSrc);
  }
}

int __cdecl gunTurret_FireDualLaserDefault_49F345(struct message_object *self, int subCounter)
{
  float outClippedDist;
  float guidedTargetMsgIdAsFloat;
  math_vec3 axes[4];
  struct gturret_object_vars *vars;
  math_pose dst;
  math_matrix4x3 outMatrix;

  (void)subCounter;
  vars = self->vars;
  object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_default_left_5FE4F8, 0, &dst.position, &outMatrix, 0);
  object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_default_right_5FE4FC, 1, axes, &outMatrix, 1);
  ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)&dst.position, 0);
  ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)axes, 1);
  if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1
    && ai_TestForwardLineForFactionHit_403509(vars->aiHandle, axes, 0, &outClippedDist) == 1 )
  {
    ai_FireProjectile_402A26(
      vars->aiHandle,
      WPN_TYPE_LASER_VARIANT_2,
      &dst,
      &gturret_projectile_spawn_offset_5FE1E8,
      1u,
      10.0f,
      guidedTargetMsgIdAsFloat);
    ai_FireProjectile_402A26(
      vars->aiHandle,
      WPN_TYPE_LASER_VARIANT_2,
      (math_pose *)axes,
      &gturret_projectile_spawn_offset_5FE1E8,
      0,
      10.0f,
      outClippedDist);
    vars->recoilPhase = 0.0f;
    snd_PlayOneShot3D_58A6E3(
      0,
      &vars->base.pose.position,
      &vars->base.pose.velocity,
      18.0f,
      0.5f,
      0,
      22,
      0x7Fu,
      0x28u);
  }
  return 0;
}

int __cdecl gunTurret_FireLaserSingleRTur_49F4A4(struct message_object *self, int subCounter)
{
  math_pose dst;
  struct gturret_object_vars *vars;
  float guidedTargetMsgIdAsFloat;

  (void)subCounter;
  vars = self->vars;
  object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_rtur_5FE500, 0, &dst.position, 0, 0);
  ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)&dst.position, 0);
  if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
  {
    ai_FireProjectile_402A26(
      vars->aiHandle,
      WPN_TYPE_LASER_BASIC,
      &dst,
      &gturret_projectile_spawn_offset_5FE1E8,
      1u,
      10.0f,
      guidedTargetMsgIdAsFloat);
    snd_PlayOneShot3D_58A6E3(
      0,
      &vars->base.pose.position,
      &vars->base.pose.velocity,
      15.0f,
      0.5f,
      0,
      22,
      0x7Fu,
      0x28u);
  }
  return 0;
}

int __cdecl gunTurret_FireMissilesIMTU_49F557(struct message_object *self, int subCounter)
{
  uint16_t msgId;
  float outClippedDist;
  uint16_t a1[2];
  float guidedTargetMsgIdAsFloat;
  struct gturret_node_def *def;
  struct weapons_ProjectileCommand a3;
  math_vec3 axes[4];
  int v14;
  struct gturret_object_vars *vars;
  math_pose dst;
  int *v17;
  math_matrix4x3 outMatrix;

  (void)subCounter;
  vars = self->vars;
  def = vars->def;
  if ( !(def->weaponField_D0 * 0.25f >= ai_GetTargetGroupPosition_402549(vars->aiHandle, &dst)->position.y) )
    return 0;
  v17 = &def->weaponField_C0 + game_DifficultyIndex_705508;
  v14 = 0;
  if ( *v17 > 0 )
  {
    *v17 -= 2 - (def->weaponField_C4 != 0);
    if ( *v17 <= 0 )
      v14 = 1;
    a3.command = 0;
    a3.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(vars->aiHandle);
    a3.trackingPeriod = (float)((double)(&def->weaponField_CC)[game_DifficultyIndex_705508] * (double)0.033333335f);
    a3.maxActiveTime = 0.0f;
    a3.lockParam0C = 0.0f;
    a3.lockParam10 = -1.0f;
    a3.trackingMode = 2;
    object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_imtu_left_5FE504, 0, &dst.position, &outMatrix, 0);
    object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_imtu_right_5FE508, 1, axes, &outMatrix, 1);
    ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)&dst.position, 0);
    ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)axes, 1);
    msgId = (uint16_t)-1;
    a1[0] = (uint16_t)-1;
    if ( def->weaponField_C4 )
    {
      vars->fireToggle ^= 1u;
      if ( vars->fireToggle )
      {
        if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
        {
          a1[0] = ai_FireProjectile_402A26(
                    vars->aiHandle,
                    WPN_TYPE_MISSILE_HEAVY,
                    &dst,
                    0,
                    0,
                    5.0f,
                    guidedTargetMsgIdAsFloat);
          weapons_SpawnTileLightColored_4C3CC8(&dst.position, 128);
        }
      }
      else if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, axes, 0, &outClippedDist) == 1 )
      {
        a1[0] = ai_FireProjectile_402A26(vars->aiHandle, WPN_TYPE_MISSILE_HEAVY, (math_pose *)axes, 0, 0, 5.0f, outClippedDist);
        weapons_SpawnTileLightColored_4C3CC8(axes, 128);
      }
    }
    else
    {
      if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
      {
        a1[0] = ai_FireProjectile_402A26(
                  vars->aiHandle,
                  WPN_TYPE_MISSILE_HEAVY,
                  &dst,
                  0,
                  0,
                  5.0f,
                  guidedTargetMsgIdAsFloat);
        weapons_SpawnTileLightColored_4C3CC8(&dst.position, 128);
      }
      if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, axes, 0, &outClippedDist) == 1 )
      {
        msgId = ai_FireProjectile_402A26(vars->aiHandle, WPN_TYPE_MISSILE_HEAVY, (math_pose *)axes, 0, 0, 5.0f, outClippedDist);
        weapons_SpawnTileLightColored_4C3CC8(axes, 128);
      }
    }
    if ( def->weaponField_C8 )
    {
      if ( a1[0] != 0xFFFF )
        message_PingTarget_46D80A(a1[0], MSG_EVENT_PROJECTILE_COMMAND, &a3);
      if ( msgId != 0xFFFF )
        message_PingTarget_46D80A(msgId, MSG_EVENT_PROJECTILE_COMMAND, &a3);
    }
    if ( a1[0] != 0xFFFF || msgId != 0xFFFF )
      snd_PlayOneShot3D_58A6E3(
        0,
        &vars->base.pose.position,
        &vars->base.pose.velocity,
        19.0f,
        0.5f,
        0,
        48,
        0x7Fu,
        0x28u);
  }
  return v14;
}
// 705508: using guessed type int game_DifficultyIndex_705508;

int __cdecl gunTurret_FireMissilesBTTU_49F97A(struct message_object *self, int subCounter)
{
  uint16_t msgId;
  float outClippedDist;
  uint16_t a1[2];
  float guidedTargetMsgIdAsFloat;
  struct gturret_node_def *def;
  struct weapons_ProjectileCommand a3;
  math_vec3 axes[4];
  int v14;
  struct gturret_object_vars *vars;
  math_pose dst;
  int *v17;
  math_matrix4x3 outMatrix;

  (void)subCounter;
  vars = self->vars;
  def = vars->def;
  if ( def->weaponField_C0 )
  {
    if ( !(def->weaponField_D4 * 0.25f >= ai_GetTargetGroupPosition_402549(vars->aiHandle, &dst)->position.y) )
      return 0;
    v17 = &def->weaponField_C4 + game_DifficultyIndex_705508;
    v14 = 0;
    if ( *v17 > 0 )
    {
      *v17 -= 2 - (def->weaponField_C8 != 0);
      if ( *v17 <= 0 )
        v14 = 1;
      a3.command = 0;
      a3.targetMsgId = ai_GetTargetGroupFirstMsgId_4025E1(vars->aiHandle);
      /* BTTU layout: +0xD0 is the int tracking frame count (fild), the
         height gate is the float at +0xD4; IMTU uses +0xCC / +0xD0. */
      a3.trackingPeriod = (float)((double)(&def->weaponField_CC)[game_DifficultyIndex_705508 + 1] * (double)0.033333335f);
      a3.maxActiveTime = 0.0f;
      a3.lockParam0C = 0.0f;
      a3.lockParam10 = -1.0f;
      a3.trackingMode = 2;
      object_GetAnchorTransform_471F3F(
        vars->base.inst,
        gturret_anchor_bttu_active_left_5FE514,
        0,
        &dst.position,
        &outMatrix,
        0);
      object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_bttu_active_right_5FE518, 1, axes, &outMatrix, 1);
      ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)&dst.position, 0);
      ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)axes, 1);
      msgId = (uint16_t)-1;
      a1[0] = (uint16_t)-1;
      if ( def->weaponField_C8 )
      {
        vars->fireToggle ^= 1u;
        if ( vars->fireToggle )
        {
          if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
            a1[0] = ai_FireProjectile_402A26(
                      vars->aiHandle,
                      WPN_TYPE_MISSILE_HEAVY,
                      &dst,
                      0,
                      0,
                      5.0f,
                      guidedTargetMsgIdAsFloat);
        }
        else if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, axes, 0, &outClippedDist) == 1 )
        {
          a1[0] = ai_FireProjectile_402A26(vars->aiHandle, WPN_TYPE_MISSILE_HEAVY, (math_pose *)axes, 0, 0, 5.0f, outClippedDist);
        }
      }
      else
      {
        if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1 )
          a1[0] = ai_FireProjectile_402A26(
                    vars->aiHandle,
                    WPN_TYPE_MISSILE_HEAVY,
                    &dst,
                    0,
                    0,
                    5.0f,
                    guidedTargetMsgIdAsFloat);
        if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, axes, 0, &outClippedDist) == 1 )
          msgId = ai_FireProjectile_402A26(vars->aiHandle, WPN_TYPE_MISSILE_HEAVY, (math_pose *)axes, 0, 0, 5.0f, outClippedDist);
      }
      if ( def->weaponField_CC )
      {
        if ( a1[0] != 0xFFFF )
          message_PingTarget_46D80A(a1[0], MSG_EVENT_PROJECTILE_COMMAND, &a3);
        if ( msgId != 0xFFFF )
          message_PingTarget_46D80A(msgId, MSG_EVENT_PROJECTILE_COMMAND, &a3);
      }
      if ( a1[0] != 0xFFFF || msgId != 0xFFFF )
        snd_PlayOneShot3D_58A6E3(
          0,
          &vars->base.pose.position,
          &vars->base.pose.velocity,
          19.0f,
          0.5f,
          0,
          48,
          0x7Fu,
          0x28u);
    }
  }
  else
  {
    object_GetAnchorTransform_471F3F(
      vars->base.inst,
      gturret_anchor_bttu_default_left_5FE50C,
      0,
      &dst.position,
      &outMatrix,
      0);
    object_GetAnchorTransform_471F3F(vars->base.inst, gturret_anchor_bttu_default_right_5FE510, 1, axes, &outMatrix, 1);
    ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)&dst.position, 0);
    ai_ApplyAimJitter_402C27(vars->aiHandle, (math_pose *)axes, 1);
    if ( ai_TestForwardLineForFactionHit_403509(vars->aiHandle, &dst.position, 0, &guidedTargetMsgIdAsFloat) == 1
      && ai_TestForwardLineForFactionHit_403509(vars->aiHandle, axes, 0, &outClippedDist) == 1 )
    {
      ai_FireProjectile_402A26(
        vars->aiHandle,
        WPN_TYPE_LASER_VARIANT_2,
        &dst,
        &gturret_projectile_spawn_offset_5FE1E8,
        1u,
        10.0f,
        guidedTargetMsgIdAsFloat);
      ai_FireProjectile_402A26(
        vars->aiHandle,
        WPN_TYPE_LASER_VARIANT_2,
        (math_pose *)axes,
        &gturret_projectile_spawn_offset_5FE1E8,
        0,
        10.0f,
        outClippedDist);
      snd_PlayOneShot3D_58A6E3(
        0,
        &vars->base.pose.position,
        &vars->base.pose.velocity,
        18.0f,
        0.5f,
        0,
        22,
        0x7Fu,
        0x28u);
    }
  }
  return 0;
}
// 705508: using guessed type int game_DifficultyIndex_705508;

void __cdecl gunTurret_BeginAiTargetSearch_49FEA5(struct gturret_object_vars *state, float dt)
{
  ai_PickTargetFromCategories_401A6A(state->aiHandle, state->def->primaryTargetCategory, 6, dt);
  state->stateMachine = 1;
}

void __cdecl gunTurret_SlewBarrelsToTarget_49FED5(struct gturret_object_vars *state, float dt)
{
  double v2;
  double v3;
  float v4;
  float xa;
  float xb;
  float xc;
  int v8;
  int v9;
  math_vec3 axis;
  math_quat q;
  math_matrix4x3 matrix;
  math_vec3 a3;
  math_vec3 dst;
  math_pose *targetXform;
  math_matrix4x3 result;
  math_vec3 v17[4];
  math_vec3 outLeadPoint;
  float degrees;
  double cap;
  math_vec3 src;
  math_matrix4x3 m;
  int v22;

  v22 = 0;
  src = state->base.pose.axisX;
  math_SetRotationMatrixX_568740(&m, state->pitchDeg);
  v4 = state->yawDeg + 180.0f;
  math_RotateMatrixY_568790(&m, v4);
  math_TransformPoint_568950(&m, &src, &state->base.pose.axisX);
  v8 = (uint8_t)ai_HasValidTarget_40217A(state->aiHandle) == 1 && ai_TargetInPrimaryCone_40232F(state->aiHandle) == 1;
  LOBYTE(v22) = (uint8_t)v8;
  state->base.pose.axisX = src;
  if ( v22 == 1 )
  {
    targetXform = (math_pose *)ai_GetTargetGroupPosition_402549(state->aiHandle, (math_pose *)v17);
    if ( state->variantId == 1 )
      ai_ComputeLeadAimPoint_4037D7(&state->base.pose.position, targetXform, 5.0f, &outLeadPoint);
    else
      ai_ComputeLeadAimPoint_4037D7(&state->base.pose.position, targetXform, 10.0f, &outLeadPoint);
    math_BuildMatrix4x3FromPose_46F260(&matrix, &state->base.pose, 1.0f);
    math_InvertMatrix4x3_568400(&result, &matrix);
    math_TransformPoint_568950(&result, &outLeadPoint, &dst);
    dst.y = (float)((double)gturret_pitch_lead_offsets_5FE1F8[state->variantId] * (double)state->scaleRatio + (double)dst.y);
    math_Vec3NormalizeTo_568AC0(&a3, &dst);
    xa = state->pitchDeg + 180.0f;
    math_SetRotationMatrixX_568740(&matrix, xa);
    math_RotateMatrixY_568790(&matrix, state->yawDeg);
    math_TransformPoint_568950(&matrix, &gturret_forward_axis_local_5FE1D8, &dst);
    xb = (float)math_Vec3Dot_568B00(&dst, &a3);
    v2 = math_Acos_568110(xb) * (double)57.29578f;
    degrees = (float)v2;
    if ( !(v2 > (double)0.001f) )
    {
      gunTurret_StopMotorLoop_49F318(state);
    }
    else
    {
      v9 = degrees > 10.0f;
      cap = (double)dt * 30.0 * (double)state->trackingSpeed;
      if ( !(cap >= degrees) )
        degrees = (float)cap;
      math_Vec3Cross_568B20(&axis, &dst, &a3);
      math_Vec3Normalize_568A80(&axis);
      math_QuatFromUnitAxisAngle_568CE0(&q, &axis, degrees);
      math_QuatRotateVector_568D90(&q, &dst, &a3);
      axis.x = a3.x;
      axis.y = 0.0f;
      axis.z = a3.z;
      v3 = gunTurret_HorizAngleByCrossSign_4A02F4(&gturret_forward_axis_local_5FE1D8, &axis);
      degrees = (float)v3;
      xc = (float)(180.0 - v3);
      math_SetRotationMatrixY_568820(&matrix, xc);
      math_TransformPoint_568950(&matrix, &a3, &axis);
      axis.x = 0.0f;
      state->yawDeg = degrees + 180.0f;
      state->pitchDeg = (float)(gunTurret_HorizAngleByTargetYSign_4A0399(&gturret_forward_axis_local_5FE1D8, &axis) + 180.0);
      if ( !(state->pitchDeg > 180.0f) )
      {
        if ( !(-state->pitchDeg >= gturret_pitch_limits_5FE210[state->variantId].negMaxUpDeg) )
          state->pitchDeg = -gturret_pitch_limits_5FE210[state->variantId].negMaxUpDeg;
      }
      else if ( 360.0f - state->pitchDeg > gturret_pitch_limits_5FE210[state->variantId].maxDownDeg )
      {
        state->pitchDeg = 360.0f - gturret_pitch_limits_5FE210[state->variantId].maxDownDeg;
      }
      if ( v9 )
        gunTurret_StartMotorLoop_4A03FC(state);
      else
        gunTurret_StopMotorLoop_49F318(state);
    }
  }
}

double __cdecl gunTurret_HorizAngleByCrossSign_4A02F4(math_vec3 *reference, math_vec3 *target)
{
  float v3;
  float v4;
  math_vec3 a3;
  math_vec3 a2;
  math_vec3 a1;
  float x;

  v4 = (float)math_Vec3Dot_568B00(reference, target);
  v3 = (float)math_Vec3Length_568A50(reference);
  x = (float)(v4 / (math_Vec3Length_568A50(target) * v3));
  x = (float)(math_Acos_568110(x) * (double)57.29578f);
  a2 = *reference;
  a2.y = 0.0f;
  a3 = *target;
  a3.y = 0.0f;
  math_Vec3Cross_568B20(&a1, &a2, &a3);
  if ( !(a1.y >= 0.0f) )
    return -x;
  else
    return x;
}

double __cdecl gunTurret_HorizAngleByTargetYSign_4A0399(math_vec3 *reference, math_vec3 *target)
{
  float v3;
  float v4;
  float xa;
  float x;

  v4 = (float)math_Vec3Dot_568B00(reference, target);
  v3 = (float)math_Vec3Length_568A50(reference);
  xa = (float)(v4 / (math_Vec3Length_568A50(target) * v3));
  x = (float)(math_Acos_568110(xa) * (double)57.29578f);
  if ( target->y > 0.0f )
    return -x;
  else
    return x;
}

void __cdecl gunTurret_StartMotorLoop_4A03FC(struct gturret_object_vars *state)
{
  if ( !state->motorIsPlaying )
  {
    state->motorIsPlaying = 1;
    state->motorPitchWheel = 0x2000;
    snd_StartLoopSource3D_58AD55(
             &state->motorLoopSrc,
             &state->base.pose.position,
             &state->base.pose.velocity,
             8.0f,
             0.1f,
             7,
             39,
             1u,
             0x64u,
             0x28u);
  }
}

void __cdecl gunTurret_SwapToDestroyedModel_4A0452(struct gturret_object_vars *state)
{
  struct object_simple_instance *v1;
  int variantId;
  struct gturret_node_def *def;

  object_DisposeInstance_4710E0(&state->base.inst->header);
  variantId = state->variantId;
  if ( variantId == 2 )
  {
    state->base.inst = object_LookupAndAllocInstance_4706D7(MEGATURDST_5FE51C);
  }
  else if ( variantId == 3 )
  {
    state->base.inst = object_LookupAndAllocInstance_4706D7(R_TUR_DST_5FE528);
  }
  else
  {
    if ( variantId == 4 )
      v1 = object_LookupAndAllocInstance_4706D7(B_TTU_DST_5FE534);
    else
      v1 = object_LookupAndAllocInstance_4706D7(I_GTU_HI_DST_5FE540);
    state->base.inst = v1;
  }
  if ( !state->base.inst )
    _assert(TURRET_INST_5FE584, GUN_TURRET_C_5FE550, 730);
  def = state->def;
  math_SetScaleMatrix_568670(
    &state->base.inst->part0.matrix,
    def->base.header.scaleXYZ.x,
    def->base.header.scaleXYZ.y,
    def->base.header.scaleXYZ.z);
  math_RotateMatrixX_5686B0(&state->base.inst->part0.matrix, def->base.header.spawnEulerXYZ.x);
  math_RotateMatrixY_568790(&state->base.inst->part0.matrix, def->base.header.spawnEulerXYZ.y);
  math_RotateMatrixZ_568870(&state->base.inst->part0.matrix, def->base.header.spawnEulerXYZ.z);
  math_TranslateMatrix_568580(
    &state->base.inst->part0.matrix,
    state->base.pose.position.x,
    state->base.pose.position.y,
    state->base.pose.position.z);
}

void __cdecl gunTurret_AdvanceRecoilEnvelope_4A0588(struct gturret_object_vars *state, float dt)
{
  double v2;

  if ( !(state->recoilPhase >= 1.0f) )
  {
    state->recoilPhase = state->recoilPhase + dt;
    if ( !(state->recoilPhase > 1.0f) )
    {
      if ( state->recoilPhase >= 0.2f )
        v2 = 1.0 - ((double)state->recoilPhase - (double)0.2f) * 1.25;
      else
        v2 = state->recoilPhase * 5.0;
      state->recoilIntensity = (float)v2;
    }
    else
    {
      state->recoilPhase = 1.0f;
      state->recoilIntensity = 0.0f;
    }
  }
}
