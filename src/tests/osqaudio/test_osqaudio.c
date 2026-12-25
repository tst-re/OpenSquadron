/**
 * @file test_osqaudio.c
 * @brief Tests of osqaudio: the DLL as a tool loads it, and its source linked into the test.
 *
 * The DLL has a sound library of its own, so its sounds can be compared with those the library linked into this program
 * makes with the output of the snd tests. Tests that need to look into the library, or to disturb it, run on osqaudio.c
 * linked into this program.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <float.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "osqaudio.h"

#include "snd/snd.h"
#include "snd/snd_output.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"
#include "snd_internal.h"

#include "osqaudio_test_dll.h"
#include "snd_test_files.h"
#include "snd_test_render.h"

/* Block length at 22050 Hz, in frames. */
#define TEST_BLOCK_FRAMES 432
#define TEST_BLOCK_VALUES (TEST_BLOCK_FRAMES * OSQAUDIO_CHANNELS)

/* Two seconds: one pass of the song and the start of the next one, a whole effect, a whole recording. */
#define TEST_SONG_BLOCKS 100

/* No sound of the test files lasts that long, unless it loops. */
#define TEST_MAX_BLOCKS 200

/* Longest time from a stop to silence: 40 ms of release, or the end of a speech stream, and the steps around it. */
#define TEST_STOP_BLOCKS 6

/* The macro of the effect in pool_SND: its second operation, a wait, and the time in it. */
#define TEST_EFFECT_WAIT 0x48
#define TEST_EFFECT_WAIT_TIME 0x4E

/* The effect in proj_SND: its object. */
#define TEST_EFFECT_OBJECT 0x106

#define TEST_MCW_X87 (_MCW_EM | _MCW_PC | _MCW_RC)

/* The DLL */

static struct test_osqaudio_dll test_Dll;

static int test_StopGroup(void **state)
{
    (void)state;

    /* Also called when the DLL did not load. */
    if (test_Dll.module == NULL)
    {
        return 0;
    }

    return test_osqaudio_Free(&test_Dll) ? 0 : -1;
}

/* A failed test must not leave the DLL open for the next one. */
static int test_CloseDll(void **state)
{
    (void)state;

    return test_Dll.close() == OSQAUDIO_OK ? 0 : -1;
}

static void test_osqaudio_dll_reports_its_abi_version(void **state)
{
    (void)state;
    assert_int_equal(test_Dll.getAbiVersion(), OSQAUDIO_ABI_VERSION);
}

static void test_osqaudio_dll_imports_no_sound_device(void **state)
{
    const uint8_t *base = (const uint8_t *)test_Dll.module;
    const IMAGE_NT_HEADERS32 *headers = (const IMAGE_NT_HEADERS32 *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY *directories = headers->OptionalHeader.DataDirectory;
    const IMAGE_IMPORT_DESCRIPTOR *import =
        (const IMAGE_IMPORT_DESCRIPTOR *)(base + directories[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    bool kernelFound = false;

    (void)state;
    assert_int_not_equal(directories[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress, 0);
    assert_int_equal(directories[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress, 0);

    for (; import->Name != 0; ++import)
    {
        const char *name = (const char *)(base + import->Name);

        kernelFound = kernelFound || _stricmp(name, "KERNEL32.dll") == 0;
        assert_int_not_equal(_stricmp(name, "DSOUND.dll"), 0);
        assert_int_not_equal(_stricmp(name, "WINMM.dll"), 0);
    }

    /* The table was read. */
    assert_true(kernelFound);
}

static void test_osqaudio_dll_renders_silence_at_every_rate(void **state)
{
    static const struct
    {
        uint32_t frequency;
        uint32_t blockFrames;
    } cases[] = {{11025, 208}, {22050, 432}, {44100, 880}};

    static int16_t samples[2 * 880 * OSQAUDIO_CHANNELS + 1];
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        uint32_t values = 2 * cases[i].blockFrames * OSQAUDIO_CHANNELS;
        uint32_t blockFrames = 0;
        uint32_t value;

        assert_int_equal(test_Dll.open(cases[i].frequency, &blockFrames), OSQAUDIO_OK);
        assert_int_equal(blockFrames, cases[i].blockFrames);

        memset(samples, 0x55, sizeof(samples));
        assert_int_equal(test_Dll.render(samples, 2 * blockFrames), OSQAUDIO_OK);

        for (value = 0; value < values; ++value)
        {
            assert_int_equal(samples[value], 0);
        }

        /* Nothing is written past the frames. */
        assert_int_equal(samples[values], 0x5555);
        assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    }
}

static void test_osqaudio_dll_refuses_wrong_arguments(void **state)
{
    static const uint32_t frequencies[] = {0, 799, 8000, 22051, 48000, 0xFFFFFFFFu};
    static int16_t samples[TEST_BLOCK_VALUES];
    uint32_t blockFrames = 7;
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(frequencies) / sizeof(frequencies[0]); ++i)
    {
        assert_int_equal(test_Dll.open(frequencies[i], &blockFrames), OSQAUDIO_ERROR_ARGUMENT);
        assert_int_equal(blockFrames, 7);
    }

    assert_int_equal(test_Dll.open(22050, NULL), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.render(samples, 0), OSQAUDIO_ERROR_NOT_OPEN);

    assert_int_equal(test_Dll.open(22050, &blockFrames), OSQAUDIO_OK);
    samples[0] = 0x5555;
    assert_int_equal(test_Dll.render(NULL, blockFrames), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.render(samples, 1), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.render(samples, blockFrames - 1), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(samples[0], 0x5555);
    assert_int_equal(test_Dll.render(NULL, 0), OSQAUDIO_OK);
    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
}

static void test_osqaudio_dll_checks_whether_it_is_open(void **state)
{
    static int16_t samples[TEST_BLOCK_VALUES];
    uint32_t blockFrames = 0;
    uint32_t other = 7;

    (void)state;
    assert_int_equal(test_Dll.render(samples, TEST_BLOCK_FRAMES), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);

    /* A second open leaves the first one as it is. */
    assert_int_equal(test_Dll.open(22050, &blockFrames), OSQAUDIO_OK);
    assert_int_equal(test_Dll.open(44100, &other), OSQAUDIO_ERROR_ALREADY_OPEN);
    assert_int_equal(test_Dll.open(8000, &other), OSQAUDIO_ERROR_ALREADY_OPEN);
    assert_int_equal(test_Dll.open(22050, NULL), OSQAUDIO_ERROR_ALREADY_OPEN);
    assert_int_equal(other, 7);
    assert_int_equal(test_Dll.render(samples, blockFrames), OSQAUDIO_OK);

    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(samples, blockFrames), OSQAUDIO_ERROR_NOT_OPEN);
}

static unsigned int test_ReadX87(void)
{
    unsigned int controlWord;

    __control87_2(0, 0, &controlWord, NULL);

    return controlWord & TEST_MCW_X87;
}

/* The sounds of the test files */

static struct snd_test_group_files test_Groups;
static _Alignas(8) uint8_t test_Song[SND_TEST_SONG_CAPACITY];
static uint32_t test_SongSize;
static _Alignas(8) uint8_t test_Speech[SND_TEST_SPEECH_CAPACITY];
static uint32_t test_SpeechSize;

enum test_sound
{
    TEST_SONG,
    TEST_EFFECT,
    TEST_SPEECH,
    TEST_SOUND_COUNT
};

/* Renders of the library with the output of the snd tests. */
static int16_t test_Expected[TEST_SOUND_COUNT][TEST_SONG_BLOCKS * TEST_BLOCK_VALUES];
static int16_t test_Rendered[TEST_SONG_BLOCKS * TEST_BLOCK_VALUES];

/* The files are passed in memory that is overwritten and freed right after the call. */
static void *test_Copy(const void *data, size_t size)
{
    void *copy = malloc(size);

    assert_non_null(copy);
    memcpy(copy, data, size);

    return copy;
}

static void test_Discard(void *copy, size_t size)
{
    memset(copy, 0xCC, size);
    free(copy);
}

static int32_t test_LoadGroups(const struct snd_test_group_files *files, const char **problem)
{
    void *proj = test_Copy(files->proj, files->projSize);
    void *pool = test_Copy(files->pool, files->poolSize);
    void *sdir = test_Copy(files->sdir, files->sdirSize);
    void *samp = test_Copy(files->samp, files->sampSize);
    int32_t result = test_Dll.loadGroups(proj, (uint32_t)files->projSize, pool, (uint32_t)files->poolSize, sdir,
                                         (uint32_t)files->sdirSize, samp, (uint32_t)files->sampSize, problem);

    test_Discard(proj, files->projSize);
    test_Discard(pool, files->poolSize);
    test_Discard(sdir, files->sdirSize);
    test_Discard(samp, files->sampSize);

    return result;
}

static int32_t test_LoadSpeech(uint32_t size, uint32_t *entryCount, const char **problem)
{
    void *bank = test_Copy(test_Speech, size);
    int32_t result = test_Dll.loadSpeech(bank, size, entryCount, problem);

    test_Discard(bank, size);

    return result;
}

static int32_t test_StartDllSong(uint32_t size, uint32_t loop, const char **problem)
{
    void *song = test_Copy(test_Song, size);
    int32_t result = test_Dll.startSong(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, song, size, loop, problem);

    test_Discard(song, size);

    return result;
}

static int32_t test_StartDllEffect(void)
{
    return test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, OSQAUDIO_DEFAULT, OSQAUDIO_DEFAULT);
}

static int32_t test_StartDllSound(enum test_sound sound)
{
    switch (sound)
    {
        case TEST_SONG:
            return test_StartDllSong(test_SongSize, 1, NULL);

        case TEST_EFFECT:
            return test_StartDllEffect();

        default:
            return test_Dll.startSpeech(SND_TEST_SPEECH_8K);
    }
}

static int test_OpenDll(void **state)
{
    uint32_t blockFrames = 0;

    (void)state;

    return test_Dll.open(22050, &blockFrames) == OSQAUDIO_OK && blockFrames == TEST_BLOCK_FRAMES ? 0 : -1;
}

static int test_OpenDllWithFiles(void **state)
{
    uint32_t entryCount = 0;

    if (test_OpenDll(state) != 0)
    {
        return -1;
    }

    return test_LoadGroups(&test_Groups, NULL) == OSQAUDIO_OK &&
                   test_LoadSpeech(test_SpeechSize, &entryCount, NULL) == OSQAUDIO_OK &&
                   entryCount == SND_TEST_SPEECH_COUNT
               ? 0
               : -1;
}

static uint32_t test_State(void)
{
    uint32_t soundState = 99;

    assert_int_equal(test_Dll.getStatus(&soundState, NULL), OSQAUDIO_OK);

    return soundState;
}

static uint32_t test_LoopCount(void)
{
    uint32_t soundState;
    uint32_t loopCount = 99;

    assert_int_equal(test_Dll.getStatus(&soundState, &loopCount), OSQAUDIO_OK);

    return loopCount;
}

/* Mixes until the state is another one; gives the number of blocks, TEST_MAX_BLOCKS when it stays. */
static int test_RenderWhile(uint32_t soundState)
{
    static int16_t samples[TEST_BLOCK_VALUES];
    int blocks;

    for (blocks = 0; blocks < TEST_MAX_BLOCKS && test_State() == soundState; ++blocks)
    {
        assert_int_equal(test_Dll.render(samples, TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    }

    return blocks;
}

static bool test_RendersSilence(void)
{
    uint32_t i;

    assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);

    for (i = 0; i < TEST_SONG_BLOCKS * TEST_BLOCK_VALUES; ++i)
    {
        if (test_Rendered[i] != 0)
        {
            return false;
        }
    }

    return true;
}

static int test_BlocksOf(double seconds)
{
    return (int)(seconds * 22050 / TEST_BLOCK_FRAMES);
}

static void test_osqaudio_dll_sounds_as_the_library_in_any_order(void **state)
{
    static const enum test_sound order[] = {TEST_SONG,   TEST_EFFECT, TEST_SPEECH, TEST_SPEECH, TEST_EFFECT,
                                            TEST_EFFECT, TEST_SONG,   TEST_SONG,   TEST_SPEECH, TEST_SONG};

    size_t i;

    (void)state;

    for (i = 0; i < sizeof(order) / sizeof(order[0]); ++i)
    {
        assert_int_equal(test_StartDllSound(order[i]), OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
        assert_memory_equal(test_Rendered, test_Expected[order[i]], sizeof(test_Rendered));

        /* The next start comes in the middle of this sound. */
        assert_int_equal(test_StartDllSound(order[i]), OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Rendered, 15 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    }
}

static void test_osqaudio_dll_song_loops_until_it_is_stopped(void **state)
{
    (void)state;
    assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_OK);
    assert_int_equal(test_State(), OSQAUDIO_STATE_PLAYING);
    assert_int_equal(test_LoopCount(), 0);
    assert_int_equal(test_RenderWhile(OSQAUDIO_STATE_PLAYING), TEST_MAX_BLOCKS);

    /* 3.9 seconds, 1.5 for each pass. */
    assert_int_equal(test_LoopCount(), 2);

    /* After 5 blocks the first note sounds. */
    assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, 5 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_equal(test_State(), OSQAUDIO_STATE_DECAYING);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 1, TEST_STOP_BLOCKS);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_true(test_RendersSilence());
}

static void test_osqaudio_dll_song_ends_where_it_would_loop(void **state)
{
    int blocks;

    (void)state;
    assert_int_equal(test_StartDllSong(test_SongSize, 0, NULL), OSQAUDIO_OK);
    blocks = test_RenderWhile(OSQAUDIO_STATE_PLAYING);
    assert_int_in_range(blocks, test_BlocksOf(1.5) - 1, test_BlocksOf(1.5) + 2);
    test_RenderWhile(OSQAUDIO_STATE_DECAYING);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_int_equal(test_LoopCount(), 0);
    assert_true(test_RendersSilence());

    /* The same sound as with the loop until then. */
    assert_int_equal(test_StartDllSong(test_SongSize, 0, NULL), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, test_BlocksOf(1.4) * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_memory_equal(test_Rendered, test_Expected[TEST_SONG],
                        (size_t)test_BlocksOf(1.4) * TEST_BLOCK_VALUES * sizeof(int16_t));
}

static void test_osqaudio_dll_loop_count_stays_after_the_stop(void **state)
{
    (void)state;
    assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_int_equal(test_LoopCount(), 1);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    test_RenderWhile(OSQAUDIO_STATE_DECAYING);
    assert_int_equal(test_LoopCount(), 1);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    assert_int_equal(test_LoopCount(), 0);
}

static void test_osqaudio_dll_effect_ends(void **state)
{
    int blocks;

    (void)state;
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    blocks = test_RenderWhile(OSQAUDIO_STATE_PLAYING);
    assert_int_in_range(blocks, test_BlocksOf(SND_TEST_EFFECT_MS / 1000.0), TEST_SONG_BLOCKS / 5);
    assert_int_equal(test_State(), OSQAUDIO_STATE_DECAYING);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 1, TEST_STOP_BLOCKS);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_true(test_RendersSilence());
}

/* Loudest value of a channel in the next blocks. */
static int test_Peak(int channel)
{
    int peak = 0;
    int i;

    assert_int_equal(test_Dll.render(test_Rendered, 4 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);

    for (i = channel; i < 4 * TEST_BLOCK_VALUES; i += OSQAUDIO_CHANNELS)
    {
        peak = max(peak, abs(test_Rendered[i]));
    }

    return peak;
}

static void test_osqaudio_dll_effect_takes_volume_and_pan(void **state)
{
    int loud;

    (void)state;

    /* The table has volume 127 and pan 64. */
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    loud = test_Peak(0);
    assert_true(loud > 1000);
    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, 127, 64), OSQAUDIO_OK);
    assert_int_equal(test_Peak(0), loud);
    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, 60, 64), OSQAUDIO_OK);
    assert_int_in_range(test_Peak(0), 1, loud / 2);
    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, 127, 0), OSQAUDIO_OK);
    assert_int_equal(test_Peak(1), 0);
}

static void test_osqaudio_dll_effect_that_waits_ends_with_the_key_off(void **state)
{
    struct snd_test_group_files files = test_Groups;

    (void)state;
    files.pool[TEST_EFFECT_WAIT + 1] = 1; /* until the key-off */
    files.pool[TEST_EFFECT_WAIT_TIME] = 0xFF;
    files.pool[TEST_EFFECT_WAIT_TIME + 1] = 0xFF;
    assert_int_equal(test_LoadGroups(&files, NULL), OSQAUDIO_OK);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    assert_int_equal(test_RenderWhile(OSQAUDIO_STATE_PLAYING), TEST_MAX_BLOCKS);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_equal(test_State(), OSQAUDIO_STATE_DECAYING);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 1, TEST_STOP_BLOCKS);
    assert_true(test_RendersSilence());
}

static void test_osqaudio_dll_second_stop_cuts_a_sound_that_stays(void **state)
{
    struct snd_test_group_files files = test_Groups;

    (void)state;

    /* The macro ends without a release, and the sample loops on. */
    memset(&files.pool[TEST_EFFECT_WAIT], 0, 8);
    assert_int_equal(test_LoadGroups(&files, NULL), OSQAUDIO_OK);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    test_RenderWhile(OSQAUDIO_STATE_PLAYING);
    assert_int_equal(test_RenderWhile(OSQAUDIO_STATE_DECAYING), TEST_MAX_BLOCKS);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 1, TEST_STOP_BLOCKS);
    assert_true(test_RendersSilence());

    /* A macro that does not listen for the key-off: the first call changes nothing, the second one ends it. */
    files = test_Groups;
    files.pool[TEST_EFFECT_WAIT_TIME] = 0xFF;
    files.pool[TEST_EFFECT_WAIT_TIME + 1] = 0xFF;
    assert_int_equal(test_LoadGroups(&files, NULL), OSQAUDIO_OK);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    assert_int_equal(test_RenderWhile(OSQAUDIO_STATE_PLAYING), TEST_MAX_BLOCKS);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_equal(test_RenderWhile(OSQAUDIO_STATE_DECAYING), TEST_MAX_BLOCKS);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 1, TEST_STOP_BLOCKS);
    assert_true(test_RendersSilence());
}

static void test_osqaudio_dll_speech_ends_and_stops(void **state)
{
    int blocks;

    (void)state;

    /* 40 frames of 20 ms, the filled buffer before them and the end of the stream after them. */
    assert_int_equal(test_Dll.startSpeech(SND_TEST_SPEECH_8K), OSQAUDIO_OK);
    blocks = test_RenderWhile(OSQAUDIO_STATE_PLAYING);
    assert_int_in_range(blocks, test_BlocksOf(0.8), test_BlocksOf(1.2));
    test_RenderWhile(OSQAUDIO_STATE_DECAYING);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_true(test_RendersSilence());

    /* While it plays, and before its first sound. */
    for (blocks = 15; blocks >= 0; blocks -= 15)
    {
        assert_int_equal(test_Dll.startSpeech(SND_TEST_SPEECH_16K), OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Rendered, (uint32_t)blocks * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
        assert_int_equal(test_State(), OSQAUDIO_STATE_PLAYING);
        assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
        assert_int_equal(test_State(), blocks != 0 ? OSQAUDIO_STATE_DECAYING : OSQAUDIO_STATE_STOPPED);
        assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
        assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 0, TEST_STOP_BLOCKS);
        assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    }
}

/* The mixer lets the last value of a stopped recording fade out after the state has changed. */
static void test_osqaudio_dll_stopped_speech_leaves_an_offset_that_fades(void **state)
{
    int first;
    int last;
    int i;

    (void)state;
    assert_int_equal(test_Dll.startSpeech(SND_TEST_SPEECH_16K), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, 15 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_DECAYING), 1, TEST_STOP_BLOCKS);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    first = abs(test_Rendered[0]);
    last = abs(test_Rendered[(TEST_SONG_BLOCKS - 1) * TEST_BLOCK_VALUES]);
    assert_true(first > 0);
    assert_true(last < first / 10 + 1);

    /* The same value for a whole block. */
    for (i = 0; i < TEST_BLOCK_VALUES; i += OSQAUDIO_CHANNELS)
    {
        assert_int_equal(abs(test_Rendered[i]), first);
    }

    /* The next sound does not have it. */
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_memory_equal(test_Rendered, test_Expected[TEST_EFFECT], sizeof(test_Rendered));
}

/* The silence while the library fills its buffer. */
static void test_osqaudio_dll_speech_begins_after_a_short_silence(void **state)
{
    static const struct
    {
        uint32_t index;
        int milliseconds;
    } cases[] = {{SND_TEST_SPEECH_8K, 60}, {SND_TEST_SPEECH_16K, 120}};

    size_t i;

    (void)state;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        int frame = 0;

        assert_int_equal(test_Dll.startSpeech(cases[i].index), OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Rendered, 15 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);

        while (frame < 15 * TEST_BLOCK_FRAMES && abs(test_Rendered[frame * OSQAUDIO_CHANNELS]) < 16)
        {
            ++frame;
        }

        assert_int_in_range(frame * 1000 / 22050, cases[i].milliseconds - 15, cases[i].milliseconds + 15);
    }
}

/* The calls that start, mix or stop, then starts and a load that end with an error. */
static int32_t test_CallWithX87(int call)
{
    uint32_t value = 0;

    switch (call)
    {
        case 0:
            return test_Dll.open(22050, &value);
        case 1:
            return test_LoadGroups(&test_Groups, NULL);
        case 2:
            return test_LoadSpeech(test_SpeechSize, &value, NULL);
        case 3:
        case 4:
        case 5:
            return test_StartDllSound(call - 3);
        case 6:
            return test_Dll.render(test_Rendered, 5 * TEST_BLOCK_FRAMES);
        case 7:
        case 8:
            return test_Dll.stopSound();
        case 9:
            return test_Dll.startSong(3, 0, test_Song, test_SongSize, 1, NULL);
        case 10:
            return test_Dll.startEffect(3, 0, 127, 64);
        case 11:
            return test_Dll.startSpeech(SND_TEST_SPEECH_COUNT);
        case 12:
            return test_LoadSpeech(3, &value, NULL);
        default:
            return test_Dll.close();
    }
}

#define TEST_CALL_REFUSED_FILE 12

/* Sets a status flag of the x87: a rounded value. */
static void test_SetX87Flag(void)
{
    float value;

    __asm {
        fldpi
        fstp value
    }

    (void)value;
}

static unsigned int test_ReadX87Flags(void)
{
    unsigned int flags;

    _statusfp2(&flags, NULL);

    return flags;
}

static void test_osqaudio_dll_keeps_the_x87_of_the_caller(void **state)
{
    /* The results of test_CallWithX87. */
    static const int32_t expected[] = {OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_OK,
                                       OSQAUDIO_ERROR_NOT_FOUND,
                                       OSQAUDIO_ERROR_NOT_FOUND,
                                       OSQAUDIO_ERROR_NOT_FOUND,
                                       OSQAUDIO_ERROR_SPEECH,
                                       OSQAUDIO_OK};
    const unsigned int before = test_ReadX87();

    /* A setting that is neither the default nor the one of the mixer, with exceptions that are not masked. */
    const unsigned int caller =
        (before & ~(unsigned int)(_MCW_PC | _MCW_RC | _EM_INVALID | _EM_ZERODIVIDE | _EM_OVERFLOW)) | _PC_64 | _RC_UP;
    int call;

    (void)state;

    for (call = 0; call < (int)(sizeof(expected) / sizeof(expected[0])); ++call)
    {
        unsigned int ignored;
        unsigned int after;
        unsigned int flagsBefore;
        unsigned int flagsAfter;
        int32_t result;

        __control87_2(caller, TEST_MCW_X87, &ignored, NULL);
        test_SetX87Flag();
        flagsBefore = test_ReadX87Flags();
        result = test_CallWithX87(call);
        after = test_ReadX87();
        flagsAfter = test_ReadX87Flags();
        _clearfp();
        __control87_2(before, TEST_MCW_X87, &ignored, NULL);

        if (result != expected[call] || after != caller)
        {
            fail_msg("call %d: result %d, control word 0x%X instead of 0x%X", call, result, after, caller);
        }

        /* A refused file is no start, so the flags of the caller may stay. */
        assert_int_not_equal(flagsBefore, 0);
        assert_true(flagsAfter == 0 || call == TEST_CALL_REFUSED_FILE);
    }
}

struct test_thread_call
{
    enum test_sound sound;
    int32_t result;
};

static DWORD WINAPI test_StartOnThread(void *argument)
{
    struct test_thread_call *call = argument;

    /* Without test_StartDllSong: it asserts, and cmocka cannot leave a test from another thread. */
    call->result = call->sound == TEST_SONG
                       ? test_Dll.startSong(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, test_Song, test_SongSize, 1, NULL)
                       : test_StartDllSound(call->sound);

    return 0;
}

/* Any thread may call, one at a time: here each start comes from a thread that is gone when the sound is mixed. */
static void test_osqaudio_dll_may_be_called_from_any_thread(void **state)
{
    int sound;

    (void)state;

    for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
    {
        struct test_thread_call call = {sound, -1};
        HANDLE thread = CreateThread(NULL, 0, test_StartOnThread, &call, 0, NULL);

        assert_non_null(thread);
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        assert_int_equal(call.result, OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
        assert_memory_equal(test_Rendered, test_Expected[sound], sizeof(test_Rendered));
    }
}

static void test_osqaudio_dll_closes_while_a_sound_plays(void **state)
{
    static const int blocks[] = {0, 1, 5, 20};
    int sound;
    size_t i;

    for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
    {
        for (i = 0; i < sizeof(blocks) / sizeof(blocks[0]); ++i)
        {
            assert_int_equal(test_StartDllSound(sound), OSQAUDIO_OK);
            assert_int_equal(test_Dll.render(test_Rendered, (uint32_t)blocks[i] * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
            assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
            assert_int_equal(test_OpenDllWithFiles(state), 0);
            assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
        }
    }
}

static void test_osqaudio_dll_refuses_damaged_files(void **state)
{
    struct snd_test_group_files files;
    const char *problem = NULL;
    uint32_t entryCount = 7;

    (void)state;

    /* A refused file changes nothing: the song plays on. */
    assert_int_equal(test_StartDllSong(test_SongSize, 1, &problem), OSQAUDIO_OK);
    assert_null(problem);

    files = test_Groups;
    files.projSize -= 4;
    assert_int_equal(test_LoadGroups(&files, &problem), OSQAUDIO_ERROR_PROJ);
    assert_non_null(problem);

    files = test_Groups;
    files.poolSize -= 4;
    problem = NULL;
    assert_int_equal(test_LoadGroups(&files, &problem), OSQAUDIO_ERROR_POOL);
    assert_non_null(problem);

    files = test_Groups;
    files.sdirSize -= 4;
    problem = NULL;
    assert_int_equal(test_LoadGroups(&files, &problem), OSQAUDIO_ERROR_SAMPLES);
    assert_non_null(problem);
    assert_int_equal(test_LoadGroups(&files, NULL), OSQAUDIO_ERROR_SAMPLES);

    problem = NULL;
    assert_int_equal(test_LoadSpeech(3, &entryCount, &problem), OSQAUDIO_ERROR_SPEECH);
    assert_non_null(problem);
    assert_int_equal(test_LoadSpeech(test_SpeechSize - 1100, &entryCount, NULL), OSQAUDIO_ERROR_SPEECH);
    assert_int_equal(entryCount, 7);
    assert_int_equal(test_State(), OSQAUDIO_STATE_PLAYING);
    assert_int_equal(test_Dll.render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_memory_equal(test_Rendered, test_Expected[TEST_SONG], sizeof(test_Rendered));
    assert_int_equal(test_Dll.startSpeech(SND_TEST_SPEECH_8K), OSQAUDIO_OK);

    /* A song that does not start ends the sound before it. */
    problem = NULL;
    assert_int_equal(test_StartDllSong(test_SongSize - 4, 1, &problem), OSQAUDIO_ERROR_SONG);
    assert_non_null(problem);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_int_equal(test_StartDllSong(test_SongSize - 4, 1, NULL), OSQAUDIO_ERROR_SONG);
    assert_int_equal(test_StartDllSong(test_SongSize, 1, &problem), OSQAUDIO_OK);
    assert_null(problem);
}

/* 2 streams with 16000 Hz, and a file that ends inside their table. */
static void test_osqaudio_dll_refuses_a_cut_speech_table(void **state)
{
    static const uint8_t bank[] = {0, 0, 0, 2, 1, 0, 0, 0, 0, 0, 0};
    const char *problem = NULL;
    uint32_t entryCount = 7;

    (void)state;
    assert_int_equal(test_Dll.loadSpeech(bank, sizeof(bank), &entryCount, &problem), OSQAUDIO_ERROR_SPEECH);
    assert_non_null(problem);
    assert_int_equal(entryCount, 7);
}

/* The files as they are, without the bytes the library reads behind them. */
static void test_osqaudio_dll_adds_the_padding(void **state)
{
    static const uint8_t bank[] = {0,    0,    0,    1,    0, 0, 0, 8, 0x4D, 0x4F, 0x52, 0x54,
                                   0x00, 0x10, 0x1F, 0x40, 0, 0, 0, 4, 0,    0,    0,    0x1F};
    struct snd_test_group_files files = test_Groups;
    uint32_t entryCount = 0;

    (void)state;
    files.sampSize = 200;
    assert_int_equal(test_LoadGroups(&files, NULL), OSQAUDIO_OK);

    /* The example of docs/formats/speech.md: 16 frames of silence. */
    assert_int_equal(test_Dll.loadSpeech(bank, sizeof(bank), &entryCount, NULL), OSQAUDIO_OK);
    assert_int_equal(entryCount, 1);
    assert_int_equal(test_Dll.startSpeech(0), OSQAUDIO_OK);
    assert_int_in_range(test_RenderWhile(OSQAUDIO_STATE_PLAYING), test_BlocksOf(0.32), test_BlocksOf(0.7));
}

static void test_osqaudio_dll_reports_what_it_does_not_find(void **state)
{
    struct snd_test_group_files files = test_Groups;
    const uint32_t noLevel = 128;

    (void)state;
    assert_int_equal(test_Dll.startSong(3, 0, test_Song, test_SongSize, 1, NULL), OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startSong(SND_TEST_EFFECT_GROUP, 0, test_Song, test_SongSize, 1, NULL),
                     OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startSong(SND_TEST_SONG_GROUP, 1, test_Song, test_SongSize, 1, NULL),
                     OSQAUDIO_ERROR_NOT_FOUND);

    /* Ids are not cut to 16 bits. */
    assert_int_equal(test_Dll.startSong(0x10000 + SND_TEST_SONG_GROUP, 0, test_Song, test_SongSize, 1, NULL),
                     OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startSong(SND_TEST_SONG_GROUP, 0x10000, test_Song, test_SongSize, 1, NULL),
                     OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, 0x10000 + SND_TEST_EFFECT_ID, 127, 64),
                     OSQAUDIO_ERROR_NOT_FOUND);

    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID + 1, 127, 64),
                     OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startEffect(SND_TEST_SONG_GROUP, SND_TEST_EFFECT_ID, 127, 64), OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startEffect(3, SND_TEST_EFFECT_ID, 127, 64), OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, noLevel, 64),
                     OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, 127, noLevel),
                     OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.startSpeech(SND_TEST_SPEECH_COUNT), OSQAUDIO_ERROR_NOT_FOUND);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_true(test_RendersSilence());

    /* An effect whose macro is not in the files. */
    files.proj[TEST_EFFECT_OBJECT] = 7;
    assert_int_equal(test_LoadGroups(&files, NULL), OSQAUDIO_OK);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_ERROR_NOT_FOUND);
}

static void test_osqaudio_dll_needs_its_files(void **state)
{
    uint32_t entryCount;
    uint32_t soundState;

    (void)state;
    assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_ERROR_NOT_LOADED);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_ERROR_NOT_LOADED);
    assert_int_equal(test_Dll.startSpeech(0), OSQAUDIO_ERROR_NOT_LOADED);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);

    /* Sizes that leave no room for the padding. */
    assert_int_equal(test_Dll.loadGroups(test_Groups.proj, (uint32_t)test_Groups.projSize, test_Groups.pool,
                                         (uint32_t)test_Groups.poolSize, test_Groups.sdir,
                                         (uint32_t)test_Groups.sdirSize, test_Groups.samp, 0xFFFFFFFFu, NULL),
                     OSQAUDIO_ERROR_MEMORY);
    assert_int_equal(test_Dll.loadSpeech(test_Speech, 0xFFFFFFFFu, &entryCount, NULL), OSQAUDIO_ERROR_MEMORY);

    assert_int_equal(test_Dll.loadGroups(NULL, 1, test_Groups.pool, 1, test_Groups.sdir, 1, test_Groups.samp, 1, NULL),
                     OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.loadSpeech(NULL, 1, &entryCount, NULL), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.loadSpeech(test_Speech, 0, &entryCount, NULL), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.loadSpeech(test_Speech, test_SpeechSize, NULL, NULL), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.startSong(1, 0, NULL, 1, 1, NULL), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.startSong(1, 0, test_Song, 0, 1, NULL), OSQAUDIO_ERROR_ARGUMENT);
    assert_int_equal(test_Dll.getStatus(NULL, NULL), OSQAUDIO_ERROR_ARGUMENT);

    /* Closing takes the files away. */
    assert_int_equal(test_LoadGroups(&test_Groups, NULL), OSQAUDIO_OK);
    assert_int_equal(test_LoadSpeech(test_SpeechSize, &entryCount, NULL), OSQAUDIO_OK);
    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    assert_int_equal(test_LoadGroups(&test_Groups, NULL), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_LoadSpeech(test_SpeechSize, &entryCount, NULL), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_Dll.startSpeech(0), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_Dll.stopSound(), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_Dll.getStatus(&soundState, NULL), OSQAUDIO_ERROR_NOT_OPEN);
    assert_int_equal(test_OpenDll(state), 0);
    assert_int_equal(test_StartDllEffect(), OSQAUDIO_ERROR_NOT_LOADED);
    assert_int_equal(test_Dll.startSpeech(0), OSQAUDIO_ERROR_NOT_LOADED);
}

static void test_osqaudio_dll_needs_every_file_and_size(void **state)
{
    int wrong;

    (void)state;

    for (wrong = 0; wrong < 8; ++wrong)
    {
        const void *files[] = {test_Groups.proj, test_Groups.pool, test_Groups.sdir, test_Groups.samp};
        uint32_t sizes[] = {(uint32_t)test_Groups.projSize, (uint32_t)test_Groups.poolSize,
                            (uint32_t)test_Groups.sdirSize, (uint32_t)test_Groups.sampSize};

        if (wrong < 4)
        {
            files[wrong] = NULL;
        }
        else
        {
            sizes[wrong - 4] = 0;
        }

        assert_int_equal(
            test_Dll.loadGroups(files[0], sizes[0], files[1], sizes[1], files[2], sizes[2], files[3], sizes[3], NULL),
            OSQAUDIO_ERROR_ARGUMENT);
        assert_int_equal(test_StartDllEffect(), OSQAUDIO_ERROR_NOT_LOADED);
    }
}

/* An error that is not about the content of a file gives no problem and writes no result. */
static void test_osqaudio_dll_other_errors_have_no_problem(void **state)
{
    static const char unwritten[] = "unwritten";
    const char *problem = unwritten;
    uint32_t entryCount = 7;

    (void)state;
    assert_int_equal(test_StartDllSong(test_SongSize, 1, &problem), OSQAUDIO_ERROR_NOT_LOADED);
    assert_null(problem);

    problem = unwritten;
    assert_int_equal(test_Dll.loadGroups(NULL, 1, NULL, 1, NULL, 1, NULL, 1, &problem), OSQAUDIO_ERROR_ARGUMENT);
    assert_null(problem);

    problem = unwritten;
    assert_int_equal(test_Dll.loadSpeech(NULL, 1, &entryCount, &problem), OSQAUDIO_ERROR_ARGUMENT);
    assert_null(problem);

    problem = unwritten;
    assert_int_equal(test_Dll.loadSpeech(test_Speech, 0xFFFFFFFFu, &entryCount, &problem), OSQAUDIO_ERROR_MEMORY);
    assert_null(problem);

    assert_int_equal(test_LoadGroups(&test_Groups, NULL), OSQAUDIO_OK);
    problem = unwritten;
    assert_int_equal(test_Dll.startSong(3, 0, test_Song, test_SongSize, 1, &problem), OSQAUDIO_ERROR_NOT_FOUND);
    assert_null(problem);

    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    problem = unwritten;
    assert_int_equal(test_LoadGroups(&test_Groups, &problem), OSQAUDIO_ERROR_NOT_OPEN);
    assert_null(problem);
    problem = unwritten;
    assert_int_equal(test_LoadSpeech(test_SpeechSize, &entryCount, &problem), OSQAUDIO_ERROR_NOT_OPEN);
    assert_null(problem);
    problem = unwritten;
    assert_int_equal(test_StartDllSong(test_SongSize, 1, &problem), OSQAUDIO_ERROR_NOT_OPEN);
    assert_null(problem);
    assert_int_equal(entryCount, 7);
}

static int32_t test_StartWrongly(int start)
{
    switch (start)
    {
        case 0:
            return test_Dll.startSong(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, NULL, test_SongSize, 1, NULL);
        case 1:
            return test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, 128, 64);
        default:
            return test_Dll.startSpeech(SND_TEST_SPEECH_COUNT);
    }
}

static void test_osqaudio_dll_start_with_an_error_ends_the_sound(void **state)
{
    int start;

    (void)state;

    for (start = 0; start < 3; ++start)
    {
        assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Rendered, 5 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
        assert_int_not_equal(test_StartWrongly(start), OSQAUDIO_OK);
        assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
        assert_true(test_RendersSilence());
    }
}

static void test_osqaudio_dll_new_files_end_the_sound(void **state)
{
    uint32_t entryCount;

    (void)state;
    assert_int_equal(test_StartDllSong(test_SongSize, 1, NULL), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, 5 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_int_equal(test_LoadGroups(&test_Groups, NULL), OSQAUDIO_OK);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_true(test_RendersSilence());

    assert_int_equal(test_Dll.startSpeech(SND_TEST_SPEECH_8K), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(test_Rendered, 15 * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_int_equal(test_LoadSpeech(test_SpeechSize, &entryCount, NULL), OSQAUDIO_OK);
    assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    assert_true(test_RendersSilence());
}

/* The source linked into the test */

static void test_StartSong(void)
{
    unsigned int song;

    assert_int_equal(snd_InitInstrument_596DB2((snd_AudioGroup *)test_Groups.proj, SND_TEST_SONG_GROUP,
                                               test_Groups.samp, (uint16_t *)test_Groups.sdir,
                                               (snd_AudioGroupPoolHeader *)test_Groups.pool),
                     1);
    song = snd_StartSongPageLocked_597258(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, test_Song, NULL);
    assert_int_not_equal(song, 0xFFFFFFFFu);
    snd_PageSetVolumeLocked_594EE1(127, 0, song, 0);
}

/* Renders the blocks with the output of the snd tests. */
static int test_RenderExpectedBlocks(int16_t *expected)
{
    int i;

    for (i = 0; i < TEST_SONG_BLOCKS; ++i)
    {
        const int16_t *block = snd_test_RenderBlock();

        if (block == NULL)
        {
            return -1;
        }

        memcpy(&expected[i * TEST_BLOCK_VALUES], block, TEST_BLOCK_VALUES * sizeof(int16_t));
    }

    return 0;
}

static int test_StartLibrarySound(enum test_sound sound)
{
    if (sound == TEST_SONG)
    {
        test_StartSong();
        return 0;
    }

    if (sound == TEST_EFFECT)
    {
        if (!snd_InitInstrument_596DB2((snd_AudioGroup *)test_Groups.proj, SND_TEST_EFFECT_GROUP, test_Groups.samp,
                                       (uint16_t *)test_Groups.sdir, (snd_AudioGroupPoolHeader *)test_Groups.pool))
        {
            return -1;
        }

        /* The volume of the effects is reached after a block. */
        snd_SendCommand_5933DA(127, 0, 0xFE);
        snd_test_RenderBlock();

        return snd_KeyOnPageLocked_58EE59(SND_TEST_EFFECT_ID, 255, 255) != -1 ? 0 : -1;
    }

    return snd_test_StartSpeech(test_Speech) &&
                   snd_StreamCodecOpen_59D0B0(SND_TEST_SPEECH_8K, 0, 0xFF, 127, 64, 0, 0) != (void *)-1
               ? 0
               : -1;
}

/* Builds the files and renders every sound with the output of the snd tests. */
static int test_RenderExpected(void)
{
    int sound;

    snd_test_BuildGroups(&test_Groups);
    test_SongSize = (uint32_t)snd_test_BuildSong(test_Song);
    test_SpeechSize = (uint32_t)snd_test_BuildSpeechBank(test_Speech);

    for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
    {
        if (!snd_test_Start(&snd_test_GameSettings) || snd_test_BlockFrames() != TEST_BLOCK_FRAMES ||
            test_StartLibrarySound(sound) != 0 || test_RenderExpectedBlocks(test_Expected[sound]) != 0 ||
            (sound == TEST_SPEECH && !snd_test_StopSpeech()))
        {
            return -1;
        }

        snd_test_Stop();
    }

    return 0;
}

/* Compares the DLL with the library; the other tests run at 22050 Hz. */
static void test_CompareAtRate(int frequency, enum test_sound sound)
{
    static int16_t expected[TEST_SONG_BLOCKS * SND_TEST_MAX_BLOCK_FRAMES * OSQAUDIO_CHANNELS];
    static int16_t samples[TEST_SONG_BLOCKS * SND_TEST_MAX_BLOCK_FRAMES * OSQAUDIO_CHANNELS];
    struct snd_test_settings settings = snd_test_GameSettings;
    uint32_t blockFrames = 0;
    uint32_t entryCount;
    size_t blockValues;
    bool audible = false;
    size_t i;

    settings.frequency = frequency;
    assert_true(snd_test_Start(&settings));
    assert_int_equal(test_StartLibrarySound(sound), 0);
    blockValues = (size_t)snd_test_BlockFrames() * OSQAUDIO_CHANNELS;

    for (i = 0; i < TEST_SONG_BLOCKS; ++i)
    {
        const int16_t *block = snd_test_RenderBlock();

        assert_non_null(block);
        memcpy(&expected[i * blockValues], block, blockValues * sizeof(int16_t));
    }

    /* Before the DLL is called, so that a difference does not leave the library running. */
    assert_true(sound != TEST_SPEECH || snd_test_StopSpeech());
    snd_test_Stop();

    assert_int_equal(test_Dll.open((uint32_t)frequency, &blockFrames), OSQAUDIO_OK);
    assert_int_equal(blockFrames * OSQAUDIO_CHANNELS, blockValues);
    assert_int_equal(test_LoadGroups(&test_Groups, NULL), OSQAUDIO_OK);
    assert_int_equal(test_LoadSpeech(test_SpeechSize, &entryCount, NULL), OSQAUDIO_OK);
    assert_int_equal(test_StartDllSound(sound), OSQAUDIO_OK);
    assert_int_equal(test_Dll.render(samples, TEST_SONG_BLOCKS * blockFrames), OSQAUDIO_OK);

    /* cmocka would need minutes to list the differences of so many values. */
    assert_int_equal(memcmp(samples, expected, TEST_SONG_BLOCKS * blockValues * sizeof(int16_t)), 0);

    for (i = 0; i < TEST_SONG_BLOCKS * blockValues; ++i)
    {
        audible = audible || samples[i] != 0;
    }

    assert_true(audible);
    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
}

static void test_osqaudio_dll_sounds_as_the_library_at_the_other_rates(void **state)
{
    int sound;

    (void)state;

    for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
    {
        test_CompareAtRate(11025, sound);
        test_CompareAtRate(44100, sound);
    }
}

static int test_Open(void **state)
{
    uint32_t blockFrames = 0;

    (void)state;

    return osqaudio_Open(22050, &blockFrames) == OSQAUDIO_OK && blockFrames == TEST_BLOCK_FRAMES ? 0 : -1;
}

static int test_Close(void **state)
{
    (void)state;

    return osqaudio_Close() == OSQAUDIO_OK ? 0 : -1;
}

static void test_osqaudio_song_sounds_as_from_the_library(void **state)
{
    (void)state;
    test_StartSong();
    assert_int_equal(osqaudio_Render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_memory_equal(test_Rendered, test_Expected[TEST_SONG], sizeof(test_Rendered));
}

static void test_osqaudio_sound_does_not_depend_on_the_calls(void **state)
{
    uint32_t blocks;
    uint32_t position = 0;

    (void)state;
    test_StartSong();

    for (blocks = 1; position < TEST_SONG_BLOCKS; ++blocks)
    {
        uint32_t count = blocks < TEST_SONG_BLOCKS - position ? blocks : TEST_SONG_BLOCKS - position;

        assert_int_equal(osqaudio_Render(&test_Rendered[position * TEST_BLOCK_VALUES], count * TEST_BLOCK_FRAMES),
                         OSQAUDIO_OK);
        position += count;
    }

    assert_memory_equal(test_Rendered, test_Expected[TEST_SONG], sizeof(test_Rendered));
}

static void test_osqaudio_open_resets_the_state(void **state)
{
    int voice;

    (void)state;
    assert_int_equal(osqaudio_Close(), OSQAUDIO_OK);

    /* What an earlier run may leave behind. */
    memset(snd_Voices_7D1F80, 0x55, sizeof(snd_Voices_7D1F80));
    snd_LcgState_63EC04 = 12345;

    assert_int_equal(test_Open(state), 0);
    assert_int_equal(snd_LcgState_63EC04, 1);

    /* A field the start of the library does not set. */
    for (voice = 0; voice < 64; ++voice)
    {
        assert_int_equal(snd_Voices_7D1F80[voice].childHandle, 0);
    }

    test_StartSong();
    assert_int_equal(osqaudio_Render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_memory_equal(test_Rendered, test_Expected[TEST_SONG], sizeof(test_Rendered));
}

/* Fills all state that a start of the library does not reset, or only in part, with what no sound leaves behind. */
static void test_SpoilState(void)
{
    memset(snd_Voices_7D1F80, 0x55, sizeof(snd_Voices_7D1F80));
    memset(snd_CcRamps_7D7E80, 0x55, sizeof(snd_CcRamps_7D7E80));
    memset(snd_VoiceCcShared_7CEC40, 0x55, sizeof(snd_VoiceCcShared_7CEC40));
    memset(snd_VoiceCcKeyed_7DA3C0, 0x55, sizeof(snd_VoiceCcKeyed_7DA3C0));
    memset(snd_KeygroupLastNoteShared_7DE6C0, 0x55, sizeof(snd_KeygroupLastNoteShared_7DE6C0));
    memset(snd_KeygroupLastNoteKeyed_7D0DC0, 0x55, sizeof(snd_KeygroupLastNoteKeyed_7D0DC0));
    memset(snd_KeygroupVoiceStateShared_7D1680, 0x55, sizeof(snd_KeygroupVoiceStateShared_7D1680));
    memset(snd_KeygroupVoiceStateKeyed_7D16C0, 0x55, sizeof(snd_KeygroupVoiceStateKeyed_7D16C0));
    memset(snd_MmxChannels_7BFA20, 0x55, sizeof(snd_MmxChannels_7BFA20));
    memset(snd_SongPagePool_7C3BE0, 0x55, sizeof(snd_SongPagePool_7C3BE0));
    snd_LcgState_63EC04 = 12345;

    /* An effect of other files, with a macro that the test files have. */
    snd_PageIdTableCount_7CCBC4 = 1;
    memset(&snd_PageIdTable_7CCBE0[0], 0, sizeof(snd_PageIdTable_7CCBE0[0]));
    snd_PageIdTable_7CCBE0[0].fxId = SND_TEST_EFFECT_ID + 1;
    snd_PageIdTable_7CCBE0[0].macroId = 2;
    snd_PageIdTable_7CCBE0[0].maxVoices = 4;
}

static void test_osqaudio_every_start_resets_the_state(void **state)
{
    uint32_t entryCount;
    int sound;

    (void)state;
    assert_int_equal(osqaudio_LoadGroups(test_Groups.proj, (uint32_t)test_Groups.projSize, test_Groups.pool,
                                         (uint32_t)test_Groups.poolSize, test_Groups.sdir,
                                         (uint32_t)test_Groups.sdirSize, test_Groups.samp,
                                         (uint32_t)test_Groups.sampSize, NULL),
                     OSQAUDIO_OK);
    assert_int_equal(osqaudio_LoadSpeech(test_Speech, test_SpeechSize, &entryCount, NULL), OSQAUDIO_OK);

    for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
    {
        int32_t result;

        test_SpoilState();

        if (sound == TEST_SONG)
        {
            result = osqaudio_StartSong(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, test_Song, test_SongSize, 1, NULL);
        }
        else if (sound == TEST_EFFECT)
        {
            result =
                osqaudio_StartEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, OSQAUDIO_DEFAULT, OSQAUDIO_DEFAULT);
        }
        else
        {
            result = osqaudio_StartSpeech(SND_TEST_SPEECH_8K);
        }

        assert_int_equal(result, OSQAUDIO_OK);
        assert_int_equal(snd_LcgState_63EC04, 1);
        assert_int_equal(snd_CcRamps_7D7E80[1].auxStep, 0);
        assert_int_equal(osqaudio_Render(test_Rendered, TEST_SONG_BLOCKS * TEST_BLOCK_FRAMES), OSQAUDIO_OK);
        assert_memory_equal(test_Rendered, test_Expected[sound], sizeof(test_Rendered));
    }

    test_SpoilState();
    assert_int_equal(osqaudio_StartEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID + 1, 127, 64),
                     OSQAUDIO_ERROR_NOT_FOUND);
}

/* Stands in front of the output of osqaudio. */
static snd_output test_Spy;
static char(__fastcall *test_LockBuffer)(void **buffer, int *byteCount);
static unsigned int test_MixPrecision;
static bool test_RefuseBuffer;

static char __fastcall test_SpyLockBuffer(void **buffer, int *byteCount)
{
    test_MixPrecision = test_ReadX87() & _MCW_PC;

    return test_RefuseBuffer ? 0 : test_LockBuffer(buffer, byteCount);
}

static int test_OpenWithSpy(void **state)
{
    if (test_Open(state) != 0)
    {
        return -1;
    }

    test_Spy = *snd_Output;
    test_LockBuffer = test_Spy.lockBuffer;
    test_Spy.lockBuffer = test_SpyLockBuffer;
    test_RefuseBuffer = false;
    test_MixPrecision = 0;
    snd_SetOutput(&test_Spy);

    return 0;
}

static void test_osqaudio_mixes_with_24_bit_precision(void **state)
{
    (void)state;
    assert_int_not_equal(test_ReadX87() & _MCW_PC, _PC_24);
    assert_int_equal(osqaudio_Render(test_Rendered, TEST_BLOCK_FRAMES), OSQAUDIO_OK);
    assert_int_equal(test_MixPrecision, _PC_24);
}

static void test_osqaudio_block_that_was_not_mixed_is_an_error(void **state)
{
    (void)state;
    test_RefuseBuffer = true;
    assert_int_equal(osqaudio_Render(test_Rendered, 2 * TEST_BLOCK_FRAMES), OSQAUDIO_ERROR_RENDER);

    /* The next call works again. */
    test_RefuseBuffer = false;
    assert_int_equal(osqaudio_Render(test_Rendered, TEST_BLOCK_FRAMES), OSQAUDIO_OK);
}

static int test_StartGroup(void **state)
{
    (void)state;

    return test_osqaudio_Load(&test_Dll) && test_RenderExpected() == 0 ? 0 : -1;
}

int main(void)
{
    const struct CMUnitTest osqaudio_tests[] = {
        cmocka_unit_test(test_osqaudio_dll_reports_its_abi_version),
        cmocka_unit_test(test_osqaudio_dll_imports_no_sound_device),
        cmocka_unit_test_teardown(test_osqaudio_dll_renders_silence_at_every_rate, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_dll_refuses_wrong_arguments, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_dll_checks_whether_it_is_open, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_dll_keeps_the_x87_of_the_caller, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_sounds_as_the_library_in_any_order, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_song_loops_until_it_is_stopped, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_song_ends_where_it_would_loop, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_loop_count_stays_after_the_stop, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_effect_ends, test_OpenDllWithFiles, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_effect_takes_volume_and_pan, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_effect_that_waits_ends_with_the_key_off,
                                        test_OpenDllWithFiles, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_second_stop_cuts_a_sound_that_stays, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_speech_ends_and_stops, test_OpenDllWithFiles, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_speech_begins_after_a_short_silence, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_closes_while_a_sound_plays, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_stopped_speech_leaves_an_offset_that_fades,
                                        test_OpenDllWithFiles, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_refuses_a_cut_speech_table, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_refuses_damaged_files, test_OpenDllWithFiles, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_adds_the_padding, test_OpenDllWithFiles, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_reports_what_it_does_not_find, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_new_files_end_the_sound, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_needs_its_files, test_OpenDll, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_needs_every_file_and_size, test_OpenDll, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_other_errors_have_no_problem, test_OpenDll, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_start_with_an_error_ends_the_sound, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_dll_may_be_called_from_any_thread, test_OpenDllWithFiles,
                                        test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_dll_sounds_as_the_library_at_the_other_rates, test_CloseDll),
        cmocka_unit_test_setup_teardown(test_osqaudio_song_sounds_as_from_the_library, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_every_start_resets_the_state, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_sound_does_not_depend_on_the_calls, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_open_resets_the_state, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_mixes_with_24_bit_precision, test_OpenWithSpy, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_block_that_was_not_mixed_is_an_error, test_OpenWithSpy,
                                        test_Close),
    };

    return cmocka_run_group_tests(osqaudio_tests, test_StartGroup, test_StopGroup);
}
