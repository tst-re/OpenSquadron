#pragma once

/**
 * @file data.h
 * @brief Home of the binary's @c data_ namespace --
 *        resource-loading frontend over @c gsys_LoadFile.
 *
 * Bottom-of-stack peer to @c gsys.lib, with one cross-namespace
 * read on @c game.lib for the active thread + resource ids.
 *
 * The lib holds the two resource-loading functions consumed by
 * @c fonts_LoadFxMaterials_4339A3 (and indirectly by other callers).
 *
 * Original namespace: data.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Ends the program because the game cannot go on without a file.
 * @param resourceName Path of the file.
 * @param reason What is wrong with it, such as "not found" (@c gsys_GetLoadFileResultText) or "too short".
 * @details The log and @c ASSERT_FAIL.LOG name the file and the reason. Does not return.
 */
void data_EndForBadFile(const char *resourceName, const char *reason);

/**
 * @brief Load a named resource into a freshly malloc'd buffer.
 * @param resourceName Resource path (forwarded verbatim to gsys).
 * @param allocFlags gsys allocator flag bits. Used values: 0, 0x20 (sound/samp_SND), 0x100.
 * @return Allocated buffer (caller frees via @c gsys_free_584960). Never NULL.
 * @details Loads the file with @c gsys_LoadFile. A file that is missing, empty or cannot be read, and too little memory,
 *          end the program; the log and @c ASSERT_FAIL.LOG name the file and the reason. Reads
 *          @c game_DataResourceId_7051F0 and @c game_ThreadIndex_704FF0.
 *
 * Original: data.c
 */
void *__cdecl data_LoadRawData_469060(const char *resourceName,
                                       int16_t     allocFlags);

/**
 * @brief Load a resource with default alloc flags (0).
 * @param resourceName Resource path.
 * @return Allocated buffer, never NULL: a failure ends the program.
 * @details One-line wrapper over @c data_LoadRawData_469060 with @c allocFlags = 0.
 */
void *__cdecl data_LoadRawDataDefault_469116(const char *resourceName);

/**
 * @brief Loads a file the game reads up to a fixed size, such as a palette.
 * @param resourceName Path of the file.
 * @param neededSize Bytes the caller reads. A longer file is allowed.
 * @return Allocated buffer (caller frees via @c gsys_free_584960). Never NULL.
 * @details Not in the original. A failure as in @c data_LoadRawData_469060 and a shorter file end the program.
 */
void *data_LoadRawDataOfSize(const char *resourceName, int neededSize);

/** @brief Format for @c data_LoadPicture: the one in the header of the file. */
#define DATA_PICTURE_FORMAT_OF_FILE (-1)

/**
 * @brief Loads a picture with a header of 12 bytes (format, width, height), a palette and pixels, and checks it.
 * @param resourceName Path of the file.
 * @param format Format the caller reads the pixels with, or @c DATA_PICTURE_FORMAT_OF_FILE.
 * @param tileWidth Width of the tiles the caller cuts it into, 1 for none.
 * @param tileHeight Height of the tiles, 1 for none.
 * @return Allocated buffer (caller frees via @c gsys_free_584960). Never NULL.
 * @details Not in the original. A failure as in @c data_LoadRawData_469060, a file that is shorter than its header says,
 *          a format the callers cannot read, a side over 1024 pixels and a size that is not in whole tiles end the
 *          program. The rules are in docs/formats/texture.md.
 */
void *data_LoadPicture(const char *resourceName, int format, int tileWidth, int tileHeight);

#ifdef __cplusplus
}
#endif
