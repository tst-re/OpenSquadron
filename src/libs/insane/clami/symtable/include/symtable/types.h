#pragma once

/**
 * @file types.h
 * @brief The structures of the symbol table: scopes and the variables in them.
 */

#include <stddef.h>

#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief One scope with its variables. Scope 0 is the global one. */
struct symtable_entry
{
    int inUse;                /**< +0x00: 0 when the slot is free. */
    int id;                   /**< +0x04: the scope that is searched next; the search ends at scope 0. */
    struct list_head varList; /**< +0x08: the variables, struct symtable_var. */
};

/**
 * @brief The type of a variable; the index of symtable_TypeSizes_633650 and symtable_TypeNames_633660.
 */
enum symtable_type
{
    SYMTABLE_TYPE_CHAR = 0,
    SYMTABLE_TYPE_UCHAR = 1,
    SYMTABLE_TYPE_SHORT = 2,
    SYMTABLE_TYPE_USHORT = 3,
    SYMTABLE_TYPE_LONG = 4,
    SYMTABLE_TYPE_ULONG = 5,
    SYMTABLE_TYPE_INT = 6,
    SYMTABLE_TYPE_UINT = 7,
    SYMTABLE_TYPE_DEFINE = 8, /**< A `#define`. */
    SYMTABLE_TYPE_STRING = 9,
    SYMTABLE_TYPE_PCHAR = 10,     /**< A pointer to bytes. */
    SYMTABLE_TYPE_PSHORT = 11,    /**< A pointer to 16-bit numbers. */
    SYMTABLE_TYPE_PLONG = 12,     /**< A pointer to 32-bit numbers. */
    SYMTABLE_TYPE_PINT = 13,      /**< A pointer to 32-bit numbers. */
    SYMTABLE_TYPE_PROCEDURE = 14, /**< The number of the code entry of a procedure. */
    SYMTABLE_TYPE_DATA = 15,      /**< A string literal with its length. */
};

/**
 * @brief The header of a variable. Its value follows: `dataSize` bytes and 4 bytes with a mark that shows when a write
 *        went beyond them.
 */
struct symtable_var
{
    struct list_node node; /**< +0x00: place in the list of the scope. */
    char name[40];         /**< +0x08: name, ended with a 0 when shorter than 40 characters. */
    int type;              /**< +0x30: enum symtable_type. */
    int count;             /**< +0x34: number of elements. */
    int dataSize;          /**< +0x38: size of the value in bytes. */
};

_Static_assert(sizeof(struct symtable_entry) == 0x18, "symtable_entry must be 0x18 bytes.");
_Static_assert(offsetof(struct symtable_entry, varList) == 0x08, "symtable_entry.varList must be at 0x08.");
_Static_assert(sizeof(struct symtable_var) == 0x3C, "symtable_var must be 0x3C bytes.");
_Static_assert(offsetof(struct symtable_var, node) == 0x00, "symtable_var.node must be the first member.");
_Static_assert(offsetof(struct symtable_var, name) == 0x08, "symtable_var.name must be at 0x08.");

struct insane_symtable_vtable;

#ifdef __cplusplus
}
#endif
