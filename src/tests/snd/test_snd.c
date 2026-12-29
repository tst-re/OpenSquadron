/**
 * @file test_snd.c
 * @brief Renders of synthetic sound files: start and stop of the sound library, songs, effects, speech and pause.
 *
 * The tests check what can be calculated from the files (when a note starts and ends, when a song loops) and the
 * checksum of the whole sound. A changed checksum means that the library sounds different.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"

#include "snd_test_files.h"
#include "snd_test_render.h"

#define TEST_NO_SONG 0xFFFFFFFFu
#define TEST_NO_STREAM ((void *)-1)

/* Checksums of the renders (FNV-1a), the same in Debug and Release. */
#define TEST_SONG_CHECKSUM 293836916u
#define TEST_SPEECH_CHECKSUM 312769351u
#define TEST_MIX_CHECKSUM 255568701u

static struct snd_test_group_files test_Groups;
static _Alignas(8) uint8_t test_Song[SND_TEST_SONG_CAPACITY];
static _Alignas(8) uint8_t test_Speech[SND_TEST_SPEECH_CAPACITY];

/* Loudest value of the last blocks and a checksum of all blocks since the start. */
struct test_render
{
    uint32_t checksum;
    int peak;
};

static struct test_render test_Render(void)
{
    struct test_render render = {2166136261u, 0};

    return render;
}

static int test_BlocksOf(double seconds)
{
    return (int)(seconds * snd_test_GameSettings.frequency / snd_test_BlockFrames());
}

/* Renders blocks; peak then holds the loudest value among them. */
static void test_RenderBlocks(struct test_render *render, int blocks)
{
    render->peak = 0;

    while (blocks-- > 0)
    {
        const int16_t *block = snd_test_RenderBlock();
        int i;

        assert_non_null(block);

        for (i = 0; i < snd_test_BlockFrames() * SND_TEST_CHANNELS; ++i)
        {
            int value = abs(block[i]);

            render->peak = value > render->peak ? value : render->peak;
            render->checksum = (render->checksum ^ (uint8_t)block[i]) * 16777619u;
            render->checksum = (render->checksum ^ (uint8_t)((uint16_t)block[i] >> 8)) * 16777619u;
        }
    }
}

/* Renders up to a time since the start of the library. */
static void test_RenderUntil(struct test_render *render, int *position, double seconds)
{
    int end = test_BlocksOf(seconds);

    test_RenderBlocks(render, end - *position);
    *position = end;
}

static void test_LoadGroup(unsigned int groupId)
{
    assert_int_equal(snd_InitInstrument_596DB2((snd_AudioGroup *)test_Groups.proj, (uint16_t)groupId, test_Groups.samp,
                                               (uint16_t *)test_Groups.sdir,
                                               (snd_AudioGroupPoolHeader *)test_Groups.pool),
                     1);
}

/* Starts the song as the game does: without options, then with a volume. */
static unsigned int test_StartSong(void)
{
    unsigned int song;

    test_LoadGroup(SND_TEST_SONG_GROUP);
    song = snd_StartSongPageLocked_597258(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, test_Song, NULL);
    assert_int_not_equal(song, TEST_NO_SONG);
    snd_PageSetVolumeLocked_594EE1(127, 0, song, 0);

    return song;
}

/* Loads the effects and sets their volume, which is 0 after the start. */
static void test_LoadEffects(void)
{
    test_LoadGroup(SND_TEST_EFFECT_GROUP);
    snd_SendCommand_5933DA(127, 0, 0xFE);
}

static void *test_OpenStream(unsigned int index)
{
    void *stream = snd_StreamCodecOpen_59D0B0(index, 0, 0xFF, 127, 64, 0, 0);

    assert_ptr_not_equal(stream, TEST_NO_STREAM);

    return stream;
}

static int test_BuildFiles(void **state)
{
    (void)state;
    snd_test_BuildGroups(&test_Groups);
    snd_test_BuildSong(test_Song);
    snd_test_BuildSpeechBank(test_Speech);

    return 0;
}

static int test_StartGame(void **state)
{
    (void)state;
    return snd_test_Start(&snd_test_GameSettings) ? 0 : -1;
}

static int test_StopGame(void **state)
{
    (void)state;
    snd_test_Stop();
    return 0;
}

/* Start and stop */

static void test_snd_start_opens_the_output_with_the_game_settings(void **state)
{
    struct snd_test_output_state output = snd_test_GetOutputState();

    (void)state;
    assert_int_equal(snd_IsInitialized_593DB0(), 1);
    assert_int_equal(*snd_GetActiveFrequencyPtr_593B74(), 22050);
    assert_int_equal(output.frequency, 22050);
    assert_int_equal(output.channels, 2);
    assert_int_equal(output.bitsPerSample, 16);
    assert_true(output.bufferOpen);
    /* A fiftieth of a second, rounded down to a multiple of 16. */
    assert_int_equal(snd_test_BlockFrames(), 432);
}

static void test_snd_start_block_length_follows_the_frequency(void **state)
{
    static const struct
    {
        int frequency;
        int blockFrames;
    } cases[] = {{11025, 208}, {22050, 432}, {44100, 880}};

    size_t i;

    (void)state;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        struct snd_test_settings settings = snd_test_GameSettings;

        settings.frequency = cases[i].frequency;
        assert_true(snd_test_Start(&settings));
        assert_int_equal(snd_test_BlockFrames(), cases[i].blockFrames);
        assert_non_null(snd_test_RenderBlock());
        snd_test_Stop();
    }
}

static void test_snd_block_that_does_not_fit_is_not_returned(void **state)
{
    struct snd_test_settings settings = snd_test_GameSettings;

    (void)state;
    settings.frequency = 48000;
    assert_true(snd_test_Start(&settings));
    assert_true(snd_test_BlockFrames() > SND_TEST_MAX_BLOCK_FRAMES);
    assert_null(snd_test_RenderBlock());
    snd_test_Stop();
}

static void test_snd_start_without_sounds_is_silent(void **state)
{
    struct test_render render = test_Render();

    (void)state;
    test_RenderBlocks(&render, 10);
    assert_int_equal(render.peak, 0);
    assert_false(snd_test_AnyVoiceActive());
}

static void test_snd_stop_closes_everything(void **state)
{
    struct snd_test_output_state output;

    (void)state;
    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_non_null(snd_test_RenderBlock());
    snd_test_Stop();

    output = snd_test_GetOutputState();
    assert_int_equal(snd_IsInitialized_593DB0(), 0);
    assert_false(output.deviceOpen);
    assert_false(output.bufferOpen);
    assert_null(snd_test_RenderBlock());
}

static void test_snd_mixing_runs_with_24_bit_precision(void **state)
{
    unsigned int before = _control87(0, 0) & _MCW_PC;

    (void)state;
    assert_int_not_equal(before, _PC_24);
    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_non_null(snd_test_RenderBlock());
    assert_int_equal(_control87(0, 0) & _MCW_PC, _PC_24);

    snd_test_Stop();
    assert_int_equal(_control87(0, 0) & _MCW_PC, before);
}

static void test_snd_restart_changes_the_settings_on_the_open_device(void **state)
{
    struct snd_test_settings settings = snd_test_GameSettings;
    struct test_render render = test_Render();
    int openCalls = snd_test_GetOutputState().openCalls;

    (void)state;
    settings.frequency = 44100;
    settings.config = 1;
    assert_true(snd_test_Restart(&settings));
    assert_int_equal(snd_test_BlockFrames(), 880);
    assert_int_equal(snd_test_GetOutputState().frequency, 44100);
    assert_true(snd_test_GetOutputState().deviceOpen);
    assert_int_equal(snd_test_GetOutputState().openCalls, openCalls);

    test_StartSong();
    test_RenderBlocks(&render, 5);
    assert_true(render.peak > 1000);
}

static void test_snd_mixer_lock_lives_as_long_as_the_device_is_open(void **state)
{
    HANDLE semaphore;

    (void)state;
    assert_true(snd_test_Start(&snd_test_GameSettings));
    semaphore = snd_MixSemaphore_6E195C;
    assert_non_null(semaphore);
    assert_true(snd_test_Restart(&snd_test_GameSettings));
    assert_ptr_equal(snd_MixSemaphore_6E195C, semaphore);
    snd_test_Stop();
    assert_null(snd_MixSemaphore_6E195C);
}

static void test_snd_released_buffer_is_not_mixed_into(void **state)
{
    int lateLocks = snd_test_GetOutputState().lateLocks;

    (void)state;
    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_true(snd_test_Restart(&snd_test_GameSettings));
    assert_int_equal(snd_test_GetOutputState().lateLocks, lateLocks);
    assert_non_null(snd_test_RenderBlock());
    snd_test_Stop();
    assert_int_equal(snd_test_GetOutputState().lateLocks, lateLocks);
}

static void test_snd_start_without_an_output_fails(void **state)
{
    (void)state;
    assert_false(snd_test_StartWithOutput(NULL, &snd_test_GameSettings));
    assert_int_equal(snd_Startup_593CC1(22050, 20, 16, 7, 0, 0), 1);
    assert_int_equal(snd_IsInitialized_593DB0(), 0);

    /* Nothing to stop. */
    snd_ShutdownKeepDevice_593D7B();
    snd_ShutdownFull_593D46();
}

/* Songs */

static void test_snd_song_plays_its_notes_in_time(void **state)
{
    struct test_render render = test_Render();
    int position = 0;
    int firstNote;

    (void)state;
    test_StartSong();

    /* Tempo 120: a note from 0 to 0.25 s, then 40 ms of release. */
    test_RenderUntil(&render, &position, 0.20);
    firstNote = render.peak;
    assert_true(firstNote > 1000);
    test_RenderUntil(&render, &position, 0.36);
    test_RenderUntil(&render, &position, 0.46);
    assert_int_equal(render.peak, 0);

    /* Tempo 60 from 0.5 s: the second note has the same length in ticks, but lasts 0.5 s. */
    test_RenderUntil(&render, &position, 0.54);
    test_RenderUntil(&render, &position, 0.95);
    assert_true(render.peak > 1000);
    test_RenderUntil(&render, &position, 1.12);
    test_RenderUntil(&render, &position, 1.46);
    assert_int_equal(render.peak, 0);

    /* The loop at 1.5 s starts the first note again. */
    test_RenderUntil(&render, &position, 1.70);
    assert_true(render.peak > 1000);
}

static void test_snd_song_loop_is_counted(void **state)
{
    struct test_render render = test_Render();
    unsigned int song = test_StartSong();
    int position = 0;

    (void)state;
    test_RenderUntil(&render, &position, 1.45);
    assert_int_equal(snd_PageGetLoopCount_594668(song), 0);
    test_RenderUntil(&render, &position, 1.55);
    assert_int_equal(snd_PageGetLoopCount_594668(song), 1);
    test_RenderUntil(&render, &position, 3.50);
    assert_int_equal(snd_PageGetLoopCount_594668(song), 2);
}

static void test_snd_song_stop_ends_its_voices(void **state)
{
    struct test_render render = test_Render();
    unsigned int song = test_StartSong();

    (void)state;
    test_RenderBlocks(&render, 5);
    assert_true(snd_test_AnyVoiceActive());

    snd_SongPageStopLocked_594A6A(song);
    assert_false(snd_IsPageHandleValid_59471A(song));
    test_RenderBlocks(&render, 3);
    assert_false(snd_test_AnyVoiceActive());
    test_RenderBlocks(&render, 100);
    assert_int_equal(render.peak, 0);
}

static void test_snd_song_volume_zero_is_silent(void **state)
{
    struct test_render render = test_Render();
    unsigned int song = test_StartSong();

    (void)state;
    snd_PageSetVolumeLocked_594EE1(0, 0, song, 0);
    test_RenderBlocks(&render, 10);
    assert_int_equal(render.peak, 0);
}

static void test_snd_song_of_an_unknown_group_or_id_does_not_start(void **state)
{
    (void)state;
    test_LoadGroup(SND_TEST_SONG_GROUP);
    assert_int_equal(snd_StartSongPageLocked_597258(9, SND_TEST_SONG_ID, test_Song, NULL), TEST_NO_SONG);
    assert_int_equal(snd_StartSongPageLocked_597258(SND_TEST_SONG_GROUP, 9, test_Song, NULL), TEST_NO_SONG);
}

static void test_snd_song_without_data_does_not_start(void **state)
{
    struct test_render render = test_Render();
    snd_PageTransitionRequest request;
    unsigned int song = test_StartSong();
    unsigned int next = 0;

    (void)state;
    assert_int_equal(snd_StartSongPageLocked_597258(SND_TEST_SONG_GROUP, SND_TEST_SONG_ID, NULL, NULL), TEST_NO_SONG);

    /* A change to such a song still ends the old one. */
    memset(&request, 0, sizeof(request));
    request.outPageHandle = song;
    request.program = SND_TEST_SONG_GROUP;
    request.pageId = SND_TEST_SONG_ID;
    snd_PageCrossFadeLocked_59538D(&request, &next);
    assert_int_equal(next, TEST_NO_SONG);
    assert_false(snd_IsPageHandleValid_59471A(next));
    test_RenderBlocks(&render, 10);
    assert_false(snd_IsPageHandleValid_59471A(song));
}

static void test_snd_song_render_matches_its_checksum(void **state)
{
    struct test_render render = test_Render();

    (void)state;
    test_StartSong();
    test_RenderBlocks(&render, test_BlocksOf(4.0));
    assert_int_equal(render.checksum, TEST_SONG_CHECKSUM);
}

/* Pause */

static void test_snd_pause_mixes_nothing_and_goes_on_where_it_stopped(void **state)
{
    struct test_render render = test_Render();
    int i;

    (void)state;
    test_StartSong();
    test_RenderBlocks(&render, 30);

    snd_SetTimerActive_593DBA(1);

    for (i = 0; i < 10; ++i)
    {
        assert_null(snd_test_RenderBlock());
    }

    assert_false(snd_test_GetOutputState().playing);
    snd_SetTimerActive_593DBA(0);
    test_RenderBlocks(&render, test_BlocksOf(4.0) - 30);
    assert_int_equal(render.checksum, TEST_SONG_CHECKSUM);
}

/* Effects */

static void test_snd_effect_plays_once(void **state)
{
    struct test_render render = test_Render();
    int position = 1;

    (void)state;
    test_LoadEffects();
    snd_test_RenderBlock();
    assert_int_not_equal(snd_KeyOnPageLocked_58EE59(SND_TEST_EFFECT_ID, 255, 255), -1);

    test_RenderUntil(&render, &position, SND_TEST_EFFECT_MS / 1000.0);
    assert_true(render.peak > 1000);

    /* 40 ms of release, and up to two blocks each for the start, the wait and the release. */
    test_RenderUntil(&render, &position, SND_TEST_EFFECT_MS / 1000.0 + 0.14);
    assert_false(snd_test_AnyVoiceActive());
    test_RenderBlocks(&render, 50);
    assert_int_equal(render.peak, 0);
}

static void test_snd_effect_pan_moves_the_sound(void **state)
{
    const int16_t *block;
    int left = 0;
    int right = 0;
    int i;

    (void)state;
    test_LoadEffects();
    snd_test_RenderBlock();
    assert_int_not_equal(snd_KeyOnPageLocked_58EE59(SND_TEST_EFFECT_ID, 127, 0), -1);
    snd_test_RenderBlock();
    block = snd_test_RenderBlock();
    assert_non_null(block);

    for (i = 0; i < snd_test_BlockFrames(); ++i)
    {
        left = max(left, abs(block[2 * i]));
        right = max(right, abs(block[2 * i + 1]));
    }

    assert_true(left > 1000);
    assert_int_equal(right, 0);
}

static void test_snd_effect_of_an_unknown_id_does_not_start(void **state)
{
    (void)state;
    test_LoadEffects();
    assert_int_equal(snd_KeyOnPageLocked_58EE59(SND_TEST_EFFECT_ID + 1, 255, 255), -1);
    assert_false(snd_test_AnyVoiceActive());
}

/* Speech */

static void test_snd_speech_plays_to_its_end(void **state)
{
    struct test_render render = test_Render();
    float duration = 0.0f;
    void *stream;

    (void)state;
    assert_true(snd_test_StartSpeech(test_Speech));
    stream = test_OpenStream(SND_TEST_SPEECH_8K);
    test_RenderBlocks(&render, 25);
    assert_true(render.peak > 1000);
    assert_true(snd_StreamGetPosition_59D9A3(stream, &duration) > 0.2f);
    assert_true(duration > 0.2f);

    /* 40 frames of 20 ms, the start and the end of the stream. */
    test_RenderBlocks(&render, test_BlocksOf(0.8));
    assert_false(snd_IsSoundActive_59D527(stream));
    test_RenderBlocks(&render, 10);
    assert_int_equal(render.peak, 0);
    assert_true(snd_test_StopSpeech());
}

static void test_snd_speech_renders_match_their_checksum(void **state)
{
    struct test_render render = test_Render();
    unsigned int i;

    (void)state;
    assert_true(snd_test_StartSpeech(test_Speech));

    for (i = 0; i < SND_TEST_SPEECH_COUNT; ++i)
    {
        test_OpenStream(i);
        test_RenderBlocks(&render, test_BlocksOf(1.2));
        assert_false(snd_test_AnyVoiceActive());
    }

    assert_true(snd_test_StopSpeech());
    assert_int_equal(render.checksum, TEST_SPEECH_CHECKSUM);
}

static void test_snd_speech_stops_while_streams_play(void **state)
{
    struct test_render render = test_Render();

    (void)state;
    assert_true(snd_test_StartSpeech(test_Speech));
    assert_true(snd_test_GetOutputState().pumpRunning);
    test_OpenStream(SND_TEST_SPEECH_8K);
    test_OpenStream(SND_TEST_SPEECH_16K);
    test_RenderBlocks(&render, 20);
    test_OpenStream(SND_TEST_SPEECH_8K);
    assert_true(snd_test_StopSpeech());
    assert_false(snd_test_GetOutputState().pumpRunning);
}

static void test_snd_speech_index_past_the_bank_does_not_open(void **state)
{
    (void)state;
    assert_true(snd_test_StartSpeech(test_Speech));
    assert_ptr_equal(snd_StreamCodecOpen_59D0B0(SND_TEST_SPEECH_COUNT, 0, 0xFF, 127, 64, 0, 0), TEST_NO_STREAM);
    assert_true(snd_test_StopSpeech());
}

static void test_snd_speech_without_an_output_does_not_play(void **state)
{
    void *stream;

    (void)state;
    snd_SetOutput(NULL);
    assert_true(snd_test_StartSpeech(test_Speech));
    stream = test_OpenStream(SND_TEST_SPEECH_8K);
    assert_true(snd_IsSoundActive_59D527(stream));

    /* The stop does not wait for a pump that never runs. */
    snd_StreamShutdown_59DB7C();
    assert_false(snd_IsSoundActive_59D527(stream));
}

/* Everything together */

static uint32_t test_RenderMix(void)
{
    struct test_render render = test_Render();

    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_true(snd_test_StartSpeech(test_Speech));
    test_StartSong();
    test_LoadEffects();
    test_RenderBlocks(&render, 7);
    test_OpenStream(SND_TEST_SPEECH_16K);
    test_RenderBlocks(&render, 20);
    assert_int_not_equal(snd_KeyOnPageLocked_58EE59(SND_TEST_EFFECT_ID, 90, 30), -1);
    test_RenderBlocks(&render, 100);
    assert_true(snd_test_StopSpeech());
    snd_test_Stop();

    return render.checksum;
}

static void test_snd_song_effect_and_speech_together_match_their_checksum(void **state)
{
    (void)state;
    assert_int_equal(test_RenderMix(), TEST_MIX_CHECKSUM);
}

static void test_snd_render_does_not_depend_on_the_one_before(void **state)
{
    struct test_render render = test_Render();
    uint32_t checksum = test_RenderMix();

    (void)state;
    /* A render that stops in the middle of its notes leaves the voices in another state. */
    assert_true(snd_test_Start(&snd_test_GameSettings));
    test_StartSong();
    test_RenderBlocks(&render, 3);
    snd_test_Stop();

    assert_int_equal(test_RenderMix(), checksum);
}

/* The levels of the switch -s and of the 3D sound option: the port plays all of them at the best quality. */
static void test_snd_output_level_does_not_change_the_sound(void **state)
{
    struct snd_test_settings settings = snd_test_GameSettings;
    struct test_render render;
    uint8_t level;

    (void)state;

    for (level = 0; level <= 3; ++level)
    {
        render = test_Render();
        settings.levelFlags = level;
        assert_true(snd_test_Start(&settings));
        test_StartSong();
        test_RenderBlocks(&render, test_BlocksOf(4.0));
        snd_test_Stop();
        assert_int_equal(render.checksum, TEST_SONG_CHECKSUM);
    }
}

int main(void)
{
#define TEST_IN_GAME(test) cmocka_unit_test_setup_teardown(test, test_StartGame, test_StopGame)
    const struct CMUnitTest snd_tests[] = {
        TEST_IN_GAME(test_snd_start_opens_the_output_with_the_game_settings),
        cmocka_unit_test(test_snd_start_block_length_follows_the_frequency),
        cmocka_unit_test(test_snd_block_that_does_not_fit_is_not_returned),
        TEST_IN_GAME(test_snd_start_without_sounds_is_silent),
        cmocka_unit_test(test_snd_stop_closes_everything),
        cmocka_unit_test(test_snd_mixing_runs_with_24_bit_precision),
        TEST_IN_GAME(test_snd_restart_changes_the_settings_on_the_open_device),
        cmocka_unit_test(test_snd_mixer_lock_lives_as_long_as_the_device_is_open),
        cmocka_unit_test(test_snd_released_buffer_is_not_mixed_into),
        cmocka_unit_test(test_snd_start_without_an_output_fails),
        TEST_IN_GAME(test_snd_song_plays_its_notes_in_time),
        TEST_IN_GAME(test_snd_song_loop_is_counted),
        TEST_IN_GAME(test_snd_song_stop_ends_its_voices),
        TEST_IN_GAME(test_snd_song_volume_zero_is_silent),
        TEST_IN_GAME(test_snd_song_of_an_unknown_group_or_id_does_not_start),
        TEST_IN_GAME(test_snd_song_without_data_does_not_start),
        TEST_IN_GAME(test_snd_song_render_matches_its_checksum),
        TEST_IN_GAME(test_snd_pause_mixes_nothing_and_goes_on_where_it_stopped),
        TEST_IN_GAME(test_snd_effect_plays_once),
        TEST_IN_GAME(test_snd_effect_pan_moves_the_sound),
        TEST_IN_GAME(test_snd_effect_of_an_unknown_id_does_not_start),
        TEST_IN_GAME(test_snd_speech_plays_to_its_end),
        TEST_IN_GAME(test_snd_speech_renders_match_their_checksum),
        TEST_IN_GAME(test_snd_speech_stops_while_streams_play),
        TEST_IN_GAME(test_snd_speech_index_past_the_bank_does_not_open),
        cmocka_unit_test(test_snd_speech_without_an_output_does_not_play),
        cmocka_unit_test(test_snd_song_effect_and_speech_together_match_their_checksum),
        cmocka_unit_test(test_snd_render_does_not_depend_on_the_one_before),
        cmocka_unit_test(test_snd_output_level_does_not_change_the_sound),
    };
#undef TEST_IN_GAME

    return cmocka_run_group_tests(snd_tests, test_BuildFiles, NULL);
}
