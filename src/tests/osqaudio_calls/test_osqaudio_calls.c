/**
 * @file test_osqaudio_calls.c
 * @brief Tests of osqaudio.dll under stress: without memory, with random calls, and opened and closed many times.
 *
 * What a single call does is tested in test_osqaudio.c. Here the DLL has to stay usable whatever the calls and their
 * order, and to give back all memory and handles.
 */

/* getenv is used as in standard C; MSVC would otherwise ask for its _s variant. */
#define _CRT_SECURE_NO_WARNINGS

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

#include "osqaudio_test_dll.h"
#include "osqaudio_test_imports.h"
#include "snd_test_files.h"

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

/* A Debug build is about ten times slower. */
#ifdef _DEBUG
#define TEST_CYCLES 50
#define TEST_RANDOM_RUNS 150
#else
#define TEST_CYCLES 300
#define TEST_RANDOM_RUNS 300
#endif

#define TEST_CALLS_PER_RUN 40
/* For the whole program, which needs a few seconds. */
#define TEST_TIMEOUT_MS 120000

/* Times the DLL is loaded again, and handles Windows may open for itself meanwhile: a lost handle for each time is
 * more. */
#define TEST_RELOADS 20
#define TEST_SPARE_HANDLES 10

/* Values a function must not write, or must write over. */
#define TEST_UNWRITTEN 0x5A5A5A5Au
static const char test_UnwrittenProblem[] = "unwritten";

#define TEST_MCW_X87 (_MCW_EM | _MCW_PC | _MCW_RC)

/* The DLL and its files */

static struct test_osqaudio_dll test_Dll;
static struct snd_test_group_files test_Groups;
static _Alignas(8) uint8_t test_Song[SND_TEST_SONG_CAPACITY];
static uint32_t test_SongSize;
static _Alignas(8) uint8_t test_Speech[SND_TEST_SPEECH_CAPACITY];
static uint32_t test_SpeechSize;

static int32_t test_LoadGroups(const char **problem)
{
    return test_Dll.loadGroups(test_Groups.proj, (uint32_t)test_Groups.projSize, test_Groups.pool,
                               (uint32_t)test_Groups.poolSize, test_Groups.sdir, (uint32_t)test_Groups.sdirSize,
                               test_Groups.samp, (uint32_t)test_Groups.sampSize, problem);
}

/* Sounds and what they must sound like */

#define TEST_MAX_BLOCK_VALUES (880 * OSQAUDIO_CHANNELS)

/* Two seconds: one pass of the song and the start of the next one, or a whole effect or recording. */
#define TEST_SOUND_BLOCKS 100

enum test_sound
{
    TEST_SONG,
    TEST_SONG_ONCE,
    TEST_EFFECT,
    TEST_SPEECH_8K,
    TEST_SPEECH_16K,
    TEST_SOUND_COUNT,
    TEST_NO_SOUND = TEST_SOUND_COUNT
};

static const struct
{
    uint32_t frequency;
    uint32_t blockFrames;
} test_Rates[] = {{22050, 432}, {11025, 208}, {44100, 880}};

/* The blocks of a sound follow each other without gaps, also at the lower rates. */
static int16_t test_Expected[COUNT(test_Rates)][TEST_SOUND_COUNT][TEST_SOUND_BLOCKS * TEST_MAX_BLOCK_VALUES];
static int16_t test_Samples[TEST_SOUND_BLOCKS * TEST_MAX_BLOCK_VALUES + 1];

static int32_t test_StartSound(enum test_sound sound)
{
    switch (sound)
    {
        case TEST_SONG:
        case TEST_SONG_ONCE:
            return test_Dll.startSong(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, test_Song, test_SongSize,
                                      sound == TEST_SONG, NULL);

        case TEST_EFFECT:
            return test_Dll.startEffect(SND_TEST_EFFECT_GROUP, SND_TEST_EFFECT_ID, OSQAUDIO_DEFAULT, OSQAUDIO_DEFAULT);

        default:
            return test_Dll.startSpeech(sound == TEST_SPEECH_8K ? SND_TEST_SPEECH_8K : SND_TEST_SPEECH_16K);
    }
}

static bool test_OpenWithFiles(size_t rate)
{
    uint32_t blockFrames = 0;
    uint32_t entryCount = 0;

    return test_Dll.open(test_Rates[rate].frequency, &blockFrames) == OSQAUDIO_OK &&
           blockFrames == test_Rates[rate].blockFrames && test_LoadGroups(NULL) == OSQAUDIO_OK &&
           test_Dll.loadSpeech(test_Speech, test_SpeechSize, &entryCount, NULL) == OSQAUDIO_OK &&
           entryCount == SND_TEST_SPEECH_COUNT;
}

/* Renders the next blocks of a sound and compares them. */
static bool test_SoundsRight(size_t rate, enum test_sound sound, uint32_t position, uint32_t blocks)
{
    const uint32_t blockFrames = test_Rates[rate].blockFrames;
    const size_t start = (size_t)position * blockFrames * OSQAUDIO_CHANNELS;
    const size_t bytes = (size_t)blocks * blockFrames * OSQAUDIO_CHANNELS * sizeof(int16_t);

    return test_Dll.render(test_Samples, blocks * blockFrames) == OSQAUDIO_OK &&
           memcmp(test_Samples, &test_Expected[rate][sound][start], bytes) == 0;
}

static bool test_StartsAndSoundsRight(size_t rate, enum test_sound sound, uint32_t blocks)
{
    return test_StartSound(sound) == OSQAUDIO_OK && test_SoundsRight(rate, sound, 0, blocks);
}

static uint32_t test_State(void)
{
    uint32_t soundState = TEST_UNWRITTEN;

    assert_int_equal(test_Dll.getStatus(&soundState, NULL), OSQAUDIO_OK);

    return soundState;
}

static bool test_IsAudible(const int16_t *samples, size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i)
    {
        if (samples[i] != 0)
        {
            return true;
        }
    }

    return false;
}

/* Renders every sound at every rate. That the DLL sounds as the library is tested in test_osqaudio.c. */
static bool test_RenderExpected(void)
{
    size_t rate;
    int sound;

    for (rate = 0; rate < COUNT(test_Rates); ++rate)
    {
        if (!test_OpenWithFiles(rate))
        {
            return false;
        }

        for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
        {
            if (test_StartSound(sound) != OSQAUDIO_OK ||
                test_Dll.render(test_Expected[rate][sound], TEST_SOUND_BLOCKS * test_Rates[rate].blockFrames) !=
                    OSQAUDIO_OK ||
                !test_IsAudible(test_Expected[rate][sound], COUNT(test_Expected[rate][sound])))
            {
                return false;
            }
        }

        if (test_Dll.close() != OSQAUDIO_OK)
        {
            return false;
        }
    }

    return true;
}

/* The random run and its call, also read by the thread that watches the time. */
static volatile unsigned int test_Run;
static volatile unsigned int test_CallNumber;

static HANDLE test_Finished;
static HANDLE test_Watch;

static DWORD WINAPI test_WatchTime(void *finished)
{
    if (WaitForSingleObject(finished, TEST_TIMEOUT_MS) == WAIT_TIMEOUT)
    {
        fprintf(stderr, "the tests do not end; random run %u, call %u\n", test_Run, test_CallNumber);
        ExitProcess(3);
    }

    return 0;
}

/* Ends the program when a call hangs. With OsqApiRuns the runs may take any time. */
static bool test_StartWatch(void)
{
    if (getenv("OsqApiRuns") != NULL)
    {
        return true;
    }

    test_Finished = CreateEventA(NULL, TRUE, FALSE, NULL);
    test_Watch = test_Finished != NULL ? CreateThread(NULL, 0, test_WatchTime, test_Finished, 0, NULL) : NULL;

    return test_Watch != NULL;
}

static void test_StopWatch(void)
{
    if (test_Watch != NULL)
    {
        SetEvent(test_Finished);
        WaitForSingleObject(test_Watch, INFINITE);
        CloseHandle(test_Watch);
        CloseHandle(test_Finished);
    }
}

static int test_StartGroup(void **state)
{
    (void)state;

    if (!test_StartWatch())
    {
        return -1;
    }

    snd_test_BuildGroups(&test_Groups);
    test_SongSize = (uint32_t)snd_test_BuildSong(test_Song);
    test_SpeechSize = (uint32_t)snd_test_BuildSpeechBank(test_Speech);

    return test_osqaudio_Load(&test_Dll) && test_osqaudio_WatchImports(test_Dll.module) && test_RenderExpected() ? 0
                                                                                                                 : -1;
}

static int test_StopGroup(void **state)
{
    (void)state;
    test_StopWatch();

    return test_Dll.module == NULL || test_osqaudio_Free(&test_Dll) ? 0 : -1;
}

/* A failed test must not leave the DLL open for the next one. */
static int test_CloseDll(void **state)
{
    (void)state;
    test_osqaudio_FailAllocation(0);

    /* The module is NULL when the DLL did not load again. */
    return test_Dll.module != NULL && test_Dll.close() == OSQAUDIO_OK ? 0 : -1;
}

static void test_ExpectNothingLeft(void)
{
    assert_int_equal(test_osqaudio_LiveBlocks(), 0);
    assert_int_equal(test_osqaudio_LiveSemaphores(), 0);
}

/* Without memory */

#define TEST_MAX_FAILURES 11

/* A call, and its result when its first, second, ... allocation fails. OSQAUDIO_OK ends the list. */
struct test_memory_case
{
    const char *name;
    int32_t (*call)(const char **problem);
    int32_t results[TEST_MAX_FAILURES];
};

static uint32_t test_Written;

static int32_t test_CallOpen(const char **problem)
{
    (void)problem;

    return test_Dll.open(22050, &test_Written);
}

static int32_t test_CallLoadGroups(const char **problem)
{
    return test_LoadGroups(problem);
}

static int32_t test_CallLoadSpeech(const char **problem)
{
    return test_Dll.loadSpeech(test_Speech, test_SpeechSize, &test_Written, problem);
}

static int32_t test_CallStartSong(const char **problem)
{
    return test_Dll.startSong(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, test_Song, test_SongSize, 1, problem);
}

static int32_t test_CallStartEffect(const char **problem)
{
    (void)problem;

    return test_StartSound(TEST_EFFECT);
}

static int32_t test_CallStartSpeech(const char **problem)
{
    (void)problem;

    return test_StartSound(TEST_SPEECH_8K);
}

/* POOL and SONG: the check of the file has no memory. */
static const struct test_memory_case test_MemoryCases[] = {
    {"osqaudio_Open", test_CallOpen, {OSQAUDIO_ERROR_START}},
    {"osqaudio_LoadGroups",
     test_CallLoadGroups,
     {OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_POOL,
      OSQAUDIO_ERROR_POOL, OSQAUDIO_ERROR_POOL, OSQAUDIO_ERROR_POOL, OSQAUDIO_ERROR_POOL, OSQAUDIO_ERROR_START}},
    {"osqaudio_LoadSpeech", test_CallLoadSpeech, {OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_START}},
    {"osqaudio_StartSong",
     test_CallStartSong,
     {OSQAUDIO_ERROR_START, OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_SONG, OSQAUDIO_ERROR_SONG}},
    {"osqaudio_StartEffect", test_CallStartEffect, {OSQAUDIO_ERROR_START}},
    {"osqaudio_StartSpeech", test_CallStartSpeech, {OSQAUDIO_ERROR_START, OSQAUDIO_ERROR_MEMORY}},
};

static bool test_IsLoad(const struct test_memory_case *memoryCase)
{
    return memoryCase->call == test_CallLoadGroups || memoryCase->call == test_CallLoadSpeech;
}

/* What the header says about the time after an error; before the call the first 5 blocks of the song were mixed. */
static void test_ExpectAfterMemoryError(const struct test_memory_case *memoryCase, int32_t result)
{
    uint32_t soundState;

    if (result == OSQAUDIO_ERROR_START)
    {
        assert_int_equal(test_Dll.getStatus(&soundState, NULL), OSQAUDIO_ERROR_NOT_OPEN);
        assert_int_equal(test_osqaudio_LiveBlocks(), 0);

        /* The files are gone. */
        assert_int_equal(test_Dll.open(22050, &soundState), OSQAUDIO_OK);
        assert_int_equal(test_StartSound(TEST_EFFECT), OSQAUDIO_ERROR_NOT_LOADED);
        assert_int_equal(test_StartSound(TEST_SPEECH_8K), OSQAUDIO_ERROR_NOT_LOADED);
        return;
    }

    if (test_IsLoad(memoryCase))
    {
        assert_int_equal(test_State(), OSQAUDIO_STATE_PLAYING);
        assert_true(test_SoundsRight(0, TEST_SONG, 5, 20));
    }
    else
    {
        assert_int_equal(test_State(), OSQAUDIO_STATE_STOPPED);
    }

    /* All files are still there. */
    assert_true(test_StartsAndSoundsRight(0, TEST_EFFECT, 10));
    assert_true(test_StartsAndSoundsRight(0, TEST_SPEECH_16K, 10));
}

static void test_osqaudio_calls_every_allocation_may_fail(void **state)
{
    size_t i;

    (void)state;

    if (!TEST_OSQAUDIO_IMPORTS)
    {
        skip();
    }

    for (i = 0; i < COUNT(test_MemoryCases); ++i)
    {
        const struct test_memory_case *memoryCase = &test_MemoryCases[i];
        int32_t expected;
        int number = 0;

        do
        {
            const char *problem = test_UnwrittenProblem;
            bool failed;
            int32_t result;

            assert_int_equal(test_Dll.close(), OSQAUDIO_OK);

            if (memoryCase->call != test_CallOpen)
            {
                assert_true(test_OpenWithFiles(0));
                assert_true(test_StartsAndSoundsRight(0, TEST_SONG, 5));
            }

            test_Written = TEST_UNWRITTEN;
            expected = memoryCase->results[number];
            ++number;
            test_osqaudio_FailAllocation(number);
            result = memoryCase->call(&problem);
            failed = test_osqaudio_AllocationCount() >= number;
            test_osqaudio_FailAllocation(0);

            /* The list has a result for each allocation. */
            if (result != expected || failed != (expected != OSQAUDIO_OK))
            {
                fail_msg("%s with allocation %d refused: result %d, expected %d", memoryCase->name, number, result,
                         expected);
            }

            if (expected != OSQAUDIO_OK)
            {
                bool refused = result == OSQAUDIO_ERROR_POOL || result == OSQAUDIO_ERROR_SONG;
                bool hasProblem = test_IsLoad(memoryCase) || memoryCase->call == test_CallStartSong;

                assert_int_equal(test_Written, TEST_UNWRITTEN);
                assert_true(!hasProblem || (problem != test_UnwrittenProblem && (problem != NULL) == refused));
                test_ExpectAfterMemoryError(memoryCase, result);
            }
        } while (expected != OSQAUDIO_OK);
    }

    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    test_ExpectNothingLeft();
}

/* All other calls need no memory, so they cannot run out of it. */
static void test_osqaudio_calls_playing_allocates_nothing(void **state)
{
    uint32_t soundState;
    uint32_t loopCount;
    int sound;

    (void)state;

    if (!TEST_OSQAUDIO_IMPORTS)
    {
        skip();
    }

    assert_true(test_OpenWithFiles(0));

    for (sound = 0; sound < TEST_SOUND_COUNT; ++sound)
    {
        assert_int_equal(test_StartSound(sound), OSQAUDIO_OK);
        test_osqaudio_FailAllocation(0);
        assert_true(test_SoundsRight(0, sound, 0, 15));
        assert_int_equal(test_Dll.stopSound(), OSQAUDIO_OK);
        assert_int_equal(test_Dll.render(test_Samples, 10 * test_Rates[0].blockFrames), OSQAUDIO_OK);
        assert_int_equal(test_Dll.getStatus(&soundState, &loopCount), OSQAUDIO_OK);
        assert_int_equal(test_osqaudio_AllocationCount(), 0);
    }

    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    assert_int_equal(test_osqaudio_AllocationCount(), 0);
}

/* Opened and closed many times */

static DWORD test_HandleCount(void)
{
    DWORD count = 0;

    assert_true(GetProcessHandleCount(GetCurrentProcess(), &count));

    return count;
}

static void test_osqaudio_calls_open_and_close_lose_nothing(void **state)
{
    static const uint32_t blocks[] = {0, 1, 5, 15};
    DWORD handles = 0;
    int cycle;

    (void)state;

    for (cycle = 0; cycle < TEST_CYCLES; ++cycle)
    {
        const size_t rate = (size_t)cycle % COUNT(test_Rates);
        int sound;

        assert_true(test_OpenWithFiles(rate));

        /* The files once more, and a close in the middle of another sound each time. */
        assert_int_equal(test_LoadGroups(NULL), OSQAUDIO_OK);

        for (sound = 0; sound <= cycle % TEST_SOUND_COUNT; ++sound)
        {
            assert_true(test_StartsAndSoundsRight(rate, sound, blocks[cycle % COUNT(blocks)]));
        }

        assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
        test_ExpectNothingLeft();

        /* The first cycle may load what Windows keeps for the process. */
        handles = cycle == 0 ? test_HandleCount() : handles;
    }

    assert_true(test_HandleCount() <= handles + TEST_SPARE_HANDLES);
}

/* A start that failed keeps one semaphore for the next one. */
static void test_osqaudio_calls_failed_opens_do_not_add_up(void **state)
{
    uint32_t blockFrames;
    int i;

    (void)state;

    if (!TEST_OSQAUDIO_IMPORTS)
    {
        skip();
    }

    for (i = 0; i < 20; ++i)
    {
        test_osqaudio_FailAllocation(1);
        assert_int_equal(test_Dll.open(22050, &blockFrames), OSQAUDIO_ERROR_START);
        assert_int_equal(test_osqaudio_LiveBlocks(), 0);
        assert_int_in_range(test_osqaudio_LiveSemaphores(), 0, 1);
    }

    test_osqaudio_FailAllocation(0);
    assert_true(test_OpenWithFiles(0));
    assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
    test_ExpectNothingLeft();
}

static void test_osqaudio_calls_the_dll_can_be_loaded_again(void **state)
{
    DWORD handles = 0;
    int i;

    (void)state;

    for (i = 0; i < TEST_RELOADS; ++i)
    {
        assert_true(test_osqaudio_Free(&test_Dll));
        assert_null(GetModuleHandleA("osqaudio.dll"));
        assert_true(test_osqaudio_Load(&test_Dll));
        assert_true(test_osqaudio_WatchImports(test_Dll.module));
        assert_true(test_OpenWithFiles(0));
        assert_true(test_StartsAndSoundsRight(0, i % TEST_SOUND_COUNT, 20));
        assert_int_equal(test_Dll.close(), OSQAUDIO_OK);
        test_ExpectNothingLeft();
        handles = i == 0 ? test_HandleCount() : handles;
    }

    assert_true(test_HandleCount() <= handles + TEST_SPARE_HANDLES);
}

/* Random calls: a model of the contract tells the result of every call */

enum test_function
{
    TEST_OPEN,
    TEST_LOAD_GROUPS,
    TEST_LOAD_SPEECH,
    TEST_START_SONG,
    TEST_START_EFFECT,
    TEST_START_SPEECH,
    TEST_STOP,
    TEST_GET_STATUS,
    TEST_RENDER,
    TEST_CLOSE,
    TEST_FUNCTION_COUNT
};

#define TEST_RESULT_COUNT (OSQAUDIO_ERROR_SPEECH + 1)
#define TEST_BIT(result) (1u << (result))

/* The functions with the errors of osqaudio.h besides OSQAUDIO_OK, and those a refused allocation can lead to. */
static const struct
{
    const char *name;
    uint32_t errors;
    uint32_t memoryErrors;
} test_Functions[TEST_FUNCTION_COUNT] = {
    {"osqaudio_Open",
     TEST_BIT(OSQAUDIO_ERROR_ARGUMENT) | TEST_BIT(OSQAUDIO_ERROR_ALREADY_OPEN) | TEST_BIT(OSQAUDIO_ERROR_START),
     TEST_BIT(OSQAUDIO_ERROR_START)},
    {"osqaudio_LoadGroups",
     TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_ARGUMENT) | TEST_BIT(OSQAUDIO_ERROR_MEMORY) |
         TEST_BIT(OSQAUDIO_ERROR_PROJ) | TEST_BIT(OSQAUDIO_ERROR_POOL) | TEST_BIT(OSQAUDIO_ERROR_SAMPLES) |
         TEST_BIT(OSQAUDIO_ERROR_START),
     TEST_BIT(OSQAUDIO_ERROR_MEMORY) | TEST_BIT(OSQAUDIO_ERROR_POOL) | TEST_BIT(OSQAUDIO_ERROR_START)},
    {"osqaudio_LoadSpeech",
     TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_ARGUMENT) | TEST_BIT(OSQAUDIO_ERROR_MEMORY) |
         TEST_BIT(OSQAUDIO_ERROR_SPEECH) | TEST_BIT(OSQAUDIO_ERROR_START),
     TEST_BIT(OSQAUDIO_ERROR_MEMORY) | TEST_BIT(OSQAUDIO_ERROR_START)},
    {"osqaudio_StartSong",
     TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_ARGUMENT) | TEST_BIT(OSQAUDIO_ERROR_NOT_LOADED) |
         TEST_BIT(OSQAUDIO_ERROR_MEMORY) | TEST_BIT(OSQAUDIO_ERROR_SONG) | TEST_BIT(OSQAUDIO_ERROR_NOT_FOUND) |
         TEST_BIT(OSQAUDIO_ERROR_START),
     TEST_BIT(OSQAUDIO_ERROR_MEMORY) | TEST_BIT(OSQAUDIO_ERROR_SONG) | TEST_BIT(OSQAUDIO_ERROR_START)},
    {"osqaudio_StartEffect",
     TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_ARGUMENT) | TEST_BIT(OSQAUDIO_ERROR_NOT_LOADED) |
         TEST_BIT(OSQAUDIO_ERROR_NOT_FOUND) | TEST_BIT(OSQAUDIO_ERROR_START),
     TEST_BIT(OSQAUDIO_ERROR_START)},
    {"osqaudio_StartSpeech",
     TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_NOT_LOADED) | TEST_BIT(OSQAUDIO_ERROR_NOT_FOUND) |
         TEST_BIT(OSQAUDIO_ERROR_MEMORY) | TEST_BIT(OSQAUDIO_ERROR_START),
     TEST_BIT(OSQAUDIO_ERROR_MEMORY) | TEST_BIT(OSQAUDIO_ERROR_START)},
    {"osqaudio_Stop", TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN), 0},
    {"osqaudio_GetStatus", TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_ARGUMENT), 0},
    /* OSQAUDIO_ERROR_RENDER cannot happen with the output of the DLL: test_osqaudio.c disturbs it. */
    {"osqaudio_Render", TEST_BIT(OSQAUDIO_ERROR_NOT_OPEN) | TEST_BIT(OSQAUDIO_ERROR_ARGUMENT), 0},
    {"osqaudio_Close", 0, 0},
};

/* Results that have come up, a bit for each. */
static uint32_t test_Seen[TEST_FUNCTION_COUNT];

/* What the DLL has to be like after the calls so far. */
struct test_model
{
    bool open;
    size_t rate;
    bool groups;
    bool speech;
    enum test_sound sound; /* since the last start or reset */
    bool stopCalled;
    uint32_t position;   /* blocks mixed since the start of the sound */
    bool changed;        /* the state may differ from the one before */
    uint32_t soundState; /* as last reported */
    uint32_t loopCount;
};

static struct test_model test_Model;
static uint32_t test_RandomState;

static enum test_function test_Function;

static unsigned int test_Random(unsigned int limit)
{
    test_RandomState = test_RandomState * 1664525u + 1013904223u;

    return (unsigned int)((uint64_t)(test_RandomState >> 4) * limit >> 28);
}

static bool test_Chance(unsigned int oneIn)
{
    return test_Random(oneIn) == 0;
}

static void test_Require(bool condition, const char *what)
{
    if (!condition)
    {
        fail_msg("run %u, call %u (%s): %s", test_Run, test_CallNumber, test_Functions[test_Function].name, what);
    }
}

static void test_ResetModelSound(void)
{
    test_Model.sound = TEST_NO_SOUND;
    test_Model.stopCalled = false;
    test_Model.position = 0;
    test_Model.changed = true;
    test_Model.soundState = OSQAUDIO_STATE_PLAYING; /* comes before all others */
    test_Model.loopCount = 0;
}

static void test_CloseModel(void)
{
    test_Model.open = false;
    test_Model.groups = false;
    test_Model.speech = false;
    test_ResetModelSound();
}

/* The control word around a call */

static unsigned int test_ControlWordBefore;
static unsigned int test_ControlWordOfCall;

static unsigned int test_ReadX87(void)
{
    unsigned int controlWord;

    __control87_2(0, 0, &controlWord, NULL);

    return controlWord & TEST_MCW_X87;
}

static void test_WriteX87(unsigned int controlWord)
{
    unsigned int current;

    __control87_2(controlWord, TEST_MCW_X87, &current, NULL);
}

static int test_RefusedAllocation;

/* Before each call: chooses the control word of the caller and an allocation that fails. */
static void test_Begin(enum test_function function)
{
    static const unsigned int precisions[] = {_PC_24, _PC_53, _PC_64};
    static const unsigned int roundings[] = {_RC_NEAR, _RC_DOWN, _RC_UP, _RC_CHOP};

    test_Function = function;
    test_RefusedAllocation = TEST_OSQAUDIO_IMPORTS && test_Chance(6) ? 1 + (int)test_Random(10) : 0;
    test_osqaudio_FailAllocation(test_RefusedAllocation);
    test_ControlWordBefore = test_ReadX87();
    test_ControlWordOfCall = (test_ControlWordBefore & ~(unsigned int)(_MCW_PC | _MCW_RC)) |
                             precisions[test_Random(COUNT(precisions))] | roundings[test_Random(COUNT(roundings))];
    test_WriteX87(test_ControlWordOfCall);
}

/* After each call: checks the result against the one the model expects, and returns it. */
static int32_t test_End(int32_t result, int32_t expected)
{
    const unsigned int controlWord = test_ReadX87();
    const bool refused = test_RefusedAllocation != 0 && test_osqaudio_AllocationCount() >= test_RefusedAllocation;

    test_WriteX87(test_ControlWordBefore);
    test_osqaudio_FailAllocation(0);
    test_Require(controlWord == test_ControlWordOfCall, "the x87 control word has changed");
    test_Require(result >= 0 && result < TEST_RESULT_COUNT, "unknown result");

    if (refused)
    {
        test_Require((test_Functions[test_Function].memoryErrors & TEST_BIT(result)) != 0,
                     "wrong result without memory");
    }
    else if (result != expected)
    {
        fail_msg("run %u, call %u (%s): result %d, expected %d", test_Run, test_CallNumber,
                 test_Functions[test_Function].name, result, expected);
    }

    test_Seen[test_Function] |= TEST_BIT(result);

    if (result == OSQAUDIO_ERROR_START)
    {
        test_CloseModel();
        test_Require(test_osqaudio_LiveBlocks() == 0, "memory is left after a start that failed");
    }

    return result;
}

static void test_RequireProblem(const char *problem, int32_t result)
{
    const uint32_t refusals = TEST_BIT(OSQAUDIO_ERROR_PROJ) | TEST_BIT(OSQAUDIO_ERROR_POOL) |
                              TEST_BIT(OSQAUDIO_ERROR_SAMPLES) | TEST_BIT(OSQAUDIO_ERROR_SONG) |
                              TEST_BIT(OSQAUDIO_ERROR_SPEECH);

    test_Require(problem != test_UnwrittenProblem, "the problem was not written");
    test_Require((problem != NULL) == ((refusals & TEST_BIT(result)) != 0), "wrong problem");
}

/* The calls. Each argument is wrong now and then, so several can be wrong at once. */

static void test_RandomOpen(void)
{
    static const uint32_t wrongRates[] = {0, 8000, 22051, 0xFFFFFFFFu};
    const size_t rate = test_Random(COUNT(test_Rates));
    const bool wrongRate = test_Chance(8);
    const bool noResult = test_Chance(8);
    const uint32_t frequency = wrongRate ? wrongRates[test_Random(COUNT(wrongRates))] : test_Rates[rate].frequency;
    uint32_t blockFrames = TEST_UNWRITTEN;
    int32_t expected = OSQAUDIO_OK;

    if (test_Model.open)
    {
        expected = OSQAUDIO_ERROR_ALREADY_OPEN;
    }
    else if (wrongRate || noResult)
    {
        expected = OSQAUDIO_ERROR_ARGUMENT;
    }

    test_Begin(TEST_OPEN);

    if (test_End(test_Dll.open(frequency, noResult ? NULL : &blockFrames), expected) == OSQAUDIO_OK)
    {
        test_Require(blockFrames == test_Rates[rate].blockFrames, "wrong block length");
        test_CloseModel();
        test_Model.open = true;
        test_Model.rate = rate;
    }
    else
    {
        test_Require(blockFrames == TEST_UNWRITTEN, "the block length was written");
    }
}

static void test_RandomLoadGroups(void)
{
    const void *files[] = {test_Groups.proj, test_Groups.pool, test_Groups.sdir, test_Groups.samp};
    uint32_t sizes[] = {(uint32_t)test_Groups.projSize, (uint32_t)test_Groups.poolSize, (uint32_t)test_Groups.sdirSize,
                        (uint32_t)test_Groups.sampSize};
    const char *problem = test_UnwrittenProblem;
    bool wrongArgument = false;
    int32_t expected = OSQAUDIO_OK;
    int32_t result;
    int i;

    /* From the last file to the first, as the first refused one counts. A shorter samp_SND is not refused. */
    for (i = 2; i >= 0; --i)
    {
        if (test_Chance(12))
        {
            sizes[i] -= 4;
            expected = OSQAUDIO_ERROR_PROJ + i;
        }
    }

    if (test_Chance(12))
    {
        i = (int)test_Random(COUNT(files));
        files[i] = NULL;
        wrongArgument = true;
    }

    if (test_Chance(12))
    {
        i = (int)test_Random(COUNT(sizes));
        sizes[i] = 0;
        wrongArgument = true;
    }

    expected = wrongArgument ? OSQAUDIO_ERROR_ARGUMENT : expected;
    expected = test_Model.open ? expected : OSQAUDIO_ERROR_NOT_OPEN;

    test_Begin(TEST_LOAD_GROUPS);
    result = test_End(
        test_Dll.loadGroups(files[0], sizes[0], files[1], sizes[1], files[2], sizes[2], files[3], sizes[3], &problem),
        expected);
    test_RequireProblem(problem, result);

    if (result == OSQAUDIO_OK)
    {
        test_ResetModelSound();
        test_Model.groups = true;
    }
}

static void test_RandomLoadSpeech(void)
{
    const bool noBank = test_Chance(12);
    const bool noSize = test_Chance(12);
    const bool noResult = test_Chance(12);
    const bool damaged = test_Chance(8);
    const uint32_t size = noSize ? 0 : damaged ? 3 : test_SpeechSize;
    const char *problem = test_UnwrittenProblem;
    uint32_t entryCount = TEST_UNWRITTEN;
    int32_t expected = damaged ? OSQAUDIO_ERROR_SPEECH : OSQAUDIO_OK;
    int32_t result;

    expected = noBank || noSize || noResult ? OSQAUDIO_ERROR_ARGUMENT : expected;
    expected = test_Model.open ? expected : OSQAUDIO_ERROR_NOT_OPEN;

    test_Begin(TEST_LOAD_SPEECH);
    result = test_End(test_Dll.loadSpeech(noBank ? NULL : test_Speech, size, noResult ? NULL : &entryCount, &problem),
                      expected);
    test_RequireProblem(problem, result);
    test_Require(entryCount == (result == OSQAUDIO_OK ? SND_TEST_SPEECH_COUNT : TEST_UNWRITTEN), "wrong entry count");

    if (result == OSQAUDIO_OK)
    {
        test_ResetModelSound();
        test_Model.speech = true;
    }
}

/* Every start ends the sound before it, unless the library is not open. */
static void test_FinishStart(int32_t result, enum test_sound sound)
{
    if (result != OSQAUDIO_ERROR_NOT_OPEN)
    {
        test_ResetModelSound();
    }

    if (result == OSQAUDIO_OK)
    {
        test_Model.sound = sound;
    }
}

static void test_RandomStartSong(void)
{
    static const uint32_t wrongIds[] = {3, SND_TEST_EFFECT_GROUP, 0x10000 + SND_TEST_SONG_GROUP, 0xFFFFFFFFu};
    const enum test_sound sound = test_Chance(2) ? TEST_SONG : TEST_SONG_ONCE;
    const bool noSong = test_Chance(12);
    const bool noSize = test_Chance(12);
    const bool damaged = test_Chance(12);
    const bool wrongGroup = test_Chance(12);
    const bool wrongSong = test_Chance(12);
    const uint32_t groupId = wrongGroup ? wrongIds[test_Random(COUNT(wrongIds))] : SND_TEST_SONG_GROUP;
    const uint32_t songId = wrongSong ? wrongIds[test_Random(COUNT(wrongIds))] : SND_TEST_SONG_ID;
    const char *problem = test_UnwrittenProblem;
    int32_t expected = OSQAUDIO_OK;
    int32_t result;

    if (!test_Model.open)
    {
        expected = OSQAUDIO_ERROR_NOT_OPEN;
    }
    else if (noSong || noSize)
    {
        expected = OSQAUDIO_ERROR_ARGUMENT;
    }
    else if (!test_Model.groups)
    {
        expected = OSQAUDIO_ERROR_NOT_LOADED;
    }
    else if (damaged)
    {
        expected = OSQAUDIO_ERROR_SONG;
    }
    else if (wrongGroup || wrongSong)
    {
        expected = OSQAUDIO_ERROR_NOT_FOUND;
    }

    test_Begin(TEST_START_SONG);
    result =
        test_End(test_Dll.startSong(groupId, songId, noSong ? NULL : test_Song,
                                    noSize ? 0 : test_SongSize - (damaged ? 4u : 0u), sound == TEST_SONG, &problem),
                 expected);
    test_RequireProblem(problem, result);
    test_FinishStart(result, sound);
}

static void test_RandomStartEffect(void)
{
    static const uint32_t wrongIds[] = {3, SND_TEST_SONG_GROUP, 0x10000 + SND_TEST_EFFECT_ID, 0xFFFFFFFFu};
    static const uint32_t wrongLevels[] = {128, 254, 256, 0xFFFFFFFFu};
    const bool wrongVolume = test_Chance(12);
    const bool wrongPan = test_Chance(12);
    const bool wrongGroup = test_Chance(12);
    const bool wrongEffect = test_Chance(12);
    int32_t expected = OSQAUDIO_OK;

    if (!test_Model.open)
    {
        expected = OSQAUDIO_ERROR_NOT_OPEN;
    }
    else if (wrongVolume || wrongPan)
    {
        expected = OSQAUDIO_ERROR_ARGUMENT;
    }
    else if (!test_Model.groups)
    {
        expected = OSQAUDIO_ERROR_NOT_LOADED;
    }
    else if (wrongGroup || wrongEffect)
    {
        expected = OSQAUDIO_ERROR_NOT_FOUND;
    }

    test_Begin(TEST_START_EFFECT);
    test_FinishStart(
        test_End(test_Dll.startEffect(wrongGroup ? wrongIds[test_Random(COUNT(wrongIds))] : SND_TEST_EFFECT_GROUP,
                                      wrongEffect ? wrongIds[test_Random(COUNT(wrongIds))] : SND_TEST_EFFECT_ID,
                                      wrongVolume ? wrongLevels[test_Random(COUNT(wrongLevels))] : OSQAUDIO_DEFAULT,
                                      wrongPan ? wrongLevels[test_Random(COUNT(wrongLevels))] : OSQAUDIO_DEFAULT),
                 expected),
        TEST_EFFECT);
}

static void test_RandomStartSpeech(void)
{
    static const uint32_t wrongIndexes[] = {SND_TEST_SPEECH_COUNT, 0x10000, 0xFFFFFFFFu};
    const bool wrongIndex = test_Chance(8);
    const enum test_sound sound = test_Chance(2) ? TEST_SPEECH_8K : TEST_SPEECH_16K;
    const uint32_t index = sound == TEST_SPEECH_8K ? SND_TEST_SPEECH_8K : SND_TEST_SPEECH_16K;
    int32_t expected = OSQAUDIO_OK;

    if (!test_Model.open)
    {
        expected = OSQAUDIO_ERROR_NOT_OPEN;
    }
    else if (!test_Model.speech)
    {
        expected = OSQAUDIO_ERROR_NOT_LOADED;
    }
    else if (wrongIndex)
    {
        expected = OSQAUDIO_ERROR_NOT_FOUND;
    }

    test_Begin(TEST_START_SPEECH);
    test_FinishStart(
        test_End(test_Dll.startSpeech(wrongIndex ? wrongIndexes[test_Random(COUNT(wrongIndexes))] : index), expected),
        sound);
}

static void test_RandomStop(void)
{
    test_Begin(TEST_STOP);

    if (test_End(test_Dll.stopSound(), test_Model.open ? OSQAUDIO_OK : OSQAUDIO_ERROR_NOT_OPEN) == OSQAUDIO_OK)
    {
        test_Model.stopCalled = true;
        test_Model.changed = true;
    }
}

/* Compares what was mixed as far as the model knows it. */
static void test_RequireSound(uint32_t blocks)
{
    const uint32_t blockValues = test_Rates[test_Model.rate].blockFrames * OSQAUDIO_CHANNELS;
    uint32_t i;

    if (test_Model.sound == TEST_NO_SOUND)
    {
        for (i = 0; i < blocks * blockValues; ++i)
        {
            test_Require(test_Samples[i] == 0, "sound without a start");
        }
    }
    else if (!test_Model.stopCalled && test_Model.position < TEST_SOUND_BLOCKS)
    {
        const uint32_t known = min(blocks, TEST_SOUND_BLOCKS - test_Model.position);

        test_Require(memcmp(test_Samples,
                            &test_Expected[test_Model.rate][test_Model.sound][test_Model.position * blockValues],
                            (size_t)known * blockValues * sizeof(int16_t)) == 0,
                     "wrong sound");
    }
}

static void test_RandomRender(void)
{
    const uint32_t blockFrames = test_Rates[test_Model.rate].blockFrames;
    const uint32_t blocks = test_Random(test_Chance(4) ? 40 : 6);
    const bool noSamples = test_Chance(8);
    const bool wrongCount = test_Chance(8);
    const uint32_t frames = blocks * blockFrames + (wrongCount ? 1 + test_Random(blockFrames - 1) : 0);
    const uint32_t values = frames * OSQAUDIO_CHANNELS;
    int32_t expected = wrongCount || (noSamples && blocks != 0) ? OSQAUDIO_ERROR_ARGUMENT : OSQAUDIO_OK;
    int32_t result;

    expected = test_Model.open ? expected : OSQAUDIO_ERROR_NOT_OPEN;
    test_Samples[0] = 0x5555;
    test_Samples[values] = 0x5555;

    test_Begin(TEST_RENDER);
    result = test_End(test_Dll.render(noSamples ? NULL : test_Samples, frames), expected);
    test_Require(test_Samples[values] == 0x5555, "written behind the frames");

    if (result != OSQAUDIO_OK)
    {
        test_Require(test_Samples[0] == 0x5555, "written after an error");
    }
    else if (blocks != 0)
    {
        test_RequireSound(blocks);
        test_Model.position += blocks;
        test_Model.changed = true;
    }
}

static void test_RandomClose(void)
{
    test_Begin(TEST_CLOSE);
    test_End(test_Dll.close(), OSQAUDIO_OK);
    test_CloseModel();
    test_Require(test_osqaudio_LiveBlocks() == 0, "memory is left");
}

/* PLAYING, then DECAYING, then STOPPED. */
static int test_Phase(uint32_t soundState)
{
    return soundState == OSQAUDIO_STATE_PLAYING ? 0 : soundState == OSQAUDIO_STATE_DECAYING ? 1 : 2;
}

static void test_RequireStatus(uint32_t soundState, uint32_t loopCount)
{
    const bool playsOn = test_Model.sound != TEST_NO_SOUND && !test_Model.stopCalled &&
                         (test_Model.position == 0 || test_Model.sound == TEST_SONG);

    test_Require(soundState <= OSQAUDIO_STATE_DECAYING, "unknown state");
    test_Require(test_Phase(soundState) >= test_Phase(test_Model.soundState), "the state goes back");
    test_Require(test_Model.changed || soundState == test_Model.soundState, "the state changes on its own");
    test_Require(test_Model.sound != TEST_NO_SOUND || soundState == OSQAUDIO_STATE_STOPPED, "a sound without a start");
    test_Require(!playsOn || soundState == OSQAUDIO_STATE_PLAYING, "the sound does not play");
    test_Require(!test_Model.stopCalled || soundState != OSQAUDIO_STATE_PLAYING, "the sound plays after a stop");
    test_Require(loopCount >= test_Model.loopCount, "the loop count goes back");
    test_Require(loopCount == 0 || test_Model.sound == TEST_SONG, "a loop count without a loop");
    test_Model.changed = false;
    test_Model.soundState = soundState;
    test_Model.loopCount = loopCount;
}

static void test_RandomGetStatus(void)
{
    const bool noState = test_Chance(8);
    const bool noLoopCount = test_Chance(8);
    uint32_t soundState = TEST_UNWRITTEN;
    uint32_t loopCount = TEST_UNWRITTEN;
    int32_t expected = noState ? OSQAUDIO_ERROR_ARGUMENT : OSQAUDIO_OK;

    expected = test_Model.open ? expected : OSQAUDIO_ERROR_NOT_OPEN;
    test_Begin(TEST_GET_STATUS);

    if (test_End(test_Dll.getStatus(noState ? NULL : &soundState, noLoopCount ? NULL : &loopCount), expected) ==
        OSQAUDIO_OK)
    {
        test_RequireStatus(soundState, noLoopCount ? test_Model.loopCount : loopCount);
    }
    else
    {
        test_Require(soundState == TEST_UNWRITTEN && loopCount == TEST_UNWRITTEN, "written after an error");
    }
}

/* The state after every call. */
static void test_CheckStatus(void)
{
    uint32_t soundState = TEST_UNWRITTEN;
    uint32_t loopCount = TEST_UNWRITTEN;
    int32_t result = test_Dll.getStatus(&soundState, &loopCount);

    test_Require(result == (test_Model.open ? OSQAUDIO_OK : OSQAUDIO_ERROR_NOT_OPEN), "wrong result of the status");

    if (test_Model.open)
    {
        test_RequireStatus(soundState, loopCount);
    }
}

static void test_CallRandomly(void)
{
    /* How often each call comes, in the order of enum test_function. */
    static const unsigned int weights[TEST_FUNCTION_COUNT] = {2, 4, 4, 7, 7, 7, 5, 2, 20, 1};
    unsigned int choice = test_Random(59);
    int function = 0;

    /* A closed library is mostly opened, else most calls would find it closed. */
    if (!test_Model.open && !test_Chance(3))
    {
        test_RandomOpen();
        return;
    }

    while (choice >= weights[function])
    {
        choice -= weights[function];
        ++function;
    }

    switch ((enum test_function)function)
    {
        case TEST_OPEN:
            test_RandomOpen();
            break;
        case TEST_LOAD_GROUPS:
            test_RandomLoadGroups();
            break;
        case TEST_LOAD_SPEECH:
            test_RandomLoadSpeech();
            break;
        case TEST_START_SONG:
            test_RandomStartSong();
            break;
        case TEST_START_EFFECT:
            test_RandomStartEffect();
            break;
        case TEST_START_SPEECH:
            test_RandomStartSpeech();
            break;
        case TEST_STOP:
            test_RandomStop();
            break;
        case TEST_GET_STATUS:
            test_RandomGetStatus();
            break;
        case TEST_RENDER:
            test_RandomRender();
            break;
        default:
            test_RandomClose();
            break;
    }
}

/* After any calls the DLL works as at first and gives everything back. */
static void test_RunRandomly(unsigned int run)
{
    const size_t rate = run % COUNT(test_Rates);
    const enum test_sound sound = run % TEST_SOUND_COUNT;

    test_RandomState = run * 2654435761u;
    test_Random(1);
    test_CloseModel();

    for (test_CallNumber = 1; test_CallNumber <= TEST_CALLS_PER_RUN; ++test_CallNumber)
    {
        test_CallRandomly();
        test_CheckStatus();
    }

    test_Function = TEST_CLOSE;
    test_Require(test_Dll.close() == OSQAUDIO_OK, "does not close");
    test_Require(test_OpenWithFiles(rate), "does not open again");
    test_Require(test_StartsAndSoundsRight(rate, sound, 30), "wrong sound after the run");
    test_Require(test_Dll.close() == OSQAUDIO_OK, "does not close at the end");
    test_Require(test_osqaudio_LiveBlocks() == 0, "memory is left at the end");
    test_Require(test_osqaudio_LiveSemaphores() == 0, "a semaphore is left at the end");
}

/* Every result the header names has come up, so the runs cover what they are meant to. */
static void test_ExpectAllResultsSeen(void)
{
    int function;

    for (function = 0; function < TEST_FUNCTION_COUNT; ++function)
    {
        const uint32_t missing = (test_Functions[function].errors | TEST_BIT(OSQAUDIO_OK)) & ~test_Seen[function];

        if (missing != 0)
        {
            fail_msg("%s: results 0x%X have not come up", test_Functions[function].name, missing);
        }
    }
}

/* The variable OsqApiRuns gives other runs: the first one and their number, e.g. "1000 50000". */
static void test_osqaudio_calls_any_order_leaves_the_dll_usable(void **state)
{
    const char *setting = getenv("OsqApiRuns");
    unsigned int first = 0;
    unsigned int runs = TEST_RANDOM_RUNS;

    (void)state;

    if (setting != NULL)
    {
        assert_int_equal(sscanf(setting, "%u %u", &first, &runs), 2);
    }

    for (test_Run = first; test_Run - first < runs; ++test_Run)
    {
        if (setting != NULL)
        {
            /* Names the run that crashes or does not end. */
            fprintf(stderr, "run %u\n", test_Run);
        }

        test_RunRandomly(test_Run);
    }

    if (setting == NULL && TEST_OSQAUDIO_IMPORTS)
    {
        test_ExpectAllResultsSeen();
    }
}

int main(void)
{
    const struct CMUnitTest osqaudio_calls_tests[] = {
        cmocka_unit_test_teardown(test_osqaudio_calls_every_allocation_may_fail, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_calls_playing_allocates_nothing, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_calls_open_and_close_lose_nothing, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_calls_failed_opens_do_not_add_up, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_calls_the_dll_can_be_loaded_again, test_CloseDll),
        cmocka_unit_test_teardown(test_osqaudio_calls_any_order_leaves_the_dll_usable, test_CloseDll),
    };

    return cmocka_run_group_tests(osqaudio_calls_tests, test_StartGroup, test_StopGroup);
}
