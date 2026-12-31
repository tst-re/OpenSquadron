/**
 * @file ijg.c
 * @brief Engine glue over the libjpeg decompression API (libjpeg-turbo).
 *
 * Faithful re-implementation of the Scoundrel engine's libjpeg integration
 * layer (IJG.C). The heavy decoder internals (Huffman / IDCT / colour) are
 * provided by the vendored real libjpeg (libjpeg.lib); only the engine's
 * custom source / error / memory managers and the lifecycle wrappers live
 * here.
 *
 * Original source file group: IJG.C.
 */

#include "ijg/ijg.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>     /* exit */
#include <string.h>

#include <jerror.h>

/*
 * Read buffer size used by the engine source manager. The fill routine
 * (ijg_fill_input_buffer_53D9CE) requests 4096 bytes per File-service read.
 */
#define IJG_INPUT_BUF_SIZE 4096

/* ---- engine service pointers (globals owned by this module) -------------- */

/*
 * jpeg_FileServicePtr_6C5C14 / jpeg_MemoryServicePtr_6C5C18: zero-initialised
 * storage (both addresses lie past the raw end of .data, so the image holds no
 * initialiser for them). Set by jpeg_SetFileService_53D900 /
 * jpeg_SetMemoryService_53DDA0.
 */
ijg_file_service   *jpeg_FileServicePtr_6C5C14;
ijg_memory_service *jpeg_MemoryServicePtr_6C5C18;

/* ---- canonical engine entry points (jpeg.c names) ----------------------- */

/* Callbacks of the File-service source manager (defined below). */
static void    ijg_init_source_53D9B3(j_decompress_ptr cinfo);
static boolean ijg_fill_input_buffer_53D9CE(j_decompress_ptr cinfo);
static void    ijg_skip_input_data_53DA85(j_decompress_ptr cinfo, long num_bytes);
static void    ijg_term_source_53DADD(j_decompress_ptr cinfo);

void jpeg_SetFileService_53D900(ijg_file_service *service)
{
    jpeg_FileServicePtr_6C5C14 = service;
}

void jpeg_SetMemoryService_53DDA0(ijg_memory_service *service)
{
    jpeg_MemoryServicePtr_6C5C18 = service;
}

void jpeg_StdioSrc_53D90D(j_decompress_ptr cinfo, void *fileHandle)
{
    ijg_source_mgr *src;

    if (cinfo->src == NULL) {
        cinfo->src = (struct jpeg_source_mgr *)(*cinfo->mem->alloc_small)(
            (j_common_ptr)cinfo, JPOOL_PERMANENT, sizeof(ijg_source_mgr));
        src = (ijg_source_mgr *)cinfo->src;
        src->buffer = (JOCTET *)(*cinfo->mem->alloc_small)(
            (j_common_ptr)cinfo, JPOOL_PERMANENT, IJG_INPUT_BUF_SIZE * sizeof(JOCTET));
    }
    src = (ijg_source_mgr *)cinfo->src;
    src->pub.init_source       = ijg_init_source_53D9B3;
    src->pub.fill_input_buffer = ijg_fill_input_buffer_53D9CE;
    src->pub.skip_input_data   = ijg_skip_input_data_53DA85;
    src->pub.resync_to_restart = jpeg_resync_to_restart; /* libjpeg default */
    src->pub.term_source       = ijg_term_source_53DADD;
    src->handle                = fileHandle;
    src->pub.bytes_in_buffer   = 0;     /* forces a fill on first demand */
    src->pub.next_input_byte   = NULL;
}

/* ---- engine error manager ----------------------------------------------- */

/*
 * error_exit: print the message, release the object, terminate the process.
 * Same as libjpeg's jerror.c error_exit; it does not return.
 * Original: ijg_error_exit_53DB7C (installed by jpeg_InitErrorMgr_53DAF0;
 * push 1 / call exit at 0x53DB9A).
 */
static void ijg_error_exit_53DB7C(j_common_ptr cinfo)
{
    (*cinfo->err->output_message)(cinfo);
    jpeg_destroy(cinfo);
    exit(1);
}

struct jpeg_error_mgr *jpeg_InitErrorMgr_53DAF0(struct jpeg_error_mgr *err)
{
    jpeg_std_error(err);
    err->error_exit = ijg_error_exit_53DB7C;
    return err;
}

/* ---- engine source manager (File service) ------------------------------- */

/*
 * init_source -- called by jpeg_read_header before the first read; sets the
 * start-of-file flag.
 * Original: ijg_init_source_53D9B3.
 */
static void ijg_init_source_53D9B3(j_decompress_ptr cinfo)
{
    ijg_source_mgr *src = (ijg_source_mgr *)cinfo->src;
    src->start_of_file = TRUE;
}

/*
 * fill_input_buffer -- read the next chunk from the engine File service.
 * Calls jpeg_FileServicePtr_6C5C14->Read (slot +8) with 4096 bytes; there is
 * no NULL check on the service pointer.
 *
 * The original tests the result unsigned (cmp var_4,0 / ja at 0x53D9FE): only
 * 0 takes the EOF path, and a negative (error) result is stored as
 * bytes_in_buffer = 0xFFFFFFFF. This port treats any result <= 0 as EOF
 * (same policy as the readgif short-read decision); 0 behaves identically.
 * Original: ijg_fill_input_buffer_53D9CE.
 */
static boolean ijg_fill_input_buffer_53D9CE(j_decompress_ptr cinfo)
{
    ijg_source_mgr *src = (ijg_source_mgr *)cinfo->src;
    int nbytes;

    nbytes = jpeg_FileServicePtr_6C5C14->Read(src->handle, src->buffer,
                                              IJG_INPUT_BUF_SIZE);

    if (nbytes <= 0) {
        if (src->start_of_file)         /* treat empty input as a fatal error */
            ERREXIT(cinfo, JERR_INPUT_EMPTY);
        WARNMS(cinfo, JWRN_JPEG_EOF);
        /* Insert a fake EOI marker so the decoder can terminate cleanly. */
        src->buffer[0] = (JOCTET)0xFF;
        src->buffer[1] = (JOCTET)JPEG_EOI;
        nbytes = 2;
    }

    src->pub.next_input_byte = src->buffer;
    src->pub.bytes_in_buffer = (size_t)nbytes;
    src->start_of_file = FALSE;
    return TRUE;
}

/*
 * skip_input_data -- skip forward in the datastream.
 * Original: ijg_skip_input_data_53DA85.
 */
static void ijg_skip_input_data_53DA85(j_decompress_ptr cinfo, long num_bytes)
{
    ijg_source_mgr *src = (ijg_source_mgr *)cinfo->src;

    if (num_bytes > 0) {
        while (num_bytes > (long)src->pub.bytes_in_buffer) {
            num_bytes -= (long)src->pub.bytes_in_buffer;
            (void)ijg_fill_input_buffer_53D9CE(cinfo);
        }
        src->pub.next_input_byte += (size_t)num_bytes;
        src->pub.bytes_in_buffer -= (size_t)num_bytes;
    }
}

/*
 * term_source -- nothing to release; the File handle is caller-owned.
 * Original: ijg_term_source_53DADD (empty body).
 */
static void ijg_term_source_53DADD(j_decompress_ptr cinfo)
{
    (void)cinfo;
}

/* ---- decompression lifecycle wrappers ----------------------------------- */

void ijg_jpeg_CreateDecompress_53D0F0(j_decompress_ptr cinfo)
{
    jpeg_create_decompress(cinfo);
}

void ijg_jpeg_destroy_decompress_53D26A(j_decompress_ptr cinfo)
{
    jpeg_destroy_decompress(cinfo);
}

int ijg_jpeg_read_header_53D28C(j_decompress_ptr cinfo, boolean require_image)
{
    return jpeg_read_header(cinfo, require_image);
}

boolean ijg_jpeg_start_decompress_53DE80(j_decompress_ptr cinfo)
{
    return jpeg_start_decompress(cinfo);
}

JDIMENSION ijg_jpeg_read_scanlines_53E10F(j_decompress_ptr cinfo,
                                     JSAMPARRAY scanlines, JDIMENSION max_lines)
{
    return jpeg_read_scanlines(cinfo, scanlines, max_lines);
}

boolean ijg_jpeg_finish_decompress_53D7E9(j_decompress_ptr cinfo)
{
    return jpeg_finish_decompress(cinfo);
}

/* ---- engine JPEG-resource decoder (jpeg_lib_* cluster) ------------------ */
/*
 * The engine's own tiled JPEG-resource decoder
 * (jpeg_LoadFromResource_436520 / jpeg_lib_DecodeScanlines_43840B /
 * jpeg_lib_FreeState_436B08 and their internals) lives in its own TU,
 * src/jpeg_decoder.c, and works on struct jpeg_lib_state (ijg.h).
 */
