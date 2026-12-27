#pragma once

/**
 * @file types.h
 * @brief Public layout of the SYMTABLE module structures.
 *
 * @c symtable_entry is the per-scope record (24 bytes) consumed by the
 * 15-slot @c insane_symtable_vtable. Each entry owns a bi-sentinel
 * doubly-linked list of @c symtable_var nodes, allocated through the
 * Memory service and linked with the shared @c list_node primitives.
 *
 * @c symtable_var is the on-allocation node header that immediately
 * precedes the variable's data buffer; the 60-byte header is laid out
 * to start with the list node (@c node) and follow with the variable's
 * @c name (40-byte fixed buffer) + @c type / @c count / @c dataSize.
 *
 * Sizes:
 *   sizeof(symtable_entry) == 0x18 (24 bytes)
 *   sizeof(symtable_var)   == 0x3C (60 bytes)
 *
 * Namespace prefix: symtable_
 * Original source file: SYMBOL.C
 */

#include <stddef.h>

#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief One scope in the symbol table.
 *
 * @c inUse is non-zero for live slots; @c id is the integer scope ID
 * (0 = root scope, parent-scope chain walks via the lookup helpers).
 * @c varList is the bi-sentinel list of variable nodes belonging to
 * this entry.
 *
 * Original: symtable_entry
 */
struct symtable_entry {
    int                              inUse;     /**< +0x00, 0 = free slot */
    int                              id;        /**< +0x04, parent-scope link / scope ID */
    struct list_head  varList;   /**< +0x08, bi-sentinel chain of symtable_var nodes */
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
 * @brief One variable inside an entry's @c varList.
 *
 * The first 8 bytes are the list node (@c node: prev / next). @c name is a fixed 40-byte buffer; the data area starts
 * 60 bytes into the allocation and is sized
 * @c symtable_TypeSizes_633650[type] * count bytes, plus a trailing
 * 4-byte sentinel (ASCII "data" / 0x61746164) used by the allocator's
 * overflow guard.
 *
 * Original: symtable_var
 */
struct symtable_var {
    struct list_node node;  /**< +0x00, list node (prev/next) */
    char  name[40];    /**< +0x08, NUL-terminated variable name */
    int type;          /**< +0x30, enum symtable_type */
    int   count;       /**< +0x34, element count */
    int   dataSize;    /**< +0x38, element-stride * count (cached size) */
};
_Static_assert(offsetof(struct symtable_var, node) == 0x00, "symtable_var.node must be the first member.");
_Static_assert(offsetof(struct symtable_var, name) == 0x08, "symtable_var.name must follow the node.");

_Static_assert(sizeof(struct symtable_entry) == 0x18,
               "symtable_entry size changed -- binary layout regression.");
_Static_assert(sizeof(struct symtable_var) == 0x3C,
               "symtable_var size changed -- binary layout regression.");
_Static_assert(offsetof(struct symtable_entry, varList) == 0x08,
               "symtable_entry.varList must be at +0x08.");

/* Forward-declare the service vtable; the full layout lives in
 * symtable/service.h. */
struct insane_symtable_vtable;

#ifdef __cplusplus
}
#endif
