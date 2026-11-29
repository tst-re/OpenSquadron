/**
 * @file slnk_parse.c
 * @brief LINK module parsing: index entries, explicit links and the page-text
 *        link parser.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Link.c
 */

#include <string.h>     /* strlen, strncpy, memset, _strnicmp */

#include "slnk/links.h"
#include "insane/services.h"    /* insane_Memory_708658 */
#include "insane/memory.h"      /* struct memory_buffers_vtable */
#include "list/list.h"          /* list_Insert_550ABD */
#include "lecshare/log.h"       /* lec_LogMessage_550950 */

/* String literals (Link.c .data), one per use site. */
static char LINK_C_60E9BC[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char LINK_C_60EAAC[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char LINK_C_60EAF4[] = "D:\\Scoundrel\\Code\\Fett\\source\\Link.c";
static char CAN_T_ALLOC_LINK_STRUCT_60EAD4[]    = "Can't alloc link struct";
static char USER_60EAEC[]                       = "user";
static char CAN_T_ALLOC_LINK_STRUCT_60EB1C[]    = "Can't alloc link struct";
static char CAN_T_ALLOCATE_INDEX_ENTRY_60EB34[] = "Can't allocate index entry";

char slnk_KeywordLookup_659A00[65536];

int __cdecl slnk_AddIndexEntry_4F1485(struct list_head *list, struct game_index_entry **outEntry,
                                      char *value, size_t valueLen, char *key, size_t keyLen)
{
    *outEntry = (struct game_index_entry *)insane_Memory_708658->Alloc_55032D(
        (int)(valueLen + keyLen + 35), LINK_C_60E9BC, 122);
    if (*outEntry == 0)
        return -1;
    memset(*outEntry, 0, valueLen + keyLen + 35);
    list_Insert_550ABD(&(*outEntry)->node, (struct list_node *)list, 0);
    (*outEntry)->valueText = (*outEntry)->text;
    (*outEntry)->keyText = &(*outEntry)->valueText[valueLen + 1];
    (*outEntry)->valueLen = (int)valueLen;
    (*outEntry)->keyLen = (int)keyLen;
    strncpy((*outEntry)->valueText, value, valueLen);
    strncpy((*outEntry)->keyText, key, keyLen);
    return 0;
}

int __cdecl slnk_ParseTextLinks_4F1AAE(char *text, struct hal_color_rgba color1,
                                       struct hal_color_rgba color2, int uniqueId,
                                       int nodeInstance)
{
    char                    *cursor;
    char                    *atSign;
    char                    *markupStart;
    size_t                   keywordLen;
    int                      textLength;
    struct slnk_link_entry  *link;
    int                      pos;
    char                     prevChar;
    char                     curChar;
    struct game_index_entry *indexEntry;

    prevChar = 0;
    textLength = (int)strlen(text);
    for (cursor = text; *cursor; ++cursor)
    {
        if (*cursor == '<')
        {
            markupStart = cursor;
            while (*cursor && *cursor != '@')
                ++cursor;
            atSign = cursor;
            while (*cursor && *cursor != '>')
                ++cursor;
            slnk_AddExplicitLink_4F1DA8(atSign + 1, (int)(cursor - atSign - 1), markupStart + 1,
                                        (size_t)(atSign - markupStart - 1), color1, color2, uniqueId,
                                        nodeInstance);
            memset(markupStart, 13, (size_t)(atSign - markupStart + 1));
            /* An unterminated marker (no '@' or no '>') overwrites the string's
               NUL with CR here and the scan continues past the end (4F1BBC;
               original behaviour, kept). */
            *cursor = 13;
        }
    }
    for (pos = 0; pos < textLength; ++pos)
    {
        curChar = text[pos];
        /* The original indexes the table with (signed char)text[pos] << 8 |
           (unsigned char)text[pos + 1] (4F1BED movsx, shl 8): for a first byte
           >= 0x80 the index is negative and reads the 32 KB of foreign .bss
           before slnk_KeywordLookup_659A00. slnk_LoadIndexFile_4F1564 marks
           such keywords at the masked (positive) index, which this read never
           reaches, so the only possible outcome is a lookup decided by
           unrelated memory. Bounded emulation: a first byte >= 0x80 is a
           miss. */
        if (curChar >= 0 && slnk_KeywordLookup_659A00[(curChar << 8) | (unsigned char)text[pos + 1]])
        {
            for (indexEntry = (struct game_index_entry *)slnk_TrackList1_6599E8.last;
                 indexEntry != (struct game_index_entry *)&slnk_TrackList1_6599E8;
                 indexEntry = (struct game_index_entry *)indexEntry->node.prev)
            {
                keywordLen = (size_t)indexEntry->valueLen;
                if ((int)(keywordLen + pos) <= textLength
                    && (prevChar < 65 || prevChar > 90)
                    && (prevChar > 122 || prevChar < 97)
                    && (text[keywordLen + pos] < 65 || text[keywordLen + pos] > 90)
                    && (text[keywordLen + pos] > 122 || text[keywordLen + pos] < 97)
                    && !_strnicmp(&text[pos], indexEntry->valueText, keywordLen))
                {
                    link = (struct slnk_link_entry *)insane_Memory_708658->Alloc_55032D(72, LINK_C_60EAAC, 356);
                    if (link != 0)
                    {
                        memset(link, 0, 72);
                        list_Insert_550ABD(&link->node, (struct list_node *)&slnk_TrackList3_6599D0, 0);
                        link->indexEntry = indexEntry;
                        link->textStart = &text[pos];
                        link->textEnd = &text[keywordLen + pos];
                        link->color1 = color1;
                        link->color2 = color2;
                        link->uniqueId = uniqueId;
                    }
                    else
                    {
                        lec_LogMessage_550950(CAN_T_ALLOC_LINK_STRUCT_60EAD4);
                    }
                }
            }
        }
        prevChar = curChar;
    }
    return 0;
}

int __cdecl slnk_AddExplicitLink_4F1DA8(char *textStart, int textLength, char *key, size_t keyLen,
                                        struct hal_color_rgba color1, struct hal_color_rgba color2,
                                        int uniqueId, int nodeInstance)
{
    struct slnk_link_entry  *link;
    struct game_index_entry *indexEntry;

    if (slnk_AddIndexEntry_4F1485(&slnk_TrackList2_669A00, &indexEntry, USER_60EAEC, 4u, key, keyLen))
    {
        lec_LogMessage_550950(CAN_T_ALLOCATE_INDEX_ENTRY_60EB34);
    }
    else
    {
        indexEntry->uniqueId = uniqueId;
        indexEntry->nodeInstance = nodeInstance;
        link = (struct slnk_link_entry *)insane_Memory_708658->Alloc_55032D(72, LINK_C_60EAF4, 413);
        if (link != 0)
        {
            memset(link, 0, 72);
            list_Insert_550ABD(&link->node, (struct list_node *)&slnk_TrackList3_6599D0, 0);
            link->indexEntry = indexEntry;
            link->textStart = textStart;
            link->textEnd = &textStart[textLength];
            link->color1 = color1;
            link->color2 = color2;
            link->uniqueId = uniqueId;
        }
        else
        {
            lec_LogMessage_550950(CAN_T_ALLOC_LINK_STRUCT_60EB1C);
        }
    }
    return 0;
}
