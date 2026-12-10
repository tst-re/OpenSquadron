/**
 * @file backdrop_shadow.c
 * @brief Gradient-material creation + shadow-layer pool insertion +
 *        per-frame shadow update.
 *
 * Self-contained TU: depends on hal (CreateMaterial), gsys
 * (Malloc), layers (Insert / SetVisible / GetVisible), and math
 * (SmoothStep). All callees are real ports.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "backdrop/backdrop.h"
#include "gsys/memory.h"
#include "hal/material.h"
#include "hal/types.h"
#include "layers/layers.h"
#include "math/misc.h"

/* ================================================================== */
/*  Storage -- gradient material IDs                                   */
/* ================================================================== */

/** Original: 0x64621C. */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. The shipped load
 * image has zeros there, so they are zero-initialised here (same case as
 * fonts_emptyText_6477E8 in frontend/fonts/src/fonts_glyph.c).
 */
int16_t backdrop_ShadowLR_Mat_64621C = 0;

/** Original: 0x6461D0. */
int16_t backdrop_ShadowTD_Mat_6461D0 = 0;

/* ================================================================== */
/*  CreateGradientMaterials                                            */
/* ================================================================== */

void backdrop_CreateGradientMaterials_428AA1(float maxBrightness) {
    /* Mutable name buffers for the two texInfo.name pointers (binary
     * uses globals @c GRAD1A_5EB15C / @c GRAD2A_5EB16C). */
    char                gradLRName[] = "GRAD1A";
    char                gradTDName[] = "GRAD2A";
    struct hal_material lrMaterial;
    struct hal_material tdMaterial;
    struct hal_tex_info lrTexInfo;
    struct hal_tex_info tdTexInfo;
    uint8_t             alphaTD[512];     /* [8 * i + j]  */
    uint8_t             alphaLR[512];     /* [64 * j + i] */
    uint8_t             colorData[512];   /* 0xFF everywhere */
    unsigned int        i;
    unsigned int        j;
    float               t;
    double              gradient;
    float               gradientClamped;

    /* GRAD1 material descriptor. */
    lrMaterial.type       = 1;
    lrMaterial.index      = 0;
    lrMaterial.ambient = 1.0f;
    lrMaterial.diffuse  = 1.0f;
    lrMaterial.specular       = 0;
    lrMaterial.shininess    = 0;
    lrMaterial.field_11   = 0;
    lrMaterial.field_13   = 0;
    strcpy(lrMaterial.name, "GRAD1");
    memset(&lrMaterial.name[6], 0, 10);

    /* GRAD2 material descriptor. */
    tdMaterial.type       = 1;
    tdMaterial.index      = 0;
    tdMaterial.ambient = 1.0f;
    tdMaterial.diffuse  = 1.0f;
    tdMaterial.specular       = 0;
    tdMaterial.shininess    = 0;
    tdMaterial.field_11   = 0;
    tdMaterial.field_13   = 0;
    strcpy(tdMaterial.name, "GRAD2");
    memset(&tdMaterial.name[6], 0, 10);

    /* GRAD1 texInfo (LR, 64x8). */
    memset(&lrTexInfo, 0, 36);
    lrTexInfo.name                   = gradLRName;
    lrTexInfo.width                  = 64;
    lrTexInfo.height                 = 8;
    lrTexInfo.texture_format.level = 1;
    lrTexInfo.texture_format.alphaMapScaleExp = 0;
    lrTexInfo.texture_format.formatWord = 1029;
    lrTexInfo.transparentColorR      = 0;
    lrTexInfo.transparentColorG      = 0;
    lrTexInfo.transparentColorB      = 0;
    lrTexInfo.transparentColorA      = 0;

    /* GRAD2 texInfo (TD, 8x64). */
    memset(&tdTexInfo, 0, 36);
    tdTexInfo.name                   = gradTDName;
    tdTexInfo.width                  = 8;
    tdTexInfo.height                 = 64;
    tdTexInfo.texture_format.level = 1;
    tdTexInfo.texture_format.alphaMapScaleExp = 0;
    tdTexInfo.texture_format.formatWord = 1029;
    tdTexInfo.transparentColorR      = 0;
    tdTexInfo.transparentColorG      = 0;
    tdTexInfo.transparentColorB      = 0;
    tdTexInfo.transparentColorA      = 0;

    /* Main plane colorData = 0xFF; second plane = the gradient, written
     * as alphaTD[8 * i + j] (8 wide) and alphaLR[64 * j + i] (64 wide). */
    for (i = 0; i < 0x40; ++i) {
        for (j = 0; j < 8; ++j) {
            colorData[8 * i + j] = (uint8_t)0xFF;
            t        = (float)((double)i / 64.0);
            gradient = math_SmoothStep_43D9C4(t) * 1746.0;
            gradientClamped = (float)gradient;
            if (gradient > (double)maxBrightness) {
                gradientClamped = maxBrightness;
            }
            alphaTD[8 * i + j]  = (uint8_t)(int64_t)gradientClamped;
            alphaLR[64 * j + i] = (uint8_t)(int64_t)gradientClamped;
        }
    }

    tdTexInfo.data        = colorData;
    tdTexInfo.field_4     = (int)(intptr_t)alphaTD;
    lrTexInfo.data        = colorData;
    lrTexInfo.field_4     = (int)(intptr_t)alphaLR;

    backdrop_ShadowLR_Mat_64621C = hal_CreateMaterial_5698B0(&lrMaterial, &lrTexInfo, 1);
    assert((uint16_t)backdrop_ShadowLR_Mat_64621C != 0xFFFF
           && "backdrop_CreateGradientMaterials: GRAD1 material creation failed");

    backdrop_ShadowTD_Mat_6461D0 = hal_CreateMaterial_5698B0(&tdMaterial, &tdTexInfo, 1);
    assert((uint16_t)backdrop_ShadowTD_Mat_6461D0 != 0xFFFF
           && "backdrop_CreateGradientMaterials: GRAD2 material creation failed");
}

/* ================================================================== */
/*  AddToPool                                                          */
/* ================================================================== */

void backdrop_AddToPool_428E4F(struct layers_pool *pool,
                               struct backdrop    *b,
                               float               param,
                               uint8_t             order) {
    struct layer *parentLayer = backdrop_GetLayer_42839E(b);
    backdrop_InsertShadowLayers_428EA3(pool,
                                       &b->shadowInfo,
                                       parentLayer,
                                       (int16_t)b->image->width,
                                       (int16_t)b->image->height,
                                       param,
                                       order);
}

/* ================================================================== */
/*  InsertShadowLayers                                                 */
/* ================================================================== */

void backdrop_InsertShadowLayers_428EA3(struct layers_pool          *pool,
                                        struct backdrop_shadow_info *info,
                                        struct layer                *parentLayer,
                                        int16_t                      imageWidth,
                                        int16_t                      imageHeight,
                                        float                        param,
                                        uint8_t                      order) {
    struct layer *lrShadow;   /* shadowLayers[0]: strip below the image */
    struct layer *tdShadow;   /* shadowLayers[1]: strip right of the image */

    assert(info->shadowLayers[0] == NULL
           && "backdrop_InsertShadowLayers: shadowLayers[0] must be NULL on entry");
    assert(info->shadowLayers[1] == NULL
           && "backdrop_InsertShadowLayers: shadowLayers[1] must be NULL on entry");

    lrShadow = (struct layer *)gsys_Malloc_5846F0(sizeof(struct layer), 0);
    info->shadowLayers[0] = lrShadow;
    tdShadow = (struct layer *)gsys_Malloc_5846F0(sizeof(struct layer), 0);
    info->shadowLayers[1] = tdShadow;
    assert(lrShadow != NULL && tdShadow != NULL
           && "backdrop_InsertShadowLayers: shadow-layer alloc failed");

    memset(lrShadow, 0, sizeof(*lrShadow));
    memset(tdShadow, 0, sizeof(*tdShadow));

    info->param       = param;
    info->parentLayer = parentLayer;
    info->imageWidth  = (uint16_t)imageWidth;
    info->imageHeight = (uint16_t)imageHeight;

    lrShadow->layerMap   = (uint16_t *)&backdrop_ShadowLR_Mat_64621C;
    tdShadow->layerMap   = (uint16_t *)&backdrop_ShadowTD_Mat_6461D0;
    tdShadow->yTileCount = 1;
    tdShadow->xTileCount = 1;
    lrShadow->yTileCount = 1;
    lrShadow->xTileCount = 1;
    /* HAL_LAYER_TRANSLUCENT | HAL_LAYER_USE_COLOR | HAL_LAYER_PRIORITY_TOP */
    tdShadow->properties = 0x23;
    lrShadow->properties = 0x23;

    layers_Insert_43A665(pool, lrShadow, order);
    layers_Insert_43A665(pool, tdShadow, order);
}

/* ================================================================== */
/*  UpdateShadows                                                      */
/* ================================================================== */

void backdrop_UpdateShadows_428FF4(struct layers_pool *parentPool,
                                   struct layers_pool *shadowPool,
                                   struct backdrop    *b,
                                   float               offset) {
    backdrop_UpdateShadowLayers_42901D(parentPool, shadowPool,
                                       &b->shadowInfo, offset);
}

/* ================================================================== */
/*  UpdateShadowLayers                                                 */
/* ================================================================== */

void backdrop_UpdateShadowLayers_42901D(struct layers_pool          *parentPool,
                                        struct layers_pool          *shadowPool,
                                        struct backdrop_shadow_info *info,
                                        float                        offset) {
    struct layer *bottomShadow;   /* shadowLayers[0] */
    struct layer *rightShadow;    /* shadowLayers[1] */
    struct layer *parentLayer;
    char          shadowVisible;

    bottomShadow = info->shadowLayers[0];
    rightShadow  = info->shadowLayers[1];
    parentLayer  = info->parentLayer;

    bottomShadow->xScale = (float)(((double)info->imageWidth + (double)info->param) / 64.0);
    bottomShadow->yScale = (float)((double)info->param / 8.0);
    rightShadow->xScale  = (float)((double)info->param / 8.0);
    /* The 0.0 * param term is in the original code and adds nothing. */
    rightShadow->yScale  = (float)(((double)info->imageHeight + 0.0 * (double)info->param / 2.0) / 64.0);

    bottomShadow->xScale = bottomShadow->xScale * parentLayer->xScale;
    rightShadow->xScale  = rightShadow->xScale  * parentLayer->xScale;
    bottomShadow->yScale = bottomShadow->yScale * parentLayer->yScale;
    rightShadow->yScale  = rightShadow->yScale  * parentLayer->yScale;

    bottomShadow->left = parentLayer->left + offset;
    bottomShadow->top  = (float)((double)parentLayer->top + (double)offset
                                 + (double)info->imageHeight * (double)parentLayer->yScale);
    rightShadow->left  = (float)((double)parentLayer->left + (double)offset
                                 + (double)info->imageWidth * (double)parentLayer->xScale);
    rightShadow->top   = parentLayer->top + offset;

    rightShadow->color.a  = parentLayer->color.a;
    bottomShadow->color.a = rightShadow->color.a;

    if (bottomShadow->color.a) {
        shadowVisible = layers_GetVisible_43A97D(parentPool, parentLayer);
    } else {
        shadowVisible = 0;
    }
    layers_SetVisible_43A922(shadowPool, bottomShadow, shadowVisible);
    layers_SetVisible_43A922(shadowPool, rightShadow, shadowVisible);
}
