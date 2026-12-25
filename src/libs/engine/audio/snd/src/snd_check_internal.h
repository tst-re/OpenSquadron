#pragma once

/**
 * @file snd_check_internal.h
 * @brief Helpers shared by the checks of the sound files (snd_check.c, snd_check_macro.c).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SND_CHECK_NO_MEMORY "not enough memory for the check"

static inline uint16_t snd_CheckRead16(const uint8_t *data)
{
    return (uint16_t)(data[0] | (data[1] << 8));
}

static inline uint32_t snd_CheckRead32(const uint8_t *data)
{
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

/** @brief true when the bytes from offset to offset + length lie inside a file of size bytes. */
static inline bool snd_CheckFits(size_t size, uint64_t offset, uint64_t length)
{
    return offset <= size && length <= size - offset;
}

/**
 * @brief Checks the macros of pool_SND.
 * @param pool Content of the file.
 * @param section Offset of the macro section, whose chain of records was checked before.
 * @return NULL, or a static text that names the first problem.
 */
const char *snd_CheckMacros(const uint8_t *pool, uint32_t section);
