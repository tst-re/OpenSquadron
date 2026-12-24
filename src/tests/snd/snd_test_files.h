#pragma once

/**
 * @file snd_test_files.h
 * @brief Builds small valid sound files in memory: audio groups, a song and a speech bank.
 *
 * The layouts are described in docs/formats/snd.md, snd-macro.md, sng.md and speech.md.
 */

#include <stddef.h>
#include <stdint.h>

/* Contents of the group files. */
#define SND_TEST_SONG_GROUP 1u
#define SND_TEST_EFFECT_GROUP 2u
#define SND_TEST_SONG_ID 0u
#define SND_TEST_EFFECT_ID 5

/** @brief Length of the effect until its release, in ms. */
#define SND_TEST_EFFECT_MS 100

/** @brief Size of the buffer for snd_test_BuildSong. */
#define SND_TEST_SONG_CAPACITY 512u

/** @brief Size of the buffer for snd_test_BuildSpeechBank. */
#define SND_TEST_SPEECH_CAPACITY 8192u

/* Streams of the speech bank. */
#define SND_TEST_SPEECH_COUNT 2u
#define SND_TEST_SPEECH_8K 0u  /* 8000 Hz: 30 coded frames, 10 frames of silence */
#define SND_TEST_SPEECH_16K 1u /* 16000 Hz: 60 coded frames */

/** @brief The four files of the audio groups; the sizes are the used bytes. */
struct snd_test_group_files
{
    _Alignas(8) uint8_t proj[512];
    _Alignas(8) uint8_t pool[256];
    _Alignas(8) uint8_t sdir[64];
    _Alignas(8) uint8_t samp[256];
    size_t projSize;
    size_t poolSize;
    size_t sdirSize;
    size_t sampSize;
};

/**
 * @brief Builds a song group and an effect group.
 * @param files Receives the files.
 * @details The song group has one instrument (macro 1 on program key 0) and song SND_TEST_SONG_ID. The effect group has
 *          effect SND_TEST_EFFECT_ID (macro 2), which ends on its own. Both play sample 1: 100 values at 22050 Hz in a
 *          loop, a tone of 220 Hz at key 60.
 */
void snd_test_BuildGroups(struct snd_test_group_files *files);

/**
 * @brief Builds a song with one track that changes the tempo and loops.
 * @param song Buffer of SND_TEST_SONG_CAPACITY bytes, on a 4-byte boundary.
 * @return Size of the file.
 * @details One pass lasts 1.5 s: tempo 120 with a note from 0 to 0.25 s, from 0.5 s tempo 60 with a note until 1 s.
 */
size_t snd_test_BuildSong(uint8_t *song);

/**
 * @brief Builds a speech bank with SND_TEST_SPEECH_COUNT streams.
 * @param bank Buffer of SND_TEST_SPEECH_CAPACITY bytes, on a 4-byte boundary. Its rest is set to 0, so the library can
 *             read 1024 bytes from the start of every stream.
 * @return Size of the file.
 */
size_t snd_test_BuildSpeechBank(uint8_t *bank);
