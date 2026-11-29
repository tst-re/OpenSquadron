#pragma once

/**
 * @file writetga.h
 * @brief WRITETGA -- the Truevision Targa (.TGA) WRITEANIM writer.
 *
 * @c Init registers the @c LECMODULE=insane_writetga lifecycle module and the
 * @c WRITEANIM=insane_tga service (@ref writetga_WriteanimVtable_635CE8).
 * WRITEAUTO enumerates the published @c WRITEANIM writers, probes each
 * one's @c CanWrite and forwards @c Open / @c WriteFrame to the first writer
 * that accepts a filename.
 *
 * File layout written for one frame (uncompressed, no image ID):
 * - 18-byte @ref tga_header (idLength 0, colour-map fields only when a
 *   palette is passed, imageDescriptor 0 = bottom-left origin, no alpha bits);
 * - a 1024-byte colour map (256 entries, bytes B, G, R, A per entry), always
 *   written;
 * - the pixels converted by bitmap_Blit_533267 into a work bitmap of format
 *   0 (8-bit), 4 (24-bit RGB) or 6 (32-bit ARGB), rows bottom-up.
 *
 * Multi-frame output is written as numerically sequenced files
 * (@c NAMExxx.EXT) through @ref img_NextSequencedName_53CF6F.
 *
 * Namespace prefix: writetga_
 * Original source file: Writtga.c (F:\\btm\\INSANE\\source\\image\\Writtga.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct insane_bitmap_vtable */
#include "insane/services.h"  /* struct insane_writeanim_vtable, hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

#ifndef TGA_HEADER_DEFINED
#define TGA_HEADER_DEFINED
/**
 * @brief On-disk Truevision Targa file header (18 bytes, packed).
 *
 * Shared layout of readtga and writetga (the first 18 bytes of their
 * handles). All multi-byte fields are little-endian.
 *
 * Original: tga_header (18 bytes).
 */
#pragma pack(push, 1)
struct tga_header {
    uint8_t  idLength;          /**< +0x00 Image ID field length. */
    uint8_t  colorMapType;      /**< +0x01 0 = no colour map, 1 = colour map present. */
    uint8_t  imageType;         /**< +0x02 1/2/3 raw, 9/10/11 RLE. */
    uint16_t colorMapOrigin;    /**< +0x03 First colour-map entry index. */
    uint16_t colorMapLength;    /**< +0x05 Colour-map entry count. */
    uint8_t  colorMapEntrySize; /**< +0x07 Bits per colour-map entry. */
    int16_t  xOrigin;           /**< +0x08 Image X origin. */
    int16_t  yOrigin;           /**< +0x0A Image Y origin. */
    uint16_t width;             /**< +0x0C Image width in pixels. */
    uint16_t height;            /**< +0x0E Image height in pixels. */
    uint8_t  bitsPerPixel;      /**< +0x10 Pixel depth. */
    uint8_t  imageDescriptor;   /**< +0x11 Bits 0-3 alpha bits, bits 4-5 origin. */
};
#pragma pack(pop)
_Static_assert(sizeof(struct tga_header) == 18, "tga_header must be 18 bytes");
_Static_assert(offsetof(struct tga_header, colorMapType)      == 0x01, "tga_header.colorMapType @ 0x01");
_Static_assert(offsetof(struct tga_header, imageType)         == 0x02, "tga_header.imageType @ 0x02");
_Static_assert(offsetof(struct tga_header, colorMapOrigin)    == 0x03, "tga_header.colorMapOrigin @ 0x03");
_Static_assert(offsetof(struct tga_header, colorMapLength)    == 0x05, "tga_header.colorMapLength @ 0x05");
_Static_assert(offsetof(struct tga_header, colorMapEntrySize) == 0x07, "tga_header.colorMapEntrySize @ 0x07");
_Static_assert(offsetof(struct tga_header, xOrigin)           == 0x08, "tga_header.xOrigin @ 0x08");
_Static_assert(offsetof(struct tga_header, yOrigin)           == 0x0A, "tga_header.yOrigin @ 0x0A");
_Static_assert(offsetof(struct tga_header, width)             == 0x0C, "tga_header.width @ 0x0C");
_Static_assert(offsetof(struct tga_header, height)            == 0x0E, "tga_header.height @ 0x0E");
_Static_assert(offsetof(struct tga_header, bitsPerPixel)      == 0x10, "tga_header.bitsPerPixel @ 0x10");
_Static_assert(offsetof(struct tga_header, imageDescriptor)   == 0x11, "tga_header.imageDescriptor @ 0x11");
#endif /* TGA_HEADER_DEFINED */

/**
 * @brief 430-byte Targa writer handle returned by @ref writetga_Open_5362CD.
 *
 * The header is written to the file as the first 18 bytes of the handle.
 *
 * Original: writetga_handle (430 bytes).
 */
#pragma pack(push, 1)
struct writetga_handle {
    struct tga_header header;   /**< +0x00 File header, zeroed by Open. */
    void    *fileHandle;        /**< +0x12 FILE.io stream opened "wb". */
    int      frameIndex;        /**< +0x16 Number of frames written so far. */
    int      unknown_1A;        /**< +0x1A Never accessed. */
    char     filename[200];     /**< +0x1E Path of the current sequence member. */
    char     nextFilename[200]; /**< +0xE6 Next sequenced name (scratch). */
};
#pragma pack(pop)
_Static_assert(sizeof(struct writetga_handle) == 430, "writetga_handle must be 430 bytes");
_Static_assert(offsetof(struct writetga_handle, header)       == 0x00, "writetga_handle.header @ 0x00");
_Static_assert(offsetof(struct writetga_handle, fileHandle)   == 0x12, "writetga_handle.fileHandle @ 0x12");
_Static_assert(offsetof(struct writetga_handle, frameIndex)   == 0x16, "writetga_handle.frameIndex @ 0x16");
_Static_assert(offsetof(struct writetga_handle, unknown_1A)   == 0x1A, "writetga_handle.unknown_1A @ 0x1A");
_Static_assert(offsetof(struct writetga_handle, filename)     == 0x1E, "writetga_handle.filename @ 0x1E");
_Static_assert(offsetof(struct writetga_handle, nextFilename) == 0xE6, "writetga_handle.nextFilename @ 0xE6");

/* ------------------------------------------------------------------ */
/*  Globals (defined in writetga.c)                                    */
/* ------------------------------------------------------------------ */

/** @brief Lifecycle vtable registered as @c LECMODULE=insane_writetga. Original: 0x635CD8. */
extern struct lec_module_vtable writetga_ModuleVtable_635CD8;
/** @brief WRITEANIM vtable registered as @c WRITEANIM=insane_tga. Original: 0x635CE8. */
extern struct insane_writeanim_vtable writetga_WriteanimVtable_635CE8;

/** @brief MEMORY.workspace service. Original: 0x6C529C. */
extern struct memory_buffers_vtable *writetga_MemoryService_6C529C;
/** @brief FILE.io service. Original: 0x6C52A0. */
extern struct stdfile_file_vtable   *writetga_FileService_6C52A0;
/** @brief BITMAP.workspace service. Original: 0x6C52A4. */
extern struct insane_bitmap_vtable  *writetga_BitmapService_6C52A4;
/** @brief LecShare interface cached by Init. Original: 0x6C52A8. */
extern struct lec_share             *writetga_Share_6C52A8;
/** @brief Module parameter cached by Init, passed to GetService. Original: 0x6C52AC. */
extern void                         *writetga_Config_6C52AC;

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers @c LECMODULE=insane_writetga and @c WRITEANIM=insane_tga.
 * @param share LecShare interface (cached).
 * @param param Module-table parameter (cached, passed to GetService).
 * @return Always 0.
 */
int __cdecl writetga_Init_536070(struct lec_share *share, void *param);

/**
 * @brief Unregisters @c WRITEANIM=insane_tga and @c LECMODULE=insane_writetga.
 * @return Result of the last UnregisterService call.
 */
int __cdecl writetga_Shutdown_5360B1(void);

/**
 * @brief Acquires the BITMAP.workspace, MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 (with a log message) when a service is missing.
 */
int __cdecl writetga_Startup_5360D7(void);

/**
 * @brief Releases the BITMAP, MEMORY and FILE services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl writetga_Cleanup_53618F(void);

/* ------------------------------------------------------------------ */
/*  WRITEANIM slots                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief WRITEANIM slot 0: returns a module info string.
 * @param query 0 "Targa", 1 short description, 2 long description, 100 ".TGA"; any other value returns
 *       an empty string.
 * @return Static string, never NULL.
 */
char *__cdecl writetga_GetInfo_5361CB(int query);

/**
 * @brief WRITEANIM slot 6: tests whether @p filename ends in ".tga" (case-insensitive, name longer than
 *        4 characters).
 * @param filename Path to test.
 * @return 1 if this module writes the file, 0 otherwise.
 */
int __cdecl writetga_CanWrite_53628B(char *filename);

/**
 * @brief WRITEANIM slot 1: creates a writer handle (img_writetga_Open).
 * @param outHandle Receives the new handle on success (unchanged on failure).
 * @param filename Output path; a numbered name (NAMExxx.EXT) enables sequenced frames.
 * @return 0 on success, -1 if the allocation fails, -104 if the file cannot be opened.
 *
 * Original: Writtga.c
 */
int __cdecl writetga_Open_5362CD(struct writetga_handle **outHandle, char *filename);

/**
 * @brief WRITEANIM slot 2: closes the file and frees the handle.
 * @param handlePtr Address of the handle; NULL or *NULL is a no-op; *handlePtr is set to NULL.
 *
 * Original: Writtga.c
 */
void __cdecl writetga_Close_5363C4(struct writetga_handle **handlePtr);

/**
 * @brief WRITEANIM slot 3 (role unknown): returns 0.
 * @param handle Writer handle (not used).
 * @return Always 0.
 */
int __cdecl writetga_sub_53642A(struct writetga_handle *handle);

/**
 * @brief WRITEANIM slot 4: writes one frame as an uncompressed TGA file.
 * @param handle Open writer handle.
 * @param bitmap Source bitmap; NULL returns -1.
 * @param palette 256-entry palette (dereferenced even when NULL).
 * @return 0 on success, -1 on failure, or the OpenWriteClose error for frames after the first.
 */
int __cdecl writetga_WriteFrame_53643A(struct writetga_handle *handle, struct insane_bitmap *bitmap,
                                       struct hal_color_rgba *palette);

/**
 * @brief WRITEANIM slot 5: Open + WriteFrame + Close for one file.
 * @param bitmap Source bitmap.
 * @param palette 256-entry palette.
 * @param filename Output path.
 * @return 0 on success, otherwise the Open or WriteFrame error.
 *
 * Original: Writtga.c
 */
int __cdecl writetga_OpenWriteClose_5367C4(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename);

/**
 * @brief WRITEANIM slot 7 (role unknown): not supported.
 * @return Always -1.
 * @details Reads no argument (the vtable caller passes a handle and five ints).
 */
int __cdecl writetga_sub_536812(void);

/**
 * @brief WRITEANIM slot 8 (role unknown): not supported.
 * @return Always -1.
 * @details Reads no argument (the vtable caller passes a handle and five ints).
 */
int __cdecl writetga_sub_53681A(void);

#ifdef __cplusplus
}
#endif
