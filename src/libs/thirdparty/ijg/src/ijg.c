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

/* ---- engine error manager ----------------------------------------------- */

/*
 * error_exit: keep the message and go back to the function of this module that called the library.
 * Port change: the original (ijg_error_exit_53DB7C) prints the message, destroys the object and calls exit(1).
 */
static void ijg_error_exit_53DB7C(j_common_ptr cinfo)
{
    ijg_error_mgr *err = (ijg_error_mgr *)cinfo->err;

    (*cinfo->err->format_message)(cinfo, err->message);
    longjmp(err->setjmp_buffer, 1);
}

/* Guard: a warning about damaged picture data is an error; other warnings and trace messages are ignored. */
static void ijg_EmitMessage(j_common_ptr cinfo, int msg_level)
{
    if (msg_level >= 0)
    {
        return;
    }

    switch (cinfo->err->msg_code)
    {
        case JWRN_JPEG_EOF:
        case JWRN_HIT_MARKER:
        case JWRN_HUFF_BAD_CODE:
        case JWRN_BOGUS_PROGRESSION:
        case JWRN_MUST_RESYNC:
            ijg_error_exit_53DB7C(cinfo);
            break;
        default:
            ++cinfo->err->num_warnings;
            break;
    }
}

/* Guard: the library calls this while it reads and decodes; too many scans end the picture. */
static void ijg_CheckScans(j_common_ptr cinfo)
{
    ijg_error_mgr *err = (ijg_error_mgr *)cinfo->err;

    if (((j_decompress_ptr)cinfo)->input_scan_number > IJG_MAX_SCANS)
    {
        strcpy(err->message, "Too many scans");
        longjmp(err->setjmp_buffer, 1);
    }
}

struct jpeg_error_mgr *jpeg_InitErrorMgr_53DAF0(ijg_error_mgr *err)
{
    memset(err, 0, sizeof(*err));
    jpeg_std_error(&err->pub);
    err->pub.error_exit = ijg_error_exit_53DB7C;
    err->pub.emit_message = ijg_EmitMessage;
    err->progress.progress_monitor = ijg_CheckScans;
    return &err->pub;
}

/* An error of the library ends in the function that names this macro. */
#define IJG_RETURN_ON_ERROR(cinfo)                              \
    if (setjmp(((ijg_error_mgr *)(cinfo)->err)->setjmp_buffer)) \
    {                                                           \
        return 0;                                               \
    }

int jpeg_StdioSrc_53D90D(j_decompress_ptr cinfo, void *fileHandle)
{
    ijg_source_mgr *src;

    IJG_RETURN_ON_ERROR(cinfo);

    if (cinfo->src == NULL)
    {
        src = (ijg_source_mgr *)(*cinfo->mem->alloc_small)((j_common_ptr)cinfo, JPOOL_PERMANENT, sizeof(*src));
        src->buffer = (JOCTET *)(*cinfo->mem->alloc_small)((j_common_ptr)cinfo, JPOOL_PERMANENT,
                                                           IJG_INPUT_BUF_SIZE * sizeof(JOCTET));
        cinfo->src = &src->pub;
    }
    else if (cinfo->src->init_source != ijg_init_source_53D9B3)
    {
        /* Guard: the source of a picture in memory is smaller than the one filled below. */
        ERREXIT(cinfo, JERR_BUFFER_SIZE);
    }

    src = (ijg_source_mgr *)cinfo->src;
    src->pub.init_source = ijg_init_source_53D9B3;
    src->pub.fill_input_buffer = ijg_fill_input_buffer_53D9CE;
    src->pub.skip_input_data = ijg_skip_input_data_53DA85;
    src->pub.resync_to_restart = jpeg_resync_to_restart; /* libjpeg default */
    src->pub.term_source = ijg_term_source_53DADD;
    src->handle = fileHandle;
    src->pub.bytes_in_buffer = 0; /* forces a fill on first demand */
    src->pub.next_input_byte = NULL;

    return 1;
}

int ijg_MemorySrc(j_decompress_ptr cinfo, const uint8_t *data, unsigned long size)
{
    IJG_RETURN_ON_ERROR(cinfo);
    jpeg_mem_src(cinfo, data, size);
    return 1;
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
 * fill_input_buffer -- read the next 4096 bytes from the engine File service.
 * Guard: a negative result of the service is an error; the original takes it as a size.
 * Original: ijg_fill_input_buffer_53D9CE.
 */
static boolean ijg_fill_input_buffer_53D9CE(j_decompress_ptr cinfo)
{
    ijg_source_mgr *src = (ijg_source_mgr *)cinfo->src;
    int nbytes;

    nbytes = jpeg_FileServicePtr_6C5C14->Read(src->handle, src->buffer,
                                              IJG_INPUT_BUF_SIZE);

    if (nbytes <= 0)
    {
        /* Guard: the file ends before the picture does. The original adds an end marker and goes on. */
        ERREXIT(cinfo, src->start_of_file ? JERR_INPUT_EMPTY : JWRN_JPEG_EOF);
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

int ijg_jpeg_CreateDecompress_53D0F0(j_decompress_ptr cinfo)
{
    IJG_RETURN_ON_ERROR(cinfo);
    jpeg_create_decompress(cinfo);
    cinfo->progress = &((ijg_error_mgr *)cinfo->err)->progress;
    return 1;
}

void ijg_jpeg_destroy_decompress_53D26A(j_decompress_ptr cinfo)
{
    jpeg_destroy_decompress(cinfo);
}

int ijg_jpeg_read_header_53D28C(j_decompress_ptr cinfo, boolean require_image)
{
    IJG_RETURN_ON_ERROR(cinfo);
    return jpeg_read_header(cinfo, require_image);
}

int ijg_jpeg_start_decompress_53DE80(j_decompress_ptr cinfo)
{
    IJG_RETURN_ON_ERROR(cinfo);
    return jpeg_start_decompress(cinfo);
}

JDIMENSION ijg_jpeg_read_scanlines_53E10F(j_decompress_ptr cinfo, JSAMPARRAY scanlines, JDIMENSION max_lines)
{
    IJG_RETURN_ON_ERROR(cinfo);
    return jpeg_read_scanlines(cinfo, scanlines, max_lines);
}

int ijg_jpeg_finish_decompress_53D7E9(j_decompress_ptr cinfo)
{
    IJG_RETURN_ON_ERROR(cinfo);
    return jpeg_finish_decompress(cinfo);
}

jvirt_barray_ptr *ijg_ReadCoefficients(j_decompress_ptr cinfo)
{
    IJG_RETURN_ON_ERROR(cinfo);
    return jpeg_read_coefficients(cinfo);
}

JBLOCKROW ijg_GetCoefficientRow(j_decompress_ptr cinfo, jvirt_barray_ptr coefficients, JDIMENSION row)
{
    IJG_RETURN_ON_ERROR(cinfo);
    return (*cinfo->mem->access_virt_barray)((j_common_ptr)cinfo, coefficients, row, 1, FALSE)[0];
}
