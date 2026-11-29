/**
 * @file craft_damage.c
 * @brief Craft collision handling, damage application, fatal-destroy, and
 *        force-feedback proximity ping.
 *
 * Original source file: craft.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/craft_internal.h"


//----- (00413AD6) --------------------------------------------------------
void __cdecl craft_HandleCollision_413AD6(struct craft_state *cv, struct damage_event *collisionEvent)
{
  double damageScaled; // st7
  int32_t ffGainPct; // eax
  double fwdDot; // st7
  float ionIntensity; // [esp+0h] [ebp-64h]
  float glowSpawnRateMul; // [esp+0h] [ebp-64h]
  float burstSizeScale; // [esp+4h] [ebp-60h]
  float damageF; // [esp+4h] [ebp-60h]
  math_vec3 origin; // [esp+1Ch] [ebp-48h] BYREF
  float impactFxScale; // [esp+28h] [ebp-3Ch]
  struct world_query_result *impact; // [esp+2Ch] [ebp-38h]
  /* deviation: the original leaves args[] (and shakeDirection on the
   * no-impact path) as uninitialised stack; command 11 reads neither. */
  struct wingmen_command wingmenCmd = {0}; // [esp+30h] [ebp-34h] BYREF
  math_vec3 contactDir; // [esp+50h] [ebp-14h] BYREF
  float fwdDotF; // [esp+5Ch] [ebp-8h]
  float impactFactor; // [esp+60h] [ebp-4h]

  impact = collisionEvent->impactOrigin;
  if ( !camera_PausedExceptBlend_704FED
    && !camera_FreeLookEnableB_7064A0
    && (loadsave_Flags_70423C[cv->worldSlot] & 0x1000000) == 0
    && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & 0x78) == 0 )
  {
    if ( impact )
    {
      craft_PlayDamageSound_413E8E(cv);
      /* original behaviour: impactFxScale stays uninitialised for craftType > 8 */
      switch ( cv->craftType )
      {
        case 0u:
        case 2u:
        case 8u:
          impactFxScale = 0.2f;
          break;
        case 1u:
        case 7u:
          impactFxScale = 0.55000001f;
          break;
        case 3u:
        case 4u:
        case 6u:
          impactFxScale = 0.30000001f;
          break;
        case 5u:
          impactFxScale = 0.80000001f;
          break;
        default:
          break;
      }
      switch ( collisionEvent->weaponClass )
      {
        case 0xAu:
        case 0xBu:
        case 0xDu:
          sfxJens_OffsetHitPointAlongNormal_485543(&impact->position.x, 0, &origin, -0.1f);   // FX point = position + 0.1 * normal
          burstSizeScale = 0.60000002f * impactFxScale;
          explosions_SpawnFireBurstSized_4C300B(&origin, burstSizeScale);
          break;
        case 0xCu:
          sfxJens_OffsetHitPointAlongNormal_485543(&impact->position.x, 0, &origin, -0.1f);
          ionIntensity = 0.5f * impactFxScale;
          sfxJens_SpawnIonImpact_4844CE(&origin, (int16_t)0xFFFF, ionIntensity, 0);
          break;
        default:
          sfxJens_OffsetHitPointAlongNormal_485543(&impact->position.x, 0, &origin, -0.1f);
          glowSpawnRateMul = 0.039999999f * impactFxScale;
          sfxJens_SpawnSplashGlowEmitter_48373C(&origin, glowSpawnRateMul, 0.02f);
          break;
      }
    }
    damageF = (float)collisionEvent->damageAmount;   // u16 damage -> float (fild)
    craft_ApplyDamage_413EB9(cv, damageF);
    damageScaled = (double)collisionEvent->damageAmount / 20.0;
    impactFactor = (float)damageScaled;         // fst; the > 1.0 test uses the unrounded quotient
    if ( damageScaled > 1.0 )
      impactFactor = 1.0f;
    /* 0x413CB0 test ah,1: < 0 or unordered -> 0 */
    if ( !(impactFactor >= 0.0f) )
      impactFactor = 0.0f;
    ffGainPct = (int32_t)(65.0 * (double)impactFactor + 35.0);
    pcCifr_PlayEffect_4DE1DD(0xCu, ffGainPct, -1, -1, 0);   // force-feedback pulse 0xC, gain 35..100
    if ( impact )
    {
      contactDir.x = cv->pose.position.x - impact->position.x;
      contactDir.y = cv->pose.position.y - impact->position.y;
      contactDir.z = cv->pose.position.z - impact->position.z;
      /* 0x413D17..0x413D5B: add when both > 0 (test ah,41h), or both < 0 /
       * unordered (test ah,1); otherwise subtract. 80-bit until fstp. */
      if ( (contactDir.y > 0.0f && cv->pose.axisY.y > 0.0f)
        || (!(contactDir.y >= 0.0f) && !(cv->pose.axisY.y >= 0.0f)) )
        cv->pitchVel = (float)((double)cv->hitPitchKick * (double)impactFactor + (double)cv->pitchVel);
      else
        cv->pitchVel = (float)((double)cv->pitchVel - (double)cv->hitPitchKick * (double)impactFactor);
      math_Vec3Normalize_477A20(&contactDir);
      fwdDot = math_Vec3Dot_568B00(&contactDir, &cv->pose.axisX);
      fwdDotF = (float)fwdDot;                  // fst; the compare uses st0
      /* 0x413DC0 test ah,41h: <= 0 or unordered -> subtract */
      if ( fwdDot > 0.0 )
        cv->rollVel = (float)((double)cv->hitRollKick * (double)impactFactor + (double)cv->rollVel);
      else
        cv->rollVel = (float)((double)cv->rollVel - (double)cv->hitRollKick * (double)impactFactor);
      wingmenCmd.shakeDirection = (int32_t)((double)fwdDotF * 8.0 - 0.5) & 7;   // never read by the wingmen receiver
      cockpit_ApplyCollisionShake_40D660(cv, &contactDir);   // the asm also pushes impactFactor as an unread 3rd argument
    }
    nop_StubA_48AEEA();                         // the asm pushes two zero arguments
    wingmenCmd.command = 11;                    // wingmen command 11 -> wingmen_PlayPilotChatter_4B7906(wman, 0, 5)
    message_PingTarget_46D80A(message_GroupIds_7071A0[15], MSG_EVENT_COMMAND, &wingmenCmd);   // group 15 = wingmen
  }
}

//----- (00413EB9) --------------------------------------------------------
char __cdecl craft_ApplyDamage_413EB9(struct craft_state *cv, float damageAmount)
{
  int bias626; // eax
  int bias518; // eax
  int bias519; // ecx
  int bias520; // edx
  float appliedDamage; // [esp+4h] [ebp-4h]

  if ( craft_IsInPostSpawnGrace_413576(cv) )
    appliedDamage = 0.0f;
  else
    memcpy(&appliedDamage, &damageAmount, sizeof(float));   // integer mov copy
  cv->health = cv->health - appliedDamage;
  /* 0x413F09 test ah,41h: <= 0 or unordered -> death path */
  if ( cv->health > 0.0f )
  {
    switch ( cv->craftType )
    {
      case CRAFT_XWING:
      case CRAFT_KOELSCH:
        /* 0x413F73 test ah,1: < 0.25 or unordered plays the pair; 80-bit quotient */
        if ( !craft_CriticalDamageVoicePending_5E9384 || (double)cv->health / (double)cv->maxHealth >= 0.25 )
          goto LABEL_24;
        bias626 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
        LOBYTE(bias626) = bias626 & 0xE6;
        craft_SaySpeechLineOnce_40E5F2(bias626 + 652, 0);   // 626 / 652, no subtitles
        craft_SaySpeechLineOnce_40E5F2(
          game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? CUE_I_VE_LOST_ARTOO_260 : CRAFT_SPEECH_NO_LINE,
          SPEECH_FLAG_SUBTITLES_SHOW);
        craft_CriticalDamageVoicePending_5E9384 = 0;   // critical pair played once per session
        break;
      case CRAFT_YWING:
        bias518 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
        LOBYTE(bias518) = bias518 & 0x1C;
        if ( !craft_SaySpeechLineOnce_40E5F2(bias518 + 518, SPEECH_FLAG_SUBTITLES_SHOW) )
        {
          bias519 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
          LOBYTE(bias519) = bias519 & 0x1C;
          if ( !craft_SaySpeechLineOnce_40E5F2(bias519 + 519, SPEECH_FLAG_SUBTITLES_SHOW) )
          {
            /* 0x41405B test ah,1: < 0.25 or unordered plays the pair; 80-bit quotient */
            if ( craft_CriticalDamageVoicePending_5E9384 && !((double)cv->health / (double)cv->maxHealth >= 0.25) )
            {
              craft_SaySpeechLineOnce_40E5F2(
                game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? CUE_R2DIE_626 : CRAFT_SPEECH_NO_LINE,
                0);
              craft_SaySpeechLineOnce_40E5F2(
                game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? CUE_I_VE_LOST_ARTOO_260 : CRAFT_SPEECH_NO_LINE,
                SPEECH_FLAG_SUBTITLES_SHOW);
              craft_CriticalDamageVoicePending_5E9384 = 0;
            }
            else
            {
              craft_SayRandomCallout_41416D(cv);   // 290/518 and 291/519 both already spoken
            }
          }
        }
        break;
      case CRAFT_AWING:
        bias520 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
        LOBYTE(bias520) = bias520 & 0x1C;
        if ( !craft_SaySpeechLineOnce_40E5F2(bias520 + 520, SPEECH_FLAG_SUBTITLES_SHOW) )
          craft_SayRandomCallout_41416D(cv);
        break;
      case CRAFT_FALCON:
        if ( !craft_SaySpeechLineOnce_40E5F2(
                game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
              ? CUE_CHEWIE_S_NOT_GONNA_BE_HAPPY_306
              : CRAFT_SPEECH_NO_LINE,
                SPEECH_FLAG_SUBTITLES_SHOW) )
          craft_SayRandomCallout_41416D(cv);
        break;
      default:
LABEL_24:
        craft_SayRandomCallout_41416D(cv);
        break;
    }
    return 0;
  }
  else
  {
    craft_EnterStuckState_412B6D(cv);           // health <= 0 or NaN
    trails_StopSpawnedFx_41E749(0);
    return 1;
  }
}

//----- (004143FF) --------------------------------------------------------
void __cdecl craft_ForceFatalDestroy_4143FF(struct craft_state *cv)
{
  cv->health = -1.0f;
  speech_PlayConditional_48B44B(CUE_HEY_249, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW|SPEECH_FLAG_PREEMPT);
  craft_SuppressStuckLinePreempt_645F6C = 1;
  craft_EnterStuckState_412B6D(cv);
}

//----- (00414437) --------------------------------------------------------
char __cdecl craft_FfProximityPing_414437(
        struct craft_state *cv,
        math_vec3 *origin,
        float strength,
        float radiusScale,
        float lifetime)
{
  float baseRadius; // [esp+0h] [ebp-14h]
  float dist; // [esp+4h] [ebp-10h]
  math_vec3 delta; // [esp+8h] [ebp-Ch] BYREF

  (void)strength;
  (void)lifetime;
  if ( cv )
  {
    craft_FfPingTargetCv_645F78 = cv;           // registration mode
    return 1;
  }
  else
  {
    if ( !craft_FfPingTargetCv_645F78 || input_FFLocked_7ACFA8 )
      return 0;
    delta.x = craft_FfPingTargetCv_645F78->pose.position.x - origin->x;
    delta.y = craft_FfPingTargetCv_645F78->pose.position.y - origin->y;
    delta.z = craft_FfPingTargetCv_645F78->pose.position.z - origin->z;
    dist = (float)math_Vec3Length_568A50(&delta);
    if ( (game_CheatFlags_704248[1] & CHEATF1_FF_CONTROL) != 0 || (game_CheatFlags_704248[1] & CHEATF1_FF_ENABLE) != 0 )
      baseRadius = 7.0f;
    else
      baseRadius = 5.0f;
    /* 0x4144E2 test ah,1: product (80-bit) < dist or unordered -> 0 */
    if ( !((double)radiusScale * (double)baseRadius >= (double)dist) )
    {
      return 0;
    }
    else
    {
      pcCifr_PlayEffect_4DE1DD(0x10u, -1, -1, -1, 0);
      return 1;
    }
  }
}
