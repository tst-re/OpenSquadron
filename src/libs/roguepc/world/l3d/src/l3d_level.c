/**
 * @file l3d_level.c
 * @brief Level placement load/free, default-model lookup, spatial-grid
 *        insertion, and spline->named-box association graph build.
 *
 * The on-disk L3DP payload stores inter-section references as byte offsets
 * relative to the payload head; @ref l3d_LoadLevelData_4CAB56 relocates
 * every offset to an absolute pointer at load time. The relocation
 * arithmetic below is byte-granular (matching the binary), hence the
 * explicit char* casts.
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include "internal/l3d_internal.h"
#include <stdlib.h>
#include <stdarg.h>


char *__cdecl l3d_GetDefaultModelKeyForType_432C4B(char typeCode)
{
    char *result;   // eax

    switch ( typeCode )
    {
        case OBJTYPE_NONE:
        case OBJTYPE_DEST_BUILDING:
        case OBJTYPE_YACHT:
        case OBJTYPE_TRAIN_PILOT:
        case OBJTYPE_LANDING_PLATFORM:
        case OBJTYPE_POWER_GENERATOR:
        case OBJTYPE_NONDESTRUCT_4B:
            result = 0;
            break;
        case OBJTYPE_GUN_TURRET:
            result = I_GTU_HI_5EEA34;
            break;
        case OBJTYPE_MEGA_TURRET:
            result = MEGATURRET_5EEA1C;
            break;
        case OBJTYPE_RADAR_DISH:
            result = B_LRSP_5EE9F8;
            break;
        case OBJTYPE_REBEL_TRANSPORT:
            result = REB_TRANSPORT_5EEA00;
            break;
        case OBJTYPE_REBEL_COMBAT:
            result = R_COMBAT_5EEA10;
            break;
        case OBJTYPE_REBEL_TURRET:
            result = R_TUR_HI_5EEA28;
            break;
        case OBJTYPE_TALORAAN_TURRET:
            result = B_TTU_HI_5EE9EC;
            break;
        default:
            result = 0;
            break;
    }
    return result;
}

void __cdecl l3d_InsertObjectIntoGrid_4CA9D0(void *object, struct math_vec3 *position)
{
    int v2;             // [esp+0h] [ebp-14h]
    uint16_t v3;        // [esp+4h] [ebp-10h]
    struct map_node *v4;// [esp+8h] [ebp-Ch]
    int v5;             // [esp+Ch] [ebp-8h]
    int v6;             // [esp+10h] [ebp-4h]

    v2 = (int32_t)((position->x - l3d_GridOriginX_704044) / 4.0f);
    if ( v2 >= 0 )
    {
        if ( v2 >= l3d_GridWidth_704054 )
            v2 = l3d_GridWidth_704054 - 1;
    }
    else
    {
        v2 = 0;
    }
    v5 = (int32_t)((position->z - l3d_GridOriginZ_704048) / 4.0f);
    if ( v5 >= 0 )
    {
        if ( v5 >= l3d_GridHeight_704058 )
            v5 = l3d_GridHeight_704058 - 1;
    }
    else
    {
        v5 = 0;
    }
    v6 = l3d_GridWidth_704054 * v5 + v2;
    v3 = world_CurrentMapNode_703DCC;
    if ( world_CurrentMapNode_703DCC == 0xFFFF )
    {
        hal_DrawDebugString_56F5C0(PANIC__RUNNING_OUT_OF_MAP_NODES_602108);
    }
    else
    {
        v4 = &world_MapNode_703F8C[world_CurrentMapNode_703DCC];
        world_CurrentMapNode_703DCC = v4->nextIndex;
        if ( world_CurrentMapNode_703DCC != 0xFFFF )
            world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = (uint16_t)-1;
        v4->nextIndex = l3d_GridCellHeads_70405C[v6];
        if ( v4->nextIndex != 0xFFFF )
            world_MapNode_703F8C[v4->nextIndex].prevIndex = v3;
        v4->prevIndex = (uint16_t)-1;
        v4->cellIndex = (uint16_t)v6;
        v4->kind = 3;
        v4->value = object;
        l3d_GridCellHeads_70405C[v6] = v3;
    }
}

void *__cdecl l3d_LoadLevelData_4CAB56(const char *path)
{
    float xMax;
    float xMaxa;
    float zMax_4;
    float zMax_4a;
    double v6;
    double v7;
    double v8;
    double v9;
    double v10;
    double v11;
    double snapMinZ;
    double snapMinX;
    int typeCode;
    struct object_simple_instance *ArgList;
    int placement;
    uint16_t type;
    struct l3d_object *cutsceneObj;
    struct l3d_hash_entry *chainEntry;
    struct l3d_spline_node *spline;
    struct l3d_spline_node **splineTable;
    struct l3d_box_record *box;
    struct l3d_box_record **boxTable;
    struct l3d_group **groupTable;
    struct l3d_group *group;
    struct l3d_aux_object *aux;
    struct l3d_aux_object **auxTable;
    struct l3d_object *obj;
    struct l3d_object **objectTable;
    float worldOriginX;
    float minX;
    float minY;
    float worldOriginZ;
    float minZ;
    char buffer[40];
    int entryIdx;
    unsigned int i;
    float maxX;
    float maxY;
    float maxZ;
    struct l3d_LevelData *rawData;

    sprintf(buffer, "%s/dat", path);
    rawData = (struct l3d_LevelData *)data_LoadRawDataDefault_469116(buffer);
    worldOriginX = world_WorldOriginX_703FC0;
    worldOriginZ = world_WorldOriginZ_703FCC;
    maxX = world_WorldMaxX_703FC4;
    maxZ = world_WorldMaxZ_703FD0;
    maxY = 0.0f;
    minY = 0.0f;
    if ( rawData->numObjects )
    {
        objectTable = (struct l3d_object **)((char *)rawData->objects + (uintptr_t)rawData);
        rawData->objects = objectTable;
        for ( i = 0; i < (unsigned int)rawData->numObjects; ++i )
        {
            obj = (struct l3d_object *)((char *)objectTable + (uintptr_t)objectTable[i]);
            objectTable[i] = obj;
            if ( obj->name )
            {
                obj->name += (uintptr_t)obj;
                LOWORD(obj->genGate.flagId) = (uint16_t)-1; /* eventTriggerNodes[0]: empty list */
                obj->objectId = (uint16_t)-1;
                obj->aiInitParamCache = 0x80000000u;
            }
            if ( (obj->flags & 2) == 0 && obj->instanceName )
                obj->instanceName += (uintptr_t)obj;
            if ( game_CutsceneActive_7041CF )
            {
                switch ( obj->type )
                {
                    case OBJTYPE_NONE:
                    case OBJTYPE_GUN_TURRET:
                    case OBJTYPE_DEST_BUILDING:
                    case OBJTYPE_YACHT:
                    case OBJTYPE_MEGA_TURRET:
                    case OBJTYPE_RADAR_DISH:
                    case OBJTYPE_REBEL_TRANSPORT:
                    case OBJTYPE_REBEL_COMBAT:
                    case OBJTYPE_TRAIN_PILOT:
                    case OBJTYPE_REBEL_TURRET:
                    case OBJTYPE_TALORAAN_TURRET:
                    case OBJTYPE_LANDING_PLATFORM:
                    case OBJTYPE_POWER_GENERATOR:
                    case OBJTYPE_NONDESTRUCT_4B:
                        break;
                    case OBJTYPE_SHIELD:
                        if ( l3d_CutsceneExtrpFlag_704200 )
                            obj->type = (uint16_t)-1;
                        break;
                    default:
                        obj->type = (uint16_t)-1;
                        break;
                }
            }
            if ( obj->spawnPosition.x >= worldOriginX )
            {
                if ( obj->spawnPosition.x > maxX )
                    maxX = obj->spawnPosition.x;
            }
            else
            {
                worldOriginX = obj->spawnPosition.x;
            }
            if ( obj->spawnPosition.y >= minY )
            {
                if ( obj->spawnPosition.y > maxY )
                    maxY = obj->spawnPosition.y;
            }
            else
            {
                minY = obj->spawnPosition.y;
            }
            if ( obj->spawnPosition.z >= worldOriginZ )
            {
                if ( obj->spawnPosition.z > maxZ )
                    maxZ = obj->spawnPosition.z;
            }
            else
            {
                worldOriginZ = obj->spawnPosition.z;
            }
        }
    }
    else
    {
        rawData->objects = 0;
    }
    if ( rawData->numAuxObjects )
    {
        auxTable = (struct l3d_aux_object **)((char *)rawData->auxObjects + (uintptr_t)rawData);
        rawData->auxObjects = auxTable;
        for ( i = 0; i < (unsigned int)rawData->numAuxObjects; ++i )
        {
            aux = (struct l3d_aux_object *)((char *)auxTable + (uintptr_t)auxTable[i]);
            auxTable[i] = aux;
            if ( aux->name )
                aux->name += (uintptr_t)aux;
            if ( aux->position.x >= worldOriginX )
            {
                if ( aux->position.x > maxX )
                    maxX = aux->position.x;
            }
            else
            {
                worldOriginX = aux->position.x;
            }
            if ( aux->position.y >= minY )
            {
                if ( aux->position.y > maxY )
                    maxY = aux->position.y;
            }
            else
            {
                minY = aux->position.y;
            }
            if ( aux->position.z >= worldOriginZ )
            {
                if ( aux->position.z > maxZ )
                    maxZ = aux->position.z;
            }
            else
            {
                worldOriginZ = aux->position.z;
            }
        }
    }
    else
    {
        rawData->auxObjects = 0;
    }
    if ( rawData->numGroups )
    {
        groupTable = (struct l3d_group **)((char *)rawData->groups + (uintptr_t)rawData);
        rawData->groups = groupTable;
        for ( i = 0; i < (unsigned int)rawData->numGroups; ++i )
        {
            group = (struct l3d_group *)((char *)groupTable + (uintptr_t)groupTable[i]);
            groupTable[i] = group;
            if ( group->name )
                group->name += (uintptr_t)group;
            if ( group->points )
                group->points = (struct math_vec3 *)((char *)group->points + (uintptr_t)group);
            if ( group->numAttachments )
                group->attachments = (char *)group->attachments + (uintptr_t)group;
        }
    }
    else
    {
        rawData->groups = 0;
    }
    if ( rawData->numBoxes )
    {
        boxTable = (struct l3d_box_record **)((char *)rawData->boxes + (uintptr_t)rawData);
        rawData->boxes = boxTable;
        for ( i = 0; i < (unsigned int)rawData->numBoxes; ++i )
        {
            box = (struct l3d_box_record *)((char *)boxTable + (uintptr_t)boxTable[i]);
            boxTable[i] = box;
            if ( box->name )
            {
                box->name += (uintptr_t)box;
                box->spawnedMsgId = (uint16_t)-1;
            }
            typeCode = box->typeCode;
            if ( typeCode == 4 )
            {
                zMax_4 = box->minCorner.z + box->size.z;
                xMax = box->minCorner.x + box->size.x;
                world_MarkRegionHalfStep_4D4E2B(box->minCorner.x, xMax, box->minCorner.z, zMax_4);
            }
            else if ( typeCode == 5 )
            {
                zMax_4a = box->minCorner.z + box->size.z;
                xMaxa = box->minCorner.x + box->size.x;
                world_MarkRegionSmooth_4D4C90(box->minCorner.x, xMaxa, box->minCorner.z, zMax_4a);
            }
        }
    }
    else
    {
        rawData->boxes = 0;
    }
    if ( rawData->numSplines )
    {
        splineTable = (struct l3d_spline_node **)((char *)rawData->splines + (uintptr_t)rawData);
        rawData->splines = splineTable;
        for ( i = 0; i < (unsigned int)rawData->numSplines; ++i )
        {
            spline = (struct l3d_spline_node *)((char *)splineTable + (uintptr_t)splineTable[i]);
            splineTable[i] = spline;
            if ( spline->name )
            {
                spline->name += (uintptr_t)spline;
                spline->runtimeId = (uint16_t)-1;
            }
        }
    }
    else
    {
        rawData->splines = 0;
    }
    if ( rawData->hashBuckets )
    {
        rawData->hashBuckets = (struct l3d_hash_entry **)((char *)rawData->hashBuckets + (uintptr_t)rawData);
        for ( i = 0; i < 256; ++i )
        {
            if ( rawData->hashBuckets[i] )
            {
                /* the bucket offsets are relative to the start of the bucket table */
                chainEntry = (struct l3d_hash_entry *)((char *)rawData->hashBuckets + (uintptr_t)rawData->hashBuckets[i]);
                rawData->hashBuckets[i] = chainEntry;
                entryIdx = 0;
                /* on disk an entry is {kind, index}; it becomes {record, name} */
                while ( (intptr_t)chainEntry->record != -1 )
                {
                    switch ( (uintptr_t)chainEntry->record )
                    {
                        case 0:
                            chainEntry->record = rawData->objects[(uintptr_t)chainEntry->name];
                            chainEntry->name = ((struct l3d_object *)chainEntry->record)->name;
                            break;
                        case 2:
                            chainEntry->record = rawData->auxObjects[(uintptr_t)chainEntry->name];
                            chainEntry->name = ((struct l3d_aux_object *)chainEntry->record)->name;
                            break;
                        case 3:
                            chainEntry->record = rawData->groups[(uintptr_t)chainEntry->name];
                            chainEntry->name = ((struct l3d_group *)chainEntry->record)->name;
                            break;
                        case 6:
                            chainEntry->record = rawData->boxes[(uintptr_t)chainEntry->name];
                            chainEntry->name = ((struct l3d_box_record *)chainEntry->record)->name;
                            break;
                        case 7:
                            chainEntry->record = rawData->splines[(uintptr_t)chainEntry->name];
                            chainEntry->name = ((struct l3d_spline_node *)chainEntry->record)->name;
                            break;
                        default:
                            chainEntry->record = 0;
                            chainEntry->name = 0;
                            break;
                    }
                    ++chainEntry;
                    ++entryIdx;
                }
            }
        }
    }
    if ( l3d_PrecacheModeFlag_7041E0 == 1 )
        return rawData;
    l3d_LevelData_704040 = rawData;
    if ( worldOriginX >= 0.0f )
        snapMinX = worldOriginX - fmodf(worldOriginX, 4.0f);
    else
        snapMinX = worldOriginX - 4.0 - fmodf(worldOriginX, 4.0f);
    if ( worldOriginZ >= 0.0f )
        snapMinZ = worldOriginZ - fmodf(worldOriginZ, 4.0f);
    else
        snapMinZ = worldOriginZ - 4.0 - fmodf(worldOriginZ, 4.0f);
    if ( maxX >= 0.0f )
    {
        v9 = maxX + 4.0;
        v10 = v9 - fmodf(maxX, 4.0f);
    }
    else
    {
        v11 = maxX;
        v10 = v11 - fmodf(maxX, 4.0f);
    }
    maxX = (float)v10;
    if ( maxZ >= 0.0f )
    {
        v6 = maxZ + 4.0;
        v7 = v6 - fmodf(maxZ, 4.0f);
    }
    else
    {
        v8 = maxZ;
        v7 = v8 - fmodf(maxZ, 4.0f);
    }
    maxZ = (float)v7;
    minX = (float)snapMinX;
    l3d_GridWidth_704054 = (int32_t)((maxX - minX) / 4.0f);
    if ( l3d_GridWidth_704054 <= 0 )
        l3d_GridWidth_704054 = 1;
    minZ = (float)snapMinZ;
    l3d_GridHeight_704058 = (int32_t)((maxZ - minZ) / 4.0f);
    if ( l3d_GridHeight_704058 <= 0 )
        l3d_GridHeight_704058 = 1;
    l3d_GridOriginX_704044 = (float)snapMinX;
    l3d_GridOriginZ_704048 = (float)snapMinZ;
    l3d_GridMaxX_70404C = maxX;
    l3d_GridMaxZ_704050 = maxZ;
    if ( !game_CutsceneActive_7041CF )
        l3d_LinkSplinesToBoxes_4CC6F5(rawData->splines, rawData->numSplines);
    worldObjects_LoadLevelModels_4C0100();
    if ( game_CutsceneActive_7041CF )
    {
        for ( i = 0; i < (unsigned int)l3d_LevelData_704040->numObjects; ++i )
        {
            cutsceneObj = l3d_LevelData_704040->objects[i];
            type = cutsceneObj->type;
            if ( cutsceneObj->type != 0xFFFF
              && type != OBJTYPE_DEST_BUILDING
              && type != OBJTYPE_SHIELD
              && type != OBJTYPE_POWER_GENERATOR )
            {
                if ( !cutsceneObj->instanceName )
                    cutsceneObj->instanceName = l3d_GetDefaultModelKeyForType_432C4B((char)type);
                cutsceneObj->type = OBJTYPE_NONE;
            }
        }
    }
    l3d_GridCellHeads_70405C = (uint16_t *)gsys_Malloc_5846F0(2 * l3d_GridHeight_704058 * l3d_GridWidth_704054, 0);
    if ( !l3d_GridCellHeads_70405C )
        _assert(L3D_MAP_NEQ_NULL_60215C, L3D_C_602130, 437);
    for ( i = 0; i < (unsigned int)(l3d_GridHeight_704058 * l3d_GridWidth_704054); ++i )
        l3d_GridCellHeads_70405C[i] = (uint16_t)-1;
    i = 0;
    l3d_NonGridObjectCount_64C730 = 0;
    while ( i < (unsigned int)rawData->numObjects )
    {
        if ( (rawData->objects[i]->flags & 4) == 0 )
        {
            if ( game_CutsceneActive_7041CF )
                placement = 1;
            else
                placement = worldObjects_ClassifyObjectGridPlacement_4C12C3(rawData->objects[i]);
            if ( placement == 1 )
            {
                l3d_InsertObjectIntoGrid_4CA9D0(rawData->objects[i], &rawData->objects[i]->spawnPosition);
            }
            else if ( placement == 2 )
            {
                ++l3d_NonGridObjectCount_64C730;
            }
        }
        ++i;
    }
    if ( l3d_NonGridObjectCount_64C730 )
    {
        l3d_NonGridObjects_64C72C = gsys_Malloc_5846F0(4 * l3d_NonGridObjectCount_64C730, 0);
        if ( !l3d_NonGridObjects_64C72C )
            _assert(NONGRIDOBJECTS_NEQ_NULL_602198, L3D_C_60216C, 467);
        i = 0;
        entryIdx = 0;
        while ( i < (unsigned int)rawData->numObjects )
        {
            if ( (rawData->objects[i]->flags & 4) == 0
              && worldObjects_ClassifyObjectGridPlacement_4C12C3(rawData->objects[i]) == 2 )
            {
                ((void **)l3d_NonGridObjects_64C72C)[entryIdx++] = rawData->objects[i];
            }
            ++i;
        }
    }
    else
    {
        l3d_NonGridObjects_64C72C = 0;
    }
    if ( !game_CutsceneActive_7041CF )
    {
        for ( i = 0; i < (unsigned int)rawData->numSplines; ++i )
        {
            if ( (rawData->splines[i]->flags & 4) == 0 )
                l3d_InsertObjectIntoGrid_4CA9D0(rawData->splines[i], &rawData->splines[i]->position);
        }
        for ( i = 0; i < (unsigned int)rawData->numBoxes; ++i )
        {
            /* spawn gate: bit 7 of the box flags (box + 0x34) */
            if ( (rawData->boxes[i]->flags & 0x80) != 0 )
            {
                /* Pointer only -- the name is not dereferenced here so a bad
                 * relocation shows up in the trace instead of faulting in it. */
                /* initData of the spawned object is the box record, viewed as l3d_object */
                worldObjects_SpawnObject_4C0CB6((struct l3d_object *)rawData->boxes[i]);
            }
        }
    }
    sprintf(buffer, "%s/opkg", path);
    object_LoadModel_46FA6C(buffer, &world_TintColor_704000.r, 1, 0);
    sprintf(buffer, "%s/opkg2", path);
    object_LoadModel_46FA6C(buffer, &world_TintColor_704000.r, 1, 0);
    if ( game_levelId_704264 == 10 )
    {
        ArgList = object_LookupAndAllocInstance_4706D7(B_TSP_HI_6021C4);
        if ( ArgList )
        {
            ArgList->header.modelData->boundingRadius = ArgList->header.modelData->boundingRadius * 1.5f;
            object_DisposeInstance_4710E0(&ArgList->header);
        }
    }
    return 0;
}

void __cdecl l3d_FreeLevelData_4CBA16(void)
{
    gsys_free_584960(l3d_NonGridObjects_64C72C);
    l3d_NonGridObjects_64C72C = 0;
    gsys_free_584960(l3d_LevelData_704040);
    gsys_free_584960(l3d_GridCellHeads_70405C);
}

void __cdecl l3d_LinkSplinesToBoxes_4CC6F5(struct l3d_spline_node **splineList, int splineCount)
{
    int type;             // [esp+0h] [ebp-2Ch]
    int *generatorBox;     // [esp+8h] [ebp-24h]
    int xzOnlyMetric;             // [esp+Ch] [ebp-20h]
    char *node;    // [esp+10h] [ebp-1Ch]
    int16_t ref;         // [esp+14h] [ebp-18h]
    int slotIdx;        // [esp+18h] [ebp-14h]
    int refIdx;         // [esp+18h] [ebp-14h]
    char *name;         // [esp+1Ch] [ebp-10h]
    char *nameEnd;       // [esp+20h] [ebp-Ch]
    uint16_t *targetBox;// [esp+24h] [ebp-8h]
    char *playerRefs;         // [esp+28h] [ebp-4h]

    radar_ClearBoxRegistry_477981();
    playerRefs = world_GetCraftSplineSlot_4D9D6A(0);
    *(uint16_t *)playerRefs = (uint16_t)-1;
    while ( splineCount > 0 )
    {
        xzOnlyMetric = 0;
        node = (char *)*splineList;
        /* Type tag is the ZERO-EXTENDED u16 at +0x00 (0x004CC733:
         * `xor ecx, ecx / mov cx, word ptr [eax]`), not a dword. The u16 at
         * +0x02 is l3d_object::kind, which is 7 for every spline record -- a
         * dword read yields 0x0007xxxx and matches none of the three cases,
         * so radar_RegisterBox_47798F was never reached. */
        type = *(uint16_t *)node;
        if ( type == 24 )
        {
            name = &node[*(int *)(node + 22 * 4)];
            xzOnlyMetric = *(int *)(node + 13 * 4);
        }
        else if ( type == 25 )
        {
            xzOnlyMetric = *(int *)(node + 17 * 4);
            name = &node[*(int *)(node + 26 * 4)];
            generatorBox = (int *)l3d_FindBoxByName_4CBA48(&node[*(int *)(node + 32 * 4)]);
            if ( generatorBox )
                generatorBox[19] |= 4u;
        }
        else
        {
            if ( type == ':' )
                radar_RegisterBox_47798F((struct radar_region *)node);
            name = 0;
        }
        if ( name && worldObjects_ClassifyObjectGridPlacement_4C12C3((struct l3d_object *)node) == 1 )
        {
            /* l3d_object::index, the u16 at +0x04 (0x004CC7F3:
             * `mov dx, word ptr [ecx + 4]`) -- not the dword playerRefs at +0x08. */
            ref = *(int16_t *)(node + 4);
            if ( xzOnlyMetric )
                ref |= 0x4000;
            if ( *name )
                ++name;
            while ( *name )
            {
                for ( nameEnd = name; *nameEnd && *nameEnd != '|'; ++nameEnd )
                    ;
                if ( *nameEnd )
                    *nameEnd = 0;
                else
                    --nameEnd;
                if ( *name == 'p' && name[1] == 'l' && name[2] == 'y' && !name[3] )
                {
                    for ( slotIdx = 0; slotIdx < 63; ++slotIdx )
                    {
                        if ( *(uint16_t *)&playerRefs[2 * slotIdx] == 0xFFFF )
                        {
                            *(uint16_t *)&playerRefs[2 * slotIdx] = (uint16_t)ref;
                            *(uint16_t *)&playerRefs[2 * slotIdx + 2] = (uint16_t)-1;
                            break;
                        }
                    }
                }
                else
                {
                    targetBox = (uint16_t *)l3d_FindBoxByName_4CBA48(name);
                    if ( targetBox )
                    {
                        for ( refIdx = 0; refIdx < 11; ++refIdx )
                        {
                            if ( targetBox[refIdx + 26] == 0xFFFF )
                            {
                                targetBox[refIdx + 26] = (uint16_t)ref;
                                targetBox[refIdx + 27] = (uint16_t)-1;
                                break;
                            }
                        }
                    }
                }
                name = nameEnd + 1;
            }
        }
        ++splineList;
        --splineCount;
    }
}
