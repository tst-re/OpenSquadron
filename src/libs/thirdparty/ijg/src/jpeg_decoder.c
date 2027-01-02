/**
 * @file jpeg_decoder.c
 * @brief JPEG pictures of DATA.DAT as tiles for textures.
 *
 * Port change: libjpeg-turbo decodes the pictures (ijg.c), and a tile keeps 8 bits for each color. The original has a
 * decoder of its own, which trusts the file, smooths the colors inside each tile and cuts them to 5 bits.
 *
 * The whole picture is decoded when it is loaded. A tile is cut out of it. All memory but that of the library comes
 * from gsys.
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

/**
 * @brief Loaded picture, one gsys block.
 *
 * Port change: the state of the original's decoder is not needed any more.
 */
struct jpeg_lib_state
{
    jpeg_load_params params;
    int width;
    int height;
    int pixel_size;    /**< Bytes of a pixel: 3 in color, 1 in grey. */
    int source_width;  /**< Columns of the picture that a tile covers. */
    int source_height; /**< Rows of the picture that a tile covers. */
    int tile_x;        /**< Column of the next tile. */
    int tile_y;        /**< Row of the next tile. */
    uint8_t *pixels;   /**< The picture, rows without gaps. */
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
 * Loading
 * ------------------------------------------------------------------------ */

/** Checks what the caller asks for. */
static bool jpeg_lib_CheckParams(const jpeg_load_params *params, struct jpeg_load_error *error)
{
    if (params->format != JPEG_FORMAT_RGB24 && params->format != JPEG_FORMAT_GREY8)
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

/** Guard: refuses what the library does not turn into RGB or grey. The original counts on YCbCr or grey. */
static bool jpeg_lib_CheckColors(const struct jpeg_decompress_struct *cinfo, struct jpeg_load_error *error)
{
    if (cinfo->data_precision != 8)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "samples with %d bits are not supported",
                             cinfo->data_precision);
    }

    if (cinfo->jpeg_color_space != JCS_GRAYSCALE && cinfo->jpeg_color_space != JCS_YCbCr &&
        cinfo->jpeg_color_space != JCS_RGB)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE,
                             "only pictures in color (YCbCr or RGB) or grey are supported");
    }

    return true;
}

/** Takes over the message of the library. */
static bool jpeg_lib_FailInLibrary(struct jpeg_load_error *error, const struct jpeg_decompress_struct *cinfo)
{
    return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "%s", ((const ijg_error_mgr *)cinfo->err)->message);
}

/** Decodes all rows of the picture. */
static bool jpeg_lib_ReadPixels(jpeg_lib_state *d, struct jpeg_decompress_struct *cinfo, struct jpeg_load_error *error)
{
    const int stride = d->width * d->pixel_size;

    if (!ijg_jpeg_start_decompress_53DE80(cinfo))
    {
        return jpeg_lib_FailInLibrary(error, cinfo);
    }

    d->pixels = gsys_Malloc_5846F0((unsigned int)(stride * d->height), 0);

    if (d->pixels == NULL)
    {
        return jpeg_lib_Fail(error, JPEG_LOAD_NO_MEMORY, "out of memory");
    }

    while (cinfo->output_scanline < cinfo->output_height)
    {
        JSAMPROW row = d->pixels + stride * (int)cinfo->output_scanline;

        if (ijg_jpeg_read_scanlines_53E10F(cinfo, &row, 1) == 0)
        {
            return jpeg_lib_FailInLibrary(error, cinfo);
        }
    }

    /* Guard: a progressive picture may leave out a component; the library takes the middle value for it. */
    for (int i = 0; i < cinfo->num_components; ++i)
    {
        if (cinfo->comp_info[i].quant_table == NULL)
        {
            return jpeg_lib_Fail(error, JPEG_LOAD_BAD_PICTURE, "a color of the picture has no data");
        }
    }

    return ijg_jpeg_finish_decompress_53D7E9(cinfo) ? true : jpeg_lib_FailInLibrary(error, cinfo);
}

/** Reads the picture with the library. */
static bool jpeg_lib_DecodePicture(jpeg_lib_state *d, struct jpeg_decompress_struct *cinfo, const void *data, int size,
                                   struct jpeg_load_error *error)
{
    if (!ijg_jpeg_CreateDecompress_53D0F0(cinfo) || !ijg_MemorySrc(cinfo, data, (unsigned long)size) ||
        !ijg_jpeg_read_header_53D28C(cinfo, TRUE))
    {
        return jpeg_lib_FailInLibrary(error, cinfo);
    }

    if (!jpeg_lib_CheckSize(d, cinfo, error) || !jpeg_lib_CheckColors(cinfo, error))
    {
        return false;
    }

    cinfo->out_color_space = d->params.format == JPEG_FORMAT_RGB24 ? JCS_RGB : JCS_GRAYSCALE;

    return jpeg_lib_ReadPixels(d, cinfo, error);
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
    d->pixel_size = params->format == JPEG_FORMAT_RGB24 ? 3 : 1;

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

    if (d->pixels != NULL)
    {
        gsys_free_584960(d->pixels);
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

/** Cuts the tile out of the picture. With a view each pixel takes the nearest one before it. */
static void jpeg_lib_CopyTile(const jpeg_lib_state *d, uint8_t *out)
{
    for (int row = 0; row < d->params.height; ++row)
    {
        int y = d->tile_y + (d->params.view_height != 0 ? d->height * row / d->params.view_height : row);

        for (int col = 0; col < d->params.width; ++col)
        {
            int x = d->tile_x + (d->params.view_width != 0 ? d->width * col / d->params.view_width : col);

            memcpy(out, d->pixels + (y * d->width + x) * d->pixel_size, (size_t)d->pixel_size);
            out += d->pixel_size;
        }
    }
}

char jpeg_lib_DecodeScanlines_43840B(jpeg_lib_state *d, uint8_t *out)
{
    /* Guard: the original decodes what lies behind the picture. Two pilots of the game have one tile less than their
       frame. */
    if (d->tile_y >= d->height)
    {
        memset(out, 0, (size_t)(d->pixel_size * d->params.width * d->params.height));
        return 0;
    }

    jpeg_lib_CopyTile(d, out);
    d->tile_x += d->source_width;

    if (d->tile_x >= d->width)
    {
        d->tile_x = 0;
        d->tile_y += d->source_height;
    }

    return 1;
}
