/**
 * @file songMgr_box.c
 * @brief songMgr box-driven song entry points: begin-song, queue,
 *        music-switch box handling, enter/leave triggers, and the
 *        8-deep song stack.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 */
#include "internal/songMgr_internal.h"

void __cdecl songMgr_BeginSong_48A571(songMgr_BoxConfig *cfg)
{
    songMgr_StartSong_64BDE8.sid = 0xFFFFFFFFu;
    songMgr_StartSong_64BDE8.sectionRef = cfg->songIdx;
    if ( cfg->songIdx <= 1u )
    {
        songMgr_StartSong_64BDE8.program = (uint16_t)-1;
        songMgr_StartSong_64BDE8.pageId = (uint16_t)-1;
        songMgr_StartSong_64BDE8.sectionByte = 0;
    }
    else
    {
        songMgr_StartSong_64BDE8.program = songMgr_SongTable_5FB4D0[cfg->songIdx - 2].program;
        songMgr_StartSong_64BDE8.pageId = songMgr_SongTable_5FB4D0[cfg->songIdx - 2].pageId;
        songMgr_StartSong_64BDE8.sectionByte = songMgr_SongTable_5FB4D0[cfg->songIdx - 2].sectionByte;
    }
    songMgr_StartSong_64BDE8.advFlag1 = 0;
    songMgr_StartSong_64BDE8.advFlag2 = 0;
    songMgr_StartSong_64BDE8.advFlag3 = 0;
    songMgr_StartSong_64BDE8.advFlag4 = 0;
    songMgr_StartSong_64BDE8.ccRampMs1 = 0;
    songMgr_StartSong_64BDE8.ccRampMs2 = 0;
    /* Raw dword copy of the float bits. */
    memcpy(&songMgr_CfgBoxInfo_64BF08.fadeOutSeconds, &cfg->fadeOutSeconds, sizeof(float));
    songMgr_CfgBoxInfo_64BF08.loopMaxBars = cfg->loopMaxBars;
    songMgr_CfgBoxInfo_64BF08.maxLoops = cfg->loopMaxRandRange;
    songMgr_CfgBoxInfo_64BF08.fallbackSongIdx = cfg->fallbackSongIdx;
    songMgr_CfgBoxInfo_64BF08.choice1SongIdx = cfg->choice1SongIdx;
    songMgr_CfgBoxInfo_64BF08.followupSongIdx = cfg->advFollowupIdx;
    songMgr_CfgBoxInfo_64BF08.loopFlag = cfg->loopFlag;
    songMgr_CfgBoxInfo_64BF08.advTriggerNow = cfg->advTriggerNow;
    qmemcpy(&songMgr_PendingSong_64BDB0, &songMgr_StartSong_64BDE8, sizeof(songMgr_PendingSong_64BDB0));
    songMgr_DispatchTransition_48918E();
    songMgr_StartSong_64BDE8.sid = songMgr_CurrentSong_64BD88.sid;
    qmemcpy(&songMgr_CurSong_64BEB0, &songMgr_StartSong_64BDE8, sizeof(songMgr_CurSong_64BEB0));
}

void __cdecl songMgr_QueueBoxSong_48A6D1(uint16_t program, uint16_t pageId, int unusedArg3, int unusedArg4)
{
    (void)unusedArg3;
    (void)unusedArg4;
    songMgr_QueuedSong_64BEE0.sectionRef = 1;
    songMgr_QueuedSong_64BEE0.program = program;
    songMgr_QueuedSong_64BEE0.pageId = pageId;
    songMgr_QueuedSong_64BEE0.sectionByte = 127;
    songMgr_QueuedSong_64BEE0.advFlag4 = 0;
    songMgr_QueuedSong_64BEE0.ccRampMs1 = 100;
    songMgr_QueuedSong_64BEE0.ccRampMs2 = 100;
    songMgr_QueuedSong_64BEE0.advFlag1 = 0;
    songMgr_QueuedSong_64BEE0.advFlag2 = 0;
    songMgr_QueuedSong_64BEE0.advFlag3 = 0;
    songMgr_BoxSongQueued_64BDE0 = 1;
    songMgr_StateDirty_64BDAC = 1;
}

void __cdecl songMgr_QueueLevelEventSong_48A737(int eventIdx)
{
    if ( eventIdx >= 0 && eventIdx < 8 )
    {
        if ( eventIdx == 3 )
            songMgr_QueueBoxSong_48A6D1(30, songMgr_EventSongPageIds_5FB618[eventIdx], 0, 1);
        else
            songMgr_QueueBoxSong_48A6D1(29, songMgr_EventSongPageIds_5FB618[eventIdx], 0, 1);
    }
}

char __cdecl songMgr_HandleMusicSwitchBox_48A790(songMgr_BoxConfig *boxConfig)
{
    if ( mission_PauseFlag_704D28 )
        return 0;
    if ( boxConfig->enterFlag == 1 )
    {
        songMgr_StackPush_48AA5C();
        if ( boxConfig->songIdx )
        {
            if ( boxConfig->songIdx == 1 )
            {
                songMgr_CandidateSong_64C050.program = songMgr_CurSong_64BEB0.program;
                songMgr_CandidateSong_64C050.pageId = songMgr_CurSong_64BEB0.pageId;
                songMgr_CandidateSong_64C050.sectionByte = songMgr_CurSong_64BEB0.sectionByte;
                songMgr_CandidateSong_64C050.sectionRef = 1;
            }
            else
            {
                songMgr_CandidateSong_64C050.program = songMgr_SongTable_5FB4D0[boxConfig->songIdx - 2].program;
                songMgr_CandidateSong_64C050.pageId = songMgr_SongTable_5FB4D0[boxConfig->songIdx - 2].pageId;
                songMgr_CandidateSong_64C050.sectionByte = songMgr_SongTable_5FB4D0[boxConfig->songIdx - 2].sectionByte;
                songMgr_CandidateSong_64C050.sectionRef = boxConfig->songIdx;
            }
        }
        else
        {
            songMgr_CandidateSong_64C050.sectionRef = 0;
            songMgr_CandidateSong_64C050.pageId = (uint16_t)-1;
            songMgr_CandidateSong_64C050.program = (uint16_t)-1;
        }
    }
    else
    {
        songMgr_StackPop_48AB06();
        if ( boxConfig->songIdx )
        {
            if ( boxConfig->songIdx == 1 )
            {
                songMgr_CandidateSong_64C050.sectionRef = 1;
            }
            else
            {
                songMgr_CandidateSong_64C050.program = songMgr_SongTable_5FB4D0[boxConfig->songIdx - 2].program;
                songMgr_CandidateSong_64C050.pageId = songMgr_SongTable_5FB4D0[boxConfig->songIdx - 2].pageId;
                songMgr_CandidateSong_64C050.sectionByte = songMgr_SongTable_5FB4D0[boxConfig->songIdx - 2].sectionByte;
                songMgr_CandidateSong_64C050.sectionRef = boxConfig->songIdx;
            }
        }
        else
        {
            songMgr_CandidateSong_64C050.sectionRef = 0;
            songMgr_CandidateSong_64C050.pageId = (uint16_t)-1;
            songMgr_CandidateSong_64C050.program = (uint16_t)-1;
        }
    }
    songMgr_CandidateSong_64C050.advFlag1 = boxConfig->advFlag1;
    songMgr_CandidateSong_64C050.advFlag2 = 0;
    songMgr_CandidateSong_64C050.advFlag3 = songMgr_CandidateSong_64C050.sectionRef == 1;
    songMgr_CandidateSong_64C050.advFlag4 = boxConfig->advFlag3;
    songMgr_CandidateSong_64C050.ccRampMs1 = boxConfig->ccRampMs1;
    songMgr_CandidateSong_64C050.ccRampMs2 = boxConfig->ccRampMs2;
    songMgr_NextSongPending_64C04C = 1;
    qmemcpy(&songMgr_CurSong_64BEB0, &songMgr_CandidateSong_64C050, sizeof(songMgr_CurSong_64BEB0));
    songMgr_BoxInfo_64BD50.enterFlag = boxConfig->enterFlag;
    /* Raw dword copies of the float bits. */
    memcpy(&songMgr_BoxInfo_64BD50.fadeOutSeconds, &boxConfig->fadeOutSeconds, sizeof(float));
    memcpy(&songMgr_BoxInfo_64BD50.fadeInSeconds, &boxConfig->fadeInSeconds, sizeof(float));
    songMgr_BoxInfo_64BD50.loopMaxBars = boxConfig->loopMaxBars;
    songMgr_BoxInfo_64BD50.maxLoops = boxConfig->loopMaxRandRange;
    songMgr_BoxInfo_64BD50.fallbackSongIdx = boxConfig->fallbackSongIdx;
    songMgr_BoxInfo_64BD50.choice1SongIdx = boxConfig->choice1SongIdx;
    songMgr_BoxInfo_64BD50.followupSongIdx = boxConfig->advFollowupIdx;
    songMgr_BoxInfo_64BD50.loopFlag = boxConfig->loopFlag;
    songMgr_BoxInfo_64BD50.advKeyIdx = boxConfig->advKeyIdx;
    songMgr_BoxInfo_64BD50.advKeyState = boxConfig->advKeyState;
    songMgr_BoxInfo_64BD50.advCounterIdx = boxConfig->advCounterIdx;
    songMgr_BoxInfo_64BD50.advCounterTarget = boxConfig->advCounterTarget;
    songMgr_BoxInfo_64BD50.advTriggerNow = boxConfig->advTriggerNow;
    songMgr_StateDirty_64BDAC = 1;
    return 0;
}

void __cdecl songMgr_StackPush_48AA5C(void)
{
    if ( songMgr_StackPtr_64C020 >= 8u )
        _assert(SM_STACKPTR_LT_SM_STACK_SIZE_5FBBFC, SONG_MGR_C_5FBBCC, 1104);
    songMgr_Stack_64BF40[songMgr_StackPtr_64C020].sid = songMgr_CurSong_64BEB0.sid;
    songMgr_Stack_64BF40[songMgr_StackPtr_64C020].program = songMgr_CurSong_64BEB0.program;
    songMgr_Stack_64BF40[songMgr_StackPtr_64C020].pageId = songMgr_CurSong_64BEB0.pageId;
    songMgr_Stack_64BF40[songMgr_StackPtr_64C020].sectionByte = songMgr_CurSong_64BEB0.sectionByte;
    songMgr_Stack_64BF40[songMgr_StackPtr_64C020++].sectionRef = songMgr_CurSong_64BEB0.sectionRef;
}

void __cdecl songMgr_StackPop_48AB06(void)
{
    if ( !songMgr_StackPtr_64C020 )
        _assert(SM_STACKPTR_NEQ_0_5FBC48, SONG_MGR_C_5FBC18, 1122);
    songMgr_CandidateSong_64C050.sid = songMgr_Stack_64BF40[--songMgr_StackPtr_64C020].sid;
    songMgr_CandidateSong_64C050.program = songMgr_Stack_64BF40[songMgr_StackPtr_64C020].program;
    songMgr_CandidateSong_64C050.pageId = songMgr_Stack_64BF40[songMgr_StackPtr_64C020].pageId;
    songMgr_CandidateSong_64C050.sectionByte = songMgr_Stack_64BF40[songMgr_StackPtr_64C020].sectionByte;
    songMgr_CandidateSong_64C050.sectionRef = songMgr_Stack_64BF40[songMgr_StackPtr_64C020].sectionRef;
}

void __cdecl songMgr_TriggerEnterMusicSwitch_48ABB1(const char *boxName, int fieldIdx)
{
    songMgr_L3dpMusicSwitchBox *boxBaseType; // [ebp-8h]
    int songEnter; // [ebp-4h]
    int v4; // [ebp-4h]

    if ( !mission_PauseFlag_704D28 )
    {
        boxBaseType = (songMgr_L3dpMusicSwitchBox *)l3d_FindBoxByName_4CBA48(boxName);
        if ( boxBaseType )
        {
            if ( boxBaseType->baseType != 16 )
                _assert(BOX_BASETYPE_EQ_L3DP_TYPE_MUSIC_SWITCH_5FBC8C, SONG_MGR_C_5FBC5C, 1953);
            switch ( fieldIdx )
            {
                case 0:
                    songEnter = boxBaseType->songEnter;
                    goto LABEL_10;
                case 1:
                    songEnter = boxBaseType->songChoice1;
                    goto LABEL_10;
                case 2:
                    songEnter = boxBaseType->songFallback;
                    goto LABEL_10;
                case 3:
                    songEnter = boxBaseType->songLeave;
LABEL_10:
                    v4 = songEnter - 2;
                    if ( v4 >= 0 )
                    {
                        songMgr_BoxInfoPending_64BE98 = 1;
                        songMgr_BoxSwitchSong_64BD28.sid = 0xFFFFFFFFu;
                        songMgr_BoxSwitchSong_64BD28.program = songMgr_SongTable_5FB4D0[v4].program;
                        songMgr_BoxSwitchSong_64BD28.pageId = songMgr_SongTable_5FB4D0[v4].pageId;
                        songMgr_BoxSwitchSong_64BD28.sectionByte = songMgr_SongTable_5FB4D0[v4].sectionByte;
                        songMgr_BoxSwitchSong_64BD28.sectionRef = (int16_t)(songMgr_FindSongIdxByPair_48AD25(
                                                                    songMgr_BoxSwitchSong_64BD28.program,
                                                                    songMgr_BoxSwitchSong_64BD28.pageId)
                                                                + 2);
                        songMgr_BoxSwitchSong_64BD28.advFlag1 = 0;
                        songMgr_BoxSwitchSong_64BD28.advFlag2 = 0;
                        songMgr_BoxSwitchSong_64BD28.advFlag3 = 0;
                        songMgr_BoxSwitchSong_64BD28.advFlag4 = 0;
                        songMgr_BoxSwitchSong_64BD28.ccRampMs1 = (int16_t)(int64_t)((double)boxBaseType->fadeInSeconds1 * 1000.0);
                        songMgr_BoxSwitchSong_64BD28.ccRampMs2 = (int16_t)(int64_t)((double)boxBaseType->fadeInSeconds2 * 1000.0);
                    }
                    break;
                default:
                    return;
            }
        }
    }
}

int __cdecl songMgr_FindSongIdxByPair_48AD25(uint16_t program, uint16_t pageId)
{
    int i; // [esp+0h] [ebp-4h]

    for ( i = 0;
          songMgr_SongTable_5FB4D0[i].pageId != pageId && (uint16_t)songMgr_SongTable_5FB4D0[i].program != program;
          ++i )
        ;
    return i;
}

void __cdecl songMgr_TriggerLeaveMusicSwitch_48AD7A(const char *boxName, int fieldIdx)
{
    songMgr_L3dpMusicSwitchBox *boxBaseType; // [ebp-8h]
    int v3; // [ebp-4h]
    int v4; // [ebp-4h]

    boxBaseType = (songMgr_L3dpMusicSwitchBox *)l3d_FindBoxByName_4CBA48(boxName);
    if ( boxBaseType )
    {
        if ( boxBaseType->baseType != 16 )
            _assert(BOX_BASETYPE_EQ_L3DP_TYPE_MUSIC_SWITCH_5FBCE4, SONG_MGR_C_5FBCB4, 2004);
        switch ( fieldIdx )
        {
            case 0:
                v3 = boxBaseType->songEnter;
                goto LABEL_9;
            case 1:
                v3 = boxBaseType->songChoice1;
                goto LABEL_9;
            case 2:
                v3 = boxBaseType->songFallback;
                goto LABEL_9;
            case 3:
                v3 = boxBaseType->songLeave;
LABEL_9:
                v4 = v3 - 2;
                if ( v4 >= 0 )
                {
                    songMgr_BoxInfoPending_64BE98 = 1;
                    songMgr_BoxSwitchSong_64BD28.sid = 0xFFFFFFFFu;
                    songMgr_BoxSwitchSong_64BD28.program = songMgr_SongTable_5FB4D0[v4].program;
                    songMgr_BoxSwitchSong_64BD28.pageId = songMgr_SongTable_5FB4D0[v4].pageId;
                    songMgr_BoxSwitchSong_64BD28.sectionByte = songMgr_SongTable_5FB4D0[v4].sectionByte;
                    songMgr_BoxSwitchSong_64BD28.sectionRef = (int16_t)(songMgr_FindSongIdxByPair_48AD25(
                                                                songMgr_BoxSwitchSong_64BD28.program,
                                                                songMgr_BoxSwitchSong_64BD28.pageId)
                                                            + 2);
                    songMgr_BoxSwitchSong_64BD28.advFlag1 = 0;
                    songMgr_BoxSwitchSong_64BD28.advFlag2 = 0;
                    songMgr_BoxSwitchSong_64BD28.advFlag3 = 0;
                    songMgr_BoxSwitchSong_64BD28.advFlag4 = 0;
                    songMgr_BoxSwitchSong_64BD28.ccRampMs1 = (int16_t)(int64_t)((double)boxBaseType->fadeInSeconds1 * 1000.0);
                    songMgr_BoxSwitchSong_64BD28.ccRampMs2 = (int16_t)(int64_t)((double)boxBaseType->fadeInSeconds2 * 1000.0);
                    songMgr_CommitPendingBoxSong_489E58(1);
                }
                break;
            default:
                return;
        }
    }
}
