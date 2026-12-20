#pragma once

/**
 * @file hmt.h
 * @brief HMT (material table) records of the per-model material files (<base>_HMT) loaded by
 *        @c object_LoadModel_46FA6C.
 *
 * An HMT file is an image of the renderer's own records: each material entry has the layout of
 * @c hal_material and each texture entry the layout of @c hal_tex_info, with pointers stored as
 * offsets from the start of the file. The loader turns the offsets into pointers in place and hands
 * the entries to @c hal_CreateMaterial_5698B0. Format: docs/formats/hmt.md.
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

/** Material name size in bytes (NUL-padded). */
#define HMT_MATERIAL_NAME_SIZE 16

/** Number of pixel data offsets in a texture entry (mipmap levels or a level and its alpha map). */
#define HMT_TEXTURE_DATA_OFFSETS 8

/** @c hmt_material_entry.flags bit 0: the material samples the texture @c texIdx. */
#define HMT_MAT_FLAG_TEXTURED 0x0001

/** @c hmt_material_entry.flags bit 1: set in some game files; the loader does not test it. */
#define HMT_MAT_FLAG_UNKNOWN_02 0x0002

/** @c hmt_texture_entry.format bits 0..3: pixel class. */
#define HMT_TEX_FORMAT_CLASS_MASK 0x000F

/** Pixel classes (@c format & @c HMT_TEX_FORMAT_CLASS_MASK). */
#define HMT_TEX_CLASS_PAL16 0    /**< 4 bits per pixel, index into a 16-entry palette. */
#define HMT_TEX_CLASS_PAL256 1   /**< 8 bits per pixel, index into a 256-entry palette. */
#define HMT_TEX_CLASS_ARGB1555 2 /**< 16 bits per pixel, A1 R5 G5 B5. */
#define HMT_TEX_CLASS_RGB 3      /**< 24 bits per pixel R, G, B; 32 bits R, G, B, A with @c HMT_TEX_FORMAT_ALPHA. */
#define HMT_TEX_CLASS_I4 4       /**< 4 bits per pixel intensity; 8 bits (I4 A4) with @c HMT_TEX_FORMAT_ALPHA. */
#define HMT_TEX_CLASS_I8 5       /**< 8 bits per pixel intensity; 16 bits (I8 A8) with @c HMT_TEX_FORMAT_ALPHA. */

/** @c hmt_texture_entry.format flag bits. */
#define HMT_TEX_FORMAT_WRAP_V 0x0100          /**< V coordinates wrap (repeat); clear = clamp. */
#define HMT_TEX_FORMAT_WRAP_U 0x0200          /**< U coordinates wrap (repeat); clear = clamp. */
#define HMT_TEX_FORMAT_ALPHA_MAP8 0x0400      /**< A separate 8-bit alpha map (classes 2, 4, 5). */
#define HMT_TEX_FORMAT_ALPHA_MAP4 0x0800      /**< A separate 4-bit alpha map (classes 2, 4, 5). */
#define HMT_TEX_FORMAT_SINGLE_LEVEL 0x1000    /**< One level, whatever @c levelCount says. */
#define HMT_TEX_FORMAT_INTENSITY_ALPHA 0x2000 /**< Alpha taken from the intensity (classes 4, 5). */
#define HMT_TEX_FORMAT_COLOR_KEY 0x4000       /**< Pixels of color @c colorKey are transparent. */
#define HMT_TEX_FORMAT_ALPHA 0x8000           /**< The pixels or the palette entries carry alpha. */

/* ---------------------------------------------------------------- */
/*  Structs (binary layout)                                          */
/* ---------------------------------------------------------------- */

/**
 * @brief HMT file header (8 bytes at file offset 0).
 */
struct hmt_root {
    uint16_t matCount;         /**< +0x00 Number of @c hmt_material_entry records after the header. */
    uint16_t reserved_02;      /**< +0x02 0 in the game files; the engine reads the count as 16 bits. */
    uint32_t texSectionOffset; /**< +0x04 File offset of @c hmt_tex_section_header; 0 = no textures. */
};

/**
 * @brief HMT material record (36 bytes); the file image of @c hal_material.
 *
 * The loader registers each record with @c hal_CreateMaterial_5698B0 and keeps the returned
 * renderer material id in a table that the faces of the HOB file index.
 */
struct hmt_material_entry {
    uint16_t flags;                    /**< +0x00 @c HMT_MAT_FLAG_TEXTURED; @c hal_material.type. */
    uint16_t texIdx;                   /**< +0x02 Texture index when textured; replaced by the renderer's texture id. */
    float ambient;                     /**< +0x04 Factor on the ambient light. */
    float diffuse;                     /**< +0x08 Factor on the diffuse light. */
    float specular;                    /**< +0x0C Specular factor; 0 skips the specular term. */
    uint8_t shininess;                 /**< +0x10 Specular exponent. */
    uint8_t reserved_11[3];            /**< +0x11 0 in the game files. */
    char name[HMT_MATERIAL_NAME_SIZE]; /**< +0x14 NUL-padded material name. */
};

/**
 * @brief Texture section header (4 bytes at @c hmt_root.texSectionOffset).
 */
struct hmt_tex_section_header {
    uint16_t texCount;    /**< +0x00 Number of @c hmt_texture_entry records that follow. */
    uint16_t reserved_02; /**< +0x02 0 in the game files; the engine reads the count as 16 bits. */
};

/**
 * @brief HMT texture record (52 bytes); the file image of @c hal_tex_info.
 *
 * The offset fields are file offsets on disk (0 = none) and pointers after
 * @c object_LoadModel_46FA6C has loaded the file.
 */
struct hmt_texture_entry {
    uint32_t dataOffsets[HMT_TEXTURE_DATA_OFFSETS]; /**< +0x00 Pixels of each level; with an alpha map flag,
                                                        [1] is the alpha map. */
    uint32_t palOffset;                             /**< +0x20 Palette (classes 0 and 1); 0 = none. */
    uint32_t nameOffset;                            /**< +0x24 NUL-terminated texture name. */
    uint16_t width;                                 /**< +0x28 Width in pixels. */
    uint16_t height;                                /**< +0x2A Height in pixels. */
    uint8_t levelCount;                             /**< +0x2C Number of levels; 1 in the game files. */
    uint8_t alphaMapScaleExp; /**< +0x2D Alpha map scale: one alpha value covers 2^n x 2^n pixels. */
    uint16_t format;          /**< +0x2E Pixel class (bits 0..3) and @c HMT_TEX_FORMAT_* flags. */
    uint32_t colorKey;        /**< +0x30 R, G, B, A of the transparent color (@c HMT_TEX_FORMAT_COLOR_KEY). */
};

/** Texture table of an HMT image: header followed by @c texCount entries. */
struct hmt_tex_section
{
    struct hmt_tex_section_header header; /**< +0x00 */
    struct hmt_texture_entry entries[1];  /**< +0x04 */
};

/** Image of an HMT file: header followed by @c matCount material records. */
struct hmt_file
{
    struct hmt_root root;                   /**< +0x00 */
    struct hmt_material_entry materials[1]; /**< +0x08 */
};

/* ---------------------------------------------------------------- */
/*  Layout assertions                                                */
/* ---------------------------------------------------------------- */

_Static_assert(sizeof(struct hmt_root)               ==  8, "hmt_root must be 8 bytes");
_Static_assert(sizeof(struct hmt_material_entry)     == 36, "hmt_material_entry must be 36 bytes");
_Static_assert(sizeof(struct hmt_tex_section_header) ==  4, "hmt_tex_section_header must be 4 bytes");
_Static_assert(sizeof(struct hmt_texture_entry)      == 52, "hmt_texture_entry must be 52 bytes");

#ifdef __cplusplus
}
#endif
