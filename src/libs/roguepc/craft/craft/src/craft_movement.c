/**
 * @file craft_movement.c
 * @brief Per-frame flight integrator + orientation helpers for a player craft.
 *
 * Functions: craft_IntegrateFrame_40ECCE (master physics/state-machine tick),
 * craft_AutoYawTowardWorldCenter_410F71, craft_ApplyImpulseAndShake_411244,
 * craft_SyncMatrixToHobInstance_412571.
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

/* Bit-exact copy of matrix column c (elements c, c+3, c+6) into a math_vec3. */
#define CRAFT_LOAD_COLUMN(v, mat, c)                 \
  do {                                               \
    CRAFT_COPY_F32((v).x, (mat)->m[(c)]);            \
    CRAFT_COPY_F32((v).y, (mat)->m[(c) + 3]);        \
    CRAFT_COPY_F32((v).z, (mat)->m[(c) + 6]);        \
  } while (0)

/* x87 `fcomp; test ah,40h`: true when a == b or the compare is unordered. */
#define CRAFT_EQ_OR_UNORDERED(a, b) (!((a) < (b) || (a) > (b)))

void __cdecl craft_IntegrateFrame_40ECCE(struct craft_state *cv, float dt)
{
  double sideUpDot;
  uint16_t craftType;
  double absYawStepD;
  double stickXAssistGain;
  double turnPitchAssistSaved;
  double absRollAccum;
  double fwdHorizLenSq;
  double maxRecoveryStep;
  double bankLimitDegA;
  double bankLimitDegB;
  int32_t impactGainPct;
  float cosPitchArg;
  float sinPitchArg;
  float cosRecoveryArg;
  float wrappedBankF;
  float crashDamage;
  char collisionResult;
  float pitchDeadzoneSigned;
  float yawDeadzoneSigned;
  math_vec3 sideAxisFlat;
  math_vec3 rotSrc;
  math_vec3 sideAxis;
  float maxRecoveryDeg;
  float recoveryStepDeg;
  math_quat recoveryQuat;
  math_vec3 recoveryAxis;
  float recoveryAngleDeg;
  math_vec3 pitchAxis;
  float pitchAxisBlend;
  math_matrix4x3 prevMatrix;
  float rollRate;
  uint8_t sideAxisUp;
  float bankSinArg;
  float outYaw;
  float pitchInput;
  float bankDeg;
  math_vec3 levelUpAxis;
  math_vec3 newForward;
  math_pose *pose;
  float turnPitchAssist;
  float stickY;
  uint8_t rollAutoLevel;
  math_matrix4x3 rotMatrix;
  float pitchRate;
  float outRoll;
  float bankStep;
  math_vec3 fwdAxis;
  math_vec3 workVec;
  math_vec3 refVec;
  float outPitch;
  uint8_t outIsTerrainHit;
  float absPitchDeg;
  float stickX;
  float rollLevelStep;
  float pitchDeg;
  float targetBankDeg;
  math_vec3 levelSideAxis;
  math_vec3 sideColumn;
  float stickXScaled;
  math_matrix4x3 *m;
  math_quat q;
  float yawRate;

  rollAutoLevel = 0;
  sideAxisUp = 0;
  pose = &cv->pose;
  turnPitchAssist = 0.0f;
  targetBankDeg = 0.0f;
  bankStep = 0.0f;
  if ( mission_PauseFlag_704D28 == 7 )
    return;

  /* Phase 1 -- spawn timer: count postSpawnTimer down while it is in (0,1), clamp at 0. */
  if ( cv->postSpawnTimer > 0.0f && cv->postSpawnTimer < 1.0f )
  {
    cv->postSpawnTimer = cv->postSpawnTimer - dt;
    if ( !(cv->postSpawnTimer >= 0.0f) )          /* 0x40ED63: < 0 or unordered */
      cv->postSpawnTimer = 0.0f;
  }

  /* Phase 2 -- stick input: stickX = axis[1], stickY = axis[0], each minus its signed deadzone. */
  if ( cv->stickXDeadzone >= fabs(controller_DeviceSmoothedAxes_706920[cv->worldSlot][1]) )
  {
    stickX = 0.0f;
  }
  else
  {
    if ( !(controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] > 0.0f) )   /* 0x40EDC1: <= 0 or unordered */
      yawDeadzoneSigned = -cv->stickXDeadzone;
    else
      yawDeadzoneSigned = cv->stickXDeadzone;
    stickX = controller_DeviceSmoothedAxes_706920[cv->worldSlot][1] - yawDeadzoneSigned;
  }
  if ( cv->stickYDeadzone >= fabs(controller_DeviceSmoothedAxes_706920[cv->worldSlot][0]) )
  {
    stickY = 0.0f;
  }
  else
  {
    if ( !(controller_DeviceSmoothedAxes_706920[cv->worldSlot][0] > 0.0f) )   /* 0x40EE58: <= 0 or unordered */
      pitchDeadzoneSigned = -cv->stickYDeadzone;
    else
      pitchDeadzoneSigned = cv->stickXDeadzone;  /* original behaviour: the positive side uses stickXDeadzone (+0x128) */
    stickY = controller_DeviceSmoothedAxes_706920[cv->worldSlot][0] - pitchDeadzoneSigned;
  }
  /* Camera subtypes 2/3 scale both axes by 0.85. */
  if ( viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3
    || viewport_States_705000[cv->worldSlot].activeCamera->subtype == 2 )
  {
    stickX = stickX * 0.85000002f;
    stickY = stickY * 0.85000002f;
  }
  /* Signed square (x*|x|) unless option bit 0x80 or a speeder (types 3/4). */
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x80) == 0 && (cv->craftType < 3u || cv->craftType > 4u) )
  {
    stickX = (float)(fabs(stickX) * stickX);
    stickY = (float)(fabs(stickY) * stickY);
  }

  /* m = this craft's world-slot render matrix; columns: 0 side, 1 up, 2 forward, row 3 position. */
  m = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
  craft_TickSpeechCooldown_40E706(cv, dt);
  if ( camera_PausedExceptBlend_704FED && (viewport_States_705000[cv->worldSlot].activeCamera->flagWord & 0x80) != 0 )
    return;

  /* Phase 3 -- state dispatch: 0x8 tumbling, 0x10 post-crash settle, 0x20 final explosion, else normal flight. */
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 8) != 0 )
  {
    craft_TickTumblingPhysics_412DE0(cv, dt);
    return;
  }
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x10) != 0 )
  {
    craft_TickPostCrashSettle_4131B8(cv, dt);
    return;
  }
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x20) != 0 )
  {
    craft_Nop_TickFinalExplosion_41356E(cv, dt);
    return;
  }
  /* 0x40 spawn/training grace: ticks phaseTimer, flight still runs this frame. */
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x40) != 0 )
    craft_TickTrainingGrace_4135C5(cv, dt);
  craft_TickHealthRegen_40EBE8(cv, dt);

  /* Phase 4 -- snapshot heading/pitch/roll (angDeltaEuler) for the terrain and collision passes. */
  CRAFT_COPY_F32(outYaw, cv->angDeltaEuler.x);
  CRAFT_COPY_F32(outPitch, cv->angDeltaEuler.y);
  CRAFT_COPY_F32(outRoll, cv->angDeltaEuler.z);
  yawRate = 0.0f;
  rollRate = 0.0f;
  pitchRate = 0.0f;
  stickXScaled = 0.0f;
  CRAFT_LOAD_COLUMN(workVec, m, 0);
  refVec.x = 0.0f;
  refVec.y = -1.0f;
  refVec.z = 0.0f;
  sideUpDot = math_Vec3Dot_568B00(&workVec, &refVec);
  bankSinArg = (float)sideUpDot;
  if ( sideUpDot > 0.0f )                         /* unrounded dot; side column points world-up (-Y) */
    sideAxisUp = 1;

  /* Phase 5 -- rates: stickX -> roll (rollRate, gain +0x110) and yaw (yawRate, gain +0x118);
   * stickY -> pitch (gain +0x114). */
  stickXScaled = stickX * cv->stickInputScale;
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) != 0 )
  {
    if ( controller_IsEventActive_46833E(cv->worldSlot, 16)
      && ((loadsave_Flags_70423C[cv->worldSlot] & 1) != 0 || camera_PausedExceptBlend_704FED) )
    {
      /* Event 16 with option bit 1 or a paused camera: positive roll gain, x1.2 for types 0 and 5. */
      rollRate = (float)((double)stickXScaled * cv->rollInputGain * cv->steerRateScale);
      craftType = cv->craftType;
      if ( !craftType || craftType == CRAFT_FALCON )
        rollRate = rollRate * 1.2f;
    }
    else
    {
      rollRate = (float)((double)rollRate - (double)-stickXScaled * cv->rollInputGain * cv->steerRateScale);
    }
  }
  else
  {
    rollRate = (float)((double)rollRate - (double)-stickXScaled * cv->rollInputGain * cv->steerRateScale);
  }
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) == 0
    || !controller_IsEventActive_46833E(cv->worldSlot, 16)
    || ((loadsave_Flags_70423C[cv->worldSlot] & 1) == 0 && !camera_PausedExceptBlend_704FED) )
  {
    stickXScaled = stickX * cv->stickInputScale;
    yawRate = (float)((double)yawRate - (double)stickXScaled * cv->yawInputGain * cv->stickInputScale);
    switch ( cv->craftType )
    {
      case 0u:
      case 1u:
      case 2u:
      case 5u:
      case 6u:
      case 7u:
      case 8u:
        levelUpAxis.x = 0.0f;
        levelUpAxis.y = 1.0f;
        levelUpAxis.z = 0.0f;
        CRAFT_LOAD_COLUMN(fwdAxis, m, 2);
        math_Vec3Cross_568B20(&levelSideAxis, &levelUpAxis, &fwdAxis);
        math_Vec3Normalize_568A80(&levelSideAxis);
        math_Vec3Cross_568B20(&levelUpAxis, &fwdAxis, &levelSideAxis);
        math_Vec3Normalize_568A80(&levelUpAxis);
        CRAFT_LOAD_COLUMN(sideColumn, m, 0);
        bankSinArg = (float)math_Vec3Dot_568B00(&sideColumn, &levelUpAxis);
        /* bankDeg = bank angle: side column against the level up axis, in degrees. */
        bankDeg = (float)(-math_Asin_568020(bankSinArg) * 180.0f / 3.1415927f);
        if ( (loadsave_Flags_70423C[cv->worldSlot] & 1) != 0
          && !(cv->bankLimitDeg > fabs(bankDeg)) )  /* 0x40F442: <= or unordered */
          yawRate = yawRate * 0.5f;
        /* turnPitchAssist = |bank|/bankLimitDeg * 2.5*|stickX| * |yawRate|*dt (fighters only). */
        absYawStepD = fabs(yawRate) * dt;
        turnPitchAssist = (float)absYawStepD;
        stickXAssistGain = fabs(stickX) * 2.5;
        turnPitchAssist = (float)(fabs(bankDeg) / cv->bankLimitDeg * stickXAssistGain * absYawStepD);
        break;
      default:
        break;
    }
    if ( !(yawRate >= 0.0f) )                     /* 0x40F4C6: < 0 or unordered */
    {
      if ( sideAxisUp )
      {
        yawRate = yawRate * 0.5f;
        rollRate = rollRate * 1.5f;
      }
    }
    else if ( !sideAxisUp )
    {
      yawRate = yawRate * 0.5f;
      rollRate = rollRate * 1.5f;
    }
  }
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 1) == 0
    && viewport_States_705000[cv->worldSlot].activeCamera->subtype != 3
    && viewport_States_705000[cv->worldSlot].activeCamera->subtype != 2 )
  {
    turnPitchAssist = 0.0f;
  }
  if ( (sideAxisUp && stickX > 0.0f)
    || (!sideAxisUp && !(stickX >= 0.0f)) )         /* 0x40F5C4: < 0 or unordered */
    turnPitchAssist = 0.0f;
  if ( controller_IsEventActive_46833E(cv->worldSlot, 16)
    && (loadsave_Flags_70423C[cv->worldSlot] & 1) == 0
    && cv->stickInputScale > 1.0f )
  {
    yawRate = yawRate * cv->stickInputScale;
  }
  /* Pitch rate from stickY; option bit 8 inverts it. */
  pitchInput = (float)(((double)cv->pitchInputGain * cv->stickInputScale) * -((double)stickY * cv->stickInputScale));
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 8) != 0 )
    pitchInput = -pitchInput;
  pitchRate = pitchRate + pitchInput;

  /* Impulse velocities: +0x13C is added to roll (z), +0x14C to pitch (y); each decays toward 0. */
  cv->angDeltaEuler.z = cv->angDeltaEuler.z + cv->rollVel;
  if ( !(cv->rollVel > 0.0f) )                    /* 0x40F6AF: <= 0 or unordered */
  {
    cv->rollVel = cv->rollVel + cv->rollDecay;
    if ( cv->rollVel > 0.0f )
      cv->rollVel = 0.0f;
  }
  else
  {
    cv->rollVel = cv->rollVel - cv->rollDecay;
    if ( !(cv->rollVel >= 0.0f) )                 /* 0x40F6E0: < 0 or unordered */
      cv->rollVel = 0.0f;
  }
  cv->angDeltaEuler.y = cv->angDeltaEuler.y + cv->pitchVel;
  if ( !(cv->pitchVel > 0.0f) )                   /* 0x40F75E: <= 0 or unordered */
  {
    cv->pitchVel = cv->pitchVel + cv->pitchDecay;
    if ( cv->pitchVel > 0.0f )
      cv->pitchVel = 0.0f;
  }
  else
  {
    cv->pitchVel = cv->pitchVel - cv->pitchDecay;
    if ( !(cv->pitchVel >= 0.0f) )                /* 0x40F78F: < 0 or unordered */
      cv->pitchVel = 0.0f;
  }

  /* Phase 6 -- angular integration: rates -> angAccumEuler (kept while out-of-bounds bit 2 is set), times dt. */
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 2) == 0 )
  {
    CRAFT_COPY_F32(cv->angAccumEuler.x, yawRate);
    CRAFT_COPY_F32(cv->angAccumEuler.y, pitchRate);
    CRAFT_COPY_F32(cv->angAccumEuler.z, rollRate);
  }
  cv->angAccumEuler.x = cv->angAccumEuler.x * dt;
  cv->angAccumEuler.y = cv->angAccumEuler.y * dt;
  cv->angAccumEuler.z = cv->angAccumEuler.z * dt;

  /* Phase 7 -- auto-level arbitration: absPitchDeg = |pitch| in degrees (90 - asin(cos pitch)). */
  CRAFT_LOAD_COLUMN(workVec, m, 2);
  workVec.y = 0.0f;
  math_Vec3Normalize_477A20(&workVec);
  CRAFT_LOAD_COLUMN(refVec, m, 2);
  cosPitchArg = (float)math_Vec3Dot_568B00(&workVec, &refVec);
  absPitchDeg = (float)(90.0f - math_Asin_568020(cosPitchArg) * 57.29578f);
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 2) != 0 )
  {
    /* 0x40F8FB / 0x40F90F: a stick axis counts as centred when == 0 or unordered. */
    if ( !CRAFT_EQ_OR_UNORDERED(stickY, 0.0f)
      || !CRAFT_EQ_OR_UNORDERED(stickX, 0.0f)
      || (controller_IsEventActive_46833E(cv->worldSlot, 16)
       && ((loadsave_Flags_70423C[cv->worldSlot] & 1) != 0 || camera_PausedExceptBlend_704FED)) )
    {
      craft_PitchAutoLevelFlag_645F70 = 0;
    }
    else
    {
      /* Pitch auto-level enable: > 60 deg with no input (nose-up only on Taloraan). */
      if ( fabs(absPitchDeg) > 60.0 )
      {
        if ( m->m[5] >= 0.0f )
        {
          if ( game_LevelState_704220.currentLevel == GAME_LV_TALORAAN )
            craft_PitchAutoLevelFlag_645F70 = 1;
        }
        else
        {
          craft_PitchAutoLevelFlag_645F70 = 1;
        }
      }
      if ( !(fabs(absPitchDeg) >= 0.5) )          /* 0x40F9BE: < 0.5 or unordered */
        craft_PitchAutoLevelFlag_645F70 = 0;
    }
  }
  else
  {
    craft_PitchAutoLevelFlag_645F70 = 0;
  }
  /* rollAutoLevel = roll auto-level enable (no stick input; option bit 4 or non-fighter rules).
   * 0x40FA05..0x40FAB7: stick == 0 also holds for an unordered compare. */
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 4) != 0
    && CRAFT_EQ_OR_UNORDERED(stickY, 0.0f)
    && CRAFT_EQ_OR_UNORDERED(stickX, 0.0f) )
    rollAutoLevel = (loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) == 0
                 || !controller_IsEventActive_46833E(cv->worldSlot, 16)
                 || ((loadsave_Flags_70423C[cv->worldSlot] & 1) == 0 && !camera_PausedExceptBlend_704FED);
  if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) == 0 )
    rollAutoLevel = CRAFT_EQ_OR_UNORDERED(stickY, 0.0f) && CRAFT_EQ_OR_UNORDERED(stickX, 0.0f);
  /* Pitch limits: >= 75 deg no roll auto-level, >= 60 deg no yaw, >= 45 deg fade the turn pitch assist. */
  if ( fabs(absPitchDeg) >= 75.0 )
    rollAutoLevel = 0;
  if ( fabs(absPitchDeg) >= 60.0 )
    cv->angAccumEuler.x = 0.0f;
  if ( fabs(absPitchDeg) >= 45.0 )
  {
    turnPitchAssistSaved = turnPitchAssist;
    turnPitchAssist = (float)((1.0 - (fabs(absPitchDeg) - 45.0) / 45.0) * turnPitchAssistSaved);
  }
  cv->angAccumEuler.y = cv->angAccumEuler.y - turnPitchAssist;

  /* Phase 8 -- out-of-bounds auto-turn, then terrain physics (may clear both auto-level flags). */
  craft_AutoYawTowardWorldCenter_410F71(cv, dt);
  craft_TickTerrainPhysics_4113B5(cv, dt, &outPitch, &outYaw, &outRoll, &craft_PitchAutoLevelFlag_645F70, &rollAutoLevel);
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 2) != 0 )
  {
    /* Out-of-bounds (bit 2): force pitch and roll auto-level. */
    craft_PitchAutoLevelFlag_645F70 = 1;
    rollAutoLevel = 1;
  }
  else if ( controller_IsEventActive_46833E(cv->worldSlot, 3) )
  {
    /* Event 3 cancels all angular accumulation. */
    cv->angAccumEuler.x = 0.0f;
    cv->angAccumEuler.y = 0.0f;
    cv->angAccumEuler.z = 0.0f;
  }
  cv->angAccumEuler.y = cv->angAccumEuler.y + cv->pitchVel;
  cv->angAccumEuler.z = cv->angAccumEuler.z + cv->rollVel;
  levelUpAxis.x = 0.0f;
  levelUpAxis.y = 1.0f;
  levelUpAxis.z = 0.0f;
  CRAFT_LOAD_COLUMN(fwdAxis, m, 2);
  math_Vec3Cross_568B20(&levelSideAxis, &levelUpAxis, &fwdAxis);
  math_Vec3Normalize_568A80(&levelSideAxis);
  math_Vec3Cross_568B20(&levelUpAxis, &fwdAxis, &levelSideAxis);
  math_Vec3Normalize_568A80(&levelUpAxis);
  CRAFT_LOAD_COLUMN(sideColumn, m, 0);
  bankSinArg = (float)math_Vec3Dot_568B00(&sideColumn, &levelUpAxis);
  bankDeg = (float)(-math_Asin_568020(bankSinArg) * 180.0f / 3.1415927f);
  craft_ApplyImpulseAndShake_411244(cv, dt);

  /* Phase 9 -- collision raycast: 1 = impact, 2 = fatal crash; damage handling is skipped for
   * option bit 0x1000000 or states 0x78. workVec = previous forward, for the impact strength. */
  workVec = cv->pose.axisX;
  collisionResult = craft_TickCollisionRaycast_415750(cv, dt, &outPitch, &outYaw, &outRoll, &outIsTerrainHit);
  if ( collisionResult == 1 )
  {
    craft_PitchAutoLevelFlag_645F70 = 0;
    if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x1000000) == 0
      && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x78) == 0 )
    {
      /* 20 damage unless in post-spawn grace. */
      if ( craft_IsInPostSpawnGrace_413576(cv) )
        crashDamage = 0.0f;
      else
        crashDamage = 20.0f;
      cv->health = cv->health - crashDamage;
      if ( cv->health > 0.0f )
      {
        if ( outIsTerrainHit )
        {
          /* pitchDeg slot reused for dot(previous forward, new forward). */
          pitchDeg = (float)math_Vec3Dot_568B00(&workVec, &cv->pose.axisX);
          impactGainPct = (int32_t)(100.0f - 15.0f * (double)pitchDeg);
          pcCifr_PlayEffect_4DE1DD(0xDu, impactGainPct, -1, -1, 0);
          craft_PlayImpactSfx_410EE7(cv, 0);
        }
        else
        {
          craft_PlayImpactSfx_410EE7(cv, 1);
          pcCifr_PlayEffect_4DE1DD(0xEu, -1, -1, -1, 0);
        }
      }
      else
      {
        if ( outIsTerrainHit )
        {
          craft_EnterStuckState_412B6D(cv);
        }
        else
        {
          craft_StartDeathSequence_41263F(cv, 0);
          craft_SayStuckLine_4111D3();            /* the original call also pushes cv */
        }
        trails_StopSpawnedFx_41E749(0);
      }
    }
  }
  else if ( collisionResult == 2 )
  {
    craft_PitchAutoLevelFlag_645F70 = 0;
    craft_PlayFatalImpactSfx_410F46(cv);
    if ( (loadsave_Flags_70423C[cv->worldSlot] & 0x1000000) == 0
      && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x78) == 0 )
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
      craft_SayStuckLine_4111D3();
      trails_StopSpawnedFx_41E749(0);
      math_MatrixOrthonormalize_46F4C8(&cv->pose);
    }
  }

  /* Phase 10 -- auto-level: wrap bankDeg to +-180 when axisY.y < 0. */
  if ( !(cv->pose.axisY.y >= 0.0f) )             /* 0x40FFBD: < 0 or unordered */
  {
    if ( sideAxisUp )
      wrappedBankF = 180.0f - bankDeg;
    else
      wrappedBankF = -180.0f - bankDeg;
    CRAFT_COPY_F32(bankDeg, wrappedBankF);
  }
  /* Roll auto-level step = -bank * autoLevelRollRate(+0x134) * dt. */
  rollLevelStep = (float)((double)-bankDeg * cv->autoLevelRollRate * dt);
  if ( rollAutoLevel && fabs(bankDeg) > (double)0.1f )
    CRAFT_COPY_F32(cv->angAccumEuler.z, rollLevelStep);
  if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 2) != 0 )
    CRAFT_COPY_F32(cv->angAccumEuler.z, rollLevelStep);
  if ( craft_PitchAutoLevelFlag_645F70 )
  {
    /* Pitch auto-level step = +-absPitchDeg * autoLevelPitchRate(+0x130) * dt. */
    CRAFT_LOAD_COLUMN(workVec, m, 2);
    workVec.y = 0.0f;
    math_Vec3Normalize_477A20(&workVec);
    CRAFT_LOAD_COLUMN(refVec, m, 2);
    cosPitchArg = (float)math_Vec3Dot_568B00(&workVec, &refVec);
    absPitchDeg = (float)(90.0f - math_Asin_568020(cosPitchArg) * 57.29578f);
    if ( cv->pose.axisX.y >= 0.0f )
      cv->angAccumEuler.y = (float)((double)-absPitchDeg * cv->autoLevelPitchRate * dt);
    else
      cv->angAccumEuler.y = (float)((double)absPitchDeg * cv->autoLevelPitchRate * dt);
  }
  /* targetBankDeg = bank after this frame's roll step. */
  targetBankDeg = bankDeg + cv->angAccumEuler.z;
  /* Fighter bank steering: target bank = -stickX * bankLimitDeg * steerRateScale, roll
   * rate-limited by |target - bank| * dt. original behaviour: the source takes fabs of the
   * comparison result `axis[0] < 0.5`, so the test passes when axis[0] < 0.5 or unordered. */
  if ( (!controller_IsEventActive_46833E(cv->worldSlot, 16)
     || ((loadsave_Flags_70423C[cv->worldSlot] & 1) == 0 && !camera_PausedExceptBlend_704FED))
    && (loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) != 0
    && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 2) == 0
    && !controller_IsEventActive_46833E(cv->worldSlot, 3)
    && !(fabs(m->m[5]) >= (double)0.4f)            /* 0x410216: < 0.4 or unordered */
    && fabs((double)!(controller_DeviceSmoothedAxes_706920[cv->worldSlot][0] >= 0.5f)) != 0.0 )  /* 0x410239 */
  {
    targetBankDeg = (float)((double)-stickX * cv->bankLimitDeg * cv->steerRateScale);
    if ( !CRAFT_EQ_OR_UNORDERED(stickX, 0.0f) )   /* 0x41029E: unordered counts as 0 */
    {
      bankStep = (float)(fabs((double)targetBankDeg - bankDeg) * dt);
      absRollAccum = fabs(cv->angAccumEuler.z);
      if ( !(bankStep >= absRollAccum) )          /* 0x4102E6: < or unordered */
        CRAFT_COPY_F32(cv->angAccumEuler.z, bankStep);
      cv->angAccumEuler.z = (float)fabs(cv->angAccumEuler.z);
      /* original behaviour: both sign branches negate on bankDeg > targetBankDeg */
      if ( !(targetBankDeg > 0.0f) )
      {
        if ( bankDeg > targetBankDeg )
          cv->angAccumEuler.z = -cv->angAccumEuler.z;
      }
      else if ( bankDeg > targetBankDeg )
      {
        cv->angAccumEuler.z = -cv->angAccumEuler.z;
      }
    }
  }
  /* Bank limit reached in the stick direction: roll back toward bankLimitDeg. */
  if ( ((loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) == 0
     || ((world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 2) == 0
      && (!controller_IsEventActive_46833E(cv->worldSlot, 16)
       || ((loadsave_Flags_70423C[cv->worldSlot] & 1) == 0 && !camera_PausedExceptBlend_704FED))
      && !rollAutoLevel))
    && !(cv->bankLimitDeg > fabs(targetBankDeg))   /* 0x410422: <= or unordered */
    && ((sideAxisUp && !(stickX >= 0.0f))          /* 0x410442: < 0 or unordered */
     || (!sideAxisUp && stickX > 0.0f))
    && ((loadsave_Flags_70423C[cv->worldSlot] & 0x2000000) == 0
     || !(fabs(m->m[5]) >= (double)0.3f)) )        /* 0x4104A3: < 0.3 or unordered */
  {
    if ( sideAxisUp )
    {
      bankLimitDegA = cv->bankLimitDeg;
      cv->angAccumEuler.z = (float)((bankLimitDegA - fabs(bankDeg)) * dt);
    }
    else
    {
      bankLimitDegB = cv->bankLimitDeg;
      cv->angAccumEuler.z = (float)(-(bankLimitDegB - fabs(bankDeg)) * dt);
    }
  }
  /* Accumulators below 0.1 deg are zeroed (0x410545 / 0x410576 / 0x4105A7: also when unordered). */
  if ( !(fabs(cv->angAccumEuler.x) >= (double)0.1f) )
    cv->angAccumEuler.x = 0.0f;
  if ( !(fabs(cv->angAccumEuler.y) >= (double)0.1f) )
    cv->angAccumEuler.y = 0.0f;
  if ( !(fabs(cv->angAccumEuler.z) >= (double)0.1f) )
    cv->angAccumEuler.z = 0.0f;
  /* angDeltaEuler += accum. original behaviour: the fmod(.., 180) results are discarded. */
  cv->angDeltaEuler.x = outYaw + cv->angAccumEuler.x;
  (void)fmod(cv->angDeltaEuler.x, 180.0);
  cv->angDeltaEuler.y = outPitch + cv->angAccumEuler.y;
  (void)fmod(cv->angDeltaEuler.y, 180.0);
  cv->angDeltaEuler.z = outRoll + cv->angAccumEuler.z;
  (void)fmod(cv->angDeltaEuler.z, 180.0);
  /* pitchDeg = pitch in degrees; pitch accumulation is blocked beyond +-pitchLimitDeg. */
  CRAFT_LOAD_COLUMN(workVec, m, 2);
  refVec.x = 0.0f;
  refVec.y = -1.0f;
  refVec.z = 0.0f;
  sinPitchArg = (float)math_Vec3Dot_568B00(&workVec, &refVec);
  pitchDeg = (float)(math_Asin_568020(sinPitchArg) * 57.29578f);
  if ( pitchDeg > cv->pitchLimitDeg && !(cv->angAccumEuler.y >= 0.0f) )   /* 0x4106CC: < 0 or unordered */
  {
    cv->angAccumEuler.y = 0.0f;
    CRAFT_COPY_F32(cv->angDeltaEuler.y, outPitch);
  }
  if ( -cv->pitchLimitDeg > pitchDeg && cv->angAccumEuler.y > 0.0f )
  {
    cv->angAccumEuler.y = 0.0f;
    CRAFT_COPY_F32(cv->angDeltaEuler.y, outPitch);
  }

  /* Phase 11 -- rotation. */
  switch ( cv->craftType )
  {
    case 0u:
    case 1u:
    case 2u:
    case 5u:
    case 6u:
    case 7u:
    case 8u:
      if ( (loadsave_Flags_70423C[cv->worldSlot] & 1) != 0
        || viewport_States_705000[cv->worldSlot].activeCamera->subtype == 3
        || viewport_States_705000[cv->worldSlot].activeCamera->subtype == 2 )
      {
        goto plain_rotation;
      }
      /* Fighters: |horizontal forward|^2 picks the pitch axis: >= 0.25 side-perpendicular,
       * <= 0.15 side column, between: blend. */
      CRAFT_COPY_F32(pitchAxis.x, m->m[8]);
      pitchAxis.y = 0.0f;
      pitchAxis.z = -m->m[2];
      fwdHorizLenSq = (double)pitchAxis.x * pitchAxis.x + (double)pitchAxis.z * pitchAxis.z;
      pitchAxisBlend = (float)fwdHorizLenSq;
      if ( fwdHorizLenSq >= 0.25f )               /* 0x410838: unrounded sum; unordered -> blend side */
      {
        if ( !(m->m[4] >= 0.0f) )                 /* 0x410956: < 0 or unordered */
        {
          pitchAxis.x = -pitchAxis.x;
          pitchAxis.y = -pitchAxis.y;
          pitchAxis.z = -pitchAxis.z;
          if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 2) == 0
            && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x200) == 0 )
          {
            /* Enter inverted recovery (0x200); recovery pitch step +6 when axisX.y >= 0, else -6. */
            cv->stateFlags = (uint16_t)(cv->stateFlags | 0x200);
            if ( cv->pose.axisX.y >= 0.0f )
              cv->landingLoopPitchRate = 6.0f;
            else
              cv->landingLoopPitchRate = -6.0f;
          }
        }
      }
      else if ( !(pitchAxisBlend > 0.15000001f) ) /* 0x41084F: <= or unordered */
      {
        CRAFT_LOAD_COLUMN(pitchAxis, m, 0);
      }
      else
      {
        /* pitchAxisBlend: blend weight 0..1 between the two pitch axes. */
        pitchAxisBlend = (float)(((double)pitchAxisBlend - 0.15000001f) / 0.099999994f);
        if ( !(m->m[4] >= 0.0f) )                 /* 0x41087E: < 0 or unordered */
        {
          pitchAxis.x = -pitchAxis.x;
          pitchAxis.y = -pitchAxis.y;
          pitchAxis.z = -pitchAxis.z;
        }
        pitchAxis.x = (float)((double)pitchAxisBlend * pitchAxis.x + ((double)1.0f - pitchAxisBlend) * m->m[0]);
        pitchAxis.y = (float)((double)pitchAxisBlend * pitchAxis.y + ((double)1.0f - pitchAxisBlend) * m->m[3]);
        pitchAxis.z = (float)((double)pitchAxisBlend * pitchAxis.z + ((double)1.0f - pitchAxisBlend) * m->m[6]);
      }
      if ( (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x200) != 0 )
      {
        if ( !rollAutoLevel )
        {
          /* Rotate the pose toward upright about recoveryAxis by min(recoveryAngleDeg, 180*dt). */
          math_Vec3Cross_568B20(&sideAxis, &cv->pose.axisY, &cv->pose.axisX);
          CRAFT_COPY_F32(sideAxisFlat.x, sideAxis.x);
          sideAxisFlat.y = 0.0f;
          CRAFT_COPY_F32(sideAxisFlat.z, sideAxis.z);
          math_Vec3Normalize_568A80(&sideAxisFlat);
          cosRecoveryArg = (float)math_Vec3Dot_568B00(&sideAxis, &sideAxisFlat);
          recoveryAngleDeg = (float)(math_Acos_568110(cosRecoveryArg) * 57.295776f);
          math_Vec3Cross_568B20(&recoveryAxis, &sideAxis, &sideAxisFlat);
          maxRecoveryStep = 180.0f * (double)dt;
          maxRecoveryDeg = (float)maxRecoveryStep;
          if ( !(maxRecoveryStep > recoveryAngleDeg) )  /* 0x410AE5: unrounded 180*dt, <= or unordered */
            CRAFT_COPY_F32(recoveryStepDeg, maxRecoveryDeg);
          else
            CRAFT_COPY_F32(recoveryStepDeg, recoveryAngleDeg);
          math_QuatFromAxisAngle_568C50(&recoveryQuat, &recoveryAxis, recoveryStepDeg);
          rotSrc = cv->pose.axisX;
          math_QuatRotateVector_568D90(&recoveryQuat, &rotSrc, &cv->pose.axisX);
          rotSrc = cv->pose.axisY;
          math_QuatRotateVector_568D90(&recoveryQuat, &rotSrc, &cv->pose.axisY);
          rotSrc = cv->pose.velocity;
          math_QuatRotateVector_568D90(&recoveryQuat, &rotSrc, &cv->pose.velocity);
          math_BuildMatrix4x3FromPose_46F260(m, &cv->pose, 1.0f);
          cv->angAccumEuler.z = 0.0f;
        }
        /* Bit copy of the +-6 deg recovery pitch step; yaw is zeroed. */
        cv->angAccumEuler.x = 0.0f;
        CRAFT_COPY_F32(cv->angAccumEuler.y, cv->landingLoopPitchRate);
        if ( cv->pose.axisY.y > 0.0f )           /* recovery ends once axisY.y > 0 */
          cv->stateFlags = (uint16_t)(cv->stateFlags & ~0x200u);
      }
      /* Roll about forward, pitch about pitchAxis, yaw about axis index 1. */
      math_SetRotationMatrixZ_568900(&rotMatrix, -cv->angAccumEuler.z);
      qmemcpy(&prevMatrix, m, sizeof(prevMatrix));
      math_MultiplyMatrix4x3_5682E0(&prevMatrix, &rotMatrix, m);
      math_QuatFromAxisAngle_568C50(&q, &pitchAxis, -cv->angAccumEuler.y);
      math_RotateMatrixByQuat_5690D0(m, &q);
      math_QuatFromAxisIndex_568BB0(&q, 1u, -cv->angAccumEuler.x);
      math_RotateMatrixByQuat_5690D0(m, &q);
      break;
    case 3u:
    case 4u:
      /* Speeders (3/4): matrix from heading/pitch, roll added after the switch. */
      math_BuildPureRotation_477E97(m, cv->angDeltaEuler.x, cv->angDeltaEuler.y, 0.0f);
      break;
    default:
plain_rotation:
      /* Option bit 1 or camera subtype 2/3: plain heading/pitch/roll rotation. */
      math_BuildPureRotation_477E97(&rotMatrix, cv->angAccumEuler.x, cv->angAccumEuler.y, cv->angAccumEuler.z);
      math_MultiplyMatrix4x3_5682E0(m, &rotMatrix, m);
      break;
  }
  if ( cv->craftType >= 3u && cv->craftType <= 4u )
  {
    math_BuildPureRotation_477E97(&rotMatrix, 0.0f, 0.0f, cv->angDeltaEuler.z);
    math_MultiplyMatrix4x3_5682E0(m, &rotMatrix, m);
  }

  /* Phase 12 -- translate: velocity = velMag * forward, spline raycast, position += velocity*dt,
   * sync HOB matrix. */
  CRAFT_LOAD_COLUMN(newForward, m, 2);
  math_Vec3Normalize_477A20(&newForward);
  pose->velocity.x = cv->velMag * newForward.x;
  pose->velocity.y = cv->velMag * newForward.y;
  pose->velocity.z = cv->velMag * newForward.z;
  pose->axisX = newForward;
  l3d_RaycastSplineNodeList_4CC520(&pose->position.x, dt, cv->playerSplineIds);
  math_Vec3ScaledAdd_477A9B(&pose->position, &pose->position, dt, &pose->velocity);
  CRAFT_COPY_F32(pose->axisY.x, m->m[1]);
  CRAFT_COPY_F32(pose->axisY.y, m->m[4]);
  CRAFT_COPY_F32(pose->axisY.z, m->m[7]);
  craft_SyncMatrixToHobInstance_412571(cv);
}

void __cdecl craft_AutoYawTowardWorldCenter_410F71(struct craft_state *cv, float dt)
{
  float sinBankArg;
  float absBankDeg;
  math_pose *pose;
  float outsideDist;
  math_vec3 workVec;                              /* side column, then flat direction to the centre */
  math_vec3 refVec;                               /* world down, then flat forward */
  float fwdDot;
  float turnDeg;
  float turnCross;
  math_matrix4x3 *m;

  pose = &cv->pose;
  outsideDist = 0.0f;
  if ( !(cv->pose.position.x >= craft_PlayAreaMinX_645E74) )   /* 0x410F8C: < or unordered */
    outsideDist = craft_PlayAreaMinX_645E74 - pose->position.x;
  if ( pose->position.x > craft_PlayAreaMaxX_645A4C )
    outsideDist = pose->position.x - craft_PlayAreaMaxX_645A4C;
  if ( !(cv->pose.position.z >= craft_PlayAreaMinZ_645E78) )   /* 0x410FCD: < or unordered */
    outsideDist = craft_PlayAreaMinZ_645E78 - cv->pose.position.z;
  if ( cv->pose.position.z > craft_PlayAreaMaxZ_645A50 )
    outsideDist = cv->pose.position.z - craft_PlayAreaMaxZ_645A50;
  m = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
  CRAFT_LOAD_COLUMN(workVec, m, 0);
  refVec.x = 0.0f;
  refVec.y = -1.0f;
  refVec.z = 0.0f;
  sinBankArg = (float)math_Vec3Dot_568B00(&workVec, &refVec);
  absBankDeg = (float)fabs(math_Asin_568020(sinBankArg) * 57.29578f);
  if ( outsideDist > 0.0f )                       /* 0x411083: <= 0 or unordered clears bit 2 */
  {
    cv->stateFlags = (uint16_t)(cv->stateFlags | 2);
    workVec.x = gameLoop_WorldCenter_705460.x - pose->position.x;
    workVec.y = gameLoop_WorldCenter_705460.y - cv->pose.position.y;
    workVec.z = gameLoop_WorldCenter_705460.z - cv->pose.position.z;
    workVec.y = 0.0f;
    math_Vec3Normalize_477A20(&workVec);
    refVec = cv->pose.axisX;
    refVec.y = 0.0f;
    math_Vec3Normalize_477A20(&refVec);
    fwdDot = (float)math_Vec3Dot_568B00(&refVec, &workVec);
    turnCross = (float)((double)workVec.x * refVec.z - (double)workVec.z * refVec.x);
    if ( !(fwdDot >= 0.9961946f) && !(absBankDeg >= 10.0f) )   /* 0x411136 / 0x411146: < or unordered */
    {
      turnDeg = (float)(90.0f - math_Asin_568020(fwdDot) * 57.29578f);
      if ( turnCross >= 0.0f )
        cv->angAccumEuler.x = (float)-((double)turnDeg * dt);
      else
        cv->angAccumEuler.x = turnDeg * dt;
    }
  }
  else
  {
    cv->stateFlags = (uint16_t)(cv->stateFlags & ~2u);
  }
}

void __cdecl craft_ApplyImpulseAndShake_411244(struct craft_state *cv, float dt)
{
  float impulseLen;

  cv->pose.position.x = (float)((double)cv->impulseVec3.x * dt + cv->pose.position.x);
  cv->pose.position.y = (float)((double)cv->impulseVec3.y * dt + cv->pose.position.y);
  cv->pose.position.z = (float)((double)cv->impulseVec3.z * dt + cv->pose.position.z);
  /* 0x411299..0x4112C5: a component counts as zero when == 0 or unordered. */
  if ( CRAFT_EQ_OR_UNORDERED(cv->impulseVec3.x, 0.0f)
    && CRAFT_EQ_OR_UNORDERED(cv->impulseVec3.y, 0.0f)
    && CRAFT_EQ_OR_UNORDERED(cv->impulseVec3.z, 0.0f) )
  {
    if ( craft_HapticRampTimer_645F74 )
    {
      pcCifr_PlayEffect_4DE1DD(0xFu, craft_HapticRampTimer_645F74, -1, -1, 0);
      craft_HapticRampTimer_645F74 -= 10;
      if ( !craft_HapticRampTimer_645F74 )
        pcCifr_StopEffectById_4DE3AE(0xFu);
    }
  }
  else
  {
    impulseLen = (float)math_Vec3Length_568A50(&cv->impulseVec3);
    craft_HapticRampTimer_645F74 = 40;
    if ( impulseLen >= 0.4 )                      /* < 0.4 or unordered -> gain 100 */
    {
      if ( impulseLen >= 0.8 )
        pcCifr_PlayEffect_4DE1DD(0xFu, 60, -1, -1, 0);
      else
        pcCifr_PlayEffect_4DE1DD(0xFu, 80, -1, -1, 0);
    }
    else
    {
      pcCifr_PlayEffect_4DE1DD(0xFu, 100, -1, -1, 0);
    }
  }
  cv->impulseVec3.z = 0.0f;
  cv->impulseVec3.y = 0.0f;
  cv->impulseVec3.x = 0.0f;
}

void __cdecl craft_SyncMatrixToHobInstance_412571(struct craft_state *cv)
{
  math_matrix4x3 scaleMatrix;
  math_matrix4x3 *a;

  a = &world_CraftSlots_704D40[cv->worldSlot].cv.matrixSlot;
  CRAFT_COPY_F32(a->m[9], cv->pose.position.x);
  CRAFT_COPY_F32(a->m[10], cv->pose.position.y);
  CRAFT_COPY_F32(a->m[11], cv->pose.position.z);
  if ( cv->craftType == 5 )
    math_SetScaleMatrix_568670(&scaleMatrix, 0.021875f, 0.021875f, 0.021875f);
  else
    math_SetScaleMatrix_568670(&scaleMatrix, 0.0125f, 0.0125f, 0.0125f);
  math_MultiplyMatrix4x3_5682E0(a, &scaleMatrix, &cv->inst->part0.matrix);
  world_CraftSlots_704D40[cv->worldSlot].cv.lastAngDeltaEuler = cv->angDeltaEuler;
}
