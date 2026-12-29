#pragma once

/**
 * @file ijg.h
 * @brief Engine glue over the IJG libjpeg-6b decompression API.
 *
 * The Scoundrel engine never talks to libjpeg's stdio sources directly.
 * Instead it feeds the decoder from its own FILIO ("File") service. This
 * module is the thin integration layer that:
 *
 *   - wraps the six libjpeg decompression lifecycle calls
 *     (@c jpeg_create_decompress / @c jpeg_read_header /
 *      @c jpeg_start_decompress / @c jpeg_read_scanlines /
 *      @c jpeg_finish_decompress / @c jpeg_destroy_decompress);
 *   - installs a custom @c jpeg_source_mgr whose @c fill_input_buffer
 *     reads through the engine File service (@ref jpeg_SetFileService_53D900);
 *   - installs the standard libjpeg error manager
 *     (@ref jpeg_InitErrorMgr_53DAF0) whose @c error_exit prints the
 *     message, destroys the object and terminates the process with
 *     @c exit(1);
 *   - records an optional engine Memory service;
 *   - declares the engine's own tiled JPEG-resource decoder
 *     (@ref jpeg_LoadFromResource_436520, @c jpeg_lib_* in jpeg_decoder.c),
 *     which is independent of libjpeg.
 *
 * libjpeg is configured with @c int booleans (third_party/overlay/jpeg/jconfig.h), so
 * @c struct jpeg_decompress_struct is 464 bytes, the structsize the game
 * passes to @c jpeg_CreateDecompress.
 *
 * The actual entropy / IDCT / colour-conversion work is performed by the
 * vendored real libjpeg (linked as @c libjpeg.lib); the original game
 * statically linked the same IJG v6b sources, so the decoder internals
 * are not reimplemented here.
 *
 * Namespace prefix: ijg_ / jpeg_
 * Original source file group: IJG.C (libjpeg-6b integration glue).
 */

#include <stddef.h>     /* offsetof */
#include <stdint.h>
#include <setjmp.h>
#include <stdio.h>      /* jpeglib.h declares FILE-based src/dest helpers */

#include <jpeglib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* libjpeg 6b with int booleans: version 62, decompress object 464 bytes. */
_Static_assert(JPEG_LIB_VERSION == 62, "libjpeg must be version 6b (62)");
_Static_assert(sizeof(boolean) == 4, "libjpeg boolean must be int (lib/jpeg/jconfig.h)");
_Static_assert(sizeof(struct jpeg_decompress_struct) == 464,
               "jpeg_decompress_struct must be 464 bytes (structsize 0x1D0)");
_Static_assert(sizeof(struct jpeg_error_mgr) == 132, "jpeg_error_mgr must be 132 bytes");

/**
 * @brief Engine FILIO ("File") service vtable as consumed by the libjpeg
 *        source manager.
 *
 * The game passes the table of @c FILE=insane_stdfile, whose first seven slots have the shape of
 * @c insane_filio_vtable. Only @c Read is called, by the source manager's @c fill_input_buffer; the
 * other slots keep the layout of the original.
 *
 * Original: dispatched through @c jpeg_FileServicePtr_6C5C14.
 */
typedef struct ijg_file_service {
    void *(__cdecl *Open)   (char *path, int mode);
    int   (__cdecl *Close)  (void *handle);
    int   (__cdecl *Read)   (void *handle, void *buffer, int size);
    int   (__cdecl *Write)  (void *handle, void *data, unsigned int size);
    int   (__cdecl *Tell)   (void *handle);
    int   (__cdecl *Seek)   (void *handle, int offset, int origin);
    int(__cdecl *Flush)(void *handle);
} ijg_file_service;

/**
 * @brief Engine Memory service vtable as recorded by the libjpeg glue.
 *
 * The vendored libjpeg is built with the @c jmemnobs back end (it allocates
 * its working pools via @c malloc), so this service is recorded for the
 * engine's own buffers but is not wired into libjpeg's allocator.
 *
 * Original: dispatched through @c jpeg_MemoryServicePtr_6C5C18.
 */
typedef struct ijg_memory_service {
    void *(__cdecl *Alloc)(unsigned int size, const char *file, int line);
    void  (__cdecl *Free) (void *ptr, const char *file, int line);
} ijg_memory_service;

/**
 * @brief Error-manager storage: a @c jpeg_error_mgr followed by a
 *        @c jmp_buf (196 bytes).
 *
 * The layout is the usual libjpeg "setjmp error manager" pattern, but the
 * installed @c error_exit (@ref jpeg_InitErrorMgr_53DAF0) never jumps: it
 * prints, destroys and calls @c exit(1). The @c jmp_buf is never set and
 * never used.
 *
 * Original: readjpeg_error_mgr (storage readjpeg_ErrorMgr_6C52D0).
 */
typedef struct ijg_error_mgr {
    struct jpeg_error_mgr pub;  /**< +0x00 public fields -- must be first */
    jmp_buf setjmp_buffer;      /**< +0x84 never set */
} ijg_error_mgr;
_Static_assert(sizeof(ijg_error_mgr) == 196, "ijg_error_mgr must be 196 bytes");
_Static_assert(offsetof(ijg_error_mgr, setjmp_buffer) == 0x84, "setjmp_buffer @ 0x84");

/**
 * @brief Engine JPEG source manager driven by the File service.
 *
 * Public @c jpeg_source_mgr fields MUST come first so the address can be
 * handed to libjpeg as a plain @c jpeg_source_mgr*.
 *
 * Original: jpeg_StdioSrc (IJG.C @ 0x53D90D).
 */
typedef struct ijg_source_mgr {
    struct jpeg_source_mgr pub; /**< +0x00 public fields -- must be first */
    void *handle;               /**< +0x1C File-service handle to read from */
    JOCTET *buffer;             /**< +0x20 read buffer (4096 bytes) */
    boolean start_of_file;      /**< +0x24 nonzero before first read */
} ijg_source_mgr;
_Static_assert(sizeof(ijg_source_mgr) == 0x28, "ijg_source_mgr must be 0x28 bytes");
_Static_assert(offsetof(ijg_source_mgr, handle) == 0x1C, "handle @ 0x1C");
_Static_assert(offsetof(ijg_source_mgr, buffer) == 0x20, "buffer @ 0x20");
_Static_assert(offsetof(ijg_source_mgr, start_of_file) == 0x24, "start_of_file @ 0x24");

/* ---- engine entry points (jpeg.c) ---------------------------------------- */

/**
 * @brief Record the File service read by the source manager.
 * @param service File-service vtable.
 * @details Stores the pointer as given (NULL included).
 */
void jpeg_SetFileService_53D900(ijg_file_service *service);

/**
 * @brief Record the engine Memory service.
 * @param service Memory-service vtable.
 * @details Stores the pointer as given (NULL included).
 */
void jpeg_SetMemoryService_53DDA0(ijg_memory_service *service);

/**
 * @brief Attach the File-service source manager to a decompression object.
 * @param cinfo Decompression object (created, @c mem valid).
 * @param fileHandle File-service handle to read the datastream from.
 * @details On the first call for @p cinfo (cinfo->src NULL) the 0x28-byte source manager and its
 *          4096-byte read buffer are allocated from the object's JPOOL_PERMANENT pool; later calls
 *          reuse both. The callbacks are installed, @p fileHandle is recorded and the buffer is marked
 *          empty.
 */
void jpeg_StdioSrc_53D90D(j_decompress_ptr cinfo, void *fileHandle);

/**
 * @brief Fill a @c jpeg_error_mgr with the standard libjpeg handlers.
 * @param err Error-manager storage.
 * @return @p err, ready to assign to @c cinfo->err.
 * @details Equivalent of libjpeg @c jpeg_std_error. The @c error_exit handler prints the message (@c
 *          output_message), destroys the object (@c jpeg_destroy) and calls @c exit(1); it does not
 *          return and does not @c longjmp.
 */
struct jpeg_error_mgr *jpeg_InitErrorMgr_53DAF0(struct jpeg_error_mgr *err);

/* ---- decompression lifecycle wrappers ----------------------------------- */

/**
 * @brief Initialise a decompression object (jpeg_create_decompress).
 * @param cinfo Decompression object whose @c err is already set.
 */
void ijg_jpeg_CreateDecompress_53D0F0(j_decompress_ptr cinfo);

/**
 * @brief Release a decompression object (jpeg_destroy_decompress).
 * @param cinfo Decompression object.
 */
void ijg_jpeg_destroy_decompress_53D26A(j_decompress_ptr cinfo);

/**
 * @brief Read and parse the JPEG datastream header (jpeg_read_header).
 * @param cinfo Decompression object.
 * @param require_image Nonzero -- a tables-only stream is an error.
 * @return @c JPEG_HEADER_OK (1), @c JPEG_HEADER_TABLES_ONLY (2), or @c JPEG_SUSPENDED (0).
 */
int ijg_jpeg_read_header_53D28C(j_decompress_ptr cinfo, boolean require_image);

/**
 * @brief Begin output of a decompression cycle (jpeg_start_decompress).
 * @param cinfo Decompression object.
 * @return Nonzero when ready for output; 0 if the source suspended.
 */
boolean ijg_jpeg_start_decompress_53DE80(j_decompress_ptr cinfo);

/**
 * @brief Read decoded scanlines (jpeg_read_scanlines).
 * @param cinfo Decompression object.
 * @param scanlines Output row-pointer array.
 * @param max_lines Maximum number of rows to produce this call.
 * @return Number of rows actually produced.
 */
JDIMENSION ijg_jpeg_read_scanlines_53E10F(j_decompress_ptr cinfo,
                                     JSAMPARRAY scanlines, JDIMENSION max_lines);

/**
 * @brief Finish a decompression cycle (jpeg_finish_decompress).
 * @param cinfo Decompression object.
 * @return Nonzero on success; 0 if the source suspended.
 */
boolean ijg_jpeg_finish_decompress_53D7E9(j_decompress_ptr cinfo);

/* ---- engine JPEG-resource decoder (jpeg_lib_* cluster) ------------------ */

/**
 * @brief Tile-decode parameters passed to @ref jpeg_LoadFromResource_436520.
 *
 * Copied verbatim (0x30 bytes) into the head of @ref jpeg_lib_state.
 *
 * @c flags bits:
 *  - 0x01 / 0x02 / 0x04: apply @c offsetR / @c offsetG / @c offsetB to the
 *    R / G / B range-limit lookup (each must be in -256..256);
 *  - 0x08: chroma replicated per pixel (box upsampling);
 *  - 0x10: chroma smoothed with 10/3/3 weights over the neighbouring samples;
 *  - 0x20: use @c coefCrR .. @c coefCbG instead of the JFIF coefficients;
 *  - 0x40: skip the "image size is a multiple of the tile size" check;
 *  - 0x80: resample the tile from @c viewWidth x @c viewHeight.
 *
 * @c colorFormat: 2 = x1R5G5B5 16-bit, 3 = RGB 24-bit, 4 = 4-bit grey,
 * 5 = 8-bit grey. @c allocFlags: gsys_Malloc flags for every buffer (0 or 4).
 *
 * Original: jpeg_load_params (jpeg.c)
 */
typedef struct jpeg_load_params {
    uint16_t width;        /**< +0x00 tile width (output pixels) */
    uint16_t height;       /**< +0x02 tile height (output rows) */
    uint16_t flags;        /**< +0x04 see above */
    uint16_t _pad06;       /**< +0x06 */
    int      colorFormat;  /**< +0x08 output format 2..5 */
    int      allocFlags;   /**< +0x0C gsys_Malloc flags (0 or 4) */
    int16_t  offsetR;      /**< +0x10 R range-limit offset (flag 0x01) */
    int16_t  offsetG;      /**< +0x12 G range-limit offset (flag 0x02) */
    int16_t  offsetB;      /**< +0x14 B range-limit offset (flag 0x04) */
    int16_t  _pad16;       /**< +0x16 */
    float    coefCrR;      /**< +0x18 Cr -> R coefficient (flag 0x20) */
    float    coefCbB;      /**< +0x1C Cb -> B coefficient (flag 0x20) */
    float    coefCrG;      /**< +0x20 Cr -> G coefficient (flag 0x20) */
    float    coefCbG;      /**< +0x24 Cb -> G coefficient (flag 0x20) */
    uint16_t viewWidth;    /**< +0x28 source width covered by a tile (flag 0x80) */
    uint16_t viewHeight;   /**< +0x2A source height covered by a tile (flag 0x80) */
    int      _unused2C;    /**< +0x2C */
} jpeg_load_params;
_Static_assert(sizeof(jpeg_load_params) == 0x30, "jpeg_load_params must be 0x30 bytes");
_Static_assert(offsetof(jpeg_load_params, width)       == 0x00, "jpeg_load_params.width");
_Static_assert(offsetof(jpeg_load_params, height)      == 0x02, "jpeg_load_params.height");
_Static_assert(offsetof(jpeg_load_params, flags)       == 0x04, "jpeg_load_params.flags");
_Static_assert(offsetof(jpeg_load_params, _pad06)      == 0x06, "jpeg_load_params._pad06");
_Static_assert(offsetof(jpeg_load_params, colorFormat) == 0x08, "jpeg_load_params.colorFormat");
_Static_assert(offsetof(jpeg_load_params, allocFlags)  == 0x0C, "jpeg_load_params.allocFlags");
_Static_assert(offsetof(jpeg_load_params, offsetR)     == 0x10, "jpeg_load_params.offsetR");
_Static_assert(offsetof(jpeg_load_params, offsetG)     == 0x12, "jpeg_load_params.offsetG");
_Static_assert(offsetof(jpeg_load_params, offsetB)     == 0x14, "jpeg_load_params.offsetB");
_Static_assert(offsetof(jpeg_load_params, _pad16)      == 0x16, "jpeg_load_params._pad16");
_Static_assert(offsetof(jpeg_load_params, coefCrR)     == 0x18, "jpeg_load_params.coefCrR");
_Static_assert(offsetof(jpeg_load_params, coefCbB)     == 0x1C, "jpeg_load_params.coefCbB");
_Static_assert(offsetof(jpeg_load_params, coefCrG)     == 0x20, "jpeg_load_params.coefCrG");
_Static_assert(offsetof(jpeg_load_params, coefCbG)     == 0x24, "jpeg_load_params.coefCbG");
_Static_assert(offsetof(jpeg_load_params, viewWidth)   == 0x28, "jpeg_load_params.viewWidth");
_Static_assert(offsetof(jpeg_load_params, viewHeight)  == 0x2A, "jpeg_load_params.viewHeight");
_Static_assert(offsetof(jpeg_load_params, _unused2C)   == 0x2C, "jpeg_load_params._unused2C");

/**
 * @brief One Huffman decode table of the tiled decoder (0xA8 bytes).
 *
 * @c bits and @c huffval point into the resource data (DHT payload).
 * @c maxcode / @c valptr are indexed by code length 1..16; @c maxcode[17] is
 * the 0xFFFFF sentinel.
 *
 * Original: jpeg_lib_huff_table (jpeg.c)
 */
typedef struct jpeg_lib_huff_table {
    const uint8_t *bits;        /**< +0x00 16 code-length counts */
    char          *huffsize;    /**< +0x04 code length per symbol, 0-terminated */
    int           *huffcode;    /**< +0x08 canonical code per symbol */
    uint16_t       numSymbols;  /**< +0x0C sum of the 16 counts */
    uint16_t       _pad0E;      /**< +0x0E */
    const uint8_t *huffval;     /**< +0x10 symbol values */
    int            maxcode[18]; /**< +0x14 largest code per length (-1 = none) */
    int            valptr[18];  /**< +0x5C huffval index bias per length */
    int            numCodes;    /**< +0xA4 number of entries in huffsize */
} jpeg_lib_huff_table;
_Static_assert(sizeof(jpeg_lib_huff_table) == 0xA8, "jpeg_lib_huff_table must be 0xA8 bytes");
_Static_assert(offsetof(jpeg_lib_huff_table, bits)       == 0x00, "jpeg_lib_huff_table.bits");
_Static_assert(offsetof(jpeg_lib_huff_table, huffsize)   == 0x04, "jpeg_lib_huff_table.huffsize");
_Static_assert(offsetof(jpeg_lib_huff_table, huffcode)   == 0x08, "jpeg_lib_huff_table.huffcode");
_Static_assert(offsetof(jpeg_lib_huff_table, numSymbols) == 0x0C, "jpeg_lib_huff_table.numSymbols");
_Static_assert(offsetof(jpeg_lib_huff_table, _pad0E)     == 0x0E, "jpeg_lib_huff_table._pad0E");
_Static_assert(offsetof(jpeg_lib_huff_table, huffval)    == 0x10, "jpeg_lib_huff_table.huffval");
_Static_assert(offsetof(jpeg_lib_huff_table, maxcode)    == 0x14, "jpeg_lib_huff_table.maxcode");
_Static_assert(offsetof(jpeg_lib_huff_table, valptr)     == 0x5C, "jpeg_lib_huff_table.valptr");
_Static_assert(offsetof(jpeg_lib_huff_table, numCodes)   == 0xA4, "jpeg_lib_huff_table.numCodes");

/**
 * @brief One image component of the tiled decoder (0x2C bytes).
 *
 * Original: jpeg_lib_component (jpeg.c)
 */
typedef struct jpeg_lib_component {
    uint8_t  id;             /**< +0x00 component id (1..3) */
    uint8_t  hSamp;          /**< +0x01 horizontal sampling factor */
    uint8_t  vSamp;          /**< +0x02 vertical sampling factor */
    uint8_t  quantTable;     /**< +0x03 quantisation table index */
    uint8_t  dcTableSel;     /**< +0x04 DC Huffman selector */
    uint8_t  acTableSel;     /**< +0x05 AC Huffman selector */
    int16_t  dcPred;         /**< +0x06 DC predictor */
    int      width;          /**< +0x08 sample-buffer row stride (downsampled width) */
    int      height;         /**< +0x0C downsampled height */
    uint8_t *image;          /**< +0x10 sample buffer */
    int      hBlocks;        /**< +0x14 blocks per MCU horizontally */
    int      vBlocks;        /**< +0x18 blocks per MCU vertically */
    int      blocksPerMcu;   /**< +0x1C hBlocks * vBlocks */
    int      mcuWidth;       /**< +0x20 8 * hBlocks */
    int      heightInBlocks; /**< +0x24 */
    int      widthInBlocks;  /**< +0x28 */
} jpeg_lib_component;
_Static_assert(sizeof(jpeg_lib_component) == 0x2C, "jpeg_lib_component must be 0x2C bytes");
_Static_assert(offsetof(jpeg_lib_component, id)             == 0x00, "jpeg_lib_component.id");
_Static_assert(offsetof(jpeg_lib_component, hSamp)          == 0x01, "jpeg_lib_component.hSamp");
_Static_assert(offsetof(jpeg_lib_component, vSamp)          == 0x02, "jpeg_lib_component.vSamp");
_Static_assert(offsetof(jpeg_lib_component, quantTable)     == 0x03, "jpeg_lib_component.quantTable");
_Static_assert(offsetof(jpeg_lib_component, dcTableSel)     == 0x04, "jpeg_lib_component.dcTableSel");
_Static_assert(offsetof(jpeg_lib_component, acTableSel)     == 0x05, "jpeg_lib_component.acTableSel");
_Static_assert(offsetof(jpeg_lib_component, dcPred)         == 0x06, "jpeg_lib_component.dcPred");
_Static_assert(offsetof(jpeg_lib_component, width)          == 0x08, "jpeg_lib_component.width");
_Static_assert(offsetof(jpeg_lib_component, height)         == 0x0C, "jpeg_lib_component.height");
_Static_assert(offsetof(jpeg_lib_component, image)          == 0x10, "jpeg_lib_component.image");
_Static_assert(offsetof(jpeg_lib_component, hBlocks)        == 0x14, "jpeg_lib_component.hBlocks");
_Static_assert(offsetof(jpeg_lib_component, vBlocks)        == 0x18, "jpeg_lib_component.vBlocks");
_Static_assert(offsetof(jpeg_lib_component, blocksPerMcu)   == 0x1C, "jpeg_lib_component.blocksPerMcu");
_Static_assert(offsetof(jpeg_lib_component, mcuWidth)       == 0x20, "jpeg_lib_component.mcuWidth");
_Static_assert(offsetof(jpeg_lib_component, heightInBlocks) == 0x24, "jpeg_lib_component.heightInBlocks");
_Static_assert(offsetof(jpeg_lib_component, widthInBlocks)  == 0x28, "jpeg_lib_component.widthInBlocks");

/**
 * @brief State of the tiled JPEG-resource decoder (0x7F0 bytes, one
 *        gsys_Malloc block, zeroed on creation).
 *
 * @c rangeLimit and @c colorRangeLimitTab point 256 bytes into their 0x580
 * blocks; @c colorRangeLimitTab holds the same table shifted right by 3
 * (5-bit channels). @c huff is ordered DC0, AC0, DC1, AC1. @c blockBuf are
 * sixteen 64-coefficient slices of one 0x800 pool.
 *
 * Original: jpeg_lib_state (jpeg.c)
 */
typedef struct jpeg_lib_state {
    jpeg_load_params    params;             /**< +0x000 copy of the caller's parameters */
    uint8_t            *data;               /**< +0x030 whole resource datastream */
    uint8_t            *cursor;             /**< +0x034 parse / entropy cursor */
    uint8_t            *scanData;           /**< +0x038 first entropy-coded byte */
    uint16_t            imageWidth;         /**< +0x03C */
    uint16_t            imageHeight;        /**< +0x03E */
    uint16_t            srcTileWidth;       /**< +0x040 source columns per tile */
    uint16_t            srcTileHeight;      /**< +0x042 source rows per tile */
    uint16_t            bitBuffer;          /**< +0x044 entropy bit buffer */
    uint16_t            bitsLeft;           /**< +0x046 bits left in bitBuffer */
    uint8_t             huffMask;           /**< +0x048 bit i = huff[i] defined */
    uint8_t             quantMask;          /**< +0x049 bit i = quant[i] defined */
    uint8_t             maxHSamp;           /**< +0x04A */
    uint8_t             maxVSamp;           /**< +0x04B */
    uint8_t             numComponents;      /**< +0x04C 1 or 3 */
    uint8_t             eoiSeen;            /**< +0x04D EOI marker reached */
    uint16_t            _pad4E;             /**< +0x04E */
    uint8_t            *rangeLimit;         /**< +0x050 8-bit range-limit table */
    uint8_t            *colorRangeLimitTab; /**< +0x054 5-bit range-limit table */
    jpeg_lib_huff_table huff[4];            /**< +0x058 */
    float               quant[4][64];       /**< +0x2F8 AAN-prescaled quant tables */
    jpeg_lib_component  components[3];      /**< +0x6F8 */
    int16_t            *blockBuf[16];       /**< +0x77C coefficient blocks of one MCU */
    uint8_t             blockComp[16];      /**< +0x7BC component of each MCU block */
    uint16_t            mcusPerRow;         /**< +0x7CC */
    uint16_t            blocksInMcu;        /**< +0x7CE */
    uint16_t            mcuRows;            /**< +0x7D0 */
    uint16_t            mcuRowsDone;        /**< +0x7D2 */
    uint16_t            rowsPerMcuRow;      /**< +0x7D4 */
    uint16_t            _pad7D6;            /**< +0x7D6 */
    int                *lutCrR;             /**< +0x7D8 Cr -> R */
    int                *lutCbB;             /**< +0x7DC Cb -> B */
    int                *lutCrG;             /**< +0x7E0 Cr -> G (16.16) */
    int                *lutCbG;             /**< +0x7E4 Cb -> G (16.16, +0x8000) */
    uint16_t            tileX;              /**< +0x7E8 source x of the next tile */
    uint16_t            tileY;              /**< +0x7EA source y of the next tile */
    uint16_t            sampleRowBase;      /**< +0x7EC sample row the next MCU row lands on */
    uint16_t            decodedRows;        /**< +0x7EE image rows decoded so far */
} jpeg_lib_state;
_Static_assert(sizeof(jpeg_lib_state) == 0x7F0, "jpeg_lib_state must be 0x7F0 bytes");
_Static_assert(offsetof(jpeg_lib_state, params)             == 0x000, "jpeg_lib_state.params");
_Static_assert(offsetof(jpeg_lib_state, data)               == 0x030, "jpeg_lib_state.data");
_Static_assert(offsetof(jpeg_lib_state, cursor)             == 0x034, "jpeg_lib_state.cursor");
_Static_assert(offsetof(jpeg_lib_state, scanData)           == 0x038, "jpeg_lib_state.scanData");
_Static_assert(offsetof(jpeg_lib_state, imageWidth)         == 0x03C, "jpeg_lib_state.imageWidth");
_Static_assert(offsetof(jpeg_lib_state, imageHeight)        == 0x03E, "jpeg_lib_state.imageHeight");
_Static_assert(offsetof(jpeg_lib_state, srcTileWidth)       == 0x040, "jpeg_lib_state.srcTileWidth");
_Static_assert(offsetof(jpeg_lib_state, srcTileHeight)      == 0x042, "jpeg_lib_state.srcTileHeight");
_Static_assert(offsetof(jpeg_lib_state, bitBuffer)          == 0x044, "jpeg_lib_state.bitBuffer");
_Static_assert(offsetof(jpeg_lib_state, bitsLeft)           == 0x046, "jpeg_lib_state.bitsLeft");
_Static_assert(offsetof(jpeg_lib_state, huffMask)           == 0x048, "jpeg_lib_state.huffMask");
_Static_assert(offsetof(jpeg_lib_state, quantMask)          == 0x049, "jpeg_lib_state.quantMask");
_Static_assert(offsetof(jpeg_lib_state, maxHSamp)           == 0x04A, "jpeg_lib_state.maxHSamp");
_Static_assert(offsetof(jpeg_lib_state, maxVSamp)           == 0x04B, "jpeg_lib_state.maxVSamp");
_Static_assert(offsetof(jpeg_lib_state, numComponents)      == 0x04C, "jpeg_lib_state.numComponents");
_Static_assert(offsetof(jpeg_lib_state, eoiSeen)            == 0x04D, "jpeg_lib_state.eoiSeen");
_Static_assert(offsetof(jpeg_lib_state, _pad4E)             == 0x04E, "jpeg_lib_state._pad4E");
_Static_assert(offsetof(jpeg_lib_state, rangeLimit)         == 0x050, "jpeg_lib_state.rangeLimit");
_Static_assert(offsetof(jpeg_lib_state, colorRangeLimitTab) == 0x054, "jpeg_lib_state.colorRangeLimitTab");
_Static_assert(offsetof(jpeg_lib_state, huff)               == 0x058, "jpeg_lib_state.huff");
_Static_assert(offsetof(jpeg_lib_state, quant)              == 0x2F8, "jpeg_lib_state.quant");
_Static_assert(offsetof(jpeg_lib_state, components)         == 0x6F8, "jpeg_lib_state.components");
_Static_assert(offsetof(jpeg_lib_state, blockBuf)           == 0x77C, "jpeg_lib_state.blockBuf");
_Static_assert(offsetof(jpeg_lib_state, blockComp)          == 0x7BC, "jpeg_lib_state.blockComp");
_Static_assert(offsetof(jpeg_lib_state, mcusPerRow)         == 0x7CC, "jpeg_lib_state.mcusPerRow");
_Static_assert(offsetof(jpeg_lib_state, blocksInMcu)        == 0x7CE, "jpeg_lib_state.blocksInMcu");
_Static_assert(offsetof(jpeg_lib_state, mcuRows)            == 0x7D0, "jpeg_lib_state.mcuRows");
_Static_assert(offsetof(jpeg_lib_state, mcuRowsDone)        == 0x7D2, "jpeg_lib_state.mcuRowsDone");
_Static_assert(offsetof(jpeg_lib_state, rowsPerMcuRow)      == 0x7D4, "jpeg_lib_state.rowsPerMcuRow");
_Static_assert(offsetof(jpeg_lib_state, _pad7D6)            == 0x7D6, "jpeg_lib_state._pad7D6");
_Static_assert(offsetof(jpeg_lib_state, lutCrR)             == 0x7D8, "jpeg_lib_state.lutCrR");
_Static_assert(offsetof(jpeg_lib_state, lutCbB)             == 0x7DC, "jpeg_lib_state.lutCbB");
_Static_assert(offsetof(jpeg_lib_state, lutCrG)             == 0x7E0, "jpeg_lib_state.lutCrG");
_Static_assert(offsetof(jpeg_lib_state, lutCbG)             == 0x7E4, "jpeg_lib_state.lutCbG");
_Static_assert(offsetof(jpeg_lib_state, tileX)              == 0x7E8, "jpeg_lib_state.tileX");
_Static_assert(offsetof(jpeg_lib_state, tileY)              == 0x7EA, "jpeg_lib_state.tileY");
_Static_assert(offsetof(jpeg_lib_state, sampleRowBase)      == 0x7EC, "jpeg_lib_state.sampleRowBase");
_Static_assert(offsetof(jpeg_lib_state, decodedRows)        == 0x7EE, "jpeg_lib_state.decodedRows");

/**
 * @brief Load a JFIF resource and parse its headers for tiled decoding.
 * @param resourceName Resource path inside the DATA archive ("backdrop/<name>").
 * @param params Tile size, output format, flags and allocation flags.
 * @param outError Receives 0 on success or an error code (1 no resource or an empty one, 2 read failed, 3 bad marker /
 *       JFIF, 4 JFIF version, 5 unsupported SOFn, 6 out of memory, 7 thumbnail, 8 APP0 not first, 9
 *       DQT, 10 precision, 11 unsupported marker, 12 component count, 13 DHT, 14 SOS, 15 missing
 *       Huffman table, 16 Huffman table, 17 MCU too big, 18 parameter, 19 component id, 21 size not a
 *       tile multiple, 22 colour format).
 * @param threadIndex gsys thread handle for the resource read.
 * @return Decoder state, freed with @ref jpeg_lib_FreeState_436B08, or NULL on error. An error keeps no memory.
 * @details Reads the whole resource into memory, parses SOI + JFIF APP0, DQT, DHT, SOF0 and SOS, and
 *          stops at the start of the entropy-coded data.
 */
jpeg_lib_state *jpeg_LoadFromResource_436520(const char       *resourceName,
                                             jpeg_load_params *params,
                                             char             *outError,
                                             int               threadIndex);

/**
 * @brief Decode the next tile into @p out.
 * @param d Decoder state from @ref jpeg_LoadFromResource_436520.
 * @param out Tile buffer (width * height pixels in the output format).
 * @return 1 after a tile was written; 0 (nothing written) only when the state already holds tileX ==
 *         imageWidth. The column wrap resets tileX to 0 after the last tile of a row, so a normal tile
 *         walk never reaches the 0 path; after the last tile the state is (tileX 0, tileY imageHeight)
 *         and a further call decodes past the image (original behaviour).
 * @details Decodes MCU rows as far as the tile needs, converts the tile to the requested output format
 *          and advances to the next tile (left to right, then top to bottom).
 */
char jpeg_lib_DecodeScanlines_43840B(jpeg_lib_state *d, uint8_t *out);

/**
 * @brief Free a decoder state and the buffers it owns.
 * @param d Decoder state (NULL frees nothing but is still passed to gsys_free).
 */
void jpeg_lib_FreeState_436B08(jpeg_lib_state *d);

#ifdef __cplusplus
}
#endif
