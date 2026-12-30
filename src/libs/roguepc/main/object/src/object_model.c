/**
 * @file object_model.c
 * @brief Model loader for the object module: reads the <base>_HMT
 *        (material table) + <base>_HOB (mesh package), parses + rebases
 *        both, registers each object in the 25-bucket model directory.
 *
 * This is the single large entry point object_LoadModel_46FA6C. Its
 * pointer-rebasing walks operate on the freshly-loaded resource buffer,
 * a hob_file: an 8-byte header followed by objectCount 116-byte hob_object
 * records (modelData points at one record). The HMT image is a hmt_file:
 * header, material entries and a hmt_tex_section; every file offset is
 * turned into an absolute pointer in place. Both images are checked first
 * (object_model_check.c). Formats: docs/formats/hmt.md, docs/formats/hob.md.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include "internal/object_internal.h"
#include "internal/object_model_check.h"

void __cdecl object_LoadModel_46FA6C(const char *path, float *tint, uint16_t lodFlags, int meshFlagsOrMask)
{
    int16_t halMaterialId;
    struct hob_parts_header *partsHeader;
    struct object_mesh_dir_entry *keptList;
    struct hob_file *origHobBuffer = 0;
    int origBase;
    struct hob_fg_header *fgHeader;
    struct hob_fg_header *fgHeaderToCache;
    char filename[80];
    struct hmt_tex_section *hmtTexSection;
    int k;
    int m;
    unsigned __int16 *matIdMap = 0;
    int i;
    int opkgType;
    char *pathTailChar = 0;
    int bufferBase;
    struct hob_file *destBuffer;
    int j;
    int size;
    int reallocFlag;
    struct hmt_file *omat = 0;
    int savedDataResourceId;
    unsigned int hmtMatCount;
    const char *checkError;
    void *data;
    enum gsys_load_file_result result;

    hmtTexSection = 0;
    opkgType = game_opkgType_704FF4;
    savedDataResourceId = game_DataResourceId_7051F0;
    reallocFlag = 0;
    sprintf(filename, "%s_HMT", path);
    if ( opkgType > 0 )
    {
        i = 0;
        pathTailChar = filename;
        while ( filename[i] )
        {
            if ( filename[i] == '/' )
                pathTailChar = &filename[i + 1];
            ++i;
        }
        *pathTailChar = (char)(opkgType + '0');
        if ( gsys_GetResourceType_587390(game_DataResourceId_7051F0, filename) != 1 )
        {
            sprintf(filename, "%s_HMT", path);
            opkgType = 0;
        }
    }
    if ( strstr(filename, KOELSCH_5F95D4) || strstr(filename, KOLSCH_5F95DC) )
        game_DataResourceId_7051F0 = 1;

    /* Port change: one call loads the file. The original asks for the length, allocates, loads, reads and unloads. */
    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, filename, 0, &data, &size);

    if (result == GSYS_LOAD_FILE_NO_MEMORY)
    {
        object_assert(OMAT_NEQ_NULL_5F9610, OBJECT_C_5F95E4, 276);
    }

    if (result != GSYS_LOAD_FILE_OK)
    {
        /* Guard: a missing file loads nothing and is no error. l3d_LoadLevelData_4CAB56 asks for "<level>/opkg" and
         * "<level>/opkg2" of every level, and the level of the mission select has neither. */
        if (result != GSYS_LOAD_FILE_NOT_FOUND)
        {
            /* Guard: an empty file or one that cannot be read is not loaded. */
            gsys_log_588F60("object_LoadModel(): \"%s\" is not loaded: %s\n", filename,
                            gsys_GetLoadFileResultText(result));
        }

        goto done;
    }

    omat = data;

    /* Guard: a damaged HMT file is not loaded. */
    checkError = object_CheckHmt(omat, (size_t)size);

    if (checkError)
    {
        gsys_log_588F60("object_LoadModel(): \"%s\" is damaged: %s\n", filename, checkError);
        goto done;
    }

    if ( !strcmp(path, KOELSCH_5F9620) )
        tint = 0;
    if (omat->root.texSectionOffset)
    {
        hmtTexSection = (struct hmt_tex_section *)((char *)omat + omat->root.texSectionOffset);
        omat->root.texSectionOffset = (unsigned int)(uintptr_t)hmtTexSection;
        for (i = 0; i < hmtTexSection->header.texCount; ++i)
        {
            struct hmt_texture_entry *tex = &hmtTexSection->entries[i];

            if ( tex->palOffset )
                tex->palOffset += (uintptr_t)omat;
            if ( tex->nameOffset )
                tex->nameOffset += (uintptr_t)omat;
            for (j = 0; j < HMT_TEXTURE_DATA_OFFSETS; ++j)
            {
                if (tex->dataOffsets[j])
                {
                    tex->dataOffsets[j] += (uintptr_t)omat;
                }
            }
            if ( (lodFlags & 2) != 0 )
            {
                downscale_HalveRGB24_469130((struct hal_tex_info *)tex);
                if ( (lodFlags & 4) != 0 )
                    downscale_HalveRGB24_469130((struct hal_tex_info *)tex);
            }
        }
    }
    if (omat->root.matCount)
    {
        matIdMap = gsys_Malloc_5846F0(2 * omat->root.matCount, 0);
        if ( !matIdMap )
            object_assert(MAT_LIST_NEQ_NULL_5F9654, OBJECT_C_5F9628, 335);
        for (i = 0; i < omat->root.matCount; ++i)
        {
            struct hmt_material_entry *mat = &omat->materials[i];

            if ((mat->flags & HMT_MAT_FLAG_TEXTURED) != 0)
            {
                halMaterialId = hal_CreateMaterial_5698B0(mat, &hmtTexSection->entries[mat->texIdx], 0);
            }
            else
            {
                halMaterialId = hal_CreateMaterial_5698B0(mat, 0, 0);
            }
            matIdMap[i] = halMaterialId;
        }
        hmtMatCount = omat->root.matCount;
        gsys_free_584960(omat);
        omat = 0;
        sprintf(filename, "%s_HOB", path);
        if ( opkgType > 0 )
            *pathTailChar = (char)(opkgType + '0');

        /* Port change: one call with the flag 256. The original adds 4 for the reallocating path and tries again
         * without it; the memory manager uses neither flag. */
        result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, filename, 256, &data, &size);

        if (result == GSYS_LOAD_FILE_NO_MEMORY)
        {
            object_assert(OPKG_NEQ_NULL_5F969C, OBJECT_C_5F9670, 367);
        }

        if (result != GSYS_LOAD_FILE_OK)
        {
            /* Guard: a HOB file that is missing, empty or cannot be read is not loaded; its materials stay. */
            gsys_log_588F60("object_LoadModel(): \"%s\" is not loaded: %s\n", filename,
                            gsys_GetLoadFileResultText(result));
            goto done;
        }

        destBuffer = data;

        /* Guard: a damaged HOB file is not loaded; its materials stay registered. */
        checkError = object_CheckHob(destBuffer, (size_t)size, hmtMatCount);

        if (checkError)
        {
            gsys_log_588F60("object_LoadModel(): \"%s\" is damaged: %s\n", filename, checkError);
            gsys_free_584960(destBuffer);
            goto done;
        }

        origBase = (int)(uintptr_t)destBuffer;
        bufferBase = (int)(uintptr_t)destBuffer;
        if ( reallocFlag )
        {
            origHobBuffer = destBuffer;
            destBuffer = gsys_Malloc_5846F0(destBuffer->root.unk_04 + 4, 256);
            if ( !destBuffer )
                object_assert(OPKG_NEQ_NULL_5F96D8, OBJECT_C_5F96AC, 381);
            memcpy(destBuffer, origHobBuffer, origHobBuffer->root.unk_04 + 4);
            origBase = bufferBase;
            bufferBase = (int)(uintptr_t)destBuffer;
        }
        for (i = 0; i < destBuffer->root.objectCount; ++i)
        {
            struct hob_object *obj = &destBuffer->objects[i];
            struct hob_fg_header **fgLod = &obj->fgLOD0; /* fgLOD0..fgLOD3 are consecutive */

            obj->loadFlag1 = OBJ_LOAD1_SIMPLE_ELIGIBLE;
            obj->instanceCount = 0;
            obj->loadFrameCounter = render_FrameCounter_704FE4;
            obj->partNameTable = (char *)obj->partNameTable + bufferBase;
            keptList = (struct object_mesh_dir_entry *)((char *)obj->meshDirectory + bufferBase);
            obj->meshDirectory = keptList;
            for ( k = 0; keptList[k].meshPtr; ++k )
                keptList[k].meshPtr = (char *)keptList[k].meshPtr + bufferBase;
            obj->anchorTable = (struct object_anchor_header *)((char *)obj->anchorTable + bufferBase);
            obj->shapeTable = (struct raytest_shape_entry *)((uintptr_t)obj->shapeTable + bufferBase);
            if ( obj->sceneRoot )
                obj->sceneRoot = (struct hob_node *)((char *)obj->sceneRoot + bufferBase);
            if ( obj->partsHeader )
            {
                partsHeader = (struct hob_parts_header *)((char *)obj->partsHeader + bufferBase);
                obj->partsHeader = partsHeader;
                for ( m = 0; m < partsHeader->partCount; ++m )
                    partsHeader->parts[m].node = (struct hob_node *)((char *)partsHeader->parts[m].node + bufferBase);
                if ( partsHeader->partCount != 1 || partsHeader->extraCount != 1 )
                    obj->loadFlag1 &= ~1u;
            }
            for ( k = 0; k < 4; ++k )
            {
                if ( fgLod[k] )
                {
                    fgHeader = (struct hob_fg_header *)(bufferBase + (int)(uintptr_t)fgLod[k]);
                    fgLod[k] = fgHeader;
                    m = 0;
                    j = 0;
                    while ( j < fgHeader->groupCount )
                    {
                        while ( fgHeader->slots[m] )
                        {
                            fgHeader->slots[m] = (struct hob_meshdef0 *)((char *)fgHeader->slots[m] + bufferBase);
                            if ( k > 0 )
                            {
                                fgHeader->slots[m]->next = 0;
                                object_FixupMeshChain_4725D4(fgHeader->slots[m], bufferBase, origBase, matIdMap, keptList);
                                if ( tint )
                                    object_ApplyColorTint_4729D4(fgHeader->slots[m], tint);
                                if ( meshFlagsOrMask )
                                    object_SetMeshFlagBits_47253E(fgHeader->slots[m], meshFlagsOrMask, 0);
                            }
                            ++m;
                        }
                        ++j;
                        ++m;
                    }
                }
            }
            object_SetupLod0Mesh_4727A4(obj->sceneRoot, bufferBase, origBase, matIdMap, keptList);
            if ( meshFlagsOrMask )
                object_ApplyFlagsToLod0_472574(obj->sceneRoot, meshFlagsOrMask, 0);
            if ( tint )
                object_ApplyTintToLod0_4730EC(obj->sceneRoot, tint);
            if ( reallocFlag )
            {
                object_CacheUnlistedMeshes_46F9BA(obj->sceneRoot, keptList);
                for ( k = 1; k < 4; ++k )
                {
                    if ( fgLod[k] )
                    {
                        fgHeaderToCache = fgLod[k];
                        m = 0;
                        j = 0;
                        while ( j < fgHeaderToCache->groupCount )
                        {
                            while ( fgHeaderToCache->slots[m] )
                                hal_CacheObject_56B4B0((struct hal_object *)fgHeaderToCache->slots[m++], 0, 0);
                            ++j;
                            ++m;
                        }
                    }
                }
                obj->instanceCount = 1;
                obj->loadFlag1 |= OBJ_LOAD1_REALLOC_TAKEN;
            }
            j = 0;
            for ( m = 0; m < 16 && obj->name[m]; ++m )
                j += obj->name[m];
            j %= 25;
            m = object_HashFreeListHead_64B27C;
            if ( object_HashFreeListHead_64B27C == 0xFFFF )
                object_assert(J_NEQ_ODIR_END_5F9714, OBJECT_C_5F96E8, 501);
            object_HashFreeListHead_64B27C = object_HashSlots_64B288[m].next;
            object_HashSlots_64B288[m].next = object_HashBuckets_64B240[j];
            object_HashBuckets_64B240[j] = (unsigned __int16)m;
            object_HashSlots_64B288[m].modelData = obj;
            object_HashSlots_64B288[m].modelBase = i == 0 ? destBuffer : 0;
        }
        if ( reallocFlag )
            gsys_free_584960(origHobBuffer);
    }

done:
    /* Guard: the memory of an HMT file without materials is freed; the original keeps it. */
    gsys_free_584960(omat);
    gsys_free_584960(matIdMap);
    game_DataResourceId_7051F0 = savedDataResourceId;
}
