#pragma once

/**
 * @file types.h
 * @brief HAL-layer shared struct definitions -- the binary-faithful
 *        layouts consumed by lifecycle / state / surface-lock /
 *        backend-dispatch code paths.
 *
 * Offsets and sizes match the original structs. Full
 * @c _Static_assert guards live in the matching
 * @c src/internal/hal_*_internal.h headers.
 *
 * Original source file: hal.h (binary).
 */

#include <stdint.h>
#include <stddef.h>   /* offsetof for the layout guards below */
#include <windows.h>  /* GUID for hal_device_list */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Object cache-reference                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief 48-byte view of the head of a hal_object (cache slot at +0x2C).
 *
 * Original: hal_cache_ref (typelib index 1153). @c clearFlag (+0x2C)
 * overlays hal_object.cacheFlags, the slot hal_ClearCacheRef_56E960 nulls.
 */
struct hal_cache_ref {
    int consumerState[11]; /**< +0x00. */
    int clearFlag;         /**< +0x2C: nulled to mark "no cache attached". */
};
_Static_assert(sizeof(struct hal_cache_ref) == 48, "hal_cache_ref must be 48 bytes");

/* ------------------------------------------------------------------ */
/*  Display / render / DDraw state                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Display configuration set by @c hal_SetDisplayMode_56EDD0.
 *
 * Total size 0x14 bytes. @c aspectRatio defaults to 4:3 (1.3333334).
 * @c ditherMode is an int because the binary stores the dither-LUT
 * value as a dword even though the LUT entries fit in a byte.
 *
 * Original: hal_display_state (typelib index 327).
 */
struct hal_display_state {
    int16_t  width;         /**< +0x00. */
    int16_t  height;        /**< +0x02. */
    int16_t  backHeight;    /**< +0x04. */
    int16_t  totalHeight;   /**< +0x06. */
    float    aspectRatio;   /**< +0x08. */
    int16_t  bpp;           /**< +0x0C. */
    int16_t  _pad0E;        /**< +0x0E: padding to 4-byte align dither. */
    int      ditherMode;    /**< +0x10. */
};
_Static_assert(sizeof(struct hal_display_state) == 20, "hal_display_state must be 20 bytes");

/**
 * @brief Active render state flags. 9 bytes, alignment 1 (all byte
 *        members + a 3-byte colour), no trailing padding -- matches the
 *        original layout (@c hal_render_state, typelib index 347).
 *
 * Original: hal_render_state (typelib index 347).
 */
struct hal_render_state {
    uint8_t bufferIndex;          /**< +0x00: 0 or 1 for double-buffer.   */
    uint8_t fogEnabled;           /**< +0x01. */
    uint8_t alphaTestSupported;   /**< +0x02: cached from backend query.  */
    uint8_t clearEnabled;         /**< +0x03: master enable for clears.   */
    uint8_t clearDepthEnabled;    /**< +0x04: drives D3DCLEAR_ZBUFFER. */
    uint8_t clearColorEnabled;    /**< +0x05: drives D3DCLEAR_TARGET. */
    struct {
        uint8_t r, g, b;
    } clearColor;                 /**< +0x06..+0x08: hal_color_rgb.       */
};

/**
 * @brief DDraw-state cache. Tracks enumerated device count and the
 *        currently-selected display mode.
 *
 * Original: hal_dd_state (typelib index 325).
 */
struct hal_dd_state {
    uint8_t ddDeviceCount;
    uint8_t displayMode;
};

/**
 * @brief One enumerated display mode (6 B): resolution + colour depth.
 *
 * Filled per device by the DDraw EnumDisplayModes callback and read back
 * by the config video-tab mode probe (game_InitFettDefaults).
 *
 * Original: hal_resolution (typelib).
 */
struct hal_resolution {
    uint16_t x;
    uint16_t y;
    uint8_t  bpp;
    char     field_5;
};
_Static_assert(sizeof(struct hal_resolution) == 6, "hal_resolution must be 6 bytes");

/**
 * @brief Enumerated-device descriptor used by the DDraw / Glide
 *        callback during device enumeration. 0x460 B.
 *
 * Public so the app-layer @c app_EnumerateGraphicsDevices wrapper can
 * reset the @c sst_count field before driving @c DirectDrawEnumerateExA.
 *
 * Original: hal_device_list (typelib index 310).
 */
struct hal_device_list {
    uint8_t sst_count;
    uint8_t device_type[4];
    uint8_t board_index[4];       /* +0x05: device / board index per slot. */
    uint8_t resolutions_count[4]; /* +0x09: mode count per slot. */
    uint8_t _pad0D[3];
    void   *resolutions[4];      /* struct hal_resolution *[] (per-device mode lists). */
    char    driver_name[4][256];
    GUID    device_guid[4];
};
_Static_assert(sizeof(struct hal_device_list) == 1120, "hal_device_list must be 1120 bytes");
_Static_assert(offsetof(struct hal_device_list, board_index) == 0x05, "hal_device_list.board_index must be at +0x05");
_Static_assert(offsetof(struct hal_device_list, resolutions_count) == 0x09, "hal_device_list.resolutions_count must be at +0x09");
_Static_assert(offsetof(struct hal_device_list, resolutions) == 0x10, "hal_device_list.resolutions must be at +0x10");

/* ------------------------------------------------------------------ */
/*  Clip region                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Rectangular clip region (4 shorts).
 *
 * Original: hal_clip_rect (typelib index 343 in the binary). Exact
 * field order is {left, top, right, bottom}; preserved.
 */
struct hal_clip_rect {
    uint16_t left;
    uint16_t top;
    uint16_t right;
    uint16_t bottom;
};
_Static_assert(sizeof(struct hal_clip_rect) == 8, "hal_clip_rect must be 8 bytes");

/**
 * @brief Header for a list of rectangular clip regions.
 *
 * Original: hal_clip_region_list (typelib index 344).
 */
struct hal_clip_region_list {
    int                   count;
    struct hal_clip_rect *regions;
};
_Static_assert(sizeof(struct hal_clip_region_list) == 8, "hal_clip_region_list must be 8 bytes");

/* ------------------------------------------------------------------ */
/*  Texture / material / format descriptors                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Texture-format descriptor stored inside @c hal_tex_info.
 *
 * 4-byte composite: two 8-bit type selectors + one 16-bit sub-format
 * code whose meaning depends on the active renderer backend.
 *
 * Original: hal_texture_format (typelib index 328).
 */
struct hal_texture_format {
    uint8_t level;          /**< +0x00 mip-level count (downscale asserts == 1). */
    uint8_t alphaMapScaleExp;   /**< +0x01 */
    int16_t formatWord;     /**< +0x02 low nibble = format code, bit 15 = RGBA/32-bit variant. */
};
_Static_assert(sizeof(struct hal_texture_format) == 4, "hal_texture_format must be 4 bytes");

/**
 * @brief Texture-creation descriptor -- source data + dimensions +
 *        format metadata consumed by @c hal_CreateTexture_569700 and
 *        the backend's @c CreateTexture vtable slot.
 *
 * 52 B total; field offsets match the binary typelib layout verbatim
 * (many @c field_NN slots are opaque scratch area reused by the
 * loader).
 *
 * Original: hal_tex_info (typelib index 329).
 */
struct hal_tex_info {
    uint8_t                  *data;                  /**< +0x00. */
    int                       field_4;               /**< +0x04. */
    int                       field_8;               /**< +0x08. */
    int                       field_C;               /**< +0x0C. */
    int                       field_10;              /**< +0x10. */
    int                       field_14;              /**< +0x14. */
    int                       field_18;              /**< +0x18. */
    int                       field_1C;              /**< +0x1C. */
    int                       palette_offset;        /**< +0x20. */
    char                     *name;                  /**< +0x24. */
    int16_t                   width;                 /**< +0x28. */
    int16_t                   height;                /**< +0x2A. */
    struct hal_texture_format texture_format;        /**< +0x2C. */
    uint8_t                   transparentColorR;     /**< +0x30: color-key R. */
    uint8_t                   transparentColorG;     /**< +0x31: color-key G. */
    uint8_t                   transparentColorB;     /**< +0x32: color-key B. */
    uint8_t                   transparentColorA;     /**< +0x33: color-key A. */
};
_Static_assert(sizeof(struct hal_tex_info) == 52, "hal_tex_info must be 52 bytes");

/**
 * @brief Per-vertex RGBA colour (4 bytes).
 *
 * Original: hal_vertex_color (typelib index 764).
 */
struct hal_vertex_color {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_vertex_color) == 4, "hal_vertex_color must be 4 bytes");

/**
 * @brief Per-tile RGBA colour stored inside @c struct @c layer.
 *
 * Layout-identical to @c hal_vertex_color but kept as a distinct type
 * so layer code reads "color" rather than "vertex_color".
 *
 * Original: hal_color_rgba (typelib index 331).
 */
struct hal_color_rgba {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");

/**
 * @brief Per-vertex world-space position (float triplet).
 *
 * Original: hal_vertex_float (typelib index 759).
 */
struct hal_vertex_float {
    float x;
    float y;
    float z;
};
_Static_assert(sizeof(struct hal_vertex_float) == 12, "hal_vertex_float must be 12 bytes");

/**
 * @brief Material descriptor -- 36-byte slot that combines a shading
 *        record with an optional texture handle.
 *
 * Storage layout is @c #pragma @c pack(1) -- the binary declares
 * @c field_11 as @c __unaligned @c __declspec(align(1)), so shininess /
 * field_11 / field_13 form an unaligned 4-byte group before @c name.
 * Total size is exactly 36 B so a 2048-slot table spans @c 0x12000 B.
 *
 * Original: hal_material (typelib index 326).
 */
#pragma pack(push, 1)
struct hal_material {
    int16_t  type;          /**< +0x00: 0 = free, low bit = has texture. */
    uint16_t index;         /**< +0x02: texture slot index if textured.  */
    float    ambient;       /**< +0x04: factor on the ambient light sum. */
    float    diffuse;       /**< +0x08: factor on the diffuse light sum. */
    float    specular;      /**< +0x0C: specular factor; 0 skips the specular term. */
    uint8_t  shininess;     /**< +0x10: specular exponent (light cache key). */
    int16_t  field_11;      /**< +0x11: unaligned 2-byte. */
    uint8_t  field_13;      /**< +0x13. */
    char     name[16];      /**< +0x14..+0x23. */
};
#pragma pack(pop)

_Static_assert(sizeof(struct hal_material) == 36, "hal_material must be 36 bytes");
_Static_assert(offsetof(struct hal_material, field_11) == 0x11, "hal_material.field_11 must be at +0x11");
_Static_assert(offsetof(struct hal_material, name) == 0x14, "hal_material.name must be at +0x14");

/**
 * @brief Pixel-format report filled in by
 *        @c hal_GetTexturePixelFormat_569E30.
 *
 * 16 B; describes a texture's on-card bit layout so callers can pack /
 * unpack pixels without knowing the backend.
 *
 * @c type values (from the binary):
 *   - 1  4bpp indexed
 *   - 2  8bpp indexed
 *   - 4  RGB direct-colour
 *   - 8  RGBA with separate alpha channel
 *
 * Original: hal_pixel_format_info (typelib index 349).
 */
struct hal_pixel_format_info {
    int     type;       /**< +0x00: format family code. */
    uint8_t bpp;        /**< +0x04. */
    uint8_t rShift;     /**< +0x05. */
    uint8_t rBits;      /**< +0x06. */
    uint8_t gShift;     /**< +0x07. */
    uint8_t gBits;      /**< +0x08. */
    uint8_t bShift;     /**< +0x09. */
    uint8_t bBits;      /**< +0x0A. */
    uint8_t aShift;     /**< +0x0B. */
    uint8_t aBits;      /**< +0x0C. */
    char    _pad[3];    /**< +0x0D..+0x0F: align to 4. */
};

/**
 * @brief Alpha-plane argument pair handed to the blend-alpha texture
 *        converters.
 *
 * Built on the stack by @c d3d_ConvertPixels_571210 for source formats
 * with an alpha map (format bits 0x800 / 0x400): @c alphaPlane is the
 * level's alpha map (srcData[mipLevel + 1]) and @c scaleExponent the
 * upscale exponent passed on to @c hal_UpscaleTexture_57C8E0.
 *
 * Original: hal_blend_source. 8 B.
 */
struct hal_blend_source {
    uint8_t *alphaPlane;     /**< +0x00: alpha map of the current level. */
    int32_t  scaleExponent;  /**< +0x04: upscale exponent (power of two). */
};
_Static_assert(sizeof(struct hal_blend_source) == 8, "hal_blend_source must be 8 bytes");
_Static_assert(offsetof(struct hal_blend_source, scaleExponent) == 0x04, "hal_blend_source.scaleExponent at +0x04");

/**
 * @brief Format-preference table -- 256 RGBA palette entries (4 B each,
 *        1024 B total) used as a default fallback colour map when the
 *        active backend prefers a specific palette format.
 *
 * Original: hal_format_preference_table (typelib index 330).
 */
struct hal_format_preference_table {
    uint32_t data[256];
};

#ifdef __cplusplus
}
#endif
