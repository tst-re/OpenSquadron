#pragma once

/**
 * @file hmt.h
 * @brief HMT (Hierarchical Material Table) struct definitions for the
 *        per-model material companion files (<base>_HMT) loaded by
 *        @c object_LoadModel_46FA6C.
 *
 * Layout source: rerogue/doc/file_hmt_spec.txt cross-verified against
 * the seed function and hex dumps of box.HMT and weapons.HMT.
 *
 * All field offsets are binary-significant. _Static_assert checks at
 * the bottom of this header guard against accidental layout drift.
 *
 * Original source file: object.c (RoguePC/src/main/)
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- */
/*  Constants                                                        */
/* ---------------------------------------------------------------- */

/** Material name size in bytes (NUL-padded; not necessarily NUL-terminated). */
#define HMT_MATERIAL_NAME_SIZE 16

/** Texture name size in bytes (NUL-padded). */
#define HMT_TEXTURE_NAME_SIZE  16

/**
 * @brief @c hmt_material_entry.flags bit 0 -- material samples a texture.
 *
 * When set, @c hmt_material_entry.texIdx selects an entry in the
 * texture array and the material is registered with HAL via
 * @c hal_CreateMaterial_5698B0(mat, &textures[texIdx], 0).
 * When clear, the material has no texture and registers via
 * @c hal_CreateMaterial_5698B0(mat, NULL, 0).
 */
#define HMT_MAT_FLAG_TEXTURED  0x0001

/**
 * @brief @c hmt_texture_entry.subtype enumeration.
 *
 * Selects the pixel-data layout for the per-texture data block that
 * follows the texture-entry array.
 */
#define HMT_TEX_SUBTYPE_PAL16   0  /**< 16-color palette, 4 bpp (2 px/byte). */
#define HMT_TEX_SUBTYPE_PAL256  1  /**< 256-color palette, 8 bpp (1 px/byte). */
#define HMT_TEX_SUBTYPE_RGBA32  3  /**< RGBA, 32 bpp (4 B/px), no palette. */
#define HMT_TEX_SUBTYPE_GRAY4   4  /**< Grayscale, 4 bpp, no palette. */
#define HMT_TEX_SUBTYPE_GRAY8   5  /**< Grayscale, 8 bpp, no palette. */

/* ---------------------------------------------------------------- */
/*  Structs (binary-faithful)                                        */
/* ---------------------------------------------------------------- */

/**
 * @brief HMT file header (8 bytes at file offset 0).
 *
 * @c texSectionOffset = 8 + 36 * matCount in every observed fixture;
 * the field is present for parser flexibility.
 */
struct hmt_root {
    uint32_t matCount;          /**< +0x00 Number of @c hmt_material_entry records. */
    uint32_t texSectionOffset;  /**< +0x04 File offset of @c hmt_tex_section_header. */
};

/**
 * @brief HMT material record (36 bytes; 0x24).
 *
 * Walked by @c object_LoadModel_46FA6C (per seed lines 181-191):
 * for each material, calls @c hal_CreateMaterial_5698B0 and stores
 * the returned 16-bit HAL material id into a sidecar
 * @c uint16_t[matCount] table that HOB face data later indexes.
 */
struct hmt_material_entry {
    uint16_t flags;          /**< +0x00 Material flags. Bit 0 = textured. */
    uint16_t texIdx;          /**< +0x02 Index into texture array (when @c flags bit 0 set). */
    float    misc;            /**< +0x04 Per-material scalar (alpha / specular?). */
    float    one;             /**< +0x08 Always 1.0 in observed fixtures. */
    uint32_t zero;            /**< +0x0C Always 0 in observed fixtures. */
    uint32_t magicTen;        /**< +0x10 Always 0x0A in observed fixtures (HAL-internal seed?). */
    char     name[HMT_MATERIAL_NAME_SIZE]; /**< +0x14..+0x23 NUL-padded material name. */
};

/**
 * @brief Texture-section count word (4 bytes at @c hmt_root.texSectionOffset).
 *
 * Introduces the texture-entry array. Followed immediately by
 * @c hmt_texture_entry[texCount].
 */
struct hmt_tex_section_header {
    uint32_t texCount;        /**< +0x00 Number of @c hmt_texture_entry records. */
};

/**
 * @brief HMT texture record (52 bytes; 0x34).
 *
 * All offset fields are file-relative on disk. After
 * @c object_LoadModel_46FA6C's relative-pointer fixup pass, they
 * become absolute pointers in memory; the parser API exposes them
 * as @c uint32_t to keep the disk shape explicit -- callers cast to
 * @c uintptr_t after fixup.
 */
struct hmt_texture_entry {
    uint32_t pixOffset;       /**< +0x00 File offset of pixel/sample data. */
    uint32_t reserved04[7];   /**< +0x04..+0x1F 28 B reserved (zero in observed data). */
    uint32_t palOffset;       /**< +0x20 File offset of RGB palette; 0 = no palette. */
    uint32_t nameOffset;      /**< +0x24 File offset of @c char[HMT_TEXTURE_NAME_SIZE]. */
    uint16_t width;           /**< +0x28 Width in pixels. */
    uint16_t height;          /**< +0x2A Height in pixels. */
    uint8_t  fmtVersion;      /**< +0x2C Always 1 in observed fixtures. */
    uint8_t  alphaMapScaleExp;    /**< +0x2D Always 1 in observed fixtures (rerogue: bps?). */
    uint8_t  subtype;         /**< +0x2E HMT_TEX_SUBTYPE_*. */
    uint8_t  flagByte;        /**< +0x2F Bitfield (decode TBD). */
    uint32_t transparentColor;/**< +0x30 RGBA color-key; 0 = no key. */
};

/* ---------------------------------------------------------------- */
/*  Layout assertions                                                */
/* ---------------------------------------------------------------- */

/** Texture table of an HMT image: header followed by texCount entries. */
struct hmt_tex_section {
    struct hmt_tex_section_header header; /* +0x00 texCount (read as a 16-bit value) */
    struct hmt_texture_entry entries[1];  /* +0x04 */
};

_Static_assert(sizeof(struct hmt_root)               ==  8, "hmt_root must be 8 bytes");
_Static_assert(sizeof(struct hmt_material_entry)     == 36, "hmt_material_entry must be 36 bytes");
_Static_assert(sizeof(struct hmt_tex_section_header) ==  4, "hmt_tex_section_header must be 4 bytes");
_Static_assert(sizeof(struct hmt_texture_entry)      == 52, "hmt_texture_entry must be 52 bytes");

#ifdef __cplusplus
}
#endif
