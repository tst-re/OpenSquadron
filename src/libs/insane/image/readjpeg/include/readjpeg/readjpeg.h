#pragma once

/**
 * @file readjpeg.h
 * @brief READJPEG -- the JPEG (.JPG) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readjpeg lifecycle module plus the
 * @c READANIM=insane_jpeg service-type entry (@ref readjpeg_ReadanimVtable_6363C8).
 * That second registration is the chain hook: READAUTO's
 * @c GetObjectsOfTypeCount("READANIM") enumerates every @c READANIM object and
 * resolves each one's vtable through @c GetService("READANIM.chainto", ...),
 * so once READJPEG has published @c READANIM=insane_jpeg, READAUTO can probe its
 * @c CanRead, call its @c Open and forward frame ops to it.
 *
 * READJPEG decodes baseline JPEG images through the engine libjpeg glue
 * (@c ijg.lib over the IJG v6b @c libjpeg.lib): create the decompression
 * object, install the File-service source manager and the standard error
 * manager (a fatal libjpeg error prints, destroys and calls @c exit(1)), read
 * the header, start decompress, pull scanlines, finish, destroy. A
 * @c JCS_YCbCr image (converted to RGB by libjpeg) is copied row by row; any
 * other colour space goes through a 1 -> 3 byte expansion meant for
 * greyscale. The frame is copied top-down into the caller's bitmap with
 * @ref bitmap_BlitUp_52EA80 (a plain clipped blit that converts the pixel
 * format when the caller's differs from format 9). Multi-frame animations are
 * stored as numerically-sequenced still files discovered through the shared
 * @ref img_CountSequencedFiles_53CEC0 / @ref img_NextSequencedName_53CF6F
 * helpers.
 *
 * The published vtable is the shared 7-slot @ref insane_readanim_vtable.
 *
 * Namespace prefix: readjpeg_
 * Original source file: readjpeg.c (F:\btm\INSANE\source\image\readjpeg.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t */
#include <stdio.h>            /* FILE -- jpeglib.h declares FILE-based helpers */

#include "insane/services.h"  /* struct insane_readanim_vtable, hal_color_rgba (includes windows.h) */
#include <jpeglib.h>          /* struct jpeg_decompress_struct (int booleans, lib/jpeg/jconfig.h) */
#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct insane_bitmap_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/* libjpeg 6b with int booleans: the handle embeds the 464-byte object and
   GetFrameInfo / GetFrame read these fields at fixed offsets. */
_Static_assert(JPEG_LIB_VERSION == 62, "libjpeg must be version 6b (62)");
_Static_assert(sizeof(struct jpeg_decompress_struct) == 464, "jpeg_decompress_struct must be 464 bytes");
_Static_assert(offsetof(struct jpeg_decompress_struct, mem)               == 0x04, "cinfo.mem @ 0x04");
_Static_assert(offsetof(struct jpeg_decompress_struct, src)               == 0x18, "cinfo.src @ 0x18");
_Static_assert(offsetof(struct jpeg_decompress_struct, image_width)       == 0x1C, "cinfo.image_width @ 0x1C");
_Static_assert(offsetof(struct jpeg_decompress_struct, image_height)      == 0x20, "cinfo.image_height @ 0x20");
_Static_assert(offsetof(struct jpeg_decompress_struct, jpeg_color_space)  == 0x28, "cinfo.jpeg_color_space @ 0x28");
_Static_assert(offsetof(struct jpeg_decompress_struct, output_width)      == 0x70, "cinfo.output_width @ 0x70");
_Static_assert(offsetof(struct jpeg_decompress_struct, output_height)     == 0x74, "cinfo.output_height @ 0x74");
_Static_assert(offsetof(struct jpeg_decompress_struct, output_components) == 0x7C, "cinfo.output_components @ 0x7C");
_Static_assert(offsetof(struct jpeg_decompress_struct, output_scanline)   == 0x8C, "cinfo.output_scanline @ 0x8C");

/**
 * @brief 880-byte JPEG reader handle returned by @ref readjpeg_Open_536FED.
 *
 * Embeds the libjpeg decompression object at offset 0. @ref readjpeg_Open_536FED
 * creates it and reads the header, so @c cinfo.image_width / @c image_height
 * are valid for @ref readjpeg_GetFrameInfo_5371AB. The rest is the open
 * FILE.io stream, the frame-walk index, the sequenced frame count and two
 * 200-byte filename buffers.
 *
 * Original: readjpeg_handle (readjpeg.c).
 */
struct readjpeg_handle {
    struct jpeg_decompress_struct cinfo;        /**< +0x000 libjpeg decompressor object (464 bytes). */
    void *fileHandle;                           /**< +0x1D0 Open FILE.io stream. */
    int   frameIndex;                           /**< +0x1D4 Next frame to decode. */
    int   totalFrames;                          /**< +0x1D8 Sequenced-file count. */
    char  filename[200];                        /**< +0x1DC Current sequence-member path. */
    char  nextFilename[200];                    /**< +0x2A4 Next sequenced name scratch buffer. */
};
_Static_assert(sizeof(struct readjpeg_handle) == 880, "readjpeg_handle must be 880 bytes (alloc size)");
_Static_assert(offsetof(struct readjpeg_handle, fileHandle)   == 0x1D0, "fileHandle @ 0x1D0");
_Static_assert(offsetof(struct readjpeg_handle, frameIndex)   == 0x1D4, "frameIndex @ 0x1D4");
_Static_assert(offsetof(struct readjpeg_handle, totalFrames)  == 0x1D8, "totalFrames @ 0x1D8");
_Static_assert(offsetof(struct readjpeg_handle, filename)     == 0x1DC, "filename @ 0x1DC");
_Static_assert(offsetof(struct readjpeg_handle, nextFilename) == 0x2A4, "nextFilename @ 0x2A4");

/* ------------------------------------------------------------------ */
/*  Module vtables + service pointers (defined in readjpeg.c).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_readjpeg.
 *
 * Original: readjpeg_ModuleVtable (readjpeg.c @ 0x6363B8).
 */
extern struct lec_module_vtable readjpeg_ModuleVtable_6363B8;

/**
 * @brief 7-slot READANIM sub-reader vtable registered under
 *        @c READANIM=insane_jpeg.
 *
 * Original: readjpeg_ReadanimVtable (readjpeg.c @ 0x6363C8).
 */
extern struct insane_readanim_vtable readjpeg_ReadanimVtable_6363C8;

/* Workspace-memory + file + bitmap services resolved at Startup. */
extern struct memory_buffers_vtable *readjpeg_MemoryService_6C52C8;
extern struct stdfile_file_vtable   *readjpeg_FileService_6C5394;
extern struct insane_bitmap_vtable  *readjpeg_BitmapService_6C5398;
extern struct lec_share             *readjpeg_Share_6C539C;
extern void                         *readjpeg_Config_6C53A0;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Register the readjpeg module.
 * @param share LEC share interface.
 * @param param Module-table parameter (0), kept for GetService.
 * @return 0.
 * @details Registers @c LECMODULE=insane_readjpeg and @c READANIM=insane_jpeg.
 */
int __cdecl readjpeg_Init_536D90(struct lec_share *share, void *param);

/**
 * @brief Unregister @c READANIM=insane_jpeg and @c LECMODULE=insane_readjpeg.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readjpeg_Shutdown_536DD1(void);

/**
 * @brief Acquire @c MEMORY.workspace, @c FILE.io and @c BITMAP.work from the share.
 * @return 0 on success, -1 (with a message) when a service is missing.
 */
int __cdecl readjpeg_Startup_536DF7(void);

/**
 * @brief Release the MEMORY, FILE and BITMAP services acquired by Startup.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readjpeg_Cleanup_536EAF(void);

/**
 * @brief READANIM slot 0: return a module info string.
 * @param query Info query (readanim_info_query).
 * @return Static string; never NULL.
 * @details Query 0 = name ("Jpeg"), 1 = short description, 2 = long description, 100 = the extension
 *          ".JPG"; anything else returns an empty string.
 */
char *__cdecl readjpeg_GetInfo_536EEB(int query);

/**
 * @brief READANIM slot 6: test whether a filename ends in ".jpg" (case-insensitive).
 * @param filename Path to test.
 * @return 1 if readable by this module, 0 otherwise.
 * @details Extension test only (no magic check, no ".jpeg"); the slot's @c pass argument is not read.
 *          Accepts length > 3, so ".jpg" alone passes.
 */
int __cdecl readjpeg_CanRead_536FAB(char *filename);

/**
 * @brief READANIM slot 1: open a JPEG file and read its header.
 * @param outHandle Receives the new handle on success.
 * @param filename JPEG path.
 * @return 0 on success, -1 if the allocation fails (no message), -103 if the file cannot be opened.
 * @details Allocates an 880-byte @ref readjpeg_handle, opens the file "rb", records the MEMORY / FILE
 *          services for the libjpeg glue, binds @c cinfo.err to the shared readjpeg_ErrorMgr_6C52D0
 *          (196 bytes), creates the decompressor (version 62, struct size 464), attaches the
 *          File-service source manager, reads the header (require_image TRUE), sets frameIndex 0,
 *          counts the numbered sequence and copies the filename. No setjmp is done: a libjpeg error
 *          terminates the process through the error manager's @c error_exit.
 *
 * Original: readjpeg.c
 */
int __cdecl readjpeg_Open_536FED(struct readjpeg_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: close the file and free a reader handle.
 * @param handlePtr Address of the handle; NULL or *NULL is a no-op; *handlePtr is set to NULL.
 * @details Does not destroy the decompression object: if GetFrame never decoded frame 0, the object and
 *          its pools leak.
 *
 * Original: readjpeg.c
 */
void __cdecl readjpeg_Close_53713F(struct readjpeg_handle **handlePtr);

/**
 * @brief READANIM slot 3: report frame geometry.
 * @param handle Reader handle; NULL returns -105.
 * @param outWidth Optional out: image width.
 * @param outHeight Optional out: image height.
 * @param outDuration Optional out: 100000.
 * @param outFormat Optional out: 4.
 * @param outFrameCount Optional out: number of sequenced files.
 * @return 0, or -105 for a NULL handle.
 * @details Width / height from @c cinfo.image_width / @c image_height, duration 100000 us, frame count
 *          from the numbered sequence. Reports format 4 (@c BITMAP_FMT_RGB888) although GetFrame
 *          decodes into format 9 (@c BITMAP_FMT_BGR888, filled in libjpeg R,G,B byte order).
 */
int __cdecl readjpeg_GetFrameInfo_5371AB(struct readjpeg_handle *handle, int *outWidth, int *outHeight,
                                         int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decode a frame into the caller's bitmap (img_readjpeg_GetFrame).
 * @param handle Reader handle from Open.
 * @param bitmap Destination bitmap.
 * @param palette Unused (true-colour reader).
 * @return 0 on success, -101 if the work bitmap cannot be created, else the OpenAndGetFrame result.
 */
int __cdecl readjpeg_GetFrame_53721C(struct readjpeg_handle *handle,
                                     struct insane_bitmap *bitmap, hal_color_rgba *palette);

/**
 * @brief READANIM slot 5: Open + GetFrame + Close for a single file.
 * @param bitmap Destination bitmap.
 * @param palette Unused.
 * @param filename JPEG path.
 * @return 0 on success, else the Open or GetFrame error.
 *
 * Original: readjpeg.c
 */
int __cdecl readjpeg_OpenAndGetFrame_537455(struct insane_bitmap *bitmap,
                                            hal_color_rgba *palette, char *filename);

#ifdef __cplusplus
}
#endif
