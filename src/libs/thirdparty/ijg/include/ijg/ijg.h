#pragma once

/**
 * @file ijg.h
 * @brief Engine glue over the libjpeg decompression API (libjpeg-turbo).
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
 *   - installs an error manager (@ref jpeg_InitErrorMgr_53DAF0) that brings
 *     every error of the library back to the caller of these functions;
 *   - reads from memory as well (@ref ijg_MemorySrc);
 *   - records an optional engine Memory service;
 *   - declares the loader for the JPEG pictures of DATA.DAT
 *     (@ref jpeg_LoadFromResource_436520 in jpeg_decoder.c).
 *
 * Port change: the library is libjpeg-turbo with the interface of version 6b
 * (linked as @c libjpeg.lib); the original game linked IJG libjpeg 6b. The
 * sizes of the library's structures are those of its headers, not the 464
 * bytes of the original's @c jpeg_decompress_struct.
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
 * @brief Most scans a picture may have; more are an error.
 *
 * Guard: a small file can name so many scans of a large picture that reading it takes minutes. Image programs write
 * about ten.
 */
#define IJG_MAX_SCANS 100

/**
 * @brief Error manager of one decompression object. It has to live as long as the object.
 *
 * Every function below that takes the object sets @c setjmp_buffer itself, and an error of the library ends in that
 * function, which returns 0. So the caller needs no @c setjmp, but must not call functions of libjpeg directly, except
 * for reading fields. After an error the only useful call is @ref ijg_jpeg_destroy_decompress_53D26A.
 *
 * Port change: the original shares one error manager between all readers and ends the process with @c exit(1).
 *
 * Original: readjpeg_error_mgr (storage readjpeg_ErrorMgr_6C52D0).
 */
typedef struct ijg_error_mgr {
    struct jpeg_error_mgr pub;         /**< Public fields, must be first. */
    jmp_buf setjmp_buffer;             /**< Where an error goes; valid inside the functions of this module. */
    struct jpeg_progress_mgr progress; /**< Counts the scans (@ref IJG_MAX_SCANS). */
    char message[JMSG_LENGTH_MAX];     /**< Text of the error, empty without one. */
} ijg_error_mgr;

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
 * @brief Prepare the error manager of a decompression object.
 * @param err Error-manager storage, used by one object only.
 * @return The value for @c cinfo->err.
 * @details Damaged picture data is an error too: the end of the file before the end of the picture, wrong codes, missing
 *          parts. The library itself only warns there and fills the rest of the picture with grey. Its other warnings
 *          (unused bytes between two segments, an unknown JFIF version) are ignored.
 */
struct jpeg_error_mgr *jpeg_InitErrorMgr_53DAF0(ijg_error_mgr *err);

/* ---- decompression lifecycle wrappers ----------------------------------- */

/**
 * @brief Initialise a decompression object (jpeg_create_decompress).
 * @param cinfo Decompression object whose @c err comes from @ref jpeg_InitErrorMgr_53DAF0.
 * @return 1, or 0 on an error. The object has to be destroyed in both cases.
 */
int ijg_jpeg_CreateDecompress_53D0F0(j_decompress_ptr cinfo);

/**
 * @brief Release a decompression object (jpeg_destroy_decompress).
 * @param cinfo Decompression object, in any state after @ref ijg_jpeg_CreateDecompress_53D0F0. A second call does
 *        nothing.
 */
void ijg_jpeg_destroy_decompress_53D26A(j_decompress_ptr cinfo);

/**
 * @brief Read from a file of the File service.
 * @param cinfo Decompression object.
 * @param fileHandle File-service handle, stays with the caller and has to be open until the picture is read.
 * @return 1, or 0 on an error.
 * @details On the first call for @p cinfo (cinfo->src NULL) the source manager and its 4096-byte read buffer are
 *          allocated from the object's JPOOL_PERMANENT pool; later calls reuse both. An object that reads from memory
 *          cannot change to a file, that is an error.
 */
int jpeg_StdioSrc_53D90D(j_decompress_ptr cinfo, void *fileHandle);

/**
 * @brief Read from memory (jpeg_mem_src).
 * @param cinfo Decompression object without a source.
 * @param data Whole file, stays with the caller and has to be valid until the picture is read.
 * @param size Size of @p data in bytes; 0 is an error.
 * @return 1, or 0 on an error.
 */
int ijg_MemorySrc(j_decompress_ptr cinfo, const uint8_t *data, unsigned long size);

/**
 * @brief Read and parse the JPEG datastream header (jpeg_read_header).
 * @param cinfo Decompression object with a source.
 * @param require_image Nonzero -- a tables-only stream is an error.
 * @return @c JPEG_HEADER_OK (1), @c JPEG_HEADER_TABLES_ONLY (2), or 0 on an error.
 */
int ijg_jpeg_read_header_53D28C(j_decompress_ptr cinfo, boolean require_image);

/**
 * @brief Begin output of a decompression cycle (jpeg_start_decompress).
 * @param cinfo Decompression object.
 * @return 1, or 0 on an error.
 */
int ijg_jpeg_start_decompress_53DE80(j_decompress_ptr cinfo);

/**
 * @brief Read decoded scanlines (jpeg_read_scanlines).
 * @param cinfo Decompression object.
 * @param scanlines Output row-pointer array.
 * @param max_lines Maximum number of rows to produce this call.
 * @return Number of rows produced, or 0 on an error.
 */
JDIMENSION ijg_jpeg_read_scanlines_53E10F(j_decompress_ptr cinfo, JSAMPARRAY scanlines, JDIMENSION max_lines);

/**
 * @brief Finish a decompression cycle (jpeg_finish_decompress).
 * @param cinfo Decompression object.
 * @return 1, or 0 on an error.
 * @details Reads up to the end marker, so a file that ends right behind the picture data fails here.
 */
int ijg_jpeg_finish_decompress_53D7E9(j_decompress_ptr cinfo);

/**
 * @brief Read the coefficients of the whole picture (jpeg_read_coefficients).
 * @param cinfo Decompression object after @ref ijg_jpeg_read_header_53D28C.
 * @return One array for each component, owned by the object; NULL on an error.
 * @details Takes the place of start, scanlines and finish. Reads up to the end marker.
 */
jvirt_barray_ptr *ijg_ReadCoefficients(j_decompress_ptr cinfo);

/**
 * @brief Row of blocks of a component.
 * @param cinfo Decompression object.
 * @param coefficients Array of the component from @ref ijg_ReadCoefficients.
 * @param row Row, less than @c height_in_blocks of the component.
 * @return @c width_in_blocks blocks of 64 coefficients in natural order, valid until the next call; NULL on an error.
 */
JBLOCKROW ijg_GetCoefficientRow(j_decompress_ptr cinfo, jvirt_barray_ptr coefficients, JDIMENSION row);

/* ---- JPEG pictures of DATA.DAT (jpeg_decoder.c) -------------------------- */

/** @brief Pixel formats of a tile, the numbers are those of the textures. */
enum jpeg_format
{
    JPEG_FORMAT_RGB555 = 2, /**< x1R5G5B5, 2 bytes. */
    JPEG_FORMAT_GREY8 = 5   /**< Brightness, 1 byte. */
};

/**
 * @brief Largest width and height of a picture in pixels.
 *
 * Guard: the screen has 640 x 480, and each tile needs one of 2048 materials. 1024 x 1024 pixels take 512 of them with
 * tiles of 64 x 32, and at most 3 MB of the heap of gsys. While it loads, the library takes twice as much of its own.
 */
#define JPEG_MAX_PICTURE_SIDE 1024

/** @brief What a tile looks like. */
typedef struct jpeg_load_params
{
    uint16_t width;       /**< Width of a tile in pixels. */
    uint16_t height;      /**< Height of a tile in pixels. */
    int format;           /**< enum jpeg_format */
    uint16_t view_width;  /**< Width the whole picture is scaled to, 0 = not scaled. */
    uint16_t view_height; /**< Height the whole picture is scaled to, 0 = not scaled. */
} jpeg_load_params;

/** @brief Results of @ref jpeg_LoadFromResource_436520. */
enum jpeg_load_result
{
    JPEG_LOAD_OK,
    JPEG_LOAD_NOT_FOUND,     /**< No such file, or it is empty. */
    JPEG_LOAD_READ_FAILED,   /**< The file cannot be read. */
    JPEG_LOAD_NO_MEMORY,     /**< The heap of gsys is full. (The library reports its own as JPEG_LOAD_BAD_PICTURE.) */
    JPEG_LOAD_BAD_PICTURE,   /**< No JPEG, damaged, or of a kind that is not supported. */
    JPEG_LOAD_BAD_SIZE,      /**< Too large, or does not divide into whole tiles. */
    JPEG_LOAD_BAD_PARAMETER, /**< @ref jpeg_load_params are wrong. */
};

/** @brief Why a picture could not be loaded. */
struct jpeg_load_error
{
    enum jpeg_load_result code;
    char message[JMSG_LENGTH_MAX]; /**< Reason in words, for the log. */
};

/** @brief Loaded picture. */
typedef struct jpeg_lib_state jpeg_lib_state;

/**
 * @brief Load a JPEG picture of DATA.DAT and decode it.
 * @param resource_name Path inside the DATA archive ("backdrop/<name>").
 * @param params Tiles to make of it.
 * @param error Receives the result, with the reason in words on an error.
 * @param thread_index gsys thread handle for the resource read.
 * @return The picture, freed with @ref jpeg_lib_FreeState_436B08, or NULL on an error. An error keeps no memory.
 * @details Takes pictures in YCbCr, RGB (not for @ref JPEG_FORMAT_GREY8) and grey, baseline and progressive, with
 *          sampling factors of 1 and 2. The size has to divide into whole tiles; with a view the tile covers
 *          width * picture width / view width columns.
 */
jpeg_lib_state *jpeg_LoadFromResource_436520(const char *resource_name, const jpeg_load_params *params,
                                             struct jpeg_load_error *error, int thread_index);

/**
 * @brief Write the next tile, from left to right and top to bottom.
 * @param d Picture.
 * @param out Tile buffer, width * height pixels.
 * @return 1, or 0 below the picture: the tile is then black.
 */
char jpeg_lib_DecodeScanlines_43840B(jpeg_lib_state *d, uint8_t *out);

/**
 * @brief Size of a picture in pixels.
 * @param d Picture.
 * @param width Receives the width.
 * @param height Receives the height.
 */
void jpeg_lib_GetSize(const jpeg_lib_state *d, int *width, int *height);

/**
 * @brief Free a picture.
 * @param d Picture or NULL.
 */
void jpeg_lib_FreeState_436B08(jpeg_lib_state *d);

#ifdef __cplusplus
}
#endif
