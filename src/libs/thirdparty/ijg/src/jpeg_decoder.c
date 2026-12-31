/**
 * @file jpeg_decoder.c
 * @brief JPEG pictures of DATA.DAT as tiles for textures.
 *
 * Port change: libjpeg-turbo reads the file and gives its coefficients (ijg.c). The original has a reader of its own,
 * which trusts the file. The inverse transform, the smoothing of the colors and the conversion to 15-bit color are
 * still those of the game, so the pixels are the same.
 *
 * The whole picture is decoded when it is loaded, into one plane of samples for each component. A tile is cut out of
 * the planes. All memory but that of the library comes from gsys.
 *
 * Floating point: the scaled quantization tables, the color tables and the transform are bit-exact with the original
 * only on x87 code (/arch:IA32); the expression order and the float stores follow the original.
 *
 * Original source file: jpeg.c (frontend).
 */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gsys/memory.h"
#include "gsys/resource.h"
#include "ijg/ijg.h"

/* DATA archive resource id (global game_DataResourceId_7051F0 @ 0x7051F0,
 * defined in gsys_resource_state.c); declared extern, resolved at link time
 * from gsys, so no layer edge onto the game is needed. */
extern int game_DataResourceId_7051F0;

/* --------------------------------------------------------------------------
 * Data
 * ------------------------------------------------------------------------ */

/* AAN IDCT scale factors: 1 for k = 0, sqrt(2) * cos(k * pi / 16) otherwise. */
static const double jpeg_AanScaleFactors_5BFB50[8] = {
    1.0,
    1.3870398998260498,
    1.3065630197525024,
    1.1758755445480347,
    1.0,
    0.78569495677948,
    0.5411961078643799,
    0.27589938044548035
};

/* Single-precision constants of the colour tables and the IDCT. */
static const float jpeg_Fix16Scale_5BFB90         = 65536.0f;
static const float jpeg_FixRoundHalf_5BFB94       = 0.5f;
static const float jpeg_IdctSqrt2_5BFB98          = 1.4142135f;
static const float jpeg_Idct1_847759_5BFB9C       = 1.847759f;
static const float jpeg_Idct1_082392_5BFBA0       = 1.0823922f;
static const float jpeg_IdctMinus2_613126_5BFBA4  = -2.613126f;

/* The range tables start this many entries before the value 0. */
#define JPEG_RANGE_BELOW 256
#define JPEG_RANGE_SIZE 1408

/** @brief Samples of one component. */
struct jpeg_plane
{
    uint8_t *samples; /**< Rows of whole blocks. */
    int stride;       /**< Samples of a row. */
    int size;         /**< Samples in all. */
    int h_shift;      /**< 1 when a sample covers two columns of the picture, else 0. */
    int v_shift;      /**< 1 when a sample covers two rows of the picture, else 0. */
};

/**
 * @brief Loaded picture, one gsys block.
 *
 * Port change: the state of the original's reader is not needed any more.
 */
struct jpeg_lib_state
{
    jpeg_load_params params;
    int width;
    int height;
    int component_count; /**< 1 or 3. */
    bool is_rgb;         /**< The components are red, green and blue. */
    int source_width;    /**< Columns of the picture that a tile covers. */
    int source_height;   /**< Rows of the picture that a tile covers. */
    int tile_x;          /**< Column of the next tile. */
    int tile_y;          /**< Row of the next tile. */
    struct jpeg_plane planes[3];
    uint8_t range[JPEG_RANGE_SIZE];       /**< Limits a sample to 0..255. */
    uint8_t color_range[JPEG_RANGE_SIZE]; /**< The same with 5 bits. */
    int cr_to_red[256];
    int cb_to_blue[256];
    int cr_to_green[256]; /**< 16.16 */
    int cb_to_green[256]; /**< 16.16, with the half for rounding. */
};

/* --------------------------------------------------------------------------
 * Errors
 * ------------------------------------------------------------------------ */

static bool jpeg_lib_Fail(struct jpeg_load_error *error, enum jpeg_load_result code, const char *format, ...)
{
    va_list arguments;

    error->code = code;
    va_start(arguments, format);
    vsnprintf(error->message, sizeof(error->message), format, arguments);
    va_end(arguments);

    return false;
}

/* --------------------------------------------------------------------------
 * Tables
 * ------------------------------------------------------------------------ */

/* _ftol: float -> int, truncating toward zero (crt_lib_ftol_59E130). */
static int jpeg_ftol(double x)
{
    return (int)x;
}

/** @brief Build the 8-bit range-limit table and its >> 3 copy. */
static void jpeg_lib_BuildRangeLimitTables_437AEC(jpeg_lib_state *d)
{
    uint8_t *zero = d->range + JPEG_RANGE_BELOW;

    for (int i = 0; i <= 255; ++i)
    {
        zero[i] = (uint8_t)i;
    }

    memset(zero + 256, 0xFF, 384);
    memcpy(zero + 1024, zero, 128);

    for (int i = 0; i < JPEG_RANGE_SIZE; ++i)
    {
        d->color_range[i] = d->range[i] >> 3;
    }
}

/** @brief Build the four YCbCr -> RGB lookup tables. */
static void jpeg_lib_BuildColorTables_438253(jpeg_lib_state *d)
{
    const int cr_red = jpeg_ftol(1.402f * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
    const int cb_blue = jpeg_ftol(1.772f * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
    const int cr_green = jpeg_ftol(0.71414f * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
    const int cb_green = jpeg_ftol(0.34413999f * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);

    for (int i = 0; i <= 255; ++i)
    {
        int chroma = i - 128;

        d->cr_to_red[i] = (chroma * cr_red + 0x8000) >> 16;
        d->cb_to_blue[i] = (chroma * cb_blue + 0x8000) >> 16;
        d->cr_to_green[i] = chroma * -cr_green;
        d->cb_to_green[i] = chroma * -cb_green + 0x8000;
    }
}

/**
 * @brief Scale the quantization table of a component for the transform.
 * @return False for a table with values of 16 bits.
 */
static bool jpeg_lib_ScaleQuantTable(float scaled[64], const JQUANT_TBL *table)
{
    for (int row = 0; row < 8; ++row)
    {
        for (int col = 0; col < 8; ++col)
        {
            float natural = (float)table->quantval[8 * row + col];

            /* Guard: with values of 8 bits every result of the transform fits an int, whatever the coefficients are. */
            if (table->quantval[8 * row + col] > 255)
            {
                return false;
            }

            scaled[8 * row + col] =
                (float)(natural * jpeg_AanScaleFactors_5BFB50[row] * jpeg_AanScaleFactors_5BFB50[col]);
        }
    }

    return true;
}

/* --------------------------------------------------------------------------
 * jpeg_lib_IdctFloat_439A27
 * ------------------------------------------------------------------------ */
/** @brief Dequantise, inverse-transform (AAN float IDCT) and range-limit one block into a plane.
 *  Original: jpeg.c */
static void jpeg_lib_IdctFloat_439A27(const jpeg_lib_state *d, const float *quant, const JCOEF *coef, uint8_t *out,
                                      int stride)
{
    double tmp12Ext, tmp12ExtR;
    int out0, out7, out1, out6, out2, out5, out4, out3;
    float dcval;
    float tmp5b, tmp4b;
    float tmp0, tmp1, tmp2, tmp3;
    float tmp0b, tmp1b, tmp2b, tmp3b;
    float tmp0r, tmp1r, tmp2r, tmp3r, tmp4r, tmp5r;
    int ctr;
    unsigned int rowIdx;
    float workspace[64];
    float *wsPtr;
    const float *quantPtr;
    const uint8_t *rangeLimit;
    uint8_t *outPtr;
    float z10, z11, z12, z13, z5;
    float tmp4, tmp5, tmp6, tmp7;
    float tmp10, tmp11, tmp12, tmp13;

    quantPtr = quant;
    wsPtr = workspace;
    rangeLimit = d->range + JPEG_RANGE_BELOW + 128;

    /* ---- pass 1: columns ---- */
    for (ctr = 8; ctr; --ctr) {
        if (coef[8] || coef[16] || coef[24] || coef[32] || coef[40] || coef[48] || coef[56]) {
            tmp0 = coef[0]  * quantPtr[0];
            tmp1 = coef[16] * quantPtr[16];
            tmp2 = coef[32] * quantPtr[32];
            tmp3 = coef[48] * quantPtr[48];
            tmp10 = tmp0 + tmp2;
            tmp11 = tmp0 - tmp2;
            tmp13 = tmp1 + tmp3;
            tmp12 = (float)((tmp1 - tmp3) * jpeg_IdctSqrt2_5BFB98 - tmp13);
            tmp0b = tmp10 + tmp13;
            tmp3b = tmp10 - tmp13;
            tmp1b = tmp11 + tmp12;
            tmp2b = tmp11 - tmp12;
            tmp4 = coef[8]  * quantPtr[8];
            tmp5 = coef[24] * quantPtr[24];
            tmp6 = coef[40] * quantPtr[40];
            tmp7 = coef[56] * quantPtr[56];
            z13 = tmp6 + tmp5;
            z10 = tmp6 - tmp5;
            z11 = tmp4 + tmp7;
            z12 = tmp4 - tmp7;
            tmp7 = z11 + z13;
            tmp11 = (float)((z11 - z13) * jpeg_IdctSqrt2_5BFB98);
            z5 = (float)((z10 + z12) * jpeg_Idct1_847759_5BFB9C);
            tmp10 = (float)(jpeg_Idct1_082392_5BFBA0 * z12 - z5);
            tmp12Ext = jpeg_IdctMinus2_613126_5BFBA4 * z10 + z5;
            tmp12 = (float)tmp12Ext;
            tmp6 = (float)(tmp12Ext - tmp7);
            tmp5b = tmp11 - tmp6;
            tmp4b = tmp10 + tmp5b;
            wsPtr[0]  = tmp0b + tmp7;
            wsPtr[56] = tmp0b - tmp7;
            wsPtr[8]  = tmp1b + tmp6;
            wsPtr[48] = tmp1b - tmp6;
            wsPtr[16] = tmp2b + tmp5b;
            wsPtr[40] = tmp2b - tmp5b;
            wsPtr[32] = tmp3b + tmp4b;
            wsPtr[24] = tmp3b - tmp4b;
            ++coef;
            ++quantPtr;
            ++wsPtr;
        } else {
            dcval = coef[0] * quantPtr[0];
            wsPtr[56] = dcval;
            wsPtr[48] = dcval;
            wsPtr[40] = dcval;
            wsPtr[32] = dcval;
            wsPtr[24] = dcval;
            wsPtr[16] = dcval;
            wsPtr[8]  = dcval;
            wsPtr[0]  = dcval;
            ++coef;
            ++quantPtr;
            ++wsPtr;
        }
    }

    /* ---- pass 2: rows, range-limit, store ---- */
    wsPtr = workspace;
    for (rowIdx = 0; rowIdx < 8; ++rowIdx) {
        outPtr = out + stride * (int)rowIdx;
        tmp10 = wsPtr[0] + wsPtr[4];
        tmp11 = wsPtr[0] - wsPtr[4];
        tmp13 = wsPtr[2] + wsPtr[6];
        tmp12 = (float)((wsPtr[2] - wsPtr[6]) * jpeg_IdctSqrt2_5BFB98 - tmp13);
        tmp0r = tmp10 + tmp13;
        tmp3r = tmp10 - tmp13;
        tmp1r = tmp11 + tmp12;
        tmp2r = tmp11 - tmp12;
        z13 = wsPtr[5] + wsPtr[3];
        z10 = wsPtr[5] - wsPtr[3];
        z11 = wsPtr[1] + wsPtr[7];
        z12 = wsPtr[1] - wsPtr[7];
        tmp7 = z11 + z13;
        tmp11 = (float)((z11 - z13) * jpeg_IdctSqrt2_5BFB98);
        z5 = (float)((z10 + z12) * jpeg_Idct1_847759_5BFB9C);
        tmp10 = (float)(jpeg_Idct1_082392_5BFBA0 * z12 - z5);
        tmp12ExtR = jpeg_IdctMinus2_613126_5BFBA4 * z10 + z5;
        tmp12 = (float)tmp12ExtR;
        tmp6 = (float)(tmp12ExtR - tmp7);
        tmp5r = tmp11 - tmp6;
        tmp4r = tmp10 + tmp5r;
        out0 = jpeg_ftol(tmp0r + tmp7);
        outPtr[0] = rangeLimit[((out0 + 4) >> 3) & 0x3FF];
        out7 = jpeg_ftol(tmp0r - tmp7);
        outPtr[7] = rangeLimit[((out7 + 4) >> 3) & 0x3FF];
        out1 = jpeg_ftol(tmp1r + tmp6);
        outPtr[1] = rangeLimit[((out1 + 4) >> 3) & 0x3FF];
        out6 = jpeg_ftol(tmp1r - tmp6);
        outPtr[6] = rangeLimit[((out6 + 4) >> 3) & 0x3FF];
        out2 = jpeg_ftol(tmp2r + tmp5r);
        outPtr[2] = rangeLimit[((out2 + 4) >> 3) & 0x3FF];
        out5 = jpeg_ftol(tmp2r - tmp5r);
        outPtr[5] = rangeLimit[((out5 + 4) >> 3) & 0x3FF];
        out4 = jpeg_ftol(tmp3r + tmp4r);
        outPtr[4] = rangeLimit[((out4 + 4) >> 3) & 0x3FF];
        out3 = jpeg_ftol(tmp3r - tmp4r);
        outPtr[3] = rangeLimit[((out3 + 4) >> 3) & 0x3FF];
        wsPtr += 8;
    }
    (void)tmp12;
}

/* --------------------------------------------------------------------------
 * Loading
 * ------------------------------------------------------------------------ */

/** Checks what the caller asks for. */
static bool jpeg_lib_CheckParams(const jpeg_load_params *params, struct jpeg_load_error *error)
{
    if (params->format != JPEG_FORMAT_RGB555 && params->format != JPEG_FORMAT_GREY8)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PARAMETER, "unknown pixel format %d", params->format);
    }

    if (params->width == 0 || params->height == 0 || (params->view_width == 0) != (params->view_height == 0))
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PARAMETER, "bad tile size");
    }

    return true;
}

/** Guard: takes the size of the picture and checks it against the tiles. The original walks out of a picture without
    whole tiles. */
static bool jpeg_lib_CheckSize(jpeg_lib_state *d, const struct jpeg_decompress_struct *cinfo,
                               struct jpeg_load_error *error)
{
    if (cinfo->image_width > JPEG_MAX_PICTURE_SIDE || cinfo->image_height > JPEG_MAX_PICTURE_SIDE)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_SIZE, "%u x %u pixels, at most %d x %d are supported",
                             cinfo->image_width, cinfo->image_height, JPEG_MAX_PICTURE_SIDE, JPEG_MAX_PICTURE_SIDE);
    }

    d->width = (int)cinfo->image_width;
    d->height = (int)cinfo->image_height;
    d->source_width = d->params.width;
    d->source_height = d->params.height;

    if (d->params.view_width != 0)
    {
        d->source_width = d->params.width * d->width / d->params.view_width;
        d->source_height = d->params.height * d->height / d->params.view_height;

        if (d->params.width * d->width % d->params.view_width != 0 ||
            d->params.height * d->height % d->params.view_height != 0)
        {
            d->source_width = 0;
        }
    }

    if (d->source_width == 0 || d->source_height == 0 || d->width % d->source_width != 0 ||
        d->height % d->source_height != 0)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_SIZE, "%d x %d pixels do not divide into whole tiles", d->width,
                             d->height);
    }

    return true;
}

/** Guard: checks colors and sampling. The original counts on YCbCr or grey with factors that fit its buffers. */
static bool jpeg_lib_CheckComponents(jpeg_lib_state *d, const struct jpeg_decompress_struct *cinfo,
                                     struct jpeg_load_error *error)
{
    const jpeg_component_info *info = cinfo->comp_info;

    d->is_rgb = cinfo->jpeg_color_space == JCS_RGB;
    d->component_count = cinfo->num_components;

    if (cinfo->data_precision != 8)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "samples with %d bits are not supported",
                             cinfo->data_precision);
    }

    if (cinfo->jpeg_color_space != JCS_GRAYSCALE && cinfo->jpeg_color_space != JCS_YCbCr && !d->is_rgb)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE,
                             "only pictures in color (YCbCr or RGB) or grey are supported");
    }

    if (d->is_rgb && d->params.format == JPEG_FORMAT_GREY8)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "a picture in RGB cannot be used for transparency");
    }

    /* A single component fills the picture, whatever its factors are. */
    for (int i = 0; d->component_count > 1 && i < d->component_count; ++i)
    {
        int h = cinfo->max_h_samp_factor / info[i].h_samp_factor;
        int v = cinfo->max_v_samp_factor / info[i].v_samp_factor;

        if (cinfo->max_h_samp_factor > 2 || cinfo->max_v_samp_factor > 2 || (i == 0 && (h != 1 || v != 1)))
        {
            return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "unsupported sampling of the colors");
        }

        d->planes[i].h_shift = h - 1;
        d->planes[i].v_shift = v - 1;
    }

    return true;
}

/** Decodes all blocks of a component into its plane. */
static bool jpeg_lib_DecodePlane(jpeg_lib_state *d, struct jpeg_decompress_struct *cinfo, int index,
                                 jvirt_barray_ptr coefficients, struct jpeg_load_error *error)
{
    const jpeg_component_info *info = &cinfo->comp_info[index];
    struct jpeg_plane *plane = &d->planes[index];
    float quant[64];

    /* Guard: a progressive picture may leave out a component. */
    if (info->quant_table == NULL)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "a color of the picture has no data");
    }

    if (!jpeg_lib_ScaleQuantTable(quant, info->quant_table))
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "quantization tables with 16 bits are not supported");
    }

    plane->stride = 8 * (int)info->width_in_blocks;
    plane->size = plane->stride * 8 * (int)info->height_in_blocks;
    plane->samples = gsys_Malloc_5846F0((unsigned int)plane->size, 0);

    if (plane->samples == NULL)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_NO_MEMORY, "out of memory");
    }

    for (int row = 0; row < (int)info->height_in_blocks; ++row)
    {
        JBLOCKROW blocks = ijg_GetCoefficientRow(cinfo, coefficients, (JDIMENSION)row);

        if (blocks == NULL)
        {
            return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "%s", ((ijg_error_mgr *)cinfo->err)->message);
        }

        for (int col = 0; col < (int)info->width_in_blocks; ++col)
        {
            jpeg_lib_IdctFloat_439A27(d, quant, blocks[col], plane->samples + 8 * (row * plane->stride + col),
                                      plane->stride);
        }
    }

    return true;
}

/** Reads the picture with the library and decodes its planes. */
static bool jpeg_lib_DecodePicture(jpeg_lib_state *d, struct jpeg_decompress_struct *cinfo, const void *data, int size,
                                   struct jpeg_load_error *error)
{
    jvirt_barray_ptr *coefficients;

    if (!ijg_jpeg_CreateDecompress_53D0F0(cinfo) || !ijg_MemorySrc(cinfo, data, (unsigned long)size) ||
        !ijg_jpeg_read_header_53D28C(cinfo, TRUE))
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "%s", ((ijg_error_mgr *)cinfo->err)->message);
    }

    if (!jpeg_lib_CheckSize(d, cinfo, error) || !jpeg_lib_CheckComponents(d, cinfo, error))
    {
        return false;
    }

    coefficients = ijg_ReadCoefficients(cinfo);

    if (coefficients == NULL)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "%s", ((ijg_error_mgr *)cinfo->err)->message);
    }

    for (int i = 0; i < d->component_count; ++i)
    {
        if (!jpeg_lib_DecodePlane(d, cinfo, i, coefficients[i], error))
        {
            return false;
        }
    }

    return true;
}

/** Loads the file and decodes it. */
static bool jpeg_lib_LoadPicture(jpeg_lib_state *d, const char *resource_name, struct jpeg_load_error *error,
                                 int thread_index)
{
    struct jpeg_decompress_struct cinfo;
    ijg_error_mgr error_manager;
    void *data;
    int size;
    bool result;

    if (!jpeg_lib_CheckParams(&d->params, error))
    {
        return false;
    }

    switch (gsys_LoadFile(thread_index, game_DataResourceId_7051F0, resource_name, 0, &data, &size))
    {
        case GSYS_LOAD_FILE_OK:
            break;
        case GSYS_LOAD_FILE_NOT_FOUND:
        case GSYS_LOAD_FILE_EMPTY:
            return jpeg_lib_Fail(error, JPEG_LOAD_NOT_FOUND, "the file is missing or empty");
        case GSYS_LOAD_FILE_NO_MEMORY:
            return jpeg_lib_Fail(error, JPEG_LOAD_NO_MEMORY, "out of memory");
        default:
            return jpeg_lib_Fail(error, JPEG_LOAD_READ_FAILED, "the file cannot be read");
    }

    jpeg_lib_BuildRangeLimitTables_437AEC(d);
    jpeg_lib_BuildColorTables_438253(d);
    cinfo.err = jpeg_InitErrorMgr_53DAF0(&error_manager);
    result = jpeg_lib_DecodePicture(d, &cinfo, data, size, error);
    ijg_jpeg_destroy_decompress_53D26A(&cinfo);
    gsys_free_584960(data);

    return result;
}

jpeg_lib_state *jpeg_LoadFromResource_436520(const char *resource_name, const jpeg_load_params *params,
                                             struct jpeg_load_error *error, int thread_index)
{
    jpeg_lib_state *d = gsys_Malloc_5846F0(sizeof(*d), 0);

    error->code = JPEG_LOAD_OK;
    error->message[0] = '\0';

    if (d == NULL)
    {
        (void)jpeg_lib_Fail(error, JPEG_LOAD_NO_MEMORY, "out of memory");
        return NULL;
    }

    memset(d, 0, sizeof(*d));
    d->params = *params;

    if (!jpeg_lib_LoadPicture(d, resource_name, error, thread_index))
    {
        jpeg_lib_FreeState_436B08(d);
        return NULL;
    }

    return d;
}

void jpeg_lib_FreeState_436B08(jpeg_lib_state *d)
{
    if (d == NULL)
    {
        return;
    }

    for (int i = 0; i < 3; ++i)
    {
        if (d->planes[i].samples != NULL)
        {
            gsys_free_584960(d->planes[i].samples);
        }
    }

    gsys_free_584960(d);
}

void jpeg_lib_GetSize(const jpeg_lib_state *d, int *width, int *height)
{
    *width = d->width;
    *height = d->height;
}

/* --------------------------------------------------------------------------
 * Tiles
 * ------------------------------------------------------------------------ */

/** Copies the brightness of a tile. */
static void jpeg_lib_CopyGreyTile(const jpeg_lib_state *d, uint8_t *out)
{
    const struct jpeg_plane *plane = &d->planes[0];

    for (int row = 0; row < d->params.height; ++row)
    {
        for (int col = 0; col < d->params.width; ++col)
        {
            int x = col;
            int y = row;

            if (d->params.view_width != 0)
            {
                x = d->width * col / d->params.view_width;
                y = d->height * row / d->params.view_height;
            }

            *out++ = plane->samples[plane->stride * (d->tile_y + y) + d->tile_x + x];
        }
    }
}

/** Index of a neighboring sample, or the sample itself at both ends of the plane. */
static int jpeg_lib_Neighbor(const struct jpeg_plane *plane, int index, int step)
{
    /* Guard: the original reads one sample past the buffer for the last pixel of some rows, and before it when a view
       makes the picture larger. */
    return (unsigned int)(index + step) < (unsigned int)plane->size ? index + step : index;
}

/**
 * Color sample with those beside and above or below it: 10, 3 and 3 parts of 16.
 *
 * As in the original the last column takes the first sample of the next row, and only the columns 0 and tile width - 1
 * have no neighbor beside them.
 */
static int jpeg_lib_SmoothColor(const struct jpeg_plane *plane, int x, int y, int step_x, int step_y)
{
    int index = plane->stride * (y >> plane->v_shift) + (x >> plane->h_shift);
    int beside = jpeg_lib_Neighbor(plane, index, step_x);
    int corner = jpeg_lib_Neighbor(plane, beside, plane->stride * step_y);

    return (10 * plane->samples[index] + 3 * plane->samples[beside] + 3 * plane->samples[corner]) >> 4;
}

/** Pixel of a picture in YCbCr. */
static uint16_t jpeg_lib_ConvertYcc(const jpeg_lib_state *d, int x, int y, int step_x, int step_y)
{
    const uint8_t *range = d->color_range + JPEG_RANGE_BELOW;
    int brightness = d->planes[0].samples[d->planes[0].stride * y + x];
    int cb = jpeg_lib_SmoothColor(&d->planes[1], x, y, step_x, step_y);
    int cr = jpeg_lib_SmoothColor(&d->planes[2], x, y, step_x, step_y);
    int red = range[d->cr_to_red[cr] + brightness];
    int green = range[((d->cr_to_green[cr] + d->cb_to_green[cb]) >> 16) + brightness];
    int blue = range[d->cb_to_blue[cb] + brightness];

    return (uint16_t)(red << 10 | green << 5 | blue);
}

/** Pixel of a picture in grey or RGB. */
static uint16_t jpeg_lib_ConvertPlain(const jpeg_lib_state *d, int x, int y)
{
    int color[3];

    for (int i = 0; i < 3; ++i)
    {
        const struct jpeg_plane *plane = &d->planes[d->is_rgb ? i : 0];

        color[i] = plane->samples[plane->stride * (y >> plane->v_shift) + (x >> plane->h_shift)] >> 3;
    }

    return (uint16_t)(color[0] << 10 | color[1] << 5 | color[2]);
}

/** Neighbor to take for a row or column of a tile: none at its edges, else in turn the one before and behind. */
static int jpeg_lib_NeighborStep(int position, int size)
{
    if (position == 0 || position == size - 1)
    {
        return 0;
    }

    return position & 1 ? 1 : -1;
}

/** Converts a tile to x1R5G5B5. */
static void jpeg_lib_ConvertColorTile(const jpeg_lib_state *d, uint8_t *out)
{
    const bool is_ycc = d->component_count == 3 && !d->is_rgb;

    for (int row = 0; row < d->params.height; ++row)
    {
        int step_y = jpeg_lib_NeighborStep(row, d->params.height);
        int y = d->tile_y + (d->params.view_height != 0 ? d->height * row / d->params.view_height : row);

        for (int col = 0; col < d->params.width; ++col)
        {
            int x = d->tile_x + (d->params.view_width != 0 ? d->width * col / d->params.view_width : col);
            uint16_t pixel;

            if (is_ycc)
            {
                pixel = jpeg_lib_ConvertYcc(d, x, y, jpeg_lib_NeighborStep(x, d->params.width), step_y);
            }
            else
            {
                pixel = jpeg_lib_ConvertPlain(d, x, y);
            }

            memcpy(out, &pixel, sizeof(pixel));
            out += sizeof(pixel);
        }
    }
}

char jpeg_lib_DecodeScanlines_43840B(jpeg_lib_state *d, uint8_t *out)
{
    const int pixel_size = d->params.format == JPEG_FORMAT_RGB555 ? 2 : 1;

    /* Guard: the original decodes what lies behind the picture. Two pilots of the game have one tile less than their
       frame. */
    if (d->tile_y >= d->height)
    {
        memset(out, 0, (size_t)(pixel_size * d->params.width * d->params.height));
        return 0;
    }

    if (d->params.format == JPEG_FORMAT_RGB555)
    {
        jpeg_lib_ConvertColorTile(d, out);
    }
    else
    {
        jpeg_lib_CopyGreyTile(d, out);
    }

    d->tile_x += d->source_width;

    if (d->tile_x >= d->width)
    {
        d->tile_x = 0;
        d->tile_y += d->source_height;
    }

    return 1;
}
