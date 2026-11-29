/**
 * @file songMgr_tick.c
 * @brief songMgr per-frame tick + dynamic-music advance state-machine.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 */
#include "internal/songMgr_internal.h"

void __cdecl songMgr_Tick_489A15(float dt)
{
    songMgr_BoxConfig cfg; // [esp+8h] [ebp-3Ch] BYREF

    if ( !songMgr_Initialized_64BD24 )
    {
        cfg.fadeOutSeconds = 0.0f;
        cfg.loopMaxBars = 0;
        cfg.loopMaxRandRange = 0;
        cfg.songIdx = (uint16_t)(songMgr_FindSongIdxByLevelId_489104(game_levelId_704264) + 2);
        cfg.fallbackSongIdx = 1;
        cfg.choice1SongIdx = 1;
        cfg.advFollowupIdx = 1;
        cfg.ccRampMs2 = 0;
        cfg.ccRampMs1 = 0;
        cfg.boxIndex = -1;
        cfg.enterFlag = 1;
        cfg.advFlag1 = 1;
        cfg.loopFlag = 0;
        cfg.advTriggerNow = 0;
        songMgr_Initialized_64BD24 = 1;
        songMgr_BeginSong_48A571(&cfg);
    }
    if ( songMgr_TransitionPending_64BD18 == 1 )
    {
        if ( songMgr_TransitionPhase_64C024 == 1 )
        {
            if ( !snd_IsPageHandleValid_59471A(songMgr_CurrentSong_64BD88.sid) )
            {
                songMgr_TransitionPhase_64C024 = 0;
                songMgr_TransitionPending_64BD18 = 0;
                qmemcpy(&songMgr_CurrentSong_64BD88, &songMgr_PendingSong_64BDB0, sizeof(songMgr_CurrentSong_64BD88));
                songMgr_HasActiveSong_64BF3C = 0;
                songMgr_FadeTimerSec_64BD80 = 0.0f;
            }
        }
        else if ( snd_PageCrossFadeDone_5953BF(&songMgr_PendingSong_64BDB0.sid) )
        {
            songMgr_TransitionPhase_64C024 = 0;
            songMgr_TransitionPending_64BD18 = 0;
            qmemcpy(&songMgr_CurrentSong_64BD88, &songMgr_PendingSong_64BDB0, sizeof(songMgr_CurrentSong_64BD88));
            if ( songMgr_CurrentSong_64BD88.sid == -1 )
                _assert(SM_CURRENTSONG_SID_NEQ_0XFFFFFFFF_5FBB10, SONG_MGR_C_5FBAE0, 1615);
            songMgr_FadeTimerSec_64BD80 = 0.0f;
            if ( songMgr_FadeOutSectionPending_64BE0C )
            {
                songMgr_FadeOutSectionPending_64BE0C = 0;
                songMgr_FadeOutActive_64BED8 = 1;
                snd_PageSetLoop_594AC8(songMgr_CurrentSong_64BD88.sid, 0);
            }
        }
    }
    else
    {
        songMgr_TickAdvance_489B9F(dt);
    }
}

void __cdecl songMgr_TickAdvance_489B9F(float dt)
{
    double v1; // st7
    unsigned int v2; // eax

    if ( songMgr_FadeTimerActive_64C074 == 1 )
    {
        v1 = songMgr_FadeTimerSec_64BD80 + dt;
        songMgr_FadeTimerSec_64BD80 = (float)v1;
        if ( v1 >= songMgr_FadeThresholdSec_64BF04 )
        {
            songMgr_FadeTimerActive_64C074 = 0;
            songMgr_StateDirty_64BDAC = 1;
            songMgr_AdvanceActive_64BE10 = 0;
        }
    }
    else if ( songMgr_LoopMode_64BEA0 == 1 )
    {
        if ( songMgr_SectionCounterBase_64BF38 == -1 )
        {
            songMgr_SectionCounterBase_64BF38 = snd_PageGetLoopCount_594668(songMgr_CurrentSong_64BD88.sid);
            songMgr_LoopBarTarget_64BDD8 += songMgr_SectionCounterBase_64BF38;
        }
        if ( snd_PageGetLoopCount_594668(songMgr_CurrentSong_64BD88.sid) >= songMgr_LoopBarTarget_64BDD8 )
        {
            songMgr_LoopMode_64BEA0 = 0;
            songMgr_StateDirty_64BDAC = 1;
            songMgr_AdvanceActive_64BE10 = 0;
        }
    }
    if ( (songMgr_FadeOutActive_64BED8 || songMgr_FadeOutSectionPending_64BE0C)
      && songMgr_FadeOutActive_64BED8
      && !snd_IsPageHandleValid_59471A(songMgr_CurrentSong_64BD88.sid) )
    {
        songMgr_FadeOutActive_64BED8 = 0;
        songMgr_RestartPending_64BED4 = 1;
        songMgr_StateDirty_64BDAC = 1;
        v2 = mission_ModeFlags_704D38;
        BYTE1(v2) = BYTE1(mission_ModeFlags_704D38) | 1;
        mission_ModeFlags_704D38 = v2;
    }
    if ( songMgr_AdvanceLogicEnabled_64BDE4 == 1 )
    {
        songMgr_AdvanceActiveMirror_64BEA8 = songMgr_AdvanceActive_64BE10;
        songMgr_AdvanceActive_64BE10 = songMgr_IsAdvanceConditionMet_489DA2();
        if ( songMgr_AdvanceActive_64BE10 != songMgr_AdvanceActiveMirror_64BEA8 )
        {
            songMgr_AdvanceActiveMirror_64BEA8 = songMgr_AdvanceActive_64BE10;
            songMgr_AdvanceDirty_64BD20 = 1;
            songMgr_StateDirty_64BDAC = 1;
        }
    }
    if ( songMgr_StateDirty_64BDAC == 1 )
    {
        songMgr_AdvanceState_489F71();
        if ( !songMgr_TransitionPending_64BD18 )
        {
            songMgr_StateDirty_64BDAC = 0;
            if ( songMgr_CurrentSong_64BD88.program != songMgr_NextSong_64C028.program
              || songMgr_CurrentSong_64BD88.pageId != songMgr_NextSong_64C028.pageId )
            {
                qmemcpy(&songMgr_PendingSong_64BDB0, &songMgr_NextSong_64C028, sizeof(songMgr_PendingSong_64BDB0));
                songMgr_DispatchTransition_48918E();
            }
        }
    }
    else if ( songMgr_BoxInfoPending_64BE98 == 1
           && songMgr_CurrentSong_64BD88.program == songMgr_StartSong_64BDE8.program
           && songMgr_CurrentSong_64BD88.pageId == songMgr_StartSong_64BDE8.pageId )
    {
        songMgr_CommitPendingBoxSong_489E58(1);
    }
}

bool __cdecl songMgr_IsAdvanceConditionMet_489DA2(void)
{
    if ( songMgr_AdvanceLogicEnabled_64BDE4 != 1 || !songMgr_AdvKeyIdx_64BDDC && !songMgr_AdvCounterIdx_64BD84 )
        return 0;
    if ( songMgr_AdvKeyIdx_64BDDC
      && mission_GameSystemFlags_70547F[songMgr_AdvKeyIdx_64BDDC] != songMgr_AdvKeyState_64BDD4 )
    {
        return 0;
    }
    if ( !songMgr_AdvCounterIdx_64BD84 )
        return 1;
    if ( songMgr_AdvCounterTarget_64BE9C < 0
      && mission_Counters_70525C[songMgr_AdvCounterIdx_64BD84] >= -songMgr_AdvCounterTarget_64BE9C )
    {
        return 0;
    }
    return songMgr_AdvCounterTarget_64BE9C < 0
        || mission_Counters_70525C[songMgr_AdvCounterIdx_64BD84] >= songMgr_AdvCounterTarget_64BE9C;
}

void __cdecl songMgr_CommitPendingBoxSong_489E58(char makeStateDirty)
{
    int i; // [esp+8h] [ebp-8h]
    songMgr_PageCacheSlot *CachedPage_4896EA; // [esp+Ch] [ebp-4h]

    CachedPage_4896EA = songMgr_FindCachedPage_4896EA(songMgr_StartSong_64BDE8.program, songMgr_StartSong_64BDE8.pageId);
    if ( CachedPage_4896EA )
    {
        snd_SongPageStopLocked_594A6A(CachedPage_4896EA->handle);
        CachedPage_4896EA->key = -1;
    }
    for ( i = 0; i < 8; ++i )
    {
        songMgr_Stack_64BF40[i].program = songMgr_StartSong_64BDE8.program;
        if ( songMgr_StartSong_64BDE8.program )
        {
            songMgr_Stack_64BF40[i].pageId = songMgr_StartSong_64BDE8.pageId;
            if ( songMgr_StartSong_64BDE8.pageId )
            {
                songMgr_Stack_64BF40[i].program = songMgr_BoxSwitchSong_64BD28.program;
                songMgr_Stack_64BF40[i].pageId = songMgr_BoxSwitchSong_64BD28.pageId;
                songMgr_Stack_64BF40[i].sid = 0xFFFFFFFFu;
            }
        }
    }
    songMgr_BoxInfoPending_64BE98 = 0;
    qmemcpy(&songMgr_NextSong_64C028, &songMgr_BoxSwitchSong_64BD28, sizeof(songMgr_NextSong_64C028));
    qmemcpy(&songMgr_CurSong_64BEB0, &songMgr_BoxSwitchSong_64BD28, sizeof(songMgr_CurSong_64BEB0));
    qmemcpy(&songMgr_StartSong_64BDE8, &songMgr_BoxSwitchSong_64BD28, sizeof(songMgr_StartSong_64BDE8));
    songMgr_StateDirty_64BDAC = makeStateDirty;
}

void __cdecl songMgr_AdvanceState_489F71(void)
{
    songMgr_SongDescriptor altSong; // [ebp-28h]
    int v1; // [ebp-4h]

    if ( songMgr_BoxSongQueued_64BDE0 == 1 )
    {
        if ( !songMgr_FadeOutActive_64BED8 && !songMgr_FadeOutSectionPending_64BE0C )
        {
            qmemcpy(&songMgr_NextSong_64C028, &songMgr_QueuedSong_64BEE0, sizeof(songMgr_NextSong_64C028));
            songMgr_FadeOutSectionPending_64BE0C = 1;
            songMgr_FadeOutActive_64BED8 = 0;
            songMgr_RestartPending_64BED4 = 0;
            songMgr_LoopMode_64BEA0 = 0;
            songMgr_FadeTimerActive_64C074 = 0;
        }
        songMgr_BoxSongQueued_64BDE0 = 0;
    }
    else if ( !songMgr_FadeOutActive_64BED8 && !songMgr_FadeOutSectionPending_64BE0C )
    {
        if ( songMgr_NextSongPending_64C04C == 1 )
        {
            if ( songMgr_BoxInfo_64BD50.enterFlag )
            {
                songMgr_AdvanceActiveMirror_64BEA8 = 0;
                songMgr_AdvanceActive_64BE10 = 0;
                songMgr_AdvanceLogicEnabled_64BDE4 = 1;
                songMgr_AdvKeyIdx_64BDDC = songMgr_BoxInfo_64BD50.advKeyIdx;
                songMgr_AdvKeyState_64BDD4 = songMgr_BoxInfo_64BD50.advKeyState;
                songMgr_AdvCounterIdx_64BD84 = songMgr_BoxInfo_64BD50.advCounterIdx;
                songMgr_AdvCounterTarget_64BE9C = songMgr_BoxInfo_64BD50.advCounterTarget;
                if ( songMgr_BoxInfo_64BD50.advTriggerNow == 1 )
                {
                    songMgr_LoopMode_64BEA0 = 0;
                    songMgr_FadeTimerActive_64C074 = 0;
                }
                if ( songMgr_TryAdvanceCondition_48A49A() )
                {
                    songMgr_NextSongPending_64C04C = 0;
                    qmemcpy(&songMgr_NextSong_64C028, &songMgr_CandidateSong_64C050, sizeof(songMgr_NextSong_64C028));
                }
                else if ( songMgr_FadeTimerActive_64C074 || songMgr_LoopMode_64BEA0 )
                {
                    qmemcpy(&songMgr_NextSong_64C028, &songMgr_CurrentSong_64BD88, sizeof(songMgr_NextSong_64C028));
                }
                else
                {
                    songMgr_NextSongPending_64C04C = 0;
                    /* Equal to 0 or unordered (NaN) takes the bar-loop branch. */
                    if ( !(songMgr_BoxInfo_64BD50.fadeOutSeconds < 0.0f || songMgr_BoxInfo_64BD50.fadeOutSeconds > 0.0f) )
                    {
                        if ( songMgr_BoxInfo_64BD50.loopMaxBars != 1 )
                        {
                            songMgr_LoopMode_64BEA0 = 1;
                            songMgr_SectionCounterBase_64BF38 = -1;
                            songMgr_LoopBarTarget_64BDD8 = songMgr_BoxInfo_64BD50.loopMaxBars;
                            if ( !songMgr_BoxInfo_64BD50.loopMaxBars )
                            {
                                if ( !songMgr_BoxInfo_64BD50.maxLoops )
                                    _assert(SM_BOXINFO_MAXLOOPS_NEQ_0_5FBB64, SONG_MGR_C_5FBB34, 862);
                                songMgr_LoopBarTarget_64BDD8 = rand() % songMgr_BoxInfo_64BD50.maxLoops + 1;
                            }
                        }
                    }
                    else
                    {
                        /* Raw dword copy of the float bits. */
                        memcpy(&songMgr_FadeThresholdSec_64BF04, &songMgr_BoxInfo_64BD50.fadeOutSeconds, sizeof(float));
                        songMgr_FadeTimerActive_64C074 = 1;
                    }
                    qmemcpy(&songMgr_NextSong_64C028, &songMgr_CandidateSong_64C050, sizeof(songMgr_NextSong_64C028));
                }
            }
            else
            {
                if ( songMgr_AdvanceActive_64BE10 == 1 && songMgr_BoxInfo_64BD50.fadeInSeconds > 0.0f )
                {
                    songMgr_FadeTimerActive_64C074 = 1;
                    songMgr_LoopMode_64BEA0 = 0;
                    /* Raw dword copy of the float bits. */
                    memcpy(&songMgr_FadeThresholdSec_64BF04, &songMgr_BoxInfo_64BD50.fadeInSeconds, sizeof(float));
                    songMgr_BoxInfo_64BD50.fadeInSeconds = 0.0f;
                    songMgr_FadeTimerSec_64BD80 = 0.0f;
                    songMgr_NextSongPending_64C04C = 0;
                    songMgr_AdvanceActiveMirror_64BEA8 = 0;
                    songMgr_AdvanceActive_64BE10 = 0;
                }
                else
                {
                    songMgr_AdvanceActiveMirror_64BEA8 = 0;
                    songMgr_AdvanceActive_64BE10 = 0;
                    songMgr_NextSongPending_64C04C = 0;
                    if ( !songMgr_FadeTimerActive_64C074 && !songMgr_LoopMode_64BEA0 )
                        qmemcpy(&songMgr_NextSong_64C028, &songMgr_CandidateSong_64C050, sizeof(songMgr_NextSong_64C028));
                }
                songMgr_AdvanceLogicEnabled_64BDE4 = 0;
            }
        }
        else if ( songMgr_RestartPending_64BED4 )
        {
            songMgr_RestartPending_64BED4 = 0;
            if ( songMgr_AdvanceActive_64BE10 )
                qmemcpy(&songMgr_NextSong_64C028, &songMgr_CandidateSong_64C050, sizeof(songMgr_NextSong_64C028));
            else
                qmemcpy(&songMgr_NextSong_64C028, &songMgr_CurSong_64BEB0, sizeof(songMgr_NextSong_64C028));
            songMgr_NextSong_64C028.sectionRef = 1;
            songMgr_NextSong_64C028.advFlag4 = 0;
            songMgr_NextSong_64C028.ccRampMs1 = 100;
            songMgr_NextSong_64C028.ccRampMs2 = 100;
            songMgr_NextSong_64C028.advFlag1 = 1;
            songMgr_NextSong_64C028.advFlag2 = 0;
            songMgr_NextSong_64C028.advFlag3 = 1;
        }
        else
        {
            if ( songMgr_AdvanceDirty_64BD20 == 1 )
            {
                if ( songMgr_AdvanceActive_64BE10 )
                {
                    songMgr_TryAdvanceCondition_48A49A();
                    qmemcpy(&songMgr_NextSong_64C028, &songMgr_CandidateSong_64C050, sizeof(songMgr_NextSong_64C028));
                }
                else
                {
                    qmemcpy(&songMgr_NextSong_64C028, &songMgr_CurSong_64BEB0, sizeof(songMgr_NextSong_64C028));
                    /* Equal to 0 or unordered (NaN) takes the bar-loop branch. */
                    if ( !(songMgr_BoxInfo_64BD50.fadeOutSeconds < 0.0f || songMgr_BoxInfo_64BD50.fadeOutSeconds > 0.0f) )
                    {
                        if ( songMgr_BoxInfo_64BD50.loopMaxBars != 1 )
                        {
                            songMgr_LoopMode_64BEA0 = 1;
                            songMgr_SectionCounterBase_64BF38 = -1;
                            songMgr_LoopBarTarget_64BDD8 = songMgr_BoxInfo_64BD50.loopMaxBars;
                            if ( !songMgr_BoxInfo_64BD50.loopMaxBars )
                            {
                                if ( !songMgr_BoxInfo_64BD50.maxLoops )
                                    _assert(SM_BOXINFO_MAXLOOPS_NEQ_0_5FBBB0, SONG_MGR_C_5FBB80, 933);
                                songMgr_LoopBarTarget_64BDD8 = rand() % songMgr_BoxInfo_64BD50.maxLoops + 1;
                            }
                        }
                    }
                    else
                    {
                        /* Raw dword copy of the float bits. */
                        memcpy(&songMgr_FadeThresholdSec_64BF04, &songMgr_BoxInfo_64BD50.fadeOutSeconds, sizeof(float));
                        songMgr_FadeTimerActive_64C074 = 1;
                    }
                }
            }
            else if ( songMgr_SectionCounterBase_64BF38 == -1 )
            {
                qmemcpy(&songMgr_NextSong_64C028, &songMgr_CurSong_64BEB0, sizeof(songMgr_NextSong_64C028));
            }
            else
            {
                songMgr_SectionCounterBase_64BF38 = -1;
                v1 = songMgr_BoxInfo_64BD50.fallbackSongIdx;
                if ( songMgr_BoxInfo_64BD50.fallbackSongIdx > 1u )
                {
                    qmemcpy(&altSong, &songMgr_CurrentSong_64BD88, sizeof(altSong));
                    altSong.sectionRef = (int16_t)v1;
                    altSong.program = (uint16_t)songMgr_SongTable_5FB4D0[v1 - 2].program;
                    altSong.pageId = songMgr_SongTable_5FB4D0[v1 - 2].pageId;
                    altSong.sectionByte = songMgr_SongTable_5FB4D0[v1 - 2].sectionByte;
                    altSong.advFlag1 = 1;
                    altSong.advFlag2 = 0;
                    altSong.advFlag3 = 1;
                    altSong.advFlag4 = 0;
                    altSong.ccRampMs1 = 0;
                    altSong.ccRampMs2 = 0;
                    qmemcpy(&songMgr_NextSong_64C028, &altSong, sizeof(songMgr_NextSong_64C028));
                }
            }
            songMgr_AdvanceDirty_64BD20 = 0;
        }
    }
    if ( songMgr_BoxInfoPending_64BE98 == 1
      && songMgr_NextSong_64C028.program == songMgr_StartSong_64BDE8.program
      && songMgr_NextSong_64C028.pageId == songMgr_StartSong_64BDE8.pageId )
    {
        songMgr_CommitPendingBoxSong_489E58(0);
    }
}

bool __cdecl songMgr_TryAdvanceCondition_48A49A(void)
{
    int v1; // [esp+8h] [ebp-4h]

    if ( !songMgr_IsAdvanceConditionMet_489DA2() )
        return false;
    songMgr_AdvanceActive_64BE10 = 1;
    songMgr_AdvanceActiveMirror_64BEA8 = 1;
    v1 = songMgr_BoxInfo_64BD50.choice1SongIdx;
    if ( songMgr_BoxInfo_64BD50.choice1SongIdx < 2u )
        v1 = songMgr_CfgBoxInfo_64BF08.choice1SongIdx;
    if ( v1 == 1 )
    {
        qmemcpy(&songMgr_CandidateSong_64C050, &songMgr_CurrentSong_64BD88, sizeof(songMgr_CandidateSong_64C050));
    }
    else
    {
        songMgr_CandidateSong_64C050.sectionRef = (int16_t)v1;
        songMgr_CandidateSong_64C050.program = songMgr_SongTable_5FB4D0[v1 - 2].program;
        songMgr_CandidateSong_64C050.pageId = songMgr_SongTable_5FB4D0[v1 - 2].pageId;
        songMgr_CandidateSong_64C050.sectionByte = songMgr_SongTable_5FB4D0[v1 - 2].sectionByte;
        songMgr_CandidateSong_64C050.advFlag3 = 0;
        songMgr_CandidateSong_64C050.advFlag1 = 0;
        songMgr_CandidateSong_64C050.advFlag2 = 0;
        songMgr_CandidateSong_64C050.advFlag4 = 0;
    }
    return true;
}
