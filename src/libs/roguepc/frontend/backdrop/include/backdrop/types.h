/**
 * @file backdrop/types.h
 * @brief Public struct surface for the tiled-background subsystem.
 *
 * Layouts mirror the binary's typelib entries 488 / 793 / 795 +
 * @c backdrop_shadow_info + @c backdrop_resource verbatim. Field
 * offsets validated against decompiler pseudocode reads.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "hal/material.h"   /* struct hal_material  (used by backdrop_resource) */
#include "hal/types.h"      /* struct hal_tex_info  (used by backdrop_resource) */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decl -- @c struct @c layer is owned by layers.lib. */
struct layer;

/* ------------------------------------------------------------------ */
/*  backdrop_image (0x10 B) -- typelib index 793                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Image-mode metadata: format + dimensions, followed by the payload.
 *
 * As a loaded image file (backdrop_CreateFromNative_427CBC) the header is
 * followed by a palette (3 bytes per entry, 4 if format < 0) and the pixels,
 * or by the pixels directly for formats 2..5. @c payload is only the first
 * four bytes of that data; the struct is 16 bytes when allocated by
 * backdrop_CreateFromImage_42792D. @c field_08 is never read.
 */
struct backdrop_image {
    int16_t  format;        /**< +0x00. Pixel format code. */
    int16_t  pad_02;        /**< +0x02. */
    uint16_t width;         /**< +0x04. */
    uint16_t height;        /**< +0x06. */
    char     field_08[4];   /**< +0x08. Unread. */
    uint8_t  payload[4];    /**< +0x0C. Start of palette / pixel data. */
};
_Static_assert(sizeof(struct backdrop_image) == 16, "backdrop_image must be 16 bytes");
_Static_assert(offsetof(struct backdrop_image, payload) == 0x0C, "backdrop_image.payload");

/** @brief Pixel format codes of the pictures, those of the textures. */
enum backdrop_format
{
    BACKDROP_FORMAT_RGB555 = 2, /**< x1R5G5B5, what the game asks for. */
    BACKDROP_FORMAT_RGB24 = 3   /**< 8 bits for each color. */
};

/** @brief Bits of @c backdrop.data.flags: the picture has an alpha map, a grey picture of half the size. */
enum backdrop_flag
{
    BACKDROP_FLAG_ALPHA4 = 2, /**< The original keeps 4 bits of it. Nothing in the game asks for it. */
    BACKDROP_FLAG_ALPHA8 = 4, /**< The original keeps 8 bits of it. */
    BACKDROP_FLAG_ALPHA = BACKDROP_FLAG_ALPHA4 | BACKDROP_FLAG_ALPHA8
};

/* ------------------------------------------------------------------ */
/*  backdrop_data_union (4 B) -- typelib index 795                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Dual-purpose 4-byte slot in @c struct @c backdrop.
 *
 * The slot holds @ref backdrop_flag bits (set from the @c flags argument of
 * @c backdrop_CreateFromImage_42792D). @c imageData is the pointer view
 * of the same slot and is not read by any code in this module.
 */
union backdrop_data_union {
    int   flags;
    void *imageData;
};

/* ------------------------------------------------------------------ */
/*  backdrop_shadow_info (0x14 B)                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-backdrop shadow-layer state -- two child layers + their
 *        parent + cached image dimensions.
 */
struct backdrop_shadow_info {
    struct layer *shadowLayers[2];    /**< +0x00, +0x04: LR + TD. */
    struct layer *parentLayer;        /**< +0x08. */
    float         param;              /**< +0x0C. Shadow size parameter (8.0 / 12.0 from callers). */
    uint16_t      imageWidth;         /**< +0x10. */
    uint16_t      imageHeight;        /**< +0x12. */
};
_Static_assert(sizeof(struct backdrop_shadow_info) == 20, "backdrop_shadow_info must be 20 bytes");
_Static_assert(offsetof(struct backdrop_shadow_info, param) == 0x0C, "backdrop_shadow_info.param");

/* ------------------------------------------------------------------ */
/*  backdrop (0x48 B) -- typelib index 488                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Tiled-background object -- a grid of @c hal_material tiles
 *        rendered as a single @c struct @c layer.
 */
struct backdrop {
    int16_t                     tileWidth;     /**< +0x00. */
    int16_t                     tileHeight;    /**< +0x02. */
    int16_t                     nibblesPerPixel; /**< +0x04. Texture bytes = nibblesPerPixel * w * h / 2. */
    int16_t                     pad_06;        /**< +0x06. */
    int                         tileCount;     /**< +0x08. */
    struct layer               *layer;         /**< +0x0C. */
    struct backdrop_image      *image;         /**< +0x10. */
    int16_t                    *materialIds;   /**< +0x14: per-tile mat IDs. */
    char                        id;            /**< +0x18: 'A' + id letter. */
    char                        pad_19[3];     /**< +0x19..+0x1B. */
    union backdrop_data_union   data;          /**< +0x1C. */
    struct backdrop_shadow_info shadowInfo;    /**< +0x20..+0x33. */
    int16_t                     viewWidth;     /**< +0x34. Optional viewport override. */
    int16_t                     viewHeight;    /**< +0x36. */
};
_Static_assert(sizeof(struct backdrop) == 56, "backdrop must be 56 bytes");
_Static_assert(offsetof(struct backdrop, nibblesPerPixel) == 0x04, "backdrop.nibblesPerPixel");
_Static_assert(offsetof(struct backdrop, id) == 0x18, "backdrop.id");
_Static_assert(offsetof(struct backdrop, data) == 0x1C, "backdrop.data");
_Static_assert(offsetof(struct backdrop, shadowInfo) == 0x20, "backdrop.shadowInfo");

/* ------------------------------------------------------------------ */
/*  backdrop_resource (transient, used by JPEG decode)                 */
/* ------------------------------------------------------------------ */

struct jpeg_lib_state; /* ijg/ijg.h */

/**
 * @brief Stack-allocated bookkeeping passed through
 *        @c LoadResource / @c DecodeTiles / @c FreeResource.
 *
 * Holds the JPEG handle, scratch tex/material descriptors (rebuilt
 * per tile inside @c DecodeTiles), and the running tile index.
 */
struct backdrop_resource {
    char                materialName1[8];   /**< +0x00. "P<id>" pattern. */
    char                materialName2[8];   /**< +0x08. "Q<id>" pattern. */
    int                 tileIndex;          /**< +0x10. */
    struct hal_material material;           /**< +0x14. */
    struct hal_tex_info texInfo;            /**< +0x38. */
    struct jpeg_lib_state *picture;         /**< +0x6C. Color picture (jpeg_LoadFromResource_436520). */
    struct jpeg_lib_state *alphaPicture;    /**< +0x70. Alpha map at half the size, with @ref BACKDROP_FLAG_ALPHA. */
    uint8_t *alphaTile;                     /**< Port change: tile of the alpha map, with @ref BACKDROP_FLAG_ALPHA. */
};

_Static_assert(offsetof(struct backdrop_resource, picture) == 0x6C, "backdrop_resource.picture");
_Static_assert(offsetof(struct backdrop_resource, alphaPicture) == 0x70, "backdrop_resource.alphaPicture");

/**
 * @brief Bitmap file header written by backdrop_WriteScreenshotBmp_426D20:
 *        a BITMAPFILEHEADER followed by an OS/2 BITMAPCOREHEADER (26 bytes).
 */
#pragma pack(push, 1)
struct backdrop_bmp_header {
    struct {
        uint16_t bfType;
        uint32_t bfSize;
        uint16_t bfReserved1;
        uint16_t bfReserved2;
        uint32_t bfOffBits;
    } file;
    struct {
        uint32_t bcSize;
        uint16_t bcWidth;
        uint16_t bcHeight;
        uint16_t bcPlanes;
        uint16_t bcBitCount;
    } core;
};
#pragma pack(pop)
_Static_assert(sizeof(struct backdrop_bmp_header) == 26, "backdrop_bmp_header must be 26 bytes");

#ifdef __cplusplus
}
#endif
