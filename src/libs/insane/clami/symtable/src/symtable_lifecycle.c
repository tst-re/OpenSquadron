/**
 * @file symtable_lifecycle.c
 * @brief Module Init / Shutdown / Startup / Cleanup + AllocTable for
 *        SYMTABLE=insane_clami.
 *
 * Original source file: SYMBOL.C
 */

#include <stdarg.h>
#include <stddef.h>

#include "lecshare/types.h"
#include "lecshare/log.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "symtable/types.h"
#include "symtable/service.h"

#include "internal/symtable_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name strings (binary-faithful: each callsite uses its own  */
/*  literal copy in the original, keeping bytewise identity).          */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_CLAMI_SYMTABLE_63371C[] = "LECMODULE=insane_clami_symtable";
static char LECMODULE_INSANE_CLAMI_SYMTABLE_63376C[] = "LECMODULE=insane_clami_symtable";
char        SYMTABLE_INSANE_CLAMI_63373C[]            = "SYMTABLE=insane_clami";
char        SYMTABLE_INSANE_CLAMI_633754[]            = "SYMTABLE=insane_clami";
static char MEMORY_WORKSPACE_63378C[]                 = "MEMORY.workspace";
static char FILE_IO_6337A0[]                          = "FILE.io";
static char VIRTHERC_DEBUG_6337A8[]                   = "VIRTHERC.debug";
static char SYMTABLE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6337B8[] =
    "SymTable Module: Cannot allocate memory services.";
static char SYMTABLE_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6337EC[] =
    "SymTable Module: Cannot allocate file services.";
static char SYMBOL_C_63381C[] = "F:\\btm\\insane\\source\\clami\\Symbol.c";

/* ------------------------------------------------------------------ */
/*  Globals (definitions for the symtable_internal.h externs).         */
/* ------------------------------------------------------------------ */

struct lec_share              *symtable_Share_6B4940;
void                          *symtable_Config_6B4948;
struct memory_buffers_vtable  *symtable_MemoryService_6B4934;
struct stdfile_file_vtable    *symtable_FileService_6B4938;
struct virtherc_vtable        *symtable_VirthercService_6B4944;
int                            symtable_DefaultCapacity_6B493C;
int                            symtable_Count_6B494C;
struct symtable_entry         *symtable_Entries_6B4950;

int                            symtable_Capacity_63364C = 100;

/* The 16-entry per-type element-size table.
 * Type 0..1 = byte (1B), 2..3 = short (2B), 4..13 = dword (4B),
 * 14..15 = string (1B handle byte). */
unsigned char symtable_TypeSizes_633650[16] = {
    1u, 1u, 2u, 2u, 4u, 4u, 4u, 4u,
    4u, 4u, 4u, 4u, 4u, 4u, 1u, 1u
};

/* The 16-entry per-type display-name table, parallel to TypeSizes. Type ids
 * 0..15 map to the SWE symbol-table primitive type names. */
char *symtable_TypeNames_633660[16] = {
    "char", "uchar", "short", "ushort", "long", "ulong", "int", "uint",
    "define", "string", "pchar", "pshort", "plong", "pint", "<proc>", "<data>"
};

/* ------------------------------------------------------------------ */
/*  Module + service vtables.                                          */
/* ------------------------------------------------------------------ */

struct lec_module_vtable symtable_ModuleVtable_633600 = {
    &symtable_InitClamiSymtableModule_511800,
    &symtable_Shutdown_5118A8,
    &symtable_Startup_5118CE,
    &symtable_Cleanup_511974
};

struct insane_symtable_vtable symtable_SymtableVtable_633610 = {
    &symtable_Reset_511AB8,
    &symtable_AllocEntry_512494,
    &symtable_FreeEntry_51253F,
    &symtable_Save_511AD0,
    &symtable_Load_512120,
    &symtable_VarAlloc_5125C1,
    &symtable_VarAllocN_5125EB,
    &symtable_VarFree_5128C2,
    &symtable_VarFetch_512923,
    &symtable_VarFetchN_51294D,
    &symtable_VarGetVal_512A8A,
    &symtable_VarSetVal_512BBF,
    &symtable_VarRename_512CF2,
    &symtable_VarResize_512D93,
    &symtable_DumpEntry_512E58
};

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */

int __cdecl symtable_InitClamiSymtableModule_511800(struct lec_share *share, void *param)
{
    symtable_Share_6B4940 = share;
    symtable_Config_6B4948 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_CLAMI_SYMTABLE_63371C,
                                  (void *)&symtable_ModuleVtable_633600);
    symtable_Share_6B4940->RegisterService_50BB16(SYMTABLE_INSANE_CLAMI_63373C,
                                                  (void *)&symtable_SymtableVtable_633610);
    symtable_DefaultCapacity_6B493C = 256;
    return 0;
}

int __cdecl symtable_Configure_51184B(int tag, ...)
{
    va_list ap;

    va_start(ap, tag);
    while (tag) {
        if (tag != 1) {
            va_end(ap);
            return -1;
        }
        symtable_DefaultCapacity_6B493C = va_arg(ap, int);
        tag = va_arg(ap, int);
    }
    va_end(ap);
    return 0;
}

int __cdecl symtable_Shutdown_5118A8(void)
{
    symtable_Share_6B4940->UnregisterService_50BBDE(SYMTABLE_INSANE_CLAMI_633754);
    return symtable_Share_6B4940->UnregisterService_50BBDE(LECMODULE_INSANE_CLAMI_SYMTABLE_63376C);
}

int __cdecl symtable_Startup_5118CE(void)
{
    symtable_MemoryService_6B4934 = (struct memory_buffers_vtable *)
        symtable_Share_6B4940->GetService_50BC78(MEMORY_WORKSPACE_63378C, symtable_Config_6B4948);
    symtable_FileService_6B4938 = (struct stdfile_file_vtable *)
        symtable_Share_6B4940->GetService_50BC78(FILE_IO_6337A0, symtable_Config_6B4948);
    symtable_VirthercService_6B4944 = (struct virtherc_vtable *)
        symtable_Share_6B4940->GetService_50BC78(VIRTHERC_DEBUG_6337A8, symtable_Config_6B4948);

    if (symtable_MemoryService_6B4934) {
        if (symtable_FileService_6B4938) {
            return symtable_AllocTable_5119BE(symtable_DefaultCapacity_6B493C);
        } else {
            symtable_Share_6B4940->Printf_50C66C(SYMTABLE_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_6337EC);
            return -1;
        }
    } else {
        symtable_Share_6B4940->Printf_50C66C(SYMTABLE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_6337B8);
        return -1;
    }
}

void __cdecl symtable_Cleanup_511974(void)
{
    symtable_Share_6B4940->ReleaseService_50BDBD(symtable_MemoryService_6B4934);
    symtable_Share_6B4940->ReleaseService_50BDBD(symtable_FileService_6B4938);
    if (symtable_VirthercService_6B4944) {
        symtable_Share_6B4940->ReleaseService_50BDBD(symtable_VirthercService_6B4944);
    }
    symtable_FreeTable_511A56();
}

int __cdecl symtable_AllocTable_5119BE(int capacity)
{
    int entryIndex;

    symtable_Capacity_63364C = capacity;
    symtable_Entries_6B4950 = (struct symtable_entry *)
        symtable_MemoryService_6B4934->Alloc_55032D(24 * capacity, SYMBOL_C_63381C, 260);
    if (symtable_Entries_6B4950 == 0) {
        return -1;
    }
    for (entryIndex = 0; entryIndex < symtable_Capacity_63364C; ++entryIndex) {
        symtable_Entries_6B4950[entryIndex].inUse = 0;
    }
    symtable_Count_6B494C = 0;
    symtable_AllocEntry_512494(0);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  FreeTable + Reset                                                  */
/* ------------------------------------------------------------------ */

static char SYMBOL_C_633840[] = "F:\\btm\\insane\\source\\clami\\Symbol.c";

void __cdecl symtable_FreeTable_511A56(void)
{
    int entryIndex;

    for (entryIndex = 0; entryIndex < symtable_Capacity_63364C; ++entryIndex) {
        symtable_FreeEntry_51253F(entryIndex);
    }
    if (symtable_Entries_6B4950) {
        symtable_MemoryService_6B4934->Free_550477(symtable_Entries_6B4950, SYMBOL_C_633840, 288);
    }
    symtable_Entries_6B4950 = 0;
}

int __cdecl symtable_Reset_511AB8(void)
{
    symtable_FreeTable_511A56();
    return symtable_AllocTable_5119BE(symtable_Capacity_63364C);
}
