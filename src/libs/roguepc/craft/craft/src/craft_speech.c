/**
 * @file craft_speech.c
 * @brief Pilot speech helpers of the player craft: dedup against the last
 *        line, the once-per-session level table, the 5 s cooldown, stuck
 *        screams and random hit callouts.
 *
 * Original source file: craft.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 * Speech id 652 (CRAFT_SPEECH_NO_LINE) marks "no line on this level".
 */

#include "internal/craft_internal.h"

//----- (0040E5B0) --------------------------------------------------------
void __cdecl craft_SaySpeechLine_40E5B0(int speechId, uint16_t flag)
{
  if ( speechId != craft_LastSpokenSpeechId_5E9380 && speechId != CRAFT_SPEECH_NO_LINE )
  {
    speech_PlayConditional_48B44B(speechId, 115, 0.0f, flag);
    craft_SpeechCooldown_645F68 = 5.0f;
    craft_LastSpokenSpeechId_5E9380 = speechId;
  }
}

//----- (0040E5F2) --------------------------------------------------------
bool __cdecl craft_SaySpeechLineOnce_40E5F2(int speechId, uint16_t flag)
{
  int slotIdx; // [esp+0h] [ebp-4h]

  if ( speechId == CRAFT_SPEECH_NO_LINE )
    return false;
  // ids that are not in the 14-entry table are never deduplicated
  for ( slotIdx = 0; slotIdx < 14; ++slotIdx )
  {
    if ( craft_LevelSpeechTable_645E80[slotIdx] == speechId )
    {
      if ( craft_LevelSpeechSpokenFlags_645F58[slotIdx] )
        return false;
      craft_LevelSpeechSpokenFlags_645F58[slotIdx] = 1;
      break;
    }
  }
  // 260 elsewhere, 652 on Calamari (already rejected above): volume 120 only for cue 260
  if ( speechId == (game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? CUE_I_VE_LOST_ARTOO_260 : CRAFT_SPEECH_NO_LINE) )
    speech_PlayConditional_48B44B(speechId, 120, 0.0f, flag);
  else
    speech_PlayConditional_48B44B(speechId, 115, 0.0f, flag);
  craft_SpeechCooldown_645F68 = 5.0f;
  craft_LastSpokenSpeechId_5E9380 = speechId;
  return true;
}

//----- (0040E6B7) --------------------------------------------------------
void __cdecl craft_ClearSpokenFlag_40E6B7(int speechId)
{
  int slotIdx; // [esp+0h] [ebp-4h]

  if ( speechId != CRAFT_SPEECH_NO_LINE )
  {
    for ( slotIdx = 0; slotIdx < 14; ++slotIdx )
    {
      if ( craft_LevelSpeechTable_645E80[slotIdx] == speechId )
      {
        craft_LevelSpeechSpokenFlags_645F58[slotIdx] = 0;
        return;
      }
    }
  }
}

//----- (0040E706) --------------------------------------------------------
void __cdecl craft_TickSpeechCooldown_40E706(struct craft_state *cv, float dt)
{
  (void)cv;
  if ( craft_SpeechCooldown_645F68 > 0.0f )
    craft_SpeechCooldown_645F68 = (float)((double)craft_SpeechCooldown_645F68 - (double)dt);
}

//----- (004111D3) --------------------------------------------------------
void __cdecl craft_SayStuckLine_4111D3(void)
{
  int levelBias; // eax
  int variantIdx; // [esp+0h] [ebp-8h]
  uint16_t queueFlags; // [esp+4h] [ebp-4h]

  queueFlags = SPEECH_FLAG_PREEMPT|SPEECH_FLAG_LOCK_AFTER;
  variantIdx = rand() & 3;
  // rand()&3 folded to 0,1,2,2
  if ( variantIdx == 3 )
    variantIdx = 2;
  if ( craft_SuppressStuckLinePreempt_645F6C )
  {
    queueFlags = SPEECH_FLAG_LOCK_AFTER;
    craft_SuppressStuckLinePreempt_645F6C = 0;
  }
  levelBias = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  /* byte-only mask: upper bytes stay 0xFFFFFF, so the bias is -232 (base 278)
   * off Calamari, 0 (base 510) on Calamari */
  LOBYTE(levelBias) = levelBias & 0x18;
  speech_PlayConditional_48B44B(variantIdx + levelBias + 510, 115, 0.0f, queueFlags);
}

//----- (0041384E) --------------------------------------------------------
void __cdecl craft_InitLevelSpeechTable_41384E(void)
{
  int bias1; // eax
  int bias3; // edx
  int bias4; // eax
  int bias5; // ecx
  int bias6; // edx
  int bias7; // eax
  int bias8; // ecx
  int bias9; // edx
  int bias10; // eax
  int i; // [esp+0h] [ebp-4h]

  for ( i = 0; i < 14; ++i )
    craft_LevelSpeechSpokenFlags_645F58[i] = 0; // 14 flags, one per table entry
  craft_LevelSpeechTable_645E80[0] = game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
                                   ? CUE_I_VE_LOST_ARTOO_260
                                   : CRAFT_SPEECH_NO_LINE;
  bias1 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias1) = bias1 & 0xE6;
  craft_LevelSpeechTable_645E80[1] = bias1 + 652;   // 626 / 652
  craft_LevelSpeechTable_645E80[2] = game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
                                   ? CUE_CAN_T_FIRE_THE_S_FOILS_ARE_CLOSED_308
                                   : CRAFT_SPEECH_NO_LINE;
  bias3 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias3) = bias3 & 0x1C;
  craft_LevelSpeechTable_645E80[3] = bias3 + 518;   // 290 / 518 (and dl,1Ch: -228 or 0)
  bias4 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias4) = bias4 & 0x1C;
  craft_LevelSpeechTable_645E80[4] = bias4 + 519;   // 291 / 519
  bias5 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias5) = bias5 & 0x1C;
  craft_LevelSpeechTable_645E80[5] = bias5 + 520;   // 292 / 520
  bias6 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias6) = bias6 & 0x1C;
  craft_LevelSpeechTable_645E80[6] = bias6 + 527;   // 299 / 527
  bias7 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias7) = bias7 & 0x1C;
  craft_LevelSpeechTable_645E80[7] = bias7 + 530;   // 302 / 530
  bias8 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias8) = bias8 & 0x1C;
  craft_LevelSpeechTable_645E80[8] = bias8 + 531;   // 303 / 531
  bias9 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias9) = bias9 & 0x1C;
  craft_LevelSpeechTable_645E80[9] = bias9 + 529;   // 301 / 529
  bias10 = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
  LOBYTE(bias10) = bias10 & 0x1C;
  craft_LevelSpeechTable_645E80[10] = bias10 + 532; // 304 / 532
  craft_LevelSpeechTable_645E80[11] = game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
                                    ? CUE_AH_IF_HAN_SOLO_COULD_SEE_ME_NOW_305
                                    : CRAFT_SPEECH_NO_LINE;
  craft_LevelSpeechTable_645E80[12] = game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
                                    ? CUE_CHEWIE_S_NOT_GONNA_BE_HAPPY_306
                                    : CRAFT_SPEECH_NO_LINE;
  craft_LevelSpeechTable_645E80[13] = game_LevelState_704220.currentLevel != GAME_LV_CALAMARI
                                    ? CUE_THOSE_QUAD_GUNS_PACK_A_PUNCH_307
                                    : CRAFT_SPEECH_NO_LINE;
}

//----- (0041416D) --------------------------------------------------------
void __cdecl craft_SayRandomCallout_41416D(struct craft_state *cv)
{
  int r2BeepBias; // eax
  int r2BeepRoll; // [esp+4h] [ebp-34h]
  float r2BeepBase; // [esp+8h] [ebp-30h]
  int artooRoll; // [esp+10h] [ebp-28h]
  float artooBase; // [esp+14h] [ebp-24h]
  int calamariRoll; // [esp+28h] [ebp-10h]
  int chatterRoll; // [esp+2Ch] [ebp-Ch]
  int cue; // [esp+34h] [ebp-4h]
  int artooCue; // [esp+34h] [ebp-4h]
  int r2BeepCue; // [esp+34h] [ebp-4h]

  cue = craft_LastSpokenSpeechId_5E9380;
  /* 0x41418C test ah,41h: cooldown <= 0 or unordered proceeds */
  if ( !(craft_SpeechCooldown_645F68 > 0.0f) && (double)(rand() & 0x3F) / 64.0 < (double)0.5f )
  {
    while ( cue == craft_LastSpokenSpeechId_5E9380 )
    {
      if ( game_LevelState_704220.currentLevel == GAME_LV_CALAMARI )
      {
        calamariRoll = rand() & 0x3F;
        cue = craft_CalamariChatterIds_5E9368[(int32_t)((double)calamariRoll / (double)10.666667f)];
      }
      else
      {
        chatterRoll = rand() & 0x3F;
        cue = craft_RandomChatterIds_5E9350[(int32_t)((double)chatterRoll / (double)10.666667f)];   // index 0..5; re-roll while equal to the last cue
      }
    }
    if ( cv->craftType <= 1u || cv->craftType == 8 )
    {
      if ( craft_CriticalDamageVoicePending_5E9384 == 1 )
      {
        /* 0x41429D test ah,41h: health/maxHealth (80-bit) > 0.25 strictly */
        if ( (double)(rand() & 0x3F) / 64.0 < (double)0.2f
          && craft_LastSpokenSpeechId_5E9380 != CUE_I_M_HIT_BUT_NOT_BAD_274
          && (double)cv->health / (double)cv->maxHealth > 0.25 )
        {
          craft_LastSpokenSpeechId_5E9380 = CUE_I_M_HIT_BUT_NOT_BAD_274;   // 274 I'm hit, but not bad
          speech_PlayConditional_48B44B(CUE_I_M_HIT_BUT_NOT_BAD_274, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW);
LABEL_23:
          craft_SpeechCooldown_645F68 = 5.0f;   // 5.0 s cooldown
          return;
        }
        if ( (double)(rand() & 0x3F) / 64.0 < (double)0.1f )
        {
          do
          {
            artooBase = (float)(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? 265 : CRAFT_SPEECH_NO_LINE);
            artooRoll = rand() & 0x3F;
            artooCue = (int32_t)((double)artooRoll / 32.0 + (double)artooBase);   // 265/266, Calamari 652/653
          }
          while ( artooCue == craft_LastSpokenSpeechId_5E9380 );
          craft_SaySpeechLine_40E5B0(artooCue, 0);
          craft_LastSpokenSpeechId_5E9380 = artooCue;   // last-spoken keeps the Artoo line
          r2BeepBias = -(game_LevelState_704220.currentLevel != GAME_LV_CALAMARI);
          LOBYTE(r2BeepBias) = r2BeepBias & 0xE0;
          r2BeepBase = (float)(r2BeepBias + 652);
          r2BeepRoll = rand() & 0x3F;
          r2BeepCue = (int32_t)((double)r2BeepRoll / 32.0 + (double)r2BeepBase);   // R2 beep 620/621, Calamari 652/653 (653 is a real cue)
          speech_PlayConditional_48B44B(r2BeepCue, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW);
          goto LABEL_23;
        }
        if ( (double)(rand() & 0x3F) / 64.0 < (double)0.1f )
        {
          cue = game_LevelState_704220.currentLevel != GAME_LV_CALAMARI ? CUE_HANG_ON_BACK_THERE_258 : CRAFT_SPEECH_NO_LINE;
          craft_LastSpokenSpeechId_5E9380 = cue;   // 258 Hang on back there / 652
        }
      }
      else
      {
        craft_LastSpokenSpeechId_5E9380 = cue;
      }
    }
    else
    {
      craft_LastSpokenSpeechId_5E9380 = cue;
    }
    speech_PlayConditional_48B44B(cue, 115, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW);
    goto LABEL_23;
  }
}
