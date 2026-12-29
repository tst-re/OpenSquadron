/**
 * @file jpeg_decoder.c
 * @brief Tiled JPEG-resource decoder (jpeg_LoadFromResource / jpeg_lib_*).
 *
 * The frontend's own baseline-JPEG decoder: it reads a whole JFIF resource
 * out of the gsys resource manager, parses SOI + JFIF APP0, DQT, DHT, SOF0
 * and SOS, and then decodes the image tile by tile on demand
 * (jpeg_lib_DecodeScanlines_43840B) with a Huffman decoder, an AAN float
 * IDCT and its own YCbCr -> RGB lookup tables. The output formats are
 * x1R5G5B5, RGB24, 4-bit and 8-bit grey. It shares no code with libjpeg.
 *
 * The state is struct jpeg_lib_state (ijg.h), one zeroed 0x7F0-byte
 * gsys_Malloc block.
 *
 * Floating point: the DQT prescale, the colour tables and the IDCT are
 * bit-exact with the original only on x87 code (/arch:IA32); the expression
 * order and the float stores follow the original.
 *
 * Original source file: jpeg.c (frontend).
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gsys/memory.h"
#include "gsys/resource.h"
/* gsys/resource.h brings in windows.h; jmorecfg.h then re-typedefs INT32
 * (long vs int, both 32-bit) and redefines the empty FAR macro. */
#pragma warning(push)
#pragma warning(disable : 4142 4005)
#include "ijg/ijg.h"
#pragma warning(pop)

/* DATA archive resource id (global game_DataResourceId_7051F0 @ 0x7051F0,
 * defined in gsys_resource_state.c); declared extern, resolved at link time
 * from gsys, so no layer edge onto the game is needed. */
extern int game_DataResourceId_7051F0;

/* --------------------------------------------------------------------------
 * Data
 * ------------------------------------------------------------------------ */

/* Zig-zag index -> natural (row-major) 8x8 position. The 16 trailing entries
 * are 63, so a coefficient index that runs past 63 lands on the last cell. */
static const uint8_t jpeg_ZigzagToNatural_5BFB00[80] = {
    0x00, 0x01, 0x08, 0x10, 0x09, 0x02, 0x03, 0x0A,
    0x11, 0x18, 0x20, 0x19, 0x12, 0x0B, 0x04, 0x05,
    0x0C, 0x13, 0x1A, 0x21, 0x28, 0x30, 0x29, 0x22,
    0x1B, 0x14, 0x0D, 0x06, 0x07, 0x0E, 0x15, 0x1C,
    0x23, 0x2A, 0x31, 0x38, 0x39, 0x32, 0x2B, 0x24,
    0x1D, 0x16, 0x0F, 0x17, 0x1E, 0x25, 0x2C, 0x33,
    0x3A, 0x3B, 0x34, 0x2D, 0x26, 0x1F, 0x27, 0x2E,
    0x35, 0x3C, 0x3D, 0x36, 0x2F, 0x37, 0x3E, 0x3F,
    0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F,
    0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F
};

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

/* --------------------------------------------------------------------------
 * CRT helpers
 * ------------------------------------------------------------------------ */

/* _ftol: double -> int, truncating toward zero (crt_lib_ftol_59E130). */
static int jpeg_ftol(double x)
{
    return (int)x;
}

/* crt_lib_memset_59E410 / crt_lib_memcpy_584550. */
static void *crt_memset_local(void *dst, int c, size_t n) { return memset(dst, c, n); }
static void *crt_memcpy_local(void *dst, const void *src, size_t n) { return memcpy(dst, src, n); }

/* --------------------------------------------------------------------------
 * Internal functions
 * ------------------------------------------------------------------------ */
static char jpeg_lib_InitState_4368ED(jpeg_lib_state *d, jpeg_load_params *params);
static char jpeg_lib_ProcessSOI_436CAA(jpeg_lib_state *d);
static char jpeg_lib_ProcessSOF0_436E6C(jpeg_lib_state *d);
static char jpeg_lib_ProcessDQT_43729F(jpeg_lib_state *d);
static char jpeg_lib_ProcessDHT_43747E(jpeg_lib_state *d);
static char jpeg_lib_ProcessSOS_4376AF(jpeg_lib_state *d);
static bool jpeg_lib_AllocBlockBuffers_437A6D(jpeg_lib_state *d);
static bool jpeg_lib_BuildRangeLimitTables_437AEC(jpeg_lib_state *d);
static char jpeg_lib_PrepareMCU_437C62(jpeg_lib_state *d);
static char jpeg_lib_GenerateHuffSize_437E28(jpeg_lib_state *d, uint8_t tableIndex, const uint8_t *bits);
static char jpeg_lib_GenerateHuffCode_437F83(jpeg_lib_state *d, uint8_t tableIndex);
static char jpeg_lib_BuildHuffDecodeTable_438136(jpeg_lib_state *d, uint8_t tableIndex);
static bool jpeg_lib_BuildColorTables_438253(jpeg_lib_state *d);
static int  jpeg_lib_DecodeMcuRow_43981B(jpeg_lib_state *d);
static void jpeg_lib_IdctFloat_439A27(jpeg_lib_state *d, uint8_t compIndex, int16_t *coef, int column, int row);
static void jpeg_lib_DecodeBlock_43A132(jpeg_lib_state *d, uint8_t compIndex, int16_t *coef);
static int  jpeg_lib_GetBits_43A2FF(jpeg_lib_state *d, uint8_t count);
static int  jpeg_lib_GetBit_43A39A(jpeg_lib_state *d);
static int  jpeg_lib_HuffDecode_43A473(jpeg_lib_state *d, uint8_t tableIndex);

/*
 * Every gsys_Malloc call of this module passes params.allocFlags read as a
 * 16-bit word (mov cx,[d+0Ch] / push ecx: the upper half of the pushed
 * register is whatever it held before). The port passes the zero-extended
 * word; InitState only accepts 0 and 4, so the flag bits are the same.
 */
#define JPEG_ALLOC_FLAGS(d) ((int)(uint16_t)(d)->params.allocFlags)

/* ==========================================================================
 * Loading: the file and its headers
 * ======================================================================== */
/** Parses the segments up to the entropy-coded data. Returns 0 or an error code of jpeg_LoadFromResource_436520. */
static char jpeg_lib_ParseHeaders(jpeg_lib_state *d)
{
    char error;
    char marker;
    int prefixByte;
    uint16_t segmentLength;
    unsigned int skip;
    char scanFound;

    scanFound = 0;
    d->cursor = d->data;
    for (;;) {
        prefixByte = *d->cursor++;
        if (prefixByte != 255) {
            return 3;
        }
        while (*d->cursor == 255)
            ++d->cursor;
        marker = (char)*d->cursor++;
        switch (marker) {
        case -64: /* 0xC0 SOF0 */
            error = jpeg_lib_ProcessSOF0_436E6C(d);
            if (error)
            {
                return error;
            }
            break;
        case -63: case -62: case -61: case -59: case -58:
        case -57: case -56: case -55: case -54: case -53:
        case -51: case -50: case -49:
            /* 0xC1..0xC3, 0xC5..0xCB, 0xCD..0xCF: non-baseline SOFn */
            return 5;
        case -60: /* 0xC4 DHT */
            error = jpeg_lib_ProcessDHT_43747E(d);
            if (error)
            {
                return error;
            }
            break;
        case -48: case -47: case -46: case -45:
        case -44: case -43: case -42: case -41:
            /* 0xD0..0xD7 RSTn */
            return 11;
        case -40: /* 0xD8 SOI, followed by the mandatory JFIF APP0 */
            error = jpeg_lib_ProcessSOI_436CAA(d);
            if (error)
            {
                return error;
            }
            break;
        case -39: /* 0xD9 EOI */
            return 11;
        case -38: /* 0xDA SOS */
            error = jpeg_lib_ProcessSOS_4376AF(d);
            if (error)
            {
                return error;
            }
            d->scanData = d->cursor;
            scanFound = 1;
            break;
        case -37: /* 0xDB DQT */
            error = jpeg_lib_ProcessDQT_43729F(d);
            if (error)
            {
                return error;
            }
            break;
        case -36: /* 0xDC DNL */
            return 11;
        case -2: /* 0xFE COM: skip the payload */
            segmentLength = (uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
            d->cursor += 2;
            for (skip = 0; skip < (unsigned int)segmentLength - 2; ++skip)
                ++d->cursor;
            break;
        default:
            return 11;
        }
        if (scanFound) {
            return 0;
        }
    }
}

/** Loads the file and prepares the state for its first tile. Returns 0 or an error code. */
static char jpeg_lib_LoadPicture(jpeg_lib_state *d, const char *resourceName, jpeg_load_params *params, int threadIndex)
{
    char error;
    void *data;

    error = jpeg_lib_InitState_4368ED(d, params);

    if (error)
    {
        return error;
    }

    /* Port change: one call loads the file. */
    switch (gsys_LoadFile(threadIndex, game_DataResourceId_7051F0, resourceName, JPEG_ALLOC_FLAGS(d), &data, NULL))
    {
        case GSYS_LOAD_FILE_OK:
            break;
        case GSYS_LOAD_FILE_NOT_FOUND:
        case GSYS_LOAD_FILE_EMPTY:
            return 1;
        case GSYS_LOAD_FILE_NO_MEMORY:
            return 6;
        default:
            return 2;
    }

    d->data = data;

    if (!jpeg_lib_AllocBlockBuffers_437A6D(d))
    {
        return 6;
    }

    return jpeg_lib_ParseHeaders(d);
}

/* ==========================================================================
 * jpeg_LoadFromResource_436520
 * ======================================================================== */
jpeg_lib_state *jpeg_LoadFromResource_436520(const char *resourceName, jpeg_load_params *params, char *outError,
                                             int threadIndex)
{
    jpeg_lib_state *d;

    d = (jpeg_lib_state *)gsys_Malloc_5846F0(sizeof(*d), 0);

    if (!d)
    {
        *outError = 6;
        return NULL;
    }

    crt_memset_local(d, 0, sizeof(*d));
    *outError = jpeg_lib_LoadPicture(d, resourceName, params, threadIndex);

    /* Guard: a picture that fails gives back all its memory. The original keeps it. */
    if (*outError)
    {
        jpeg_lib_FreeState_436B08(d);
        return NULL;
    }

    return d;
}

/* ==========================================================================
 * jpeg_lib_InitState_4368ED
 * ======================================================================== */
/** @brief Copy the parameters into the state, validate them and build the range-limit and colour
 *  tables.
 *  Original: jpeg.c */
static char jpeg_lib_InitState_4368ED(jpeg_lib_state *d, jpeg_load_params *params)
{
    int colorFormat;

    crt_memcpy_local(d, params, 0x30u);
    if ((d->params.flags & 1) != 0 && (d->params.offsetR < -256 || d->params.offsetR > 256))
        return 18;
    if ((d->params.flags & 2) != 0 && (d->params.offsetG < -256 || d->params.offsetG > 256))
        return 18;
    if ((d->params.flags & 4) != 0 && (d->params.offsetB < -256 || d->params.offsetB > 256))
        return 18;
    if (d->params.allocFlags && d->params.allocFlags != 4)
        return 18;
    /* Both range-limit tables point 256 bytes into their blocks. */
    if (d->rangeLimit) {
        d->rangeLimit -= 256;
        gsys_free_584960(d->rangeLimit);
    }
    if (d->colorRangeLimitTab) {
        d->colorRangeLimitTab -= 256;
        gsys_free_584960(d->colorRangeLimitTab);
    }

    if (!jpeg_lib_BuildRangeLimitTables_437AEC(d))
    {
        return 6;
    }

    if (d->lutCrR) gsys_free_584960(d->lutCrR);
    if (d->lutCbB) gsys_free_584960(d->lutCbB);
    if (d->lutCrG) gsys_free_584960(d->lutCrG);
    if (d->lutCbG) gsys_free_584960(d->lutCbG);

    if (!jpeg_lib_BuildColorTables_438253(d))
    {
        return 6;
    }

    colorFormat = d->params.colorFormat;
    if (colorFormat != 2 && colorFormat != 3 && colorFormat != 4 && colorFormat != 5)
        return 22;
    d->cursor        = d->scanData;
    d->bitsLeft      = 0;
    d->sampleRowBase = 0;
    d->decodedRows   = 0;
    d->mcuRowsDone   = 0;
    d->tileX         = 0;
    d->tileY         = 0;
    d->eoiSeen       = 0;
    return 0;
}

/** Frees the buffers of a Huffman table, also of one that was only half built. */
static void jpeg_lib_FreeHuffTable(jpeg_lib_huff_table *table)
{
    if (table->huffsize)
    {
        gsys_free_584960(table->huffsize);
        table->huffsize = NULL;
    }

    if (table->huffcode)
    {
        gsys_free_584960(table->huffcode);
        table->huffcode = NULL;
    }
}

/* ==========================================================================
 * jpeg_lib_FreeState_436B08
 * ======================================================================== */
void jpeg_lib_FreeState_436B08(jpeg_lib_state *d)
{
    uint8_t tableIndex;
    uint8_t i;

    if (d) {
        /* Guard: huffMask is not asked, because a table that failed is not in it and may have its first buffer. */
        for (tableIndex = 0; tableIndex < 4u; ++tableIndex)
        {
            jpeg_lib_FreeHuffTable(&d->huff[tableIndex]);
        }

        for (i = 0; i < 3u; ++i) {
            if (d->components[i].image)
                gsys_free_584960(d->components[i].image);
        }
        if (d->blockBuf[0])
            gsys_free_584960(d->blockBuf[0]);
        if (d->rangeLimit) {
            d->rangeLimit -= 256;
            gsys_free_584960(d->rangeLimit);
        }

        /* Guard: the original never frees this table. */
        if (d->colorRangeLimitTab)
        {
            d->colorRangeLimitTab -= 256;
            gsys_free_584960(d->colorRangeLimitTab);
        }

        if (d->lutCrR) gsys_free_584960(d->lutCrR);
        if (d->lutCbB) gsys_free_584960(d->lutCbB);
        if (d->lutCrG) gsys_free_584960(d->lutCrG);
        if (d->lutCbG) gsys_free_584960(d->lutCbG);
        if (d->data)
            gsys_free_584960(d->data);
    }
    gsys_free_584960(d);
}

/* ==========================================================================
 * jpeg_lib_ProcessSOI_436CAA
 * ======================================================================== */
/** @brief Parse the JFIF APP0 segment that must follow SOI.
 *  Original: jpeg.c */
static char jpeg_lib_ProcessSOI_436CAA(jpeg_lib_state *d)
{
    int byte, expected, idByte, idExpected;
    char thumbWidth, thumbHeight;
    unsigned int i, j, k;
    uint8_t app0Marker[4];
    uint16_t version;
    char jfifId[8];
    uint16_t segmentLength;

    app0Marker[0] = 0xFF;
    app0Marker[1] = 0xE0;
    strcpy(jfifId, "JFIF");
    for (i = 0; i < 2; ++i) {
        byte = *d->cursor;
        expected = app0Marker[i];
        ++d->cursor;
        if (byte != expected)
            return 3;
    }
    segmentLength = (uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
    d->cursor += 2;
    for (j = 0; j < 5; ++j) {
        idByte = *d->cursor;
        idExpected = (uint8_t)jfifId[j];
        ++d->cursor;
        if (idByte != idExpected)
            return 3;
    }
    version = (uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
    d->cursor += 2;
    if (version != 257)             /* JFIF 1.01 only */
        return 4;
    for (k = 0; k < 5; ++k)         /* units, Xdensity, Ydensity */
        ++d->cursor;
    thumbWidth = (char)*d->cursor++;
    thumbHeight = (char)*d->cursor++;
    if (thumbWidth || thumbHeight)
        return 7;
    /* cursor - data == APP0 length + 4 (SOI + APP0 marker); the length is
     * zero-extended (and ecx,0FFFFh at 0x436E54). */
    if ((int)(d->cursor - d->data) == (int)segmentLength + 4)
        return 0;
    return 8;
}

/* ==========================================================================
 * jpeg_lib_ProcessSOF0_436E6C
 * ======================================================================== */
/** @brief Parse the baseline frame header.
 *  Original: jpeg.c */
static char jpeg_lib_ProcessSOF0_436E6C(jpeg_lib_state *d)
{
    uint8_t maxV, maxH;
    uint8_t i, j, k;
    char precision;
    uint8_t sampling;

    d->cursor += 2;
    precision = (char)*d->cursor++;
    if (precision != 8)
        return 10;
    d->imageHeight = (uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
    d->cursor += 2;
    d->imageWidth = (uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
    d->cursor += 2;
    if ((d->params.flags & 0x40) == 0 &&
        (d->imageWidth % (int)d->params.width || d->imageHeight % (int)d->params.height))
        return 21;
    d->numComponents = *d->cursor++;
    if (d->numComponents != 3 && d->numComponents != 1)
        return 12;
    for (i = 0; i < (int)d->numComponents; ++i) {
        d->components[i].id = *d->cursor++;
        if (d->components[i].id != i + 1)
            return 19;
        sampling = *d->cursor++;
        d->components[i].hSamp = (uint8_t)(sampling >> 4);
        d->components[i].vSamp = sampling & 0xF;
        d->components[i].quantTable = *d->cursor++;
    }
    d->maxHSamp = 1;
    d->maxVSamp = 1;
    for (j = 0; j < (int)d->numComponents; ++j) {
        if (d->maxHSamp <= (int)d->components[j].hSamp)
            maxH = d->components[j].hSamp;
        else
            maxH = d->maxHSamp;
        d->maxHSamp = maxH;
        if (d->maxVSamp <= (int)d->components[j].vSamp)
            maxV = d->components[j].vSamp;
        else
            maxV = d->maxVSamp;
        d->maxVSamp = maxV;
    }
    d->rowsPerMcuRow = (uint16_t)(
        (d->imageHeight + (d->imageHeight + 8 * d->maxVSamp - 1) / (8 * d->maxVSamp) - 1)
        / ((d->imageHeight + 8 * d->maxVSamp - 1) / (8 * d->maxVSamp)));
    for (k = 0; k < (int)d->numComponents; ++k) {
        d->components[k].width =
            (d->components[k].hSamp * d->imageWidth + d->maxHSamp - 1) / d->maxHSamp;
        d->components[k].height =
            (d->components[k].vSamp * d->imageHeight + d->maxVSamp - 1) / d->maxVSamp;
    }
    return 0;
}

/* ==========================================================================
 * jpeg_lib_ProcessDQT_43729F
 * ======================================================================== */
/** @brief Parse a DQT segment and store the tables AAN-prescaled as floats.
 *  Original: jpeg.c */
static char jpeg_lib_ProcessDQT_43729F(jpeg_lib_state *d)
{
    float scaled;
    uint16_t tableId;
    float natural[64];
    int idx;
    int remaining;
    int row;
    int col;

    remaining = (int16_t)(uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
    d->cursor += 2;
    remaining = (uint16_t)(remaining - 2);
    do {
        tableId = *d->cursor++;
        if (tableId >= 4u)
            return 9;
        for (idx = 0; (uint16_t)idx < 0x40u; idx = (uint16_t)(idx + 1))
            natural[jpeg_ZigzagToNatural_5BFB00[(uint16_t)idx]] = *d->cursor++;
        d->quantMask |= 1 << tableId;
        idx = 0;
        for (row = 0; (uint16_t)row < 8u; row = (uint16_t)(row + 1)) {
            for (col = 0; (uint16_t)col < 8u; col = (uint16_t)(col + 1)) {
                /* The original stores the product to a float local first and
                 * copies it into the table (the store is otherwise dead). */
                scaled = (float)(natural[(uint16_t)idx]
                                 * jpeg_AanScaleFactors_5BFB50[(uint16_t)row]
                                 * jpeg_AanScaleFactors_5BFB50[(uint16_t)col]);
                d->quant[tableId][(uint16_t)idx] = scaled;
                idx = (uint16_t)(idx + 1);
            }
        }
        remaining = (uint16_t)(remaining - 65);
    } while ((uint16_t)remaining);
    return 0;
}

/* ==========================================================================
 * jpeg_lib_ProcessDHT_43747E
 * ======================================================================== */
/** @brief Parse a DHT segment and build each table's decode structures.
 *  Original: jpeg.c */
static char jpeg_lib_ProcessDHT_43747E(jpeg_lib_state *d)
{
    uint8_t tableId;
    char error, error2;
    const uint8_t *bits;
    uint8_t classAndId;
    uint8_t i, j;
    uint16_t numSymbols;
    uint16_t length;
    int16_t remaining;
    uint8_t tableIndex;

    length = (uint16_t)_byteswap_ushort(*(uint16_t *)d->cursor);
    d->cursor += 2;
    remaining = (int16_t)(length - 2);
    do {
        classAndId = *d->cursor++;
        tableId = classAndId & 0xF;
        bits = d->cursor;
        if ((uint8_t)(classAndId >> 4) > 1u || tableId >= 2u)
            return 13;
        tableIndex = (uint8_t)((classAndId >> 4) + 2 * tableId);
        numSymbols = 0;
        for (i = 0; i < 0x10u; ++i)
            numSymbols = (uint16_t)(numSymbols + *d->cursor++);
        d->huff[tableIndex].bits = bits;
        d->huff[tableIndex].huffval = d->cursor;
        d->huff[tableIndex].numSymbols = numSymbols;
        for (j = 0; j < (int)numSymbols; ++j)
            ++d->cursor;

        /* Guard: a table defined again replaces the first one. The original loses its buffers. */
        jpeg_lib_FreeHuffTable(&d->huff[tableIndex]);

        error = jpeg_lib_GenerateHuffSize_437E28(d, tableIndex, bits);
        if (error)
            return error;
        error2 = jpeg_lib_GenerateHuffCode_437F83(d, tableIndex);
        if (error2)
            return error2;
        jpeg_lib_BuildHuffDecodeTable_438136(d, tableIndex);
        d->huffMask |= 1 << tableIndex;
        remaining = (int16_t)(remaining - (numSymbols + 17));
    } while (remaining);
    return 0;
}

/* ==========================================================================
 * jpeg_lib_ProcessSOS_4376AF
 * ======================================================================== */
/** @brief Parse the scan header and allocate the component sample buffers.
 *  Original: jpeg.c */
static char jpeg_lib_ProcessSOS_4376AF(jpeg_lib_state *d)
{
    int shift;
    uint8_t compId;
    uint16_t bufferRows;
    uint16_t compWidth;
    uint8_t numComps;
    char error;
    char approx;
    uint8_t i;
    char spectralEnd;
    char spectralStart;
    uint8_t selectors;

    d->cursor += 2;
    numComps = *d->cursor++;
    if (numComps != d->numComponents)
        return 12;
    for (i = 0; i < (int)numComps; ++i) {
        compId = *d->cursor++;
        if (compId != i + 1)
            return 14;
        selectors = *d->cursor++;
        d->components[i].dcTableSel = (uint8_t)(selectors >> 4);
        d->components[i].acTableSel = selectors & 0xF;
        if (((1 << (selectors >> 4)) & d->huffMask) == 0)
            return 15;
        if (((1 << ((selectors & 0xF) + 1)) & d->huffMask) == 0)
            return 15;
        d->srcTileWidth = d->params.width;
        d->srcTileHeight = d->params.height;
        if ((d->params.flags & 0x80) != 0) {
            d->srcTileWidth = (uint16_t)(d->params.width * d->imageWidth / d->params.viewWidth);
            d->srcTileHeight = (uint16_t)(d->params.height * d->imageHeight / d->params.viewHeight);
        }
        /* Only the low 16 bits of the component width count, as in the original. */
        compWidth = *(const uint16_t *)&d->components[i].width;
        /* Every step of the row count is cut to 16 bits, as in the original. */
        shift = d->maxVSamp - d->components[i].vSamp;
        bufferRows = (uint16_t)((d->srcTileHeight + d->rowsPerMcuRow - 1) / d->rowsPerMcuRow);
        bufferRows = (uint16_t)(bufferRows + (d->srcTileHeight % (int)d->rowsPerMcuRow != 0));
        bufferRows = (uint16_t)(bufferRows * d->rowsPerMcuRow);
        bufferRows = (uint16_t)(bufferRows >> shift);
        d->components[i].image = (uint8_t *)gsys_Malloc_5846F0(
            (unsigned int)compWidth * bufferRows, JPEG_ALLOC_FLAGS(d));

        /* Guard: too little memory is error 6. The original stops with an assertion. */
        if (!d->components[i].image)
        {
            return 6;
        }
    }
    spectralStart = (char)*d->cursor++;
    spectralEnd = (char)*d->cursor++;
    approx = (char)*d->cursor++;
    if (spectralStart || spectralEnd != 63 || approx)
        return 14;
    error = jpeg_lib_PrepareMCU_437C62(d);
    if (error)
        return error;
    return 0;
}

/* ==========================================================================
 * jpeg_lib_AllocBlockBuffers_437A6D
 * ======================================================================== */
/** @brief Allocate the 0x800-byte coefficient pool and split it into the 16 blockBuf slices (64 int16
 *  each). False without memory.
 *  Original: jpeg.c */
static bool jpeg_lib_AllocBlockBuffers_437A6D(jpeg_lib_state *d)
{
    uint8_t *buffer;
    uint8_t i;

    buffer = (uint8_t *)gsys_Malloc_5846F0(0x800u, JPEG_ALLOC_FLAGS(d));

    /* Guard: as in jpeg_lib_ProcessSOS_4376AF. */
    if (!buffer)
    {
        return false;
    }

    for (i = 0; i < 0x10u; ++i)
        d->blockBuf[i] = (int16_t *)(buffer + 128 * i);

    return true;
}

/* ==========================================================================
 * jpeg_lib_BuildRangeLimitTables_437AEC
 * ======================================================================== */
/** @brief Build the 8-bit range-limit table and its >> 3 copy. False without memory.
 *  Original: jpeg.c */
static bool jpeg_lib_BuildRangeLimitTables_437AEC(jpeg_lib_state *d)
{
    int i, j, k;
    uint8_t *base;
    uint8_t *table;
    uint8_t *tableHi;
    const void *src;

    base = (uint8_t *)gsys_Malloc_5846F0(0x580u, JPEG_ALLOC_FLAGS(d));
    src = base;

    /* Guard: as in jpeg_lib_ProcessSOS_4376AF. */
    if (!base)
    {
        return false;
    }

    crt_memset_local(base, 0, 0x580u);
    table = base + 256;
    d->rangeLimit = table;
    for (i = 0; i <= 255; ++i)
        d->rangeLimit[i] = (uint8_t)i;
    tableHi = table + 128;
    for (j = 128; j < 512; ++j)
        tableHi[j] = 0xFF;
    crt_memcpy_local(tableHi + 896, d->rangeLimit, 0x80u);

    d->colorRangeLimitTab = (uint8_t *)gsys_Malloc_5846F0(0x580u, JPEG_ALLOC_FLAGS(d));

    if (!d->colorRangeLimitTab)
    {
        return false;
    }

    crt_memcpy_local(d->colorRangeLimitTab, src, 0x580u);
    for (k = 0; k < 1408; ++k)
        d->colorRangeLimitTab[k] >>= 3;
    d->colorRangeLimitTab += 256;

    return true;
}

/* ==========================================================================
 * jpeg_lib_PrepareMCU_437C62
 * ======================================================================== */
/** @brief Compute the MCU geometry and the block -> component map.
 *  Original: jpeg.c */
static char jpeg_lib_PrepareMCU_437C62(jpeg_lib_state *d)
{
    int count;
    jpeg_lib_component *comp;
    unsigned int i;
    int blocksLeft;

    d->mcusPerRow = (uint16_t)((d->imageWidth + 8 * d->maxHSamp - 1) / (8 * d->maxHSamp));
    d->mcuRows = (uint16_t)((d->imageHeight + 8 * d->maxVSamp - 1) / (8 * d->maxVSamp));
    d->blocksInMcu = 0;
    for (i = 0; i < d->numComponents; ++i) {
        comp = &d->components[i];
        comp->widthInBlocks =
            (comp->hSamp * d->imageWidth + 8 * d->maxHSamp - 1) / (8 * d->maxHSamp);
        comp->heightInBlocks =
            (comp->vSamp * d->imageHeight + 8 * d->maxVSamp - 1) / (8 * d->maxVSamp);
        comp->hBlocks = comp->hSamp;
        comp->vBlocks = comp->vSamp;
        comp->blocksPerMcu = comp->vBlocks * comp->hBlocks;
        comp->mcuWidth = 8 * comp->hBlocks;
        blocksLeft = comp->blocksPerMcu;
        if (blocksLeft + d->blocksInMcu > 16)
            return 17;
        for (;;) {
            count = blocksLeft--;
            if (count <= 0)
                break;
            d->blockComp[d->blocksInMcu++] = (uint8_t)i;
        }
        comp->dcPred = 0;
    }
    return 0;
}

/* ==========================================================================
 * Huffman table builders (IJG jdhuff.c style)
 * ======================================================================== */
/** @brief Expand the 16 code-length counts into the per-symbol length list.
 *  Original: jpeg.c */
static char jpeg_lib_GenerateHuffSize_437E28(jpeg_lib_state *d, uint8_t tableIndex, const uint8_t *bits)
{
    int len, len2, count, count2, numCodes, k;

    numCodes = 0;
    for (len = 1; len <= 16; ++len) {
        count = bits[len - 1];
        if (count + numCodes > 256)
            return 16;
        while (count--)
            ++numCodes;
    }
    d->huff[tableIndex].huffsize =
        (char *)gsys_Malloc_5846F0((unsigned int)(numCodes + 1), JPEG_ALLOC_FLAGS(d));
    if (!d->huff[tableIndex].huffsize)
        return 6;
    k = 0;
    for (len2 = 1; len2 <= 16; ++len2) {
        count2 = bits[len2 - 1];
        while (count2--)
            d->huff[tableIndex].huffsize[k++] = (char)len2;
    }
    d->huff[tableIndex].huffsize[k] = 0;
    d->huff[tableIndex].numCodes = k;
    return 0;
}

/** @brief Assign the canonical Huffman codes from the length list.
 *  Original: jpeg.c */
static char jpeg_lib_GenerateHuffCode_437F83(jpeg_lib_state *d, uint8_t tableIndex)
{
    char *huffsize;
    int code, code2, si, si2, k, k2;

    k = 0;
    code = 0;
    for (si = d->huff[tableIndex].huffsize[0]; ; ++si) {
        huffsize = d->huff[tableIndex].huffsize;
        if (!huffsize[k])
            break;
        while (d->huff[tableIndex].huffsize[k] == si) {
            ++k;
            ++code;
        }
        if (code >= (1 << si))
            return 16;
        code *= 2;
    }
    d->huff[tableIndex].huffcode =
        (int *)gsys_Malloc_5846F0((unsigned int)(4 * k), JPEG_ALLOC_FLAGS(d));
    if (!d->huff[tableIndex].huffcode)
        return 6;
    k2 = 0;
    code2 = 0;
    si2 = d->huff[tableIndex].huffsize[0];
    while (d->huff[tableIndex].huffsize[k2]) {
        while (d->huff[tableIndex].huffsize[k2] == si2)
            d->huff[tableIndex].huffcode[k2++] = code2++;
        code2 *= 2;
        ++si2;
    }
    return 0;
}

/** @brief Derive maxcode / valptr per code length.
 *  Original: jpeg.c */
static char jpeg_lib_BuildHuffDecodeTable_438136(jpeg_lib_state *d, uint8_t tableIndex)
{
    int len;
    unsigned int k;
    jpeg_lib_huff_table *table;
    int p;

    p = 0;
    table = &d->huff[tableIndex];
    for (len = 1; len <= 16; ++len) {
        if (table->bits[len - 1]) {
            d->huff[tableIndex].valptr[len] = p - d->huff[tableIndex].huffcode[p];
            p += table->bits[len - 1];
            d->huff[tableIndex].maxcode[len] = d->huff[tableIndex].huffcode[p - 1];
        } else {
            table->maxcode[len] = -1;
            table->valptr[len] = -1;
        }
    }
    d->huff[tableIndex].maxcode[17] = 0xFFFFF;
    if ((tableIndex & 1) == 0) {
        for (k = 0; k <= (unsigned int)d->huff[tableIndex].numCodes; ++k) {
            if (d->huff[tableIndex].huffval[k] > 0xFu)
                return 16;
        }
    }
    return 0;
}

/* ==========================================================================
 * jpeg_lib_BuildColorTables_438253
 * ======================================================================== */
/** @brief Build the four YCbCr -> RGB lookup tables (256 ints each). False without memory.
 *  Original: jpeg.c */
static bool jpeg_lib_BuildColorTables_438253(jpeg_lib_state *d)
{
    int fixCrR, fixCbB, fixCrG, fixCbG;
    int idx, chroma;
    float coefCrR, coefCbB, coefCrG, coefCbG;

    if ((d->params.flags & 0x20) != 0) {
        coefCrR = d->params.coefCrR;
        coefCbB = d->params.coefCbB;
        coefCrG = d->params.coefCrG;
        coefCbG = d->params.coefCbG;
    } else {
        coefCrR = 1.402f;
        coefCbB = 1.772f;
        coefCrG = 0.71414f;
        coefCbG = 0.34413999f;
    }
    d->lutCrR = (int *)gsys_Malloc_5846F0(0x400u, JPEG_ALLOC_FLAGS(d));
    d->lutCbB = (int *)gsys_Malloc_5846F0(0x400u, JPEG_ALLOC_FLAGS(d));
    d->lutCrG = (int *)gsys_Malloc_5846F0(0x400u, JPEG_ALLOC_FLAGS(d));
    d->lutCbG = (int *)gsys_Malloc_5846F0(0x400u, JPEG_ALLOC_FLAGS(d));

    /* Guard: the original does not check these four and writes to the NULL pointer. */
    if (!d->lutCrR || !d->lutCbB || !d->lutCrG || !d->lutCbG)
    {
        return false;
    }

    chroma = -128;
    for (idx = 0; idx <= 255; ++idx) {
        fixCrR = jpeg_ftol(coefCrR * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
        d->lutCrR[idx] = (chroma * fixCrR + 0x8000) >> 16;
        fixCbB = jpeg_ftol(coefCbB * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
        d->lutCbB[idx] = (chroma * fixCbB + 0x8000) >> 16;
        fixCrG = jpeg_ftol(coefCrG * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
        d->lutCrG[idx] = chroma * -fixCrG;
        fixCbG = jpeg_ftol(coefCbG * jpeg_Fix16Scale_5BFB90 + jpeg_FixRoundHalf_5BFB94);
        d->lutCbG[idx] = chroma * -fixCbG + 0x8000;
        ++chroma;
    }

    return true;
}

/* ==========================================================================
 * Bit reader
 *
 * bitBuffer holds the current byte shifted left as bits are consumed (bit 7
 * after a refill, bit 8 after a shift); bitsLeft counts the remaining bits.
 * Only FF D9 (EOI) is recognised in the entropy-coded data: after any 0xFF
 * the next byte is skipped, and the 0xFF itself is consumed as data (a
 * stuffed FF 00 therefore decodes correctly, an RSTn marker does not).
 * After EOI the reader returns zero bits.
 * ======================================================================== */

/** @brief Return the next entropy bit, refilling bitBuffer when empty.
 *  Original: jpeg.c */
static int jpeg_lib_GetBit_43A39A(jpeg_lib_state *d)
{
    uint16_t byte;
    uint8_t markerByte;
    int bit;

    if (!d->bitsLeft) {
        d->bitsLeft = 8;
        if (d->eoiSeen)
            byte = 0;
        else
            byte = *d->cursor++;
        d->bitBuffer = byte;
        if (d->bitBuffer == 255) {
            markerByte = *d->cursor++;
            if (markerByte == 217)      /* 0xD9 EOI */
                d->eoiSeen = 1;
        }
    }
    --d->bitsLeft;
    bit = (d->bitBuffer >> 7) & 1;
    d->bitBuffer = (uint16_t)(d->bitBuffer * 2);
    return bit;
}

/** @brief Read @p count bits MSB first.
 *  Original: jpeg.c */
static int jpeg_lib_GetBits_43A2FF(jpeg_lib_state *d, uint8_t count)
{
    int bit;
    uint8_t i;
    int value;

    value = 0;
    for (i = 0; i < (int)count; ++i) {
        if (d->bitsLeft) {
            --d->bitsLeft;
            d->bitBuffer = (uint16_t)(d->bitBuffer * 2);
            bit = (d->bitBuffer >> 8) & 1;
        } else {
            bit = jpeg_lib_GetBit_43A39A(d);
        }
        value = bit + 2 * value;
    }
    return value;
}

/** @brief Decode one Huffman symbol.
 *  Original: jpeg.c */
static int jpeg_lib_HuffDecode_43A473(jpeg_lib_state *d, uint8_t tableIndex)
{
    int nextBit, bit, code, shifted, length;

    length = 1;
    if (d->bitsLeft) {
        --d->bitsLeft;
        d->bitBuffer = (uint16_t)(d->bitBuffer * 2);
        bit = (d->bitBuffer >> 8) & 1;
    } else {
        bit = jpeg_lib_GetBit_43A39A(d);
    }
    code = bit;
    while (code > d->huff[tableIndex].maxcode[length]) {
        shifted = 2 * code;
        if (d->bitsLeft) {
            --d->bitsLeft;
            d->bitBuffer = (uint16_t)(d->bitBuffer * 2);
            nextBit = (d->bitBuffer >> 8) & 1;
        } else {
            nextBit = jpeg_lib_GetBit_43A39A(d);
        }
        code = nextBit | shifted;
        ++length;
    }
    if (length > 16) {
        code = 0;
        length = 1;
    }
    return d->huff[tableIndex].huffval[d->huff[tableIndex].valptr[length] + code];
}

/* ==========================================================================
 * jpeg_lib_DecodeBlock_43A132
 * ======================================================================== */
/** @brief Entropy-decode one 8x8 block into natural order.
 *  Original: jpeg.c */
static void jpeg_lib_DecodeBlock_43A132(jpeg_lib_state *d, uint8_t compIndex, int16_t *coef)
{
    int16_t dcPred;
    int rs;
    int acExtended, dcExtended;
    int k, kNext;
    uint8_t acTable;
    uint8_t acSize;
    int dcSize;
    int run;
    int acBits;
    int16_t dcDiff, dcBits;

    crt_memset_local(coef, 0, 0x80u);
    acTable = (uint8_t)(2 * d->components[compIndex].acTableSel + 1);
    dcDiff = 0;
    dcSize = jpeg_lib_HuffDecode_43A473(d, (uint8_t)(2 * d->components[compIndex].dcTableSel));
    if (dcSize) {
        dcBits = (int16_t)jpeg_lib_GetBits_43A2FF(d, (uint8_t)dcSize);
        if (dcBits >= (1 << (dcSize - 1)))
            dcExtended = dcBits;
        else
            dcExtended = dcBits + (-1 << dcSize) + 1;
        dcDiff = (int16_t)dcExtended;
    }
    dcPred = (int16_t)(dcDiff + d->components[compIndex].dcPred);
    d->components[compIndex].dcPred = dcPred;
    coef[0] = dcPred;
    for (k = 1; k < 64; k = kNext + 1) {
        rs = jpeg_lib_HuffDecode_43A473(d, acTable);
        run = rs >> 4;
        acSize = rs & 0xF;
        if ((rs & 0xF) != 0) {
            kNext = run + k;
            acBits = jpeg_lib_GetBits_43A2FF(d, acSize);
            if (acBits >= (1 << (acSize - 1)))
                acExtended = acBits;
            else
                acExtended = acBits + (-1 << acSize) + 1;
            coef[jpeg_ZigzagToNatural_5BFB00[kNext]] = (int16_t)acExtended;
        } else {
            if (run != 15)
                return;                 /* EOB */
            kNext = k + 15;             /* ZRL */
        }
    }
}

/* ==========================================================================
 * jpeg_lib_IdctFloat_439A27
 * ======================================================================== */
/** @brief Dequantise, inverse-transform (AAN float IDCT) and range-limit one block into the component's
 *  sample buffer.
 *  Original: jpeg.c */
static void jpeg_lib_IdctFloat_439A27(jpeg_lib_state *d, uint8_t compIndex, int16_t *coef, int column, int row)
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

    quantPtr = d->quant[d->components[compIndex].quantTable];
    wsPtr = workspace;
    rangeLimit = d->rangeLimit + 128;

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
        outPtr = &d->components[compIndex].image[d->components[compIndex].width * (rowIdx + row) + column];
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

/* ==========================================================================
 * jpeg_lib_DecodeMcuRow_43981B
 * ======================================================================== */
/** @brief Decode one MCU row into the component sample buffers.
 *  Original: jpeg.c */
static int jpeg_lib_DecodeMcuRow_43981B(jpeg_lib_state *d)
{
    uint8_t hBlock, blockIndex, mcuX, vBlock, compIndex, blockNum;
    int row, column;

    for (mcuX = 0; mcuX < (int)d->mcusPerRow; ++mcuX) {
        for (blockNum = 0; blockNum < (int)d->blocksInMcu; ++blockNum)
            jpeg_lib_DecodeBlock_43A132(d, d->blockComp[blockNum], d->blockBuf[blockNum]);
        blockIndex = 0;
        for (compIndex = 0; compIndex < (int)d->numComponents; ++compIndex) {
            row = (int)d->sampleRowBase >> (d->maxVSamp - d->components[compIndex].vSamp);
            for (vBlock = 0; vBlock < d->components[compIndex].vBlocks; ++vBlock) {
                column = d->components[compIndex].mcuWidth * mcuX;
                for (hBlock = 0; hBlock < d->components[compIndex].hBlocks; ++hBlock) {
                    jpeg_lib_IdctFloat_439A27(d, compIndex, d->blockBuf[hBlock + blockIndex], column, row);
                    column += 8;
                }
                row += 8;
                blockIndex = (uint8_t)(blockIndex + (uint8_t)d->components[compIndex].hBlocks);
            }
        }
    }
    ++d->mcuRowsDone;
    d->sampleRowBase = (uint16_t)(d->sampleRowBase + d->rowsPerMcuRow);
    return d->mcuRowsDone >= (int)d->mcuRows;
}

/* ==========================================================================
 * jpeg_lib_DecodeScanlines_43840B
 * ======================================================================== */
char jpeg_lib_DecodeScanlines_43840B(jpeg_lib_state *d, uint8_t *out)
{
    int crSmooth, crSmooth2;
    int dxSel3, dySel3, dxSel2, dySel2, dxSel1, dySel1;
    uint8_t *rangeR, *rangeG, *rangeB;
    int chromaStride;
    uint16_t yVal, yVal2, yVal3;
    uint16_t srcX, srcX2, srcY, srcY2;
    int16_t compIndex;
    uint16_t rowA, rowG, row2, rowH, rowD, row4, rowE;
    int lumaStride;
    int16_t residualRows;
    uint16_t xA, x, xG, xC, xB, xH, xF;
    uint8_t vShift, hShift;
    int outIdx, outIdx2;
    int chromaIdx1, chromaIdx2, chromaIdx3, chromaIdx4, chromaIdx5, chromaIdx6;
    int chromaIdx7, chromaIdx8, chromaIdx9;
    int16_t cb1, cb2, cb4, cb5, cb8, cb9;
    uint16_t cb3, cb6, cb7;
    int16_t cr1, cr2, cr3, cr4, cr6, cr7;
    uint16_t cr5;
    uint8_t *lumaImage, *cbImage, *crImage;

    if (d->tileX == d->imageWidth && d->tileY == d->imageHeight)
        return 0;

    if (d->decodedRows < d->srcTileHeight + d->tileY) {
        residualRows = (int16_t)(d->decodedRows - d->tileY);
        if (residualRows <= 0) {
            d->sampleRowBase = 0;
        } else {
            /* The source offset uses srcTileHeight for every component, which
             * is wrong for a vertically subsampled chroma buffer (maxV = 2). */
            for (compIndex = 0; compIndex < (int)d->numComponents; ++compIndex)
                crt_memcpy_local(
                    d->components[compIndex].image,
                    &d->components[compIndex].image[d->srcTileHeight * d->components[compIndex].width],
                    (size_t)(d->components[compIndex].width * residualRows));
            d->sampleRowBase = (uint16_t)residualRows;
        }
        while (d->decodedRows < d->srcTileHeight + d->tileY) {
            jpeg_lib_DecodeMcuRow_43981B(d);
            d->decodedRows = (uint16_t)(d->decodedRows + d->rowsPerMcuRow);
        }
    }

    /* The per-channel offsets are signed (movsx word [d+10h/12h/14h],
     * 0x4385C9 and siblings). */
    rangeB = NULL;
    rangeG = NULL;
    rangeR = NULL;
    if (d->params.colorFormat == 2) {
        rangeR = (d->params.flags & 1) != 0 ? &d->colorRangeLimitTab[d->params.offsetR] : d->colorRangeLimitTab;
        rangeG = (d->params.flags & 2) != 0 ? &d->colorRangeLimitTab[d->params.offsetG] : d->colorRangeLimitTab;
        rangeB = (d->params.flags & 4) != 0 ? &d->colorRangeLimitTab[d->params.offsetB] : d->colorRangeLimitTab;
    } else if (d->params.colorFormat == 3) {
        rangeR = (d->params.flags & 1) != 0 ? &d->rangeLimit[d->params.offsetR] : d->rangeLimit;
        rangeG = (d->params.flags & 2) != 0 ? &d->rangeLimit[d->params.offsetG] : d->rangeLimit;
        rangeB = (d->params.flags & 4) != 0 ? &d->rangeLimit[d->params.offsetB] : d->rangeLimit;
    }

    outIdx = 0;
    lumaStride = d->components[0].width;
    lumaImage = d->components[0].image;
    if (d->params.colorFormat == 5 || d->params.colorFormat == 4) {
        if (d->params.colorFormat == 4) {
            for (rowA = 0; rowA < (int)d->params.height; ++rowA) {
                for (xA = d->tileX; xA < d->params.width + d->tileX; ++xA) {
                    if ((xA & 1) != 0)
                        out[outIdx++] |= lumaImage[lumaStride * rowA + xA] & 0xF0;
                    else
                        out[outIdx] = (uint8_t)(lumaImage[lumaStride * rowA + xA] >> 4);
                }
            }
        } else {
            for (rowG = 0; rowG < (int)d->params.height; ++rowG) {
                for (x = d->tileX; x < d->params.width + d->tileX; ++x)
                    out[outIdx++] = lumaImage[lumaStride * rowG + x];
            }
        }
    } else {
        chromaStride = d->components[1].width;
        cbImage = d->components[1].image;
        crImage = d->components[2].image;
        hShift = (uint8_t)(d->maxHSamp - d->components[1].hSamp);
        vShift = (uint8_t)(d->maxVSamp - d->components[1].vSamp);
        if (d->params.colorFormat == 2 && (d->params.flags & 8) != 0) {
            /* x1R5G5B5, chroma replicated */
            if ((d->params.flags & 0x80) != 0) {
                for (row2 = 0; row2 < (int)d->params.height; ++row2) {
                    for (xG = 0; xG < (int)d->params.width; ++xG) {
                        srcX = (uint16_t)(d->tileX + d->imageWidth * xG / d->params.viewWidth);
                        srcY = (uint16_t)(d->imageHeight * row2 / d->params.viewHeight);
                        *(uint16_t *)&out[2 * outIdx++] = (uint16_t)(
                            (rangeR[d->lutCrR[crImage[chromaStride * (srcY >> vShift) + (srcX >> hShift)]]
                                    + lumaImage[lumaStride * srcY + srcX]] << 10)
                          | (32 * rangeG[((d->lutCrG[crImage[chromaStride * (srcY >> vShift) + (srcX >> hShift)]]
                                           + d->lutCbG[cbImage[chromaStride * (srcY >> vShift) + (srcX >> hShift)]]) >> 16)
                                         + lumaImage[lumaStride * srcY + srcX]])
                          | rangeB[d->lutCbB[cbImage[chromaStride * (srcY >> vShift) + (srcX >> hShift)]]
                                   + lumaImage[lumaStride * srcY + srcX]]);
                    }
                }
            } else {
                for (rowH = 0; rowH < (int)d->params.height; ++rowH) {
                    for (xC = d->tileX; xC < d->params.width + d->tileX; ++xC)
                        *(uint16_t *)&out[2 * outIdx++] = (uint16_t)(
                            (rangeR[d->lutCrR[crImage[chromaStride * (rowH >> vShift) + (xC >> hShift)]]
                                    + lumaImage[lumaStride * rowH + xC]] << 10)
                          | (32 * rangeG[((d->lutCrG[crImage[chromaStride * (rowH >> vShift) + (xC >> hShift)]]
                                           + d->lutCbG[cbImage[chromaStride * (rowH >> vShift) + (xC >> hShift)]]) >> 16)
                                         + lumaImage[lumaStride * rowH + xC]])
                          | rangeB[d->lutCbB[cbImage[chromaStride * (rowH >> vShift) + (xC >> hShift)]]
                                   + lumaImage[lumaStride * rowH + xC]]);
                }
            }
        } else if (d->params.colorFormat == 2 && (d->params.flags & 0x10) != 0) {
            /* x1R5G5B5, chroma = (10 * c + 3 * horizontal + 3 * vertical
             * neighbour) >> 4; the neighbour direction alternates with the
             * parity of x / y, edges use the sample itself. The x edge test
             * compares the absolute source x with params.width - 1, so only
             * tile column 0 is clamped and x = width - 1 of the image reads
             * one chroma sample past the row. */
            if ((d->params.flags & 0x80) != 0) {
                for (rowD = 0; rowD < (int)d->params.height; ++rowD) {
                    if (!rowD || rowD == d->params.height - 1)
                        dySel1 = 0;
                    else
                        dySel1 = (rowD & 1) != 0 ? 1 : -1;
                    for (xB = 0; xB < (int)d->params.width; ++xB) {
                        srcX2 = (uint16_t)(d->tileX + d->imageWidth * xB / d->params.viewWidth);
                        srcY2 = (uint16_t)(d->imageHeight * rowD / d->params.viewHeight);
                        chromaIdx1 = chromaStride * (srcY2 >> vShift) + (srcX2 >> hShift);
                        if (!srcX2 || srcX2 == d->params.width - 1)
                            dxSel1 = 0;
                        else
                            dxSel1 = (srcX2 & 1) != 0 ? 1 : -1;
                        cb1 = (int16_t)(10 * cbImage[chromaIdx1]);
                        cr1 = (int16_t)(10 * crImage[chromaIdx1]);
                        chromaIdx2 = (int16_t)dxSel1 + chromaIdx1;
                        cb2 = (int16_t)(3 * cbImage[chromaIdx2] + cb1);
                        cr2 = (int16_t)(3 * crImage[chromaIdx2] + cr1);
                        chromaIdx3 = chromaStride * (int16_t)dySel1 + chromaIdx2;
                        cb3 = (uint16_t)((uint16_t)(3 * cbImage[chromaIdx3] + cb2) >> 4);
                        crSmooth = (uint16_t)(3 * crImage[chromaIdx3] + cr2) >> 4;
                        yVal = lumaImage[lumaStride * srcY2 + srcX2];
                        *(uint16_t *)&out[2 * outIdx++] = (uint16_t)(
                            (rangeR[d->lutCrR[crSmooth] + yVal] << 10)
                          | (32 * rangeG[((d->lutCrG[crSmooth] + d->lutCbG[cb3]) >> 16) + yVal])
                          | rangeB[d->lutCbB[cb3] + yVal]);
                    }
                }
            } else {
                for (row4 = 0; row4 < (int)d->params.height; ++row4) {
                    if (!row4 || row4 == d->params.height - 1)
                        dySel2 = 0;
                    else
                        dySel2 = (row4 & 1) != 0 ? 1 : -1;
                    for (xH = d->tileX; xH < d->params.width + d->tileX; ++xH) {
                        chromaIdx4 = chromaStride * (row4 >> vShift) + (xH >> hShift);
                        if (!xH || xH == d->params.width - 1)
                            dxSel2 = 0;
                        else
                            dxSel2 = (xH & 1) != 0 ? 1 : -1;
                        cb4 = (int16_t)(10 * cbImage[chromaIdx4]);
                        cr3 = (int16_t)(10 * crImage[chromaIdx4]);
                        chromaIdx5 = (int16_t)dxSel2 + chromaIdx4;
                        cb5 = (int16_t)(3 * cbImage[chromaIdx5] + cb4);
                        cr4 = (int16_t)(3 * crImage[chromaIdx5] + cr3);
                        chromaIdx6 = chromaStride * (int16_t)dySel2 + chromaIdx5;
                        cb6 = (uint16_t)((uint16_t)(3 * cbImage[chromaIdx6] + cb5) >> 4);
                        crSmooth2 = (uint16_t)(3 * crImage[chromaIdx6] + cr4) >> 4;
                        yVal2 = lumaImage[lumaStride * row4 + xH];
                        *(uint16_t *)&out[2 * outIdx++] = (uint16_t)(
                            (rangeR[d->lutCrR[crSmooth2] + yVal2] << 10)
                          | (32 * rangeG[((d->lutCrG[crSmooth2] + d->lutCbG[cb6]) >> 16) + yVal2])
                          | rangeB[d->lutCbB[cb6] + yVal2]);
                    }
                }
            }
        } else {
            /* 3 bytes per pixel. Format 2 without flag 0x08 / 0x10 also takes
             * this path and writes 3 bytes per pixel into a 2-byte-per-pixel
             * tile buffer (overflow), with the 5-bit range table. */
            for (rowE = 0; rowE < (int)d->params.height; ++rowE) {
                if (!rowE || rowE == d->params.height - 1)
                    dySel3 = 0;
                else
                    dySel3 = (rowE & 1) != 0 ? 1 : -1;
                for (xF = d->tileX; xF < d->params.width + d->tileX; ++xF) {
                    yVal3 = lumaImage[lumaStride * rowE + xF];
                    if ((d->params.flags & 0x18) == 8) {
                        cb7 = cbImage[chromaStride * (rowE >> vShift) + (xF >> hShift)];
                        cr5 = crImage[chromaStride * (rowE >> vShift) + (xF >> hShift)];
                    } else {
                        chromaIdx7 = chromaStride * (rowE >> vShift) + (xF >> hShift);
                        if (!xF || xF == d->params.width - 1)
                            dxSel3 = 0;
                        else
                            dxSel3 = (xF & 1) != 0 ? 1 : -1;
                        cb8 = (int16_t)(10 * cbImage[chromaIdx7]);
                        cr6 = (int16_t)(10 * crImage[chromaIdx7]);
                        chromaIdx8 = (int16_t)dxSel3 + chromaIdx7;
                        cb9 = (int16_t)(3 * cbImage[chromaIdx8] + cb8);
                        cr7 = (int16_t)(3 * crImage[chromaIdx8] + cr6);
                        chromaIdx9 = chromaStride * (int16_t)dySel3 + chromaIdx8;
                        cb7 = (uint16_t)((uint16_t)(3 * cbImage[chromaIdx9] + cb9) >> 4);
                        cr5 = (uint16_t)((uint16_t)(3 * crImage[chromaIdx9] + cr7) >> 4);
                    }
                    out[outIdx] = rangeR[d->lutCrR[cr5] + lumaImage[lumaStride * rowE + xF]];
                    outIdx2 = outIdx + 1;
                    out[outIdx2] = rangeG[((d->lutCrG[cr5] + d->lutCbG[cb7]) >> 16) + yVal3];
                    out[++outIdx2] = rangeB[d->lutCbB[cb7] + yVal3];
                    outIdx = outIdx2 + 1;
                }
            }
        }
    }

    d->tileX = (uint16_t)(d->tileX + d->srcTileWidth);
    if (d->tileX == d->imageWidth) {
        d->tileX = 0;
        d->tileY = (uint16_t)(d->tileY + d->srcTileHeight);
    }
    return 1;
}
