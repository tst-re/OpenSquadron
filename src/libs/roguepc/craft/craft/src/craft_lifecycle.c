/**
 * @file craft_lifecycle.c
 * @brief craft.lib session lifecycle + spawn / terrain-clamp / state-timer /
 *        force-feedback / impulse helpers.
 *
 * Faithful 1:1 port of the lifecycle slice of craft.c
 * (D:\Scoundrel\Code\RoguePC\src\craft\). Float compares follow the x87
 * branch the original takes on an unordered (NaN) compare; floats the
 * original copies with integer moves are copied bitwise.
 */

#include "internal/craft_internal.h"

#include "math/vec.h"
#include "math/matrix.h"
#include "math/misc.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


//----- (0040E38B) --------------------------------------------------------
void __cdecl craft_OffsetPositionInCraftFrame_40E38B(math_vec3 *position, math_vec3 *localOffsetVec3, struct craft_state *cs)
{
  math_vec3 sideAxis; // [esp+0h] [ebp-Ch] BYREF

  math_Vec3Cross_568B20(&sideAxis, &cs->pose.axisY, &cs->pose.axisX);
  /* 0x40E3A9..0x40E42E: three 80-bit sums, one fstp each */
  position->x = (float)((double)sideAxis.x * (double)localOffsetVec3->x
                      + (double)cs->pose.axisY.x * (double)localOffsetVec3->y
                      + (double)cs->pose.axisX.x * (double)localOffsetVec3->z
                      + (double)position->x);
  position->y = (float)((double)sideAxis.y * (double)localOffsetVec3->x
                      + (double)cs->pose.axisY.y * (double)localOffsetVec3->y
                      + (double)cs->pose.axisX.y * (double)localOffsetVec3->z
                      + (double)position->y);
  position->z = (float)((double)sideAxis.z * (double)localOffsetVec3->x
                      + (double)cs->pose.axisY.z * (double)localOffsetVec3->y
                      + (double)cs->pose.axisX.z * (double)localOffsetVec3->z
                      + (double)position->z);
}

//----- (0040E450) --------------------------------------------------------
void __cdecl craft_EndPlayerSession_40E450(struct craft_state *cv)
{
  uint16_t msgId; // [esp+0h] [ebp-4h]

  if ( cv->msgNodeId != 0xFFFF )
  {
    while ( 1 )
    {
      msgId = message_GetSubscriptionTarget_46EACF(cv->msgNodeId);
      if ( msgId == 0xFFFF )
        break;
      message_DestroyObject_46E051(msgId);      // destroy linked objects until the node is empty
    }
    message_ReleaseSubscription_46E945(cv->msgNodeId);
    cv->msgNodeId = 0xFFFF;                     // no session node
  }
  craft_StopCraftSound_40E4CE(cv);
}

//----- (0040E4FC) --------------------------------------------------------
void __cdecl craft_TriggerForceFeedback_40E4FC(struct craft_state *cv, int effectIdx)
{
  // game_Options bits 0x20 / 0x40 disable the effect
  if ( (game_Options_704240 & 0x20) == 0
    && (game_Options_704240 & 0x40) == 0
    && !mission_PauseFlag_704D28
    && (cv->ffEffectIdx <= effectIdx || !input_IsFFKeyActive_584DF0(cv->worldSlot)) )
  {
    if ( cv->ffEffectHandle != -1 )
      input_StopFFKey_584D50(cv->ffEffectHandle);
    cv->ffEffectHandle = input_StartFFEffect_584C50((uint8_t)cv->worldSlot, (const uint16_t *)&unk_645EB8[12 * effectIdx]);
    if ( cv->ffEffectHandle != -1 )
      cv->ffEffectIdx = effectIdx;
  }
}

//----- (0040E72D) --------------------------------------------------------
void __cdecl craft_SetImpulseVec3_40E72D(uint8_t slot, math_vec3 *impulse)
{
  memcpy(&world_CraftSlots_704D40[slot].cv.impulseVec3, impulse, sizeof(math_vec3));
}

//----- (0040E75A) --------------------------------------------------------
double __cdecl craft_GetSpawnYFloor_40E75A(void)
{
  return craft_PlayAreaMinY_645E7C;
}

//----- (0040E765) --------------------------------------------------------
void __cdecl craft_PlaceAtSpawnPoint_40E765(struct craft_state *cv, math_vec3 *spawnRef)
{
  struct message_object *msgObj; // eax
  struct l3d_player_start_box *startBox; // [esp+0h] [ebp-14h]
  math_vec3 eulerDeg; // [esp+4h] [ebp-10h] BYREF
  struct l3d_object *restartPoint; // [esp+10h] [ebp-4h]

  restartPoint = 0;
  if ( spawnRef && (restartPoint = craft_FindNearestStartPosBox_40EAEA(spawnRef)) != 0 )
  {
    /* nearest open restart point; integer mov copies (bit-exact) */
    memcpy(&cv->pose.position.x, &restartPoint->spawnPosition.x, sizeof(float));
    memcpy(&cv->pose.position.y, &restartPoint->spawnPosition.y, sizeof(float));
    memcpy(&cv->pose.position.z, &restartPoint->spawnPosition.z, sizeof(float));
    memcpy(&eulerDeg, &restartPoint->spawnEulerXYZ, sizeof(math_vec3));
  }
  else
  {
    startBox = (struct l3d_player_start_box *)l3d_FindBoxByName_4CBA48(PLAYER_STARTPOSITION_5E9404);
    if ( startBox )
    {
      /* player_StartPosition box; integer mov copies */
      memcpy(&cv->pose.position, &startBox->spawnPosition, sizeof(math_vec3));
      memcpy(&eulerDeg, &startBox->spawnEulerXYZ, sizeof(math_vec3));
      /* play area = world bounds inset by spawnXZMargin */
      craft_PlayAreaMinX_645E74 = world_hmap_703FA0.worldOriginX + startBox->spawnXZMargin;
      craft_PlayAreaMaxX_645A4C = world_hmap_703FA0.worldMaxX - startBox->spawnXZMargin;
      craft_PlayAreaMinZ_645E78 = world_hmap_703FA0.worldOriginZ + startBox->spawnXZMargin;
      craft_PlayAreaMaxZ_645A50 = world_hmap_703FA0.worldMaxZ - startBox->spawnXZMargin;
      /* 0x40E85B test ah,1: floor < ceiling or unordered -> box values */
      if ( startBox->spawnYFloor >= startBox->spawnYCeiling )
      {
        craft_PlayAreaMinY_645E7C = -15.0f;
        craft_PlayAreaMaxY_645E70 = 15.0f;
      }
      else
      {
        memcpy(&craft_PlayAreaMinY_645E7C, &startBox->spawnYFloor, sizeof(float));
        memcpy(&craft_PlayAreaMaxY_645E70, &startBox->spawnYCeiling, sizeof(float));
      }
    }
    else
    {
      /* 0x40E898..0x40E8D1: (max - origin) / 2.0f + origin in one 80-bit chain */
      cv->pose.position.x = (float)(((double)world_hmap_703FA0.worldMaxX - (double)world_hmap_703FA0.worldOriginX) / 2.0
                                   + (double)world_hmap_703FA0.worldOriginX);
      cv->pose.position.z = (float)(((double)world_hmap_703FA0.worldMaxZ - (double)world_hmap_703FA0.worldOriginZ) / 2.0
                                   + (double)world_hmap_703FA0.worldOriginZ);
      cv->pose.position.y = (float)((double)world_QueryHeightAndNormal_4C8BA0(
                                               cv->pose.position.x,
                                               cv->pose.position.z,
                                               &camera_QueryHeightAndNormalContext_7064A4,
                                               0)
                                   - 10.0);     // Y-down: 10 units above the terrain
      eulerDeg.x = 0.0f;
      eulerDeg.y = 0.0f;
      eulerDeg.z = 1.0f;                        // Euler (0, 0, 1) degrees
      craft_PlayAreaMinX_645E74 = world_hmap_703FA0.worldOriginX + 15.0f;
      craft_PlayAreaMaxX_645A4C = world_hmap_703FA0.worldMaxX - 15.0f;
      craft_PlayAreaMinZ_645E78 = world_hmap_703FA0.worldOriginZ + 15.0f;
      craft_PlayAreaMaxZ_645A50 = world_hmap_703FA0.worldMaxZ - 15.0f;
      craft_PlayAreaMinY_645E7C = -15.0f;
      craft_PlayAreaMaxY_645E70 = 15.0f;
    }
  }
  math_BuildPureRotation_477E97(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, 0.0f, 0.0f, 0.0f);
  math_RotateMatrixX_5686B0(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, eulerDeg.x);
  math_RotateMatrixY_568790(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, eulerDeg.y);
  math_RotateMatrixZ_568870(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, eulerDeg.z);
  /* translation row = position (integer mov) */
  memcpy(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[9], &cv->pose.position.x, sizeof(float));
  memcpy(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[10], &cv->pose.position.y, sizeof(float));
  memcpy(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[11], &cv->pose.position.z, sizeof(float));
  math_BuildPoseFromMatrix4x3_46F44C(&cv->pose, &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot);
  /* eulerDeg receives the decomposed position, not read afterwards */
  math_DecomposeTransform_477ADC(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, &eulerDeg, &cv->angDeltaEuler);
  msgObj = message_GetById_46E422(cv->msgObjectId);
  ai_MarkMessageTargetable_40265A(msgObj);
}

//----- (0040EAEA) --------------------------------------------------------
struct l3d_object *__cdecl craft_FindNearestStartPosBox_40EAEA(math_vec3 *origin)
{
  double dist; // st7
  float distF; // [esp+0h] [ebp-20h]
  math_vec3 delta; // [esp+4h] [ebp-1Ch] BYREF
  struct l3d_object *nearest; // [esp+10h] [ebp-10h]
  struct l3d_object *obj; // [esp+14h] [ebp-Ch]
  unsigned int i; // [esp+18h] [ebp-8h]
  float currentMinDist; // [esp+1Ch] [ebp-4h]

  i = 0;
  currentMinDist = 10000000.0f;                 // 1.0e7
  nearest = 0;
  while ( i < (unsigned int)l3d_LevelData_704040->numObjects )
  {
    if ( l3d_LevelData_704040->objects[i]->type == 2 )   // OBJTYPE_RESTART_POINT
    {
      obj = l3d_LevelData_704040->objects[i];
      if ( (!obj->gate.flagId || mission_GameSystemFlags_70547F[obj->gate.flagId])
        && (!obj->gate.counterId || mission_Counters_70525C[obj->gate.counterId] >= obj->gate.counterThreshold) )
      {
        delta.x = origin->x - obj->spawnPosition.x;
        delta.y = origin->y - obj->spawnPosition.y;
        delta.z = origin->z - obj->spawnPosition.z;
        dist = (double)math_Vec3Length_568A50(&delta);
        distF = (float)dist;                    // fst: rounded copy, compare uses st0
        /* 0x40EBCB test ah,1: taken when dist < min or unordered */
        if ( !(dist >= currentMinDist) )
        {
          memcpy(&currentMinDist, &distF, sizeof(float));
          nearest = obj;
        }
      }
    }
    ++i;
  }
  return nearest;
}

//----- (0040EBE8) --------------------------------------------------------
void __cdecl craft_TickHealthRegen_40EBE8(struct craft_state *cv, float dt)
{
  /* 0x40EC24 test ah,40h: equal or unordered skips -> proceed only on < or > */
  if ( cv->health > 0.0f
    && game_DifficultyIndex_705508 != 3
    && (cv->health < cv->maxHealth || cv->health > cv->maxHealth)
    && craft_CriticalDamageVoicePending_5E9384 )
  {
    switch ( cv->craftType )
    {
      case 0u:
      case 1u:
      case 5u:
      case 8u:
        /* 0x40EC65..0x40EC80: one 80-bit chain */
        cv->health = (float)((double)cv->maxHealth / 180.0 * (double)dt + (double)cv->health);
        if ( cv->health > cv->maxHealth )
          memcpy(&cv->health, &cv->maxHealth, sizeof(float));   // integer mov copy
        break;
      default:
        return;
    }
  }
}

//----- (00412B23) --------------------------------------------------------
void __cdecl craft_ClampToGround_412B23(struct craft_state *cv)
{
  struct world_query_result outResult; // [esp+0h] [ebp-28h] BYREF

  world_QueryHeightAndNormal_4C8BA0(
    cv->pose.position.x,
    cv->pose.position.z,
    &camera_QueryHeightAndNormalContext_7064A4,
    &outResult);
  /* 0x412B55 test ah,41h: groundY <= craftY or unordered -> 0.125 above the surface */
  if ( !(outResult.position.y > cv->pose.position.y) )
    cv->pose.position.y = outResult.position.y - 0.125f;
}

//----- (0041356E) --------------------------------------------------------
void __cdecl craft_Nop_TickFinalExplosion_41356E(struct craft_state *cv, float dt)
{
  (void)cv;
  (void)dt;
}

//----- (00413576) --------------------------------------------------------
bool __cdecl craft_IsInPostSpawnGrace_413576(struct craft_state *cv)
{
  /* 0x41358A test ah,41h: <= 0 or unordered -> false */
  if ( !(cv->postSpawnTimer > 0.0f) )
    return false;
  // 1.0 = armed, not counting yet: start the countdown (NaN already returned above)
  if ( cv->postSpawnTimer == 1.0f )
    cv->postSpawnTimer = (float)((double)cv->postSpawnTimer - (double)0.0099999998f);
  return true;
}

//----- (004135C5) --------------------------------------------------------
void __cdecl craft_TickTrainingGrace_4135C5(struct craft_state *cv, float dt)
{
  cv->phaseTimer = (float)((double)cv->phaseTimer - (double)dt);
  /* 0x4135EE test ah,41h: <= 0 or unordered -> expired */
  if ( !(cv->phaseTimer > 0.0f) )
    cv->stateFlags = CRAFT_STATE_FLAG_ALIVE;    // drops TRAINING_GRACE and every other flag
}

//----- (00413601) --------------------------------------------------------
void __cdecl craft_BeginPlayerSession_413601(struct craft_state *cv)
{
  unsigned int visFlags; // ecx
  float postSpawnTimerInit; // [esp+4h] [ebp-4h]

  craft_SpeechCooldown_645F68 = 0.0f;
  craft_LastSpokenSpeechId_5E9380 = -1;
  craft_CriticalDamageVoicePending_5E9384 = 1;  // re-arms the one-shot critical-damage lines
  cv->pose.velocity.x = 0.0f;
  cv->pose.velocity.y = 0.0f;
  cv->pose.velocity.z = 0.0f;
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & CRAFT_STATE_FLAG_TRAINING_GRACE) != 0 )
  {
    cv->phaseTimer = 2.0f;                      // respawn: keep msgNodeId, EndPlayerSession drains it
  }
  else
  {
    cv->phaseTimer = 0.0f;
    cv->laser_fire_mode = CRAFT_LASER_FIRE_SINGLE;
    cv->defaultCamRingIdx = 2;
    cv->msgNodeId = 0xFFFF;                     // fresh session: nothing to drain
  }
  craft_EndPlayerSession_40E450(cv);
  cv->msgNodeId = message_AllocNode_46D35C(0);  // new session node for child message objects
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x400) != 0 )
    cv->laserPowerScale = 2.0f;
  else
    cv->laserPowerScale = 1.0f;
  if ( (loadsave_UnlockFlagsAtLevelStart_704948 & 0x20000) != 0 )
    postSpawnTimerInit = 1.0f;
  else
    postSpawnTimerInit = 0.0f;
  memcpy(&cv->postSpawnTimer, &postSpawnTimerInit, sizeof(float));  // 1.0 arms the post-spawn damage grace (integer mov)
  cv->field_188 = 0;                            // field_188: written only here
  cv->tumbleTimer = 0.0f;
  cv->field_17C = 0;                            // field_17C: written only here
  camera_InitForCraftType_462E52(cv->worldSlot, cv->craftType, &cv->pose);
  craft_ResetTerrainLerp_413A45();
  craft_ClearImpulseVec3_413A19(cv);
  visFlags = l3d_VisibilityFlags_704D24;
  BYTE1(visFlags) = BYTE1(l3d_VisibilityFlags_704D24) & 0xFE;
  l3d_VisibilityFlags_704D24 = visFlags;        // clear bit 0x100 (and ch, 0FEh)
  craft_FlushControllerEvents_413A5E(cv);
  craft_InitLevelSpeechTable_41384E();
  if ( cv->craftType < 3u || cv->craftType > 4u )
    loadsave_Flags_70423C[cv->worldSlot] |= 0x2000000u;   // set for every craft except types 3..4
  else
    loadsave_Flags_70423C[cv->worldSlot] &= ~0x2000000u;
  pcCifr_StopAllEffects_4DE423();
  pcCifr_LoadEffectSet_4DE0E0(cv->craftType);
  craft_FfProximityPing_414437(cv, 0, 0.0f, 0.0f, 0.0f);  // cv != NULL: registers the FF proximity target; 5 args pushed
  craft_PitchAutoLevelFlag_645F70 = 0;
  cv->surfaceNormalsSeeded = 0;                 // terrain surface-normal cache not primed
}

//----- (00413A19) --------------------------------------------------------
void __cdecl craft_ClearImpulseVec3_413A19(struct craft_state *cv)
{
  cv->impulseVec3.z = 0.0f;
  cv->impulseVec3.y = 0.0f;
  cv->impulseVec3.x = 0.0f;
}

//----- (00413A45) --------------------------------------------------------
void __cdecl craft_ResetTerrainLerp_413A45(void)
{
  craft_TerrainPitchBlend_645A48 = 0.0f;
  craft_TerrainRollBlend_645C60 = 0.0f;
}

//----- (00413A5E) --------------------------------------------------------
void __cdecl craft_FlushControllerEvents_413A5E(struct craft_state *cv)
{
  controller_ConsumeEvent_46861E(cv->worldSlot, 0);
  controller_ConsumeEvent_46861E(cv->worldSlot, 2);
  controller_ConsumeEvent_46861E(cv->worldSlot, 1);
  controller_ConsumeEvent_46861E(cv->worldSlot, 15);
  controller_ConsumeEvent_46861E(cv->worldSlot, 33);
}
