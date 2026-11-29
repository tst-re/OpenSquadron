/**
 * @file craft_terrain.c
 * @brief Craft terrain interaction + death / tumble / settle state-machine ticks.
 *
 * Functions: craft_TickTerrainPhysics_4113B5, craft_StartDeathSequence_41263F,
 * craft_EnterStuckState_412B6D, craft_LayWreckFlatOnLand_412D2D,
 * craft_TickTumblingPhysics_412DE0, craft_TickPostCrashSettle_4131B8,
 * craft_EnterFinalExplosion_4134BC.
 *
 * Floating point follows the x87 code of the original: compares that the
 * original takes on an unordered result (NaN) are written as negated ordered
 * compares, chains the FPU keeps in 80-bit registers are evaluated in double,
 * and floats the original copies with integer moves are copied as bits.
 *
 * Original: craft.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/craft_internal.h"

/* Bit-exact 32-bit float copy (the original copies these with integer mov). */
#define CRAFT_COPY_F32(dst, src) memcpy(&(dst), &(src), sizeof(float))

/* x87 `fcomp; test ah,40h`: true when a == b or the compare is unordered. */
#define CRAFT_EQ_OR_UNORDERED(a, b) (!((a) < (b) || (a) > (b)))

/* One surface-normal component steps 0.5/s toward its sample; an overshoot
 * snaps to the sample by bit copy (0x411A99..0x411E56). */
#define CRAFT_STEP_NORMAL_COMPONENT(cur, target, dt)              \
  do {                                                            \
    if ( !((cur) >= (target)) )                                   \
    {                                                             \
      (cur) = (float)((double)(dt) * 0.5f + (cur));               \
      if ( (cur) > (target) )                                     \
        CRAFT_COPY_F32((cur), (target));                          \
    }                                                             \
    else if ( (cur) > (target) )                                  \
    {                                                             \
      (cur) = (float)((cur) - (double)(dt) * 0.5f);               \
      if ( !((cur) >= (target)) )                                 \
        CRAFT_COPY_F32((cur), (target));                          \
    }                                                             \
  } while (0)

void __cdecl craft_TickTerrainPhysics_4113B5(
        struct craft_state *cv,
        float dt,
        float *outPitch,
        float *outYaw,
        float *outRoll,
        uint8_t *outPitchLevelFlag,
        uint8_t *outRollLevelFlag)
{
  double ceilingAltRaw;
  double pitchBlendUp;
  double pitchBlendDown;
  double rollBlendUp;
  double rollBlendDown;
  float ceilTiltCos;
  float nowPitchSin;
  float aheadPitchSin;
  float nowRollSin;
  float aheadRollSin;
  float floorTiltCos;
  float fullFollowClearance;
  float aheadClearance;
  float startFollowClearance;
  float groundAltAhead = 0.0f;                    /* only read on the types 3/4 path that sets it */
  float floorAlt;
  math_vec3 targetOffset;
  float worldX;
  float worldY;
  float worldZ;
  unsigned int i;
  float skimClearance;
  float blendT;
  math_vec3 dir;
  float groundClearance;
  float ceilingAlt;
  float degrees;
  float swapTmp;
  float axisAmplitude;
  float surfaceRollDeg;
  float aheadRollDeg;
  float surfacePitchDeg;
  float aheadPitchDeg;
  math_quat q;
  struct world_query_result terrainHits[2];
  math_vec3 axis;
  float emitterSize;
  int32_t emitterSizeBits;
  math_vec3 *surfaceNormal;

  memset(&targetOffset, 0, sizeof(targetOffset));
  craft_TickTerrainSkimSound_412514(cv);
  /* height(x,z) - y: clearance above the ground (Y-down); no query result is requested. */
  groundClearance = world_QueryHeightAndNormal_4C8BA0(
                      cv->pose.position.x,
                      cv->pose.position.z,
                      &camera_QueryHeightAndNormalContext_7064A4,
                      0)
                  - cv->pose.position.y;
  axisAmplitude = 0.4f;
  skimClearance = 0.2f;
  emitterSize = 0.7f;
  switch ( cv->craftType )
  {
    case 2u:
      axisAmplitude = 0.2f;
      break;
    case 3u:
      skimClearance = 0.3f;
      break;
    case 4u:
      skimClearance = 0.25f;
      axisAmplitude = -0.2f;
      emitterSize = 0.2f;
      if ( groundClearance >= skimClearance )     /* < or unordered -> wake/start path */
      {
        craft_StopCraftSound_40E4CE(cv);
      }
      else
      {
        if ( viewport_States_705000[0].activeCamera->subtype != 3 )
        {
          memcpy(&emitterSizeBits, &emitterSize, sizeof(emitterSizeBits));
          sfxJens_SpawnWakeRateLimited_4869EB(
            (int16_t)cv->msgObjectId,
            &cv->pose.position,
            axisAmplitude,
            4.0f,
            -85.0f,
            0.05f,
            0.2f,
            &targetOffset,
            emitterSizeBits);
        }
        craft_StartTerrainSkimSound_412441(cv);
      }
      /* Type 4 replaces the generic threshold: the test below normally takes the stop path. */
      skimClearance = -10.0f;
      break;
    case 5u:
      skimClearance = 0.4f;
      axisAmplitude = 1.0f;
      emitterSize = 1.8f;
      break;
    case 6u:
      axisAmplitude = 0.2f;
      emitterSize = 0.5f;
      break;
    case 7u:
      axisAmplitude = 0.5f;
      skimClearance = 0.4f;
      emitterSize = 1.0f;
      break;
    case 8u:
      axisAmplitude = 0.2f;
      emitterSize = 0.2f;
      break;
    default:
      break;
  }
  if ( groundClearance >= skimClearance )         /* < or unordered -> wake/start path */
  {
    craft_StopCraftSound_40E4CE(cv);
  }
  else
  {
    if ( viewport_States_705000[0].activeCamera->subtype != 3 )
    {
      memcpy(&emitterSizeBits, &emitterSize, sizeof(emitterSizeBits));
      sfxJens_SpawnWakeRateLimited_4869EB(
        (int16_t)cv->msgObjectId,
        &cv->pose.position,
        axisAmplitude,
        10.0f,
        60.0f,
        0.2f,
        0.5f,
        &targetOffset,
        emitterSizeBits);
    }
    craft_StartTerrainSkimSound_412441(cv);
  }

  if ( cv->craftType < 3u || cv->craftType > 4u )
  {
    floorAlt = -craft_PlayAreaMaxY_645E70;
    ceilingAlt = -craft_PlayAreaMinY_645E7C;
    cv->altitude = -cv->pose.position.y;
  }
  else
  {
    /* blendT holds the 1-frame look-ahead distance here, the 10-frame distance below,
     * and the blend factor from the clamps on. */
    blendT = cv->velMag * dt;
    worldX = (float)((double)cv->pose.axisX.x * blendT + cv->pose.position.x);
    worldY = (float)((double)cv->pose.axisX.y * blendT + cv->pose.position.y);
    worldZ = (float)((double)cv->pose.axisX.z * blendT + cv->pose.position.z);
    groundAltAhead = (float)-world_QueryHeightAndNormalSmooth_4C8FB1(
                                worldX,
                                worldZ,
                                &camera_QueryHeightAndNormalContext_7064A4,
                                (void *)&terrainHits[0]);
    floorAlt = -craft_PlayAreaMaxY_645E70;
    /* ceiling = min(groundAltAhead + groundFollowClearance, -MinY); the compare uses the
     * unrounded sum (fst then fcompp); 0x4116DB: unordered -> -MinY. */
    ceilingAltRaw = (double)cv->groundFollowClearance + groundAltAhead;
    ceilingAlt = (float)ceilingAltRaw;
    if ( !(-craft_PlayAreaMinY_645E7C >= ceilingAltRaw) )
      ceilingAlt = -craft_PlayAreaMinY_645E7C;
    cv->altitude = -cv->pose.position.y;
    blendT = (float)((double)cv->velMag * dt * 10.0f);
    worldX = (float)((double)cv->pose.axisX.x * blendT + cv->pose.position.x);
    worldY = (float)((double)cv->pose.axisX.y * blendT + cv->pose.position.y);
    worldZ = (float)((double)cv->pose.axisX.z * blendT + cv->pose.position.z);
    /* Second look-ahead only fills terrainHits[1]; the returned height is discarded. */
    world_QueryHeightAndNormalSmooth_4C8FB1(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, (void *)&terrainHits[1]);
  }
  (void)worldY;

  if ( (double)ceilingAlt - 2.5f > cv->altitude ) /* <= or unordered -> ceiling clamp (else) */
  {
    if ( cv->craftType == 4 || cv->craftType == 3 )
    {
      aheadClearance = -groundAltAhead - cv->pose.position.y;
      if ( cv->craftType == 4 )
      {
        startFollowClearance = 0.5f;
        fullFollowClearance = 0.25f;
      }
      else
      {
        startFollowClearance = 0.7f;
        fullFollowClearance = 0.35f;
      }
      if ( !(aheadClearance > startFollowClearance) )        /* 0x411A19: <= or unordered */
      {
        if ( !(aheadClearance > fullFollowClearance) )       /* 0x411A30: <= or unordered */
          blendT = 1.0f;
        else
          blendT = (float)(((double)startFollowClearance - aheadClearance)
                         / ((double)startFollowClearance - fullFollowClearance));
        if ( cv->surfaceNormalsSeeded )
        {
          /* terrainHits[] pairs with surfaceNormalCurrent / surfaceNormalAhead. */
          for ( i = 0; i < 2; ++i )
          {
            surfaceNormal = i == 0 ? &cv->surfaceNormalCurrent : &cv->surfaceNormalAhead;
            CRAFT_STEP_NORMAL_COMPONENT(surfaceNormal->x, terrainHits[i].normal.x, dt);
            CRAFT_STEP_NORMAL_COMPONENT(surfaceNormal->y, terrainHits[i].normal.y, dt);
            CRAFT_STEP_NORMAL_COMPONENT(surfaceNormal->z, terrainHits[i].normal.z, dt);
            math_Vec3Normalize_568A80(surfaceNormal);
          }
        }
        else
        {
          /* First contact: copy both sampled normals. */
          cv->surfaceNormalCurrent = terrainHits[0].normal;
          cv->surfaceNormalAhead = terrainHits[1].normal;
          cv->surfaceNormalsSeeded = 1;
        }
        /* Heading on the XZ plane: yaw * -0.0174532924f; sin/cos take the unrounded product. */
        dir.x = (float)sin((double)*outYaw * -0.0174532924f);
        dir.y = 0.0f;
        dir.z = (float)cos((double)*outYaw * -0.0174532924f);
        nowPitchSin = (float)math_Vec3Dot_568B00(&cv->surfaceNormalCurrent, &dir);
        surfacePitchDeg = (float)(-math_Asin_568020(nowPitchSin) * 57.295776f);
        aheadPitchSin = (float)math_Vec3Dot_568B00(&cv->surfaceNormalAhead, &dir);
        aheadPitchDeg = (float)(-math_Asin_568020(aheadPitchSin) * 57.295776f);
        /* Rotate dir by 90 deg in XZ -> lateral axis for the roll angle. */
        CRAFT_COPY_F32(swapTmp, dir.z);
        dir.z = -dir.x;
        CRAFT_COPY_F32(dir.x, swapTmp);
        nowRollSin = (float)math_Vec3Dot_568B00(&cv->surfaceNormalCurrent, &dir);
        surfaceRollDeg = (float)(-math_Asin_568020(nowRollSin) * 57.295776f);
        aheadRollSin = (float)math_Vec3Dot_568B00(&cv->surfaceNormalAhead, &dir);
        aheadRollDeg = (float)(-math_Asin_568020(aheadRollSin) * 57.295776f);
        /* 60/40 mix (current/ahead). */
        surfacePitchDeg = (float)((double)0.6f * surfacePitchDeg + (double)0.4f * aheadPitchDeg);
        surfaceRollDeg = (float)-((double)0.6f * surfaceRollDeg + (double)0.4f * aheadRollDeg);
        if ( cv->angAccumEuler.y > 0.0f )
          cv->angAccumEuler.y = 0.0f;
        /* 0x412027: axis < -0.2f or unordered resets the pitch blend. */
        if ( controller_DeviceSmoothedAxes_706920[0][0] >= -0.2f )
        {
          if ( !CRAFT_EQ_OR_UNORDERED(craft_TerrainPitchBlend_645A48, blendT) )  /* 0x412049 */
          {
            if ( !(craft_TerrainPitchBlend_645A48 >= blendT) )
            {
              pitchBlendUp = 1.25f * (double)dt + craft_TerrainPitchBlend_645A48;
              craft_TerrainPitchBlend_645A48 = (float)pitchBlendUp;
              if ( pitchBlendUp > blendT )        /* unrounded step against blendT */
                CRAFT_COPY_F32(craft_TerrainPitchBlend_645A48, blendT);
            }
            else
            {
              pitchBlendDown = craft_TerrainPitchBlend_645A48 - 1.25f * (double)dt;
              craft_TerrainPitchBlend_645A48 = (float)pitchBlendDown;
              if ( !(pitchBlendDown >= blendT) )  /* < or unordered */
                CRAFT_COPY_F32(craft_TerrainPitchBlend_645A48, blendT);
            }
          }
          *outPitchLevelFlag = 0;
          *outPitch = (float)(((double)1.0f - craft_TerrainPitchBlend_645A48) * *outPitch
                            + (double)surfacePitchDeg * craft_TerrainPitchBlend_645A48);
        }
        else
        {
          craft_TerrainPitchBlend_645A48 = 0.0f;
        }
        /* 0x412102: fabs(axis) <= (double)0.2f or unordered -> roll blend path. */
        if ( !(fabs(controller_DeviceSmoothedAxes_706920[0][1]) > (double)0.2f) )
        {
          if ( !CRAFT_EQ_OR_UNORDERED(craft_TerrainRollBlend_645C60, blendT) )   /* 0x412124 */
          {
            if ( !(craft_TerrainRollBlend_645C60 >= blendT) )
            {
              rollBlendUp = 1.0f * (double)dt + craft_TerrainRollBlend_645C60;
              craft_TerrainRollBlend_645C60 = (float)rollBlendUp;
              if ( rollBlendUp > blendT )
                CRAFT_COPY_F32(craft_TerrainRollBlend_645C60, blendT);
            }
            else
            {
              rollBlendDown = craft_TerrainRollBlend_645C60 - 1.0f * (double)dt;
              craft_TerrainRollBlend_645C60 = (float)rollBlendDown;
              if ( !(rollBlendDown >= blendT) )
                CRAFT_COPY_F32(craft_TerrainRollBlend_645C60, blendT);
            }
          }
          *outRollLevelFlag = 0;
          *outRoll = (float)(((double)1.0f - craft_TerrainRollBlend_645C60) * *outRoll
                           + (double)surfaceRollDeg * craft_TerrainRollBlend_645C60);
        }
        else
        {
          craft_TerrainRollBlend_645C60 = 0.0f;
        }
        /* The original compares the blendT bits with 0x3F800000 (1.0f). */
        if ( blendT == 1.0f )
          cv->pose.position.y = (float)(cv->pose.position.y
                                       - ((double)fullFollowClearance - aheadClearance) * 0.5f);
      }
    }
    /* Entered only more than 2.5 below floorAlt, so blendT < 0 here and the y push at
     * the end of this branch is practically unreachable. */
    else if ( (double)floorAlt - 2.5f > cv->altitude )
    {
      if ( cv->altitude >= floorAlt )
        blendT = 0.0f;
      else
        blendT = (float)(1.0f - ((double)floorAlt - cv->altitude) / 2.5f);
      if ( cv->pose.axisX.y > 0.0f && cv->velMag > 0.0f )
      {
        dir = cv->pose.axisX;
        cv->pose.axisX.y = cv->pose.axisX.y * blendT;
        math_Vec3Normalize_568A80(&cv->pose.axisX);
        math_Vec3Cross_568B20(&axis, &dir, &cv->pose.axisX);
        floorTiltCos = (float)math_Vec3Dot_568B00(&dir, &cv->pose.axisX);
        degrees = (float)(math_Acos_568110(floorTiltCos) * 57.295776f);
        math_QuatFromAxisAngle_568C50(&q, &axis, degrees);
        math_QuatRotateVector_568D90(&q, &dir, &cv->pose.axisX);
        dir = cv->pose.axisY;
        math_QuatRotateVector_568D90(&q, &dir, &cv->pose.axisY);
        *outPitch = *outPitch * blendT;
        if ( cv->angAccumEuler.y > 0.0f )
          cv->angAccumEuler.y = cv->angAccumEuler.y * blendT;
      }
      if ( CRAFT_EQ_OR_UNORDERED(blendT, 0.0f) )  /* 0x4123A5 */
        cv->pose.position.y = (float)(cv->pose.position.y - ((double)cv->altitude - floorAlt) * 0.5f);
    }
  }
  else
  {
    if ( cv->altitude >= ceilingAlt )
      blendT = 0.0f;
    else
      blendT = (float)(1.0f - ((double)cv->altitude - ((double)ceilingAlt - 2.5f)) / 2.5f);
    /* Climbing nose (axisX.y < 0, Y-down) and velMag > 0; 0x411818: unordered axisX.y enters. */
    if ( !(cv->pose.axisX.y >= 0.0f) && cv->velMag > 0.0f )
    {
      dir = cv->pose.axisX;
      cv->pose.axisX.y = cv->pose.axisX.y * blendT;
      math_Vec3Normalize_568A80(&cv->pose.axisX);
      math_Vec3Cross_568B20(&axis, &dir, &cv->pose.axisX);
      ceilTiltCos = (float)math_Vec3Dot_568B00(&dir, &cv->pose.axisX);
      degrees = (float)(math_Acos_568110(ceilTiltCos) * 57.295776f);
      math_QuatFromAxisAngle_568C50(&q, &axis, degrees);
      math_QuatRotateVector_568D90(&q, &dir, &cv->pose.axisX);
      dir = cv->pose.axisY;
      math_QuatRotateVector_568D90(&q, &dir, &cv->pose.axisY);
      *outPitch = *outPitch * blendT;
      if ( !(cv->angAccumEuler.y >= 0.0f) )       /* 0x411940: < 0 or unordered */
        cv->angAccumEuler.y = cv->angAccumEuler.y * blendT;
    }
    if ( CRAFT_EQ_OR_UNORDERED(blendT, 0.0f) )    /* 0x41196B */
      cv->pose.position.y = (float)(((double)cv->altitude - ceilingAlt) * 0.5f + cv->pose.position.y);
  }
  /* matrixSlot translation = position (bit copies). */
  CRAFT_COPY_F32(world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[9], cv->pose.position.x);
  CRAFT_COPY_F32(world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[10], cv->pose.position.y);
  CRAFT_COPY_F32(world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot.m[11], cv->pose.position.z);
}

void __cdecl craft_StartDeathSequence_41263F(struct craft_state *cv, char isTerrainImpact)
{
  struct message_object *selfMsg;
  float spawnRate;
  int rateRand;
  float chunkScale;
  int scaleRand;
  float lifetime;
  int lifeRand;
  float burstScale;
  int burstRand;
  int burstCount;
  int debrisCount;
  int i;
  int j;
  struct camera_state *activeCamera;
  math_vec3 camToCraft;
  math_vec3 outUnitDir;
  float camDist;
  math_vec3 outScaled;
  uint8_t ringColor[4];

  /* ringColor = RGBA {0x9C, 0x52, 0x10, 0xFF}. */
  ringColor[0] = 0x9C;
  ringColor[1] = 0x52;
  ringColor[2] = 0x10;
  ringColor[3] = 0xFF;
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x10) != 0
    || (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x20) != 0 )
  {
    return;
  }
  weapons2_TeardownSecondaryWeapons_42171B();
  speeder_OnOwnerDeath_41C71D();
  craft_EndPlayerSession_40E450(cv);
  cv->msgNodeId = message_AllocNode_46D35C(0);
  craft_ClampToGround_412B23(cv);
  l3d_VisibilityFlags_704D24 |= 0x100u;
  /* Clear 0x1|0x8, then set 0x10|0x80|0x100. */
  cv->stateFlags = (uint16_t)(cv->stateFlags & 0xFFF6u);
  cv->stateFlags = (uint16_t)(cv->stateFlags | 0x190u);
  cv->phaseTimer = 0.5f;
  cv->pose.velocity.y = 0.0f;
  selfMsg = message_GetById_46E422(cv->msgObjectId);
  ai_MarkMessageUntargetable_402644(selfMsg);
  cv->rollDecay = 0.0f;
  activeCamera = viewport_States_705000[cv->worldSlot].activeCamera;
  camToCraft.x = cv->pose.position.x - activeCamera->pos.x;
  camToCraft.y = cv->pose.position.y - activeCamera->pos.y;
  camToCraft.z = cv->pose.position.z - activeCamera->pos.z;
  camDist = (float)math_Vec3Length_568A50(&camToCraft);
  /* camDist < 0.75 or unordered -> orbit cam. */
  if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3
    && ((activeCamera->flagWord & 0x10) != 0 || activeCamera->subtype != 2 || camDist >= 0.75f) )
  {
    if ( activeCamera == &camera_TransitionScratch_7064C0[cv->worldSlot][1] )
      goto camera_done;
    if ( (activeCamera->flagWord & 0x10) != 0 && activeCamera->type == CAM_HANDOFF )
    {
      if ( activeCamera->transDst != &camera_TransitionScratch_7064C0[cv->worldSlot][1] )
        camera_SetupRandomOrbitCam_462EC7(cv);
      goto camera_done;
    }
  }
  camera_SetupRandomOrbitCam_462EC7(cv);
camera_done:
  cv->health = 0.0f;
  pcCifr_StopAllEffects_4DE423();
  pcCifr_PlayEffect_4DE1DD(0x12u, -1, -1, 1200, 0);
  craft_ClampToGround_412B23(cv);
  craft_StopCraftSound_40E4CE(cv);
  /* The original pushes an extra context argument the callee ignores; the result is compared == 1. */
  if ( isTerrainImpact == 1 && world_IsWaterAt_4CA7E6(cv->pose.position.x, cv->pose.position.z) == 1 )
  {
    sfxJens_SpawnWaterImpact_4830A1(&cv->pose.position, 0.2f, 2.0f, 2.0f, 4.0f, 1.0f);
  }
  else
  {
    /* Fireball set: impact streak, shock ring 0x8002 (fire sphere), shock ring 0x8001 (big, tinted). */
    sfxJens_SpawnImpactStreakDefault_485508(&cv->pose.position, (int16_t)cv->msgObjectId, 1.875f, 5.625f, 0.2f);
    sfxImpact_SpawnShockRingWithFf_47FE00(
      SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
      &cv->pose.position,
      0,
      0,
      0.1875f,
      1.875f,
      1.0f,
      0.6f);
    sfxImpact_SpawnShockRingWithFf_47FE00(
      SHOCK_RING_FLAG_PULSE | SHOCK_RING_BIG,
      &cv->pose.position,
      0,
      ringColor,
      0.1875f,
      1.875f,
      1.0f,
      0.4f);
    burstCount = rand() % 3 + 2;
    for ( i = 0; i < burstCount; ++i )
    {
      /* Burst size = fabs(((rand & 0x7F) - 64) / 21.333334f + 1). */
      burstRand = rand() & 0x7F;
      burstScale = (float)fabs(((double)burstRand - 64.0f) / 21.333334f + 1.0f);
      explosions_SpawnFireBurstSized_4C300B(&cv->pose.position, burstScale);
    }
  }
  debrisCount = rand() % 5 + 10;
  for ( j = 0; j < debrisCount; ++j )
  {
    /* Debris: r = (rand & 0x7F) - 64; lifetime fabs(r/320)+0.2, chunkScale fabs(r/128)+0.5,
     * spawnRate fabs(r/12.8f)+12; rand order lifetime, chunkScale, spawnRate. */
    sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, 2.0f, 60, 0, 0);
    sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 3.0f, 4.0f);
    lifeRand = rand() & 0x7F;
    lifetime = (float)(fabs(((double)lifeRand - 64.0f) / 320.0f) + (double)0.2f);
    scaleRand = rand() & 0x7F;
    chunkScale = (float)(fabs(((double)scaleRand - 64.0f) / 128.0f) + 0.5);
    rateRand = rand() & 0x7F;
    spawnRate = (float)(fabs(((double)rateRand - 64.0f) / 12.8f) + 12.0);
    sfxImpact_SpawnDebrisChunk_47F124(&cv->pose.position, &outUnitDir, spawnRate, chunkScale, lifetime);
  }
}

void __cdecl craft_EnterStuckState_412B6D(struct craft_state *cv)
{
  struct message_object *selfMsg;
  struct message_object *emitterMsg;
  uint16_t emitterId;

  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 8) != 0
    || (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x10) != 0
    || (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x20) != 0 )
  {
    return;
  }
  weapons2_TeardownSecondaryWeapons_42171B();
  speeder_OnOwnerDeath_41C71D();
  l3d_VisibilityFlags_704D24 |= 0x100u;
  /* Clear 0x1, then set 0x8 (tumbling tick). */
  cv->stateFlags = (uint16_t)(cv->stateFlags & 0xFFFEu);
  cv->stateFlags = (uint16_t)(cv->stateFlags | 8u);
  /* (rand & 0x3F) / 64 < 0.5 -> -60 deg/s, else +60. */
  if ( (double)(rand() & 0x3F) / 64.0f >= 0.5f )
    cv->rollDecay = 60.0f;
  else
    cv->rollDecay = -60.0f;
  cv->health = 0.0f;
  craft_SayStuckLine_4111D3();                    /* the original call also pushes cv */
  /* 6 s of tumbling before craft_StartDeathSequence_41263F. */
  cv->tumbleTimer = 6.0f;
  camera_SetupRandomScenicCam_46314F(cv);
  /* Fire/debris emitter on the craft; its message object joins the cv->msgNodeId group. */
  emitterId = sfxImpact_SpawnDebrisFireEmitter_47EFC0(cv->msgObjectId, &cv->pose, 1.0f, 20.0f, 3.0f);
  if ( emitterId != 0xFFFF )
  {
    emitterMsg = message_GetById_46E422(emitterId);
    message_AddToGroupSorted_46D459(cv->msgNodeId, emitterMsg);
  }
  selfMsg = message_GetById_46E422(cv->msgObjectId);
  ai_MarkMessageUntargetable_402644(selfMsg);
  pcCifr_StopAllEffects_4DE423();
  pcCifr_PlayEffect_4DE1DD(0x11u, -1, -1, -1, 0);
  craft_StopCraftSound_40E4CE(cv);
}

void __cdecl craft_LayWreckFlatOnLand_412D2D(struct craft_state *cv)
{
  /* The original pushes an extra context argument the callee ignores; == 1 (water) -> nothing. */
  if ( world_IsWaterAt_4CA7E6(cv->pose.position.x, cv->pose.position.z) == 1 )
    return;
  cv->pose.axisX.y = 0.0f;
  math_Vec3Normalize_568A80(&cv->pose.axisX);
  cv->pose.axisY.x = 0.0f;
  cv->pose.axisY.y = 1.0f;
  cv->pose.axisY.z = 0.0f;
  math_MatrixOrthonormalize_46F4C8(&cv->pose);
  math_BuildMatrix4x3FromPose_46F260(&world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot, &cv->pose, 1.0f);
  /* Ground decal 0.375 x 0.46875, textureClass 0xC. */
  shadows_SpawnStaticDecal_488456(&cv->pose, 0.375f, 0.46875f, 0xCu);
}

void __cdecl craft_TickTumblingPhysics_412DE0(struct craft_state *cv, float dt)
{
  char hitKind;
  math_vec3 decomposedPos;
  uint8_t outIsTerrainHit;
  math_quat q;
  math_matrix4x3 *matrix;

  matrix = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
  /* axisX.y >= 0 -> +0.25*dt; < 0 or unordered -> +0.5*dt. */
  if ( cv->pose.axisX.y >= 0.0f )
    cv->pose.axisX.y = (float)(0.25f * (double)dt + cv->pose.axisX.y);
  else
    cv->pose.axisX.y = (float)(0.5f * (double)dt + cv->pose.axisX.y);
  if ( cv->pose.axisX.y > 0.5f )
    cv->pose.axisX.y = 0.5f;
  math_Vec3Normalize_477A20(&cv->pose.axisX);
  /* Spin axisY about axisX by rollDecay*dt degrees. */
  math_QuatFromAxisAngle_568C50(&q, &cv->pose.axisX, cv->rollDecay * dt);
  math_QuatRotateVector_568D90(&q, &cv->pose.axisY, &cv->pose.axisY);
  math_Vec3Normalize_477A20(&cv->pose.axisY);
  math_MatrixOrthonormalize_46F4C8(&cv->pose);
  math_BuildMatrix4x3FromPose_46F260(matrix, &cv->pose, 1.0f);
  cv->pose.velocity.x = cv->velMag * cv->pose.axisX.x;
  cv->pose.velocity.y = cv->velMag * cv->pose.axisX.y;
  cv->pose.velocity.z = cv->velMag * cv->pose.axisX.z;
  cv->velMag = cv->velMag * 1.01f;
  math_Vec3ScaledAdd_477A9B(&cv->pose.position, &cv->pose.position, dt, &cv->pose.velocity);
  CRAFT_COPY_F32(matrix->m[9], cv->pose.position.x);
  CRAFT_COPY_F32(matrix->m[10], cv->pose.position.y);
  CRAFT_COPY_F32(matrix->m[11], cv->pose.position.z);
  math_DecomposeTransform_477ADC(matrix, &decomposedPos, &cv->angDeltaEuler);
  math_BuildPoseFromMatrix4x3_46F44C(&cv->pose, matrix);
  if ( cv->tumbleTimer > 0.0f )
  {
    cv->tumbleTimer = cv->tumbleTimer - dt;
    if ( !(cv->tumbleTimer >= 0.0f) )             /* 0x412FDA: < 0 or unordered */
    {
      cv->tumbleTimer = 0.0f;
      craft_StartDeathSequence_41263F(cv, 0);
    }
  }
  craft_ApplyImpulseAndShake_411244(cv, dt);
  hitKind = craft_TickCollisionRaycast_415750(
              cv,
              dt,
              &cv->angDeltaEuler.x,
              &cv->angDeltaEuler.y,
              &cv->angDeltaEuler.z,
              &outIsTerrainHit);
  if ( hitKind == 1 )
  {
    if ( outIsTerrainHit )
    {
      craft_PlayImpactSfx_410EE7(cv, 0);
      craft_LayWreckFlatOnLand_412D2D(cv);
    }
    else
    {
      craft_PlayImpactSfx_410EE7(cv, 1);
    }
    craft_StartDeathSequence_41263F(cv, (char)outIsTerrainHit);
  }
  else if ( hitKind == 2 )
  {
    if ( outIsTerrainHit )
    {
      craft_PlayImpactSfx_410EE7(cv, 0);
      craft_LayWreckFlatOnLand_412D2D(cv);
    }
    else
    {
      craft_PlayImpactSfx_410EE7(cv, 1);
    }
    craft_StartDeathSequence_41263F(cv, (char)outIsTerrainHit);
    math_MatrixOrthonormalize_46F4C8(&cv->pose);
  }
  /* No hit: |spin| grows 2 per frame up to 180; 0x413107: <= 0 or unordered -> negative branch. */
  else if ( !(cv->rollDecay > 0.0f) )
  {
    cv->rollDecay = cv->rollDecay - 2.0f;
    if ( !(cv->rollDecay >= -180.0f) )            /* 0x413172: < -180 or unordered */
      cv->rollDecay = -180.0f;
  }
  else
  {
    cv->rollDecay = cv->rollDecay + 2.0f;
    if ( cv->rollDecay > 180.0f )
      cv->rollDecay = 180.0f;
  }
  math_MatrixOrthonormalize_46F4C8(&cv->pose);
  math_BuildMatrix4x3FromPose_46F260(matrix, &cv->pose, 1.0f);
  craft_SyncMatrixToHobInstance_412571(cv);
}

void __cdecl craft_TickPostCrashSettle_4131B8(struct craft_state *cv, float dt)
{
  math_matrix4x3 *matrix;
  math_quat q;
  struct camera_state *activeCamera;

  matrix = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
  cv->phaseTimer = cv->phaseTimer - dt;
  if ( !(cv->phaseTimer > 0.0f) )
  {
    /* Set 0x100, then enter the final explosion. */
    cv->stateFlags = (uint16_t)(cv->stateFlags | 0x100u);
    craft_EnterFinalExplosion_4134BC(cv);
    return;
  }
  /* original behaviour: only a positive x or z velocity drifts the wreck. */
  if ( cv->pose.velocity.x > 0.0f || cv->pose.velocity.z > 0.0f )
  {
    cv->pose.position.x = (float)((double)cv->pose.velocity.x * dt + cv->pose.position.x);
    cv->pose.position.z = (float)((double)cv->pose.velocity.z * dt + cv->pose.position.z);
    math_Vec3Scale_477A6B(&cv->pose.velocity, 0.75f, &cv->pose.velocity);
    if ( !(math_Vec3Length_568A50(&cv->pose.velocity) >= 0.025f) )   /* 0x4132AE: < or unordered -> stop */
    {
      cv->pose.velocity.x = 0.0f;
      cv->pose.velocity.y = 0.0f;
      cv->pose.velocity.z = 0.0f;
      cv->velMag = 0.0f;
    }
  }
  craft_ClampToGround_412B23(cv);
  math_Vec3Normalize_477A20(&cv->pose.axisX);
  /* 0-degree quaternion: the rotate below leaves axisY unchanged. */
  math_QuatFromAxisAngle_568C50(&q, &cv->pose.axisX, 0.0f);
  math_QuatRotateVector_568D90(&q, &cv->pose.axisY, &cv->pose.axisY);
  math_Vec3Normalize_477A20(&cv->pose.axisY);
  math_MatrixOrthonormalize_46F4C8(&cv->pose);
  math_BuildMatrix4x3FromPose_46F260(matrix, &cv->pose, 1.0f);
  craft_SyncMatrixToHobInstance_412571(cv);
  if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype == 4 )
  {
    activeCamera = viewport_States_705000[cv->worldSlot].activeCamera;
    /* orbitYawRate < 0 or unordered -> += 0.5 clamped at 0, else -= 0.5 clamped at 0. */
    if ( activeCamera->orbitYawRate >= 0.0f )
    {
      activeCamera->orbitYawRate = activeCamera->orbitYawRate - 0.5f;
      if ( !(activeCamera->orbitYawRate >= 0.0f) )   /* 0x413497: < 0 or unordered */
        activeCamera->orbitYawRate = 0.0f;
    }
    else
    {
      activeCamera->orbitYawRate = activeCamera->orbitYawRate + 0.5f;
      if ( activeCamera->orbitYawRate > 0.0f )
        activeCamera->orbitYawRate = 0.0f;
    }
  }
}

void __cdecl craft_EnterFinalExplosion_4134BC(struct craft_state *cv)
{
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & CRAFT_STATE_FLAG_FINAL_EXPLOSION) != 0 )
    return;
  /* Clear 0x1|0x8|0x10, then set 0x20. */
  cv->stateFlags = (uint16_t)(cv->stateFlags & 0xFFE6u);
  cv->stateFlags = (uint16_t)(cv->stateFlags | CRAFT_STATE_FLAG_FINAL_EXPLOSION);
  cv->phaseTimer = 20.0f;
  cv->health = 0.0f;
  math_MatrixOrthonormalize_46F4C8(&cv->pose);
  craft_ClampToGround_412B23(cv);
  if ( !mission_PauseFlag_704D28 )
  {
    gameLoop_DeadPlayerSlot_704D34 = (uint8_t)cv->worldSlot;
    mission_ModeFlags_704D38 |= 2u;
  }
}
