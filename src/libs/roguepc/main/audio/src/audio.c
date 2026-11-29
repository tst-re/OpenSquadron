/**
 * @file audio.c
 * @brief AUDIO module -- AudioGroup bring-up + 16-slot song cache.
 *
 * Faithful 1:1 port of audio.c (frontend audio):
 *   - audio_Init_45D2B0        bring up the AudioGroup + apply user volumes
 *   - audio_WaitAndFree_45D440 stop voices + free bank resources
 *   - audio_SetInstrument_45D488 switch the active instrument program
 *   - audio_LoadSong_45D4B4    load a song into the cache
 *   - audio_FreeSongs_45D624   free cache slot(s)
 *   - audio_GetSongData_45D6C0 look up a cached song
 *
 * The proj/pool/sdir/samp.SND bank pointers live in snd.lib (snd_init.c); this
 * module loads them via data_LoadRawData and hands them to snd_InitInstrument.
 *
 * The SOUND_*_SND resource-name strings are blanked in the decompiler export;
 * reconstructed here from the unpacked DATA archive
 * (resources/game/data/sound/{proj,pool,sdir,samp}.SND), matching the
 * "sound/<name>" lookup pattern audio_LoadSong uses for the per-song _SNG files.
 *
 * Original source file: audio.c
 */

#include <stdint.h>
#include <stdio.h>      /* sprintf */

#include "audio/audio.h"

#include "snd/snd.h"            /* snd_StopAll_592E45 / snd_PollMixer_593788 */
#include "snd/snd_registry.h"  /* snd_InitInstrument + snd_Proj/Pool/Sdir/Samp data */
#include "data/data.h"         /* data_LoadRawData_469060 */
#include "gsys/log.h"         /* gsys_ReportFatalAssert */
#include "gsys/memory.h"       /* gsys_Malloc_5846F0 / gsys_free_584960 */
#include "gsys/resource.h"     /* gsys_GetResourceLength / LoadResource / GetData / UnloadResource */

/* ------------------------------------------------------------------ */
/*  Cross-module edges resolved at the consuming exe.                   */
/* ------------------------------------------------------------------ */

/* Original _assert(msg, file, line); it can return, so execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* snd_SendCommand_5933DA now comes from <snd/snd.h> (included above). */

/* game module globals/functions (resolved at the exe; no audio->game project
 * edge, to avoid a cycle with the Stage-4 game->audio frontend call). */
extern void game_InitAudio_43BD11(void);
extern unsigned char game_CutsceneActive_7041CF;   /* level-loaded latch (unk_7041CF) */
extern int  game_DataResourceId_7051F0;        /* DATA archive resource id */

/* ------------------------------------------------------------------ */
/*  Resource-name strings (audio.c .rdata; blanked in export).          */
/* ------------------------------------------------------------------ */

/* The gsys resource archive sanitises '.' to '_' in entry names (verified by
 * dumping the 'data' package directory: box.HOB -> box_HOB, front.TXT ->
 * front_TXT, ...). So the sound bank entries are 'sound/proj_SND' etc. -- NOT
 * 'sound/proj.SND' (the earlier reconstruction used the filesystem path). */
static const char SOUND_PROJ_SND_5F55A4[] = "sound/proj_SND";
static const char SOUND_POOL_SND_5F55B4[] = "sound/pool_SND";
static const char SOUND_SDIR_SND_5F55C4[] = "sound/sdir_SND";
static const char SOUND_SAMP_SND_5F55D4[] = "sound/samp_SND";

/* ------------------------------------------------------------------ */
/*  Data tables.                                                        */
/* ------------------------------------------------------------------ */

/** Original: audio_Themes (0x5F4E50) -- song id -> resource basename. */
struct audio_theme audio_Themes_5F4E50[97] =
{
    {  6, "c1l1_theme" }, {  7, "c1l1_spc01" }, {  8, "c1l1_spc02" },
    {  9, "c1l1_prob1" }, { 10, "c1l1_prob2" }, { 11, "c1l2_theme" },
    { 12, "c1l2_spc01" }, { 13, "c1l3_theme" }, { 14, "c1l3_spc01" },
    { 15, "c1l4_theme" }, { 16, "c1l4_spc01" }, { 17, "c1l5_theme" },
    { 18, "c1l5_spc01" }, { 19, "c1l5_act01" }, { 20, "c1l5_act02" },
    { 21, "c2l1_theme" }, { 22, "c2l1_spc01" }, { 24, "c2l2_theme" },
    { 25, "c2l2_spc01" }, { 26, "c2l3_theme" }, { 27, "c2l3_spc01" },
    { 28, "c2l5_theme" }, { 30, "c3l1_theme" }, { 31, "c3l2_theme" },
    { 32, "c3l4_theme" }, { 33, "c3l4_spc01" }, { 34, "c3l5_theme" },
    { 35, "c3l5_spc01" }, { 36, "c4l1_theme" }, { 37, "c5l1_start" },
    { 38, "c5l1_1" },     { 39, "c5l1_2" },     { 40, "c5l1_3" },
    { 41, "c5l2_theme" }, { 42, "c5l2_spc01" }, { 43, "c5l3_theme" },
    { 47, "action01b" },  { 46, "action01" },   { 48, "action02" },
    { 49, "action04" },   { 50, "action05" },   { 51, "action06" },
    { 52, "action07" },   { 44, "silent01" },   { 45, "silent02" },
    { 96, "addtl" },      { 53, "jingle01" },   { 54, "jingle02" },
    { 55, "jingle03" },   { 56, "jingle04" },   { 57, "jingle05" },
    { 58, "jingle06" },   { 59, "jingle07" },   { 60, "jingle08" },
    { 97, "empty" },      { 61, "c1l1_cut1" },  { 62, "c1l2_cut1" },
    { 63, "c1l3_cut1" },  { 64, "c1l4_cut1" },  { 65, "c1l5_cut1" },
    { 66, "c2l1_cut1" },  { 67, "c2l2_cut1" },  { 68, "c2l3_cut1" },
    { 69, "c2l5_cut1" },  { 70, "c2l6_cut1" },  { 71, "c3l1_cut1" },
    { 72, "c3l2_cut1" },  { 73, "c3l3_cut1" },  { 74, "c3l4_cut1" },
    { 75, "c3l5_cut1" },  { 76, "c4l1_cut1" },  { 77, "c5l1_cut1" },
    { 78, "c5l2_cut1" },  { 79, "c5l3_cut1" },  { 80, "extr_cut1" },
    { 81, "cut_seq1" },   { 82, "cut_seq2" },   { 83, "cut_seq3" },
    { 84, "cut_seq4" },   { 85, "cut_seq5" },   { 86, "cut_seq6" },
    { 87, "cut_seq7" },   { 88, "cut_seq8" },   { 89, "cut_jing1" },
    { 90, "cut_jing2" },  { 92, "roguetheme" }, {  1, "roguetitle" },
    { 95, "imperial" },   {  2, "title" },      {  3, "hangar1" },
    {  4, "hangar2" },    {  5, "hangar3" },    {  0, "logo1" },
    { 94, "credits" },    { 93, "outro" },      { 91, "kasan1" },
    { -1, NULL }
};

/** Original: audio_SongTab (0x64ADF0) -- 16-slot loaded-song cache. */
struct audio_song_entry audio_SongTab_64ADF0[16];

/* ------------------------------------------------------------------ */
/*  audio_Init_45D2B0                                                   */
/* ------------------------------------------------------------------ */

void __cdecl audio_Init_45D2B0(void)
{
    int i;

    for (i = 0; i < 16; ++i)
        audio_SongTab_64ADF0[i].id = -1;
    snd_ProjData_707A8C = (snd_AudioGroupInstrument *)data_LoadRawData_469060(SOUND_PROJ_SND_5F55A4, 0);
    snd_PoolData_707A90 = (snd_AudioGroupPoolHeader *)data_LoadRawData_469060(SOUND_POOL_SND_5F55B4, 0);
    snd_SdirData_707ABC = (uint16_t *)data_LoadRawData_469060(SOUND_SDIR_SND_5F55C4, 0);
    if (!snd_SampData_64AE70)
        snd_SampData_64AE70 = data_LoadRawData_469060(SOUND_SAMP_SND_5F55D4, 32);
    snd_InitInstrument_596DB2(snd_ProjData_707A8C, 0x24u, snd_SampData_64AE70,
                              snd_SdirData_707ABC, snd_PoolData_707A90);
    snd_SendCommand_5933DA(0, 0, 0xFEu);
    snd_SendCommand_5933DA(0, 0, 0xFDu);
    game_InitAudio_43BD11();
}

/* ------------------------------------------------------------------ */
/*  audio_WaitAndFree_45D440                                            */
/* ------------------------------------------------------------------ */

void __cdecl audio_WaitAndFree_45D440(void)
{
    snd_StopAll_592E45();
    while (!(uint8_t)snd_PollMixer_593788())
        ;
    if (!game_CutsceneActive_7041CF) {
        gsys_free_584960(snd_ProjData_707A8C);
        gsys_free_584960(snd_PoolData_707A90);
        gsys_free_584960(snd_SdirData_707ABC);
    }
}

/* ------------------------------------------------------------------ */
/*  audio_SetInstrument_45D488                                          */
/* ------------------------------------------------------------------ */

int __cdecl audio_SetInstrument_45D488(uint16_t program)
{
    snd_InitInstrument_596DB2(snd_ProjData_707A8C, program, snd_SampData_64AE70,
                              snd_SdirData_707ABC, snd_PoolData_707A90);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  audio_LoadSong_45D4B4                                               */
/* ------------------------------------------------------------------ */

int __cdecl audio_LoadSong_45D4B4(int threadId, int songId)
{
    int          size;
    char         buffer[40];
    unsigned int handleIndex;
    int          j;
    int          i;

    for (i = 0; i < 16; ++i) {
        if (audio_SongTab_64ADF0[i].id == songId)
            return 1;
    }
    for (i = 0; i < 16; ++i) {
        if (audio_SongTab_64ADF0[i].id == -1) {
            for (j = 0; audio_Themes_5F4E50[j].id != -1; ++j) {
                if (audio_Themes_5F4E50[j].id == songId) {
                    sprintf(buffer, "sound/%s_SNG", audio_Themes_5F4E50[j].name);
                    size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, buffer);
                    audio_SongTab_64ADF0[i].song_data = gsys_Malloc_5846F0(size, 0);
                    if (!audio_SongTab_64ADF0[i].song_data)
                        _assert("song_tab[i].song_data != NULL",
                                "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\audio.c", 294);
                    handleIndex = gsys_LoadResource_586E60(threadId, 0, game_DataResourceId_7051F0, buffer, 0);
                    gsys_GetData_587500(threadId, 0, handleIndex, 0, size, audio_SongTab_64ADF0[i].song_data);
                    gsys_UnloadResource_5872D0(threadId, handleIndex);
                    audio_SongTab_64ADF0[i].id = songId;
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  audio_FreeSongs_45D624                                              */
/* ------------------------------------------------------------------ */

void __cdecl audio_FreeSongs_45D624(int songId)
{
    int i;
    int j;

    if (songId == -1) {
        for (i = 0; i < 16; ++i) {
            if (audio_SongTab_64ADF0[i].id != -1) {
                gsys_free_584960(audio_SongTab_64ADF0[i].song_data);
                audio_SongTab_64ADF0[i].id = -1;
            }
        }
    } else {
        for (j = 0; j < 16; ++j) {
            if (audio_SongTab_64ADF0[j].id == songId) {
                gsys_free_584960(audio_SongTab_64ADF0[j].song_data);
                audio_SongTab_64ADF0[j].id = -1;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  audio_GetSongData_45D6C0                                            */
/* ------------------------------------------------------------------ */

void *__cdecl audio_GetSongData_45D6C0(int songId)
{
    int i;

    for (i = 0; i < 16; ++i) {
        if (audio_SongTab_64ADF0[i].id == songId)
            return audio_SongTab_64ADF0[i].song_data;
    }
    return NULL;
}
