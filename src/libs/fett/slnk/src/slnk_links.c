/**
 * @file slnk_links.c
 * @brief LINK module lists and owner ids: list teardown (ClearIndex,
 *        FreeAllLinks), owner-id allocation and release, per-id hotspot reset
 *        and the current-link accessor.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Link.c
 */

#include <string.h>             /* memset */

#include "slnk/links.h"
#include "insane/services.h"    /* insane_Memory_708658 */
#include "insane/memory.h"      /* struct memory_buffers_vtable */
#include "list/list.h"          /* list_Unlink_550B29 */

/* Link.c file-name literals of the Free call sites (one per site in .data). */
static char LINK_C_60EA28[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char LINK_C_60EA50[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char LINK_C_60EA78[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char LINK_C_60EB50[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char LINK_C_60EB78[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";

struct list_head slnk_TrackList3_6599D0;
struct list_head slnk_TrackList1_6599E8;
struct list_head slnk_TrackList2_669A00;

int slnk_NextUniqueId_669A14;
int slnk_CurrentLinkId_669A18;
int slnk_CurrentLinkParam_669A1C;

void __cdecl slnk_ClearIndex_4F19AB(void)
{
    struct game_index_entry *entry;

    slnk_FreeAllLinks_4F1A14();
    memset(slnk_KeywordLookup_659A00, 0, 0x10000);
    while (slnk_TrackList1_6599E8.first != (struct list_node *)&slnk_TrackList1_6599E8.last)
    {
        entry = (struct game_index_entry *)slnk_TrackList1_6599E8.first;
        list_Unlink_550B29(slnk_TrackList1_6599E8.first);
        if (entry)
            insane_Memory_708658->Free_550477(entry, LINK_C_60EA28, 217);
    }
}

void __cdecl slnk_FreeAllLinks_4F1A14(void)
{
    struct slnk_link_entry  *link;
    struct game_index_entry *indexEntry;

    while (slnk_TrackList3_6599D0.first != (struct list_node *)&slnk_TrackList3_6599D0.last)
    {
        link = (struct slnk_link_entry *)slnk_TrackList3_6599D0.first;
        list_Unlink_550B29(slnk_TrackList3_6599D0.first);
        if (link)
            insane_Memory_708658->Free_550477(link, LINK_C_60EA50, 238);
    }
    while (slnk_TrackList2_669A00.first != (struct list_node *)&slnk_TrackList2_669A00.last)
    {
        indexEntry = (struct game_index_entry *)slnk_TrackList2_669A00.first;
        list_Unlink_550B29(slnk_TrackList2_669A00.first);
        if (indexEntry)
            insane_Memory_708658->Free_550477(indexEntry, LINK_C_60EA78, 245);
    }
}

int __cdecl slnk_AllocUniqueId_4F1E90(void)
{
    return ++slnk_NextUniqueId_669A14;
}

void __cdecl slnk_FreeUniqueId_4F1EA7(int uniqueId)
{
    struct list_node        *prevIndexNode;
    struct list_node        *prevLinkNode;
    struct game_index_entry *indexEntry;
    struct slnk_link_entry  *link;

    for (indexEntry = (struct game_index_entry *)slnk_TrackList2_669A00.last;
         indexEntry != (struct game_index_entry *)&slnk_TrackList2_669A00;
         indexEntry = (struct game_index_entry *)indexEntry->node.prev)
    {
        if (indexEntry->uniqueId == uniqueId)
        {
            prevIndexNode = indexEntry->node.prev;
            list_Unlink_550B29(&indexEntry->node);
            if (indexEntry)
                insane_Memory_708658->Free_550477(indexEntry, LINK_C_60EB50, 464);
            indexEntry = (struct game_index_entry *)prevIndexNode->next;
        }
    }
    for (link = (struct slnk_link_entry *)slnk_TrackList3_6599D0.last;
         link != (struct slnk_link_entry *)&slnk_TrackList3_6599D0;
         link = (struct slnk_link_entry *)link->node.prev)
    {
        if (link->uniqueId == uniqueId)
        {
            prevLinkNode = link->node.prev;
            list_Unlink_550B29(&link->node);
            if (link)
                insane_Memory_708658->Free_550477(link, LINK_C_60EB78, 478);
            link = (struct slnk_link_entry *)prevLinkNode->next;
        }
    }
}

void __cdecl slnk_FreeLinksForId_4F1F87(int uniqueId)
{
    struct slnk_link_entry *link;

    for (link = (struct slnk_link_entry *)slnk_TrackList3_6599D0.last;
         link != (struct slnk_link_entry *)&slnk_TrackList3_6599D0;
         link = (struct slnk_link_entry *)link->node.prev)
    {
        if (link->uniqueId == uniqueId)
            link->rectCount = 0;
    }
}

int __cdecl slnk_GetCurrentLinkId_4F220A(int *outIsNewHit)
{
    if (outIsNewHit)
        *outIsNewHit = slnk_CurrentLinkParam_669A1C;
    return slnk_CurrentLinkId_669A18;
}
