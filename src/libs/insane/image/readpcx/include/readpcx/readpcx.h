#pragma once

/**
 * @file readpcx.h
 * @brief READPCX -- the ZSoft PCX (.PCX) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readpcx lifecycle module plus the
 * @c READANIM=insane_pcx service-type entry (@ref readpcx_ReadanimVtable_636F00).
 * That second registration is the chain hook: READAUTO's
 * @c GetObjectsOfTypeCount("READANIM") enumerates every @c READANIM object and
 * resolves each one's vtable through @c GetService("READANIM.chainto", ...),
 * so once READPCX has published @c READANIM=insane_pcx, READAUTO can probe its
 * @c CanRead, call its @c Open and forward frame ops to it.
 *
 * READPCX decodes 8-bit (256-colour) ZSoft PCX images: the 128-byte header
 * (only the manufacturer byte and xMax / yMax are used), the run-length-encoded
 * pixel data and the trailing 769-byte VGA palette (a 0x0C marker byte plus 256
 * RGB triplets). The RLE decode is the simple PCX scheme: a byte whose top two
 * bits are set encodes a run of @c (byte & 0x3F) copies of the next byte,
 * otherwise the byte is a literal pixel. Multi-frame animations are stored as
 * numerically-sequenced still files discovered through the shared
 * @ref img_CountSequencedFiles_53CEC0 / @ref img_NextSequencedName_53CF6F
 * helpers.
 *
 * Namespace prefix: readpcx_
 * Original source file: Readpcx.c (F:\\btm\\INSANE\\source\\image\\Readpcx.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t, int16_t */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct hal_color_rgba */
#include "insane/services.h"  /* struct insane_readanim_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief The 128-byte on-disk ZSoft PCX file header.
 *
 * Read in one block by @ref readpcx_Open_539FFB. @c manufacturer is the magic
 * byte (0x0A). The reader uses only @c manufacturer, @c xMax and @c yMax
 * (sign-extended, width = xMax + 1, height = yMax + 1); xMin, yMin,
 * bytesPerLine, nPlanes, bitsPerPixel and encoding are never read.
 *
 * Original: pcx_header (Readpcx.c, 128 bytes).
 */
#pragma pack(push, 1)
struct readpcx_header {
    uint8_t  manufacturer;   /**< +0x00 Magic byte, 0x0A. */
    uint8_t  version;        /**< +0x01 PCX version code. */
    uint8_t  encoding;       /**< +0x02 1 = RLE encoding. */
    uint8_t  bitsPerPixel;   /**< +0x03 Bits per pixel per plane. */
    int16_t  xMin;           /**< +0x04 Image left bound (inclusive). */
    int16_t  yMin;           /**< +0x06 Image top bound (inclusive). */
    int16_t  xMax;           /**< +0x08 Image right bound (inclusive). */
    int16_t  yMax;           /**< +0x0A Image bottom bound (inclusive). */
    int16_t  hDpi;           /**< +0x0C Horizontal resolution (DPI). */
    int16_t  vDpi;           /**< +0x0E Vertical resolution (DPI). */
    uint8_t  colormap[48];   /**< +0x10 16-entry EGA palette. */
    uint8_t  reserved;       /**< +0x40 Reserved. */
    uint8_t  nPlanes;        /**< +0x41 Number of colour planes. */
    int16_t  bytesPerLine;   /**< +0x42 Bytes per scanline per plane. */
    int16_t  paletteInfo;    /**< +0x44 1 = colour/BW, 2 = greyscale. */
    int16_t  hScreenSize;    /**< +0x46 Horizontal screen size. */
    int16_t  vScreenSize;    /**< +0x48 Vertical screen size. */
    uint8_t  padding[54];    /**< +0x4A Filler to 128 bytes. */
};
#pragma pack(pop)
_Static_assert(sizeof(struct readpcx_header) == 128, "readpcx_header must be 128 bytes");
_Static_assert(offsetof(struct readpcx_header, manufacturer) == 0x00, "readpcx_header.manufacturer @ 0x00");
_Static_assert(offsetof(struct readpcx_header, xMax) == 0x08, "readpcx_header.xMax @ 0x08");
_Static_assert(offsetof(struct readpcx_header, yMax) == 0x0A, "readpcx_header.yMax @ 0x0A");

/**
 * @brief 540-byte PCX reader handle returned by @ref readpcx_Open_539FFB.
 *
 * Starts with the 128-byte on-disk header (read in one block), followed by the
 * open FILE.io stream, the frame-walk index, the sequenced-file count and two
 * 200-byte filename buffers (the current member and the next sequenced name).
 *
 * Original: readpcx_handle (Readpcx.c, 540 bytes, allocated at line 233).
 */
struct readpcx_handle {
    struct readpcx_header header;   /**< +0x000 On-disk PCX header. */
    void   *fileHandle;             /**< +0x080 Open FILE.io stream. */
    int     frameIndex;             /**< +0x084 Next frame to decode. */
    int     totalFrames;            /**< +0x088 Sequenced-file count. */
    char    filename[200];          /**< +0x08C Current sequence-member path. */
    char    nextFilename[200];      /**< +0x154 Next sequenced name scratch buffer. */
};
_Static_assert(sizeof(struct readpcx_handle) == 540, "readpcx_handle must be 540 bytes");
_Static_assert(offsetof(struct readpcx_handle, fileHandle) == 0x80, "readpcx_handle.fileHandle @ 0x80");
_Static_assert(offsetof(struct readpcx_handle, frameIndex) == 0x84, "readpcx_handle.frameIndex @ 0x84");
_Static_assert(offsetof(struct readpcx_handle, totalFrames) == 0x88, "readpcx_handle.totalFrames @ 0x88");
_Static_assert(offsetof(struct readpcx_handle, filename) == 0x8C, "readpcx_handle.filename @ 0x8C");
_Static_assert(offsetof(struct readpcx_handle, nextFilename) == 0x154, "readpcx_handle.nextFilename @ 0x154");

/* ------------------------------------------------------------------ */
/*  Module vtables + service slots (defined in readpcx.c).             */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_readpcx.
 *
 * Original: readpcx_ModuleVtable (Readpcx.c @ 0x636EF0).
 */
extern struct lec_module_vtable readpcx_ModuleVtable_636EF0;

/**
 * @brief 7-slot READANIM sub-reader vtable registered under
 *        @c READANIM=insane_pcx.
 *
 * Original: readpcx_ReadanimVtable (Readpcx.c @ 0x636F00).
 */
extern struct insane_readanim_vtable readpcx_ReadanimVtable_636F00;

/* Workspace-memory + file services resolved at Startup. */
extern struct memory_buffers_vtable *readpcx_MemoryService_6C53EC;
extern struct stdfile_file_vtable   *readpcx_FileService_6C53F0;
extern struct lec_share             *readpcx_Share_6C53F4;
extern void                         *readpcx_Config_6C53F8;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the LECMODULE lifecycle and the READANIM=insane_pcx sub-reader service vtables.
 * @param share LecShare API singleton.
 * @param param Module config, forwarded to GetService by Startup.
 * @return Always 0.
 */
int __cdecl readpcx_Init_539D80(struct lec_share *share, void *param);

/**
 * @brief Unregisters the READANIM and LECMODULE services.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readpcx_Shutdown_539DC1(void);

/**
 * @brief Acquires the MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 (after logging the missing service) otherwise.
 */
int __cdecl readpcx_Startup_539DE7(void);

/**
 * @brief Releases the MEMORY and FILE services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readpcx_Cleanup_539E64(void);

/**
 * @brief READANIM slot 0: returns a module info string.
 * @param query 0 name ("PCX (8-Bit)"), 1 short description, 2 long description, 100 the extension
 *       (".PCX").
 * @return The info string, or the module's empty string for any other query.
 */
char *__cdecl readpcx_GetInfo_539E8D(int query);

/**
 * @brief READANIM slot 6: decides whether this reader handles a file.
 * @param filename Path of the candidate file.
 * @param pass 0 = extension only, non-zero = extension or manufacturer byte.
 * @return 1 if the file is taken as PCX, 0 otherwise.
 * @details Any pass accepts a case-insensitive ".pcx" suffix (name longer than 4). On a non-zero pass
 *          the 128-byte header is read and the file is claimed when its first byte is 0x0A, so any file
 *          starting with 0x0A is accepted (no version or encoding check).
 */
int __cdecl readpcx_CanRead_539F4D(char *filename, int pass);

/**
 * @brief READANIM slot 1: opens a PCX image.
 * @param outHandle Receives the new handle on success.
 * @param filename Path of the PCX file.
 * @return 0 ok, -1 allocation failed (logged), -102 bad manufacturer byte (logged), -103 file not
 *         opened.
 * @details Allocates the 540-byte handle, opens the file "rb", reads the 128-byte header, requires
 *          manufacturer == 0x0A, counts the numerically sequenced sibling files and remembers the file
 *          name.
 *
 * Original: Readpcx.c
 */
int __cdecl readpcx_Open_539FFB(struct readpcx_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: closes the file, frees the handle and NULLs the caller's pointer.
 * @param handlePtr Address of the handle pointer; NULL or *NULL is ignored.
 *
 * Original: Readpcx.c
 */
void __cdecl readpcx_Close_53A156(struct readpcx_handle **handlePtr);

/**
 * @brief READANIM slot 3: reports frame size, duration, bitmap format and frame count.
 * @param handle Open handle.
 * @param outWidth Receives (int16)xMax + 1, may be NULL.
 * @param outHeight Receives (int16)yMax + 1, may be NULL.
 * @param outDuration Receives 100000, may be NULL.
 * @param outFormat Receives 0 (8-bit indexed), may be NULL.
 * @param outFrameCount Receives the sequenced-file count, may be NULL.
 * @return 0, or -105 for a NULL handle.
 */
int __cdecl readpcx_GetFrameInfo_53A1C2(struct readpcx_handle *handle, int *outWidth, int *outHeight,
                                        int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes an 8-bit PCX frame and its trailing palette.
 * @param handle Open handle (frameIndex is advanced).
 * @param bitmap Destination 8-bit bitmap; must not be NULL.
 * @param palette 256-entry RGBA palette, may be NULL.
 * @return 0 ok, -101 work buffer not allocated (logged), or the OpenAndGetFrame result for later
 *         frames.
 *
 * Original: Readpcx.c
 */
int __cdecl readpcx_GetFrame_53A23B(struct readpcx_handle *handle, struct insane_bitmap *bitmap,
                                    struct hal_color_rgba *palette);

/**
 * @brief READANIM slot 5: Open + GetFrame + Close for one file.
 * @param bitmap Destination bitmap; must not be NULL (see GetFrame).
 * @param palette 256-entry RGBA palette, may be NULL.
 * @param filename Path of the PCX file.
 * @return The Open error, else the GetFrame result.
 *
 * Original: Readpcx.c
 */
int __cdecl readpcx_OpenAndGetFrame_53A51C(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename);

#ifdef __cplusplus
}
#endif
