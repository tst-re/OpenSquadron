/**
 * @file test_snd_dsound.c
 * @brief The DirectSound output of the sound library on stand-ins for DirectSound, the timer and the HAL library.
 *
 * The tests check what the output does with the device, and that it writes the same sound as the output to memory of
 * the other tests. The path with a notification thread is not covered.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <string.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd_dsound/snd_dsound.h"

#include "snd_test_device.h"
#include "snd_test_files.h"
#include "snd_test_render.h"

/* 10 seconds: longer than the ring of the device (2 seconds), so the writing wraps around. */
#define TEST_SONG_BLOCKS 510
#define TEST_BLOCK_VALUES (432 * SND_TEST_CHANNELS)

static struct snd_test_group_files test_Groups;
static _Alignas(8) uint8_t test_Song[SND_TEST_SONG_CAPACITY];
static int16_t test_Expected[TEST_SONG_BLOCKS][TEST_BLOCK_VALUES];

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

/* Compares the next blocks of the device with the song as the output to memory gives it. */
static void test_CompareBlocks(int first, int end)
{
    int i;

    for (i = first; i < end; ++i)
    {
        const int16_t *block = snd_test_FireTimer();

        assert_non_null(block);
        assert_memory_equal(block, test_Expected[i], sizeof(test_Expected[i]));
    }
}

/* Builds the files and renders the song with the output to memory. */
static int test_RenderExpected(void **state)
{
    int i;

    (void)state;
    snd_test_BuildGroups(&test_Groups);
    snd_test_BuildSong(test_Song);

    if (!snd_test_Start(&snd_test_GameSettings) || snd_test_BlockFrames() * SND_TEST_CHANNELS != TEST_BLOCK_VALUES)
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

        memcpy(test_Expected[i], block, sizeof(test_Expected[i]));
    }

    snd_test_Stop();

    return 0;
}

static int test_StartDevice(void **state)
{
    (void)state;
    return snd_test_StartWithOutput(&snd_DSoundOutput, &snd_test_GameSettings) ? 0 : -1;
}

static int test_StopDevice(void **state)
{
    (void)state;
    snd_test_Stop();
    snd_test_FreeDevice();
    snd_test_SetNoDevice(false);

    return 0;
}

static void test_snd_dsound_start_opens_the_device_with_the_game_settings(void **state)
{
    struct snd_test_device_state device = snd_test_GetDeviceState();

    (void)state;
    assert_int_equal(device.frequency, 22050);
    assert_int_equal(device.channels, 2);
    assert_int_equal(device.bitsPerSample, 16);
    /* The device, the primary and the secondary buffer. */
    assert_int_equal(device.openObjects, 3);
    assert_int_equal(device.timerPeriods, 1);
    assert_true(device.timerRunning);
}

static void test_snd_dsound_mixes_340_ms_ahead_in_a_ring_of_2_seconds(void **state)
{
    (void)state;
    /* An effect is heard this much later than it starts. 7496 or 7497 frames of 4 bytes at 22050 Hz, by the precision
     * of the x87, rounded up to 16 bytes. */
    assert_int_in_range(snd_MixAheadBytes_6E199C, 29984, 30000);
    assert_int_equal(snd_test_GetDeviceState().bufferBytes, 2 * 22050 * 4);
}

static void test_snd_dsound_writes_the_same_sound_as_the_memory_output(void **state)
{
    (void)state;
    test_StartSong();
    test_CompareBlocks(0, TEST_SONG_BLOCKS);
    /* The ring was full once: the end of the last block is less than all bytes written. */
    assert_true(snd_test_GetDeviceState().writePosition < (int)sizeof(test_Expected));
}

static void test_snd_dsound_pause_stops_the_buffer_and_goes_on_where_it_stopped(void **state)
{
    int i;

    (void)state;
    test_StartSong();
    test_CompareBlocks(0, 30);
    assert_true(snd_test_GetDeviceState().playing);

    snd_SetTimerActive_593DBA(1);

    for (i = 0; i < 10; ++i)
    {
        assert_null(snd_test_FireTimer());
    }

    assert_false(snd_test_GetDeviceState().playing);
    snd_SetTimerActive_593DBA(0);
    test_CompareBlocks(30, 100);
    assert_true(snd_test_GetDeviceState().playing);
}

static void test_snd_dsound_restart_changes_the_buffer_on_the_open_device(void **state)
{
    struct snd_test_settings settings = snd_test_GameSettings;
    struct snd_test_device_state device;

    (void)state;
    settings.frequency = 44100;
    assert_true(snd_test_Restart(&settings));

    device = snd_test_GetDeviceState();
    assert_int_equal(device.frequency, 44100);
    assert_int_equal(device.openObjects, 3);
    assert_int_equal(device.timerPeriods, 1);
    assert_non_null(snd_test_FireTimer());

    assert_true(snd_test_Restart(&snd_test_GameSettings));
    test_StartSong();
    test_CompareBlocks(0, 30);
}

static void test_snd_dsound_restart_clears_the_pause(void **state)
{
    (void)state;
    snd_SetTimerActive_593DBA(1);
    assert_null(snd_test_FireTimer());
    assert_true(snd_test_Restart(&snd_test_GameSettings));
    assert_non_null(snd_test_FireTimer());
}

static void test_snd_dsound_mix_buffer_is_freed_with_the_buffer_of_the_device(void **state)
{
    (void)state;
    assert_int_equal(test_StartDevice(state), 0);
    assert_non_null(snd_MixBuffer_6E1970);
    snd_ShutdownKeepDevice_593D7B();
    assert_null(snd_MixBuffer_6E1970);

    assert_true(snd_test_Restart(&snd_test_GameSettings));
    assert_non_null(snd_MixBuffer_6E1970);
    snd_test_Stop();
    assert_null(snd_MixBuffer_6E1970);
}

static void test_snd_dsound_stop_closes_everything(void **state)
{
    struct snd_test_device_state device;

    (void)state;
    assert_int_equal(test_StartDevice(state), 0);
    assert_non_null(snd_test_FireTimer());
    test_StopDevice(state);

    device = snd_test_GetDeviceState();
    assert_int_equal(device.openObjects, 0);
    assert_int_equal(device.timerPeriods, 0);
    assert_false(device.timerRunning);
    assert_false(device.playing);
}

static void test_snd_dsound_start_without_a_device_fails(void **state)
{
    (void)state;
    snd_test_SetNoDevice(true);
    assert_int_not_equal(test_StartDevice(state), 0);
    assert_int_equal(snd_test_GetDeviceState().openObjects, 0);
    assert_false(snd_test_GetDeviceState().timerRunning);

    /* The next start works. */
    snd_test_SetNoDevice(false);
    assert_int_equal(test_StartDevice(state), 0);
    assert_non_null(snd_test_FireTimer());
}

static void test_snd_dsound_speech_pump_runs_without_a_device(void **state)
{
    (void)state;
    snd_SetOutput(&snd_DSoundOutput);
    snd_StreamInit_59DAAF();
    assert_true(snd_test_GetDeviceState().pumpRunning);
    snd_StreamShutdown_59DB7C();
    assert_false(snd_test_GetDeviceState().pumpRunning);
}

int main(void)
{
#define TEST_ON_DEVICE(test) cmocka_unit_test_setup_teardown(test, test_StartDevice, test_StopDevice)
    const struct CMUnitTest snd_dsound_tests[] = {
        TEST_ON_DEVICE(test_snd_dsound_start_opens_the_device_with_the_game_settings),
        TEST_ON_DEVICE(test_snd_dsound_mixes_340_ms_ahead_in_a_ring_of_2_seconds),
        TEST_ON_DEVICE(test_snd_dsound_writes_the_same_sound_as_the_memory_output),
        TEST_ON_DEVICE(test_snd_dsound_pause_stops_the_buffer_and_goes_on_where_it_stopped),
        TEST_ON_DEVICE(test_snd_dsound_restart_changes_the_buffer_on_the_open_device),
        TEST_ON_DEVICE(test_snd_dsound_restart_clears_the_pause),
        cmocka_unit_test_teardown(test_snd_dsound_mix_buffer_is_freed_with_the_buffer_of_the_device, test_StopDevice),
        cmocka_unit_test(test_snd_dsound_stop_closes_everything),
        cmocka_unit_test_teardown(test_snd_dsound_start_without_a_device_fails, test_StopDevice),
        cmocka_unit_test(test_snd_dsound_speech_pump_runs_without_a_device),
    };

    return cmocka_run_group_tests(snd_dsound_tests, test_RenderExpected, NULL);
}
