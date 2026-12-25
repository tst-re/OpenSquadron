/**
 * @file test_snd_data.c
 * @brief Data-level test of the sound library: renders every song, sound effect and speech entry of the player's game.
 *
 * The OsqGameExe environment variable names the game executable; without it the tests are skipped. The variable
 * OsqAudioReference names a reference file with the checksums of earlier renders. With it the tests compare every entry
 * and report where the sound starts to differ; without it they only check that every entry starts and, in a
 * Release build, ends (a Debug build renders only the first seconds). When
 * OsqAudioSave is set too, the tests write the reference file. scripts/check-audio.ps1 sets these variables;
 * docs/testing/snd.md describes the comparison and the reference file.
 *
 * The same entries are rendered again through osqaudio.dll. Songs and speech are compared with the same reference,
 * effects with the render of the library.
 */

/* fopen and getenv are used as in standard C; MSVC would otherwise ask for its _s variants. */
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/audio.h"
#include "data/data.h"
#include "gsys/file.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "gsys/thread.h"
#include "snd/snd_check.h"
#include "snd_internal.h"

#include "osqaudio.h"
#include "osqaudio_test_dll.h"
#include "snd_test_render.h"

/* As in the game. */
#define TEST_HEAP_BUDGET 0x4000000
#define TEST_CACHE_SIZE 5242880

/* Bytes after the end of every loaded file: the library reads up to 1024 bytes from the start of a speech stream, and
 * a few values past the end of a sample. */
#define TEST_FILE_PADDING 1024

/* Blocks of one checksum, about a second. */
#define TEST_BLOCKS_PER_CHECKSUM 50
#define TEST_MAX_CHECKSUMS 1024

/* A Debug build renders about ten times slower, so it covers only the start of long entries. */
#ifdef _DEBUG
#define TEST_CHECKSUM_LIMIT 10
#else
#define TEST_CHECKSUM_LIMIT TEST_MAX_CHECKSUMS
#endif

/* Length of a render after the loop of a song, and the longest decay, in blocks. */
#define TEST_BLOCKS_AFTER_LOOP 100
#define TEST_MAX_DECAY_BLOCKS 1000

/* The file c2l5_spc01_SNG is not in the song table of the game. Song record 29 has no file and follows the record of
 * c2l5_theme, as the other _spc01 songs follow their theme. Record 23 has no file either and is left out. */
#define TEST_EXTRA_SONG_ID 29
#define TEST_EXTRA_SONG_NAME "c2l5_spc01"
#define TEST_SONG_ID_WITHOUT_FILE 23

/* Longest render of an effect before it is stopped, about 15 s: many effects do not end on their own, and those that do
 * need less than 10 s. */
#define TEST_EFFECT_BLOCKS 750

/* Longest decay of a stopped effect, about 4 s. */
#define TEST_MAX_EFFECT_DECAY_BLOCKS 200

/* Volume group of the effects, and the volume the game gives it. */
#define TEST_EFFECT_VOLUME_GROUP 31
#define TEST_EFFECT_VOLUME 127

#define TEST_REFERENCE_HEADER "# OpenSquadron audio reference 1"

/* The rest of the game: audio.c is part of this program for its song table. */

unsigned char game_CutsceneActive_7041CF;
void game_InitAudio_43BD11(void);

void game_InitAudio_43BD11(void)
{
}

void *__cdecl data_LoadRawData_469060(const char *resourceName, int16_t allocFlags)
{
    (void)resourceName;
    (void)allocFlags;
    return NULL;
}

/* State of the test run */

static bool test_HaveGame;
static char test_DataFile[MAX_PATH];
static int test_Package;
static int test_PackageOffset;
static char test_ReferencePath[MAX_PATH];
static char *test_Reference; /* text of the reference file; NULL = nothing to compare with */
static FILE *test_NewReference;
static int test_ReferenceEntries;
static int test_Differences;

static snd_AudioGroup *test_Proj;
static snd_AudioGroupPoolHeader *test_Pool;
static uint16_t *test_Sdir;
static void *test_Samp;
static size_t test_ProjSize;
static size_t test_PoolSize;
static size_t test_SdirSize;
static size_t test_SampSize;

static struct test_osqaudio_dll test_Dll;

/* Game files */

static char *test_ReadFile(const char *path, long offset, long size, long padding)
{
    FILE *file = fopen(path, "rb");
    char *data;

    if (file == NULL)
    {
        return NULL;
    }

    if (size < 0)
    {
        fseek(file, 0, SEEK_END);
        size = ftell(file);
    }

    data = calloc(1, (size_t)size + (size_t)padding);

    if (data != NULL && (fseek(file, offset, SEEK_SET) != 0 || fread(data, 1, (size_t)size, file) != (size_t)size))
    {
        free(data);
        data = NULL;
    }

    fclose(file);

    return data;
}

/* Loads a file of the package "data" and gives its size in the package; the caller frees it. */
static void *test_LoadGameFileSized(const char *name, size_t *size)
{
    int package = test_Package;
    const struct gsys_resource_entry *entry = gsys_FindResource_586FF0(&package, name, 0);
    void *data;

    if (entry == NULL)
    {
        fail_msg("%s is not in DATA.DAT", name);
    }

    data = test_ReadFile(test_DataFile, test_PackageOffset + entry->data_offset, entry->data_size, TEST_FILE_PADDING);
    assert_non_null(data);
    *size = (size_t)entry->data_size;

    return data;
}

static void *test_LoadGameFile(const char *name)
{
    size_t size;

    return test_LoadGameFileSized(name, &size);
}

static bool test_OpenGame(const char *gameExe)
{
    static char directoryFile[] = "data.hdr";
    static char resourceFile[] = "data.dat";
    char folder[MAX_PATH];
    char path[MAX_PATH];
    char *slash;
    struct gsys_resource_dictionary *directory;

    snprintf(folder, sizeof(folder), "%s", gameExe);
    slash = strrchr(folder, '\\');
    slash = slash != NULL ? slash : strrchr(folder, '/');

    if (slash == NULL)
    {
        return false;
    }

    *slash = '\0';
    strncat(folder, "\\DATA\\OUT", sizeof(folder) - strlen(folder) - 1);
    snprintf(test_DataFile, sizeof(test_DataFile), "%s\\%s", folder, resourceFile);

    /* The package "data" is the first one in the directory. */
    snprintf(path, sizeof(path), "%s\\%s", folder, directoryFile);
    directory = (struct gsys_resource_dictionary *)test_ReadFile(path, 0, sizeof(*directory), 0);

    if (directory == NULL || strcmp(directory->name, "data") != 0)
    {
        free(directory);
        return false;
    }

    test_PackageOffset = directory->data_offset;
    free(directory);

    gsys_InitializeMemoryManager_5845B0(TEST_HEAP_BUDGET);
    gsys_InitializeThreadManager_588760();
    gsys_InitializeFileSystem_5891A0(folder);

    if (!gsys_SetupPCResourceManager_586A00(TEST_CACHE_SIZE, 0, directoryFile, resourceFile))
    {
        return false;
    }

    test_Package = gsys_RegisterResource_586B90("data");

    return test_Package >= 0;
}

/* Reference file: one line for each entry with its kind, id, name, length in blocks and checksums. */

static bool test_OpenReference(void)
{
    const char *path = getenv("OsqAudioReference");
    const char *save = getenv("OsqAudioSave");

    if (path == NULL || path[0] == '\0')
    {
        return true;
    }

    snprintf(test_ReferencePath, sizeof(test_ReferencePath), "%s", path);

    if (save == NULL || save[0] == '\0')
    {
        test_Reference = test_ReadFile(path, 0, -1, 1);

        if (test_Reference == NULL)
        {
            print_error("The reference file %s cannot be read. Save one first.\n", path);
            return false;
        }

        if (strncmp(test_Reference, TEST_REFERENCE_HEADER, strlen(TEST_REFERENCE_HEADER)) != 0)
        {
            print_error("%s is not a reference file of this test.\n", path);
            return false;
        }

        return true;
    }

#ifdef _DEBUG
    print_error("A Debug build renders only the start of the entries. Save the reference with a Release build.\n");
    return false;
#else
    char newPath[MAX_PATH + 8];

    snprintf(newPath, sizeof(newPath), "%s.new", path);
    test_NewReference = fopen(newPath, "w");

    if (test_NewReference == NULL)
    {
        print_error("%s cannot be written.\n", newPath);
        return false;
    }

    fprintf(test_NewReference, "%s\n", TEST_REFERENCE_HEADER);
    return true;
#endif
}

/* A render: its length and the checksum of every second (FNV-1a). */
struct test_render
{
    int blocks;
    uint32_t checksums[TEST_MAX_CHECKSUMS];
    bool audible;
};

static bool test_IsFull(const struct test_render *render)
{
    return render->blocks >= TEST_CHECKSUM_LIMIT * TEST_BLOCKS_PER_CHECKSUM;
}

static void test_AddBlock(struct test_render *render, const int16_t *block)
{
    uint32_t *checksum = &render->checksums[render->blocks / TEST_BLOCKS_PER_CHECKSUM];
    int i;

    assert_false(test_IsFull(render));

    if (render->blocks % TEST_BLOCKS_PER_CHECKSUM == 0)
    {
        *checksum = 2166136261u;
    }

    for (i = 0; i < snd_test_BlockFrames() * SND_TEST_CHANNELS; ++i)
    {
        *checksum = (*checksum ^ (uint8_t)block[i]) * 16777619u;
        *checksum = (*checksum ^ (uint8_t)((uint16_t)block[i] >> 8)) * 16777619u;
        render->audible = render->audible || block[i] != 0;
    }

    ++render->blocks;
}

static void test_RenderBlock(struct test_render *render)
{
    const int16_t *block = snd_test_RenderBlock();

    assert_non_null(block);
    test_AddBlock(render, block);
}

/* Mixes on until the last voice has faded out. */
static void test_RenderDecay(struct test_render *render)
{
    int blocks;

    for (blocks = 0; snd_test_AnyVoiceActive() && !test_IsFull(render); ++blocks)
    {
        assert_int_in_range(blocks, 0, TEST_MAX_DECAY_BLOCKS);
        test_RenderBlock(render);
    }
}

static int test_ChecksumCount(int blocks)
{
    return (blocks + TEST_BLOCKS_PER_CHECKSUM - 1) / TEST_BLOCKS_PER_CHECKSUM;
}

static void test_SaveRender(const char *kind, int id, const char *name, const struct test_render *render)
{
    int i;

    fprintf(test_NewReference, "%s %d %s %d", kind, id, name, render->blocks);

    for (i = 0; i < test_ChecksumCount(render->blocks); ++i)
    {
        fprintf(test_NewReference, " %08x", render->checksums[i]);
    }

    fprintf(test_NewReference, "\n");
}

static void test_CompareRender(const char *kind, int id, const char *name, const struct test_render *render)
{
    const double secondsPerBlock = (double)snd_test_BlockFrames() / snd_test_GameSettings.frequency;
    char start[64];
    const char *line;
    char *text;
    long blocks;
    int i;

    snprintf(start, sizeof(start), "\n%s %d %s ", kind, id, name);
    line = strstr(test_Reference, start);

    if (line == NULL)
    {
        print_error("%s %d (%s): not in the reference\n", kind, id, name);
        ++test_Differences;
        return;
    }

    blocks = strtol(line + strlen(start), &text, 10);

    for (i = 0; i < test_ChecksumCount(render->blocks) && i < test_ChecksumCount(blocks); ++i)
    {
        /* A render that was cut short ends with a full section of 50 blocks, so all its checksums can be compared. */
        if (strtoul(text, &text, 16) != render->checksums[i])
        {
            print_error("%s %d (%s): different from %.1f s on\n", kind, id, name,
                        i * TEST_BLOCKS_PER_CHECKSUM * secondsPerBlock);
            ++test_Differences;
            return;
        }
    }

    if (test_IsFull(render) ? blocks < render->blocks : blocks != render->blocks)
    {
        print_error("%s %d (%s): %.1f s long, %.1f s in the reference\n", kind, id, name,
                    render->blocks * secondsPerBlock, blocks * secondsPerBlock);
        ++test_Differences;
    }
}

static void test_FinishRender(const char *kind, int id, const char *name, const struct test_render *render)
{
#ifndef _DEBUG
    /* No entry of the game is that long: the song or the stream does not end. */
    if (test_IsFull(render))
    {
        fail_msg("%s %d (%s) does not end", kind, id, name);
    }
#endif

    ++test_ReferenceEntries;

    if (test_NewReference != NULL)
    {
        test_SaveRender(kind, id, name, render);
    }
    else if (test_Reference != NULL)
    {
        test_CompareRender(kind, id, name, render);
    }
}

/* Number of entries of this kind in the reference. */
static int test_CountReferenceEntries(const char *kind)
{
    char start[16];
    const char *line;
    int count = 0;

    snprintf(start, sizeof(start), "\n%s ", kind);

    for (line = strstr(test_Reference, start); line != NULL; line = strstr(line + 1, start))
    {
        ++count;
    }

    return count;
}

/* Checks that the reference holds no entries of this kind that were not rendered. */
static void test_CheckEntryCount(const char *kind, int rendered)
{
    if (test_Reference != NULL)
    {
        assert_int_equal(rendered, test_CountReferenceEntries(kind));
    }
}

static int test_Setup(void **state)
{
    const char *gameExe = getenv("OsqGameExe");

    (void)state;

    if (gameExe == NULL || gameExe[0] == '\0')
    {
        return 0;
    }

    if (!test_OpenGame(gameExe))
    {
        print_error("DATA\\OUT\\DATA.HDR and DATA.DAT next to %s cannot be read.\n", gameExe);
        return -1;
    }

    if (!test_OpenReference())
    {
        return -1;
    }

    test_HaveGame = true;
    test_Proj = test_LoadGameFileSized("sound/proj_SND", &test_ProjSize);
    test_Pool = test_LoadGameFileSized("sound/pool_SND", &test_PoolSize);
    test_Sdir = test_LoadGameFileSized("sound/sdir_SND", &test_SdirSize);
    test_Samp = test_LoadGameFileSized("sound/samp_SND", &test_SampSize);

    return 0;
}

static int test_Teardown(void **state)
{
    (void)state;
    free(test_Proj);
    free(test_Pool);
    free(test_Sdir);
    free(test_Samp);
    free(test_Reference);

    return 0;
}

static void test_SkipWithoutGame(void)
{
    if (!test_HaveGame)
    {
        skip();
    }
}

/* Songs */

static const char *test_SongName(int songId)
{
    const struct audio_theme *theme;

    for (theme = audio_Themes_5F4E50; theme->id != -1; ++theme)
    {
        if (theme->id == songId)
        {
            return theme->name;
        }
    }

    return songId == TEST_EXTRA_SONG_ID ? TEST_EXTRA_SONG_NAME : NULL;
}

/* Renders one pass of a song, the start of the next one if it loops, and the decay. */
static void test_RenderSong(struct test_render *render, uint16_t groupId, uint16_t songId, void *song)
{
    unsigned int page;
    int slot;

    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_int_equal(snd_InitInstrument_596DB2(test_Proj, groupId, test_Samp, test_Sdir, test_Pool), 1);
    page = snd_StartSongPageLocked_597258(groupId, songId, song, NULL);
    assert_int_not_equal(page, 0xFFFFFFFFu);
    snd_PageSetVolumeLocked_594EE1(127, 0, page, 0);
    slot = snd_FindPageSlotByHandle_5946B1(page);
    assert_int_in_range(slot, 0, 7);

    while (snd_SongPagePool_7C3BE0[slot].pageActive && snd_PageGetLoopCount_594668(page) == 0 && !test_IsFull(render))
    {
        test_RenderBlock(render);
    }

    if (snd_SongPagePool_7C3BE0[slot].pageActive)
    {
        int blocks;

        for (blocks = 0; blocks < TEST_BLOCKS_AFTER_LOOP && !test_IsFull(render); ++blocks)
        {
            test_RenderBlock(render);
        }

        snd_SongPageStopLocked_594A6A(page);
    }

    test_RenderDecay(render);
    snd_test_Stop();
}

/* What a test does with a song of the game. */
typedef void (*test_song_visitor)(uint16_t groupId, uint16_t songId, const char *name, void *song, size_t size);

/* Loads every song and passes it to the visitor. */
static void test_VisitSongs(test_song_visitor visit)
{
    const snd_AudioGroup *group;
    const int tableSongs = sizeof(audio_Themes_5F4E50) / sizeof(audio_Themes_5F4E50[0]) - 1;
    int songs = 0;

    /* The offsets of a group count from byte 8 of its record. */
    for (group = test_Proj; group->nextOffset != -1;
         group = (const snd_AudioGroup *)((const char *)group + group->nextOffset))
    {
        const snd_SongPageBlockRecord *record =
            (const snd_SongPageBlockRecord *)((const char *)&group->programsOffset + group->songRecordsOffset);

        if (group->groupType != 0)
        {
            continue;
        }

        for (; record->pageId != 0xFFFF; ++record)
        {
            const char *name = test_SongName(record->pageId);
            char path[64];
            size_t size;
            void *song;

            if (name == NULL)
            {
                assert_int_equal(record->pageId, TEST_SONG_ID_WITHOUT_FILE);
                continue;
            }

            snprintf(path, sizeof(path), "sound/%s_SNG", name);
            song = test_LoadGameFileSized(path, &size);
            visit(group->groupId, record->pageId, name, song, size);
            free(song);
            ++songs;
        }
    }

    print_message("%d songs\n", songs);

    /* Every song of the table (without its end mark) has a record, and so does the extra one. */
    assert_int_equal(songs, tableSongs + 1);
    test_CheckEntryCount("song", songs);
}

static struct test_render test_Render;
static int test_AudibleSongs;

static void test_VisitSong(uint16_t groupId, uint16_t songId, const char *name, void *song, size_t size)
{
    (void)size;
    memset(&test_Render, 0, sizeof(test_Render));
    test_RenderSong(&test_Render, groupId, songId, song);
    test_FinishRender("song", songId, name, &test_Render);
    test_AudibleSongs += test_Render.audible;
}

static void test_snd_data_songs_match_the_reference(void **state)
{
    int differences = test_Differences;

    (void)state;
    test_SkipWithoutGame();
    test_VisitSongs(test_VisitSong);
    assert_true(test_AudibleSongs > 0);
    assert_int_equal(test_Differences, differences);
}

/* Checks (snd/snd_check.h) */

static void test_ExpectAllowed(const char *name, const char *error)
{
    if (error != NULL)
    {
        fail_msg("%s is refused: %s", name, error);
    }
}

static void test_CheckSongFile(const char *name)
{
    char path[64];
    size_t size;
    void *song;

    snprintf(path, sizeof(path), "sound/%s_SNG", name);
    song = test_LoadGameFileSized(path, &size);
    test_ExpectAllowed(path, snd_CheckSong(song, size));
    free(song);
}

/* The checks get the sizes of the files. Only the sample data needs its padding: 8 instead of 11 values follow the last
 * sample. */
static void test_snd_data_files_pass_the_checks(void **state)
{
    const struct audio_theme *theme;
    size_t sizes[4];
    size_t size;
    void *files[4];
    void *file;
    int songs = 0;
    int i;

    (void)state;
    test_SkipWithoutGame();

    files[0] = test_LoadGameFileSized("sound/proj_SND", &sizes[0]);
    files[1] = test_LoadGameFileSized("sound/pool_SND", &sizes[1]);
    files[2] = test_LoadGameFileSized("sound/sdir_SND", &sizes[2]);
    files[3] = test_LoadGameFileSized("sound/samp_SND", &sizes[3]);
    test_ExpectAllowed("proj_SND", snd_CheckProj(files[0], sizes[0]));
    test_ExpectAllowed("pool_SND", snd_CheckPool(files[1], sizes[1]));
    assert_non_null(snd_CheckSamples(files[2], sizes[2], sizes[3]));
    test_ExpectAllowed("sdir_SND", snd_CheckSamples(files[2], sizes[2], sizes[3] + SND_SAMPLE_PADDING));

    for (i = 0; i < 4; ++i)
    {
        free(files[i]);
    }

    file = test_LoadGameFileSized("speech", &size);
    test_ExpectAllowed("speech", snd_CheckSpeech(file, size));
    free(file);

    for (theme = audio_Themes_5F4E50; theme->id != -1; ++theme, ++songs)
    {
        test_CheckSongFile(theme->name);
    }

    test_CheckSongFile(TEST_EXTRA_SONG_NAME);
    ++songs;
    print_message("%d songs checked\n", songs);
    assert_int_equal(songs, sizeof(audio_Themes_5F4E50) / sizeof(audio_Themes_5F4E50[0]));
}

/* Speech */

static void test_RenderSpeech(struct test_render *render, unsigned int index, void *bank)
{
    void *stream;

    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_true(snd_test_StartSpeech(bank));
    /* Full volume, center, no reverb. */
    stream = snd_StreamCodecOpen_59D0B0(index, 0, 0xFF, 127, 64, 0, 0);
    assert_ptr_not_equal(stream, (void *)-1);

    while (snd_IsSoundActive_59D527(stream) && !test_IsFull(render))
    {
        test_RenderBlock(render);
    }

    test_RenderDecay(render);
    assert_true(snd_test_StopSpeech());
    snd_test_Stop();
}

static void test_snd_data_speech_matches_the_reference(void **state)
{
    static struct test_render render;
    int differences = test_Differences;
    unsigned int count;
    unsigned int i;
    void *bank;

    (void)state;
    test_SkipWithoutGame();

    bank = test_LoadGameFile("speech");
    count = snd_BSwap32_59D273(*(const uint32_t *)bank);
    assert_uint_in_range(count, 1, 10000);

    for (i = 0; i < count; ++i)
    {
        memset(&render, 0, sizeof(render));
        test_RenderSpeech(&render, i, bank);
        assert_true(render.audible);
        test_FinishRender("speech", (int)i, "-", &render);
    }

    free(bank);
    print_message("%u speech entries\n", count);
    test_CheckEntryCount("speech", (int)count);
    assert_int_equal(test_Differences, differences);
}

/* The same entries through osqaudio.dll */

/* Opens the DLL and gives it the group files with the sizes they have in the game. */
static void test_OpenDll(void)
{
    const char *problem = NULL;
    uint32_t blockFrames = 0;

    assert_true(test_osqaudio_Load(&test_Dll));
    assert_int_equal(test_Dll.open((uint32_t)snd_test_GameSettings.frequency, &blockFrames), OSQAUDIO_OK);
    assert_int_equal(blockFrames, snd_test_BlockFrames());

    if (test_Dll.loadGroups(test_Proj, (uint32_t)test_ProjSize, test_Pool, (uint32_t)test_PoolSize, test_Sdir,
                            (uint32_t)test_SdirSize, test_Samp, (uint32_t)test_SampSize, &problem) != OSQAUDIO_OK)
    {
        fail_msg("the groups are refused: %s", problem != NULL ? problem : "-");
    }
}

static int test_CloseDll(void **state)
{
    (void)state;

    if (test_Dll.module == NULL)
    {
        return 0;
    }

    return test_Dll.close() == OSQAUDIO_OK && test_osqaudio_Free(&test_Dll) ? 0 : -1;
}

static uint32_t test_DllState(void)
{
    uint32_t soundState = OSQAUDIO_STATE_STOPPED;

    assert_int_equal(test_Dll.getStatus(&soundState, NULL), OSQAUDIO_OK);

    return soundState;
}

static uint32_t test_DllLoopCount(void)
{
    uint32_t soundState;
    uint32_t loopCount = 0;

    assert_int_equal(test_Dll.getStatus(&soundState, &loopCount), OSQAUDIO_OK);

    return loopCount;
}

static void test_RenderDllBlock(struct test_render *render)
{
    static int16_t block[SND_TEST_MAX_BLOCK_FRAMES * SND_TEST_CHANNELS];

    assert_int_equal(test_Dll.render(block, (uint32_t)snd_test_BlockFrames()), OSQAUDIO_OK);
    test_AddBlock(render, block);
}

/* Mixes until the state is another one. */
static void test_RenderDllWhile(struct test_render *render, uint32_t soundState)
{
    while (test_DllState() == soundState && !test_IsFull(render))
    {
        test_RenderDllBlock(render);
    }
}

static void test_CompareDllRender(const char *kind, int id, const char *name)
{
    if (test_Reference != NULL)
    {
        test_CompareRender(kind, id, name, &test_Render);
    }
}

/* Renders a song as test_RenderSong does, and once more without the loop. */
static void test_VisitSongWithDll(uint16_t groupId, uint16_t songId, const char *name, void *song, size_t size)
{
    int blocks;

    memset(&test_Render, 0, sizeof(test_Render));
    assert_int_equal(test_Dll.startSong(groupId, songId, song, (uint32_t)size, 1, NULL), OSQAUDIO_OK);

    while (test_DllState() == OSQAUDIO_STATE_PLAYING && test_DllLoopCount() == 0 && !test_IsFull(&test_Render))
    {
        test_RenderDllBlock(&test_Render);
    }

    if (test_DllState() == OSQAUDIO_STATE_PLAYING)
    {
        for (blocks = 0; blocks < TEST_BLOCKS_AFTER_LOOP && !test_IsFull(&test_Render); ++blocks)
        {
            test_RenderDllBlock(&test_Render);
        }

        assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    }

    test_RenderDllWhile(&test_Render, OSQAUDIO_STATE_DECAYING);
    test_CompareDllRender("song", songId, name);

    memset(&test_Render, 0, sizeof(test_Render));
    assert_int_equal(test_Dll.startSong(groupId, songId, song, (uint32_t)size, 0, NULL), OSQAUDIO_OK);
    test_RenderDllWhile(&test_Render, OSQAUDIO_STATE_PLAYING);
    assert_int_equal(test_DllLoopCount(), 0);
    blocks = test_Render.blocks;
    test_RenderDllWhile(&test_Render, OSQAUDIO_STATE_DECAYING);

    if (!test_IsFull(&test_Render) && test_Render.blocks - blocks > TEST_MAX_DECAY_BLOCKS)
    {
        fail_msg("song %d (%s) fades out for %d blocks", songId, name, test_Render.blocks - blocks);
    }

#ifndef _DEBUG
    if (test_IsFull(&test_Render))
    {
        fail_msg("song %d (%s) does not end without its loop", songId, name);
    }
#endif
}

static void test_snd_data_songs_of_the_dll_match_the_reference(void **state)
{
    int differences = test_Differences;

    (void)state;
    test_SkipWithoutGame();
    test_OpenDll();
    test_VisitSongs(test_VisitSongWithDll);
    assert_int_equal(test_Differences, differences);
}

static void test_snd_data_speech_of_the_dll_matches_the_reference(void **state)
{
    int differences = test_Differences;
    uint32_t count = 0;
    uint32_t i;
    size_t size;
    void *bank;

    (void)state;
    test_SkipWithoutGame();
    test_OpenDll();
    bank = test_LoadGameFileSized("speech", &size);
    assert_int_equal(test_Dll.loadSpeech(bank, (uint32_t)size, &count, NULL), OSQAUDIO_OK);
    free(bank);
    assert_uint_in_range(count, 1, 10000);

    for (i = 0; i < count; ++i)
    {
        memset(&test_Render, 0, sizeof(test_Render));
        assert_int_equal(test_Dll.startSpeech(i), OSQAUDIO_OK);
        test_RenderDllWhile(&test_Render, OSQAUDIO_STATE_PLAYING);
        test_RenderDllWhile(&test_Render, OSQAUDIO_STATE_DECAYING);
        test_CompareDllRender("speech", (int)i, "-");
    }

    print_message("%u speech entries\n", count);
    test_CheckEntryCount("speech", (int)count);
    assert_int_equal(test_Differences, differences);
}

/* Sound effects */

/* The library as in the state of osqaudio_GetStatus. */
static uint32_t test_LibraryEffectState(unsigned int voice)
{
    if (snd_ValidateVid_58EE9C(voice) != -1)
    {
        return OSQAUDIO_STATE_PLAYING;
    }

    return snd_test_AnyVoiceActive() ? OSQAUDIO_STATE_DECAYING : OSQAUDIO_STATE_STOPPED;
}

/* Renders an effect until it ends. After TEST_EFFECT_BLOCKS it is stopped as osqaudio_Stop does. */
static void test_RenderEffect(struct test_render *render, uint16_t groupId, uint16_t effectId)
{
    unsigned int voice;
    int decay = 0;

    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_int_equal(snd_InitInstrument_596DB2(test_Proj, groupId, test_Samp, test_Sdir, test_Pool), 1);

    /* Without a fade, which would take away the first block. */
    snd_CcRamps_7D7E80[TEST_EFFECT_VOLUME_GROUP].currentValue = TEST_EFFECT_VOLUME << 16;

    /* Volume and pan of the effect table. */
    voice = (unsigned int)snd_KeyOnPageLocked_58EE59((int16_t)effectId, 255, 255);
    assert_int_not_equal(voice, -1);

    while (test_LibraryEffectState(voice) != OSQAUDIO_STATE_STOPPED && !test_IsFull(render))
    {
        if (render->blocks == TEST_EFFECT_BLOCKS)
        {
            if (test_LibraryEffectState(voice) == OSQAUDIO_STATE_PLAYING)
            {
                snd_BroadcastKeyOffLocked_58F878(voice);
            }
            else
            {
                snd_StopAll_592E45();
            }
        }

        decay += render->blocks >= TEST_EFFECT_BLOCKS;
        assert_int_in_range(decay, 0, TEST_MAX_EFFECT_DECAY_BLOCKS);
        test_RenderBlock(render);
    }

    snd_test_Stop();
}

static void test_RenderDllEffect(struct test_render *render, uint16_t groupId, uint16_t effectId)
{
    assert_int_equal(test_Dll.startEffect(groupId, effectId, OSQAUDIO_DEFAULT, OSQAUDIO_DEFAULT), OSQAUDIO_OK);

    while (test_DllState() != OSQAUDIO_STATE_STOPPED && !test_IsFull(render) &&
           render->blocks < TEST_EFFECT_BLOCKS + TEST_MAX_EFFECT_DECAY_BLOCKS)
    {
        if (render->blocks == TEST_EFFECT_BLOCKS)
        {
            assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
        }

        test_RenderDllBlock(render);
    }
}

/* A reference may have only songs and speech. */
static bool test_ReferenceLacksEffects(void)
{
    return test_Reference != NULL && test_CountReferenceEntries("effect") == 0;
}

static void test_VisitEffect(uint16_t groupId, uint16_t effectId, bool compare)
{
    static struct test_render dllRender;

    memset(&test_Render, 0, sizeof(test_Render));
    test_RenderEffect(&test_Render, groupId, effectId);

    if (!test_Render.audible)
    {
        fail_msg("effect %u is silent", effectId);
    }

    if (compare)
    {
        test_FinishRender("effect", effectId, "-", &test_Render);
    }

    memset(&dllRender, 0, sizeof(dllRender));
    test_RenderDllEffect(&dllRender, groupId, effectId);

    if (memcmp(&dllRender, &test_Render, sizeof(dllRender)) != 0)
    {
        print_error("effect %u: osqaudio.dll sounds different from the library\n", effectId);
        ++test_Differences;
    }
}

static void test_snd_data_effects_match_the_reference_and_the_dll(void **state)
{
    const snd_AudioGroup *group;
    int differences = test_Differences;
    int effects = 0;
    bool compare;

    (void)state;
    test_SkipWithoutGame();
    test_OpenDll();
    compare = !test_ReferenceLacksEffects();

    for (group = test_Proj; group->nextOffset != -1;
         group = (const snd_AudioGroup *)((const char *)group + group->nextOffset))
    {
        /* The number of effects, then their records. */
        const uint16_t *table =
            (const uint16_t *)((const char *)&group->programsOffset + group->melodicOrEffectTableOffset);
        const snd_SongPageRecord *record = (const snd_SongPageRecord *)(table + 2);
        int i;

        for (i = 0; group->groupType == 1 && i < table[0]; ++i)
        {
            test_VisitEffect(group->groupId, record[i].fxId, compare);
            ++effects;
        }
    }

    print_message("%d effects\n", effects);
    assert_int_not_equal(effects, 0);

    if (compare)
    {
        test_CheckEntryCount("effect", effects);
    }
    else
    {
        print_message("The reference has no effects: only the library and osqaudio.dll were compared.\n");
    }

    assert_int_equal(test_Differences, differences);
}

int main(void)
{
    const struct CMUnitTest snd_data_tests[] = {
        cmocka_unit_test(test_snd_data_files_pass_the_checks),
        cmocka_unit_test(test_snd_data_songs_match_the_reference),
        cmocka_unit_test(test_snd_data_speech_matches_the_reference),
        cmocka_unit_test_teardown(test_snd_data_songs_of_the_dll_match_the_reference, test_CloseDll),
        cmocka_unit_test_teardown(test_snd_data_speech_of_the_dll_matches_the_reference, test_CloseDll),
        cmocka_unit_test_teardown(test_snd_data_effects_match_the_reference_and_the_dll, test_CloseDll),
    };
    int failed = cmocka_run_group_tests(snd_data_tests, test_Setup, test_Teardown);

    /* The new reference replaces the old one only after a run without errors. */
    if (test_NewReference != NULL)
    {
        char newPath[MAX_PATH + 8];
        bool written = fclose(test_NewReference) == 0;

        snprintf(newPath, sizeof(newPath), "%s.new", test_ReferencePath);

        if (failed != 0 || !written || !MoveFileExA(newPath, test_ReferencePath, MOVEFILE_REPLACE_EXISTING))
        {
            print_error("The reference was not saved.\n");
            DeleteFileA(newPath);
            return 1;
        }

        print_message("Saved %d entries to %s\n", test_ReferenceEntries, test_ReferencePath);
    }

    return failed;
}
