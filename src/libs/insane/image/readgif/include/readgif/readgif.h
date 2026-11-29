#pragma once

/**
 * @file readgif.h
 * @brief READGIF -- the CompuServe GIF (.GIF) READANIM sub-reader, plus the
 *        GIF LZW codec object linked into the same library.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readgif lifecycle module plus the
 * @c READANIM=insane_gif service-type entry (@ref readgif_ReadanimVtable_636B90).
 * READAUTO enumerates every @c READANIM object, probes its @c CanRead, calls
 * its @c Open and forwards the frame operations to it.
 *
 * READGIF decodes 8-bit GIF87a / GIF89a images: the 6-byte signature, the
 * 7-byte logical screen descriptor, the optional global and local colour
 * tables, extension blocks (skipped), the image descriptor and the
 * LZW-compressed image data. Interlaced images use the four-pass row schedule
 * @ref readgif_InterlaceStart_636BB0. Multi-frame animations are numerically
 * sequenced still files found through @ref img_CountSequencedFiles_53CEC0 /
 * @ref img_NextSequencedName_53CF6F.
 *
 * The LZW codec (0x53E470..0x53F03B) is a separate object file of the original
 * (no strings, file name unknown). It holds a GIF LZW decoder
 * (@ref readgif_LzwInit_53EA08, @ref readgif_LzwGetPixel_53EAFF) and a GIF LZW
 * encoder (@ref readgif_LzwEncodeInit_53E470, @ref readgif_LzwEncodeByte_53E7BA,
 * @ref readgif_LzwEncodeFinish_53EF97) that share one set of globals. Nothing
 * in the game calls the encoder.
 *
 * Original sources: Readgif.c (F:\btm\INSANE\source\image\Readgif.c,
 * namespace img_readgif_) and the LZW codec object.
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t, uint16_t, int16_t, int32_t */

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
 * @brief READANIM GetInfo query selector (shared by the reader family).
 *
 * Values from @c READANIM_INFO_EXTENSION_BASE up to (not including)
 * @c READANIM_INFO_EXTENSION_END select a supported file extension; READAUTO
 * enumerates extensions by calling @c GetInfo(EXTENSION_BASE + i).
 */
enum readanim_info_query {
    READANIM_INFO_NAME           = 0,    /**< Display name. */
    READANIM_INFO_SHORT_DESC     = 1,    /**< One-line description. */
    READANIM_INFO_LONG_DESC      = 2,    /**< Long description. */
    READANIM_INFO_EXTENSION_BASE = 100,  /**< First supported extension. */
    READANIM_INFO_EXTENSION_END  = 120,  /**< End of the extension range (READAUTO enumerates 100..119). */
};

/**
 * @brief GIF image descriptor (9 bytes, on-disk layout).
 *
 * Read once per frame right after the ',' image separator.
 */
#pragma pack(push, 1)
struct gif_image_descriptor {
    int16_t left;    /**< +0x00 Image left position. */
    int16_t top;     /**< +0x02 Image top position. */
    int16_t width;   /**< +0x04 Image width. */
    int16_t height;  /**< +0x06 Image height. */
    uint8_t packed;  /**< +0x08 bit7 LCT present, bit6 interlace, bit5 sort, bits0-2 LCT size. */
};
#pragma pack(pop)
_Static_assert(sizeof(struct gif_image_descriptor) == 9, "gif_image_descriptor must be 9 bytes");
_Static_assert(offsetof(struct gif_image_descriptor, left) == 0x0, "gif_image_descriptor.left");
_Static_assert(offsetof(struct gif_image_descriptor, top) == 0x2, "gif_image_descriptor.top");
_Static_assert(offsetof(struct gif_image_descriptor, width) == 0x4, "gif_image_descriptor.width");
_Static_assert(offsetof(struct gif_image_descriptor, height) == 0x6, "gif_image_descriptor.height");
_Static_assert(offsetof(struct gif_image_descriptor, packed) == 0x8, "gif_image_descriptor.packed");

/**
 * @brief One GIF interlace pass: first row and row step.
 *
 * The four passes are {0,8}, {4,8}, {2,4}, {1,2}.
 */
struct gif_interlace_pass {
    int start;  /**< +0x00 First row of the pass. */
    int step;   /**< +0x04 Row step within the pass. */
};
_Static_assert(sizeof(struct gif_interlace_pass) == 8, "gif_interlace_pass must be 8 bytes");

/**
 * @brief GIF reader handle (432 bytes) returned by @ref readgif_Open_539582.
 *
 * The first 7 bytes are the on-disk logical screen descriptor, read in one
 * block right after the 6-byte signature; @c imageDesc receives the 9-byte
 * image descriptor of the frame. The rest is runtime state.
 */
#pragma pack(push, 1)
struct readgif_handle {
    int16_t  screenWidth;       /**< +0x00 Logical screen width. */
    int16_t  screenHeight;      /**< +0x02 Logical screen height. */
    uint8_t  packed;            /**< +0x04 bit7 GCT present, bit3 sort, bits0-2 GCT size. */
    uint8_t  bgColor;           /**< +0x05 Background colour index. */
    uint8_t  aspectRatio;       /**< +0x06 Pixel aspect ratio. */
    struct gif_image_descriptor imageDesc; /**< +0x07 Image descriptor of the frame. */
    void    *fileHandle;        /**< +0x10 Open FILE.io stream. */
    int      dataStartPos;      /**< +0x14 File offset just past the logical screen descriptor. */
    int      frameIndex;        /**< +0x18 Next frame to decode. */
    int      totalFrames;       /**< +0x1C Number of sequenced files. */
    char     filename[200];     /**< +0x20 Current sequence member. */
    char     nextFilename[200]; /**< +0xE8 Next sequenced name. */
};
#pragma pack(pop)
_Static_assert(sizeof(struct readgif_handle) == 432, "readgif_handle must be 432 bytes");
_Static_assert(offsetof(struct readgif_handle, screenWidth) == 0x00, "readgif_handle.screenWidth");
_Static_assert(offsetof(struct readgif_handle, screenHeight) == 0x02, "readgif_handle.screenHeight");
_Static_assert(offsetof(struct readgif_handle, packed) == 0x04, "readgif_handle.packed");
_Static_assert(offsetof(struct readgif_handle, imageDesc) == 0x07, "readgif_handle.imageDesc");
_Static_assert(offsetof(struct readgif_handle, fileHandle) == 0x10, "readgif_handle.fileHandle");
_Static_assert(offsetof(struct readgif_handle, dataStartPos) == 0x14, "readgif_handle.dataStartPos");
_Static_assert(offsetof(struct readgif_handle, frameIndex) == 0x18, "readgif_handle.frameIndex");
_Static_assert(offsetof(struct readgif_handle, totalFrames) == 0x1C, "readgif_handle.totalFrames");
_Static_assert(offsetof(struct readgif_handle, filename) == 0x20, "readgif_handle.filename");
_Static_assert(offsetof(struct readgif_handle, nextFilename) == 0xE8, "readgif_handle.nextFilename");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in readgif.c)                              */
/* ------------------------------------------------------------------ */

/** @brief Module lifecycle vtable registered under @c LECMODULE=insane_readgif. */
extern struct lec_module_vtable readgif_ModuleVtable_636B80;

/** @brief READANIM sub-reader vtable registered under @c READANIM=insane_gif. */
extern struct insane_readanim_vtable readgif_ReadanimVtable_636B90;

/**
 * @brief GIF interlace pass table.
 *
 * The original table has four entries. After the last row of the image the
 * pass advance in @ref readgif_GetFrame_5397DE reads entry [4], which in the
 * original image is the first 8 bytes of the following string
 * @c "LECMODULE=insane_readgif"; the value is never used because the row loop
 * ends on that iteration. Entry [4] exists here only so that read stays inside
 * the array.
 */
extern struct gif_interlace_pass readgif_InterlaceStart_636BB0[5];

extern struct memory_buffers_vtable *readgif_MemoryService_6C53D8; /**< MEMORY.workspace, resolved at Startup. */
extern struct stdfile_file_vtable   *readgif_FileService_6C53DC;   /**< FILE.io, resolved at Startup. */
extern struct lec_share             *readgif_Share_6C53E0;         /**< LecShare registry. */
extern void                         *readgif_Config_6C53E4;        /**< Config pointer passed to GetService. */

/* ------------------------------------------------------------------ */
/*  LZW codec globals (defined in readgif.c)                           */
/* ------------------------------------------------------------------ */

extern int16_t  readgif_LzwMaxTableSize_638FF8;      /**< 4096: table size limit and MaxCode at 12 bits. */
extern uint8_t  readgif_LzwHighBitMask_639000[8];    /**< Encoder: mask of the bits at or above bit N. */
extern uint8_t  readgif_LowBitMask_639010[12];       /**< Mask of the low N bits, N = 0..8. */
extern int16_t *readgif_LzwPrefixTablePtr_63901C;    /**< Points to readgif_LzwPrefix_6CBF20. */
extern uint8_t *readgif_LzwSuffixTablePtr_639020;    /**< Points to readgif_LzwSuffix_6C5D38 as bytes. */

extern int16_t  readgif_LzwOldCode_6C5C20;           /**< Decoder: previous code. */
extern int16_t  readgif_LzwInitCodeBits_6C5C24;      /**< Initial code width (minCodeSize + 1). */
extern uint8_t  readgif_LzwCurByte_6C5C28;           /**< Decoder: byte currently being unpacked. */
extern int      readgif_LzwFirstFree_6C5C2C;         /**< First free code (clear code + 2). */
extern int16_t  readgif_LzwNextFree_6C5C30;          /**< Next code to assign. */
extern int16_t  readgif_LzwFirstByteFlag_6C5C34;     /**< Encoder: nonzero until the first input byte. */
extern uint8_t  readgif_LzwBlockBuf_6C5C38[256];     /**< Sub-block buffer (decoder input, encoder output). */
extern int32_t  readgif_LzwSuffix_6C5D38[5003];      /**< Encoder hash table; decoder byte suffix table (overlay). */
extern struct stdfile_file_vtable *readgif_LzwFileVtable_6CAB64; /**< File service used by the codec. */
extern int16_t  readgif_LzwHashShift_6CAB68;         /**< Encoder: hash shift. */
extern uint16_t readgif_LzwCurPrefix_6CAB6C;         /**< Encoder: code of the current prefix string. */
extern int16_t  readgif_LzwBlockPos_6CAB70;          /**< Decoder: read position in the sub-block. */
extern int      readgif_LzwClearCode_6CAB74;         /**< Clear code (1 << minCodeSize). */
extern uint8_t  readgif_LzwStack_6CAB78[5004];       /**< Decoder: output stack. */
extern int      readgif_LzwHashKey_6CBF04;           /**< Encoder: hash key of the current pair. */
extern int      readgif_LzwEndCode_6CBF08;           /**< End-of-information code (clear code + 1). */
extern uint8_t *readgif_LzwStackPtr_6CBF0C;          /**< Decoder: output stack pointer. */
extern int16_t  readgif_LzwCodeBits_6CBF10;          /**< Current code width. */
extern int16_t  readgif_LzwFirstByte_6CBF14;         /**< Decoder: first byte of the last string. */
extern int      readgif_LzwResetFlag_6CBF18;         /**< Restore the initial code width on the next code. */
extern int16_t  readgif_LzwBitPos_6CBF1C;            /**< Bit position (decoder: mod 8; encoder: in the packet). */
extern int16_t  readgif_LzwPrefix_6CBF20[5004];      /**< Decoder prefix table; encoder code table. */
extern int16_t  readgif_LzwBlockLen_6CE638;          /**< Decoder: length of the current sub-block. */
extern int16_t  readgif_LzwMaxCode_6CE63C;           /**< Largest code for the current width. */
extern int      readgif_LzwWriteErrors_6CE640;       /**< Encoder: short packet writes. */

/* ------------------------------------------------------------------ */
/*  Public API (Readgif.c)                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Module entry: stores the share and config pointers and registers the LECMODULE and READANIM
 *        services.
 * @param share LecShare service registry.
 * @param param Config pointer, later passed to GetService.
 * @return 0.
 */
int __cdecl readgif_Init_5392F0(struct lec_share *share, void *param);

/**
 * @brief Unregisters the READANIM and LECMODULE services.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readgif_Shutdown_539331(void);

/**
 * @brief Acquires the MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 (logged) when either service is missing.
 */
int __cdecl readgif_Startup_539357(void);

/**
 * @brief Releases the memory and file services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readgif_Cleanup_5393D4(void);

/**
 * @brief READANIM slot 0: returns a description string.
 * @param query NAME, SHORT_DESC, LONG_DESC or EXTENSION_BASE (".GIF"); any other value returns an empty
 *       string.
 * @return Static string.
 */
char *__cdecl readgif_GetInfo_5393FD(enum readanim_info_query query);

/**
 * @brief READANIM slot 6: tests whether a file is a GIF.
 * @param filename File name.
 * @param pass 0 = extension test only, nonzero = also test the magic.
 * @return 1 if recognised, 0 otherwise.
 * @details Accepts a name longer than 4 characters ending in ".gif" (case-insensitive). Otherwise, when
 *          @p pass is nonzero, opens the file and compares its first 6 bytes with GIF87a / GIF89a (the
 *          read count is not checked).
 */
int __cdecl readgif_CanRead_5394BD(char *filename, int pass);

/**
 * @brief READANIM slot 1: opens a GIF file and reads the logical screen descriptor.
 * @param outHandle Receives the handle on success.
 * @param filename File name.
 * @return 0 on success (and on a short descriptor read), -1 when the handle cannot be allocated
 *         (logged), -102 bad magic, -103 open failed.
 * @details Allocates the 432-byte handle, checks the GIF87a / GIF89a magic, reads the 7-byte logical
 *          screen descriptor, records the data start offset, counts the sequenced files and copies @p
 *          filename into the 200-byte name field (strcpy, no length check). A short descriptor read
 *          closes the file, frees the handle and returns 0 without writing @p outHandle.
 *
 * Original: Readgif.c
 */
int __cdecl readgif_Open_539582(struct readgif_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: closes the file and frees the handle.
 * @param handlePtr Handle slot; NULL or *handlePtr == NULL is ignored; set to NULL.
 *
 * Original: Readgif.c
 */
void __cdecl readgif_Close_539709(struct readgif_handle **handlePtr);

/**
 * @brief READANIM slot 3: reports the logical screen size and the frame count.
 * @param handle Reader handle.
 * @param outWidth Logical screen width (may be NULL).
 * @param outHeight Logical screen height (may be NULL).
 * @param outDuration Always 100000 (may be NULL).
 * @param outFormat Always 0 (may be NULL).
 * @param outFrameCount Number of sequenced files (may be NULL).
 * @return 0, or -105 when @p handle is NULL.
 */
int __cdecl readgif_GetFrameInfo_53976F(struct readgif_handle *handle, int *outWidth, int *outHeight,
                                        int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes the current frame into @p bitmap and @p palette.
 * @param handle Reader handle.
 * @param bitmap Destination 8-bit bitmap; NULL decodes and discards.
 * @param palette 256-entry palette (r, g, b, a = 0xFF) or NULL.
 * @return 0 on success (also for a ';' trailer before any image and for a failed image buffer
 *         allocation), -106 unknown block byte (logged), -107 wrong file position or short image
 *         descriptor read.
 * @details Frame 0 decodes the open file: the global colour table, extension blocks, the image
 *          descriptor, the local colour table and the LZW data into a temporary buffer, which is then
 *          copied to @c bitmap->pixels at (left, top), clipped to the bitmap size only. Later frames
 *          come from the next sequenced file through @ref readgif_OpenAndGetFrame_539D30.
 *
 * Original: Readgif.c
 */
int __cdecl readgif_GetFrame_5397DE(struct readgif_handle *handle, struct insane_bitmap *bitmap,
                                    struct hal_color_rgba *palette);

/**
 * @brief READANIM slot 5: Open + GetFrame + Close.
 * @param bitmap Destination bitmap.
 * @param palette Palette or NULL.
 * @param filename File name.
 * @return Open's error, else GetFrame's result.
 *
 * Original: Readgif.c
 */
int __cdecl readgif_OpenAndGetFrame_539D30(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename);

/* ------------------------------------------------------------------ */
/*  LZW codec object                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief LZW encoder: starts a new image stream.
 * @param fileVtable File service used for all writes.
 * @param fileHandle Output file.
 * @param minCodeSize GIF LZW minimum code size.
 * @return 1 if the code-size byte write fails, else the low word of readgif_LzwWriteErrors_6CE640.
 * @details Resets the encoder state, derives the clear / end / first-free codes and the code width from
 *          @p minCodeSize, fills the hash table with 0xFF, writes the minimum code size byte and emits
 *          a clear code.
 */
int16_t __cdecl readgif_LzwEncodeInit_53E470(struct stdfile_file_vtable *fileVtable, void *fileHandle,
                                             int minCodeSize);

/**
 * @brief LZW encoder: appends one variable-width code to the packet buffer, flushing full packets and
 *        widening the code size.
 * @param code Code to emit.
 * @param fileHandle Output file.
 */
void __cdecl readgif_LzwPutCode_53E577(int16_t code, void *fileHandle);

/**
 * @brief LZW encoder: feeds one input byte.
 * @param fileHandle Output file.
 * @param value Input byte.
 * @return Low word of readgif_LzwWriteErrors_6CE640 (reset to 0 on entry).
 * @details The first byte after EncodeInit only becomes the current prefix. Later bytes are looked up
 *          in the 5003-slot hash table; a miss emits the prefix code and inserts the pair (or clears
 *          the table when 4096 codes are in use).
 */
int16_t __cdecl readgif_LzwEncodeByte_53E7BA(void *fileHandle, uint8_t value);

/**
 * @brief LZW encoder: clears the string table and emits a clear code.
 * @param fileHandle Output file.
 */
void __cdecl readgif_LzwClearBlock_53E9C2(void *fileHandle);

/**
 * @brief LZW decoder: prepares for one image.
 * @param fileVtable File service used for all reads.
 * @param minCodeSize GIF LZW minimum code size.
 * @return 0.
 */
int __cdecl readgif_LzwInit_53EA08(struct stdfile_file_vtable *fileVtable, int minCodeSize);

/**
 * @brief LZW decoder: returns the next decoded byte.
 * @param fileHandle Input file.
 * @return Decoded byte 0..255, or -1 at the end code or at the end of the data.
 */
int __cdecl readgif_LzwGetPixel_53EAFF(void *fileHandle);

/**
 * @brief LZW decoder: reads one variable-width code (LSB first).
 * @param fileHandle Input file.
 * @return Code masked to the current width, or -1 at the end of the data.
 */
int16_t __cdecl readgif_LzwGetCode_53ECD3(void *fileHandle);

/**
 * @brief LZW decoder: returns the next data byte of the sub-block stream.
 * @param fileHandle Input file.
 * @return Byte 0..255, or -1 on a short read or a zero-length sub-block.
 */
int16_t __cdecl readgif_LzwGetByte_53EEFF(void *fileHandle);

/**
 * @brief LZW encoder: emits the current prefix and the end code and flushes the last packet.
 * @param fileHandle Output file.
 * @return Low word of readgif_LzwWriteErrors_6CE640 (reset to 0 on entry).
 */
int16_t __cdecl readgif_LzwEncodeFinish_53EF97(void *fileHandle);

/**
 * @brief LZW encoder: writes one sub-block (count byte + @p count data bytes).
 * @param count Number of data bytes in readgif_LzwBlockBuf_6C5C38[1..count].
 * @param fileHandle Output file.
 */
void __cdecl readgif_LzwFlushPacket_53EFF9(int16_t count, void *fileHandle);

#ifdef __cplusplus
}
#endif
