/**
 * @file backdrop_core.c
 * @brief Core backdrop bodies + storage globals (id mgmt, MakeMipName,
 *        Create / CreateDefault, Init / FadeIn / Shutdown, screenshot
 *        and memory-statistics helpers).
 *
 * Self-contained TU: depends only on hal (CreateMaterial), gsys
 * (Malloc/free), and layers (Insert / SetVisible / Remove). No
 * jpeg / data / math callees here.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#include <windows.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "backdrop/backdrop.h"
#include "gsys/memory.h"
#include "hal/debug_font.h"
#include "hal/material.h"
#include "hal/surface.h"
#include "hal/view.h"
#include "layers/layers.h"

/* fopen mode strings (binary .rdata RB_5EA8C0 / WB_5EA8C4). */
static const char RB_5EA8C0[] = "rb";
static const char WB_5EA8C4[] = "wb";

/* ================================================================== */
/*  Storage                                                            */
/* ================================================================== */

/** Original: 0x646220. */
char backdrop_NextId_646220 = 0;

/** Original: 0x6461D8. Static 64-byte buffer used by @c MakeMipName. */
static char backdrop_MipNameBuf_6461D8[64];

/** Original: 0x646218. */
float backdrop_FrameScale_646218 = 0.0f;

/** Original: 0x646224. */
struct backdrop *backdrop_Active_646224 = NULL;

/** Original: 0x646228. Frames spent at full alpha (FadeIn). */
char backdrop_FullAlphaFrames_646228 = 0;

/** Original: 0x64622C. */
struct backdrop *backdrop_TheLayer_64622C = NULL;

/** Original: 0x5EAE9C. "alpha" suffix used by @c MakeMipName. */
const char backdrop_str_Alpha_5EAE9C[6] = "alpha";

/* ================================================================== */
/*  Trivial accessors                                                  */
/* ================================================================== */

char backdrop_FreeId_42838D(void) {
    return --backdrop_NextId_646220;
}

struct layer *backdrop_GetLayer_42839E(struct backdrop *b) {
    return b->layer;
}

/* ================================================================== */
/*  MakeMipName                                                        */
/* ================================================================== */

char *backdrop_MakeMipName_4283D9(char *filename) {
    size_t base;
    size_t i;

    strcpy(backdrop_MipNameBuf_6461D8, filename);
    base = strlen(backdrop_MipNameBuf_6461D8);
    for (i = 0; i < strlen(backdrop_str_Alpha_5EAE9C) + 1; ++i) {
        backdrop_MipNameBuf_6461D8[i + base] = backdrop_str_Alpha_5EAE9C[i];
    }
    return backdrop_MipNameBuf_6461D8;
}

/* ================================================================== */
/*  Create -- tile-mode 64x16 single-mat default backdrop              */
/* ================================================================== */

struct backdrop *backdrop_Create_42844C(int16_t width, int16_t height) {
    /* The binary points texInfo.name at its own .data string literal
     * (P____PATTERN_5EAEBC, "P____") and rewrites byte [1] in place on
     * every call; a static mutable copy reproduces that. */
    static char         texName[] = "P____";
    struct hal_tex_info texInfo;
    struct hal_material material;
    struct backdrop    *b;
    struct layer       *layer;
    size_t              blockSize;
    int16_t             materialId;
    unsigned int        i;

    /* Material descriptor reset. */
    material.type       = 1;
    material.index      = 0;
    material.ambient = 1.0f;
    material.diffuse  = 1.0f;
    material.specular       = 0;
    material.shininess    = 0;
    material.field_11   = 0;
    material.field_13   = 0;
    strcpy(material.name, "P____");
    memset(&material.name[6], 0, 10);

    /* Texture descriptor reset. */
    memset(&texInfo, 0, 36);
    texInfo.name                    = texName;
    texInfo.width                   = 0;
    texInfo.height                  = 0;
    texInfo.texture_format.level  = 1;
    texInfo.texture_format.alphaMapScaleExp  = 0;
    texInfo.texture_format.formatWord  = 4;
    texInfo.transparentColorR      = 0;
    texInfo.transparentColorG      = 0;
    texInfo.transparentColorB      = 0;
    texInfo.transparentColorA                = 0;

    assert(((width & 0x3F) == 0 && (height & 0xF) == 0)
           && "backdrop_Create: width%64==0 && height%16==0");

    b = (struct backdrop *)gsys_Malloc_5846F0(sizeof(struct backdrop), 0);
    assert(b != NULL && "backdrop_Create: backdrop alloc failed");
    memset(b, 0, sizeof(*b));
    b->tileWidth     = 64;
    b->tileHeight    = 16;
    b->nibblesPerPixel = 1;
    b->tileCount     = (width  / (uint16_t)b->tileWidth)
                     * (height / (uint16_t)b->tileHeight);

    b->materialIds = (int16_t *)gsys_Malloc_5846F0(
            (unsigned int)(2 * b->tileCount), 0);
    assert(b->materialIds != NULL && "backdrop_Create: materialIds alloc failed");

    b->layer = (struct layer *)gsys_Malloc_5846F0(sizeof(struct layer), 0);
    layer = b->layer;
    assert(layer != NULL && "backdrop_Create: layer alloc failed");
    memset(layer, 0, sizeof(*layer));

    layer->layerMap = (uint16_t *)gsys_Malloc_5846F0(
            (unsigned int)(2 * b->tileCount), 0);
    assert(layer->layerMap != NULL && "backdrop_Create: layerMap alloc failed");

    blockSize = (size_t)((uint16_t)b->nibblesPerPixel
                       * (uint16_t)b->tileHeight
                       * (uint16_t)b->tileWidth) / 2u;
    assert(blockSize <= 0x1000u && "backdrop_Create: blocksize <= 4096");

    texInfo.width                  = b->tileWidth;
    texInfo.height                 = b->tileHeight;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.alphaMapScaleExp = 0;
    texInfo.data                   = (uint8_t *)gsys_Malloc_5846F0((unsigned int)blockSize, 0);
    assert(texInfo.data != NULL && "backdrop_Create: texInfo.data alloc failed");
    memset(texInfo.data, 255, blockSize);

    texInfo.name[1]   = (char)(backdrop_NextId_646220 + 65);
    material.name[1]  = (char)(backdrop_NextId_646220 + 65);
    materialId        = hal_CreateMaterial_5698B0(&material, &texInfo, 1);
    *b->materialIds   = materialId;
    *layer->layerMap  = (uint16_t)*b->materialIds;
    assert((uint16_t)*b->materialIds != 0xFFFF
           && "backdrop_Create: hal_CreateMaterial returned HAL_MATERR");

    gsys_free_584960(texInfo.data);

    layer->xTileCount = (uint16_t)(width  / (uint16_t)b->tileWidth);
    layer->yTileCount = (uint16_t)(height / (uint16_t)b->tileHeight);
    layer->yScale     = 1.0f;
    layer->xScale     = 1.0f;
    for (i = 1; i < (unsigned int)b->tileCount; ++i) {
        layer->layerMap[i]  = (uint16_t)*layer->layerMap;
        b->materialIds[i]   = -1;
    }
    b->id = backdrop_NextId_646220++;
    return b;
}

/* ================================================================== */
/*  CreateDefault                                                      */
/* ================================================================== */

void backdrop_CreateDefault_428840(void) {
    backdrop_TheLayer_64622C = backdrop_Create_42844C(64, 16);
}

/* ================================================================== */
/*  Init -- one-shot setup of the default backdrop                     */
/* ================================================================== */

void backdrop_Init_428856(struct layers_pool    *pool,
                          struct hal_scene_view *view,
                          float                  frameRate) {
    struct layer *layer;

    if (backdrop_Active_646224) {
        return;
    }

    backdrop_FullAlphaFrames_646228 = 0;
    backdrop_FrameScale_646218      = frameRate * 30.0f;

    assert(backdrop_TheLayer_64622C != NULL
           && "backdrop_Init: backdrop_TheLayer_64622C must be set");

    backdrop_Active_646224 = backdrop_TheLayer_64622C;
    layer = backdrop_GetLayer_42839E(backdrop_TheLayer_64622C);

    /* Viewport width / height (+0x10 / +0x14). */
    layer->xScale     = (float)((double)view->viewportWidth / 64.0);
    layer->yScale     = (float)((double)view->viewportHeight / 16.0);
    layer->left       = (float)(-((double)view->viewportWidth / 2.0));
    layer->top        = (float)(-((double)view->viewportHeight / 2.0));
    layer->zOffset   = -100.0f;
    layer->properties |= 0x2400003u;
    layer->properties |= 0x20u;

    layers_Insert_43A665(pool, layer, 0);
    layers_SetVisible_43A922(pool, layer, 1);
}

/* ================================================================== */
/*  FadeIn -- per-frame alpha increment                                */
/* ================================================================== */

char backdrop_FadeIn_42896B(struct layers_pool    *unused1,
                            struct hal_scene_view *unused2,
                            float                  deltaTime) {
    double accumulated;
    float  next;

    (void)unused1;
    (void)unused2;

    if (!backdrop_Active_646224) {
        return 0;
    }

    accumulated = (double)backdrop_FrameScale_646218 * (double)deltaTime
                + (double)backdrop_Active_646224->layer->color.a;

    if (accumulated < 255.0) {
        next = (float)accumulated;
        backdrop_Active_646224->layer->color.a = (uint8_t)(int64_t)next;
    } else {
        backdrop_Active_646224->layer->color.a = (uint8_t)0xFF;
        if ((uint8_t)++backdrop_FullAlphaFrames_646228 > 0xAu) {
            return 1;
        }
    }
    return 0;
}

/* ================================================================== */
/*  Shutdown                                                           */
/* ================================================================== */

void backdrop_Shutdown_4289F1(struct layers_pool *pool) {
    if (backdrop_Active_646224) {
        layers_Remove_43A806(pool, backdrop_Active_646224->layer);
        backdrop_FreeId_42838D();
        backdrop_Active_646224 = NULL;
    }
}

/* ================================================================== */
/*  IsActive / SetPosition / CopyTilesFromSlice                        */
/* ================================================================== */

int backdrop_IsActive_42895A(void) {
    return backdrop_Active_646224 != NULL;
}

float backdrop_GetTransparency_428A2C(void) {
    /* Not called from anywhere in the executable. */
    if (backdrop_Active_646224) {
        return (float)(1.0 - (double)backdrop_Active_646224->layer->color.a / 255.0);
    }
    return 1.0f;
}

void backdrop_SetPosition_4283A9(struct backdrop *b, int16_t left, int16_t top) {
    b->layer->left = left;
    b->layer->top  = top;
}

void backdrop_CopyTilesFromSlice_427C52(struct backdrop *dst,
                                        struct backdrop *src,
                                        uint16_t         srcStartIdx) {
    int available = src->tileCount - 1;

    for (int i = 0; i < dst->tileCount; ++i)
    {
        /* Guard: a source with fewer tiles gives its last one for the rest, and one without a picture gives none. The
           original reads past the list. */
        int tile = srcStartIdx + i < available ? srcStartIdx + i : available;

        dst->materialIds[i] = (int16_t)(tile >= 0 ? src->materialIds[tile] : -1);
        dst->layer->layerMap[i] = (uint16_t)dst->materialIds[i];
    }
}

void backdrop_SwapTile(struct backdrop *a, struct backdrop *b, int tile)
{
    int16_t material;
    uint16_t mapped;

    /* Guard: a mod may give the two backdrops pictures of different sizes. */
    if (tile < 0 || tile >= a->tileCount || tile >= b->tileCount)
    {
        return;
    }

    material = a->materialIds[tile];
    a->materialIds[tile] = b->materialIds[tile];
    b->materialIds[tile] = material;
    mapped = a->layer->layerMap[tile];
    a->layer->layerMap[tile] = b->layer->layerMap[tile];
    b->layer->layerMap[tile] = mapped;
}

uint16_t backdrop_GetTileMaterial(const struct backdrop *b, int tile)
{
    return b->layer->layerMap[tile < b->tileCount ? tile : b->tileCount - 1];
}

/* ================================================================== */
/*  Binary-parity no-ops / stubs                                       */
/* ================================================================== */

void backdrop_null_428A6D(void) {
    /* no-op in the binary */
}

void backdrop_null_428A72(void) {
    /* no-op in the binary */
}

char backdrop_null_428A94(uint8_t *flagOut) {
    *flagOut = 0;
    return 1;
}

/* ================================================================== */
/*  WriteScreenshotBmp -- framebuffer -> numbered 24-bit BMP           */
/* ================================================================== */

void backdrop_WriteScreenshotBmp_426D20(const char *name) {
    void                      *pixels;
    void                      *rowBuf;
    uint16_t                   outWidth;
    uint16_t                   outHeight;
    uint8_t                    outBpp;
    struct backdrop_bmp_header hdr;
    char                       fileName[80];
    FILE                      *Stream;   /* probe handle, then the output file */
    int                        fileSize;
    int                        i;
    int                        j;
    int                        x;
    uint8_t                   *dstCursor;
    char                      *srcCursor;

    if (!hal_CaptureScreenshot_56F060(&pixels, &outWidth, &outHeight, &outBpp)) {
        return;
    }

    fileSize = 3 * outHeight * outWidth + 26;

    /* BITMAPFILEHEADER (14 B) + OS/2 BITMAPCOREHEADER (12 B). */
    hdr.file.bfType      = 0x4D42;            /* "BM" */
    hdr.file.bfSize      = (uint32_t)fileSize;
    hdr.file.bfReserved2 = 0;
    hdr.file.bfReserved1 = 0;
    hdr.file.bfOffBits   = 26;
    hdr.core.bcSize      = 12;
    hdr.core.bcWidth     = outWidth;
    hdr.core.bcHeight    = outHeight;
    hdr.core.bcPlanes    = 1;
    hdr.core.bcBitCount  = 24;

    /* Probe "<name>%03d.bmp" for the first unused index (0..99). */
    for (i = 0; i < 100; ++i) {
        sprintf(fileName, "%s%03d.bmp", name, i);
        Stream = fopen(fileName, RB_5EA8C0);
        if (!Stream) {
            break;
        }
        fclose(Stream);
    }

    rowBuf = gsys_Malloc_5846F0(3 * outWidth, 0);
    if (rowBuf) {
        Stream = fopen(fileName, WB_5EA8C4);
        if (Stream) {
            fwrite(&hdr, 0x1Au, 1u, Stream);
            for (j = 0; j < outHeight; ++j) {
                x         = 0;
                dstCursor = (uint8_t *)rowBuf;
                /* source row, bottom-up (BMP stores the last row first) */
                srcCursor = (char *)pixels + 3 * outWidth * (outHeight - 1 - j);
                while (x < outWidth) {
                    dstCursor[0] = (uint8_t)srcCursor[2];   /* BMP is BGR: swap R<->B */
                    dstCursor[1] = (uint8_t)srcCursor[1];
                    dstCursor[2] = (uint8_t)srcCursor[0];
                    ++x;
                    srcCursor += 3;
                    dstCursor += 3;
                }
                /* rows are NOT padded to a multiple of 4 bytes */
                fwrite(rowBuf, outWidth, 3u, Stream);
            }
            fclose(Stream);
        }
        gsys_free_584960(rowBuf);
    }
    gsys_free_584960(pixels);
}

/* ================================================================== */
/*  DrawMemoryStatsOverlay -- avail phys/virt + GSYS heap used         */
/* ================================================================== */

char backdrop_DrawMemoryStatsOverlay_427007(void) {
    MEMORYSTATUS memStatus;
    char         text[80];
    int          freeBytes;

    memStatus.dwLength = 32;
    GlobalMemoryStatus(&memStatus);
    sprintf(text, "Available: Phys: %d\n           Virt: %d",
            (int)memStatus.dwAvailPhys, (int)memStatus.dwAvailVirtual);
    hal_DrawDebugString_56F5C0(text);

    freeBytes = gsys_GetCurrentFreeMemory_584B00();
    sprintf(text, "GSYS-used: %d", 0x4000000 - freeBytes);
    return hal_DrawDebugString_56F5C0(text);
}
