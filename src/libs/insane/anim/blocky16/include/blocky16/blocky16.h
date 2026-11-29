#pragma once

/**
 * @file blocky16.h
 * @brief BLOCKY16 -- Factor 5's motion-compensated block video codec
 *        ("Block16-Tile"). The engine decodes INSANE ANIM resources through
 *        it. The module registers two LecShare services:
 *
 *   - @c LECMODULE=insane_blocky16_flobdec -- four-slot lifecycle vtable.
 *   - @c FLOBDEC=insane_blocky16           -- the eight-slot codec service
 *                                             vtable (@ref blocky16_flobdec_vtable).
 *
 * On Startup the module resolves @c BITMAP.clear (triple-buffer allocation)
 * and @c MEMORY.workspace (the 128 KB colour-conversion LUT).
 * @ref blocky16_AllocState_52C839 builds the triple buffer and the
 * block-partition tables; @ref blocky16_FreeState_52C9E3 releases them.
 *
 * Decoding is driven by @ref blocky16_Decode_52CA81 (FLOBDEC slot +0x14):
 * the frame header's @c codecType (0..8) selects a raw, half-resolution,
 * motion-compensated tile, reference-copy, RLE or paletted decoder, the
 * result is blitted through the configured blit callback (or
 * @c bitmap_BlitDefault_52EAA7), and @c swapMode rotates the three frame
 * buffers. The motion codebook holds 255 (dx,dy) pairs.
 *
 * Namespace prefix: blocky16_
 * Original source file: D_bloc16.c (F:\\btm\\INSANE\\source\\FLOBJECT)
 */

#include <stdint.h>

#include <stddef.h>   /* offsetof for the layout guards */
#include "lecshare/types.h"     /* struct lec_share, struct lec_module_vtable */
#include "insane/bitmap.h"      /* struct insane_bitmap, struct insane_bitmap_vtable, struct rect_xywh */
#include "insane/memory.h"      /* struct memory_buffers_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

struct blocky16_frame_header;

/**
 * @brief The published FLOBDEC codec service vtable (32 bytes, 8 slots).
 *
 * Slot order is binary-significant; it mirrors the initialiser of
 * @c blocky16_FlobdecVtable_635510 exactly. The original Decode slot also
 * forwards the caller's EBX to the blit path; a member pointer cannot
 * express that register, and the port's blit callees take no EBX operand.
 *
 * Original: blocky16_flobdec_vtable (struct #727).
 */
struct blocky16_flobdec_vtable {
    char *(__cdecl *GetInfo_52C75F)(int query);                          /**< +0x00 */
    int   (__cdecl *GetCodecId_52C79B)(void);                            /**< +0x04 */
    int   (__cdecl *GetFlags_52C7A5)(void);                              /**< +0x08 */
    void  (__cdecl *Reset_52C7AC)(void);                                 /**< +0x0C */
    int   (__cdecl *Setup_52C7B6)(int16_t *params);                      /**< +0x10 */
    int   (__cdecl *Decode_52CA81)(struct insane_bitmap *dstBitmap,
                                   struct rect_xywh *clipRect,
                                   int dstX, int dstY,
                                   unsigned int *palette,
                                   struct blocky16_frame_header *frameHeader,
                                   int blockSize, char flags);           /**< +0x14 */
    int   (__cdecl *Stub_52CAAA)(void);                                  /**< +0x18 returns -1 */
    int   (__cdecl *GetFrameInfo_52CAB2)(int16_t *frameHeader, int query,
                                         int *outField0, int *outField4,
                                         int *outWidth, int *outHeight); /**< +0x1C */
};
_Static_assert(sizeof(struct blocky16_flobdec_vtable) == 32, "blocky16_flobdec_vtable must be 32 bytes");

/**
 * @brief A 4x4-tile two-region partition entry (128 bytes).
 *
 * @c insideIdx / @c outsideIdx hold cell indices @c (y<<2)|x in descending
 * order; @ref blocky16_BuildMotionTables_52CB19 scales them into the
 * pixel offsets @c insideOfs / @c outsideOfs (@c x + stride*y, truncated
 * to 16 bits). The tile kernels read the offsets as unsigned 16-bit pixel
 * offsets and the counts as bytes.
 *
 * Original: blocky16_small_entry (struct #728).
 */
struct blocky16_small_entry {
    int16_t insideOfs[16];      /**< +0x00 */
    int16_t outsideOfs[16];     /**< +0x20 */
    uint8_t insideIdx[16];      /**< +0x40 */
    uint8_t outsideIdx[16];     /**< +0x50 */
    uint8_t insideCount;        /**< +0x60 */
    uint8_t outsideCount;       /**< +0x61 */
    uint8_t pad[30];            /**< +0x62 */
};
_Static_assert(sizeof(struct blocky16_small_entry) == 0x80, "blocky16_small_entry must be 128 bytes");
_Static_assert(offsetof(struct blocky16_small_entry, insideOfs) == 0x00, "small_entry.insideOfs @0x00");
_Static_assert(offsetof(struct blocky16_small_entry, outsideOfs) == 0x20, "small_entry.outsideOfs @0x20");
_Static_assert(offsetof(struct blocky16_small_entry, insideIdx) == 0x40, "small_entry.insideIdx @0x40");
_Static_assert(offsetof(struct blocky16_small_entry, outsideIdx) == 0x50, "small_entry.outsideIdx @0x50");
_Static_assert(offsetof(struct blocky16_small_entry, insideCount) == 0x60, "small_entry.insideCount @0x60");
_Static_assert(offsetof(struct blocky16_small_entry, outsideCount) == 0x61, "small_entry.outsideCount @0x61");
_Static_assert(offsetof(struct blocky16_small_entry, pad) == 0x62, "small_entry.pad @0x62");

/**
 * @brief An 8x8-tile two-region partition entry (388 bytes).
 *
 * Same scheme as @ref blocky16_small_entry with cell indices @c (y<<3)|x.
 *
 * Original: blocky16_big_entry (struct #729).
 */
struct blocky16_big_entry {
    int16_t insideOfs[64];      /**< +0x000 */
    int16_t outsideOfs[64];     /**< +0x080 */
    uint8_t insideIdx[64];      /**< +0x100 */
    uint8_t outsideIdx[64];     /**< +0x140 */
    uint8_t insideCount;        /**< +0x180 */
    uint8_t outsideCount;       /**< +0x181 */
    uint8_t pad[2];             /**< +0x182 */
};
_Static_assert(sizeof(struct blocky16_big_entry) == 388, "blocky16_big_entry must be 388 bytes");

/**
 * @brief BLOCKY16 compressed-frame header (0x230 bytes) + payload.
 *
 * @c solidColors are the four 16bpp colours selected by tile opcodes
 * 0xF9..0xFC; @c fillColor is the raw pixel used to clear both reference
 * buffers on a keyframe (seqNb 0); @c decompSize is the codec 5 output
 * byte count; @c palette serves codecs 6/7/8 and opcodes 0xF7/0xFD.
 * @c gfxData is the flexible payload that follows the fixed header.
 *
 * Original: blocky16_frame_header (struct #730).
 */
struct blocky16_frame_header {
    uint8_t  unknown_00[8];     /**< +0x000 */
    int16_t  width;             /**< +0x008 */
    int16_t  unknown_0A;        /**< +0x00A */
    int16_t  height;            /**< +0x00C */
    int16_t  unknown_0E;        /**< +0x00E */
    int16_t  seqNb;             /**< +0x010 */
    uint8_t  codecType;         /**< +0x012 0..8 */
    uint8_t  swapMode;          /**< +0x013 0/1/2 */
    uint8_t  unknown_14[4];     /**< +0x014 */
    int16_t  solidColors[4];    /**< +0x018 opcodes 0xF9..0xFC */
    uint8_t  fillColor[4];      /**< +0x020 */
    int      decompSize;        /**< +0x024 */
    int16_t  palette[256];      /**< +0x028 */
    int16_t  pixelFormat;       /**< +0x228 0 -> 8 */
    uint8_t  pad[6];            /**< +0x22A */
    uint8_t  gfxData[1];        /**< +0x230 flexible payload (decl as [1]). */
};
/* gfxData is a trailing array modelled as [1], so sizeof exceeds the
 * header extent; guard the field offsets instead. */
_Static_assert(offsetof(struct blocky16_frame_header, solidColors) == 0x18,
               "blocky16_frame_header.solidColors must start at 0x18");
_Static_assert(offsetof(struct blocky16_frame_header, palette) == 0x28,
               "blocky16_frame_header.palette must start at 0x28");
_Static_assert(offsetof(struct blocky16_frame_header, gfxData) == 0x230,
               "blocky16_frame_header.gfxData must start at 0x230");

/**
 * @brief Blit callback installed by Configure command 1.
 *
 * Receives the destination bitmap, its clip rectangle, the destination
 * position, the decoded frame bitmap, the caller's palette and the
 * colour-conversion LUT (NULL when no conversion is needed).
 */
typedef int (__cdecl *blocky16_blit_func)(struct insane_bitmap *targetBitmap,
                                          struct rect_xywh *clipRect,
                                          int x, int y,
                                          struct insane_bitmap *frameBitmap,
                                          unsigned short *palette,
                                          int *convTable);

/* ------------------------------------------------------------------ */
/*  Module globals (defined in blocky16.c)                             */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable        blocky16_ModuleVtable_635500;
extern struct blocky16_flobdec_vtable  blocky16_FlobdecVtable_635510;

/** Motion codebook: 255 (dx,dy) pairs, dx/dy in -43..43. */
extern int16_t blocky16_MotionVectors_635530[255][2];

/* Runtime motion-offset and partition tables (BSS). */
extern int16_t                     blocky16_Table_728B00[256];
extern struct blocky16_small_entry blocky16_TableSmall_720B00[256];
extern struct blocky16_big_entry   blocky16_BigInsideOfs_7086E0[256];

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init: register LECMODULE=insane_blocky16_flobdec and FLOBDEC=insane_blocky16.
 * @param share LecShare dispatch table.
 * @param config Opaque module config, the GetService fallback.
 * @return Always 0.
 */
int   __cdecl blocky16_Init_52C5A0(struct lec_share *share, void *config);

/**
 * @brief Configure the module with (command, value) pairs, terminated by command 0.
 * @param cmd First command: 1 = set the blit callback (value: blocky16_blit_func), 2 = get it (value:
 *       out pointer), 3 = get the last decoded bitmap (value: out pointer).
 * @param ... The current command's void * value, then further (command, value) pairs.
 * @return 0 on success, -1 on an unknown command.
 * @details Example: blocky16_Configure_52C5E1(1, &callback, 0).
 */
int   __cdecl blocky16_Configure_52C5E1(int cmd, ...);

/**
 * @brief Module Shutdown: unregister FLOBDEC=insane_blocky16, then LECMODULE=insane_blocky16_flobdec.
 * @return Result of the last UnregisterService call.
 */
int   __cdecl blocky16_Shutdown_52C68E(void);

/**
 * @brief Module Startup: resolve the BITMAP.clear and MEMORY.workspace services.
 * @return 0 on success, -1 if either service is missing.
 */
int   __cdecl blocky16_Startup_52C6B4(void);

/**
 * @brief Module Cleanup: reset the decoder state, then release the BITMAP and MEMORY services.
 */
void  __cdecl blocky16_Cleanup_52C731(void);

/* ------------------------------------------------------------------ */
/*  FLOBDEC codec service vtable slots.                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Return a module info string.
 * @param query 0 = name, 1 = short description, 2 = long description.
 * @return The matching string, or the empty string for any other id.
 */
char *__cdecl blocky16_GetInfo_52C75F(int query);

/**
 * @brief Return the codec 4CC identifier.
 * @return 'Bl16' (0x426C3136).
 */
int   __cdecl blocky16_GetCodecId_52C79B(void);

/**
 * @brief Return the decoder capability flags (the FLOBDEC consumer tests bit 0x10, overlay
 *        store/fetch).
 * @return Always 0.
 */
int   __cdecl blocky16_GetFlags_52C7A5(void);

/**
 * @brief Reset the decoder state (frees the triple buffer and the colour LUT).
 *
 * Original: D_bloc16.c
 */
void  __cdecl blocky16_Reset_52C7AC(void);

/**
 * @brief Set the decoder up for a frame's parameters; re-allocates the state if format, width or height
 *        changed.
 * @param params [1] = width, [2] = height (rounded up to a multiple of 8), [3] = format.
 * @return Always 0.
 */
int   __cdecl blocky16_Setup_52C7B6(int16_t *params);

/**
 * @brief Read width and height (and two raw words) from a frame header.
 * @param frameHeader Frame header viewed as 16-bit words.
 * @param query Must be 0x100.
 * @param outField0 Optional receiver for the word at +0x00.
 * @param outField4 Optional receiver for the word at +0x04.
 * @param outWidth Optional receiver for the width (+0x08).
 * @param outHeight Optional receiver for the height (+0x0C).
 * @return 0 on success, -1 if query != 0x100.
 */
int   __cdecl blocky16_GetFrameInfo_52CAB2(int16_t *frameHeader, int query,
                                           int *outField0, int *outField4,
                                           int *outWidth, int *outHeight);

/* ------------------------------------------------------------------ */
/*  Frame decode.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Decode one BLOCKY16 frame and blit it (FLOBDEC Decode slot).
 * @param dstBitmap Destination bitmap (NULL: decode only, no blit).
 * @param clipRect Clip rectangle in the destination.
 * @param dstX Destination X.
 * @param dstY Destination Y.
 * @param palette Caller palette, passed to the blit.
 * @param frameHeader Compressed frame header and payload.
 * @param blockSize Unused.
 * @param flags Decode flags (bit 2: skip codecs 2/3/4 when swapMode is 0).
 * @return The blit result, or 0 when the frame was skipped.
 */
int   __cdecl blocky16_Decode_52CA81(struct insane_bitmap *dstBitmap,
                                     struct rect_xywh *clipRect,
                                     int dstX, int dstY,
                                     unsigned int *palette,
                                     struct blocky16_frame_header *frameHeader,
                                     int blockSize, char flags);

/**
 * @brief Decode a half-resolution frame (codec type 1) to full size with interpolation.
 * @param dst Destination 16bpp frame (width * height pixels).
 * @param src Source: height/2 rows of width/2 16bpp pixels.
 * @param width Frame width in pixels (even).
 * @param height Frame height in pixels (even).
 */
void  __cdecl blocky16_DecodeType1_52DF63(uint16_t *dst, uint16_t *src, int width, int height);

/**
 * @brief Decode a half-resolution paletted frame (codec type 7) to full size with interpolation.
 * @param dst Destination 16bpp frame (width * height pixels).
 * @param src Source: height/2 rows of width/2 8-bit palette indices.
 * @param width Frame width in pixels (even).
 * @param height Frame height in pixels (even).
 * @param palette 256-entry 16bpp palette (frame header +0x28).
 */
void  __cdecl blocky16_DecodeType7_52E146(uint16_t *dst, uint8_t *src, int width, int height,
                                          uint16_t *palette);

/**
 * @brief Average two 16bpp RGB565 pixels per channel (truncating).
 * @param pixel1 First pixel.
 * @param pixel2 Second pixel.
 * @return The per-channel average.
 */
uint16_t __cdecl blocky16_InterpolatePixel_52E0D2(uint16_t pixel1, uint16_t pixel2);

/* ------------------------------------------------------------------ */
/*  Decode state.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate the decoder state: output bitmap plus two back buffers (zeroed),
 *        the 4x4 and 8x8 partition tables and the 128 KB colour-LUT scratch buffer.
 * @param width   Frame width.
 * @param height  Frame height (already rounded up to a multiple of 8).
 * @param format  Bitmap pixel format.
 * @return 0 on success, the BitmapService error code on failure (partial state is rolled back).
 *
 * Original: D_bloc16.c
 */
int   __cdecl blocky16_AllocState_52C839(int width, int height, int format);

/**
 * @brief Free the output bitmap, both back buffers and the colour-LUT scratch buffer.
 *
 * Quirk: the DeltaBuf0, DeltaBuf1 and dst pixel pointers are left as they are.
 * Original: D_bloc16.c
 */
void  __cdecl blocky16_FreeState_52C9E3(void);

/* ------------------------------------------------------------------ */
/*  Table construction.                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Scale the (dx,dy) motion codebook and the partition index lists into pixel offsets.
 * @param stride  Destination row pitch in pixels (the frame width); nothing runs if it equals the cached one.
 * @details Writes dx + stride*dy for the 255 codebook pairs into blocky16_Table_728B00 (entry 255 is
 *          never written); partition cells become (idx&3) + stride*(idx>>2) for 4x4 and
 *          (idx&7) + stride*(idx>>3) for 8x8, truncated to 16 bits.
 *
 * Original: D_bloc16.c
 */
void  __cdecl blocky16_BuildMotionTables_52CB19(int stride);

/**
 * @brief Build the 256 two-region partition entries for 4x4 (blockSize 4) or 8x8 (blockSize 8) tiles.
 * @param blockSize  4 or 8.
 *
 * Original: D_bloc16.c
 */
void  __cdecl blocky16_InitTables_52CD87(int blockSize);

/**
 * @brief Build the 16bpp colour-conversion LUT in the scratch buffer when the destination
 *        channel shifts differ from the decode bitmap's (cached by shift triple).
 * @param dstFormat  Destination bitmap whose RGB format drives the LUT.
 * @return The BlitRow result, or dstFormat when no rebuild ran.
 *
 * Original: D_bloc16.c
 */
struct insane_bitmap *__cdecl blocky16_BuildColorLut_52DE50(struct insane_bitmap *dstFormat);

#ifdef __cplusplus
}
#endif
