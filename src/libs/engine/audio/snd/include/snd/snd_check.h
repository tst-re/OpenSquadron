#pragma once

/**
 * @file snd_check.h
 * @brief Checks of the sound files before the library reads them.
 *
 * The library follows the offsets of its files without checks. These functions find the damage that would make it read
 * or write outside its memory, divide by zero or never return. They do not judge the sound: a file that only sounds
 * wrong passes. The rules are in docs/formats/snd.md, snd-macro.md, sng.md and speech.md, section "Checks".
 *
 * They read the files with explicit sizes and byte order, do not change them, need no started library and call no other
 * module. The game does not call them.
 *
 * Every size is the number of bytes that can be read at the pointer. A program may load a file into a larger buffer, set
 * the rest to 0 and pass the size of the buffer; the sample data of the game needs that (SND_SAMPLE_PADDING).
 *
 * The checks of pool_SND and of songs need memory of their own for a moment. When there is none they return a text, too.
 *
 * The result holds as long as the checked bytes do not change, and for groups that are loaded from one set of files. It
 * covers songs up to their normal speed (snd_PageSetSpeed_594B24 with 256).
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Bytes of 0 after samp_SND that are enough for the interpolation of every sample inside the file. */
#define SND_SAMPLE_PADDING 22

/** @brief Highest tempo of a song in beats per minute. */
#define SND_MAX_TEMPO 1000

/**
 * @brief Checks proj_SND: the chain of groups, their id lists, descriptor tables, song records and effects.
 * @param proj Content of the file.
 * @param size Bytes that can be read at @p proj.
 * @return NULL when the library can use the file, else a static text that names the first problem.
 * @details Ids of objects that do not exist are allowed: the library skips them.
 */
const char *snd_CheckProj(const void *proj, size_t size);

/**
 * @brief Checks pool_SND: the four sections, the sizes of their records and the macros.
 * @param pool Content of the file.
 * @param size Bytes that can be read at @p pool.
 * @return NULL when the library can use the file, else a static text that names the first problem.
 * @details Follows every path through every macro. A path must not leave its macro, and must not come back to the same
 *          place without a wait that is certain.
 */
const char *snd_CheckPool(const void *pool, size_t size);

/**
 * @brief Checks sdir_SND, and that its samples lie inside samp_SND.
 * @param sdir Content of sdir_SND.
 * @param sdirSize Bytes that can be read at @p sdir.
 * @param sampSize Bytes that can be read of samp_SND, with the padding (SND_SAMPLE_PADDING).
 * @return NULL when the library can use the files, else a static text that names the first problem.
 */
const char *snd_CheckSamples(const void *sdir, size_t sdirSize, size_t sampSize);

/**
 * @brief Checks a song: tracks, regions, controller streams and the tempo table.
 * @param song Content of the file.
 * @param size Bytes that can be read at @p song.
 * @return NULL when the library can use the file, else a static text that names the first problem.
 * @details The result does not depend on the group the song plays with, nor on the output rate.
 */
const char *snd_CheckSong(const void *song, size_t size);

/**
 * @brief Checks a speech bank: the entry table and the place of every stream.
 * @param bank Content of the file.
 * @param size Bytes that can be read at @p bank. The library reads at least 1024 bytes from the start of a stream.
 * @return NULL when the library can use the file, else a static text that names the first problem.
 */
const char *snd_CheckSpeech(const void *bank, size_t size);

#ifdef __cplusplus
}
#endif
