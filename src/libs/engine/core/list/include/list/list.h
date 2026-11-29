#pragma once

/**
 * @file list.h
 * @brief Bi-sentinel doubly-linked list used across the engine (memory
 *        tracking, bundle and cache lists, symtable variable lists, SWE
 *        object lists, GUI window trees, ...).
 *
 * A node is 8 bytes: @c struct list_node {prev at +0, next at +4}. Any
 * structure that starts with (or embeds) a @c list_node can be linked. A
 * @c list_head holds two adjacent sentinel nodes, so real entries always have
 * a neighbour on both sides and insertion / removal never special-cases the
 * ends:
 *
 *     list +0x00  head_prev   head sentinel .prev, always NULL
 *     list +0x04  first       head sentinel .next -> first entry
 *     list +0x08  last        tail sentinel .prev -> last entry
 *     list +0x0C  tail_next   tail sentinel .next, always NULL
 *
 * Empty state: first = &list.last (the tail sentinel), last = list (the head
 * sentinel). Iteration ends when a node pointer equals &list.last.
 *
 * Struct sizes are binary-faithful:
 *   sizeof(list_node)          == 0x08
 *   sizeof(list_head)          == 0x10
 *   sizeof(memory_track_entry) == 0x1C
 *
 * Namespace prefix: list_
 * Original source file: not known (the executable holds no assertion string
 * for it); the three functions sit at 0x550A90..0x550B58.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Doubly-linked list node: the first 8 bytes of every listed structure.
 *
 * Original: list_node.
 */
struct list_node {
    struct list_node *prev;  /**< +0x00, previous node (head sentinel for the first entry) */
    struct list_node *next;  /**< +0x04, next node (tail sentinel for the last entry) */
};

/**
 * @brief List header: two adjacent 8-byte sentinel nodes.
 *
 * Original: list_head (type #208).
 */
struct list_head {
    struct list_node *head_prev;  /**< +0x00, head sentinel .prev, always NULL */
    struct list_node *first;      /**< +0x04, head sentinel .next -- first entry */
    struct list_node *last;       /**< +0x08, tail sentinel .prev -- last entry */
    struct list_node *tail_next;  /**< +0x0C, tail sentinel .next, always NULL */
};

/**
 * @brief One live allocation of the debug allocator: a list node followed by
 *        the tracking payload.
 *
 * Original: memory_track_entry (type #207).
 */
struct memory_track_entry {
    struct list_node node;     /**< +0x00, list node (prev/next) */
    void            *ptr;      /**< +0x08, raw block pointer */
    int              size;     /**< +0x0C, user-visible size */
    int              line;     /**< +0x10, source line */
    const char      *file;     /**< +0x14, source file name */
    int              status;   /**< +0x18, live (>0) / freed (0) / freed twice (<0) */
};

_Static_assert(sizeof(struct list_node) == 0x08,
               "list_node size changed -- binary layout regression.");
_Static_assert(sizeof(struct list_head) == 0x10,
               "list_head size changed -- binary layout regression.");
_Static_assert(sizeof(struct memory_track_entry) == 0x1C,
               "memory_track_entry size changed -- binary layout regression.");
_Static_assert(offsetof(struct list_node, next) == 0x04,
               "list_node.next must be at +0x04 for the bi-sentinel cast to work.");
_Static_assert(offsetof(struct list_head, last) == 0x08,
               "list_head.last must be at +0x08 -- (list_node *)&list.last is the tail sentinel.");

/**
 * @brief Initialises an empty list: head_prev = NULL, first = &list->last, last = (list_node *)list,
 *        tail_next = NULL.
 * @param list List to initialise.
 * @return @p list (callers do not use the value).
 */
struct list_head *__cdecl list_Init_550A90(struct list_head *list);

/**
 * @brief Links a node next to another node of a list.
 * @param entry Node of the entry to link.
 * @param anchor Node to link next to (the list head, &list->last, or an entry).
 * @param before 0 = link after @p anchor, non-zero = link before it.
 * @return Not meaningful (callers ignore it).
 * @details The anchor is the node of a real entry or one of the two sentinels of a @c list_head: before
 *          == 0: @p entry is linked right AFTER @p anchor. Callers pass the list head (list + 0), so
 *          the entry becomes the new first element. before != 0: @p entry is linked right BEFORE @p
 *          anchor. Callers pass the tail sentinel (&list->last, list + 8), so the entry becomes the new
 *          last element. Both neighbours are updated; a NULL neighbour is skipped.
 */
void *__cdecl list_Insert_550ABD(struct list_node *entry,
                                 struct list_node *anchor,
                                 int before);

/**
 * @brief Removes a node from its list by joining its neighbours.
 * @param entry Node of the entry to unlink.
 * @return Not meaningful (callers ignore it).
 * @details prev->next = next and next->prev = prev, each only when that neighbour is non-NULL. The
 *          node's own links are left unchanged (stale after the call); the entry is not freed. Works
 *          for the first and last element because the sentinels are real nodes.
 */
void *__cdecl list_Unlink_550B29(struct list_node *entry);

#ifdef __cplusplus
}
#endif
