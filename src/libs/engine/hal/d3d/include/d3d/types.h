#pragma once

/**
 * @file d3d/types.h
 * @brief Public types for the D3D backend library.
 *
 * Device-quirk descriptor, texture catalog slot, palette slot and
 * texture-format table entry. Public so the tests can assert their byte
 * layouts.
 *
 * The DirectDraw / D3D COM interfaces referenced here are the binary's
 * actual choice -- IDirectDraw4 / IDirect3DDevice3 / IDirect3DTexture2 /
 * IDirectDrawSurface4 / IDirectDrawPalette. The binary predates DX7-era
 * 7.x interfaces despite linking against the DX7 SDK.
 */

#include <stddef.h>
#include <stdint.h>

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Per-GPU texture-coordinate mode descriptor.
 *
 * Matched by (@c vendorId, @c deviceId) against the live device's
 * @c DDDEVICEIDENTIFIER by @c d3d_DetectDeviceQuirks_5739F0. A
 * terminator entry (@c vendorId == 0) ends the table. @c mode is copied
 * into @c d3d_DeviceQuirks_73A788 and selects the UV scale / half-texel
 * variant in @c d3d_CalcTexInfo_5727E0.
 *
 * Original: d3d_device_quirk. 12 B.
 *
 * Table contents (d3d_DeviceQuirkTable_63B248):
 *  - 1002h:4750h (ATI 3D Rage Pro)       -> mode 1
 *  - 12D2h:0018h (NVIDIA/SGS Riva 128)   -> mode 2
 *  - 1163h:2000h (Rendition Verite 2x00) -> mode 3
 *  - { 0, 0, 0, "" }                     -- terminator
 */
struct d3d_device_quirk {
    int32_t vendorId;   /**< +0x00: PCI vendor id. */
    int32_t deviceId;   /**< +0x04: PCI device id. */
    uint8_t mode;       /**< +0x08: texture-coordinate mode (0..3). */
    char    _pad[3];    /**< +0x09. */
};
_Static_assert(sizeof(struct d3d_device_quirk) == 12, "d3d_device_quirk must be 12 bytes");
_Static_assert(offsetof(struct d3d_device_quirk, mode) == 0x08, "d3d_device_quirk.mode at +0x08");

/**
 * @brief Palette-catalog slot. Backs each entry in
 *        @c d3d_PaletteSlots_734500[2048].
 *
 * Original: d3d_palette_slot. 12 B.
 *
 * @c data points at a gsys-allocated copy of the source RGB24 palette
 * (3 B per entry); NULL marks a free slot. @c ddPalette is the
 * DirectDraw palette object (created by @c d3d_CreatePalette_572080;
 * set to NULL by @c d3d_AllocPalette_5721E0, which only caches the
 * data). @c d3d_FreePalette_571F70 clears only @c data.
 */
struct d3d_palette_slot {
    uint8_t             *data;        /**< +0x00: RGB24 copy, NULL = free. */
    IDirectDrawPalette  *ddPalette;   /**< +0x04. */
    uint16_t             entryCount;  /**< +0x08: 16 or 256. */
    int16_t              _pad;        /**< +0x0A. */
};
_Static_assert(sizeof(struct d3d_palette_slot) == 12, "d3d_palette_slot must be 12 bytes");
_Static_assert(offsetof(struct d3d_palette_slot, ddPalette) == 0x04, "d3d_palette_slot.ddPalette at +0x04");
_Static_assert(offsetof(struct d3d_palette_slot, entryCount) == 0x08, "d3d_palette_slot.entryCount at +0x08");

/**
 * @brief Texture-format catalog entry. 16 slots live in
 *        @c d3d_TextureFormats_72DCE0; @c d3d_TextureFormatCount_72DFA0
 *        counts how many are populated.
 *
 * Original: d3d_texture_format. 44 B (0x2C).
 *
 * @c kind low nibble = format class written by
 * @c d3d_EnumTextureFormatsCallback_573A40:
 *   0 = DDPF_PALETTEINDEXED4   1 = DDPF_PALETTEINDEXED8
 *   2 = DDPF_RGB, 16 bpp       3 = DDPF_RGB, 32 bpp
 *   5 = DDPF_LUMINANCE (gShift/gBits = luminance, aShift/aBits = alpha)
 * @c kind bit 15 is set when the format has alpha bits. The paletted
 * classes never get shift/bit bytes from the callback.
 */
struct d3d_texture_format {
    uint16_t       kind;         /**< +0x00: class (low nibble) | 0x8000 alpha. */
    uint8_t        rShift;       /**< +0x02. */
    uint8_t        rBits;        /**< +0x03. */
    uint8_t        gShift;       /**< +0x04. */
    uint8_t        gBits;        /**< +0x05. */
    uint8_t        bShift;       /**< +0x06. */
    uint8_t        bBits;        /**< +0x07. */
    uint8_t        aShift;       /**< +0x08. */
    uint8_t        aBits;        /**< +0x09. */
    int16_t        _pad;         /**< +0x0A. */
    DDPIXELFORMAT  pixelFormat;  /**< +0x0C: enumerated format, copied verbatim. */
};
_Static_assert(sizeof(struct d3d_texture_format) == 44, "d3d_texture_format must be 44 bytes");
_Static_assert(offsetof(struct d3d_texture_format, kind) == 0x00, "d3d_texture_format.kind at +0x00");
_Static_assert(offsetof(struct d3d_texture_format, rShift) == 0x02, "d3d_texture_format.rShift at +0x02");
_Static_assert(offsetof(struct d3d_texture_format, pixelFormat) == 0x0C, "d3d_texture_format.pixelFormat at +0x0C");

/**
 * @brief Texture-catalog slot. 2048 slots live in
 *        @c d3d_Textures_72BCC0[2048] as @c d3d_texture*. Allocated by
 *        @c d3d_CreateTexture_5724B0 via @c gsys_Malloc_5846F0 (not
 *        zeroed); cleared to NULL by @c d3d_FreeTexture_572460.
 *
 * Original: d3d_texture. 100 B (0x64).
 *
 * The UV scale / half-texel fields hold two variants written by
 * @c d3d_CalcTexInfo_5727E0 according to @c d3d_DeviceQuirks_73A788;
 * the draw path selects [1] when render flag 0x40 is set, else [0].
 */
struct d3d_texture {
    uint16_t                format;            /**< +0x00: HAL format word (class in low nibble). */
    int16_t                 paletteSlot;       /**< +0x02: palette slot, -1 = none. */
    uint16_t                srcWidth;          /**< +0x04. */
    uint16_t                srcHeight;         /**< +0x06. */
    uint16_t                texWidth;          /**< +0x08: surface width (power of two). */
    uint16_t                texHeight;         /**< +0x0A: surface height. */
    float                   texUScale[2];      /**< +0x0C. */
    float                   texVScale[2];      /**< +0x14. */
    float                   texUHalfPixel[2];  /**< +0x1C. */
    float                   texVHalfPixel[2];  /**< +0x24. */
    uint8_t                 colorKey[4];       /**< +0x2C: R, G, B, A key (set for format bit 0x4000 only). */
    int32_t                 bufferSize;        /**< +0x30: texel bytes. */
    IDirectDrawSurface4    *surface;           /**< +0x34. */
    IDirect3DTexture2      *texture;           /**< +0x38. */
    DDPIXELFORMAT          *pixelFormat;       /**< +0x3C: selected d3d_texture_format::pixelFormat. */
    char                    mipCount;          /**< +0x40. */
    char                    name[35];          /**< +0x41. */
};
_Static_assert(sizeof(struct d3d_texture) == 100, "d3d_texture must be 100 bytes");
_Static_assert(offsetof(struct d3d_texture, texUScale) == 0x0C, "d3d_texture.texUScale at +0x0C");
_Static_assert(offsetof(struct d3d_texture, texVScale) == 0x14, "d3d_texture.texVScale at +0x14");
_Static_assert(offsetof(struct d3d_texture, texUHalfPixel) == 0x1C, "d3d_texture.texUHalfPixel at +0x1C");
_Static_assert(offsetof(struct d3d_texture, texVHalfPixel) == 0x24, "d3d_texture.texVHalfPixel at +0x24");
_Static_assert(offsetof(struct d3d_texture, colorKey) == 0x2C, "d3d_texture.colorKey at +0x2C");
_Static_assert(offsetof(struct d3d_texture, bufferSize) == 0x30, "d3d_texture.bufferSize at +0x30");
_Static_assert(offsetof(struct d3d_texture, pixelFormat) == 0x3C, "d3d_texture.pixelFormat at +0x3C");
_Static_assert(offsetof(struct d3d_texture, mipCount) == 0x40, "d3d_texture.mipCount at +0x40");

#ifdef __cplusplus
}
#endif
