/**
 * @file songMgr_lifecycle.c
 * @brief songMgr lifecycle + song-table build: init, reset, shutdown,
 *        per-level song preload, and current-song restart.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 */
#include "internal/songMgr_internal.h"

char __cdecl songMgr_InitForLevel_488870(void)
{
    songMgr_Reset_488B55(1);
    songMgr_Initialized_64BD24 = 0;
    songMgr_BoxInfo_64BD50.fadeOutSeconds = 0.0f;
    songMgr_BoxInfo_64BD50.maxLoops = 0;
    songMgr_BoxInfo_64BD50.loopMaxBars = 0;
    songMgr_BoxInfo_64BD50.advTriggerNow = 0;
    songMgr_BoxInfo_64BD50.loopFlag = 0;
    songMgr_BoxInfo_64BD50.fadeInSeconds = 0.0f;
    snd_InitInstrument_596DB2(snd_ProjData_707A8C, 0x1Du, snd_SampData_64AE70, snd_SdirData_707ABC, snd_PoolData_707A90);
    if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 53) )
        _assert(RES_NEQ_FALSE_5FB658, SONG_MGR_C_5FB628, 1428);
    if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 54) )
        _assert(RES_NEQ_FALSE_5FB698, SONG_MGR_C_5FB668, 1430);
    if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 55) )
        _assert(RES_NEQ_FALSE_5FB6D8, SONG_MGR_C_5FB6A8, 1432);
    if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 60) )
        _assert(RES_NEQ_FALSE_5FB718, SONG_MGR_C_5FB6E8, 1434);
    switch ( game_levelId_704264 )
    {
        case 3:
            if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 58) )
                _assert(RES_NEQ_FALSE_5FB758, SONG_MGR_C_5FB728, 1441);
            break;
        case 8:
            if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 57) )
                _assert(RES_NEQ_FALSE_5FB798, SONG_MGR_C_5FB768, 1445);
            break;
        case 9:
            if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 58) )
                _assert(RES_NEQ_FALSE_5FB7D8, SONG_MGR_C_5FB7A8, 1449);
            if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 59) )
                _assert(RES_NEQ_FALSE_5FB818, SONG_MGR_C_5FB7E8, 1451);
            break;
        case 0x12:
            if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 59) )
                _assert(RES_NEQ_FALSE_5FB858, SONG_MGR_C_5FB828, 1455);
            break;
        default:
            break;
    }
    snd_InitInstrument_596DB2(snd_ProjData_707A8C, 0x1Eu, snd_SampData_64AE70, snd_SdirData_707ABC, snd_PoolData_707A90);
    if ( !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 89) )
        _assert(RES_NEQ_FALSE_5FB898, SONG_MGR_C_5FB868, 1464);
    return 1;
}

void __cdecl songMgr_Reset_488B55(char clearCurrent)
{
    int i; // [esp+0h] [ebp-4h]

    radar_TrackedMessageRadius_5F9A30 = 0.72250003f;
    songMgr_UnusedFlagA_64BEA4 = 0;
    songMgr_UnusedFlagC_64BEDC = 0;
    songMgr_UnusedFlagB_64BEAC = 0;
    if ( clearCurrent )
    {
        songMgr_NextSong_64C028.sid = 0xFFFFFFFFu;
        songMgr_CurrentSong_64BD88.sid = 0xFFFFFFFFu;
        songMgr_TransitionPending_64BD18 = 0;
    }
    songMgr_FadeOutActive_64BED8 = 0;
    songMgr_HasActiveSong_64BF3C = 0;
    songMgr_StateDirty_64BDAC = 0;
    songMgr_RestartPending_64BED4 = 0;
    songMgr_FadeOutSectionPending_64BE0C = 0;
    songMgr_BoxSongQueued_64BDE0 = 0;
    songMgr_NextSongPending_64C04C = 0;
    songMgr_BoxInfoPending_64BE98 = 0;
    songMgr_PageCacheCount_64BD1C = 0;
    songMgr_LoopMode_64BEA0 = 0;
    songMgr_FadeTimerActive_64C074 = 0;
    songMgr_FadeTimerSec_64BD80 = 0.0f;
    songMgr_LoopBarTarget_64BDD8 = 0;
    songMgr_AdvanceLogicEnabled_64BDE4 = 0;
    songMgr_AdvanceDirty_64BD20 = 0;
    songMgr_AdvanceActiveMirror_64BEA8 = 0;
    songMgr_AdvanceActive_64BE10 = 0;
    for ( i = 0; i < 8; ++i )
    {
        songMgr_PageCache_64BE18[i].key = -1;
        songMgr_PageCache_64BE18[i].age = 0;
    }
    songMgr_StackPtr_64C020 = 0;
    songMgr_SectionCounterBase_64BF38 = -1;
}

char __cdecl songMgr_Shutdown_488C9B(void)
{
    if ( songMgr_TransitionPending_64BD18 )
        snd_SongPageStopLocked_594A6A(songMgr_PendingSong_64BDB0.sid);
    snd_SongPageStopLocked_594A6A(songMgr_CurrentSong_64BD88.sid);
    audio_FreeSongs_45D624(-1);
    songMgr_Reset_488B55(1);
    return 1;
}

char __cdecl songMgr_BuildSongList_488CD7(void)
{
    songMgr_LoadSongTable_488CE3();
    return 1;
}

void __cdecl songMgr_LoadSongTable_488CE3(void)
{
    songMgr_SongLoadEntry *v0; // [esp+4h] [ebp-24h]
    int v1; // [esp+8h] [ebp-20h]
    songMgr_SongLoadEntry *m; // [esp+Ch] [ebp-1Ch]
    int16_t *n; // [esp+Ch] [ebp-1Ch]
    int *box; // [esp+10h] [ebp-18h]
    unsigned int i; // [esp+14h] [ebp-14h]
    signed int v6; // [esp+14h] [ebp-14h]
    int j; // [esp+14h] [ebp-14h]
    signed int k; // [esp+14h] [ebp-14h]
    signed int ii; // [esp+14h] [ebp-14h]
    songMgr_SongLoadEntry *push; // [esp+18h] [ebp-10h]
    signed int Size; // [esp+1Ch] [ebp-Ch]
    char *list; // [esp+20h] [ebp-8h]
    int v13; // [esp+24h] [ebp-4h]

    for ( Size = 0; (uint16_t)songMgr_SongTable_5FB4D0[Size].program != 0xFFFF; ++Size )
        ;
    if ( !Size )
        _assert(MAXSONGS_NEQ_ZERO_5FB8D8, SONG_MGR_C_5FB8A8, 1184);
    list = gsys_Malloc_5846F0(Size, 0);
    if ( !list )
        _assert(LIST_NEQ_NULL_5FB918, SONG_MGR_C_5FB8E8, 1186);
    memset(list, 0, Size);
    for ( i = 0; i < l3d_LevelData_704040->numBoxes; ++i )
    {
        if ( (*(l3d_LevelData_704040->boxes[i] + 13) & 0x80) != 0 )
        {
            box = l3d_LevelData_704040->boxes[i];
            if ( (unsigned int)box[15] >= (unsigned int)(Size + 2) )
                _assert(BOX_ENTERMUSIC_LT_MAXSONGS_PLUS_2_5FB958, SONG_MGR_C_5FB928, 1196);
            if ( box[15] >= 2u )
                list[box[15] - 2] = 1;
            if ( (unsigned int)box[16] >= (unsigned int)(Size + 2) )
                _assert(BOX_CHOICE1_LT_MAXSONGS_PLUS_2_5FB9A8, SONG_MGR_C_5FB978, 1199);
            if ( box[16] >= 2u )
                list[box[16] - 2] = 1;
            if ( (unsigned int)box[17] >= (unsigned int)(Size + 2) )
                _assert(BOX_FALLBACK_LT_MAXSONGS_PLUS_2_5FB9F4, SONG_MGR_C_5FB9C4, 1207);
            if ( box[17] >= 2u )
                list[box[17] - 2] = 1;
            if ( (unsigned int)box[18] >= (unsigned int)(Size + 2) )
                _assert(BOX_LEAVEMUSIC_LT_MAXSONGS_PLUS_2_5FBA40, SONG_MGR_C_5FBA10, 1210);
            if ( box[18] >= 2u )
                list[box[18] - 2] = 1;
        }
    }
    list[songMgr_FindSongIdxByLevelId_489104(game_levelId_704264)] = 1;
    v6 = 0;
    v13 = 0;
    while ( v6 < Size )
    {
        if ( list[v6] )
            ++v13;
        ++v6;
    }
    if ( v13 > 0 )
    {
        push = gsys_Malloc_5846F0(8 * v13 + 8, 0);
        if ( !push )
            _assert(PUSH_NEQ_NULL_5FBA90, SONG_MGR_C_5FBA60, 1229);
        push->priority = -1;
        push->next = -1;
        v1 = 1;
        for ( j = 0; j < v13 + 1; ++j )
            push[j].self = (int16_t)j;
        for ( k = 0; k < Size; ++k )
        {
            if ( list[k] )
            {
                v0 = &push[v1++];
                v0->priority = songMgr_SongTable_5FB4D0[k].priority;
                v0->program = songMgr_SongTable_5FB4D0[k].program;
                for ( m = push; m->next != -1 && push[m->next].priority <= v0->priority; m = &push[m->next] )
                    ;
                v0->next = m->next;
                m->next = v0->self;
            }
        }
        for ( n = &push->self; n[3] != -1; audio_SetInstrument_45D488(n[2]) )
            n = &push[n[3]].self;
        for ( ii = 0; ii < Size; ++ii )
        {
            if ( list[ii] && !audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, songMgr_SongTable_5FB4D0[ii].pageId) )
                _assert(RES_NEQ_FALSE_5FBAD0, SONG_MGR_C_5FBAA0, 1275);
        }
        gsys_free_584960(push);
    }
    gsys_free_584960(list);
}

int __cdecl songMgr_FindSongIdxByLevelId_489104(int levelId)
{
    int i; // [esp+0h] [ebp-4h]

    for ( i = 0; songMgr_SongTable_5FB4D0[i].pageId != songMgr_LevelSongIds_5FB600[levelId]; ++i )
        ;
    return i;
}

char __cdecl songMgr_RestartCurrentSong_489141(void)
{
    if ( !songMgr_Initialized_64BD24 )
        return 0;
    qmemcpy(&songMgr_PendingSong_64BDB0, &songMgr_StartSong_64BDE8, sizeof(songMgr_PendingSong_64BDB0));
    qmemcpy(&songMgr_CurSong_64BEB0, &songMgr_StartSong_64BDE8, sizeof(songMgr_CurSong_64BEB0));
    songMgr_DispatchTransition_48918E();
    songMgr_StartSong_64BDE8.sid = songMgr_CurrentSong_64BD88.sid;
    return 1;
}
