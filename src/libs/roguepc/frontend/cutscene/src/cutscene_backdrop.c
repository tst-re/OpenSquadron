/**
 * @file cutscene_backdrop.c
 * @brief cutscene.lib backdrop + fade layer: tiled backdrop loader/slicer, the
 *        procedural single-colour fade backdrop, the backdrop-layer accessor,
 *        and the close-of-cutscene fade-out lifecycle (begin / tick / end /
 *        query / volume-scale).
 *
 * Faithful 1:1 port of cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

struct backdrop *__cdecl cutscene_LoadBackdrop_431F8F(const char *name, int16_t tileWidth, int16_t tileHeight, char useAlpha)
{
    struct backdrop_image *image;
    int16_t v5;
    unsigned int j;
    unsigned int v8;
    char Destination[8];
    struct hal_tex_info textInfo;
    struct layer *v11;
    unsigned int i;
    char v13[8];
    char Buffer[64];
    int v15;
    char *v16;
    struct backdrop *b;
    struct hal_material material;

    b = gsys_Malloc_5846F0(0x38u, 256);
    if ( !b )
        _assert(B_5EE610, CUTSCENE_C_5EE5DC, 4444);
    memset(b, 0, 0x38u);
    sprintf(Buffer, "backdrop/%s", name);
    /* Guard: the picture is checked. */
    image = data_LoadPicture(Buffer, DATA_PICTURE_FORMAT_OF_FILE, tileWidth, tileHeight);
    b->image = image;
    if ( !b->image )
        _assert(B_IMAGE_5EE654, CUTSCENE_C_5EE620, 4449);
    b->data.flags = 0;
    b->tileWidth = tileWidth;
    b->tileHeight = tileHeight;
    b->id = cutscene_BackdropIdCounter_6477A8++;
    v15 = 256;
    b->nibblesPerPixel = 2;
    if ( (b->image->format & 0xF) == 0 )
    {
        b->nibblesPerPixel = 1;
        v15 = 16;
    }
    if ( (b->image->format & 0xF) == 2 )
        b->nibblesPerPixel = 4;
    if ( (b->image->format & 0xF) == 3 )
        b->nibblesPerPixel = 8;
    b->tileCount = (b->image->width + b->tileWidth - 1) / b->tileWidth;
    b->tileCount *= (b->image->height + b->tileHeight - 1) / b->tileHeight;
    b->materialIds = gsys_Malloc_5846F0(2 * b->tileCount, 256);
    if ( !b->materialIds )
        _assert(B_MATERIALIDS_5EE694, CUTSCENE_C_5EE660, 4469);
    for ( i = 0; i < (unsigned int)b->tileCount; ++i )
        b->materialIds[i] = -1;
    v11 = gsys_Malloc_5846F0(0x30u, 256);
    b->layer = v11;
    if ( !b->layer )
        _assert(B_LAYER_5EE6D8, CUTSCENE_C_5EE6A4, 4472);
    memset(b->layer, 0, 0x30u);
    b->layer->layerMap = gsys_Malloc_5846F0(2 * b->tileCount, 256);
    if ( !b->layer->layerMap )
        _assert(B_LAYER_MAP_5EE718, CUTSCENE_C_5EE6E4, 4475);
    strcpy(Destination, P____PATTERN_5EE728);
    strcpy(v13, Q_FORMAT_5EE730);
    Destination[1] = b->id + 65;
    v13[1] = b->id + 65;
    memset(&material, 0, 0x24u);
    memset(&textInfo, 0, 0x34u);
    strcpy(material.name, Destination);
    textInfo.name = v13;
    textInfo.width = b->tileWidth;
    textInfo.height = b->tileHeight;
    textInfo.texture_format.level = 1;
    textInfo.texture_format.formatWord = (useAlpha != 0 ? 0x2000 : 0) | b->image->format;
    textInfo.palette_offset = (int)(intptr_t)b->image->payload;
    textInfo.data = gsys_Malloc_5846F0(b->nibblesPerPixel * b->tileHeight * b->tileWidth / 2, 256);
    if ( !textInfo.data )
        _assert(TEX_INFO_DATA_0_5EE76C, CUTSCENE_C_5EE738, 4495);
    v16 = (char *)&b->image->payload[v15 * ((b->image->format < 0) + 3)];
    if ( (b->image->format & 0xF) == 4
      || (b->image->format & 0xF) == 5
      || (b->image->format & 0xF) == 2
      || (b->image->format & 0xF) == 3 )
    {
        v16 = (char *)b->image->payload;
    }
    for ( i = 0; i < (unsigned int)b->tileCount; ++i )
    {
        sprintf(&material.name[2], "%03ld", i);
        sprintf(textInfo.name + 2, "%03ld", i);
        v8 = (b->nibblesPerPixel
            * (b->image->width * b->tileHeight * (i / (b->image->width / b->tileWidth))
             + b->tileWidth * (i % (b->image->width / b->tileWidth)))) >> 1;
        for ( j = 0; j < (unsigned int)b->tileHeight; ++j )
            memcpy(
                &textInfo.data[(b->nibblesPerPixel * b->tileWidth * j) >> 1],
                &v16[((b->nibblesPerPixel * b->image->width * j) >> 1) + v8],
                b->nibblesPerPixel * b->tileWidth / 2);
        v5 = hal_CreateMaterial_5698B0(&material, &textInfo, 1);
        v11->layerMap[i] = v5;
        b->materialIds[i] = v11->layerMap[i];
        if ( b->materialIds[i] == (int16_t)-1 )
            _assert(B_MATERIALIDS_I_NEQ_HAL_MATERR_5EE7C4, CUTSCENE_C_5EE790, 4518);
    }
    gsys_free_584960(textInfo.data);
    v11->xTileCount = b->image->width / b->tileWidth;
    v11->yTileCount = b->image->height / b->tileHeight;
    v11->xScale = 1.0f;
    v11->yScale = 1.0f;
    v11->color.r = (uint8_t)-1;
    v11->color.g = (uint8_t)-1;
    v11->color.b = (uint8_t)-1;
    v11->color.a = (uint8_t)-1;
    gsys_free_584960(b->image);
    b->image = 0;
    return b;
}

struct layer *__cdecl cutscene_GetBackdropLayer_43266F(struct backdrop *backdrop)
{
    return backdrop->layer;
}

void __cdecl cutscene_BeginFadeOut_43267A(struct layers_pool *pool, struct hal_scene_view *sceneView, float fadeRatePerSec)
{
    struct layer *layer;

    if ( !cutscene_Backdrop_6477AC )
    {
        cutscene_FadeOutHoldCounter_6477B0 = 0;
        cutscene_FadeOutRate_6467A8 = fadeRatePerSec * 30.0f;
        cutscene_Backdrop_6477AC = cutscene_CreateFadeBackdrop_432753(64, 16);
        layer = cutscene_GetBackdropLayer_43266F(cutscene_Backdrop_6477AC);
        layer->xScale = sceneView->viewportWidth / 64.0f;
        layer->yScale = sceneView->viewportHeight / 16.0f;
        layer->left = -(sceneView->viewportWidth / 2.0f);
        layer->top = -(sceneView->viewportHeight / 2.0f);
        layer->zOffset = -100.0f;
        layer->properties |= 0x2400003u;
        layers_Insert_43A665(pool, layer, 0);
        layers_SetVisible_43A922(pool, layer, 1);
    }
}

struct backdrop *__cdecl cutscene_CreateFadeBackdrop_432753(int16_t width, int16_t height)
{
    uint16_t v2;
    size_t Size;
    struct hal_tex_info texInfo;
    struct layer *layer;
    unsigned int i;
    struct backdrop *b;
    struct hal_material material;

    material.type = 1;
    material.index = 0;
    material.ambient = 1.0f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 0;
    material.field_11 = 0;
    material.field_13 = 0;
    memcpy(material.name, P____PATTERN_5EE7EC, 6);
    memset(&material.name[6], 0, 10);
    memset(&texInfo, 0, 36);
    texInfo.name = P____PATTERN_5EE7FC;
    texInfo.width = 0;
    texInfo.height = 0;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.alphaMapScaleExp = 0;
    texInfo.texture_format.formatWord = 2;
    texInfo.transparentColorR = 0;
    texInfo.transparentColorG = 0;
    texInfo.transparentColorB = 0;
    texInfo.transparentColorA = 0;
    if ( (width & 0x3F) != 0 || (height & 0xF) != 0 )
        _assert(XSIZE_AND_63_EQ_ZERO_AND_YSIZE_AND_15_EQ_ZERO_5EE838, CUTSCENE_C_5EE804, 4557);
    b = gsys_Malloc_5846F0(0x38u, 256);
    if ( !b )
        _assert(B_5EE894, CUTSCENE_C_5EE860, 4561);
    memset(b, 0, 0x38u);
    b->tileWidth = 64;
    b->tileHeight = 16;
    b->nibblesPerPixel = 4;
    b->tileCount = (width + b->tileWidth - 1) / b->tileWidth;
    b->tileCount *= (height + b->tileHeight - 1) / b->tileHeight;
    b->materialIds = gsys_Malloc_5846F0(2 * b->tileCount, 256);
    if ( !b->materialIds )
        _assert(B_MATERIALIDS_5EE8CC, CUTSCENE_C_5EE898, 4570);
    b->layer = gsys_Malloc_5846F0(0x30u, 256);
    layer = b->layer;
    if ( !layer )
        _assert(L_5EE910, CUTSCENE_C_5EE8DC, 4574);
    memset(layer, 0, 0x30u);
    layer->layerMap = gsys_Malloc_5846F0(2 * b->tileCount, 256);
    if ( !layer->layerMap )
        _assert(L_MAP_5EE948, CUTSCENE_C_5EE914, 4577);
    Size = b->nibblesPerPixel * b->tileHeight * b->tileWidth / 2;
    texInfo.width = b->tileWidth;
    texInfo.height = b->tileHeight;
    texInfo.data = gsys_Malloc_5846F0(Size, 256);
    if ( !texInfo.data )
        _assert(TEX_INFO_DATA_0_5EE984, CUTSCENE_C_5EE950, 4584);
    memset(texInfo.data, 255, Size);
    texInfo.name[1] = cutscene_BackdropIdCounter_6477A8 + 65;
    material.name[1] = cutscene_BackdropIdCounter_6477A8 + 65;
    v2 = hal_CreateMaterial_5698B0(&material, &texInfo, 1);
    *b->materialIds = v2;
    *layer->layerMap = *b->materialIds;
    if ( *b->materialIds == (int16_t)-1 )
        _assert(B_MATERIALIDS_0_NEQ_HAL_MATERR_5EE9CC, CUTSCENE_C_5EE998, 4589);
    gsys_free_584960(texInfo.data);
    layer->xTileCount = width / b->tileWidth;
    layer->yTileCount = height / b->tileHeight;
    layer->yScale = 1.0f;
    layer->xScale = 1.0f;
    for ( i = 1; i < (unsigned int)b->tileCount; ++i )
    {
        layer->layerMap[i] = *layer->layerMap;
        b->materialIds[i] = -1;
    }
    b->id = cutscene_BackdropIdCounter_6477A8++;
    return b;
}

int __cdecl cutscene_IsFadingOut_432B46(void)
{
    return cutscene_Backdrop_6477AC != 0;
}

char __cdecl cutscene_TickFadeOut_432B57(struct layers_pool *pool, struct hal_scene_view *sceneView, float dtSeconds)
{
    double v3;
    struct layer *layer;
    float v6;

    (void)pool;
    (void)sceneView;
    if ( cutscene_Backdrop_6477AC )
    {
        v3 = (double)cutscene_FadeOutRate_6467A8 * dtSeconds + cutscene_Backdrop_6477AC->layer->color.a;
        if ( v3 <= 255.0f )
        {
            layer = cutscene_Backdrop_6477AC->layer;
            v6 = (float)v3;
            layer->color.a = (uint8_t)((int32_t)(v6));
        }
        else
        {
            cutscene_Backdrop_6477AC->layer->color.a = (uint8_t)-1;
            if ( ++cutscene_FadeOutHoldCounter_6477B0 > 6u )
                return 1;
        }
    }
    return 0;
}

void __cdecl cutscene_EndFadeOut_432BDD(struct layers_pool *pool)
{
    if ( cutscene_Backdrop_6477AC )
    {
        layers_Remove_43A806(pool, cutscene_Backdrop_6477AC->layer);
        cutscene_Backdrop_6477AC = 0;
    }
}

float __cdecl cutscene_GetFadeVolumeFactor_432C0A(void)
{
    float factor;

    if ( cutscene_Backdrop_6477AC )
        factor = (float)(1.0f - (double)cutscene_Backdrop_6477AC->layer->color.a / 255.0f);
    else
        factor = 1.0f;
    return factor;
}
