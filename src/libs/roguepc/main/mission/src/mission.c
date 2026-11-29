/**
 * @file mission.c
 * @brief mission.lib translation unit -- the mission/level-script runtime-state
 *        subsystem: game-system flag / counter / register bank accessors,
 *        primary/secondary flag-byte bit ops, friendly-saves tally, speech +
 *        music cue helpers, conditional / timer event registration, cutscene
 *        camera staging, and the named level-object (L3DP box) query / spline /
 *        damage / command helpers that per-level mission code (game_LevelN_*)
 *        calls.
 *
 * Faithful port of the mission object file 0x40B280..0x40BBBB; the original
 * source file name is unknown (the object file has no assert strings).
 */

#include "internal/mission_internal.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <intrin.h>     /* _ReturnAddress for the dev-only flag probe */

#pragma intrinsic(_ReturnAddress)

/* ------------------------------------------------------------------ */
/*  Dev-only instrumentation (not in the original binary)              */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/*  Level / craft / difficulty getters                                  */
/* ------------------------------------------------------------------ */

int __cdecl mission_GetLevelId_40B280(void)
{
    return game_levelId_704264;
}

int __cdecl mission_GetDifficultyIndex_40B28A(void)
{
    return game_DifficultyIndex_705508;
}

int __cdecl mission_GetSelectedCraftIdx_40B294(void)
{
    return world_GetCraftSelectedCraftIdx_4D9D56(0);
}

/* ------------------------------------------------------------------ */
/*  Flag / counter / register banks                                     */
/* ------------------------------------------------------------------ */

int __cdecl mission_SetGameSystemFlag_40B2A3(int flagIdx, char value)
{
    int prevValue;

    if ( !flagIdx )
        return 1;
    prevValue = mission_GameSystemFlags_70547F[flagIdx];
    mission_GameSystemFlags_70547F[flagIdx] = (uint8_t)value;
    return prevValue;
}

void __cdecl mission_SetGameSystemFlagList_40B2D5(const uint8_t *flagIdxList, char value)
{
    int i;

    for ( i = 0; flagIdxList[i]; ++i )
    {
        mission_GameSystemFlags_70547F[flagIdxList[i]] = (uint8_t)value;
    }
}

int __cdecl mission_GetGameSystemFlag_40B312(int flagIdx)
{
    if ( flagIdx )
        return mission_GameSystemFlags_70547F[flagIdx];
    else
        return 1;
}

int __cdecl mission_SetCounterReturnPrev_40B331(int counterIdx, int value)
{
    int prevValue;

    if ( !counterIdx )
        return 0;
    prevValue = mission_Counters_70525C[counterIdx];
    mission_Counters_70525C[counterIdx] = value;
    return prevValue;
}

int __cdecl mission_AddCounter_40B360(int counterIdx, int delta)
{
    if ( !counterIdx )
        return 0;
    mission_Counters_70525C[counterIdx] += delta;
    return mission_Counters_70525C[counterIdx];
}

int __cdecl mission_GetCounter_40B390(int counterIdx)
{
    if ( counterIdx )
        return mission_Counters_70525C[counterIdx];
    else
        return 0;
}

int __cdecl mission_SetByteRegReturnPrev_40B3A9(int regIdx, uint8_t value)
{
    int prevValue;

    prevValue = mission_ByteRegs_7041C0[regIdx];
    mission_ByteRegs_7041C0[regIdx] = value;
    return prevValue;
}

void __cdecl mission_SetClearPrimaryFlagBit_40B3CE(int doSet, int bit)
{
    int flagBits;

    if ( bit >= 1 && bit <= 8 )
    {
        if ( doSet )
            flagBits = (1 << (bit - 1)) | mission_PrimaryFlagBits_704946;
        else
            flagBits = ~(1 << (bit - 1)) & mission_PrimaryFlagBits_704946;
        mission_PrimaryFlagBits_704946 = (uint8_t)flagBits;
    }
}

void __cdecl mission_SetSecondaryFlagBit_40B426(int bit)
{
    if ( bit >= 1 && bit <= 8 )
        mission_SecondaryFlagBits_704945 |= (uint8_t)(1 << (bit - 1));
}

float __cdecl mission_GetFloatReg_40B452(int regIdx)
{
    return mission_FloatRegs_704D00[regIdx];
}

float __cdecl mission_SetFloatRegReturnPrev_40B461(int regIdx, float value)
{
    float prevValue;

    /* The original moves these floats as raw dwords (integer mov); copying
     * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
    memcpy(&prevValue, &mission_FloatRegs_704D00[regIdx], sizeof prevValue);
    memcpy(&mission_FloatRegs_704D00[regIdx], &value, sizeof value);
    return prevValue;
}

float __cdecl mission_GetElapsedSeconds_40B486(void)
{
    return game_ElapsedSeconds_704268;
}

float __cdecl mission_GetMissionClockSeconds_40B491(void)
{
    return game_MissionClockSeconds_704CDC;
}

int16_t __cdecl mission_RandRange_40B49C(int max)
{
    return (int16_t)(rand() % max);
}

/* ------------------------------------------------------------------ */
/*  Mission end / retry / tally                                         */
/* ------------------------------------------------------------------ */

void __cdecl mission_SignalMissionFailed_40B4AD(void)
{
    if ( !mission_PauseFlag_704D28 )
    {
        mission_ModeFlags_704D38 |= 0x04u; /* binary: or al, 4 on the low byte */
        speech_FadeOutAndLock_48BAAC();
    }
}

void __cdecl mission_SignalMissionComplete_40B4CC(void)
{
    if ( !mission_PauseFlag_704D28 )
    {
        mission_ModeFlags_704D38 |= 0x08u; /* binary: or al, 8 on the low byte */
        speech_FadeOutAndLock_48BAAC();
    }
}

int __cdecl mission_IsRetryAttempt_40B4EB(void)
{
    return mission_FreshEntryFlag_704FEC == 0;
}

void __cdecl mission_SetFriendlySaves_40B4FC(int survivors)
{
    if ( survivors < 0 )
        survivors = 0;
    if ( survivors > 0xFF )
        survivors = 0xFF;
    mission_RunStats_7041D0.friendlySaves = (uint8_t)survivors;
}

/* ------------------------------------------------------------------ */
/*  Event registration / cutscene camera                               */
/* ------------------------------------------------------------------ */

int __cdecl mission_RegisterCondition_40B526(gameEvents_Callback callback, uint8_t flag, uint8_t state,
                                             uint8_t counter, int counterArg)
{
    return gameEvents_RegisterCondition_469D9D(callback, flag, state, counter, counterArg, 0);
}

int __cdecl mission_RegisterTimer_40B557(gameEvents_Callback callback, float timerSeconds)
{
    uint32_t timerBits;

    /* The original moves these floats as raw dwords (integer mov); copying
     * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
    memcpy(&timerBits, &timerSeconds, sizeof timerBits);
    return ((uint8_t (__cdecl *)(gameEvents_Callback, uint32_t))gameEvents_RegisterTimer_469F15)(callback, timerBits);
}

void __cdecl mission_SetCutsceneCamera_40B57A(char *cameraName)
{
    camera_CutsceneCameraName_64AF08 = cameraName;
    mission_ModeFlags_704D38 |= 0x40u;
}

/* ------------------------------------------------------------------ */
/*  Level-object (L3DP box) helpers                                     */
/* ------------------------------------------------------------------ */

double __cdecl mission_GetDistanceBoxToPlayer_40B596(char *boxName)
{
    uint16_t playerMsgId;
    math_pose *boxPose;
    float dx;
    float dy;
    float dz;
    struct l3d_object_def_header *box;
    math_pose *playerPose;

    box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(boxName);
    if ( !box || box->spawnedMsgId == 0xFFFF )
        return 10000000.0f;
    boxPose = message_GetPositionById_46E438(box->spawnedMsgId);
    playerMsgId = world_GetPlayerCraftMsgId_4D9D7D(0);
    playerPose = message_GetPositionById_46E438(playerMsgId);
    dx = boxPose->position.x - playerPose->position.x;
    dy = boxPose->position.y - playerPose->position.y;
    dz = boxPose->position.z - playerPose->position.z;
    return sqrt((double)dx * dx + (double)dy * dy + (double)dz * dz);
}

double __cdecl mission_GetActiveCraftAltitude_40B64D(void)
{
    return (double)world_GetCraftPositionVec_4D9D30(0)->y / 0.25f;
}

void __cdecl mission_RequestBoxSpeedChange_40B665(char *boxName, float speed, char isMultiplier,
                                                  float transitionTime)
{
    struct ai_speed_change_ping ping;
    struct l3d_object_def_header *box;

    box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(boxName);
    if ( box )
    {
        if ( box->spawnedMsgId != 0xFFFF )
        {
            ping.tag = 5;
            /* The original moves these floats as raw dwords (integer mov); copying
             * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
            memcpy(&ping.speed, &speed, sizeof ping.speed);
            ping.minSpeed = 0.0f;
            memcpy(&ping.transitionTime, &transitionTime, sizeof ping.transitionTime);
            ping.isMultiplier = (uint8_t)isMultiplier;
            message_PingTarget_46D80A(box->spawnedMsgId, MSG_EVENT_COMMAND, &ping);
        }
    }
}

int __cdecl mission_StartBoxSplinePath_40B6C8(char *boxName, char *splineBoxName)
{
    uint32_t bankGain;
    uint32_t speed;
    struct aiSys_SplineDef *splineDef;
    struct aiSys_AiVars *aiVars;
    struct l3d_object_def_header *box;

    box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(boxName);
    if ( !box )
        return 0;
    if ( box->spawnedMsgId == 0xFFFF )
        return 0;
    splineDef = (struct aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(splineBoxName);
    if ( !splineDef )
        return 0;
    aiVars = message_GetById_46E422(box->spawnedMsgId)->aiVars;
    if ( !aiVars )
        return 0;
    /* The original moves these floats as raw dwords (integer mov); copying
     * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
    if ( aiVars->movementState == AIMOVE_SPLINE_FOLLOW )
    {
        memcpy(&bankGain, &aiVars->moveView.bankGain, sizeof bankGain);
        memcpy(&speed, &aiVars->moveView.speed, sizeof speed);
    }
    else
    {
        bankGain = 0;
        speed = 0;
    }
    return (uint8_t)((char (__cdecl *)(struct aiSys_AiVars *, struct aiSys_SplineDef *, uint32_t, uint32_t,
                                       uint32_t, uint32_t, uint32_t))aiMovement_BeginSplineFollow_403C70)(
        aiVars, splineDef, speed, 0, 0, 0, bankGain);
}

int __cdecl mission_SwitchBoxSplinePath_40B78A(char *boxName, char *splineBoxName)
{
    struct aiSys_SplineDef *splineDef;
    struct aiSys_AiVars *aiVars;
    struct l3d_object_def_header *box;

    box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(boxName);
    if ( box
      && box->spawnedMsgId != 0xFFFF
      && (splineDef = (struct aiSys_SplineDef *)l3d_FindBoxByName_4CBA48(splineBoxName)) != NULL
      && (aiVars = message_GetById_46E422(box->spawnedMsgId)->aiVars) != NULL
      && aiVars->movementState == AIMOVE_SPLINE_FOLLOW )
    {
        uint32_t speedBits;
        uint32_t bankGainBits;

        /* The original moves these floats as raw dwords (integer mov); copying
         * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
        memcpy(&speedBits, &aiVars->moveView.speed, sizeof speedBits);
        memcpy(&bankGainBits, &aiVars->moveView.bankGain, sizeof bankGainBits);
        return (uint8_t)((char (__cdecl *)(struct aiSys_AiVars *, struct aiSys_SplineDef *, uint32_t, uint32_t,
                                           uint32_t, uint32_t, uint32_t))aiMovement_BeginSplineFollowKeepAux_403F93)(
            aiVars, splineDef, speedBits, 0, 0, 0, bankGainBits);
    }
    else
    {
        return 0;
    }
}

int __cdecl mission_GetBoxLifeCount_40B838(char *boxName)
{
    struct message_query_hp_payload hpQuery;
    struct gdest_def *box;
    struct aiSys_AiVars *aiVars;

    box = (struct gdest_def *)l3d_FindBoxByName_4CBA48(boxName);
    if ( box )
    {
        if ( box->header.spawnedMsgId == 0xFFFF )
        {
            if ( !box->header.zoneKind )
                return box->hp[game_DifficultyIndex_705508];
        }
        else
        {
            aiVars = message_GetById_46E422(box->header.spawnedMsgId)->aiVars;
            if ( aiVars )
                return ai_GetTierParam_40108C(aiVars);
            hpQuery.requesterMsgId = 0xFFFF;
            hpQuery.kindCode = -1;
            message_PingTarget_46D80A(box->header.spawnedMsgId, MSG_EVENT_QUERY_HP, &hpQuery);
            if ( hpQuery.kindCode != -1 )
                return hpQuery.hitPoints;
        }
    }
    return 0x7FFFFFFF;
}

double __cdecl mission_GetBoxAiHealthPercent_40B8EE(char *boxName)
{
    struct l3d_object_def_header *box;
    struct aiSys_AiVars *aiVars;

    box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(boxName);
    if ( box
      && box->spawnedMsgId != 0xFFFF
      && (aiVars = message_GetById_46E422(box->spawnedMsgId)->aiVars) != NULL )
        return ai_GetTierParamPercent_401171(aiVars);
    else
        return 100.0f;
}

int __cdecl mission_DamageBox_40B94E(char *boxName, int amount)
{
    struct message_object *boxMsgAgain;
    int damageClamped;
    struct message_query_hp_payload hpQuery;
    struct damage_event hitEvent;
    struct message_object *boxMsg;
    struct gdest_def *box;
    struct gdest_def *boxDef;
    int remainingHp;

    remainingHp = 0;
    box = (struct gdest_def *)l3d_FindBoxByName_4CBA48(boxName);
    if ( box )
    {
        if ( box->header.spawnedMsgId == 0xFFFF )
        {
            boxDef = box;
            boxDef->hp[game_DifficultyIndex_705508] = boxDef->hp[game_DifficultyIndex_705508] - amount;
            remainingHp = boxDef->hp[game_DifficultyIndex_705508];
            if ( boxDef->header.typeCode == OBJTYPE_DEST_BUILDING )
                worldObjects_ApplyGameEvent_4C1717(
                    boxDef->hp[3],
                    (unsigned int)boxDef->hp[4],
                    boxDef->hp[1],
                    boxDef->hp[2],
                    boxDef->hp[5],
                    boxDef->hp[6]);
        }
        else
        {
            hitEvent.projectileMsgId = 0xFFFF;
            hitEvent.senderTargetMsgId = 0xFFFF;
            hitEvent.weaponClass = 7;
            if ( amount > 0xFFFF )
                damageClamped = 0xFFFF;
            else
                damageClamped = amount;
            hitEvent.damageAmount = (uint16_t)damageClamped;
            hitEvent.impactOrigin = NULL;
            message_PingTarget_46D80A(box->header.spawnedMsgId, MSG_EVENT_HIT, &hitEvent);
            boxMsg = message_GetById_46E422(box->header.spawnedMsgId);
            if ( boxMsg->aiVars )
            {
                boxMsgAgain = message_GetById_46E422(box->header.spawnedMsgId);
                remainingHp = ai_GetTierParam_40108C(boxMsgAgain->aiVars);
            }
            else
            {
                hpQuery.requesterMsgId = 0xFFFF;
                hpQuery.kindCode = -1;
                message_PingTarget_46D80A(boxMsg->Id, MSG_EVENT_QUERY_HP, &hpQuery);
                if ( hpQuery.kindCode != -1 )
                {
                    remainingHp = hpQuery.hitPoints;
                }
                else
                {
                    boxDef = box;
                    remainingHp = boxDef->hp[game_DifficultyIndex_705508];
                }
            }
        }
    }
    return remainingHp;
}

void __cdecl mission_SetBoxAllegiance_40BADD(char *boxName, int allegiance)
{
    struct ai_set_faction_ping ping;
    struct l3d_object_def_header *box;

    box = (struct l3d_object_def_header *)l3d_FindBoxByName_4CBA48(boxName);
    if ( box && box->spawnedMsgId != 0xFFFF && allegiance >= 0 && allegiance <= 2 )
    {
        ping.tag = 8;
        ping.faction = allegiance;
        message_PingTarget_46D80A(box->spawnedMsgId, MSG_EVENT_COMMAND, &ping);
    }
}

void __cdecl mission_SetTieLaserTurnRate_40BB39(float turnRate)
{
    /* The original moves these floats as raw dwords (integer mov); copying
     * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
    memcpy(&mission_TieLaserTurnRate_70406C, &turnRate, sizeof turnRate);
}

/* ------------------------------------------------------------------ */
/*  Speech / music                                                      */
/* ------------------------------------------------------------------ */

void __cdecl mission_PlaySpeechCue_40BB46(int cueId)
{
    speech_PlayConditional_48B44B(
        cueId,
        115,
        0.0f,
        SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_DUCK_MUSIC | SPEECH_FLAG_OVERRIDE_LOCK);
}

void __cdecl mission_PlaySpeechCueDelayed_40BB5D(int cueId, float delay)
{
    uint32_t delayBits;

    /* The original moves these floats as raw dwords (integer mov); copying
     * the 4 bytes keeps a signalling NaN unquieted, as x87 fld/fstp would not. */
    memcpy(&delayBits, &delay, sizeof delayBits);
    ((void (__cdecl *)(int, char, uint32_t, uint16_t))speech_PlayConditional_48B44B)(
        cueId,
        115,
        delayBits,
        SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_DUCK_MUSIC | SPEECH_FLAG_OVERRIDE_LOCK);
}

void __cdecl mission_FadeOutSpeech_40BB76(void)
{
    speech_FadeOutAndLock_48BAAC();
}

void __cdecl mission_TriggerMusicEnter_40BB80(char *boxId, int fieldIdx)
{
    songMgr_TriggerEnterMusicSwitch_48ABB1(boxId, fieldIdx);
}

void __cdecl mission_TriggerMusicLeave_40BB95(char *boxId, int fieldIdx)
{
    songMgr_TriggerLeaveMusicSwitch_48AD7A(boxId, fieldIdx);
}

void __cdecl mission_QueueEventSong_40BBAA(unsigned int eventIdx)
{
    songMgr_QueueLevelEventSong_48A737((int)eventIdx);
}
