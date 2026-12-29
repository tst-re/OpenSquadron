/**
 * @file test_game_files.c
 * @brief Unit tests of the two loaders of the game: data_LoadRawData_469060 and the song table of audio.c.
 *
 * Both sources are built here on their own. The sound library is replaced: the tests load songs and never play them.
 * data_LoadRawData_469060 ends the program when it fails; the tests catch the signal of abort().
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsys_test_session.h"

#include "audio/audio.h"
#include "data/data.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/source.h"
#include "snd/snd.h"
#include "snd/snd_registry.h"

/* Songs of the table: 0 = logo1, 1 = roguetitle, 2 = title. */
#define TEST_SONG 1
#define TEST_OTHER_SONG 2
#define TEST_MISSING_SONG 0
#define TEST_UNKNOWN_SONG 1000
#define TEST_SONG_SLOTS 16
#define TEST_LARGE_SIZE 10000

extern int game_DataResourceId_7051F0;

static struct test_gsys_archive g_archive;
static uint8_t g_large[TEST_LARGE_SIZE];
static int g_free_memory;

/* The rest of the game */

int game_ThreadIndex_704FF0;
unsigned char game_CutsceneActive_7041CF;
snd_AudioGroup *snd_ProjData_707A8C;
snd_AudioGroupPoolHeader *snd_PoolData_707A90;
uint16_t *snd_SdirData_707ABC;
void *snd_SampData_64AE70;

void game_InitAudio_43BD11(void);

void game_InitAudio_43BD11(void)
{
}

void snd_StopAll_592E45(void)
{
}

int snd_PollMixer_593788(void)
{
    return 1;
}

void __fastcall snd_SendCommand_5933DA(uint8_t targetValue, uint16_t durationQ, uint8_t slot)
{
    (void)targetValue;
    (void)durationQ;
    (void)slot;
}

char __fastcall snd_InitInstrument_596DB2(snd_AudioGroup *projData, uint16_t groupId, void *sampleData,
                                          uint16_t *sdirData, snd_AudioGroupPoolHeader *poolData)
{
    (void)projData;
    (void)groupId;
    (void)sampleData;
    (void)sdirData;
    (void)poolData;
    return 1;
}

/* Setup */

static void build_archive(void)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *folder;

    for (int i = 0; i < TEST_LARGE_SIZE; ++i)
    {
        g_large[i] = (uint8_t)(i * 7 + i / 251);
    }

    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "text", "abcd", 4);
    test_gsys_AddFile(&package, "large", g_large, TEST_LARGE_SIZE);
    test_gsys_AddFile(&package, "empty", "", 0);
    folder = test_gsys_OpenDirectory(&package, "sound");
    test_gsys_AddFile(&package, "roguetitle_SNG", "song one", 8);
    test_gsys_AddFile(&package, "title_SNG", "song two", 8);
    test_gsys_CloseDirectory(&package, folder);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
}

static int group_setup(void **state)
{
    (void)state;

    /* Without this a Debug build shows a message box in abort() and waits for a click. */
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    build_archive();

    if (!test_gsys_StartSession() || !test_gsys_WriteArchive(&g_archive) || !test_gsys_StartManager())
    {
        test_gsys_StopSession();
        return -1;
    }

    game_ThreadIndex_704FF0 = test_gsys_Thread();
    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();
    return 0;
}

static int files_setup(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");

    for (int i = 0; i < TEST_SONG_SLOTS; ++i)
    {
        audio_SongTab_64ADF0[i].id = -1;
        audio_SongTab_64ADF0[i].song_data = NULL;
    }

    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
    return game_DataResourceId_7051F0 == 0 ? 0 : -1;
}

/* data_LoadRawData_469060 */

static jmp_buf g_after_abort;

static void __cdecl catch_abort(int signal_number)
{
    (void)signal_number;
    longjmp(g_after_abort, 1);
}

static char g_report[512];

static void keep_report(const char *text)
{
    if (strncmp(text, "[assert]", 8) == 0)
    {
        snprintf(g_report, sizeof(g_report), "%s", text);
    }
}

/* Loads a file. NULL when that ends the program. */
static void *load_or_end(const char *path)
{
    char folder[MAX_PATH];
    void(__cdecl * old_handler)(int) = signal(SIGABRT, catch_abort);
    void *volatile data = NULL;

    /* The report of the failure goes to a file in the current folder. */
    GetCurrentDirectoryA(sizeof(folder), folder);
    SetCurrentDirectoryA(test_gsys_TempFolder());

#pragma warning(suppress : 4611) /* No object needs a destructor. */
    if (setjmp(g_after_abort) == 0)
    {
        data = data_LoadRawData_469060(path, 0);
    }

    signal(SIGABRT, old_handler);
    DeleteFileA("ASSERT_FAIL.LOG");
    SetCurrentDirectoryA(folder);

    return data;
}

static void test_data_file_is_loaded(void **state)
{
    char *text;
    uint8_t *large;

    (void)state;
    text = data_LoadRawData_469060("text", 0);
    large = data_LoadRawData_469060("large", 0x100);
    assert_memory_equal(text, "abcd", 4);
    assert_memory_equal(large, g_large, TEST_LARGE_SIZE);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - 4 - TEST_LARGE_SIZE);
    gsys_free_584960(text);
    gsys_free_584960(large);
}

static void test_data_flags_reach_the_memory_manager(void **state)
{
    char *kept;

    (void)state;
    kept = data_LoadRawData_469060("text", GSYS_MEM_PERSISTENT2);
    gsys_FreeSecondaryBlocks_5846C0();
    assert_memory_equal(kept, "abcd", 4);
    gsys_free_584960(kept);
}

static void test_data_failure_ends_the_program(void **state)
{
    (void)state;

    /* The engine reports only the first failure of a program. */
    gsys_SetLogSink(keep_report);
    assert_null(load_or_end("missing"));
    gsys_SetLogSink(NULL);
    assert_non_null(strstr(g_report, "\"missing\": not found"));

    assert_null(load_or_end("empty"));
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_null(load_or_end("text"));
}

/* A source whose file grows or shrinks with every lookup. */

static const char *const g_versions[] = {"first version", "2nd", "the third version is the longest"};
static int g_finds;

static bool find_version(void *context, const char *package, const char *path, struct gsys_source_file *file)
{
    (void)context;

    if (strcmp(package, "data") != 0 || strcmp(path, "changing") != 0)
    {
        return false;
    }

    file->file = (void *)g_versions[g_finds % 3];
    file->size = (int)strlen(g_versions[g_finds % 3]);
    file->wantsCache = false;
    ++g_finds;
    return true;
}

static bool read_version(void *context, void *file, int offset, int size, void *buffer)
{
    (void)context;
    memcpy(buffer, (const char *)file + offset, (size_t)size);
    return true;
}

static void release_version(void *context, void *file)
{
    (void)context;
    (void)file;
}

static void test_data_size_and_content_are_of_one_file(void **state)
{
    static const struct gsys_source source = {"changing", NULL, find_version, read_version, release_version};

    (void)state;
    assert_true(gsys_AddSource(&source, 0));

    for (g_finds = 0; g_finds < 3;)
    {
        const char *expected = g_versions[g_finds];
        int size = (int)strlen(expected);
        char *data;

        data = load_or_end("changing");
        assert_non_null(data);
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - size);
        assert_memory_equal(data, expected, (size_t)size);
        gsys_free_584960(data);
    }

    assert_true(gsys_RemoveSource(&source));
}

/* Songs */

static int load_song(int song_id)
{
    return audio_LoadSong_45D4B4(test_gsys_Thread(), song_id);
}

static int used_slots(void)
{
    int count = 0;

    for (int i = 0; i < TEST_SONG_SLOTS; ++i)
    {
        count += audio_SongTab_64ADF0[i].id != -1;
    }

    return count;
}

static void assert_song_is_not_there(int song_id)
{
    assert_null(audio_GetSongData_45D6C0(song_id));
    assert_int_equal(used_slots(), 0);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory);
}

static void test_song_is_loaded_once(void **state)
{
    void *data;

    (void)state;
    assert_int_equal(load_song(TEST_SONG), 1);
    data = audio_GetSongData_45D6C0(TEST_SONG);
    assert_memory_equal(data, "song one", 8);
    assert_int_equal(load_song(TEST_SONG), 1);
    assert_ptr_equal(audio_GetSongData_45D6C0(TEST_SONG), data);
    assert_int_equal(used_slots(), 1);
    assert_int_equal(load_song(TEST_OTHER_SONG), 1);
    assert_memory_equal(audio_GetSongData_45D6C0(TEST_OTHER_SONG), "song two", 8);
    audio_FreeSongs_45D624(TEST_SONG);
    assert_int_equal(used_slots(), 1);
    audio_FreeSongs_45D624(-1);
    assert_song_is_not_there(TEST_SONG);
}

static void test_song_without_file(void **state)
{
    (void)state;
    assert_int_equal(load_song(TEST_MISSING_SONG), 0);
    assert_song_is_not_there(TEST_MISSING_SONG);
    assert_int_equal(load_song(TEST_UNKNOWN_SONG), 0);
    assert_song_is_not_there(TEST_UNKNOWN_SONG);
}

static void test_song_read_error(void **state)
{
    (void)state;
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_int_equal(load_song(TEST_SONG), 0);
    test_gsys_UnlockData();
    assert_song_is_not_there(TEST_SONG);

    /* The slot can be used again. */
    assert_int_equal(load_song(TEST_SONG), 1);
    assert_memory_equal(audio_GetSongData_45D6C0(TEST_SONG), "song one", 8);
    audio_FreeSongs_45D624(-1);
}

static void test_song_table_is_full(void **state)
{
    (void)state;

    for (int i = 0; i < TEST_SONG_SLOTS; ++i)
    {
        audio_SongTab_64ADF0[i].id = 100 + i;
    }

    assert_int_equal(load_song(TEST_SONG), 0);
    assert_null(audio_GetSongData_45D6C0(TEST_SONG));
    audio_FreeSongs_45D624(105);
    assert_int_equal(load_song(TEST_SONG), 1);
    assert_int_equal(audio_SongTab_64ADF0[5].id, TEST_SONG);
    audio_FreeSongs_45D624(-1);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_data_file_is_loaded, files_setup),
        cmocka_unit_test_setup(test_data_flags_reach_the_memory_manager, files_setup),
        cmocka_unit_test_setup(test_data_failure_ends_the_program, files_setup),
        cmocka_unit_test_setup(test_data_size_and_content_are_of_one_file, files_setup),
        cmocka_unit_test_setup(test_song_is_loaded_once, files_setup),
        cmocka_unit_test_setup(test_song_without_file, files_setup),
        cmocka_unit_test_setup(test_song_read_error, files_setup),
        cmocka_unit_test_setup(test_song_table_is_full, files_setup),
    };

    return cmocka_run_group_tests_name("game_files", tests, group_setup, group_teardown);
}
