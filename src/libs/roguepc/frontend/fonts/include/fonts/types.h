/**
 * @file fonts/types.h
 * @brief Public struct surface for the bitmap-font subsystem.
 *
 * Layouts mirror the binary's typelib entries 505 / 507 / 751 / 752 /
 * 753 + @c font_char_offset + @c data_bitmap_header verbatim. Field
 * offsets validated against decompiler pseudocode reads + the M10.0 decompiler
 * recon (the @c font_definition layout in the engine docs was wrong
 * from +0x18 onward; this file is the authoritative C-side mirror).
 * Every field whose name or type changed in the module review carries
 * an @c offsetof assert.
 *
 * Original source file: fonts.c (binary, frontend tree).
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"      /* struct hal_color_rgba */
#include "layers/types.h"   /* struct layer + layer_tile_offset */

#ifdef __cplusplus
extern "C" {
#endif

struct layers_pool;
struct font_cursor_layer;

/**
 * @brief Per-line X-start callback installed with
 *        @c fonts_SetLineStartCallback_436309. @c fonts_LayoutText
 *        passes its running Y cursor in pixels.
 */
typedef int16_t (*fonts_line_start_cb)(int16_t lineIndex);

/* ------------------------------------------------------------------ */
/*  data_bitmap_header (12 B)                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Header of a raw bitmap resource loaded with
 *        @c data_LoadRawDataDefault_469116 (font textures and FX glyph
 *        images). Pixels start at +0x0C.
 */
struct data_bitmap_header {
    uint16_t format;         /**< +0x00. Texture format word (fonts: 4, FX alpha: 0x8002). */
    uint16_t pad_02;         /**< +0x02. */
    uint16_t width;          /**< +0x04. */
    uint16_t height;         /**< +0x06. */
    uint8_t  transparentR;   /**< +0x08. */
    uint8_t  transparentG;   /**< +0x09. */
    uint8_t  transparentB;   /**< +0x0A. */
    uint8_t  pad_0B;         /**< +0x0B. Pixel data follows at +0x0C. */
};
_Static_assert(sizeof(struct data_bitmap_header) == 12, "data_bitmap_header must be 12 bytes");
_Static_assert(offsetof(struct data_bitmap_header, width) == 0x04, "data_bitmap_header.width");
_Static_assert(offsetof(struct data_bitmap_header, height) == 0x06, "data_bitmap_header.height");
_Static_assert(offsetof(struct data_bitmap_header, transparentR) == 0x08, "data_bitmap_header.transparentR");
_Static_assert(offsetof(struct data_bitmap_header, pad_0B) == 0x0B, "data_bitmap_header.pad_0B");

/** @brief Pixel data that follows the header (+0x0C). */
static inline uint8_t *data_bitmap_header_pixels(struct data_bitmap_header *h) {
    return (uint8_t *)(h + 1);
}

/* ------------------------------------------------------------------ */
/*  font_mapping (0x100 B) -- typelib index 505                        */
/* ------------------------------------------------------------------ */

/** @brief 256-entry ASCII -> glyph-index lookup. -1 (0xFF) = unmapped. */
struct font_mapping {
    uint8_t value[256];
};
_Static_assert(sizeof(struct font_mapping) == 256, "font_mapping must be 256 bytes");

/* ------------------------------------------------------------------ */
/*  font_definition (0x108 B) -- typelib index 507                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-font slot. 12 instances live as @c font_*_5EEAB0..5EF818
 *        (seeded with the binary's static values; @c LoadDefinition
 *        fills in the runtime fields).
 *
 * Layout corrected vs. the original engine doc during M10.0 recon
 * -- this is the authoritative offset table.
 */
struct font_definition {
    uint16_t                     count;            /**< +0x00. Glyph count. */
    int16_t                      xSize;            /**< +0x02. */
    uint16_t                     lineHeight;       /**< +0x04. */
    uint16_t                     ySize;            /**< +0x06. */
    int16_t                      charSpacing;      /**< +0x08. */
    int16_t                      lineSpacing;      /**< +0x0A. Signed; negative = tight. */
    uint8_t                     *letters;          /**< +0x0C. Glyph order. */
    char                        *name;             /**< +0x10. Font name. */
    char                         fixedWidth;       /**< +0x14. 1 = monospace. */
    char                         field_15;         /**< +0x15. */
    char                         field_16;         /**< +0x16. */
    char                         field_17;         /**< +0x17. */
    uint8_t                     *charWidths;       /**< +0x18. One byte per glyph. */
    int8_t                       spaceAdjust;      /**< +0x1C. Added to the space advance. */
    uint8_t                      mipmapLevels;     /**< +0x1D. Number of texture levels. */
    char                         hasAlpha;         /**< +0x1E. Create alpha materials. */
    char                         hasSolid;         /**< +0x1F. Create solid materials. */
    struct font_mapping         *mapping;          /**< +0x20. */
    uint16_t                    *materialIdsAlpha; /**< +0x24. */
    uint16_t                    *materialIdsSolid; /**< +0x28. */
    uint16_t                     maxLayers;        /**< +0x2C. */
    int16_t                      field_2E;         /**< +0x2E. */
    int                          activeLayers;     /**< +0x30. Bitmask. */
    struct layer                *layers[20];       /**< +0x34..+0x83. */
    char                         layerIsSolid[20]; /**< +0x84..+0x97. 1 = solid materials. */
    struct layer_tile_offset     layerPositions[20]; /**< +0x98..+0xE7. */
    uint16_t                     poolCapacity;     /**< +0xE8. */
    int16_t                      field_EA;         /**< +0xEA. */
    struct layer_tile_offset    *offsetPool;       /**< +0xEC. */
    uint16_t                    *materialPool;     /**< +0xF0. */
    struct layers_pool          *layersPool;       /**< +0xF4. */
    char                         letter[4];        /**< +0xF8. */
    int16_t                     *tabStops;         /**< +0xFC. */
    int16_t                      tabStopCount;     /**< +0x100. */
    char                         useSolid;         /**< +0x102. Layouts use the solid set. */
    char                         field_103;        /**< +0x103. */
    int                          field_104;        /**< +0x104. */
};
_Static_assert(sizeof(struct font_definition) == 264, "font_definition must be 264 bytes");
_Static_assert(offsetof(struct font_definition, lineSpacing) == 0x0A, "font_definition.lineSpacing");
_Static_assert(offsetof(struct font_definition, letters) == 0x0C, "font_definition.letters");
_Static_assert(offsetof(struct font_definition, charWidths) == 0x18, "font_definition.charWidths");
_Static_assert(offsetof(struct font_definition, spaceAdjust) == 0x1C, "font_definition.spaceAdjust");
_Static_assert(offsetof(struct font_definition, mipmapLevels) == 0x1D, "font_definition.mipmapLevels");
_Static_assert(offsetof(struct font_definition, hasAlpha) == 0x1E, "font_definition.hasAlpha");
_Static_assert(offsetof(struct font_definition, maxLayers) == 0x2C, "font_definition.maxLayers");
_Static_assert(offsetof(struct font_definition, layerIsSolid) == 0x84, "font_definition.layerIsSolid");
_Static_assert(offsetof(struct font_definition, layerPositions) == 0x98, "font_definition.layerPositions");
_Static_assert(offsetof(struct font_definition, offsetPool) == 0xEC, "font_definition.offsetPool");
_Static_assert(offsetof(struct font_definition, materialPool) == 0xF0, "font_definition.materialPool");
_Static_assert(offsetof(struct font_definition, letter) == 0xF8, "font_definition.letter");
_Static_assert(offsetof(struct font_definition, useSolid) == 0x102, "font_definition.useSolid");

/* ------------------------------------------------------------------ */
/*  font_instance (0x18 B) -- typelib index 751                        */
/* ------------------------------------------------------------------ */

/** @brief Two-layer crossfade text driver. */
struct font_instance {
    uint8_t              activeSlot;     /**< +0x00. 0 or 1; active layer = layerIndex + activeSlot. */
    char                 fadeDir;        /**< +0x01. -1, 0, +1. */
    char                 pad_02[2];      /**< +0x02. */
    float                currentAlpha;   /**< +0x04. Crossfade position 0..255. */
    uint8_t              fontId;         /**< +0x08. */
    uint8_t              layerIndex;     /**< +0x09. */
    int16_t              x;              /**< +0x0A. */
    int16_t              y;              /**< +0x0C. */
    uint8_t              fadeSpeed;      /**< +0x0E. */
    char                 pad_0F;         /**< +0x0F. */
    char                *text;           /**< +0x10. Stored, not copied. */
    struct layers_pool  *layersPool;     /**< +0x14. */
};
_Static_assert(sizeof(struct font_instance) == 24, "font_instance must be 24 bytes");
_Static_assert(offsetof(struct font_instance, activeSlot) == 0x00, "font_instance.activeSlot");
_Static_assert(offsetof(struct font_instance, text) == 0x10, "font_instance.text");

/* ------------------------------------------------------------------ */
/*  font_glyph_layer (0x458 B) -- typelib index 752                    */
/* ------------------------------------------------------------------ */

/** @brief Animated text layer (typewriter reveal + scroll dismiss). */
struct font_glyph_layer {
    struct layer          base;            /**< +0x00..+0x2F. Glow layer. */
    float                 timer;           /**< +0x30. */
    float                 glowTimer;       /**< +0x34. 1/30 s countdown step of glowLen. */
    float                 scale;           /**< +0x38. */
    uint8_t               fontId;          /**< +0x3C. */
    uint8_t               layerIndex;      /**< +0x3D. */
    int16_t               currentTiles;    /**< +0x3E. */
    int16_t               x;               /**< +0x40. */
    int16_t               y;               /**< +0x42. */
    int16_t               totalTiles;      /**< +0x44. */
    uint8_t               charsPerSec;     /**< +0x46. */
    uint8_t               glowLen;         /**< +0x47. Newest tiles drawn as glow. */
    uint8_t               alpha;           /**< +0x48. */
    char                  pad_49;          /**< +0x49. */
    struct layer_tile_offset tileOffsets[256]; /**< +0x4A..+0x449. */
    int16_t               pad_44A;         /**< +0x44A. */
    struct font_cursor_layer *cursorLayer; /**< +0x44C. */
    struct layers_pool   *layersPool;      /**< +0x450. */
    uint8_t               scrolling;       /**< +0x454. */
    uint8_t               textComplete;    /**< +0x455. */
    uint8_t               revealing;       /**< +0x456. Reveal animation running. */
    char                  pad_457;         /**< +0x457. */
};
_Static_assert(sizeof(struct font_glyph_layer) == 1112, "font_glyph_layer must be 1112 bytes");
_Static_assert(offsetof(struct font_glyph_layer, glowTimer) == 0x34, "font_glyph_layer.glowTimer");
_Static_assert(offsetof(struct font_glyph_layer, y) == 0x42, "font_glyph_layer.y");
_Static_assert(offsetof(struct font_glyph_layer, glowLen) == 0x47, "font_glyph_layer.glowLen");
_Static_assert(offsetof(struct font_glyph_layer, tileOffsets) == 0x4A, "font_glyph_layer.tileOffsets");
_Static_assert(offsetof(struct font_glyph_layer, cursorLayer) == 0x44C, "font_glyph_layer.cursorLayer");
_Static_assert(offsetof(struct font_glyph_layer, revealing) == 0x456, "font_glyph_layer.revealing");

/* ------------------------------------------------------------------ */
/*  font_cursor_layer (0x34 B) -- typelib index 753                    */
/* ------------------------------------------------------------------ */

/** @brief Single-tile cursor layer (solid block; embedded matId). */
struct font_cursor_layer {
    struct layer base;       /**< +0x00..+0x2F. */
    uint16_t     matId;      /**< +0x30. layerMap self-references. */
    uint16_t     pad_32;     /**< +0x32. */
};
_Static_assert(sizeof(struct font_cursor_layer) == 52, "font_cursor_layer must be 52 bytes");

/* ------------------------------------------------------------------ */
/*  font_char_offset (4 B) -- typelib index 818                        */
/* ------------------------------------------------------------------ */

/** @brief FX-glyph offset (signed pixels). */
struct font_char_offset {
    int16_t x;
    int16_t y;
};
_Static_assert(sizeof(struct font_char_offset) == 4, "font_char_offset must be 4 bytes");

#ifdef __cplusplus
}
#endif
