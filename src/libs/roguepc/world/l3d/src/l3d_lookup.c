/**
 * @file l3d_lookup.c
 * @brief Named-entity hash lookup for the active level (256-bucket name
 *        hash) plus the box-dimension query helper.
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include "internal/l3d_internal.h"

void *__cdecl l3d_HashTableLookup_4CBA60(struct l3d_LevelData *level, const char *name)
{
    uint8_t hash;
    const char *i;
    const char *keyChar;
    struct l3d_hash_entry *entry;
    const char *nameChar;

    hash = (uint8_t)-1;
    for ( i = name; *i; ++i )
        hash = (uint8_t)(*i + 33 * hash);
    entry = level->hashBuckets[hash];
    if ( !entry )
        return 0;
    while ( entry->record != (void *)-1 )
    {
        keyChar = name;
        for ( nameChar = entry->name; *keyChar == *nameChar && *keyChar; ++nameChar )
            ++keyChar;
        if ( !*keyChar && !*nameChar )
            return entry->record;
        ++entry;
    }
    return 0;
}

void *__cdecl l3d_FindBoxByName_4CBA48(const char *name)
{
    return l3d_HashTableLookup_4CBA60(l3d_LevelData_704040, name);
}

struct l3d_routeBox *__cdecl l3d_QueryBoxDimensions_4CBB36(struct l3d_LevelData *level, int *outDims, const char *name)
{
    struct l3d_routeBox *v4;    // [esp+0h] [ebp-4h]

    v4 = (struct l3d_routeBox *)l3d_HashTableLookup_4CBA60(level, name);
    if ( v4 && outDims )
    {
        *outDims = v4->gridWidth;
        outDims[1] = v4->gridHeight;
        outDims[2] = 12 * v4->gridWidth + v4->gridHeight;
    }
    return v4;
}
