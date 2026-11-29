#pragma once

/**
 * @file service.h
 * @brief 15-slot @c SYMTABLE=insane_clami service vtable + module
 *        lifecycle + the per-startup state pointers used by
 *        @c symtable.lib.
 *
 * Every slot of @ref symtable_SymtableVtable_633610 has a real body.
 * Variable pointers handed out by the service are pointers to the data
 * area of a variable (60 bytes behind its node), passed as @c void *
 * where the binary does so.
 *
 * Namespace prefix: symtable_
 * Original source file: SYMBOL.C
 */

#include <stddef.h>

#include "lecshare/types.h"
#include "symtable/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 15-slot SYMTABLE service vtable.
 *
 * Slot order matches the binary's @c symtable_SymtableVtable_633610
 * initialiser exactly.
 *
 * Original: insane_symtable_vtable (typelib index 250)
 */
struct insane_symtable_vtable {
    int   (__cdecl *Reset_511AB8)(void);
    int   (__cdecl *AllocEntry_512494)(int parentIndex);
    int   (__cdecl *FreeEntry_51253F)(int entryIndex);
    int   (__cdecl *Save_511AD0)(void *file);
    int   (__cdecl *Load_512120)(void *file);
    void *(__cdecl *VarAlloc_5125C1)(int entryIndex, char *name, int type, int count);
    void *(__cdecl *VarAllocN_5125EB)(int entryIndex, char *name, int type, int count, size_t nameLen);
    void  (__cdecl *VarFree_5128C2)(void *varData);
    void *(__cdecl *VarFetch_512923)(int entryIndex, char *name, int *outType, int *outCount);
    void *(__cdecl *VarFetchN_51294D)(int entryIndex, char *name, int *outType, int *outCount, size_t nameLen);
    int   (__cdecl *VarGetVal_512A8A)(void *varData, int index);
    int   (__cdecl *VarSetVal_512BBF)(void *varData, int index, int value);
    int   (__cdecl *VarRename_512CF2)(int entryIndex, char *newName, void *varData);
    int   (__cdecl *VarResize_512D93)(int entryIndex, int newCount, char **varDataPtr);
    int   (__cdecl *DumpEntry_512E58)(const char *label, int entryIndex);
};
_Static_assert(sizeof(struct insane_symtable_vtable) == 60, "insane_symtable_vtable must be 60 bytes");

/* ------------------------------------------------------------------ */
/*  Global vtables                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under
 *        @c LECMODULE=insane_clami_symtable.
 *
 * Original: symtable_ModuleVtable (SYMBOL.C @ 0x633600)
 */
extern struct lec_module_vtable symtable_ModuleVtable_633600;

/**
 * @brief Service vtable registered under @c SYMTABLE=insane_clami.
 *
 * Original: symtable_SymtableVtable (SYMBOL.C @ 0x633610)
 */
extern struct insane_symtable_vtable symtable_SymtableVtable_633610;

/**
 * @brief Per-element type size table (16 entries, indexed by var type).
 *
 * Type 0..1 = byte (1B), 2..3 = short (2B), 4..13 = dword/pointer (4B),
 * 14 (<proc>) and 15 (<data>) = byte-sized (1B) elements. Consumed by
 * @c VarAllocN, @c VarGetVal, @c VarSetVal and Save.
 *
 * Original: symtable_TypeSizes (SYMBOL.C @ 0x633650)
 */
extern unsigned char symtable_TypeSizes_633650[16];

/**
 * @brief Per-type display-name table (parallel to @c symtable_TypeSizes_633650).
 *
 * Original: symtable_TypeNames (SYMBOL.C @ 0x633660)
 */
extern char *symtable_TypeNames_633660[16];

/**
 * @brief Maximum number of entries (defaults to 100; overwritten by
 *        AllocTable to whatever capacity it was called with).
 *
 * Original: symtable_Capacity (SYMBOL.C @ 0x63364C)
 */
extern int symtable_Capacity_63364C;

/* ------------------------------------------------------------------ */
/*  Public lifecycle entry points                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Initializes INSANE CLAMI symtable module.
 * @param share LecShare vtable.
 * @param param Module parameter.
 * @return Always 0.
 * @details Registers LECMODULE (lifecycle) and SYMTABLE (symbol table) services. Sets default symbol
 *          table capacity to 256.
 */
int  __cdecl symtable_InitClamiSymtableModule_511800(struct lec_share *share, void *param);

/**
 * @brief Module Shutdown -- unregisters services.
 */
int  __cdecl symtable_Shutdown_5118A8(void);

/**
 * @brief Module Startup -- acquires services, allocates table.
 */
int  __cdecl symtable_Startup_5118CE(void);

/**
 * @brief Module Cleanup -- releases services, frees table.
 */
void __cdecl symtable_Cleanup_511974(void);

/* ------------------------------------------------------------------ */
/*  Service vtable bodies (real, exposed for tests).                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocates the symbol table with the given capacity.
 * @param capacity Maximum number of symbol entries.
 * @return 0 on success, -1 on allocation failure.
 * @details Stores the capacity in symtable_Capacity_63364C BEFORE allocating, so a failed allocation
 *          leaves the new capacity set. Allocates 24 bytes per entry, clears the in-use word of every
 *          entry, resets the live count and reserves entry 0 with a direct call to AllocEntry(0).
 *
 * Original: SYMBOL.C
 */
int  __cdecl symtable_AllocTable_5119BE(int capacity);
/**
 * @brief Resets the symbol table -- frees and reallocates with the same capacity.
 * @return 0 on success, -1 on allocation failure.
 */
int  __cdecl symtable_Reset_511AB8(void);
/**
 * @brief Writes the symbol table to a file as a SYMS chunk.
 * @param file File handle of the FILE service.
 * @return 0 on success, -108 if the SYMS header could not be written.
 */
int  __cdecl symtable_Save_511AD0(void *file);
/**
 * @brief Allocates a new symbol table entry.
 * @param parentIndex Index of the parent entry (stored in the entry id field; VarFind continues a
 *       failed lookup there). 0 for the root.
 * @return Entry index, or 0 if the table is full.
 * @details Takes the first free slot (inUse == 0), marks it used, counts it, initialises its variable
 *          list and stores the parent link. When the table is full it prints a message and returns 0,
 *          which is also the index of the root entry, so the caller cannot tell the failure from a
 *          valid result.
 */
int  __cdecl symtable_AllocEntry_512494(int parentIndex);
/**
 * @brief VarAllocN for a NUL-terminated name.
 * @param entryIndex Entry that receives the variable.
 * @param name NUL-terminated variable name.
 * @param type Variable type index (0..15).
 * @param count Element count.
 * @return Pointer to the variable data area (node + 60), or NULL.
 */
void *__cdecl symtable_VarAlloc_5125C1(int entryIndex, char *name, int type, int count);
/**
 * @brief Adds a typed, named variable to an entry. Source: SYMBOL.C
 * @param entryIndex Entry that receives the variable.
 * @param name Variable name (not necessarily NUL-terminated).
 * @param type Variable type index (0..15).
 * @param count Element count.
 * @param nameLen Length of name.
 * @return Pointer to the variable data area (node + 60), or NULL on failure.
 * @details Looks the name up in this entry only (no parent search). If it exists with the same type and
 *          count the existing data pointer is returned; with another type or count a message is printed
 *          and NULL is returned. Types above 15 are refused with a message. Otherwise one block is
 *          allocated: 60 bytes of header, TypeSizes[type] * count bytes of data and a 4-byte guard word
 *          (0x61746164, ASCII data). Header and data are zeroed, the node is linked at the front of the
 *          entry's list and its name (at most 40 characters), type, count and data size are stored.
 *
 * Original: SYMBOL.C
 */
void *__cdecl symtable_VarAllocN_5125EB(int entryIndex, char *name, int type, int count, size_t nameLen);
/**
 * @brief VarFetchN for a NUL-terminated name.
 * @param entryIndex Entry to start in.
 * @param name NUL-terminated variable name.
 * @param outType Receives the variable type (nullable).
 * @param outCount Receives the element count (nullable).
 * @return Pointer to the variable data area (node + 60), or NULL.
 */
void *__cdecl symtable_VarFetch_512923(int entryIndex, char *name, int *outType, int *outCount);
/**
 * @brief Looks a variable up by name, searching the parent entries too. Source: SYMBOL.C
 * @param entryIndex Entry to start in.
 * @param name Variable name.
 * @param outType Receives the variable type (nullable).
 * @param outCount Receives the element count (nullable).
 * @param nameLen Length of name.
 * @return Pointer to the variable data area (node + 60), or NULL.
 * @details Calls VarFind with searchParent = 1.
 *
 * Original: SYMBOL.C
 */
void *__cdecl symtable_VarFetchN_51294D(int entryIndex, char *name, int *outType, int *outCount, size_t nameLen);
/**
 * @brief Looks a variable up in one symbol table entry, optionally walking up the parent chain.
 * @param entryIndex Entry to search.
 * @param name Variable name (not necessarily NUL-terminated).
 * @param outType Receives the variable type (nullable).
 * @param outCount Receives the element count (nullable).
 * @param nameLen Length of name.
 * @param searchParent Non-zero to continue in the parent entry on a miss.
 * @return Pointer to the variable data area (node + 60), or NULL.
 */
void *__cdecl symtable_VarFind_512970(int entryIndex, char *name, int *outType, int *outCount, size_t nameLen, int searchParent);
/**
 * @brief Reads one element of a variable.
 * @param varData Pointer to the variable data (node + 60).
 * @param index Element index.
 * @return The element value, or 0 if the index is out of range.
 */
int  __cdecl symtable_VarGetVal_512A8A(void *varData, int index);
/**
 * @brief Writes one element of a variable.
 * @param varData Pointer to the variable data (node + 60).
 * @param index Element index.
 * @param value Value to store.
 * @return 0 on success (or for an unhandled type), -1 if the index is out of range.
 * @details Element width follows the variable type as in VarGetVal; the value is truncated to it. An
 *          index below 0 or at or above the element count prints 'variable_setval() - Variable bounds
 *          %d exceeded for %s' and returns -1; the number printed for %d is the element COUNT, not the
 *          index. Types 14 and 15 are not handled: nothing is written and 0 is returned.
 */
int  __cdecl symtable_VarSetVal_512BBF(void *varData, int index, int value);
/**
 * @brief Renames a variable.
 * @param entryIndex Entry used for the uniqueness check.
 * @param newName New NUL-terminated name.
 * @param varData Pointer to the variable data (node + 60).
 * @return 0 on success, -1 if the name already exists.
 * @details The new name must not exist yet: the check is a VarFetch, so it also fails when the name
 *          exists in a parent entry, and a successful lookup moves that node to the front of its list.
 *          On a clash a message is printed and -1 is returned. Otherwise the name (at most 40
 *          characters) is written into the node; for a name of 40 or more characters the terminator
 *          lands on the low byte of the type field, which is not rewritten here.
 */
int  __cdecl symtable_VarRename_512CF2(int entryIndex, char *newName, void *varData);
/**
 * @brief Writes the header line of an entry to the VIRTHERC debug console.
 * @param label Context label shown in the header.
 * @param entryIndex Entry index to dump.
 * @return Not meaningful (callers ignore it).
 */
int  __cdecl symtable_DumpEntry_512E58(const char *label, int entryIndex);

/* ------------------------------------------------------------------ */
/*  Table teardown, entry and variable release / resize, Load          */
/* ------------------------------------------------------------------ */

/**
 * @brief Frees the entire symbol table.
 *
 * Original: SYMBOL.C
 */
void __cdecl symtable_FreeTable_511A56(void);
/**
 * @brief Frees a symbol table entry and all its variables.
 * @param entryIndex Entry index in the symbol table.
 * @return Not meaningful (callers ignore it).
 * @details While the variable list is not empty, passes the data pointer of the first node (node + 60)
 *          to VarFree, which unlinks and frees it. Then marks the entry free and lowers the live count.
 *          Does nothing for a free entry.
 */
int  __cdecl symtable_FreeEntry_51253F(int entryIndex);
/**
 * @brief Frees a variable. Source: SYMBOL.C
 * @param varData Pointer to the variable data (node + 60); NULL is ignored.
 * @details Takes the data pointer (node + 60). A variable of type 14 (<proc>) first releases the
 *          code-entry handle kept in the first dword of its data. The node is then unlinked and freed
 *          with the Symbol.c file string (0x63397C) and line 662. No caller reads a result.
 *
 * Original: SYMBOL.C
 */
void __cdecl symtable_VarFree_5128C2(void *varData);
/**
 * @brief Changes the element count of a variable, keeping its data.
 * @param entryIndex Entry that owns the variable.
 * @param newCount New element count.
 * @param varDataPtr In/out: pointer to the variable data (node + 60).
 * @return 0 on success, -101 if the allocation fails.
 * @details Allocates a temporary variable named $TMP_RESIZE with the same type and the new count,
 *          copies min(old data size, new data size) bytes into it, saves the old name, frees the old
 *          variable, renames the new one to the saved name and stores the new data pointer in
 *          *varDataPtr.
 */
int  __cdecl symtable_VarResize_512D93(int entryIndex, int newCount, char **varDataPtr);
/**
 * @brief Replaces the symbol table with the contents of a SYMS chunk. Source: SYMBOL.C
 * @param file File handle of the FILE service.
 * @return 0 on success, -107 if the header could not be read, -102 for a bad magic or version, -1 if a
 *         node could not be allocated.
 *
 * Original: SYMBOL.C
 */
int  __cdecl symtable_Load_512120(void *file);

/**
 * @brief Set symbol-table options from (tag, value) pairs ended by a tag of 0.
 * @param tag First option tag, followed by its value and further pairs.
 * @return 0 on success, -1 on an unknown tag (pairs before it have already been applied). No caller
 *         exists in the binary.
 * @details Tag 1 = default capacity (symtable_DefaultCapacity_6B493C), which the next Startup passes to
 *          AllocTable.
 */
int  __cdecl symtable_Configure_51184B(int tag, ...);

#ifdef __cplusplus
}
#endif
