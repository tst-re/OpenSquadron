/**
 * @file craft_throttle.c
 * @brief Throttle flight-model configuration + per-frame throttle interpolation,
 *        axis classification, and force-feedback / engine-pitch tick.
 *
 * Original source: the craft throttle object file (name unknown), linked
 * between interceptor and speeder (D:\Scoundrel\Code\RoguePC\src\craft\).
 * Float compares follow the x87 branch taken on an unordered (NaN) compare;
 * floats the original copies with integer moves are copied bitwise.
 */

#include "internal/craft_internal.h"

//----- (00419F00) --------------------------------------------------------
void __cdecl craft_ConfigureFlightModel_419F00(
        float minThrottle,
        float neutralThrottle,
        float maxThrottle,
        float accumulatorGain,
        float boostDecayStep,
        float riseStep,
        struct craft_state *cv)
{
  craft_LastThrottleInt_708158 = -65535;
  craft_FlightModel_646150.axisDeadzoneNeg = 0.2f;
  craft_FlightModel_646150.axisDeadzonePos = 0.2f;
  craft_FlightModel_646150.rangeBelowCenter = neutralThrottle - minThrottle;
  craft_FlightModel_646150.rangeAboveCenter = maxThrottle - neutralThrottle;
  /* 0x419F39..0x419F45: max - neutral kept unrounded; ftol truncates */
  craft_ThrottleStepScale_708154 = (int32_t)((double)5500.0f / ((double)maxThrottle - (double)neutralThrottle));
  /* plain 32-bit moves (bit copies) */
  memcpy(&craft_FlightModel_646150.minThrottle, &minThrottle, sizeof(float));
  memcpy(&craft_FlightModel_646150.neutralThrottle, &neutralThrottle, sizeof(float));
  memcpy(&craft_FlightModel_646150.maxThrottle, &maxThrottle, sizeof(float));
  memcpy(&craft_FlightModel_646150.accumulatorGain, &accumulatorGain, sizeof(float));
  memcpy(&craft_FlightModel_646150.boostDecayStep, &boostDecayStep, sizeof(float));
  memcpy(&craft_FlightModel_646150.riseStep, &riseStep, sizeof(float));
  craft_FlightModelCraftType_5E9BC4 = cv->craftType;
  memcpy(&craft_FlightModel_646150.ffKickThresholdPos, &cv->speedAccelStep, sizeof(float));
  memcpy(&craft_FlightModel_646150.ffKickThresholdNeg, &cv->speedDecelStep, sizeof(float));
}

//----- (00419FB3) --------------------------------------------------------
void __cdecl craft_InterpolateThrottle_419FB3(float *throttle, float *accumulator, char boostActive, float dt)
{
  float targetThrottle; // [esp+0h] [ebp-4h]

  if ( craft_ClassifyThrottleAxis_41A148() >= 0 )
  {
    if ( craft_ClassifyThrottleAxis_41A148() <= 0 )
      memcpy(&targetThrottle, &craft_FlightModel_646150.neutralThrottle, sizeof(float));   // integer mov
    else
      /* 0x419FF7..0x41A020: one 80-bit chain (the fst of the quotient is dead); 0.9f = flt_5BF6C0 */
      targetThrottle = (float)(((double)controller_DeviceSmoothedAxes_706920[0][2] - (double)craft_FlightModel_646150.axisDeadzonePos)
                             / ((double)0.9f - (double)craft_FlightModel_646150.axisDeadzonePos)
                             * (double)craft_FlightModel_646150.rangeAboveCenter
                             + (double)craft_FlightModel_646150.neutralThrottle);
  }
  else
  {
    /* 0x419FC0..0x419FE9: one 80-bit chain; -0.95f = flt_5BF6BC */
    targetThrottle = (float)((double)craft_FlightModel_646150.neutralThrottle
                           - ((double)controller_DeviceSmoothedAxes_706920[0][2] + (double)craft_FlightModel_646150.axisDeadzoneNeg)
                           / ((double)-0.95f + (double)craft_FlightModel_646150.axisDeadzoneNeg)
                           * (double)craft_FlightModel_646150.rangeBelowCenter);
  }
  if ( boostActive )
  {
    craft_BoostTimer_646180 = 2.0f;
  }
  // 0x41A054 test ah,41h against 0.0 (double): NaN is not decremented
  else if ( craft_BoostTimer_646180 > 0.0 )
  {
    craft_BoostTimer_646180 = craft_BoostTimer_646180 - dt;
  }
  /* 0x41A072 test ah,41h: target <= *throttle or unordered tests the timer;
   * 0x41A085: timer > 0 -> decrease path */
  if ( !(targetThrottle > *throttle) && craft_BoostTimer_646180 > 0.0 )
  {
    /* 0x41A0C9: the timer is tested again */
    if ( craft_BoostTimer_646180 > 0.0 )
    {
      /* 0x41A0E6 test ah,41h: boostDecayStep / 2 <= *throttle - target or unordered -> decrease */
      if ( !((double)craft_FlightModel_646150.boostDecayStep / (double)2.0f > (double)*throttle - (double)targetThrottle) )
        *throttle = (float)((double)*throttle - (double)craft_FlightModel_646150.boostDecayStep / (double)2.0f);
    }
  }
  /* 0x41A09A test ah,41h: target - *throttle <= riseStep or unordered -> snap */
  else if ( !((double)targetThrottle - (double)*throttle > (double)craft_FlightModel_646150.riseStep) )
  {
    memcpy(throttle, &targetThrottle, sizeof(float));   // integer mov
  }
  else
  {
    *throttle = *throttle + craft_FlightModel_646150.riseStep;
  }
  *accumulator = (float)((double)controller_DeviceSmoothedAxes_706920[0][2] * (double)craft_FlightModel_646150.accumulatorGain + (double)*accumulator);
  if ( craft_FlightModelCraftType_5E9BC4 == 4 && craft_ClassifyThrottleAxis_41A148() > 0 )
    *accumulator = (float)((double)controller_DeviceSmoothedAxes_706920[0][2] * (double)craft_FlightModel_646150.accumulatorGain + (double)*accumulator);
}

//----- (0041A148) --------------------------------------------------------
int __cdecl craft_ClassifyThrottleAxis_41A148(void)
{
  // 0x41A159 test ah,41h: axis > axisDeadzonePos -> forward
  if ( controller_DeviceSmoothedAxes_706920[0][2] > craft_FlightModel_646150.axisDeadzonePos )
    return 1;
  // 0x41A175 test ah,41h: -axisDeadzoneNeg <= axis or unordered -> neutral, else reverse
  if ( !(-craft_FlightModel_646150.axisDeadzoneNeg > controller_DeviceSmoothedAxes_706920[0][2]) )
    return 0;
  return -1;
}

//----- (0041A183) --------------------------------------------------------
void __cdecl craft_TickThrottleFfAndPitch_41A183(
        float newThrottle,
        float prevThrottle,
        float throttleScale,
        char snapFlag,
        char useStallFx)
{
  bool atLimit; // [esp+8h] [ebp-18h]
  int rumbleParam; // [esp+10h] [ebp-10h]
  float pitchStepCeil; // [esp+14h] [ebp-Ch]
  signed int directionDeg; // [esp+18h] [ebp-8h]
  float throttleDelta; // [esp+1Ch] [ebp-4h]
  double scaledPrev;

  throttleDelta = newThrottle - prevThrottle;
  if ( !input_FFLocked_7ACFA8 )
  {
    if ( craft_EngineFfActive_64618C || (game_CheatFlags_704248[1] & CHEATF1_FF_CONTROL) == 0 )
    {
      if ( craft_EngineFfActive_64618C && (game_CheatFlags_704248[1] & CHEATF1_FF_CONTROL) == 0 )
      {
        pcCifr_StopEffectById_4DE3AE(0);
        craft_EngineFfActive_64618C = 0;
      }
    }
    else
    {
      pcCifr_PlayEffect_4DE1DD(0, -1, -1, -1, 0);
      craft_EngineFfActive_64618C = 1;
    }
    /* 0x41A21A fild + test ah,40h: equal or unordered (NaN newThrottle) counts as unchanged */
    if ( craft_LastThrottleInt_708158 == -65535
      || !((double)craft_LastThrottleInt_708158 < (double)newThrottle || (double)craft_LastThrottleInt_708158 > (double)newThrottle)
      || !snapFlag
      || (game_CheatFlags_704248[1] & CHEATF1_FF_ENABLE) == 0 )
    {
      if ( (craft_LastThrottleInt_708158 == -65535 || !craft_EngineFfActive_64618C)
        && (game_CheatFlags_704248[1] & CHEATF1_FF_CONTROL) != 0 )
      {
        pcCifr_PlayEffect_4DE1DD(0, -1, -1, -1, 0);
        craft_EngineFfActive_64618C = 1;
      }
    }
    /* 0x41A257 test ah,41h: 0.9 * ffKickPos <= delta or unordered -> effect 2 (0.9 = dbl_5BF6D8) */
    else if ( (double)craft_FlightModel_646150.ffKickThresholdPos * 0.9 > (double)throttleDelta )
    {
      /* 0x41A288 / 0x41A2A8 test ah,1: >= ordered kicks, < or unordered does not */
      if ( -(double)craft_FlightModel_646150.ffKickThresholdNeg * 0.9 >= (double)throttleDelta
        || (craft_FlightModelCraftType_5E9BC4 == 1 && -craft_FlightModel_646150.ffKickThresholdPos >= throttleDelta) )
      {
        directionDeg = 180;
        if ( craft_FlightModelCraftType_5E9BC4 == 4 && controller_IsEventActive_46833E(0, 10) )
          directionDeg -= 45;
        if ( craft_FlightModelCraftType_5E9BC4 == 4 && controller_IsEventActive_46833E(0, 11) )
          directionDeg += 45;
        pcCifr_PlayEffect_4DE1DD(1u, -1, directionDeg, -1, 2);
      }
    }
    else
    {
      pcCifr_PlayEffect_4DE1DD(2u, -1, 0, -1, 2);
    }
    if ( (game_CheatFlags_704248[1] & CHEATF1_FF_CONTROL) != 0 )
    {
      /* 0x41A372: difference passed to fabs as an unrounded double; 0x41A385
       * test ah,41h: dirty only when strictly greater than (double)0.1f */
      craft_EngineFxDirty_5E9BC8 = fabs((double)craft_LastFxThrottle_646184 - (double)prevThrottle) > (double)0.1f;
      if ( craft_EngineFxDirty_5E9BC8 )
      {
        craft_ThrottleLimitLatch_646188 = 0;
      }
      else if ( !craft_ThrottleLimitLatch_646188 )
      {
        /* 0x41A3D1 test ah,1: >= max ordered; 0x41A3E4 test ah,40h: == min or unordered */
        scaledPrev = (double)prevThrottle / (double)throttleScale;
        atLimit = scaledPrev >= (double)craft_FlightModel_646150.maxThrottle
               || !(scaledPrev < (double)craft_FlightModel_646150.minThrottle || scaledPrev > (double)craft_FlightModel_646150.minThrottle);
        craft_EngineFxDirty_5E9BC8 = atLimit;
        craft_ThrottleLimitLatch_646188 = atLimit;
      }
      if ( craft_EngineFxDirty_5E9BC8 )
      {
        /* 0x41A419..0x41A430: fild StepScale times the unrounded (prev / scale - neutral); ceil result stored as float */
        pitchStepCeil = (float)ceil((double)craft_ThrottleStepScale_708154
                                  * ((double)prevThrottle / (double)throttleScale - (double)craft_FlightModel_646150.neutralThrottle));
        rumbleParam = (int32_t)((double)1500.0f + (double)pitchStepCeil);   // ftol truncates
        if ( useStallFx )
        {
          pcCifr_PatchEffectParams_4DE601(0, 0x251C);
        }
        else
        {
          if ( (double)rumbleParam < (double)500.0f )
            rumbleParam = 500;
          pcCifr_PatchEffectParams_4DE601(0, rumbleParam);
        }
        memcpy(&craft_LastFxThrottle_646184, &prevThrottle, sizeof(float));   // integer mov
      }
    }
    craft_LastThrottleInt_708158 = (int32_t)newThrottle;   // ftol truncates
  }
}
