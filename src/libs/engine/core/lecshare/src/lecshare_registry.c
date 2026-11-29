/**
 * @file lecshare_registry.c
 * @brief LecShare service registry -- 512-slot table with reverse-scan
 *        register, find-cache-aware iterator, and ref counting.
 *
 * Original module: lec (source file name not recorded in the binary) -- registry group.
 *
 * Faithful port: control flow, loop structure, and the deliberate
 * find-cache invalidation on every mutation are preserved one-to-one.
 * The state block itself is declared in @ref lecshare_registry_internal.h.
 *
 * Return types: @c lec_RegisterService_50BB16 returns @c int (0 / 1) and
 * @c lec_GetService_50BC78 returns @c void*; both match the @c lec_share
 * vtable slot types.
 */

#include <string.h>

#include "lecshare/registry.h"
#include "lecshare/strings.h"

#include "internal/lecshare_registry_internal.h"

/* ------------------------------------------------------------------ */
/*  Registry-private state.                                            */
/* ------------------------------------------------------------------ */

/**
 * Original: lec_StateBlock (@ 0x6B2FF0).
 */
struct lec_state_block lec_StateBlock_6B2FF0;

/**
 * Original: lec_FindCacheName (@ 0x6B0F88).
 */
char lec_FindCacheName_6B0F88[100];

/**
 * Original: lec_FindCacheIndex (@ 0x6B4808).
 */
int lec_FindCacheIndex_6B4808 = -1;

/* ------------------------------------------------------------------ */
/*  Public API.                                                        */
/* ------------------------------------------------------------------ */

int __cdecl lec_RegisterService_50BB16(char *name, void *func) {
    unsigned int rowsLeft;
    struct lec_service_entry *entry;
    struct lec_service_entry *newEntry;

    rowsLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount];
    lec_StateBlock_6B2FF0.findCache = 0;
    lec_StripWhitespace_50C673(name);
    while (1) {
        --entry;
        if (!rowsLeft--) {
            break;
        }
        if (!entry->name) {
            entry->name = name;
            entry->vtable = (struct lec_module_vtable *)func;
            entry->refCount = 0;
            return 0;
        }
    }
    if (lec_StateBlock_6B2FF0.serviceCount >= LEC_SERVICE_TABLE_SIZE) {
        return 1;
    }
    newEntry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount++];
    newEntry->name = name;
    newEntry->vtable = (struct lec_module_vtable *)func;
    newEntry->refCount = 0;
    return 0;
}

int __cdecl lec_UnregisterService_50BBDE(const char *name) {
    struct lec_service_entry *entry;
    unsigned int rowsLeft;
    int refCount;

    rowsLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount];
    lec_StateBlock_6B2FF0.findCache = 0;
    lec_StripWhitespace_50C673((char *)name);
    while (1) {
        --entry;
        if (!rowsLeft--) {
            break;
        }
        if (entry->name && !lec_CompareNames_50C6D6(entry->name, name)) {
            refCount = entry->refCount;
            memset(entry, 0, sizeof(struct lec_service_entry));
            return refCount;
        }
    }
    return 1;
}

struct lec_service_entry *__cdecl lec_FindServiceEntry_50C256(char *name) {
    struct lec_service_entry *entry;
    unsigned int rowsLeft;

    rowsLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount];
    while (1) {
        --entry;
        if (!rowsLeft--) {
            break;
        }
        if (!lec_CompareNames_50C6D6(entry->name, name)) {
            return entry;
        }
    }
    return 0;
}

int __cdecl lec_ReleaseService_50BDBD(void *func) {
    struct lec_service_entry *entry;
    unsigned int rowsLeft;

    rowsLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount];
    lec_StateBlock_6B2FF0.findCache = 0;
    while (1) {
        --entry;
        if (!rowsLeft--) {
            break;
        }
        if (func == entry->vtable) {
            --entry->refCount;
            return 0;
        }
    }
    return 1;
}

int __cdecl lec_GetObjectsOfTypeCount_50C1B2(const char *typeName) {
    size_t typeLen;
    int nameLen;
    struct lec_service_entry *entry;
    unsigned int rowsLeft;
    int count;

    rowsLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount];
    count = 0;
    while (1) {
        --entry;
        if (!rowsLeft--) {
            break;
        }
        if (entry->name) {
            if (!typeName
                || ((typeLen = strlen(typeName), typeLen == (size_t)lec_GetNameLength_50C5C2(entry->name))
                    && (nameLen = lec_GetNameLength_50C5C2(entry->name),
                        !lec_CompareNamesN_50C757(typeName, entry->name, nameLen)))) {
                ++count;
            }
        }
    }
    return count;
}

char *__cdecl lec_FindService_50BFB8(const char *typeName, int index) {
    size_t typeLen;
    int nameLen;
    int newCacheIndex;
    int step;
    struct lec_service_entry *entry;
    unsigned int rowsLeft;

    rowsLeft = lec_StateBlock_6B2FF0.serviceCount;
    step = 1;
    if (!lec_StateBlock_6B2FF0.serviceCount || index < 0) {
        return 0;
    }
    if (!lec_StateBlock_6B2FF0.findCache
        || ((typeName || lec_FindCacheName_6B0F88[0])
            && (!typeName || lec_CompareNames_50C6D6(typeName, lec_FindCacheName_6B0F88)))) {
        entry = lec_StateBlock_6B2FF0.serviceTable;
        lec_FindCacheIndex_6B4808 = index;
    } else {
        if (index == lec_FindCacheIndex_6B4808) {
            return lec_StateBlock_6B2FF0.findCache->name;
        }
        if (index >= lec_FindCacheIndex_6B4808) {
            rowsLeft -= (unsigned int)(lec_StateBlock_6B2FF0.findCache - lec_StateBlock_6B2FF0.serviceTable) + 1u;
            newCacheIndex = index;
            index = index - lec_FindCacheIndex_6B4808 - 1;
        } else {
            step = -1;
            rowsLeft = (unsigned int)(lec_StateBlock_6B2FF0.findCache - lec_StateBlock_6B2FF0.serviceTable);
            newCacheIndex = index;
            index = lec_FindCacheIndex_6B4808 - index - 1;
        }
        lec_FindCacheIndex_6B4808 = newCacheIndex;
        entry = &lec_StateBlock_6B2FF0.findCache[step];
    }
    if (typeName) {
        strncpy(lec_FindCacheName_6B0F88, typeName, 0x63u);
        lec_FindCacheName_6B0F88[99] = 0;
    } else {
        lec_FindCacheName_6B0F88[0] = 0;
    }
    while (rowsLeft--) {
        if (entry->name) {
            if (!typeName
                || ((typeLen = strlen(typeName), typeLen == (size_t)lec_GetNameLength_50C5C2(entry->name))
                    && (nameLen = lec_GetNameLength_50C5C2(entry->name),
                        !lec_CompareNamesN_50C757(typeName, entry->name, nameLen)))) {
                if (!index--) {
                    lec_StateBlock_6B2FF0.findCache = entry;
                    return entry->name;
                }
            }
        }
        entry += step;
    }
    lec_StateBlock_6B2FF0.findCache = 0;
    return 0;
}
