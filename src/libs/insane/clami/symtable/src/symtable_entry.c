/**
 * @file symtable_entry.c
 * @brief Per-entry slot allocator + FreeEntry + the Save / Load file format.
 *
 * Original source file: SYMBOL.C
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "list/list.h"
#include "symtable/types.h"
#include "symtable/service.h"

#include "internal/symtable_internal.h"

/* Local string literals. */
static char SYMSXXXXSYHD_633864[] = "SYMSxxxxSYHD";
static char SLSTXXXXSLHD_633874[] = "SLSTxxxxSLHD";
static char SVAR_633884[]         = "SVAR";
static char SYMBOL_C_63388C[]     = "F:\\btm\\insane\\source\\clami\\Symbol.c";
static char CANNOT_ALLOCATE_SYMBOL_TABLE_6338B0[] = "Cannot allocate symbol table.";

int __cdecl symtable_AllocEntry_512494(int parentIndex)
{
    int entryIndex;

    for (entryIndex = 0;
         entryIndex < symtable_Capacity_63364C && symtable_Entries_6B4950[entryIndex].inUse;
         ++entryIndex) {
        ;
    }
    if (entryIndex < symtable_Capacity_63364C) {
        symtable_Entries_6B4950[entryIndex].inUse = 1;
        ++symtable_Count_6B494C;
        list_Init_550A90(&symtable_Entries_6B4950[entryIndex].varList);
        symtable_Entries_6B4950[entryIndex].id = parentIndex;
        return entryIndex;
    } else {
        symtable_Share_6B4940->Printf_50C66C(CANNOT_ALLOCATE_SYMBOL_TABLE_6338B0);
        return 0;
    }
}

int __cdecl symtable_Save_511AD0(void *file)
{
    int                   slstEnd;
    int                   symsEnd;
    int                   scanIndex;
    int                   entryIndex;
    int                   varCount;
    struct list_node     *listNode;
    struct symtable_var  *varNode;
    int                   symsStart;
    int                   usedEntryCount;
    int                   slstStart;

    symsStart = symtable_FileService_6B4938->Tell_51D3C5(file);
    if (!symtable_FileService_6B4938->Write_51D3A9(file, SYMSXXXXSYHD_633864, 12)) {
        return -108;
    }
    symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
    symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
    symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
    symtable_FileService_6B4938->PutChar_51D5AD(file, 8u);
    usedEntryCount = 0;
    for (scanIndex = 0; scanIndex < symtable_Capacity_63364C; ++scanIndex) {
        if (symtable_Entries_6B4950[scanIndex].inUse) {
            ++usedEntryCount;
        }
    }
    symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
    symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
    symtable_FileService_6B4938->PutChar_51D5AD(file, 16u);
    symtable_FileService_6B4938->PutChar_51D5AD(file, 1u);
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(usedEntryCount >> 24));
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(usedEntryCount >> 16));
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(usedEntryCount >> 8));
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)usedEntryCount);

    for (entryIndex = 0; entryIndex < symtable_Capacity_63364C; ++entryIndex) {
        if (!symtable_Entries_6B4950[entryIndex].inUse) {
            continue;
        }
        varCount = 0;
        listNode = symtable_Entries_6B4950[entryIndex].varList.first;
        while (listNode != (struct list_node *)&symtable_Entries_6B4950[entryIndex].varList.last) {
            listNode = listNode->next;
            ++varCount;
        }
        slstStart = symtable_FileService_6B4938->Tell_51D3C5(file);
        symtable_FileService_6B4938->Write_51D3A9(file, SLSTXXXXSLHD_633874, 12);
        symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
        symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
        symtable_FileService_6B4938->PutChar_51D5AD(file, 0);
        symtable_FileService_6B4938->PutChar_51D5AD(file, 32u);
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(entryIndex >> 24));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(entryIndex >> 16));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(entryIndex >> 8));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)entryIndex);
        /* raw entry, list pointers included; Load re-initialises the list */
        symtable_FileService_6B4938->Write_51D3A9(file, &symtable_Entries_6B4950[entryIndex], 24);
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(varCount >> 24));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(varCount >> 16));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(varCount >> 8));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)varCount);

        if (varCount) {
            for (varNode = (struct symtable_var *)symtable_Entries_6B4950[entryIndex].varList.first;
                 varNode != (struct symtable_var *)&symtable_Entries_6B4950[entryIndex].varList.last;
                 varNode = (struct symtable_var *)varNode->node.next)
            {
                unsigned int nodeSize =
                    (unsigned int)symtable_TypeSizes_633650[varNode->type] * varNode->count + 60;

                symtable_FileService_6B4938->Write_51D3A9(file, SVAR_633884, 4);
                symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(nodeSize >> 24));
                symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(nodeSize >> 16));
                symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(nodeSize >> 8));
                symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)nodeSize);
                /* raw node: 60-byte header plus data, no guard word */
                symtable_FileService_6B4938->Write_51D3A9(file, varNode, nodeSize);
            }
        }
        slstEnd = symtable_FileService_6B4938->Tell_51D3C5(file);
        /* back-patch the SLST chunk size */
        symtable_FileService_6B4938->Seek_51D3DA(file, slstStart + 4, 0);
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)((unsigned int)(slstEnd - slstStart - 8) >> 24));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)((unsigned int)(slstEnd - slstStart - 8) >> 16));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)((unsigned int)(slstEnd - slstStart - 8) >> 8));
        symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(slstEnd - slstStart - 8));
        symtable_FileService_6B4938->Seek_51D3DA(file, slstEnd, 0);
    }
    symsEnd = symtable_FileService_6B4938->Tell_51D3C5(file);
    /* back-patch the SYMS chunk size */
    symtable_FileService_6B4938->Seek_51D3DA(file, symsStart + 4, 0);
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)((unsigned int)(symsEnd - symsStart - 8) >> 24));
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)((unsigned int)(symsEnd - symsStart - 8) >> 16));
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)((unsigned int)(symsEnd - symsStart - 8) >> 8));
    symtable_FileService_6B4938->PutChar_51D5AD(file, (unsigned char)(symsEnd - symsStart - 8));
    symtable_FileService_6B4938->Seek_51D3DA(file, symsEnd, 0);
    return 0;
}

int __cdecl symtable_FreeEntry_51253F(int entryIndex)
{
    int result = entryIndex;
    if (symtable_Entries_6B4950[entryIndex].inUse) {
        while (symtable_Entries_6B4950[entryIndex].varList.first
               != (struct list_node *)&symtable_Entries_6B4950[entryIndex].varList.last)
        {
            /* argument is the node data area (node + 60), not the node */
            symtable_VarFree_5128C2(
                (char *)symtable_Entries_6B4950[entryIndex].varList.first + 60);
        }
        result = 24 * entryIndex;
        symtable_Entries_6B4950[entryIndex].inUse = 0;
        --symtable_Count_6B494C;
    }
    return result;
}

int __cdecl symtable_Load_512120(void *file)
{
    /* v2..v16: the original assembles each big-endian word in ESI. */
    int                  v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16;
    int                  nodeSize;
    unsigned int         chunkHeader[4];
    int                  allocResult = 0;
    int                  entryNumber;
    int                  varNumber;
    int                  entryIndex;
    int                  varCount;
    int                  version;
    struct symtable_var *varNode;
    int                  entryCount;

    for (entryIndex = 0; entryIndex < symtable_Capacity_63364C; ++entryIndex) {
        symtable_FreeEntry_51253F(entryIndex);
    }
    if (!symtable_FileService_6B4938->Read_51D38D(file, chunkHeader, 16)) {
        return -107;
    }
    v2 = symtable_FileService_6B4938->GetChar_51D56D(file) << 24;
    v3 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 16) | v2;
    v4 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 8) | v3;
    version = symtable_FileService_6B4938->GetChar_51D56D(file) | v4;
    v5 = symtable_FileService_6B4938->GetChar_51D56D(file) << 24;
    v6 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 16) | v5;
    v7 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 8) | v6;
    entryCount = symtable_FileService_6B4938->GetChar_51D56D(file) | v7;
    /* only the first four header bytes are compared; size and SYHD are ignored.
     * Byte-swapped, the tag 'SYMS' reads 0x53594D53 = 1398361427. */
    if (_byteswap_ulong(chunkHeader[0]) != 1398361427u || version != 4097) {
        return -102;
    }
    /* reset after validation; counts variables below, not entries */
    symtable_Count_6B494C = 0;
    for (entryNumber = 0; entryNumber < entryCount; ++entryNumber) {
        symtable_FileService_6B4938->Read_51D38D(file, chunkHeader, 16);
        v8 = symtable_FileService_6B4938->GetChar_51D56D(file) << 24;
        v9 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 16) | v8;
        v10 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 8) | v9;
        entryIndex = symtable_FileService_6B4938->GetChar_51D56D(file) | v10;
        /* entryIndex is not checked against the capacity; the read result is not checked */
        symtable_FileService_6B4938->Read_51D38D(file, &symtable_Entries_6B4950[entryIndex], 24);
        v11 = symtable_FileService_6B4938->GetChar_51D56D(file) << 24;
        v12 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 16) | v11;
        v13 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 8) | v12;
        varCount = symtable_FileService_6B4938->GetChar_51D56D(file) | v13;
        list_Init_550A90(&symtable_Entries_6B4950[entryIndex].varList);
        for (varNumber = 0; varNumber < varCount; ++varNumber) {
            symtable_FileService_6B4938->Read_51D38D(file, chunkHeader, 4);
            v14 = symtable_FileService_6B4938->GetChar_51D56D(file) << 24;
            v15 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 16) | v14;
            v16 = (symtable_FileService_6B4938->GetChar_51D56D(file) << 8) | v15;
            nodeSize = symtable_FileService_6B4938->GetChar_51D56D(file) | v16;
            /* allocates the stored size only: no room for the guard word VarFind reads after the data */
            varNode = (struct symtable_var *)
                symtable_MemoryService_6B4934->Alloc_55032D(nodeSize, SYMBOL_C_63388C, 489);
            allocResult = (varNode != 0) - 1;
            if (varNode == 0) {
                return allocResult;
            }
            /* incremented per variable */
            ++symtable_Count_6B494C;
            symtable_FileService_6B4938->Read_51D38D(file, varNode, nodeSize);
            /* before the tail sentinel: appended, so file order is kept */
            list_Insert_550ABD(
                &varNode->node,
                (struct list_node *)&symtable_Entries_6B4950[entryIndex].varList.last,
                1);
        }
    }
    (void)allocResult;
    return 0;
}
