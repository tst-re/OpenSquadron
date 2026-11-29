#pragma once

/**
 * @file readflic.h
 * @brief READFLIC -- the Autodesk FLIC (.FLI / .FLC) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readflic lifecycle module plus the
 * @c READANIM=insane_flic service-type entry
 * (@ref readflic_ReadanimVtable_637228). That second registration is the chain
 * hook: READAUTO's @c GetObjectsOfTypeCount("READANIM") enumerates every
 * @c READANIM object and resolves each one's vtable through
 * @c GetService("READANIM.chainto", ...), so once READFLIC has published
 * @c READANIM=insane_flic, READAUTO can probe its @c CanRead, call its @c Open
 * and forward frame ops to it.
 *
 * READFLIC decodes 8-bit Autodesk Animator FLIC animations: the classic
 * .FLI form (type 0xAF11, fixed 320x200) and the newer .FLC form
 * (type 0xAF12). The 128-byte FLIC header is parsed at @ref readflic_Open_53A82F
 * and each frame is a FRAME_TYPE (0xF1FA) record of sub-chunks decoded by
 * @ref readflic_GetFrame_53ABAA. FLIC is a delta format: each frame's chunks
 * mutate the persistent frame pixels + palette, so the decoder keeps a
 * 256-entry @c hal_color_rgba palette in the handle and writes pixel deltas
 * directly into the destination bitmap (which the caller keeps between
 * frames). The chunk decoders are:
 *   - type 4  COLOR_256  @ref readflic_DecodeFLI256Color_53AE77 (8-bit RGB)
 *   - type 11 COLOR_64   @ref readflic_DecodeFLIColor_53AFA4 (6-bit RGB, shifted left 2)
 *   - type 7  SS2        @ref readflic_DecodeFLISS2_53B0EA (word-oriented line delta)
 *   - type 12 LC         @ref readflic_DecodeFLILC_53B4B4 (byte-oriented line delta)
 *   - type 13 BLACK      @ref readflic_DecodeFLIBlack_53B75C (clear)
 *   - type 15 BRUN       @ref readflic_DecodeFLIBRUN_53B794 (byte-run RLE)
 *   - type 16 COPY       @ref readflic_DecodeFLICopy_53B9C6 (uncompressed)
 *
 * The published vtable is the shared 7-slot @c insane_readanim_vtable.
 *
 * Namespace prefix: readflic_
 * Original source file: Readflic.c (F:\\btm\\INSANE\\source\\image\\Readflic.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t, uint16_t, int16_t, uint32_t */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap */
#include "insane/services.h"  /* struct insane_readanim_vtable, struct hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 128-byte on-disk Autodesk FLIC file header (little-endian).
 *
 * Read in one block at @ref readflic_Open_53A82F. The type word is signed:
 * every compare loads it with @c movsx against 0xFFFFAF11 / 0xFFFFAF12.
 *
 * Original: flic_header (Readflic.c).
 */
#pragma pack(push, 1)
struct flic_header {
    uint32_t size;          /**< +0x00 Total file size in bytes. */
    int16_t  type;          /**< +0x04 0xAF11 = FLI, 0xAF12 = FLC (sign-extended). */
    int16_t  frames;        /**< +0x06 Number of frames (excluding the ring frame). */
    int16_t  width;         /**< +0x08 Frame width. */
    int16_t  height;        /**< +0x0A Frame height. */
    uint16_t depth;         /**< +0x0C Bits per pixel (8). */
    uint16_t flags;         /**< +0x0E Header flags. */
    uint32_t speed;         /**< +0x10 Frame delay (ms for FLC; FLI stores a 16-bit jiffy count). */
    uint16_t reserved1;     /**< +0x14 */
    uint32_t created;       /**< +0x16 Creation timestamp. */
    uint32_t creator;       /**< +0x1A Creator serial number. */
    uint32_t updated;       /**< +0x1E Last-update timestamp. */
    uint32_t updater;       /**< +0x22 Updater serial number. */
    uint16_t aspect_dx;     /**< +0x26 X aspect ratio. */
    uint16_t aspect_dy;     /**< +0x28 Y aspect ratio. */
    uint16_t ext_flags;     /**< +0x2A EGI extension flags. */
    uint16_t keyframes;     /**< +0x2C EGI keyframe count. */
    uint16_t totalframes;   /**< +0x2E EGI total frames. */
    uint32_t req_memory;    /**< +0x30 EGI required memory. */
    uint16_t max_regions;   /**< +0x34 EGI max regions. */
    uint16_t transp_num;    /**< +0x36 EGI transparency levels. */
    uint8_t  reserved2[24]; /**< +0x38 */
    uint32_t oframe1;       /**< +0x50 Offset of the first frame. */
    uint32_t oframe2;       /**< +0x54 Offset of the second frame (FLC ring). */
    uint8_t  reserved3[40]; /**< +0x58 */
};

/**
 * @brief 16-byte FLIC frame record header.
 *
 * Original: flic_frame_header (Readflic.c).
 */
struct flic_frame_header {
    uint32_t size;          /**< +0x00 Frame record size in bytes, header included. */
    int16_t  type;          /**< +0x04 Frame magic, 0xF1FA (sign-extended compare). */
    int16_t  chunks;        /**< +0x06 Sub-chunk count. */
    uint8_t  reserved[8];   /**< +0x08 */
};

/**
 * @brief 6-byte FLIC sub-chunk header.
 *
 * Original: flic_chunk_header (Readflic.c).
 */
struct flic_chunk_header {
    uint32_t size;          /**< +0x00 Chunk size in bytes, header included. */
    int16_t  type;          /**< +0x04 Chunk type (sign-extended switch). */
};

/**
 * @brief 1186-byte (0x4A2) FLIC reader handle returned by @ref readflic_Open_53A82F.
 *
 * Embeds the FLIC header, the current frame and chunk headers, the open
 * FILE.io stream, the frame index and the persistent 256-entry palette that
 * the COLOR chunks update across frames. Packed: the file handle sits at the
 * unaligned offset 0x9A.
 *
 * Original: readflic_handle (Readflic.c).
 */
struct readflic_handle {
    int                      unknown_00;   /**< +0x000 Never accessed by the reader. */
    struct flic_header       header;       /**< +0x004 FLIC file header. */
    struct flic_frame_header frame;        /**< +0x084 Current frame header. */
    struct flic_chunk_header chunk;        /**< +0x094 Current chunk header. */
    void                    *fileHandle;   /**< +0x09A Open FILE.io stream. */
    int                      frameIndex;   /**< +0x09E Number of frames already decoded. */
    /** +0x0A2 Persistent palette, hal_color_rgba[256]: r,g,b,a bytes
        (dword r | g<<8 | b<<16 | a<<24). Declared as dwords because the
        complete hal_color_rgba type is not visible to this library. */
    uint32_t                 palette[256];
};

#pragma pack(pop)

_Static_assert(sizeof(struct flic_header) == 128, "flic_header must be 128 bytes");
_Static_assert(offsetof(struct flic_header, type) == 0x04, "flic_header.type offset");
_Static_assert(offsetof(struct flic_header, frames) == 0x06, "flic_header.frames offset");
_Static_assert(offsetof(struct flic_header, width) == 0x08, "flic_header.width offset");
_Static_assert(offsetof(struct flic_header, height) == 0x0A, "flic_header.height offset");
_Static_assert(offsetof(struct flic_header, speed) == 0x10, "flic_header.speed offset");
_Static_assert(offsetof(struct flic_header, oframe1) == 0x50, "flic_header.oframe1 offset");
_Static_assert(sizeof(struct flic_frame_header) == 16, "flic_frame_header must be 16 bytes");
_Static_assert(offsetof(struct flic_frame_header, type) == 0x04, "flic_frame_header.type offset");
_Static_assert(offsetof(struct flic_frame_header, chunks) == 0x06, "flic_frame_header.chunks offset");
_Static_assert(sizeof(struct flic_chunk_header) == 6, "flic_chunk_header must be 6 bytes");
_Static_assert(offsetof(struct flic_chunk_header, type) == 0x04, "flic_chunk_header.type offset");
_Static_assert(sizeof(struct readflic_handle) == 1186, "readflic_handle must be 1186 bytes");
_Static_assert(offsetof(struct readflic_handle, header) == 0x04, "readflic_handle.header offset");
_Static_assert(offsetof(struct readflic_handle, frame) == 0x84, "readflic_handle.frame offset");
_Static_assert(offsetof(struct readflic_handle, chunk) == 0x94, "readflic_handle.chunk offset");
_Static_assert(offsetof(struct readflic_handle, fileHandle) == 0x9A, "readflic_handle.fileHandle offset");
_Static_assert(offsetof(struct readflic_handle, frameIndex) == 0x9E, "readflic_handle.frameIndex offset");
_Static_assert(offsetof(struct readflic_handle, palette) == 0xA2, "readflic_handle.palette offset");

/* ------------------------------------------------------------------ */
/*  Module vtables + resolved service pointers (defined in readflic.c). */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_readflic.
 *
 * Original: readflic_ModuleVtable (Readflic.c @ 0x637218).
 */
extern struct lec_module_vtable readflic_ModuleVtable_637218;

/**
 * @brief 7-slot READANIM vtable registered under @c READANIM=insane_flic.
 *
 * Original: readflic_ReadanimVtable (Readflic.c @ 0x637228).
 */
extern struct insane_readanim_vtable readflic_ReadanimVtable_637228;

/* Workspace-memory + file services resolved at Startup. */
extern struct memory_buffers_vtable *readflic_MemoryService_6C5400;
extern struct stdfile_file_vtable   *readflic_FileService_6C5404;
extern struct lec_share             *readflic_Share_6C5408;
extern void                         *readflic_Config_6C540C;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the LECMODULE lifecycle and READANIM=insane_flic vtables.
 * @param share LecShare API singleton.
 * @param param Module config pointer, kept for later GetService lookups.
 * @return Always 0.
 */
int __cdecl readflic_Init_53A570(struct lec_share *share, void *param);

/**
 * @brief Unregisters READANIM=insane_flic and LECMODULE=insane_readflic.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readflic_Shutdown_53A5B1(void);

/**
 * @brief Acquires the FILE.io and MEMORY.workspace services.
 * @return 0 on success, -1 if either service is missing (logged).
 */
int __cdecl readflic_Startup_53A5D7(void);

/**
 * @brief Releases the MEMORY.workspace and FILE.io services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readflic_Cleanup_53A654(void);

/**
 * @brief READANIM slot 0: returns a descriptive string.
 * @param query 0 name ("Autodesk Flic (8-bit)"), 1 short description, 2 long description, 100 ".FLC",
 *       101 ".FLI".
 * @return Static string; the empty string for any other query.
 */
char *__cdecl readflic_GetInfo_53A67D(int query);

/**
 * @brief READANIM slot 6: tests whether a file is a FLIC.
 * @param filename Path to test.
 * @param pass 0 = extension only, nonzero = extension or header magic.
 * @return 1 if accepted, 0 otherwise.
 * @details Every pass accepts a case-insensitive @c .flc / @c .fli extension. When @p pass is nonzero
 *          the 128-byte header is also read and the sign-extended type word must be 0xAF11 (FLI) or
 *          0xAF12 (FLC).
 */
int __cdecl readflic_CanRead_53A749(char *filename, int pass);

/**
 * @brief READANIM slot 1: opens a FLIC file (log name fle_flic_Open).
 * @param outHandle Receives the handle on success.
 * @param filename Path to the FLIC file.
 * @return 0, -101 cannot allocate, -102 not a FLIC, -103 cannot open (all logged).
 * @details Allocates the 1186-byte handle, reads the 128-byte header and sets the frame index to 0.
 *          FLC: seeks to @c oframe1. FLI: forces 320x200 and stays at offset 128. The handle palette is
 *          not cleared.
 *
 * Original: Readflic.c
 */
int __cdecl readflic_Open_53A82F(struct readflic_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: closes the file, frees the handle and NULLs @p *handlePtr; does nothing when
 *        @p *handlePtr is NULL.
 * @param handlePtr Address of the handle pointer.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_Close_53AADF(struct readflic_handle **handlePtr);

/**
 * @brief READANIM slot 3: reports frame size, timing, format and count.
 * @param handle Open FLIC handle.
 * @param outWidth Receives header.width (sign-extended), may be NULL.
 * @param outHeight Receives header.height (sign-extended), may be NULL.
 * @param outDuration Receives header.speed * 1000, may be NULL.
 * @param outFormat Receives 0 (8-bit palettized), may be NULL.
 * @param outFrameCount Receives header.frames (sign-extended), may be NULL.
 * @return 0, or -105 for a NULL handle.
 */
int __cdecl readflic_GetFrameInfo_53AB3A(struct readflic_handle *handle, int *outWidth, int *outHeight,
                                         int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes the next FLIC frame (log name fle_flic_read_frame).
 * @param handle Open FLIC handle.
 * @param bitmap Destination 8-bit bitmap, may be NULL.
 * @param palette Receives 256 palette entries, may be NULL.
 * @return 0, -1 past the last frame, -106 bad frame type.
 * @details Returns -1 once the frame index reaches header.frames. Frame 0 first fills @p bitmap with 0.
 *          Reads the 16-byte frame header; any type other than 0xF1FA is logged and returns -106.
 *          Palette chunks are always applied, pixel chunks only with a bitmap, every other chunk type
 *          is skipped by its size. The handle palette is copied to @p palette (if non-NULL) after every
 *          frame.
 */
int __cdecl readflic_GetFrame_53ABAA(struct readflic_handle *handle, struct insane_bitmap *bitmap,
                                     struct hal_color_rgba *palette);

/**
 * @brief Decodes a COLOR_256 chunk (type 4) into @p palette.
 * @param handle FLIC handle positioned at the chunk data.
 * @param palette Destination palette (the handle palette), 256 entries.
 * @details Packet count word (sign-extended); each packet is a skip byte (added to the colour index), a
 *          count byte (0 = 256) and count RGB triplets stored as {r,g,b,0xFF}.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_DecodeFLI256Color_53AE77(struct readflic_handle *handle, struct hal_color_rgba *palette);

/**
 * @brief Decodes a COLOR_64 chunk (type 11) into @p palette.
 * @param handle FLIC handle positioned at the chunk data.
 * @param palette Destination palette (the handle palette), 256 entries.
 * @details Same packet layout as COLOR_256; each 6-bit component is stored as (v << 2) & 0xFF.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_DecodeFLIColor_53AFA4(struct readflic_handle *handle, struct hal_color_rgba *palette);

/**
 * @brief Decodes an SS2 / DELTA_FLC chunk (type 7): word-oriented line delta.
 * @param handle FLIC handle positioned at the chunk data.
 * @param bitmap Destination 8-bit bitmap.
 * @details Line count word (sign-extended). Per line, opcode words are read until one with top bits 00
 *          (packet count): 11 skips -opWord lines, 10 stores a last pixel, 01 is logged as illegal and
 *          ends the chunk. Packet: skip byte, signed count byte; count >= 0 copies count pixel pairs,
 *          count < 0 repeats one pixel pair -count times. Lines at or beyond bitmap->height are skipped
 *          in the stream, columns beyond bitmap->width are dropped.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_DecodeFLISS2_53B0EA(struct readflic_handle *handle, struct insane_bitmap *bitmap);

/**
 * @brief Decodes an LC / DELTA_FLI chunk (type 12): byte-oriented line delta.
 * @param handle FLIC handle positioned at the chunk data.
 * @param bitmap Destination 8-bit bitmap.
 * @details First line and line count words (both sign-extended). Per line: packet count byte; packet =
 *          skip byte, signed count byte; count >= 0 copies count literal bytes, count < 0 repeats one
 *          byte -count times. Clipped to the bitmap with unsigned compares.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_DecodeFLILC_53B4B4(struct readflic_handle *handle, struct insane_bitmap *bitmap);

/**
 * @brief Decodes a BLACK chunk (type 13): skips its data and fills the whole bitmap with 0.
 * @param handle FLIC handle positioned at the chunk data.
 * @param bitmap Destination bitmap.
 * @return Return value of @ref bitmap_Fill_52EDE0 (no meaning).
 *
 * Original: Readflic.c
 */
char *__cdecl readflic_DecodeFLIBlack_53B75C(struct readflic_handle *handle, struct insane_bitmap *bitmap);

/**
 * @brief Decodes a BRUN chunk (type 15): byte-run compressed full frame.
 * @param handle FLIC handle positioned at the chunk data.
 * @param bitmap Destination 8-bit bitmap.
 * @details For each of header.height lines the packet-count byte is skipped and packets are read until
 *          the column reaches header.width: signed count >= 0 repeats the next byte count times, count
 *          < 0 copies -count literal bytes. Clipped to the bitmap.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_DecodeFLIBRUN_53B794(struct readflic_handle *handle, struct insane_bitmap *bitmap);

/**
 * @brief Decodes a COPY chunk (type 16): header.height raw lines of header.width bytes, clipped to the
 *        bitmap.
 * @param handle FLIC handle positioned at the chunk data.
 * @param bitmap Destination 8-bit bitmap.
 *
 * Original: Readflic.c
 */
void __cdecl readflic_DecodeFLICopy_53B9C6(struct readflic_handle *handle, struct insane_bitmap *bitmap);

/**
 * @brief READANIM slot 5: opens a FLIC, decodes frame 0 and closes it.
 * @param bitmap Destination bitmap, may be NULL.
 * @param palette Receives 256 palette entries, may be NULL.
 * @param filename Path to the FLIC file.
 * @return Error from Open, else the GetFrame result.
 */
int __cdecl readflic_OpenAndGetFrame_53BAAF(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                            char *filename);

#ifdef __cplusplus
}
#endif
