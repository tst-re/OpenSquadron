/**
 * @file list.c
 * @brief Bi-sentinel doubly-linked list primitives (init, insert, unlink).
 *
 * Faithful 1:1 port of the three adjacent functions at 0x550A90..0x550B58.
 * See @c list/list.h for the node layout and the insertion contract.
 *
 * Original source file: not known (no assertion string in the executable).
 */

#include "list/list.h"

//----- (00550A90) --------------------------------------------------------
struct list_head *__cdecl list_Init_550A90(struct list_head *list)
{
    struct list_head *result;

    list->head_prev = NULL;
    list->first = (struct list_node *)&list->last;
    result = list;
    list->last = (struct list_node *)list;
    list->tail_next = NULL;
    return result;
}

//----- (00550ABD) --------------------------------------------------------
void *__cdecl list_Insert_550ABD(struct list_node *entry,
                                 struct list_node *anchor,
                                 int before)
{
    void *result;

    if (before) {
        /* link entry just BEFORE anchor (anchor is the tail sentinel for an append) */
        entry->next = anchor;
        entry->prev = anchor->prev;
        if (anchor->prev) {
            anchor->prev->next = entry;
        }
        result = &anchor->prev;
        anchor->prev = entry;
    } else {
        /* link entry just AFTER anchor (anchor is the list head for a push-front) */
        entry->prev = anchor;
        entry->next = anchor->next;
        if (anchor->next) {
            anchor->next->prev = entry;
        }
        result = &entry->prev;
        anchor->next = entry;
    }
    return result;
}

//----- (00550B29) --------------------------------------------------------
void *__cdecl list_Unlink_550B29(struct list_node *entry)
{
    void *result;

    result = &entry->prev;
    if (entry->prev) {
        result = &entry->prev;
        entry->prev->next = entry->next;
    }
    if (entry->next) {
        result = entry->prev;
        entry->next->prev = entry->prev;
    }
    return result;
}
