/**
 * @file glide_texture.c
 * @brief Glide TMU memory allocator, texture / palette catalog, and pixel-format
 *        conversion dispatcher.
 *
 * Faithful port of the texture-management half of Glide.c
 * (D:\Scoundrel\Code\RoguePC\src\Hal\). Covers the per-TMU free/alloc lists
 * with LRU eviction, texture create/free/upload, palette alloc/free/rotate, the
 * GrTexInfo LOD/aspect computation, and the format-specific converter dispatch
 * that lowers HAL source textures into Glide texel formats.
 */

#include "internal/glide_internal.h"

/** @brief Initialise the per-TMU free lists. */
char glide_InitTMUMemory_56F780(void)
{
    int v0;
    struct glide_tmu_block *v1;

    v0 = 0;
    glide_AllocListHead_72E4E8[0] = 0;
    glide_AllocListHead_72E4E8[1] = 0;
    glide_FreeListHead_72E4F0[0] = 0;
    glide_FreeListHead_72E4F0[1] = 0;
    if ( glide_TextureFlags_72DFC0[0] )
    {
        while ( 1 )
        {
            v1 = (struct glide_tmu_block *)gsys_Malloc_5846F0(0x1Cu, 0);
            if ( !v1 )
                return 0;
            glide_FreeListHead_72E4F0[v0] = v1;
            v1->next = 0;
            v1->prev = 0;
            v1->tmuAddress = glide_TMUMinAddress_72DFC4[v0];
            v1->tmuIndex = (uint8_t)v0;
            v1->size = glide_TMUMaxAddress_72DFCC[v0] - glide_TMUMinAddress_72DFC4[v0];
            ++v0;
            if ( v0 >= glide_TextureFlags_72DFC0[0] )
                break;
        }
    }
    glide_FrameCounter_72DFA4 = 0;
    return 1;
}

/** @brief Free a TMU block, optionally coalescing with an adjacent free block. */
char __fastcall glide_FreeTMUMemory_56F860(struct glide_tmu_block *block, char coalesce)
{
    struct glide_tmu_block *prev;
    struct glide_tmu_block *v3;
    int size;
    int tmuAddress;
    int v6;
    struct glide_tmu_block *v7;
    char result;

    *((uint32_t *)block->ownerTable + block->tmuIndex + 3) = 0;
    prev = block->prev;
    if ( prev )
        prev->next = block->next;
    else
        glide_AllocListHead_72E4E8[block->tmuIndex] = block->next;
    if ( block->next )
        block->next->prev = block->prev;
    if ( coalesce && (v3 = glide_FreeListHead_72E4F0[block->tmuIndex]) != 0 )
    {
        size = block->size;
        tmuAddress = block->tmuAddress;
        while ( 1 )
        {
            v6 = v3->tmuAddress;
            if ( v6 == tmuAddress + size )
            {
                v3->tmuAddress = tmuAddress;
                v3->size += block->size;
                gsys_free_584960(block);
                return 1;
            }
            if ( v6 + v3->size == tmuAddress )
                break;
            v3 = v3->next;
            if ( !v3 )
                goto LABEL_12;
        }
        v3->size += size;
        gsys_free_584960(block);
        return 1;
    }
    else
    {
LABEL_12:
        block->prev = 0;
        v7 = glide_FreeListHead_72E4F0[block->tmuIndex];
        block->next = v7;
        if ( v7 )
            v7->prev = block;
        result = 1;
        glide_FreeListHead_72E4F0[block->tmuIndex] = block;
    }
    return result;
}

/** @brief Allocate TMU memory for a texture. */
char __fastcall glide_AllocTMUMemory_56F930(struct glide_texture *tex)
{
    struct glide_tmu_block *v3;
    struct glide_tmu_block *i;
    struct glide_tmu_block *v9;
    struct glide_tmu_block *v10;
    struct glide_tmu_block *v12;
    struct glide_tmu_block *v14;
    struct glide_tmu_block *v17;
    unsigned int size;
    unsigned int total0;
    unsigned int total1;
    int tmuIndex;
    unsigned int reqSizes[2];

    if ( glide_TextureFlags_72DFC0[0] == 1 )
    {
        tex->tmuHandleMip = 0;
        reqSizes[0] = (glide_api_6D1330.grTexTextureMemRequired(3u, &tex->baseTexInfo) + 2047) & 0xFFFFF800;
        for ( v3 = glide_FreeListHead_72E4F0[0]; v3; v3 = v3->next )
        {
            if ( (unsigned int)v3->size >= reqSizes[0] )
                break;
        }
        return glide_AllocTMUBlock_56FAD0(tex, 0, 0, v3, (int)reqSizes);
    }
    else if ( tex->multiTMU )
    {
        reqSizes[0] = (glide_api_6D1330.grTexTextureMemRequired(3u, &tex->baseTexInfo) + 2047) & 0xFFFFF800;
        reqSizes[1] = (glide_api_6D1330.grTexTextureMemRequired(3u, &tex->mipTexInfo) + 2047) & 0xFFFFF800;
        for ( i = glide_FreeListHead_72E4F0[0]; i; i = i->next )
        {
            if ( (unsigned int)i->size >= reqSizes[0] )
                break;
        }
        if ( !glide_AllocTMUBlock_56FAD0(tex, 0, 0, i, (int)reqSizes) )
            return 0;
        v17 = glide_FreeListHead_72E4F0[1];
        if ( v17 )
        {
            do
            {
                if ( (unsigned int)v17->size >= reqSizes[1] )
                    break;
                v17 = v17->next;
            }
            while ( v17 );
        }
        return glide_AllocTMUBlock_56FAD0(tex, 1, 1, v17, (int)reqSizes) != 0;
    }
    else
    {
        reqSizes[0] = (glide_api_6D1330.grTexTextureMemRequired(3u, &tex->baseTexInfo) + 2047) & 0xFFFFF800;
        v10 = 0;
        total0 = 0;
        for ( v9 = glide_FreeListHead_72E4F0[0]; v9; v9 = v9->next )
        {
            size = v9->size;
            if ( size >= reqSizes[0] && !v10 )
                v10 = v9;
            total0 += size;
        }
        total1 = 0;
        v14 = 0;
        for ( v12 = glide_FreeListHead_72E4F0[1]; v12; v12 = v12->next )
        {
            size = v12->size;
            if ( size >= reqSizes[0] && !v14 )
                v14 = v12;
            total1 += size;
        }
        tmuIndex = 0;
        if ( !v10 || (v14 && total0 < total1) )
        {
            v10 = v14;
            tmuIndex = 1;
        }
        return glide_AllocTMUBlock_56FAD0(tex, tmuIndex, 0, v10, (int)reqSizes);
    }
}

/** @brief Allocate a TMU block, evicting LRU textures when no free block fits.
 *  Original: Glide.c */
char __fastcall glide_AllocTMUBlock_56FAD0(
        struct glide_texture *tex,
        int tmuIndex,
        int sizeIndex,
        struct glide_tmu_block *freeBlock,
        int requiredSizes)
{
    struct glide_texture *v5;
    int v7;
    struct glide_tmu_block *v8;
    struct glide_tmu_block *i;
    struct glide_tmu_block *v10;
    struct glide_tmu_block *v11;
    struct glide_tmu_block *v12;
    struct glide_tmu_block *prev;
    struct glide_tmu_block *v14;

    v5 = tex;
    if ( freeBlock )
        return glide_SplitFreeBlock_56FC70(
                 freeBlock,
                 (void **)(&tex->tmuHandle + (uint8_t)tmuIndex),
                 *(int *)requiredSizes,
                 (uint8_t)tmuIndex,
                 (int)tex,
                 (int)&glide_FreeListHead_72E4F0[(uint8_t)tmuIndex],
                 (int)&glide_AllocListHead_72E4E8[(uint8_t)tmuIndex]);
    v7 = (uint8_t)tmuIndex;
    v8 = glide_AllocListHead_72E4E8[(uint8_t)tmuIndex];
    if ( !v8 )
        return 0;
    for ( i = v8->next; i; i = i->next )
        v8 = i;
    v10 = v8;
    if ( !v8 )
    {
LABEL_14:
        while ( glide_api_6D1330.grSstIsBusy() )
            ;
        v12 = v8;
        if ( v8 )
        {
            do
            {
                prev = v12->prev;
                v14 = (struct glide_tmu_block *)*((uint32_t *)v12->ownerTable + (v12->tmuIndex ^ 1) + 3);
                if ( glide_FreeTMUMemory_56F860(v12, 1) )
                {
                    if ( v14 )
                        glide_FreeTMUMemory_56F860(v14, 1);
                }
                v12 = prev;
            }
            while ( prev );
        }
        return glide_SplitFreeBlock_56FC70(
                 v12,
                 (void **)(&v5->tmuHandle + v7),
                 *(int *)requiredSizes,
                 0,
                 (int)v5,
                 (int)&glide_FreeListHead_72E4F0[v7],
                 (int)&glide_AllocListHead_72E4E8[v7]);
    }
    while ( v10->size < *(int *)(requiredSizes + 4 * (uint8_t)sizeIndex) )
    {
LABEL_13:
        v10 = v10->prev;
        if ( !v10 )
            goto LABEL_14;
    }
    if ( v10->field_10 == glide_FrameCounter_72DFA4 && glide_api_6D1330.grSstIsBusy() )
    {
        while ( glide_api_6D1330.grSstIsBusy() )
            ;
    }
    v11 = (struct glide_tmu_block *)*((uint32_t *)v10->ownerTable + (v10->tmuIndex ^ 1) + 3);
    if ( !glide_FreeTMUMemory_56F860(v10, 0) )
    {
        v5 = tex;
        goto LABEL_13;
    }
    if ( v11 )
        glide_FreeTMUMemory_56F860(v11, 1);
    return glide_SplitFreeBlock_56FC70(
             v10,
             (void **)(&tex->tmuHandle + v7),
             *(int *)requiredSizes,
             0,
             (int)tex,
             (int)&glide_FreeListHead_72E4F0[v7],
             (int)&glide_AllocListHead_72E4E8[v7]);
}

/** @brief Split a free TMU block, creating an allocation entry.
 *  Original: Glide.c */
char __fastcall glide_SplitFreeBlock_56FC70(
        struct glide_tmu_block *freeBlock,
        void **resultPtr,
        int requiredSize,
        int tmuIndex,
        int tex,
        int freeListHead,
        int allocListHead)
{
    int size;
    struct glide_tmu_block *prev;
    int v10;
    int v11;
    struct glide_tmu_block *v12;
    int tmuAddress;
    int v14;
    struct glide_tmu_block *v15;
    struct glide_tmu_block *v16;
    char result;
    struct glide_tmu_block *v18;
    int requiredSizea;

    size = freeBlock->size;
    if ( requiredSize == size )
    {
        prev = freeBlock->prev;
        if ( prev )
            prev->next = freeBlock->next;
        else
            *(struct glide_tmu_block **)freeListHead = freeBlock->next;
        if ( freeBlock->next )
            freeBlock->next->prev = freeBlock->prev;
    }
    else
    {
        requiredSizea = freeBlock->tmuAddress;
        v10 = requiredSize + requiredSizea;
        v11 = size - requiredSize;
        freeBlock->tmuAddress = requiredSize + requiredSizea;
        freeBlock->size = v11;
        v12 = glide_FreeListHead_72E4F0[(uint8_t)tmuIndex];
        if ( v12 )
        {
            while ( 1 )
            {
                tmuAddress = v12->tmuAddress;
                if ( tmuAddress == v11 + v10 )
                {
                    v14 = v12->size;
                    v12->tmuAddress = v10;
                    v12->size = freeBlock->size + v14;
                    goto LABEL_14;
                }
                if ( tmuAddress + v12->size == v10 )
                    break;
                v12 = v12->next;
                if ( !v12 )
                    goto LABEL_20;
            }
            v12->size += v11;
LABEL_14:
            v15 = freeBlock->prev;
            if ( v15 )
                v15->next = freeBlock->next;
            else
                *(struct glide_tmu_block **)freeListHead = freeBlock->next;
            if ( freeBlock->next )
                freeBlock->next->prev = freeBlock->prev;
            gsys_free_584960(freeBlock);
        }
LABEL_20:
        v16 = (struct glide_tmu_block *)gsys_Malloc_5846F0(0x1Cu, 0);
        if ( !v16 )
            return 0;
        v16->tmuAddress = requiredSizea;
        v16->size = requiredSize;
        v16->tmuIndex = (uint8_t)tmuIndex;
        freeBlock = v16;
    }
    freeBlock->prev = 0;
    v18 = *(struct glide_tmu_block **)allocListHead;
    freeBlock->next = *(struct glide_tmu_block **)allocListHead;
    if ( *(struct glide_tmu_block **)allocListHead )
        v18->prev = freeBlock;
    *(struct glide_tmu_block **)allocListHead = freeBlock;
    freeBlock->ownerTable = (void *)tex;
    freeBlock->field_10 = glide_FrameCounter_72DFA4;
    result = 1;
    *resultPtr = freeBlock;
    return result;
}

/** @brief Upload a texture to a TMU, promoting its blocks to the alloc-list front. */
char __fastcall glide_UploadTexture_56FD90(struct glide_texture *tex)
{
    struct glide_tmu_block *tmuHandle;
    struct glide_tmu_block *v3;
    struct glide_tmu_block *v4;
    struct glide_tmu_block *v5;
    int v6;
    char v7;
    struct glide_tmu_block *v8;
    struct glide_tmu_block *v9;
    struct glide_tmu_block *v10;
    struct glide_tmu_block *v11;
    int v12;
    struct glide_tmu_block *prev;
    struct glide_tmu_block *v14;
    struct glide_tmu_block *v15;
    int tmuIndex;
    struct glide_tmu_block *tmuHandleMip;
    struct glide_tmu_block *v18;
    struct glide_tmu_block *v19;
    struct glide_tmu_block *v20;
    int v21;
    void *v23;
    void *v24;
    void *PaletteData_5705E0;
    void *v26;

    tmuHandle = tex->tmuHandle;
    if ( tex->multiTMU )
    {
        if ( tmuHandle && tex->tmuHandleMip )
        {
            prev = tmuHandle->prev;
            if ( prev )
            {
                prev->next = tmuHandle->next;
                v14 = tmuHandle->prev;
                if ( v14->next )
                    tmuHandle->next->prev = v14;
                v15 = glide_AllocListHead_72E4E8[tmuHandle->tmuIndex];
                tmuHandle->next = v15;
                v15->prev = tmuHandle;
                tmuIndex = tmuHandle->tmuIndex;
                tmuHandle->prev = 0;
                glide_AllocListHead_72E4E8[tmuIndex] = tmuHandle;
            }
            tmuHandle->field_10 = glide_FrameCounter_72DFA4;
            tmuHandleMip = tex->tmuHandleMip;
            v18 = tmuHandleMip->prev;
            if ( v18 )
            {
                v18->next = tmuHandleMip->next;
                v19 = tmuHandleMip->prev;
                if ( v19->next )
                    tmuHandleMip->next->prev = v19;
                v20 = glide_AllocListHead_72E4E8[tmuHandleMip->tmuIndex];
                tmuHandleMip->next = v20;
                v20->prev = tmuHandleMip;
                v21 = tmuHandleMip->tmuIndex;
                tmuHandleMip->prev = 0;
                glide_AllocListHead_72E4E8[v21] = tmuHandleMip;
            }
            tmuHandleMip->field_10 = glide_FrameCounter_72DFA4;
            glide_api_6D1330.grTexDownloadTable(0, 2, hal_FormatPreferenceTable_6D022C);
            return 1;
        }
        if ( glide_AllocTMUMemory_56F930(tex) )
        {
            glide_DownloadMipMap_56FFE0(tex);
            glide_api_6D1330.grTexDownloadTable(0, 2, hal_FormatPreferenceTable_6D022C);
            return 1;
        }
        return 0;
    }
    if ( !tmuHandle )
    {
        v8 = tex->tmuHandleMip;
        if ( v8 )
        {
            v9 = v8->prev;
            if ( v9 )
            {
                v9->next = v8->next;
                v10 = v8->prev;
                if ( v10->next )
                    v8->next->prev = v10;
                v11 = glide_AllocListHead_72E4E8[v8->tmuIndex];
                v8->next = v11;
                v11->prev = v8;
                v12 = v8->tmuIndex;
                v8->prev = 0;
                glide_AllocListHead_72E4E8[v12] = v8;
            }
            v7 = 2;
            v8->field_10 = glide_FrameCounter_72DFA4;
            goto LABEL_30;
        }
        if ( glide_AllocTMUMemory_56F930(tex) )
        {
            glide_DownloadMipMap_56FFE0(tex);
            v7 = tex->tmuHandle != 0;
            if ( tex->tmuHandleMip )
                v7 |= 2u;
            goto LABEL_30;
        }
        return 0;
    }
    v3 = tmuHandle->prev;
    if ( v3 )
    {
        v3->next = tmuHandle->next;
        v4 = tmuHandle->prev;
        if ( v4->next )
            tmuHandle->next->prev = v4;
        v5 = glide_AllocListHead_72E4E8[tmuHandle->tmuIndex];
        tmuHandle->next = v5;
        v5->prev = tmuHandle;
        v6 = tmuHandle->tmuIndex;
        tmuHandle->prev = 0;
        glide_AllocListHead_72E4E8[v6] = tmuHandle;
    }
    v7 = 1;
    tmuHandle->field_10 = glide_FrameCounter_72DFA4;
LABEL_30:
    if ( (tex->format & 0xF) != 0 )
    {
        if ( (tex->format & 0xF) == 1 )
        {
            if ( (v7 & 1) != 0 )
            {
                PaletteData_5705E0 = glide_GetPaletteData_5705E0(tex->paletteSlot);
                glide_api_6D1330.grTexDownloadTable(0, 2, PaletteData_5705E0);
            }
            if ( (v7 & 2) != 0 )
            {
                v26 = glide_GetPaletteData_5705E0(tex->paletteSlot);
                glide_api_6D1330.grTexDownloadTable(1, 2, v26);
            }
        }
    }
    else
    {
        if ( (v7 & 1) != 0 )
        {
            v23 = glide_GetPaletteData_5705E0(tex->paletteSlot);
            glide_api_6D1330.grTexDownloadTablePartial(0, 2, v23, 0, 15);
        }
        if ( (v7 & 2) != 0 )
        {
            v24 = glide_GetPaletteData_5705E0(tex->paletteSlot);
            glide_api_6D1330.grTexDownloadTablePartial(1, 2, v24, 0, 15);
            return 1;
        }
    }
    return 1;
}

/** @brief Push a texture's pixel data into TMU memory via grTexDownloadMipMap.
 *  Original: Glide.c */
int __fastcall glide_DownloadMipMap_56FFE0(struct glide_texture *tex)
{
    struct glide_tmu_block *tmuHandle;
    int result = 0;
    struct glide_tmu_block *v4;
    int v5;
    char *pixelBuffer;
    struct glide_tmu_block *v7;

    if ( glide_TextureFlags_72DFC0[0] == 1 )
    {
        tmuHandle = tex->tmuHandle;
        tex->baseTexInfo.data = tex->pixelBuffer;
        glide_api_6D1330.grTexDownloadMipMap(0, tmuHandle->tmuAddress, 3u, &tex->baseTexInfo);
    }
    else if ( tex->multiTMU )
    {
        v5 = tex->smallLOD * tex->largeLOD;
        pixelBuffer = tex->pixelBuffer;
        v7 = tex->tmuHandle;
        tex->mipTexInfo.data = pixelBuffer;
        tex->baseTexInfo.data = &pixelBuffer[2 * v5];
        glide_api_6D1330.grTexDownloadMipMap(0, v7->tmuAddress, 3u, &tex->baseTexInfo);
        glide_api_6D1330.grTexDownloadMipMap(1, tex->tmuHandleMip->tmuAddress, 3u, &tex->mipTexInfo);
    }
    else
    {
        v4 = tex->tmuHandle;
        tex->baseTexInfo.data = tex->pixelBuffer;
        if ( v4 )
            glide_api_6D1330.grTexDownloadMipMap(0, v4->tmuAddress, 3u, &tex->baseTexInfo);
        else
            glide_api_6D1330.grTexDownloadMipMap(1, tex->tmuHandleMip->tmuAddress, 3u, &tex->baseTexInfo);
    }
    return result;
}

void __cdecl glide_IncrementFrameCounter_570090(void)
{
    ++glide_FrameCounter_72DFA4;
}

/** @brief Compute a GrTexInfo (LOD exponents, aspect ratio, format). */
int __fastcall glide_CalcTexInfo_5700A0(struct glide_texture *tex, GrTexInfo *textInfo, int mipInfo)
{
    int16_t v4;
    int16_t v5;
    int16_t v6;
    int16_t v7;
    int16_t v8;
    int16_t format;
    int result;
    int v11;

    (void)mipInfo;
    v4 = 0;
    v5 = tex->srcWidth - 1;
    if ( tex->srcWidth != 1 )
    {
        do
        {
            ++v4;
            v5 >>= 1;
        }
        while ( v5 );
    }
    v6 = 0;
    v7 = tex->srcHeight - 1;
    if ( tex->srcHeight != 1 )
    {
        do
        {
            ++v6;
            v7 >>= 1;
        }
        while ( v7 );
    }
    if ( v4 == v6 )
    {
        v8 = v4;
    }
    else if ( v4 <= v6 )
    {
        if ( v6 - v4 > 3 )
            v4 = v6 - 3;
        v8 = v6;
    }
    else
    {
        if ( v4 - v6 > 3 )
            v6 = v4 - 3;
        v8 = v4;
    }
    textInfo->aspectRatio = glide_AspectLUT_63B238[v6 - v4];
    tex->smallLOD = (uint16_t)(1 << v4);
    tex->largeLOD = (uint16_t)(1 << v6);
    textInfo->largeLod = glide_LargeLodLUT_63B208[v8];
    textInfo->smallLod = glide_SmallLodLUT_63B20C[v8 - tex->hasMipmaps];
    tex->multiTMU = 0;
    format = tex->format;
    result = format & 0xF;
    switch ( format & 0xF )
    {
        case 0:
        case 1:
            if ( (format & 0xC000) != 0 )
                textInfo->format = 14;
            else
                textInfo->format = 5;
            return result;
        case 2:
            v11 = (format & 0xC00) == 0;
            goto LABEL_20;
        case 3:
            v11 = (format & 0x8000) == 0;
LABEL_20:
            if ( v11 )
                textInfo->format = 11;
            else
                textInfo->format = 12;
            return result;
        case 4:
            if ( (format & 0xE000) != 0 )
            {
                textInfo->format = 4;
            }
            else if ( (format & 0xC00) != 0 )
            {
                textInfo->format = 13;
            }
            else
            {
LABEL_29:
                textInfo->format = 3;
            }
            break;
        case 5:
            if ( (format & 0xEC00) == 0 )
                goto LABEL_29;
            textInfo->format = 13;
            break;
        default:
            return result;
    }
    return result;
}

/** @brief Convert source pixels to Glide texel format for each mip level. */
int16_t glide_ConvertPixels_570210(
        uint8_t *dstBuffer,
        unsigned int a2,
        char **srcData,
        int paletteData,
        uint8_t flags2,
        uint8_t *colorKey)
{
    struct glide_texture *v9;
    uint8_t *v12;
    struct glide_texture *v14;
    int a1;
    int a4;
    int a5;
    int texWidth;
    int v16;
    int v17;
    int v18;
    int v19;
    struct { char *src1; int flags; } blendAux;

    a1 = 0;
    a4 = 0;
    a5 = 0;
    a2 = (uint16_t)a2;
    v9 = glide_Textures_732500[(uint16_t)a2];
    v19 = 0;
    v14 = v9;
    a4 = (int)(uint16_t)v9->srcWidth;
    a5 = (int)(uint16_t)v9->srcHeight;
    a2 = v9->smallLOD;
    a1 = v9->largeLOD;
    v17 = a4;
    v18 = a5;
    texWidth = (int)a2;
    v16 = a1;
    if ( v9->hasMipmaps )
    {
        while ( 1 )
        {
            switch ( v9->format & 0xF )
            {
                case 0:
                    if ( v14->format < 0 )
                        v12 =
                            hal_ConvPal4bppToIdxAlpha_57D9C0(dstBuffer, (uint16_t)a2, (uint16_t)a1, (uint8_t *)*srcData,
                                                             (uint16_t)a4, (uint16_t)a5, (uint8_t *)paletteData, 0);
                    else
                        v12 = hal_ConvPal4bppToIdxCkey_57D780(dstBuffer, a2, a1, *srcData, a4, a5, paletteData, colorKey);
                    goto LABEL_37;
                case 1:
                    if ( v14->format < 0 )
                        v12 =
                            hal_ConvPal8bppToIdxAlpha_57DB50(dstBuffer, (uint16_t)a2, (uint16_t)a1, (uint8_t *)*srcData,
                                                             (uint16_t)a4, (uint16_t)a5, (uint8_t *)paletteData, 0);
                    else
                        v12 = (uint8_t *)hal_ConvPal8bppToIdxCkey_57DC70((char *)dstBuffer, a2, a1, *srcData, a4, a5, paletteData, colorKey);
                    goto LABEL_37;
                case 2:
                    if ( (v14->format & 0x800) != 0 )
                    {
                        blendAux.src1 = srcData[1];
                        blendAux.flags = flags2;
                        v12 = (uint8_t *)hal_ConvARGB1555_16bpp_57E9E0((char *)dstBuffer, a2, a1, *srcData, a4, a5, 8, 4, 4, 4, 0, 4, 12, 4, 0, 1, (int)&blendAux);
                    }
                    else if ( (v14->format & 0x400) != 0 )
                    {
                        blendAux.src1 = srcData[1];
                        blendAux.flags = flags2;
                        v12 = (uint8_t *)hal_ConvARGB1555_16bpp_57E9E0((char *)dstBuffer, a2, a1, *srcData, a4, a5, 8, 4, 4, 4, 0, 4, 12, 4, 0, 2, (int)&blendAux);
                    }
                    else
                    {
                        v12 = (uint8_t *)hal_ConvARGB1555_16bpp_57E9E0((char *)dstBuffer, a2, a1, *srcData, a4, a5, 10, 5, 5, 5, 0, 5, 15, 1, colorKey, 0, 0);
                    }
                    goto LABEL_37;
                case 3:
                    if ( v14->format < 0 )
                        v12 = (uint8_t *)hal_ConvRGBA32_16bpp_57F430(a2, (int)dstBuffer, a4, a1, *srcData, a4, a5, 8, 4, 4, 4, 0, 4, 0xC, 4, 0);
                    else
                        v12 = (uint8_t *)hal_ConvRGB24_16bpp_57EFA0((char *)dstBuffer, a2, a1, (uint8_t *)*srcData, a4, a5, 10, 5, 5, 5, 0, 5, 15, 1, colorKey);
                    goto LABEL_37;
                case 4:
                    if ( v14->format < 0 )
                    {
                        v12 = hal_ConvIA44_LumAlpha4_57DEA0(dstBuffer, a2, a1, (uint8_t *)*srcData, a4, a5, 0);
                    }
                    else if ( (v14->format & 0x800) != 0 )
                    {
                        blendAux.src1 = srcData[1];
                        blendAux.flags = flags2;
                        v12 = hal_ConvI4Blend_Lum8_57CE90(dstBuffer, a2, a1, *srcData, a4, a5, 1, (int)&blendAux);
                    }
                    else if ( (v14->format & 0x400) != 0 )
                    {
                        blendAux.src1 = srcData[1];
                        blendAux.flags = flags2;
                        v12 = hal_ConvI4Blend_Lum8_57CE90(dstBuffer, a2, a1, *srcData, a4, a5, 2, (int)&blendAux);
                    }
                    else if ( (v14->format & 0x2000) != 0 )
                    {
                        v12 = (uint8_t *)hal_ConvI4_Lum8_57CAE0((char *)dstBuffer, a2, a1, *srcData, a4, a5, 0, 4);
                    }
                    else
                    {
                        v12 = (uint8_t *)hal_ConvI4_Lum8_57CAE0((char *)dstBuffer, a2, a1, *srcData, a4, a5, colorKey, 0);
                    }
                    goto LABEL_37;
                case 5:
                    if ( v14->format < 0 )
                    {
                        v12 = (uint8_t *)hal_ConvIA88_Lum8_57E920(dstBuffer, a2, a1, (int16_t *)*srcData, a4, a5, 0);
                    }
                    else if ( (v14->format & 0x2000) != 0 )
                    {
                        v12 = hal_ConvI8_Lum8_57E200(dstBuffer, a2, a1, (uint8_t *)*srcData, a4, a5, 0, 4);
                    }
                    else if ( (v14->format & 0x800) != 0 )
                    {
                        blendAux.src1 = srcData[1];
                        blendAux.flags = flags2;
                        v12 = hal_ConvI8Blend_Lum8_57E3A0(dstBuffer, a2, a1, *srcData, a4, a5, 1, (int)&blendAux);
                    }
                    else if ( (v14->format & 0x400) != 0 )
                    {
                        blendAux.src1 = srcData[1];
                        blendAux.flags = flags2;
                        v12 = hal_ConvI8Blend_Lum8_57E3A0(dstBuffer, a2, a1, *srcData, a4, a5, 2, (int)&blendAux);
                    }
                    else
                    {
                        v12 = hal_ConvI8_Lum8_57E200(dstBuffer, a2, a1, (uint8_t *)*srcData, a4, a5, colorKey, 0);
                    }
LABEL_37:
                    dstBuffer = v12;
                    break;
                default:
                    break;
            }
            v9 = v14;
            texWidth = (uint16_t)texWidth >> 1;
            v16 = (uint16_t)v16 >> 1;
            v17 = (uint16_t)v17 >> 1;
            v18 = (uint16_t)v18 >> 1;
            a1 = (uint16_t)(v19 + 1);
            ++srcData;
            if ( ++v19 >= v14->hasMipmaps )
                break;
            a1 = v16;
            a2 = (unsigned int)(uint16_t)texWidth;
            a5 = v18;
            a4 = v17;
        }
    }
    return (int16_t)a1;
}

/** @brief Return the palette data pointer for a slot.
 *  Original: Glide.c */
void *__fastcall glide_GetPaletteData_5705E0(uint16_t a1)
{
    return glide_PaletteSlots_72E500[a1].data;
}

/** @brief Free a palette slot. */
void __fastcall glide_FreePalette_5705F0(uint16_t paletteIndex)
{
    struct glide_palette_slot *v1;

    v1 = &glide_PaletteSlots_72E500[paletteIndex];
    if ( v1->data )
    {
        gsys_free_584960(glide_PaletteSlots_72E500[paletteIndex].data);
        v1->data = 0;
    }
}

/** @brief Expand source palette entries to the 32-bit Glide palette layout (output bytes B, G, R, A). */
char __fastcall glide_ConvertPalette_570620(
        uint8_t *dst,
        char format,
        uint8_t *src,
        uint8_t startIndex,
        int16_t count,
        char srcHasAlpha,
        uint8_t *colorKey)
{
    uint16_t end        = (uint16_t)((uint16_t)startIndex + (uint16_t)count);
    uint16_t maxEntries = (format & 0xF) != 0 ? 256 : 16;
    if ( end > maxEntries )
        return 0;

    if ( srcHasAlpha )
    {
        if ( startIndex < end )
        {
            uint8_t *s = src;
            int n = end - startIndex;
            do
            {
                /* Source R, G, B, A -> output B, G, R, A. */
                uint8_t b0 = s[0];
                uint8_t b1 = s[1];
                uint8_t b2 = s[2];
                uint8_t b3 = s[3];
                dst[0] = b2;
                dst[1] = b1;
                dst[2] = b0;
                dst[3] = b3;
                dst += 4;
                s   += 4;
                --n;
            } while ( n );
        }
        return 1;
    }

    if ( !colorKey )
    {
        if ( startIndex < end )
        {
            uint8_t *s = src;
            int n = end - startIndex;
            do
            {
                uint8_t b0 = s[0];
                uint8_t b1 = s[1];
                uint8_t b2 = s[2];
                dst[0] = b2;
                dst[1] = b1;
                dst[2] = b0;
                dst[3] = 0xFF;
                dst += 4;
                s   += 3;
                --n;
            } while ( n );
        }
        return 1;
    }

    if ( startIndex >= end )
        return 1;
    {
        uint8_t *s = src;
        int n = end - startIndex;
        do
        {
            uint8_t b0 = s[0];
            uint8_t b1 = s[1];
            uint8_t b2 = s[2];
            dst[0] = b2;
            dst[1] = b1;
            dst[2] = b0;
            /* The key is compared with the source bytes, not the swapped
             * output bytes. */
            dst[3] = (s[0] == colorKey[0]
                      && s[1] == colorKey[1]
                      && s[2] == colorKey[2]) ? 0 : (uint8_t)0xFF;
            dst += 4;
            s   += 3;
            --n;
        } while ( n );
    }
    return 1;
}

/** @brief Allocate a palette slot and convert the source palette to Glide format. */
uint16_t __fastcall glide_AllocPalette_570740(
        uint16_t existingSlot,
        uint8_t *paletteData,
        int16_t format,
        int embeddedPalette)
{
    uint16_t i;
    uint8_t *v6;

    i = existingSlot;
    if ( existingSlot == 0xFFFF )
    {
        for ( i = 0; i < 0x800u; ++i )
        {
            if ( !glide_PaletteSlots_72E500[i].data )
                break;
        }
        glide_PaletteSlots_72E500[i].format = format;
    }
    if ( i == 2048 )
        return (uint16_t)-1;
    v6 = gsys_Malloc_5846F0(4 * (unsigned int)(uint16_t)((format & 0xF) != 0 ? 256 : 16), 0);
    glide_PaletteSlots_72E500[i].data = v6;
    if ( !v6 )
        return (uint16_t)-1;
    glide_ConvertPalette_570620(
        v6,
        glide_PaletteSlots_72E500[i].format,
        paletteData,
        0,
        (format & 0xF) != 0 ? 256 : 16,
        (glide_PaletteSlots_72E500[i].format & 0x8000) != 0,
        (glide_PaletteSlots_72E500[i].format & 0x4000) != 0 ? (uint8_t *)embeddedPalette : 0);
    return i;
}

/** @brief Rotate a contiguous sub-range of a palette by one entry. */
char __fastcall glide_RotatePaletteEntries_570800(
        uint16_t paletteIndex,
        int startOffset,
        uint16_t count,
        char direction)
{
    unsigned int v4;
    int *data;
    int v6;
    int v7;
    int v8;
    int i;
    int v11;
    int v12;
    int *v13;
    int v14;

    v4 = paletteIndex;
    data = glide_PaletteSlots_72E500[v4].data;
    if ( !data )
        return 0;
    v6 = (uint8_t)startOffset + count;
    if ( v6 >= (uint16_t)((glide_PaletteSlots_72E500[v4].format & 0xF) != 0 ? 256 : 16) )
        return 0;
    if ( direction >= 0 )
    {
        v11 = data[v6 - 1];
        if ( (uint16_t)((uint8_t)startOffset + count - 1) > (uint8_t)startOffset )
        {
            v12 = (uint16_t)((uint8_t)startOffset + count - 1);
            v13 = &data[v12];
            v14 = v12 - (uint8_t)startOffset;
            do
            {
                *v13 = *(v13 - 1);
                --v13;
                --v14;
            }
            while ( v14 );
        }
        *data = v11;
        return 1;
    }
    else
    {
        startOffset = (uint8_t)startOffset;
        v7 = data[(uint8_t)startOffset];
        v8 = startOffset + 1;
        for ( i = (uint16_t)v8; (uint16_t)v8 < v6; i = (uint16_t)v8 )
        {
            ++v8;
            data[i - 1] = data[i];
        }
        data[v6 - 1] = v7;
        return 1;
    }
}

void __fastcall glide_FreeTexture_5708F0(uint16_t textureIndex)
{
    struct glide_texture *v1;
    struct glide_texture **v2;
    struct glide_tmu_block *v3;
    struct glide_tmu_block *v4;
    uint16_t v5;

    v1 = glide_Textures_732500[textureIndex];
    v2 = &glide_Textures_732500[textureIndex];
    if ( v1 )
    {
        gsys_free_584960(v1->pixelBuffer);
        v3 = (*v2)->tmuHandle;
        if ( v3 )
            glide_FreeTMUMemory_56F860(v3, 1);
        v4 = (*v2)->tmuHandleMip;
        if ( v4 )
            glide_FreeTMUMemory_56F860(v4, 1);
        v5 = (uint16_t)(*v2)->paletteSlot;
        if ( v5 != 0xFFFF )
            glide_FreePalette_5705F0(v5);
        gsys_free_584960(*v2);
        *v2 = 0;
    }
}

int16_t __fastcall glide_CreateTexture_570960(
        uint16_t existingIndex,
        struct hal_tex_info *texInfo,
        void *paletteData,
        float width,
        float height,
        int format,
        int mipLevels,
        int flags2,
        void *pixelData,
        const char *name)
{
    unsigned int v10;
    struct glide_texture *v11;
    int16_t v12;
    GrTexInfo *p_mipTexInfo;
    uint16_t smallLOD;
    uint16_t largeLOD;
    double v16;
    int v17;
    char multiTMU;
    unsigned int v19;
    uint8_t *v20;
    int *p_palettePtr;
    unsigned int v23;
    char *v24;
    int v25;
    char *v26;
    int v27;
    int16_t formata;
    float widtha;

    if ( existingIndex != 0xFFFF )
        glide_FreeTexture_5708F0(existingIndex);
    v10 = 0;
    do
    {
        if ( !glide_Textures_732500[(uint16_t)v10] )
            break;
        ++v10;
    }
    while ( (uint16_t)v10 < 0x800u );
    if ( (uint16_t)v10 == 2048 )
        return -1;
    v11 = (struct glide_texture *)gsys_Malloc_5846F0(0x7Cu, 0);
    glide_Textures_732500[(uint16_t)v10] = v11;
    if ( !v11 )
        return -1;
    v11->tmuHandleMip = 0;
    v11->tmuHandle = 0;
    strcpy(v11->name, name);
    v12 = (int16_t)format;
    v11->format = (int16_t)format;
    v11->srcWidth = (uint16_t)(int)width;
    v11->srcHeight = (uint16_t)(int)height;
    if ( (format & 0x1000) != 0 )
        v11->hasMipmaps = 1;
    else
        v11->hasMipmaps = (uint8_t)mipLevels;
    formata = (int16_t)(format & 0x4000);
    if ( (v12 & 0x4000) != 0 )
        v11->palettePtr = *(int *)pixelData;
    p_mipTexInfo = &v11->mipTexInfo;
    glide_CalcTexInfo_5700A0(v11, &v11->baseTexInfo, (int)&v11->mipTexInfo);
    smallLOD = v11->smallLOD;
    largeLOD = v11->largeLOD;
    if ( smallLOD < largeLOD )
    {
        v17 = v11->srcWidth - 1;
        v16 = (double)(v11->srcHeight - 1);
        v11->texVScale = (float)(256.0 / (float)largeLOD * v16);
        widtha = (float)v17;
        v11->texUScale = (float)((double)smallLOD * 256.0 / (float)largeLOD / (double)smallLOD * widtha);
    }
    else
    {
        widtha = (float)(v11->srcWidth - 1);
        v16 = (double)(v11->srcHeight - 1);
        v11->texUScale = (float)(256.0 / (float)smallLOD * widtha);
        v11->texVScale = (float)((float)v11->largeLOD * 256.0 / (float)smallLOD / (float)v11->largeLOD * v16);
    }
    multiTMU = v11->multiTMU;
    v11->texUHalfPixel = (float)(0.5 / widtha);
    v11->texVHalfPixel = (float)(0.5 / v16);
    if ( multiTMU )
    {
        v11->paletteSlot = -1;
        v11->bufferSize = glide_api_6D1330.grTexTextureMemRequired(3u, &v11->baseTexInfo);
        v23 = glide_api_6D1330.grTexTextureMemRequired(3u, p_mipTexInfo) + v11->bufferSize;
        v11->bufferSize = v23;
        v24 = (char *)gsys_Malloc_5846F0(v23, 0);
        v11->pixelBuffer = v24;
        if ( v24 )
        {
            v25 = v11->smallLOD;
            v26 = (char *)hal_ConvRGB24_16bpp_57EFA0(
                    v24,
                    v25,
                    v11->largeLOD,
                    texInfo->data,
                    v11->srcWidth,
                    v11->srcHeight,
                    11, 5, 5, 6, 0, 5, 0, 0, 0);
            v27 = v11->largeLOD;
            hal_ConvRGB24toARGB1555_57F1B0((uint8_t *)v26, (uint16_t)v11->smallLOD, (uint16_t)v27,
                                           (char *)texInfo->data, v11->srcWidth, v11->srcHeight);
            glide_UploadTexture_56FD90(v11);
            return (int16_t)v10;
        }
        return -1;
    }
    v19 = glide_api_6D1330.grTexTextureMemRequired(3u, &v11->baseTexInfo);
    v11->bufferSize = v19;
    v20 = (uint8_t *)gsys_Malloc_5846F0(v19, 0);
    v11->pixelBuffer = (char *)v20;
    if ( !v20 )
        return -1;
    if ( formata )
        p_palettePtr = &v11->palettePtr;
    else
        p_palettePtr = 0;
    glide_ConvertPixels_570210(
        v20,
        v10,
        (char **)texInfo,
        (int)paletteData,
        (uint8_t)flags2,
        (uint8_t *)p_palettePtr);
    if ( (v11->format & 0xFu) < 2 )
        v11->paletteSlot = glide_AllocPalette_570740(0xFFFFu, paletteData, v11->format, (int)&v11->palettePtr);
    else
        v11->paletteSlot = -1;
    glide_UploadTexture_56FD90(v11);
    return (int16_t)v10;
}

/** @brief Query a Glide texture's source dimensions. */
uint16_t __fastcall glide_GetTexSize_570C80(uint16_t texIndex, uint16_t *outWidth, uint16_t *outHeight)
{
    struct glide_texture **v3;
    uint16_t result;

    v3 = &glide_Textures_732500[texIndex];
    if ( *v3 )
    {
        *outWidth = (*v3)->srcWidth;
        result = (*v3)->srcHeight;
        *outHeight = result;
    }
    else
    {
        result = (uint16_t)(uintptr_t)outHeight;
        *outHeight = 0;
        *outWidth = 0;
    }
    return result;
}

/** @brief Test whether a Glide texture matches a format. */
char __fastcall glide_CheckTexFormat_570CC0(uint16_t texIndex, uint16_t format)
{
    struct glide_texture *v2;

    v2 = glide_Textures_732500[texIndex];
    return v2 && (uint16_t)v2->format == format;
}

/** @brief Build the staging descriptor for a texture upload. */
int16_t __fastcall glide_GetTextureUploadInfo_570CE0(uint16_t textureIndex, uint16_t *outInfo)
{
    struct glide_texture *tex;
    int v2;
    uint32_t v3;

    tex = glide_Textures_732500[textureIndex];
    *((uint32_t *)outInfo + 3) = (uint32_t)tex->bufferSize;
    *((uint32_t *)outInfo + 4) = (uint32_t)tex->pixelBuffer;
    *(uint32_t *)(outInfo + 3) = (uint32_t)tex->palettePtr;
    v2 = (uint16_t)tex->format;
    outInfo[2] = (uint16_t)v2;
    if ( (v2 & 0xF) != 0 )
    {
        if ( (v2 & 0xF) == 1 )
        {
            v2 = (v2 & 0x8000) != 0 ? 1024 : 768;
            *((uint32_t *)outInfo + 3) += (uint32_t)v2;
        }
        *((uint8_t *)outInfo + 2) = 0;
    }
    else
    {
        v3 = *((uint32_t *)outInfo + 3);
        *((uint8_t *)outInfo + 2) = 0;
        v2 = (v2 & 0x8000) != 0 ? 64 : 48;
        *((uint32_t *)outInfo + 3) = (uint32_t)v2 + v3;
    }
    return (int16_t)v2;
}

/** @brief Store supplied texture data and re-download it to the TMU. */
int __fastcall glide_UploadTextureData_570D60(uint16_t *uploadInfo, char *srcData)
{
    uint16_t v4;
    unsigned int v5;
    int v6;
    uint16_t v7;
    int v8;
    void *PaletteData_5705E0;
    int result;
    unsigned int v11;

    v4 = uploadInfo[2];
    v5 = *((uint32_t *)uploadInfo + 3);
    if ( (v4 & 0xF) != 0 )
    {
        if ( (v4 & 0xF) != 1 )
            goto LABEL_6;
        v6 = (v4 & 0x8000) != 0 ? 1024 : 768;
    }
    else
    {
        v6 = (v4 & 0x8000) != 0 ? 64 : 48;
    }
    v5 -= v6;
LABEL_6:
    memcpy(*((void **)uploadInfo + 4), srcData, v5);
    v7 = uploadInfo[2];
    if ( (v7 & 0xF) != 0 )
    {
        if ( (uploadInfo[2] & 0xF) != 1 )
            goto LABEL_11;
        v8 = (v7 & 0x8000) != 0 ? 1024 : 768;
    }
    else
    {
        v8 = (v7 & 0x8000) != 0 ? 64 : 48;
    }
    v11 = v8;
    PaletteData_5705E0 = glide_GetPaletteData_5705E0(glide_Textures_732500[hal_Materials_79AE80[*uploadInfo].index]->paletteSlot);
    memcpy(PaletteData_5705E0, &srcData[v5], v11);
LABEL_11:
    result = glide_IsTextureResident_570E60((int *)&glide_Textures_732500[hal_Materials_79AE80[*uploadInfo].index]->format);
    if ( (uint8_t)result )
        return glide_DownloadMipMap_56FFE0(glide_Textures_732500[hal_Materials_79AE80[*uploadInfo].index]);
    return result;
}

/** @brief Report whether a texture currently holds TMU memory.
 *  Original: Glide.c */
int __fastcall glide_IsTextureResident_570E60(int *texture)
{
    return texture[3] || texture[4];
}

/** @brief Return the format word of a Glide texture. */
uint16_t __fastcall glide_GetTextureFormat_570FB0(uint16_t textureIndex)
{
    return (uint16_t)glide_Textures_732500[textureIndex]->format;
}

char glide_RestoreAllTextures_570FD0(void)
{
    char result;
    struct glide_texture **v1;
    unsigned int v2;

    result = (char)glide_TextureFlags_72DFC0[1];
    if ( glide_TextureFlags_72DFC0[1] )
    {
        glide_FreeNodeList_571070((int *)glide_AllocListHead_72E4E8[0]);
        glide_FreeNodeList_571070((int *)glide_AllocListHead_72E4E8[1]);
        glide_FreeNodeList_571070((int *)glide_FreeListHead_72E4F0[0]);
        glide_FreeNodeList_571070((int *)glide_FreeListHead_72E4F0[1]);
        v1 = glide_Textures_732500;
        do
        {
            if ( *v1 )
            {
                (*v1)->tmuHandle = 0;
                (*v1)->tmuHandleMip = 0;
            }
            ++v1;
        }
        while ( v1 < &glide_Textures_732500[2048] );
        v2 = 0;
        if ( glide_TextureFlags_72DFC0[0] )
        {
            do
            {
                glide_TMUMinAddress_72DFC4[v2] = glide_api_6D1330.grTexMinAddress(v2);
                glide_TMUMaxAddress_72DFCC[v2] = glide_api_6D1330.grTexMaxAddress(v2);
                ++v2;
            }
            while ( v2 < glide_TextureFlags_72DFC0[0] );
        }
        return glide_InitTMUMemory_56F780();
    }
    return result;
}

/** @brief Free a singly-linked list of TMU nodes (leading next pointer).
 *  Original: Glide.c */
void __fastcall glide_FreeNodeList_571070(int *listHead)
{
    int *v1;

    if ( listHead )
    {
        do
        {
            v1 = (int *)*listHead;
            gsys_free_584960(listHead);
            listHead = v1;
        }
        while ( v1 );
    }
}
