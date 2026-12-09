/**
 * @file craft_collision.c
 * @brief Multi-anchor collision raycast + target-acquisition helpers.
 *
 * Functions: craft_AcquireTargetLockOn_40C5D6, craft_AcquireTargetForward_40C8FC
 * (compiled in awing.c), craft_TickCollisionRaycast_415750 and
 * craft_FindTargetByRay_4165BC (a separate collision object file whose name is
 * unknown).
 *
 * Floating point follows the x87 code of the original: compares that the
 * original takes on an unordered result (NaN) are written as negated ordered
 * compares, chains the FPU keeps in 80-bit registers are evaluated in double,
 * and floats the original copies with integer moves are copied as bits.
 */

#include "internal/craft_internal.h"

/* Bit-exact 32-bit float copy (the original copies these with integer mov). */
#define CRAFT_COPY_F32(dst, src) memcpy(&(dst), &(src), sizeof(float))

/* x87 `fcomp; test ah,40h`: true when a == b or the compare is unordered. */
#define CRAFT_EQ_OR_UNORDERED(a, b) (!((a) < (b) || (a) > (b)))

uint16_t __cdecl craft_AcquireTargetLockOn_40C5D6(
        math_pose *pose,
        math_vec3 *outLeadPos,
        uint16_t currTgt,
        float maxDist,
        float dotMin,
        float leadFactor,
        char hemisphere)
{
  long double lengthRaw;
  double fwdDotRaw;
  uint16_t bestId;
  math_vec3 leadPos;
  struct message_object *targetMsg;
  math_pose *targetPose;
  uint16_t id;
  int categoryIdx;
  math_vec3 origin;
  float nearDist;
  float distance;
  float score;
  float forwardDot;
  float leadTime;
  math_vec3 toTarget;
  float bestScore = 0.0f;                         /* read only once bestId is set */
  uint16_t iterState[4];
  math_vec3 targetPos;
  float farDist;

  nearDist = maxDist * 0.1f;
  origin.x = (float)(pose->position.x - (double)pose->axisX.x * nearDist);
  origin.y = (float)(pose->position.y - (double)pose->axisX.y * nearDist);
  origin.z = (float)(pose->position.z - (double)pose->axisX.z * nearDist);
  farDist = maxDist * 1.1f;
  bestId = 0xFFFF;
  for ( categoryIdx = 0; craft_TargetableCategories_5E8A00[categoryIdx] != 0xFFFF; ++categoryIdx )
  {
    for ( id = message_FirstByCategory_46E464(
                 message_GroupIds_7071A0[craft_TargetableCategories_5E8A00[categoryIdx]],
                 iterState);
          id != 0xFFFF;
          id = message_NextByCategory_46E537(iterState) )
    {
      targetMsg = message_GetById_46E422(id);
      /* Message flag 0x100: excluded from automatic targeting. */
      if ( (targetMsg->flagWord & 0x100) != 0 )
        continue;
      targetPose = (math_pose *)targetMsg->positionPtr;
      if ( targetMsg->target )
        raytest_GetWorldBoundingCenter_466142(targetMsg->target, &targetPos);
      else
        targetPos = targetPose->position;
      toTarget.x = targetPos.x - origin.x;
      toTarget.y = targetPos.y - origin.y;
      toTarget.z = targetPos.z - origin.z;
      lengthRaw = math_Vec3Length_568A50(&toTarget);
      distance = (float)lengthRaw;
      /* 0x40C71F: the first test is on the unrounded length (< or unordered passes),
       * the second on the float copy (unordered fails). */
      if ( !(lengthRaw >= farDist) && distance > nearDist )
      {
        toTarget.x = toTarget.x / distance;
        toTarget.y = toTarget.y / distance;
        toTarget.z = toTarget.z / distance;
        if ( CRAFT_EQ_OR_UNORDERED(leadFactor, 0.0f) )   /* 0x40C75C: an unordered leadFactor also means no lead */
        {
          leadPos = targetPos;
        }
        else
        {
          leadTime = distance / leadFactor;
          leadPos.x = (float)((double)targetPose->velocity.x * leadTime + targetPos.x);
          leadPos.y = (float)((double)targetPose->velocity.y * leadTime + targetPos.y);
          leadPos.z = (float)((double)targetPose->velocity.z * leadTime + targetPos.z);
          toTarget.x = leadPos.x - origin.x;
          toTarget.y = leadPos.y - origin.y;
          toTarget.z = leadPos.z - origin.z;
          math_Vec3Normalize_568A80(&toTarget);
        }
        fwdDotRaw = math_Vec3Dot_568B00(&toTarget, &pose->axisX);
        forwardDot = (float)fwdDotRaw;
        if ( fwdDotRaw > dotMin )
        {
          if ( hemisphere == 1 )
          {
            if ( math_Vec3Dot_568B00(&pose->axisY, &toTarget) > 0.0f )
              continue;
          }
          else if ( hemisphere == 2 && !(math_Vec3Dot_568B00(&pose->axisY, &toTarget) >= 0.0f) )  /* 0x40C844 */
          {
            continue;
          }
          if ( id == currTgt )
          {
            *outLeadPos = leadPos;
            return currTgt;
          }
          score = (float)((((double)1.0f - forwardDot) * 180.0f + 1.0f) * distance);
          /* Replace when score <= bestScore: ties go to the later candidate. */
          if ( bestId == 0xFFFF || bestScore >= score )
          {
            bestId = id;
            CRAFT_COPY_F32(bestScore, score);
            *outLeadPos = leadPos;
          }
        }
      }
    }
  }
  return bestId;
}

uint16_t __cdecl craft_AcquireTargetForward_40C8FC(
        math_pose *pose,
        math_vec3 *outLeadPos,
        uint16_t currTgt,
        float maxDist,
        float dotMin,
        float leadFactor)
{
  return craft_AcquireTargetLockOn_40C5D6(pose, outLeadPos, currTgt, maxDist, dotMin, leadFactor, 0);
}

uint16_t __cdecl craft_FindTargetByRay_4165BC(
        math_vec3 *origin,
        math_vec3 *rayDir,
        uint16_t selfMsgId,
        int unused,
        struct world_query_result *outResult,
        uint16_t category)
{
  /* MSG_EVENT_QUERY_HP reply block (8 bytes at ebp-18h): +0 requester id,
   * +2 kind code (int16), +4 hit points (dword, written by some responders). */
  int16_t hpQuery[4];
  struct message_object *msgObj;
  uint16_t msgId;
  uint16_t iterState[4];

  (void)unused;
  for ( msgId = message_FirstByCategory_46E464(category, iterState);
        msgId != 0xFFFF;
        msgId = message_NextByCategory_46E537(iterState) )
  {
    if ( selfMsgId == msgId )
      continue;
    msgObj = message_GetById_46E422(msgId);
    if ( !msgObj->target )
      continue;
    hpQuery[1] = -1;                              /* only the kind code is seeded */
    message_PingTarget_46D80A(msgId, MSG_EVENT_QUERY_HP, hpQuery);
    /* movsx: signed compare; responders with kind code >= 0x1000 are skipped. */
    if ( hpQuery[1] < 0x1000
      && raytest_TestSphereVsRay_464840(msgObj->target, origin, rayDir, outResult) )
      return msgId;
  }
  return 0xFFFF;
}

char __cdecl craft_TickCollisionRaycast_415750(
        struct craft_state *cv,
        float dt,
        float *outPitchAccum,
        float *outYawAccum,
        float *outRollAccum,
        uint8_t *outIsTerrainHit)
{
  uint16_t craftType;
  struct world_query_result *haltHit;
  struct world_query_result *snapHit;
  double damageRaw;
  float worldX;
  float worldZ;
  float upDotNormal;
  float fwdDotNormal;
  float fwdDotSlide;
  float alignDeg;
  uint16_t damageAmount;
  uint8_t bestIsTerrain;
  struct damage_event hitEvent;
  struct message_shove_payload shove;
  float damage;
  math_vec3 noseOffset;
  math_matrix4x3 slotMatrixCopy;
  struct world_query_result objectHit = {0};
  int bounce;
  unsigned int i;
  unsigned int hitCount;
  math_matrix4x3 rotMatrix;
  unsigned int j;
  float floorY;
  uint16_t targetMsgId = 0xFFFF;
  math_vec3 slideDir;
  math_pose anchors[6];
  math_vec3 scratch;
  char hitResult;
  struct craft_collision_hit hits[12];
  unsigned int best = 0;                          /* read only after a pass with hits */
  float slopeDeg;
  float forwardDeg = 0.0f;                        /* read only on anchor-0 paths that set it */
  math_vec3 noseSide;
  math_vec3 rayDir;
  math_vec3 slideAxis;
  math_matrix4x3 *slotMatrix;
  math_quat q;
  struct world_query_result floorQuery;
  int32_t dtBits;

  (void)outRollAccum;
  hitResult = 0;
  if ( CRAFT_EQ_OR_UNORDERED(dt, 0.0f) )          /* 0x415770: an unordered dt also returns 0 */
    return hitResult;
  memcpy(&dtBits, &dt, sizeof(dtBits));
  rayDir.x = cv->pose.velocity.x * dt;
  rayDir.y = cv->pose.velocity.y * dt;
  rayDir.z = cv->pose.velocity.z * dt;
  /* 0x4157A8..0x4157C8: an unordered component counts as zero. */
  if ( CRAFT_EQ_OR_UNORDERED(rayDir.x, 0.0f)
    && CRAFT_EQ_OR_UNORDERED(rayDir.y, 0.0f)
    && CRAFT_EQ_OR_UNORDERED(rayDir.z, 0.0f) )
    goto floor_clamp;
  slotMatrix = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
  bounce = 0;
  for ( ;; )
  {
    anchors[0] = cv->pose;
    /* Anchor names "zt", "zb", "zl", "zr", "zf"; the original indexes the name
     * table with i - 1 folded into its base. The callee fills position, axisX and
     * axisY of anchors[i]. */
    for ( i = 1; i < 6; ++i )
      object_GetAnchorTransform_471F3F(cv->inst, (const char *)craft_CollisionAnchorNames_5E9710[i - 1], 0, &anchors[i].position, 0, 0);
    /* Subtype 3 = CAM_SUB_FOLLOW_AXIS (cockpit view). */
    if ( viewport_States_705000[0].activeCamera->subtype == 3 )
    {
      craftType = cv->craftType;
      if ( craftType == 0 )
      {
        noseOffset.z = 0.0f;
        noseOffset.x = 0.0f;
        noseOffset.y = -8.2f;
      }
      else if ( craftType == CRAFT_VWING )
      {
        noseOffset.z = 0.0f;
        noseOffset.x = 0.0f;
        noseOffset.y = -1.0f;
      }
      else
      {
        noseOffset.z = 0.0f;
        noseOffset.y = 0.0f;
        noseOffset.x = 0.0f;
      }
      /* Same weighting as craft_OffsetPositionInCraftFrame_40E38B: x side, y axisY,
       * z axisX; only the y term is non-zero. */
      math_Vec3Cross_568B20(&noseSide, &anchors[5].axisY, &anchors[5].axisX);
      anchors[5].position.x = (float)((double)noseSide.x * noseOffset.x
                                    + (double)anchors[5].axisY.x * noseOffset.y
                                    + (double)anchors[5].axisX.x * noseOffset.z
                                    + anchors[5].position.x);
      anchors[5].position.y = (float)((double)noseSide.y * noseOffset.x
                                    + (double)anchors[5].axisY.y * noseOffset.y
                                    + (double)anchors[5].axisX.y * noseOffset.z
                                    + anchors[5].position.y);
      anchors[5].position.z = (float)((double)noseSide.z * noseOffset.x
                                    + (double)anchors[5].axisY.z * noseOffset.y
                                    + (double)anchors[5].axisX.z * noseOffset.z
                                    + anchors[5].position.z);
    }
    hitCount = 0;
    for ( i = 0; i < 6; ++i )
    {
      for ( j = 0; craft_CollisionCategoryList_5E970C[j] != 0xFFFF; ++j )
      {
        /* The 4th argument is the dt bits (not read by the callee). */
        targetMsgId = craft_FindTargetByRay_4165BC(
                        &anchors[i].position,
                        &rayDir,
                        cv->msgObjectId,
                        dtBits,
                        &objectHit,
                        message_GroupIds_7071A0[craft_CollisionCategoryList_5E970C[j]]);
        if ( targetMsgId != 0xFFFF )
          break;
      }
      if ( craft_CollisionCategoryList_5E970C[j] != 0xFFFF )
      {
        hits[hitCount].targetMsgId = targetMsgId;
        hits[hitCount].hit = objectHit;
        hits[hitCount].isTerrain = 0;
        hits[hitCount++].anchorIndex = (uint8_t)i;
      }
    }
    for ( i = 0; i < 6; ++i )
    {
      /* A terrain result leaves targetVolume / hitPartRecord unwritten. */
      if ( world_RaycastHeightmap_4C9973(
             &anchors[i].position,
             &rayDir,
             &camera_QueryHeightAndNormalContext_7064A4,
             &hits[hitCount].hit) )
      {
        hits[hitCount].isTerrain = 1;
        hits[hitCount++].anchorIndex = (uint8_t)i;
      }
    }
    if ( !hitCount )
      goto floor_clamp;
    best = 0;
    for ( j = 1; j < hitCount; ++j )
    {
      /* Only a strictly smaller fraction replaces; an unordered compare never does. */
      if ( hits[best].hit.fraction > hits[j].hit.fraction )
        best = j;
    }
    /* anchorIndex: 0 centre, 1 zt, 2 zb, 3 zl, 4 zr, 5 zf. */
    switch ( hits[best].anchorIndex )
    {
      case 0u:
      case 5u:
        upDotNormal = (float)math_Vec3Dot_568B00(&cv->pose.axisY, &hits[best].hit.normal);
        slopeDeg = (float)(math_Asin_568020(upDotNormal) * 57.295776f);
        fwdDotNormal = (float)math_Vec3Dot_568B00(&cv->pose.axisX, &hits[best].hit.normal);
        forwardDeg = (float)(math_Acos_568110(fwdDotNormal) * 57.295776f);
        if ( fabs(slopeDeg) >= 15.0 )             /* < or unordered -> shallow path */
          goto steep;
        if ( forwardDeg >= 90.0f )                /* < or unordered -> isTerrain test */
          goto identity_rotation;
        bestIsTerrain = hits[best].isTerrain;
        if ( !bestIsTerrain )
        {
          if ( hits[best].hit.targetVolume >= 0.7f )   /* < or unordered -> steep branch */
            goto halt;
          goto steep;
        }
        if ( bestIsTerrain != 1 )
          goto identity_rotation;
halt:
        haltHit = &hits[best].hit;
        CRAFT_COPY_F32(cv->pose.position.x, haltHit->position.x);
        CRAFT_COPY_F32(cv->pose.position.y, haltHit->position.y);
        CRAFT_COPY_F32(cv->pose.position.z, haltHit->position.z);
        cv->pose.velocity.z = 0.0f;
        cv->pose.velocity.y = 0.0f;
        cv->pose.velocity.x = 0.0f;
        cv->velMag = 0.0f;
        hitResult = 2;
        goto finish;
steep:
        if ( !(forwardDeg > 90.0f) )              /* 0x415EF2: <= or unordered */
        {
          if ( hits[best].isTerrain == 1 )
            goto terrain_snap;
          math_SetRotationMatrixX_568740(&rotMatrix, 180.0f * dt);
          *outPitchAccum = (float)(*outPitchAccum - 180.0f * (double)dt);
          if ( cv->angAccumEuler.y > 0.0f )
            cv->angAccumEuler.y = 0.0f;
          goto apply_rotation;
        }
        if ( hits[best].isTerrain == 1 )
          goto terrain_snap;
        math_SetRotationMatrixX_568740(&rotMatrix, -180.0f * dt);
        *outPitchAccum = (float)(180.0f * (double)dt + *outPitchAccum);
        if ( !(cv->angAccumEuler.y >= 0.0f) )     /* 0x415F49: < 0 or unordered */
          cv->angAccumEuler.y = 0.0f;
        goto apply_rotation;
identity_rotation:
        math_SetIdentity_568550(&rotMatrix);
        goto apply_rotation;
      case 1u:
        if ( hits[best].isTerrain == 1 )
          goto terrain_snap;
        math_SetRotationMatrixX_568740(&rotMatrix, -180.0f * dt);
        *outPitchAccum = (float)(180.0f * (double)dt + *outPitchAccum);
        if ( !(cv->angAccumEuler.y >= 0.0f) )     /* 0x415D2D: < 0 or unordered */
          cv->angAccumEuler.y = 0.0f;
        goto apply_rotation;
      case 2u:
        if ( hits[best].isTerrain == 1 )
          goto terrain_snap;
        math_SetRotationMatrixX_568740(&rotMatrix, 180.0f * dt);
        *outPitchAccum = (float)(*outPitchAccum - 180.0f * (double)dt);
        if ( cv->angAccumEuler.y > 0.0f )
          cv->angAccumEuler.y = 0.0f;
        goto apply_rotation;
      case 3u:
        math_SetRotationMatrixY_568820(&rotMatrix, 120.0f * dt);
        *outYawAccum = (float)(*outYawAccum - 120.0f * (double)dt);
        if ( cv->angAccumEuler.x > 0.0f )
          cv->angAccumEuler.x = 0.0f;
        goto apply_rotation;
      case 4u:
        math_SetRotationMatrixY_568820(&rotMatrix, -120.0f * dt);
        *outYawAccum = (float)(120.0f * (double)dt + *outYawAccum);
        if ( !(cv->angAccumEuler.x >= 0.0f) )     /* 0x415CBE: < 0 or unordered */
          cv->angAccumEuler.x = 0.0f;
        goto apply_rotation;
      default:
        goto apply_rotation;
    }

terrain_snap:
    if ( !hits[best].anchorIndex )
    {
      snapHit = &hits[best].hit;
      CRAFT_COPY_F32(cv->pose.position.x, snapHit->position.x);
      CRAFT_COPY_F32(cv->pose.position.y, snapHit->position.y);
      CRAFT_COPY_F32(cv->pose.position.z, snapHit->position.z);
      if ( !(forwardDeg >= 90.0f) )               /* 0x415FBD: < 90 or unordered rotates */
      {
        math_Vec3Cross_568B20(&scratch, &cv->pose.axisY, &hits[best].hit.normal);
        alignDeg = (float)((90.0f - (double)forwardDeg) * 1.25f);
        math_QuatFromAxisAngle_568C50(&q, &scratch, alignDeg);
        scratch = cv->pose.axisX;
        math_QuatRotateVector_568D90(&q, &scratch, &cv->pose.axisX);
        scratch = cv->pose.axisY;
        math_QuatRotateVector_568D90(&q, &scratch, &cv->pose.axisY);
      }
    }
    math_SetRotationMatrixX_568740(&rotMatrix, 180.0f * dt);
    *outPitchAccum = (float)(*outPitchAccum - 180.0f * (double)dt);
    if ( cv->angAccumEuler.y > 0.0f )
      cv->angAccumEuler.y = 0.0f;

apply_rotation:
    /* Post-multiply the rotation into the slot matrix, rebuild the pose, re-derive velocity and ray. */
    qmemcpy(&slotMatrixCopy, slotMatrix, sizeof(slotMatrixCopy));
    math_MultiplyMatrix4x3_5682E0(&slotMatrixCopy, &rotMatrix, slotMatrix);
    math_BuildPoseFromMatrix4x3_46F44C(&cv->pose, slotMatrix);
    hitResult = 1;
    cv->pose.velocity.x = cv->pose.axisX.x * cv->velMag;
    rayDir.x = cv->pose.velocity.x * dt;
    cv->pose.velocity.y = cv->pose.axisX.y * cv->velMag;
    rayDir.y = cv->pose.velocity.y * dt;
    cv->pose.velocity.z = cv->pose.axisX.z * cv->velMag;
    rayDir.z = cv->pose.velocity.z * dt;
    /* At most 5 passes, then the floor clamp. */
    if ( (unsigned int)++bounce >= 5 )
      goto floor_clamp;
  }

floor_clamp:
  worldZ = cv->pose.position.z + rayDir.z;
  worldX = cv->pose.position.x + rayDir.x;
  floorY = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, &floorQuery);
  /* floorY = max(terrain height, spawn floor); an unordered compare keeps the terrain height. */
  if ( craft_GetSpawnYFloor_40E75A() > floorY )
    floorY = (float)craft_GetSpawnYFloor_40E75A();
  /* Y-down: greater y is below the floor. */
  if ( (double)cv->pose.position.y + rayDir.y > floorY )
  {
    scratch.x = (float)(((double)cv->pose.position.x + rayDir.x) - (double)0.02f * floorQuery.normal.x);
    scratch.y = (float)(floorY - (double)0.02f * floorQuery.normal.y);
    scratch.z = (float)(((double)cv->pose.position.z + rayDir.z) - (double)0.02f * floorQuery.normal.z);
    slideDir.x = scratch.x - cv->pose.position.x;
    slideDir.y = scratch.y - cv->pose.position.y;
    slideDir.z = scratch.z - cv->pose.position.z;
    math_Vec3Normalize_568A80(&slideDir);
    cv->pose.position = scratch;
    fwdDotSlide = (float)math_Vec3Dot_568B00(&cv->pose.axisX, &slideDir);
    forwardDeg = (float)(math_Acos_568110(fwdDotSlide) * 57.295776f);
    math_Vec3Cross_568B20(&slideAxis, &cv->pose.axisX, &slideDir);
    math_QuatFromAxisAngle_568C50(&q, &slideAxis, forwardDeg);
    scratch = cv->pose.axisX;
    math_QuatRotateVector_568D90(&q, &scratch, &cv->pose.axisX);
    scratch = cv->pose.axisY;
    math_QuatRotateVector_568D90(&q, &scratch, &cv->pose.axisY);
    cv->pose.velocity.x = cv->pose.axisX.x * cv->velMag;
    cv->pose.velocity.y = cv->pose.axisX.y * cv->velMag;
    cv->pose.velocity.z = cv->pose.axisX.z * cv->velMag;
  }

finish:
  if ( hitResult )
  {
    /* Best hit of the last pass that had hits (a later pass without hits keeps it). */
    *outIsTerrainHit = hits[best].isTerrain;
    if ( !*outIsTerrainHit )
    {
      /* Sender is the player 0 craft, not cv->msgObjectId. */
      shove.senderMsgId = world_GetPlayerCraftMsgId_4D9D7D(0);
      shove.handled = 0;
      message_PingTarget_46D80A(hits[best].targetMsgId, MSG_EVENT_COLLISION_SHOVE, &shove);
      if ( !shove.handled )
      {
        damageRaw = (5.0f - (double)hits[best].hit.targetVolume) * 8.0f;
        damage = (float)damageRaw;
        /* The compare uses the unrounded value; the float copy is clamped to 40
         * (< 6 or unordered -> 6.0). */
        if ( damageRaw >= 6.0f )
        {
          if ( damage > 40.0f )
            damage = 40.0f;
        }
        else
        {
          damage = 6.0f;
        }
        hitEvent.projectileMsgId = 0xFFFF;
        hitEvent.senderTargetMsgId = 0xFFFF;
        hitEvent.weaponClass = 0;
        if ( hitResult == 2 )
          damageAmount = 500;
        else
          damageAmount = (uint16_t)(int32_t)damage;   /* ftol truncates; low 16 bits kept */
        hitEvent.damageAmount = damageAmount;
        hitEvent.impactOrigin = 0;
        message_PingTarget_46D80A(hits[best].targetMsgId, MSG_EVENT_HIT, &hitEvent);
      }
    }
    /* original behaviour: craftType == 4 && craftType == 3 never holds, so the
     * result-2 override for a craft whose up axis is nearly level is dead code. */
    if ( cv->craftType == 4
      && cv->craftType == 3
      && !(math_Vec3Dot_568B00(&cv->pose.axisY, &craft_WorldUpVec3_5E9700) >= 0.035f) )
    {
      hitResult = 2;
    }
  }
  math_BuildMatrix4x3FromPose_46F260(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, &cv->pose, 1.0f);
  return hitResult;
}
