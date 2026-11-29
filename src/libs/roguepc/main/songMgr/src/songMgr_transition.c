/**
 * @file songMgr_transition.c
 * @brief songMgr page-transition dispatcher + 8-way LRU page cache +
 *        fade-out-and-reset.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 */
#include "internal/songMgr_internal.h"

void __cdecl songMgr_DispatchTransition_48918E(void)
{
    void *SongData_45D6C0; // eax
    void *v1; // eax
    void *v2; // eax
    int v3; // [esp+8h] [ebp-34h]
    unsigned __int8 v4; // [esp+Ch] [ebp-30h]
    snd_PageTransitionRequest req; // [esp+10h] [ebp-2Ch] BYREF
    songMgr_PageCacheSlot *slot; // [esp+38h] [ebp-4h]

    songMgr_AgeAllPages_48973F();
    if ( !songMgr_HasActiveSong_64BF3C )
    {
        if ( songMgr_PendingSong_64BDB0.sectionRef )
        {
            slot = songMgr_FindCachedPage_4896EA(songMgr_PendingSong_64BDB0.program, songMgr_PendingSong_64BDB0.pageId);
            if ( slot && snd_IsPageHandleValid_59471A(slot->handle) )
            {
                snd_PageContinueLocked_594C3E(slot->handle);
                snd_PageSetVolumeLocked_594EE1(
                    songMgr_PendingSong_64BDB0.sectionByte,
                    songMgr_PendingSong_64BDB0.ccRampMs2,
                    slot->handle,
                    0);
                songMgr_ReleasePageSlot_489933(slot);
            }
            else
            {
                if ( slot )
                    songMgr_ReleasePageSlot_489933(slot);
                songMgr_EvictOldestPage_48978B();
                SongData_45D6C0 = audio_GetSongData_45D6C0(songMgr_PendingSong_64BDB0.pageId);
                songMgr_PendingSong_64BDB0.sid = snd_StartSongPageLocked_597258(
                                                     songMgr_PendingSong_64BDB0.program,
                                                     songMgr_PendingSong_64BDB0.pageId,
                                                     SongData_45D6C0,
                                                     0);
                snd_SendCommand_5933DA(songMgr_PendingSong_64BDB0.sectionByte, 0, 0xFDu);
            }
            qmemcpy(&songMgr_CurrentSong_64BD88, &songMgr_PendingSong_64BDB0, sizeof(songMgr_CurrentSong_64BD88));
            songMgr_HasActiveSong_64BF3C = 1;
        }
        else
        {
            qmemcpy(&songMgr_CurrentSong_64BD88, &songMgr_PendingSong_64BDB0, sizeof(songMgr_CurrentSong_64BD88));
            songMgr_CurrentSong_64BD88.sid = 0xFFFFFFFFu;
        }
        return;
    }
    if ( !songMgr_PendingSong_64BDB0.sectionRef )
    {
        songMgr_TransitionPending_64BD18 = 1;
        songMgr_TransitionPhase_64C024 = 1;
        songMgr_PendingSong_64BDB0.sid = 0xFFFFFFFFu;
        snd_PageSetVolumeLocked_594EE1(0, songMgr_PendingSong_64BDB0.ccRampMs1, songMgr_CurrentSong_64BD88.sid, 1);
        return;
    }
    if ( !snd_IsPageHandleValid_59471A(songMgr_CurrentSong_64BD88.sid) )
    {
        slot = songMgr_FindCachedPage_4896EA(songMgr_PendingSong_64BDB0.program, songMgr_PendingSong_64BDB0.pageId);
        if ( songMgr_PendingSong_64BDB0.advFlag3 == 1 )
        {
            if ( slot )
            {
                if ( snd_IsPageHandleValid_59471A(slot->handle) )
                {
                    if ( slot->flag == 1 )
                        snd_PageSetTrackMuteLocked_594D10(slot->handle, 0xFFFFFFFFu, 0xFFFFFFFFu);
                    snd_PageContinueLocked_594C3E(slot->handle);
                    snd_PageSetVolumeLocked_594EE1(
                        songMgr_PendingSong_64BDB0.sectionByte,
                        songMgr_PendingSong_64BDB0.ccRampMs2,
                        slot->handle,
                        0);
                    songMgr_PendingSong_64BDB0.sid = slot->handle;
                    songMgr_ReleasePageSlot_489933(slot);
                }
                else
                {
                    songMgr_ReleasePageSlot_489933(slot);
                    songMgr_EvictOldestPage_48978B();
                    v1 = audio_GetSongData_45D6C0(songMgr_PendingSong_64BDB0.pageId);
                    songMgr_PendingSong_64BDB0.sid = snd_StartSongPageLocked_597258(
                                                         songMgr_PendingSong_64BDB0.program,
                                                         songMgr_PendingSong_64BDB0.pageId,
                                                         v1,
                                                         0);
                    snd_SendCommand_5933DA(songMgr_PendingSong_64BDB0.sectionByte, 0, 0xFDu);
                }
                goto LABEL_44;
            }
        }
        else if ( slot )
        {
            if ( snd_IsPageHandleValid_59471A(slot->handle) )
                snd_SongPageStopLocked_594A6A(slot->handle);
            songMgr_ReleasePageSlot_489933(slot);
        }
        songMgr_EvictOldestPage_48978B();
        v2 = audio_GetSongData_45D6C0(songMgr_PendingSong_64BDB0.pageId);
        songMgr_PendingSong_64BDB0.sid = snd_StartSongPageLocked_597258(
                                             songMgr_PendingSong_64BDB0.program,
                                             songMgr_PendingSong_64BDB0.pageId,
                                             v2,
                                             0);
        snd_SendCommand_5933DA(songMgr_PendingSong_64BDB0.sectionByte, 0, 0xFDu);
LABEL_44:
        qmemcpy(&songMgr_CurrentSong_64BD88, &songMgr_PendingSong_64BDB0, sizeof(songMgr_CurrentSong_64BD88));
        songMgr_TransitionPending_64BD18 = 0;
        songMgr_TransitionPhase_64C024 = 0;
        return;
    }
    if ( songMgr_PendingSong_64BDB0.advFlag1 )
        v3 = 0;
    else
        v3 = songMgr_PendingSong_64BDB0.advFlag2 != 0 ? 64 : 1;
    v4 = (unsigned __int8)v3;
    if ( songMgr_PendingSong_64BDB0.advFlag4 == 1 )
        v4 = (unsigned __int8)(v3 | 4);
    slot = songMgr_FindCachedPage_4896EA(songMgr_PendingSong_64BDB0.program, songMgr_PendingSong_64BDB0.pageId);
    if ( songMgr_PendingSong_64BDB0.advFlag3 == 1 )
    {
        if ( slot )
        {
            if ( snd_IsPageHandleValid_59471A(slot->handle) )
            {
                v4 |= 2u;
                req.inPageHandle = slot->handle;
                if ( slot->flag == 1 )
                    snd_PageSetTrackMuteLocked_594D10(slot->handle, 0xFFFFFFFFu, 0xFFFFFFFFu);
                songMgr_PendingSong_64BDB0.sid = slot->handle;
                songMgr_ReleasePageSlot_489933(slot);
            }
            else
            {
                songMgr_ReleasePageSlot_489933(slot);
                req.songData = audio_GetSongData_45D6C0(songMgr_PendingSong_64BDB0.pageId);
                req.program = songMgr_PendingSong_64BDB0.program;
                req.pageId = songMgr_PendingSong_64BDB0.pageId;
                songMgr_EvictOldestPage_48978B();
            }
            goto LABEL_29;
        }
    }
    else if ( slot )
    {
        snd_SongPageStopLocked_594A6A(slot->handle);
        songMgr_ReleasePageSlot_489933(slot);
    }
    req.songData = audio_GetSongData_45D6C0(songMgr_PendingSong_64BDB0.pageId);
    req.program = songMgr_PendingSong_64BDB0.program;
    req.pageId = songMgr_PendingSong_64BDB0.pageId;
    songMgr_EvictOldestPage_48978B();
LABEL_29:
    if ( !songMgr_PendingSong_64BDB0.advFlag1 )
    {
        songMgr_EvictOldestPage_48978B();
        songMgr_InsertCachedPage_489810(songMgr_PendingSong_64BDB0.advFlag2);
    }
    req.outPageHandle = songMgr_CurrentSong_64BD88.sid;
    req.outFadeTime = songMgr_PendingSong_64BDB0.ccRampMs1;
    req.inFadeTime = songMgr_PendingSong_64BDB0.ccRampMs2;
    req.inVolume = songMgr_PendingSong_64BDB0.sectionByte;
    req.crossFadeFlags = v4;
    songMgr_TransitionPending_64BD18 = 1;
    songMgr_TransitionPhase_64C024 = 0;
    snd_PageCrossFadeLocked_59538D(&req, &songMgr_PendingSong_64BDB0.sid);
}

songMgr_PageCacheSlot *__cdecl songMgr_FindCachedPage_4896EA(uint16_t program, uint16_t pageId)
{
    int i; // [esp+0h] [ebp-4h]

    for ( i = 0; i < 8; ++i )
    {
        if ( songMgr_PageCache_64BE18[i].key == (pageId | (program << 16)) )
            return &songMgr_PageCache_64BE18[i];
    }
    return 0;
}

void __cdecl songMgr_AgeAllPages_48973F(void)
{
    int i; // [esp+0h] [ebp-4h]

    for ( i = 0; i < 8; ++i )
    {
        if ( songMgr_PageCache_64BE18[i].key != -1 )
            ++songMgr_PageCache_64BE18[i].age;
    }
}

void __cdecl songMgr_EvictOldestPage_48978B(void)
{
    int v0; // [esp+0h] [ebp-Ch]
    unsigned int age; // [esp+4h] [ebp-8h]
    int v2; // [esp+8h] [ebp-4h]

    if ( songMgr_PageCacheCount_64BD1C == 8 )
    {
        v2 = 0;
        v0 = 0;
        age = 0;
        while ( v0 < 8 )
        {
            if ( songMgr_PageCache_64BE18[v0].age > age )
            {
                age = songMgr_PageCache_64BE18[v0].age;
                v2 = v0;
            }
            ++v0;
        }
        snd_SongPageStopLocked_594A6A(songMgr_PageCache_64BE18[v2].handle);
        songMgr_PageCache_64BE18[v2].key = -1;
    }
}

void __cdecl songMgr_InsertCachedPage_489810(char slotFlag)
{
    int i; // [esp+0h] [ebp-4h]
    int j; // [esp+0h] [ebp-4h]

    for ( i = 0; i < 8; ++i )
    {
        if ( songMgr_PageCache_64BE18[i].key == (songMgr_CurrentSong_64BD88.pageId | (songMgr_CurrentSong_64BD88.program << 16)) )
        {
            songMgr_PageCache_64BE18[i].key = songMgr_CurrentSong_64BD88.pageId | (songMgr_CurrentSong_64BD88.program << 16);
            songMgr_PageCache_64BE18[i].handle = songMgr_CurrentSong_64BD88.sid;
            songMgr_PageCache_64BE18[i].flag = (uint8_t)slotFlag;
            songMgr_PageCache_64BE18[i].age = 0;
            return;
        }
    }
    for ( j = 0; j < 8; ++j )
    {
        if ( songMgr_PageCache_64BE18[j].key == -1 )
        {
            songMgr_PageCache_64BE18[j].key = songMgr_CurrentSong_64BD88.pageId | (songMgr_CurrentSong_64BD88.program << 16);
            songMgr_PageCache_64BE18[j].handle = songMgr_CurrentSong_64BD88.sid;
            songMgr_PageCache_64BE18[j].flag = (uint8_t)slotFlag;
            songMgr_PageCache_64BE18[j].age = 0;
            return;
        }
    }
}

void __cdecl songMgr_ReleasePageSlot_489933(songMgr_PageCacheSlot *slot)
{
    slot->key = -1;
    slot->handle = 0;
    slot->age = 0;
    --songMgr_PageCacheCount_64BD1C;
}

void __cdecl songMgr_FadeOutAndReset_489961(float fadeSec)
{
    uint16_t v1; // ax
    unsigned int sid; // [esp-8h] [ebp-Ch]
    int i; // [esp+0h] [ebp-4h]

    for ( i = 0; i < 8; ++i )
    {
        if ( songMgr_PageCache_64BE18[i].key != -1 )
        {
            songMgr_PageCache_64BE18[i].key = -1;
            snd_SongPageStopLocked_594A6A(songMgr_PageCache_64BE18[i].handle);
        }
    }
    if ( songMgr_TransitionPending_64BD18 )
    {
        snd_SongPageStopLocked_594A6A(songMgr_CurrentSong_64BD88.sid);
        sid = songMgr_PendingSong_64BDB0.sid;
    }
    else
    {
        sid = songMgr_CurrentSong_64BD88.sid;
    }
    v1 = (uint16_t)(int64_t)((double)fadeSec * 1000.0);
    snd_PageSetVolumeLocked_594EE1(0, v1, sid, 1);
    songMgr_Reset_488B55(1);
}
