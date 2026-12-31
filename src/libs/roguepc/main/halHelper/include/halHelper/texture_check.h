#pragma once

/**
 * @file texture_check.h
 * @brief Check of a texture record before its offsets become pointers.
 *
 * Models (HMT files) and texture files have the same record of 52 bytes. Guard: not in the original.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Largest width and height of a texture in pixels. */
#define HALHELPER_MAX_TEXTURE_SIDE 1024

/** @brief Longest name of a texture in a model: the renderer refuses more. */
#define HALHELPER_MAX_MODEL_TEXTURE_NAME 16

/** @brief Longest name of a texture in a texture file: its material gets the name, too, and has 16 bytes for it. */
#define HALHELPER_MAX_TEXTURE_NAME 15

/**
 * @brief Checks that the renderer can read a texture: its size, format, name, pixels, palette and alpha map.
 * @param image Memory the offsets of the record count from.
 * @param size Bytes in @p image.
 * @param record Offset of the record of 52 bytes. The caller has checked that it lies in @p image.
 * @param dataStart Lowest offset that name, pixels, palette and alpha map may have: the end of the tables, which the
 *        loader rewrites.
 * @param maxNameLength Longest name in characters, without its end.
 * @return NULL when the texture is right, otherwise what is wrong with it.
 * @details The rules are in docs/formats/texture.md.
 */
const char *halHelper_CheckTexture(const void *image, size_t size, size_t record, uint32_t dataStart,
                                   unsigned int maxNameLength);

#ifdef __cplusplus
}
#endif
