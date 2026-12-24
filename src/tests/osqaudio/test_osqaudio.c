/**
 * @file test_osqaudio.c
 * @brief Tests of osqaudio: the DLL as a tool loads it, and its source linked into the test.
 *
 * The DLL only renders silence, so the tests of what it does to the sound (fixed start state, precision, equal sound)
 * run on osqaudio.c linked into this program, where a song can be started between open and render.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <float.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "osqaudio.h"

#include "snd/snd.h"
#include "snd/snd_output.h"
#include "snd/snd_songpage.h"
#include "snd_internal.h"

#include "snd_test_files.h"
#include "snd_test_render.h"

/* Block length at 22050 Hz, in frames. */
#define TEST_BLOCK_FRAMES 432
#define TEST_BLOCK_VALUES (TEST_BLOCK_FRAMES * OSQAUDIO_CHANNELS)

/* Two seconds of the song. */
#define TEST_SONG_BLOCKS 100

#define TEST_MCW_X87 (_MCW_EM | _MCW_PC | _MCW_RC)

/* The DLL */

struct test_exports
{
    HMODULE module;
    uint32_t(__cdecl *getAbiVersion)(void);
    int32_t(__cdecl *open)(uint32_t frequency, uint32_t *blockFrames);
    int32_t(__cdecl *render)(int16_t *samples, uint32_t frameCount);
    int32_t(__cdecl *close)(void);
};

static struct test_exports test_Dll;

/* The test programs are in the folder "tests" next to the DLL. */
static HMODULE test_LoadLibrary(void)
{
    char path[1024];
    DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
    char *name;

    if (length == 0 || length >= sizeof(path))
    {
        return NULL;
    }

    name = strrchr(path, '\\') + 1;

    if (strcpy_s(name, sizeof(path) - (size_t)(name - path), "..\\osqaudio.dll") != 0)
    {
        return NULL;
    }

    return LoadLibraryA(path);
}

static int test_LoadDll(void)
{
    test_Dll.module = test_LoadLibrary();

    if (test_Dll.module == NULL)
    {
        print_error("osqaudio.dll does not load: error %lu\n", GetLastError());
        return -1;
    }

    *(FARPROC *)&test_Dll.getAbiVersion = GetProcAddress(test_Dll.module, "osqaudio_GetAbiVersion");
    *(FARPROC *)&test_Dll.open = GetProcAddress(test_Dll.module, "osqaudio_Open");
    *(FARPROC *)&test_Dll.render = GetProcAddress(test_Dll.module, "osqaudio_Render");
    *(FARPROC *)&test_Dll.close = GetProcAddress(test_Dll.module, "osqaudio_Close");

    return test_Dll.getAbiVersion && test_Dll.open && test_Dll.render && test_Dll.close ? 0 : -1;
}

static int test_StopGroup(void **state)
{
    (void)state;

    /* Also called when the DLL did not load. */
    if (test_Dll.module == NULL)
    {
        return 0;
    }

    return FreeLibrary(test_Dll.module) ? 0 : -1;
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

static void test_osqaudio_dll_keeps_the_x87_of_the_caller(void **state)
{
    static int16_t samples[TEST_BLOCK_VALUES];
    unsigned int before = test_ReadX87();
    unsigned int current;
    unsigned int during[3];
    uint32_t blockFrames = 0;
    int32_t results[3];

    /* A setting that is neither the default nor the one of the mixer. */
    unsigned int caller = (before & ~(unsigned int)(_MCW_PC | _MCW_RC)) | _PC_64 | _RC_UP;

    (void)state;
    __control87_2(caller, TEST_MCW_X87, &current, NULL);
    results[0] = test_Dll.open(22050, &blockFrames);
    during[0] = test_ReadX87();
    results[1] = test_Dll.render(samples, TEST_BLOCK_FRAMES);
    during[1] = test_ReadX87();
    results[2] = test_Dll.close();
    during[2] = test_ReadX87();
    __control87_2(before, TEST_MCW_X87, &current, NULL);

    assert_int_equal(results[0], OSQAUDIO_OK);
    assert_int_equal(results[1], OSQAUDIO_OK);
    assert_int_equal(results[2], OSQAUDIO_OK);
    assert_int_equal(during[0], caller);
    assert_int_equal(during[1], caller);
    assert_int_equal(during[2], caller);
}

/* The source linked into the test */

static struct snd_test_group_files test_Groups;
static _Alignas(8) uint8_t test_Song[SND_TEST_SONG_CAPACITY];
static int16_t test_Expected[TEST_SONG_BLOCKS * TEST_BLOCK_VALUES];
static int16_t test_Rendered[TEST_SONG_BLOCKS * TEST_BLOCK_VALUES];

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

/* Builds the files and renders the song with the output of the snd tests. */
static int test_RenderExpected(void)
{
    int i;

    snd_test_BuildGroups(&test_Groups);
    snd_test_BuildSong(test_Song);

    if (!snd_test_Start(&snd_test_GameSettings) || snd_test_BlockFrames() != TEST_BLOCK_FRAMES)
    {
        return -1;
    }

    test_StartSong();

    for (i = 0; i < TEST_SONG_BLOCKS; ++i)
    {
        const int16_t *block = snd_test_RenderBlock();

        if (block == NULL)
        {
            return -1;
        }

        memcpy(&test_Expected[i * TEST_BLOCK_VALUES], block, TEST_BLOCK_VALUES * sizeof(int16_t));
    }

    snd_test_Stop();

    return 0;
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
    assert_memory_equal(test_Rendered, test_Expected, sizeof(test_Expected));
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

    assert_memory_equal(test_Rendered, test_Expected, sizeof(test_Expected));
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
    assert_memory_equal(test_Rendered, test_Expected, sizeof(test_Expected));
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

    return test_LoadDll() == 0 && test_RenderExpected() == 0 ? 0 : -1;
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
        cmocka_unit_test_setup_teardown(test_osqaudio_song_sounds_as_from_the_library, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_sound_does_not_depend_on_the_calls, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_open_resets_the_state, test_Open, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_mixes_with_24_bit_precision, test_OpenWithSpy, test_Close),
        cmocka_unit_test_setup_teardown(test_osqaudio_block_that_was_not_mixed_is_an_error, test_OpenWithSpy,
                                        test_Close),
    };

    return cmocka_run_group_tests(osqaudio_tests, test_StartGroup, test_StopGroup);
}
