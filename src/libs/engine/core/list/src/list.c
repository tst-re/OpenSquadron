/**
 * @file list.c
 * @brief Bi-sentinel doubly-linked list primitives (init, insert, unlink).
 *
 * See @c list/list.h for the node layout and the insertion contract.
 */

#include "list/list.h"

void __cdecl list_Init_550A90(struct list_head *list)
{
    list->head_prev = NULL;
    list->first = (struct list_node *)&list->last;
    list->last = (struct list_node *)list;
    list->tail_next = NULL;
}

void __cdecl list_Insert_550ABD(struct list_node *entry,
                                struct list_node *anchor,
                                int before)
{
    if (before) {
        /* link entry just BEFORE anchor (anchor is the tail sentinel for an append) */
        entry->next = anchor;
        entry->prev = anchor->prev;
        if (anchor->prev) {
            anchor->prev->next = entry;
        }
        anchor->prev = entry;
    } else {
        /* link entry just AFTER anchor (anchor is the list head for a push-front) */
        entry->prev = anchor;
        entry->next = anchor->next;
        if (anchor->next) {
            anchor->next->prev = entry;
        }
        anchor->next = entry;
    }
}

void __cdecl list_Unlink_550B29(struct list_node *entry)
{
    if (entry->prev) {
        entry->prev->next = entry->next;
    }
    if (entry->next) {
        entry->next->prev = entry->prev;
    }
}
