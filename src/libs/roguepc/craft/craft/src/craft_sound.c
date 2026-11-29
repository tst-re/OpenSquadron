/**
 * @file craft_sound.c
 * @brief Craft 3D sound helpers (impact / damage one-shots, terrain-skim
 *        source), the force-feedback stop wrapper and the engine-sound
 *        message-object handler.
 *
 * Original source files: craft.c and the engine-sound object file
 * (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/craft_internal.h"

//----- (0040E4CE) --------------------------------------------------------
void __cdecl craft_StopCraftSound_40E4CE(struct craft_state *cv)
{
  if ( cv->soundActive )
  {
    cv->soundActive = 0;
    snd_StopSource_58ADA8((struct snd_3dSource *)&cv->soundSource);
  }
}

//----- (0040E5A6) --------------------------------------------------------
void __cdecl craft_StopAllForceFeedback_40E5A6(void)
{
  pcCifr_StopAllEffects_4DE423();
}

//----- (00410EE7) --------------------------------------------------------
void __cdecl craft_PlayImpactSfx_410EE7(struct craft_state *cv, bool isNonTerrainHit)
{
  if ( isNonTerrainHit )
    snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 20.0f, 0.2f, 0, 62, 0x7Au, 0x28u);
  else
    snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 24.0f, 0.2f, 0, 12, 0x73u, 0x28u);
}

//----- (00410F46) --------------------------------------------------------
void __cdecl craft_PlayFatalImpactSfx_410F46(struct craft_state *cv)
{
  snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 24.0f, 0.5f, 0, 34, 0x7Eu, 0x32u);
}

//----- (00412441) --------------------------------------------------------
void __cdecl craft_StartTerrainSkimSound_412441(struct craft_state *cv)
{
  if ( !cv->soundActive && !mission_PauseFlag_704D28
    && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & CRAFT_STATE_FLAG_ALIVE) != 0 )
  {
    cv->soundActive = 1;
    /* the caller also pushes the query context, which world_IsWaterAt_4CA7E6 ignores */
    if ( world_IsWaterAt_4CA7E6(cv->pose.position.x, cv->pose.position.z) == 1 )   // 0x4124AE cmp 1
      snd_PlayOneShot3D_58A6E3(
        (struct snd_3dSource *)&cv->soundSource,
        &cv->pose.position,
        &cv->pose.velocity,
        18.0f,
        0.60000002f,
        15,
        127,
        0x7Du,
        0x50u);
    else
      snd_PlayOneShot3D_58A6E3(
        (struct snd_3dSource *)&cv->soundSource,
        &cv->pose.position,
        &cv->pose.velocity,
        18.0f,
        0.60000002f,
        15,
        126,
        0x7Du,
        0x50u);
  }
}

//----- (00412514) --------------------------------------------------------
void __cdecl craft_TickTerrainSkimSound_412514(struct craft_state *cv)
{
  if ( cv->soundActive && !mission_PauseFlag_704D28
    && (world_CraftSlots_704D40[cv->worldSlot].cv.stateFlags & CRAFT_STATE_FLAG_ALIVE) != 0 )
    /* original behaviour: pose.axisX goes into the velocity argument (the start call passes pose.velocity) */
    snd_Update3DSource_58A620((struct snd_3dSource *)&cv->soundSource, &cv->pose.position, &cv->pose.axisX, 0x7Du);
}

//----- (00413E8E) --------------------------------------------------------
void __cdecl craft_PlayDamageSound_413E8E(struct craft_state *cv)
{
  snd_PlayOneShot3D_58A6E3(0, &cv->pose.position, &cv->pose.velocity, 24.0f, 0.60000002f, 0, 27, 0x7Fu, 0x5Au);
}

//----- (00414510) --------------------------------------------------------
int __cdecl craft_EngineSoundHandler_414510(
        struct message_object *obj,
        uint16_t eventType,
        struct craft_engine_sound_initData *data)
{
  int targetMsgId; // esi
  unsigned int voiceId; // eax
  int32_t clampTmp; // [esp+Ch] [ebp-30h]
  int32_t pitchWheel; // [esp+10h] [ebp-2Ch]
  uint16_t tickTargetId; // [esp+24h] [ebp-18h]
  int32_t pitchTilt; // [esp+28h] [ebp-14h]
  int32_t pitch14; // [esp+28h] [ebp-14h]
  struct craft_engine_sound_vars *vars; // [esp+2Ch] [ebp-10h]
  struct craft_engine_sound_config *config; // [esp+30h] [ebp-Ch]
  struct craft_engine_sound_config *newConfig; // [esp+30h] [ebp-Ch]
  math_pose *initPose; // [esp+34h] [ebp-8h]
  math_pose *tickPose; // [esp+34h] [ebp-8h]
  float speed; // [esp+38h] [ebp-4h]
  float speedT; // [esp+38h] [ebp-4h]

  vars = (struct craft_engine_sound_vars *)obj->vars;
  config = vars->config;
  if ( eventType == MSG_EVENT_INIT )
  {
    vars->targetMsgId = data->msgTargetId;      // MSG_EVENT_INIT payload: craft_engine_sound_initData
    vars->craftType = data->craftType;
    newConfig = &craft_EngineSoundConfig_5E9420[vars->craftType];   // 18 rows: 0..8 player craft, 9..17 wingmen
    vars->config = newConfig;
    vars->field_6 = 0;
    initPose = message_GetPositionById_46E438(vars->targetMsgId);
    if ( initPose )
    {
      vars->subscriptionMsgId = message_Subscribe_46E8D2(obj->Id, vars->targetMsgId);
      if ( (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0
        && vars->craftType == 3
        && (targetMsgId = vars->targetMsgId, targetMsgId == world_GetPlayerCraftMsgId_4D9D7D(0)) )
      {
        snd_PlayOneShot3D_58A6E3(
          &vars->source,
          &initPose->position,
          &initPose->velocity,
          newConfig->maxDistance,
          newConfig->falloff,
          15,
          120,
          newConfig->volume127,
          newConfig->sndParamLo);               // sample 120 replaces the row sample
      }
      else
      {
        snd_PlayOneShot3D_58A6E3(
          &vars->source,
          &initPose->position,
          &initPose->velocity,
          newConfig->maxDistance,
          newConfig->falloff,
          15,
          newConfig->sample_id,
          newConfig->volume127,
          newConfig->sndParamLo);
      }
      message_AddToGroupSorted_46D459(message_GroupIds_7071A0[28], obj);
      return 1;
    }
    goto LABEL_6;
  }
  if ( eventType != MSG_EVENT_DESTROY )
  {
    if ( eventType != MSG_EVENT_TICK )
      return 1;
    tickTargetId = message_GetSubscriptionTarget_46EACF(vars->subscriptionMsgId);
    if ( tickTargetId != 0xFFFF )
    {
      tickPose = message_GetPositionById_46E438(tickTargetId);
      if ( tickPose )
      {
        if ( tickTargetId == world_GetPlayerCraftMsgId_4D9D7D(0)
          && (world_CraftSlots_704D40[0].cv.stateFlags & CRAFT_STATE_FLAG_HIDDEN) != 0 )
        {
          snd_Update3DSource_58A620(&vars->source, &tickPose->position, &tickPose->velocity, 0);   // slot-0 stateFlags 0x100: mute
        }
        else
        {
          snd_Update3DSource_58A620(&vars->source, &tickPose->position, &tickPose->velocity, config->volume127);
          /* 0x41475F..0x414779: -axisX.y * pitchRange + 8192.0f in 80-bit; full 32-bit result kept */
          pitchTilt = (int32_t)(-(double)tickPose->axisX.y * (double)config->pitchRange + 8192.0);
          /* 0x414787..0x4147AC: sum of squares in 80-bit, rounded to double for sqrt, result to float */
          speed = (float)sqrt((double)tickPose->velocity.x * (double)tickPose->velocity.x
                            + (double)tickPose->velocity.y * (double)tickPose->velocity.y
                            + (double)tickPose->velocity.z * (double)tickPose->velocity.z);
          /* 0x4147BA..0x4147D7: one 80-bit chain */
          speedT = (float)(((double)0.5f + (double)speed - (double)config->pitchDistMin)
                         / ((double)config->pitchDistMax - (double)config->pitchDistMin));
          pitch14 = (int32_t)((double)pitchTilt + (double)config->pitchBaseOffset * (double)speedT);
          /* signed 32-bit clamp to 0..0x3FFF (0x4147F9 jge / 0x414808 jle) */
          if ( pitch14 >= 0 )
          {
            if ( pitch14 <= 0x3FFF )
              clampTmp = pitch14;
            else
              clampTmp = 0x3FFF;
            pitchWheel = clampTmp;
          }
          else
          {
            pitchWheel = 0;
          }
          voiceId = snd_GetVoiceId_58AE40(&vars->source);
          snd_BroadcastPitchWheel14Locked_58F4A0(voiceId, (uint16_t)pitchWheel);   // fastcall: ecx = voice id, edx = pitch14 (0..0x3FFF)
        }
        return 1;
      }
    }
LABEL_6:
    message_DestroyObject_46E051(obj->Id);
    return 1;
  }
  message_ReleaseSubscription_46E945(vars->subscriptionMsgId);   // MSG_EVENT_DESTROY: data not read
  snd_StopSource_58ADA8(&vars->source);
  return 1;
}
