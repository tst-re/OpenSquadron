#pragma once


#include <stddef.h>   /* offsetof for the layout guards */
/**
 * @file animframe.h
 * @brief ANIMFRAME -- the INSANE animation-frame service that parses SANM
 *        (SMUSH) frame blocks and drives the FLOBDEC video codecs (the
 *        blocky16 codec among them). It is to FLOBDEC codecs what READAUTO
 *        is to READANIM readers: at Startup it enumerates every module
 *        registered under the @c FLOBDEC service type and caches each
 *        codec's @ref flobdec_vtable; @ref animframe_DecodeFrame_50931D
 *        reads an IFF-like frame block, matches each sub-block's 4CC type
 *        against the cached codecs' GetInfo1 id, and dispatches the block
 *        to that codec's DecodeBlock slot (blocky16_Decode in the real
 *        game). The decode therefore flows animplay -> animframe ->
 *        FLOBDEC (blocky16).
 *
 * The module registers three LecShare services:
 *   - @c LECMODULE=insane_animframe -- four-slot lifecycle vtable.
 *   - @c ANIMFRAME=insane           -- the six-slot frame service vtable
 *                                      (@ref animframe_vtable).
 *   - @c DEBUG=animframe            -- the three-slot diagnostics vtable.
 *
 * Besides codec-block dispatch, @ref animframe_DecodeFrame_50931D handles
 * four special meta-blocks itself: @c npal (gradual palette fade),
 * @c load (preload-buffer accumulation), @c stor (mark a block for overlay
 * save) and @c ftch (replay the saved overlay block).
 *
 * Namespace prefix: animframe_
 * Original source file: Frame.c (F:\\btm\\INSANE\\source\\ANIMATE\\Frame.c)
 */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap_vtable, struct rect_xywh */
#include "insane/services.h"  /* struct virtherc_vtable (VIRTHERC.debug) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Generic FLOBDEC codec service vtable (24 bytes, 6 slots).
 *
 * The shape every FLOBDEC codec (blocky16, ...) registers under the
 * @c FLOBDEC service type and exposes via @c FLOBDEC.temp. ANIMFRAME
 * calls into these slots: @c GetInfo1 (slot 1) reports the codec's 4CC
 * block id used for block matching, @c GetInfo2 (slot 2) reports codec
 * capability flags (bit 4 = supports overlay save), @c Reset (slot 3)
 * clears decoder state, @c LoadData (slot 4) streams in preload data, and
 * @c DecodeBlock (slot 5) decompresses a frame block into the dst bitmap.
 *
 * Original: flobdec_vtable (Frame.c, struct #233).
 */
struct flobdec_vtable {
    void *(__cdecl *Init)(void);                                             /**< +0x00 */
    int   (__cdecl *GetInfo1)(void);                                         /**< +0x04 codec block-type 4CC id */
    int   (__cdecl *GetInfo2)(void);                                         /**< +0x08 capability flags */
    void  (__cdecl *Reset)(void);                                           /**< +0x0C */
    void  (__cdecl *LoadData)(void *data, int size);                         /**< +0x10 */
    char  (__cdecl *DecodeBlock)(int dst, int x, int y, int p, char *pal,
                                 void *data, int size, int flags,
                                 int p1, int p2);                            /**< +0x14 */
};
_Static_assert(sizeof(struct flobdec_vtable) == 24, "flobdec_vtable must be 24 bytes");

struct animframe_load_block;

/**
 * @brief ANIMFRAME's published frame service vtable (24 bytes, 6 slots).
 *
 * Bound into the @c ANIMFRAME=insane service. The slot order mirrors
 * @c animframe_FrameVtable_62D738's initialiser exactly: Init (reset all
 * decoders), LoadFrame, DecodeFrame (the core block parser + codec
 * dispatch), Present (blit + palette commit), PreloadData (accumulate
 * preload blocks), ReadPreload (read from the preload buffer).
 *
 * Slot order: ResetDecoders, LoadFrame, DecodeFrame, Present, PreloadData,
 * ReadPreload.
 *
 * Original: animframe_vtable (Frame.c @ 0x62D738, struct #232).
 */
struct animframe_vtable {
    int     (__cdecl *ResetDecoders_5091CB)(void);                          /**< +0x00 */
    int     (__cdecl *LoadFrame_50920C)(void *data, int dataSize);          /**< +0x04 */
    short   (__cdecl *DecodeFrame_50931D)(int dstBitmap, int dstX, int dstY,
                                          int dstParam, char *palette,
                                          int *outFlags1, int *outFlags2,
                                          short flags, int param1, int param2,
                                          unsigned char *blockData,
                                          int blockSize);                   /**< +0x08 */
    void    (__cdecl *Present_509B4D)(int bitmap, struct rect_xywh *clipRect,
                                      int dstX, int dstY, int palette,
                                      char frameFlags, char paletteFlags,
                                      short controlFlags);                  /**< +0x0C */
    void    (__cdecl *PreloadData_509A27)(struct animframe_load_block *blockData, int blockSize); /**< +0x10 */
    char   *(__cdecl *ReadPreload_509AE2)(int size);                        /**< +0x14 */
};
_Static_assert(sizeof(struct animframe_vtable) == 24, "animframe_vtable must be 24 bytes");

/**
 * @brief Three-slot DEBUG diagnostics vtable registered under
 *        @c DEBUG=animframe.
 *
 * Original: insane_debug_vtable (Frame.c @ 0x62D750).
 */
struct animframe_debug_vtable {
    char *(__cdecl *GetInfo_509C06)(int query);                             /**< +0x00 */
    int   (__cdecl *SetFlags_509C42)(int flags);                            /**< +0x04 */
    int   (__cdecl *GetFlags_509C4F)(void);                                 /**< +0x08 */
};


/**
 * @brief Minimal view of the @c VIDEO.display service vtable as ANIMFRAME
 *        consumes it.
 *
 * Optional (NULL when @c VIDEO.display is absent). Only the slots ANIMFRAME
 * drives in @ref animframe_Present_509B4D are typed precisely; the rest are
 * placeholders to fix slot offsets.
 *
 * Original: insane_video_vtable (typelib struct #273, 44 bytes).
 */
struct animframe_video_vtable {
    int   (__cdecl *GetBounds)(int *outW, int *outH);                       /**< +0x00 */
    void *(__cdecl *GetInfo)(void);                                         /**< +0x04 */
    int   (__cdecl *Blit)(int bitmap, int x, int y, struct rect_xywh *clip); /**< +0x08 */
    int   (__cdecl *BlitLocked)(int bitmap, int x, int y, struct rect_xywh *clip); /**< +0x0C */
    int   (__cdecl *SetPalette)(int palette);                              /**< +0x10 */
    int   (__cdecl *SetPaletteRange)(int palette, int start, int count);   /**< +0x14 */
    int   (__cdecl *ClearPalette_06)(int a1, int a2, int a3);              /**< +0x18 (sub_06) */
    int  *(__cdecl *GetPalette)(void);                                      /**< +0x1C */
    int   (__cdecl *SetBrightness)(int level);                             /**< +0x20 */
    int   (__cdecl *GetBrightness)(void);                                   /**< +0x24 */
    int   (__cdecl *BlitCore)(int *dst, int src, int param, int *clip, int *mask); /**< +0x28 */
};

/**
 * @brief Preload "load" sub-block header (10 bytes + flexible data).
 *
 * Original: animframe_load_block (Frame.c, struct #234).
 */
struct animframe_load_block {
    short loadType;     /**< +0x00 */
    short sequence;     /**< +0x02 */
    char  reserved[6];  /**< +0x04 */
    char  data[1];      /**< +0x0A flexible payload */
};
/* No sizeof guard: data is a trailing array modelled as [1], so sizeof
 * exceeds what the decompiler reports -- and what the decompiler reports IS the offset of that
 * member, the record being variable-length. Guard the header extent. */
_Static_assert(offsetof(struct animframe_load_block, data) == 0xa,
               "animframe_load_block.data must start at 0xa");

/* ------------------------------------------------------------------ */
/*  Module-private vtables + resolved service-slot pointers.            */
/*  (defined in animframe.c)                                            */
/* ------------------------------------------------------------------ */

/** @brief Module lifecycle vtable registered under @c LECMODULE=insane_animframe.
 *  Original: animframe_ModuleVtable (Frame.c @ 0x62D728). */
extern struct lec_module_vtable animframe_ModuleVtable_62D728;

/** @brief Six-slot frame service vtable registered under @c ANIMFRAME=insane.
 *  Original: animframe_FrameVtable (Frame.c @ 0x62D738). */
extern struct animframe_vtable animframe_FrameVtable_62D738;

/** @brief Three-slot DEBUG diagnostics vtable registered under @c DEBUG=animframe.
 *  Original: animframe_DebugVtable (Frame.c @ 0x62D750). */
extern struct animframe_debug_vtable animframe_DebugVtable_62D750;

/* Cached share/config + resolved services (Frame.c .bss). */
extern struct memory_buffers_vtable    *animframe_MemoryService_70867C;
extern struct insane_bitmap_vtable     *animframe_BitmapService_708680;
extern struct lec_share                *animframe_Share_708684;
extern struct virtherc_vtable *animframe_DebugService_708688;
extern struct animframe_video_vtable   *animframe_VideoService_70868C;

/* Decoder discovery tables (caches the FLOBDEC codecs found at Startup). */
extern void                  *animframe_DecoderInfo2_6B0658[100]; /**< per-codec capability flags */
extern struct flobdec_vtable *animframe_Decoders_6B07E8[100];     /**< per-codec vtable */
extern void                  *animframe_DecoderInfo1_6B0978[100]; /**< per-codec block-type 4CC id */
extern int                    animframe_DecoderCount_6B0F14;

/* Overlay + preload buffer state (configured elsewhere in the binary; the
 * sizes default to 0, in which case Startup skips the allocation). */
extern char *animframe_OverlayBuffer_6B0F18;
extern char *animframe_PreloadBuffer_6B0F1C;
extern int   animframe_OverlayBufSize_6B0F20;
extern int   animframe_PreloadBufSize_6B0F24;
extern int   animframe_PreloadOffset_6B0F28;
extern int   animframe_PreloadLastSeq_6B0F30;
extern int   animframe_DebugFlags_6B0F10;        /**< bit 0x80000 parse, 0x40000 unknown block, 0x20000 bad header messages */
extern int   animframe_PaletteFadeSteps_6B0F2C;  /**< remaining npal fade steps */

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare Init callback -- registers the LECMODULE lifecycle, the ANIMFRAME frame service, and
 *        the DEBUG diagnostics vtables.
 * @param share LecShare API singleton.
 * @param param Opaque module parameter (cached, forwarded to GetService).
 * @return Always 0.
 */
int __cdecl animframe_InitAnimFrameModule_508D40(struct lec_share *share, void *param);

/**
 * @brief Module shutdown -- unregisters ANIMFRAME, LECMODULE and DEBUG.
 * @return Result of the final UnregisterService call.
 */
int __cdecl animframe_Shutdown_508E10(void);

/**
 * @brief Module startup -- acquires services and enumerates FLOBDEC codecs.
 * @return 0 on success, -1 if a required service or buffer is unavailable.
 *
 * Original: Frame.c
 */
int __cdecl animframe_Startup_508E47(void);

/**
 * @brief Module cleanup -- releases all services, frees buffers, releases and clears the cached codecs.
 * @details Releases BITMAP and MEMORY, then VIDEO and VIRTHERC when they were acquired; frees the
 *          overlay buffer (Frame.c line 256) and the preload buffer (line 257) when allocated; releases
 *          and clears every decoder slot and resets the decoder count.
 *
 * Original: Frame.c
 */
void __cdecl animframe_Cleanup_50909C(void);

/**
 * @brief Sets buffer sizes from (tag, value) pairs ended by a tag of 0.
 * @param tag First option tag, followed by its value and further pairs.
 * @return 0 on success, -1 on an unknown tag (pairs before it have already been applied). No caller
 *         exists in the binary.
 * @details Tag 1 = overlay buffer size (animframe_OverlayBufSize_6B0F20), tag 2 = preload buffer size
 *          (animframe_PreloadBufSize_6B0F24). The next Startup allocates each buffer only when its size
 *          is not zero.
 */
int __cdecl animframe_Configure_508D96(int tag, ...);

/**
 * @brief Calls Reset on every non-NULL cached FLOBDEC decoder.
 * @return Not meaningful (loop counter left in EAX; animplay relays it).
 */
int __cdecl animframe_ResetDecoders_5091CB(void);

/**
 * @brief Streams a frame's blocks into the matching codecs' LoadData slots.
 * @param data Block stream.
 * @param dataSize Stream size in bytes.
 * @return Always 0.
 * @details Walks the block stream (big-endian 4CC type + size, word-aligned; the loop runs while more
 *          than 4 bytes remain) and, for each block, calls LoadData(data + 8, size) on EVERY cached
 *          codec whose GetInfo1 id equals the type; unlike DecodeFrame the search does not stop at the
 *          first one.
 */
int __cdecl animframe_LoadFrame_50920C(void *data, int dataSize);

/**
 * @brief Decodes one animation frame -- parses the block stream and dispatches each block to the
 *        matching FLOBDEC codec.
 * @param dstBitmap Destination bitmap.
 * @param dstX Destination X.
 * @param dstY Destination Y.
 * @param dstParam Passed to the codecs unchanged.
 * @param palette 256-entry palette, modified by npal blocks and fades.
 * @param outFlags1 In/out: bit 0 frame changed.
 * @param outFlags2 In/out: bit 0 palette changed, bit 1 clear palette.
 * @param flags Decode flags (bits 4, 5 and 15 are used).
 * @param param1 Passed to the codecs unchanged.
 * @param param2 Passed to the codecs unchanged.
 * @param blockData Block stream.
 * @param blockSize Stream size in bytes.
 * @return Bit 1 if a codec reported an error, 0x8000 for a bad block header.
 */
short __cdecl animframe_DecodeFrame_50931D(int dstBitmap, int dstX, int dstY,
                                           int dstParam, char *palette,
                                           int *outFlags1, int *outFlags2,
                                           short flags, int param1, int param2,
                                           unsigned char *blockData, int blockSize);

/**
 * @brief Accumulates sequential @c load preload blocks into the preload buffer.
 * @param blockData Load block as received from the frame.
 * @param blockSize Block size including the 10-byte header.
 * @details A block is a 10-byte header (signed short loadType, signed short sequence, 6 reserved bytes)
 *          followed by data. Sequence 0 starts over: the fill offset becomes 0, the read cursor 8, the
 *          last sequence -1 and the load type is stored (it is never read). A block whose sequence is
 *          last + 1 is appended (blockSize - 10 bytes) only if blockSize + fill offset < the preload
 *          buffer size; the last sequence is set in either case. Any other block is ignored.
 *
 * Original: Frame.c
 */
void __cdecl animframe_PreloadData_509A27(struct animframe_load_block *blockData, int blockSize);

/**
 * @brief Reads from the preload buffer through the read cursor.
 * @param size Bytes to read (>= 0) or -|bytes| to look ahead.
 * @return Pointer into the preload buffer, or 0.
 * @details size >= 0: if size bytes are not available beyond the cursor, the cursor is reset to 8 and 0
 *          is returned; otherwise the cursor advances by size and the pointer to the bytes just passed
 *          is returned. size < 0: a pointer |size| bytes AHEAD of the cursor, without moving it, or 0
 *          when those bytes are not available (animplay uses -8 as an availability test).
 */
char *__cdecl animframe_ReadPreload_509AE2(int size);

/**
 * @brief Presents a decoded frame through the VIDEO.display service.
 * @param bitmap Source bitmap.
 * @param clipRect Clip rectangle.
 * @param dstX Destination X.
 * @param dstY Destination Y.
 * @param palette ARGB palette.
 * @param frameFlags Bit 0: frame updated -> blit.
 * @param paletteFlags Bit 0: palette changed -> commit, bit 1: clear palette.
 * @param controlFlags Bit 13: skip palette ops, bit 14: skip blit.
 * @details Does nothing without the service. Up to three steps: (1) paletteFlags bit 1, controlFlags
 *          bit 13 clear and (no bitmap or the dword at +32 of the structure returned by GetInfo is 0):
 *          service slot 6 with (0, 0, 256); (2) frameFlags bit 0 and controlFlags bit 14 clear: Blit;
 *          (3) paletteFlags bit 0 and controlFlags bit 13 clear: SetPalette.
 */
void __cdecl animframe_Present_509B4D(int bitmap, struct rect_xywh *clipRect,
                                      int dstX, int dstY, int palette,
                                      char frameFlags, char paletteFlags,
                                      short controlFlags);

/**
 * @brief Returns a description string of the animframe module.
 * @param infoType 0 = name, 1 = interface title, 2 = interface description.
 * @return The string, or an empty string for any other value.
 */
char *__cdecl animframe_DebugGetInfo_509C06(int infoType);

/**
 * @brief Stores the animframe DEBUG flag word (DecodeFrame only reads it).
 * @param flags New flag word.
 * @return The value passed in.
 */
int __cdecl animframe_DebugSetFlags_509C42(int flags);

/**
 * @brief Returns the current animframe DEBUG flag word.
 * @return The flag word.
 */
int __cdecl animframe_DebugGetFlags_509C4F(void);

#ifdef __cplusplus
}
#endif
