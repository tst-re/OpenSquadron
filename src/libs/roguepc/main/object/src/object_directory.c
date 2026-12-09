/**
 * @file object_directory.c
 * @brief Model-directory lifecycle + hash-based lookup for the object
 *        module: the 25-bucket model registry, the 96-slot hash pool,
 *        the simple-instance pool bookkeeping, and the name-lookup
 *        family (HasModel / LookupSimpleModel).
 *
 * Owns the module-private pool / hash globals (see object_internal.h).
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include "gsys/log.h"
#include "internal/object_internal.h"

/* ------------------------------------------------------------------ */
/*  Module-private global storage                                     */
/* ------------------------------------------------------------------ */

unsigned __int16   object_HashBuckets_64B240[25];
unsigned __int16   object_FlagBit7Count_64B274;
void              *object_SimpleBlocks_64B278;
unsigned __int16   object_HashFreeListHead_64B27C;
unsigned __int16   object_FlagBit8Count_64B280;
struct object_hash_slot object_HashSlots_64B288[96];
unsigned __int8    object_SimplePoolFreeCount_64B708;
char               object_SimplePoolFreeList_64B710[96];
int                object_SimplePoolUseCount_704CCC;
unsigned __int16   object_InstancePoolFreeListHead_7079E0;
char               object_InstancePoolFreeList_707A00[128];

/** LOD-distance default cutoff table (rdata @ 0x5F9570): {19.5, 32.0, 100.0, 200.0}. */
const float        object_DefaultLodDepths_5F9570[4] = { 19.5f, 32.0f, 100.0f, 200.0f };

/* ------------------------------------------------------------------ */

int __cdecl object_IsPointInBox_46F76E(const float *point, const float *box, int ignoreY)
{
    if ( *point < (double)box[4] )
        return 0;
    if ( box[4] + box[10] < *point )
        return 0;
    if ( point[2] < (double)box[6] )
        return 0;
    if ( box[6] + box[12] < point[2] )
        return 0;
    if ( ignoreY )
        return 1;
    if ( point[1] < (double)box[5] )
        return 0;
    return box[5] + box[11] >= point[1];
}

void __cdecl object_InitDirectory_46F820(void)
{
    int i;
    int j;
    int k;
    int m;

    for ( i = 0; i < 96; ++i )
        object_HashSlots_64B288[i].next = (unsigned short)(i + 1);
    object_HashSlots_64B288[95].next = (unsigned short)-1;
    for ( j = 0; j < 25; ++j )
        object_HashBuckets_64B240[j] = (unsigned short)-1;
    for ( k = 0; k < 128; ++k )
        object_InstancePoolFreeList_707A00[k] = (char)(k + 1);
    object_InstancePoolFreeListHead_7079E0 = 127;
    object_HashFreeListHead_64B27C = 0;
    object_FlagBit8Count_64B280 = 0;
    object_FlagBit7Count_64B274 = 0;
    object_SimpleBlocks_64B278 = gsys_Malloc_5846F0(0x3A80u, 0);
    if ( !object_SimpleBlocks_64B278 )
        object_assert(SIMPLE_BLOCKS_NEQ_NULL_5F95AC, OBJECT_C_5F9580, 135);
    for ( m = 0; m < 96; ++m )
        object_SimplePoolFreeList_64B710[m] = (char)m;
    object_SimplePoolFreeCount_64B708 = 96;
    object_SimplePoolUseCount_704CCC = 0;
}

void __cdecl object_FreeAllModels_46F942(void)
{
    int slotIdx;
    int i;

    for ( i = 0; i < 25; ++i )
    {
        while ( 1 )
        {
            slotIdx = object_HashBuckets_64B240[i];
            if ( slotIdx == 0xFFFF )
                break;
            if ( object_HashSlots_64B288[slotIdx].modelBase )
                gsys_free_584960(object_HashSlots_64B288[slotIdx].modelBase);
            object_HashBuckets_64B240[i] = object_HashSlots_64B288[slotIdx].next;
        }
    }
}

BOOL __cdecl object_HasModel_4705EB(const char *name)
{
    int i;
    int j;
    char *modelData;
    int nameHash;
    int k;

    nameHash = 0;
    for ( i = 0; name[i]; ++i )
        nameHash += name[i];
    for ( j = object_HashBuckets_64B240[nameHash % 25]; j != 0xFFFF; j = object_HashSlots_64B288[j].next )
    {
        modelData = object_HashSlots_64B288[j].modelData->name;
        for ( k = 0; k < 16 && name[k] && name[k] == modelData[k]; ++k )
            ;
        if ( name[k] == modelData[k] )
            break;
    }
    return j != 0xFFFF;
}

struct hob_object *__cdecl object_LookupSimpleModel_47136C(const char *name)
{
    int i;
    int j;
    struct hob_object *modelData;
    int nameHash;
    int k;

    nameHash = 0;
    for ( i = 0; name[i]; ++i )
        nameHash += name[i];
    for ( j = object_HashBuckets_64B240[nameHash % 25]; j != 0xFFFF; j = object_HashSlots_64B288[j].next )
    {
        modelData = object_HashSlots_64B288[j].modelData;
        for ( k = 0; k < 16 && name[k] && name[k] == modelData->name[k]; ++k )
            ;
        if ( name[k] == modelData->name[k] )
            break;
    }
    if ( j == 0xFFFF || (object_HashSlots_64B288[j].modelData->loadFlag1 & 1) == 0 )
        return 0;
    else
        return object_HashSlots_64B288[j].modelData;
}
