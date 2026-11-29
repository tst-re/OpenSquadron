/**
 * @file symtable_var.c
 * @brief Variable lookup / alloc / read / write / rename / free / resize and
 *        the DumpEntry debug dump.
 *
 * The variable record (struct symtable_var):
 *   Bytes 0..7   = (prev, next)        list node.
 *   Bytes 8..47  = name[40]            variable name (no terminator when it
 *                                      is 40 characters long, see below).
 *   Bytes 48..51 = type                0..15.
 *   Bytes 52..55 = count               element count.
 *   Bytes 56..59 = dataSize            TypeSizes[type] * count.
 *   Bytes 60..   = data                element array.
 *   trailing 4 bytes after data        guard word = 0x61746164 ("data").
 *
 * Public-facing pointer is the @c data area (raw byte 60); helpers
 * back up by 60 bytes to recover the header.
 *
 * Names are copied with min(nameLen, 40) characters and the terminator is
 * written at name[min(nameLen, 40)]. For a name of 40 or more characters that
 * byte is the low byte of the type field: VarAllocN stores the type right
 * afterwards, VarRename does not (it clears that byte of the existing type).
 *
 * Original source file: SYMBOL.C
 */

#include <stddef.h>
#include <string.h>

#include "lecshare/types.h"
#include "insane/memory.h"
#include "list/list.h"
#include "symtable/types.h"
#include "symtable/service.h"
#include "script/service.h"   /* script_FreeString_510839 */

#include "internal/symtable_internal.h"

static char SYMBOL_C_633924[] = "F:\\btm\\insane\\source\\clami\\Symbol.c";
static char SYMBOL_C_63397C[] = "F:\\btm\\insane\\source\\clami\\Symbol.c";
static char VARIABLE_ALLOC_S_ALREADY_EXISTS_6338D0[] = "variable_alloc() - %s already exists";
static char VARIABLE_ALLOC_ILLEGAL_TYPE_D_FOR_S_6338F8[] = "variable_alloc() - Illegal type %d for %s";
static char VARIABLE_ALLOC_CANNOT_ALLOCATE_MEMORY_FOR_S_633948[] = "variable_alloc() - Cannot allocate memory for %s";
static char VARIABLE_FETCH_VARIABLE_S_HAS_BEEN_OVERWRITTEN_6339A0[] = "variable_fetch() - Variable %s has been overwritten";
static char VARIABLE_GETVAL_VARIABLE_BOUNDS_D_EXCEEDED_FOR_S_6339D4[] = "variable_getval() - Variable bounds %d exceeded for %s";
static char VARIABLE_SETVAL_VARIABLE_BOUNDS_D_EXCEEDED_FOR_S_633A0C[] = "variable_setval() - Variable bounds %d exceeded for %s";
static char VARIABLE_RENAME__S_ALREADY_EXISTS_633A44[] = "variable_rename() - %s already exists";
static char TMP_RESIZE_633A6C[] = "$TMP_RESIZE";
static char S__D_D_MAX_D_633A78[] = "%s (%d/%d Max %d)";
static char asc_633A8C[] = "\n";

/* The guard word after the data area: ASCII "data" = 0x61746164 (little-endian). */
#define SYMTABLE_VAR_GUARD 0x61746164u

/* script.lib releases the code-entry handle stored in the first dword of the
 * data of a type-14 (<proc>) variable: script_FreeString_510839 (script/service.h). */

void *__cdecl symtable_VarFind_512970(
    int entryIndex,
    char *name,
    int *outType,
    int *outCount,
    size_t nameLen,
    int searchParent)
{
    struct symtable_var   *varNode;
    struct symtable_entry *scope;

    scope = &symtable_Entries_6B4950[entryIndex];
    for (varNode = (struct symtable_var *)scope->varList.first; ; varNode = (struct symtable_var *)varNode->node.next) {
        if (varNode == (struct symtable_var *)&scope->varList.last) {
            if (entryIndex && searchParent) {
                /* miss: continue in the parent entry (entry 0 never has one) */
                return symtable_VarFind_512970(scope->id, name, outType, outCount, nameLen, searchParent);
            } else {
                return 0;
            }
        }
        if (!strncmp(name, varNode->name, nameLen)
            && !varNode->name[nameLen])
        {
            break;
        }
    }
    list_Unlink_550B29(&varNode->node);
    /* most recently used node goes to the front of the list */
    list_Insert_550ABD(&varNode->node, (struct list_node *)&scope->varList, 0);

    if (outType) {
        *outType = varNode->type;
    }
    if (outCount) {
        *outCount = varNode->count;
    }
    if (*(unsigned int *)((char *)varNode + 60 + (unsigned int)varNode->dataSize) != SYMTABLE_VAR_GUARD) {
        symtable_Share_6B4940->Printf_50C66C(
            VARIABLE_FETCH_VARIABLE_S_HAS_BEEN_OVERWRITTEN_6339A0,
            varNode->name);
    }
    return (char *)varNode + 60;
}

void *__cdecl symtable_VarFetch_512923(int entryIndex, char *name, int *outType, int *outCount)
{
    size_t nameLen = strlen(name);
    return symtable_VarFetchN_51294D(entryIndex, name, outType, outCount, nameLen);
}

void *__cdecl symtable_VarFetchN_51294D(int entryIndex, char *name, int *outType, int *outCount, size_t nameLen)
{
    return symtable_VarFind_512970(entryIndex, name, outType, outCount, nameLen, 1);
}

void *__cdecl symtable_VarAlloc_5125C1(int entryIndex, char *name, int type, int count)
{
    size_t nameLen = strlen(name);
    return symtable_VarAllocN_5125EB(entryIndex, name, type, count, nameLen);
}

void *__cdecl symtable_VarAllocN_5125EB(int entryIndex, char *name, int type, int count, size_t nameLen)
{
    size_t                 copyLen;
    char                   nameBufNoMemory[44];
    char                   nameBufIllegalType[44];
    char                   nameBufExists[44];
    struct symtable_var   *varNode;
    struct symtable_entry *scope;
    char                  *existing;
    int                    dataSize;

    scope = &symtable_Entries_6B4950[entryIndex];
    existing = (char *)symtable_VarFind_512970(entryIndex, name, 0, 0, nameLen, 0);
    if (existing) {
        copyLen = ((int)nameLen <= 40) ? nameLen : 40;
        strncpy(nameBufExists, name, copyLen);
        nameBufExists[copyLen] = 0;
        varNode = (struct symtable_var *)(existing - 60);
        if (varNode->type == type && varNode->count == count) {
            return existing;
        } else {
            symtable_Share_6B4940->Printf_50C66C(VARIABLE_ALLOC_S_ALREADY_EXISTS_6338D0, nameBufExists);
            return NULL;
        }
    } else if ((unsigned int)type < 0x10) {
        dataSize = (int)symtable_TypeSizes_633650[type] * count;
        varNode = (struct symtable_var *)
            symtable_MemoryService_6B4934->Alloc_55032D(dataSize + 64, SYMBOL_C_633924, 611);
        if (varNode != 0) {
            memset(varNode, 0, dataSize + 60);
            list_Insert_550ABD(&varNode->node, (struct list_node *)&scope->varList, 0);
            copyLen = ((int)nameLen <= 40) ? nameLen : 40;
            strncpy(varNode->name, name, copyLen);
            /* for nameLen >= 40 this writes the low byte of type; type is stored next */
            ((char *)varNode)[8 + copyLen] = 0;
            varNode->type     = type;
            varNode->dataSize = dataSize;
            varNode->count    = count;
            /* guard word 0x61746164 = 'data' after the data area */
            *(unsigned int *)((char *)varNode + 60 + (unsigned int)dataSize) = SYMTABLE_VAR_GUARD;
            return (char *)varNode + 60;
        } else {
            copyLen = ((int)nameLen <= 40) ? nameLen : 40;
            strncpy(nameBufNoMemory, name, copyLen);
            nameBufNoMemory[copyLen] = 0;
            symtable_Share_6B4940->Printf_50C66C(
                VARIABLE_ALLOC_CANNOT_ALLOCATE_MEMORY_FOR_S_633948, nameBufNoMemory);
            return NULL;
        }
    } else {
        copyLen = ((int)nameLen <= 40) ? nameLen : 40;
        strncpy(nameBufIllegalType, name, copyLen);
        nameBufIllegalType[copyLen] = 0;
        symtable_Share_6B4940->Printf_50C66C(
            VARIABLE_ALLOC_ILLEGAL_TYPE_D_FOR_S_6338F8, type, nameBufIllegalType);
        return NULL;
    }
}

int __cdecl symtable_VarGetVal_512A8A(void *varData, int index)
{
    char *data = (char *)varData;
    char *varNode;
    int element = 0;

    varNode = data - 60;
    if (index < 0 || index >= *(int *)(varNode + 52)) {
        symtable_Share_6B4940->Printf_50C66C(
            VARIABLE_GETVAL_VARIABLE_BOUNDS_D_EXCEEDED_FOR_S_6339D4, index, varNode + 8);
        return 0;
    }

    switch (*(int *)(varNode + 48)) {
        case 0:  element = *(char *)(index + data);                     break;
        case 1:  element = *(unsigned char *)(index + data);            break;
        case 2:  element = *(short *)(data + 2 * index);                break;
        case 3:  element = *(unsigned short *)(data + 2 * index);       break;
        case 4:  element = *(int *)(data + 4 * index);                  break;
        case 5:  element = *(int *)(data + 4 * index);                  break;
        case 6:  element = *(int *)(data + 4 * index);                  break;
        case 7:  element = *(int *)(data + 4 * index);                  break;
        case 8:  element = *(int *)(data + 4 * index);                  break;
        case 9:  case 0xA:  case 0xB:  case 0xC:  case 0xD:
                 element = *(int *)(data + 4 * index);                  break;
        default: return element;
    }
    return element;
}

int __cdecl symtable_VarSetVal_512BBF(void *varData, int index, int value)
{
    char *data = (char *)varData;
    char *varNode = data - 60;

    if (index < 0 || index >= *(int *)(varNode + 52)) {
        /* prints the element count where the message says bounds %d, not the index */
        symtable_Share_6B4940->Printf_50C66C(
            VARIABLE_SETVAL_VARIABLE_BOUNDS_D_EXCEEDED_FOR_S_633A0C,
            *(int *)(varNode + 52), varNode + 8);
        return -1;
    }
    switch (*(int *)(varNode + 48)) {
        case 0:  *(char *)(index + data) = (char)value;            break;
        case 1:  *(unsigned char *)(index + data) = (unsigned char)value;  break;
        case 2:  *(short *)(data + 2 * index) = (short)value;       break;
        case 3:  *(unsigned short *)(data + 2 * index) = (unsigned short)value;  break;
        case 4:  *(int *)(data + 4 * index) = value;               break;
        case 5:  *(int *)(data + 4 * index) = value;               break;
        case 6:  *(int *)(data + 4 * index) = value;               break;
        case 7:  *(int *)(data + 4 * index) = value;               break;
        case 8:  *(int *)(data + 4 * index) = value;               break;
        case 9:  case 0xA:  case 0xB:  case 0xC:  case 0xD:
                 *(int *)(data + 4 * index) = value;               break;
        default: return 0;
    }
    return 0;
}

int __cdecl symtable_VarRename_512CF2(int entryIndex, char *newName, void *varData)
{
    int    termIdx;
    int    copyLen;
    int    newLen;
    char  *varNode;

    newLen = (int)strlen(newName);
    if (symtable_VarFetch_512923(entryIndex, newName, 0, 0)) {
        symtable_Share_6B4940->Printf_50C66C(
            VARIABLE_RENAME__S_ALREADY_EXISTS_633A44, newName);
        return -1;
    } else {
        varNode = (char *)varData - 60;
        copyLen = (newLen <= 40) ? newLen : 40;
        strncpy(varNode + 8, newName, copyLen);
        termIdx = (newLen <= 40) ? newLen : 40;
        /* for newLen >= 40 this clears the low byte of type */
        varNode[termIdx + 8] = 0;
        return 0;
    }
}

void __cdecl symtable_VarFree_5128C2(void *varData)
{
    struct symtable_var *varNode;

    /* varData = node + 60 -- back up by 60 bytes. */
    varNode = (struct symtable_var *)((char *)varData - 60);
    if (varData) {
        if (varNode->type == 14) {
            script_FreeString_510839((int *)varData);
        }
        list_Unlink_550B29(&varNode->node);
        symtable_MemoryService_6B4934->Free_550477(varNode, SYMBOL_C_63397C, 662);
    }
}

int __cdecl symtable_VarResize_512D93(int entryIndex, int newCount, char **varDataPtr)
{
    unsigned int         copySize;
    struct symtable_var *oldNode;
    char                *newData;
    char                 savedName[40];

    oldNode = (struct symtable_var *)(*varDataPtr - 60);
    /* temporary name; renamed to the old name after the old node is freed */
    newData = (char *)symtable_VarAlloc_5125C1(
        entryIndex,
        TMP_RESIZE_633A6C,
        oldNode->type,
        newCount);
    if (!newData) {
        return -101;
    }
    /* copy the smaller data size; newData[-1] (dword) is the dataSize field
     * of the new node (node + 56) */
    if (oldNode->dataSize >= *(int *)(newData - 4)) {
        copySize = (unsigned int)*(int *)(newData - 4);
    } else {
        copySize = (unsigned int)oldNode->dataSize;
    }
    memcpy(newData, *varDataPtr, copySize);
    strcpy(savedName, oldNode->name);
    symtable_VarFree_5128C2(*varDataPtr);
    symtable_VarRename_512CF2(entryIndex, savedName, newData);
    *varDataPtr = newData;
    return 0;
}

int __cdecl symtable_DumpEntry_512E58(const char *label, int entryIndex)
{
    int                    result;
    int                    node;
    int                    headerPending;
    struct symtable_entry *entry;

    result = 24 * entryIndex;
    entry = &symtable_Entries_6B4950[entryIndex];
    headerPending = 1;
    if (symtable_VirthercService_6B4944 && entry->inUse) {
        result = (int)&symtable_Entries_6B4950[entryIndex];
        for (node = (int)entry->varList.first;
             (struct list_node **)node != &entry->varList.last;
             node = result)
        {
            if (headerPending) {
                /* header is printed once, for the first node only; variables are not printed */
                headerPending = 0;
                symtable_VirthercService_6B4944->PrintNoWrap_5B8B28(
                    S__D_D_MAX_D_633A78,
                    label,
                    entryIndex,
                    symtable_Count_6B494C,
                    symtable_Capacity_63364C);
                symtable_VirthercService_6B4944->PrintNoWrap_5B8B28(asc_633A8C);
            }
            result = *(int *)(node + 4);
        }
    }
    return result;
}
