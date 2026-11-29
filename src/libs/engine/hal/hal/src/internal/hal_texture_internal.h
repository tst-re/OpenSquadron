#pragma once

/**
 * @file hal_texture_internal.h
 * @brief Private externs + layout guards for the HAL texture catalog.
 *
 * Globals defined in hal_material.c:
 *   - hal_FormatPreferenceTable_6D022C (256-entry RGBA fallback table)
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/texture.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Struct layout guards                                               */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct hal_texture_format) == 4,
               "hal_texture_format size changed -- regenerate layout guard.");
_Static_assert(sizeof(struct hal_tex_info) == 0x34,
               "hal_tex_info size changed -- regenerate layout guard.");
_Static_assert(offsetof(struct hal_tex_info, palette_offset) == 0x20,
               "hal_tex_info.palette_offset offset mismatch.");
_Static_assert(offsetof(struct hal_tex_info, width) == 0x28,
               "hal_tex_info.width offset mismatch.");
_Static_assert(offsetof(struct hal_tex_info, texture_format) == 0x2C,
               "hal_tex_info.texture_format offset mismatch.");
_Static_assert(offsetof(struct hal_tex_info, transparentColorR) == 0x30,
               "hal_tex_info.transparentColorR offset mismatch.");

_Static_assert(sizeof(struct hal_pixel_format_info) == 16,
               "hal_pixel_format_info size changed -- regenerate layout guard.");
_Static_assert(offsetof(struct hal_pixel_format_info, bpp) == 0x04,
               "hal_pixel_format_info.bpp offset mismatch.");
_Static_assert(offsetof(struct hal_pixel_format_info, aBits) == 0x0C,
               "hal_pixel_format_info.aBits offset mismatch.");

_Static_assert(sizeof(struct hal_format_preference_table) == 1024,
               "hal_format_preference_table size changed -- regenerate layout guard.");

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief 256-entry RGBA fallback palette. 1024 B. The binary filled
 *        this table only on Glide with >= 2 TMUs; D3D (and our
 *        default port) leaves it zero-initialised. Backend
 *        InitTextures slots may populate it on demand.
 *
 * Original: hal_FormatPreferenceTable (hal.c bss @ 0x6D022C).
 */
extern struct hal_format_preference_table hal_FormatPreferenceTable_6D022C;

#ifdef __cplusplus
}
#endif
