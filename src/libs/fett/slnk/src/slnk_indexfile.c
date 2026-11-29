/**
 * @file slnk_indexfile.c
 * @brief LINK module keyword index loader (slnk_LoadIndexFile_4F1564).
 *
 * Kept in its own translation unit: it is the only LINK function that calls
 * into the cursor code (swe_SetCursorFrame_507178, ported in game.lib), so
 * images that link the rest of the module without game.lib do not pull that
 * reference in.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Link.c
 */

#include <stdio.h>      /* sprintf */
#include <string.h>     /* strlen */

#include "slnk/links.h"
#include "insane/stdfile.h"     /* insane_File_708644 */
#include "lecshare/log.h"       /* lec_LogMessage_550950 */
#include "str/str.h"            /* str_SkipTokens_505307 */

extern int swe_SetCursorFrame_507178(int frameIndex);

/* String literals (Link.c .data). */
static char S_S_60E9E4[]                        = "%s%s";
static char RT_60E9EC[]                         = "rt";
static char CAN_T_ALLOCATE_INDEX_ENTRY_60E9F0[] = "Can't allocate index entry";
static char CAN_T_OPEN_INDEX_FILE_S_60EA0C[]    = "Can't open index file %s";

int __cdecl slnk_LoadIndexFile_4F1564(const char *path, const char *fileName)
{
    size_t                   valueLen;
    unsigned char            c1Lower4;
    unsigned char            c0Lower4;
    unsigned char            c1Upper3;
    unsigned char            c0Lower3;
    unsigned char            c1Lower2;
    unsigned char            c0Upper2;
    unsigned char            c1Upper1;
    unsigned char            c0Upper1;
    char                    *valueStart;
    void                    *file;
    char                     line[200];
    struct game_index_entry *outEntry;
    char                     fullPath[264];

    slnk_ClearIndex_4F19AB();
    sprintf(fullPath, S_S_60E9E4, path, fileName);
    file = insane_File_708644->Open_51D360(fullPath, RT_60E9EC);
    if (file)
    {
        swe_SetCursorFrame_507178(2);
        while (insane_File_708644->ReadLine_51D467(file, line, 199))
        {
            /* signed compare: lines starting with a byte >= 0x80 are skipped
               as blank (original behaviour, kept) */
            if ((signed char)*str_SkipTokens_505307(line, 0) > 32)
            {
                valueStart = str_SkipTokens_505307(line, 2);
                valueLen = strlen(valueStart);
                if (slnk_AddIndexEntry_4F1485(&slnk_TrackList1_6599E8, &outEntry, valueStart, valueLen,
                                              line, (size_t)(valueStart - line)))
                {
                    lec_LogMessage_550950(CAN_T_ALLOCATE_INDEX_ENTRY_60E9F0);
                }
                else
                {
                    /* The case tests read the bytes signed (movsx); the table
                       index masks both bytes to 0..0xFF (4F1706). */
                    if (outEntry->valueText[0] < 97 || outEntry->valueText[0] > 122)
                        c0Upper1 = (unsigned char)outEntry->valueText[0];
                    else
                        c0Upper1 = (unsigned char)(outEntry->valueText[0] - 32);
                    if (outEntry->valueText[1] < 97 || outEntry->valueText[1] > 122)
                        c1Upper1 = (unsigned char)outEntry->valueText[1];
                    else
                        c1Upper1 = (unsigned char)(outEntry->valueText[1] - 32);
                    slnk_KeywordLookup_659A00[c1Upper1 | (c0Upper1 << 8)] = 1;
                    if (outEntry->valueText[0] < 97 || outEntry->valueText[0] > 122)
                        c0Upper2 = (unsigned char)outEntry->valueText[0];
                    else
                        c0Upper2 = (unsigned char)(outEntry->valueText[0] - 32);
                    if (outEntry->valueText[1] < 65 || outEntry->valueText[1] > 90)
                        c1Lower2 = (unsigned char)outEntry->valueText[1];
                    else
                        c1Lower2 = (unsigned char)(outEntry->valueText[1] + 32);
                    slnk_KeywordLookup_659A00[c1Lower2 | (c0Upper2 << 8)] = 1;
                    if (outEntry->valueText[0] < 65 || outEntry->valueText[0] > 90)
                        c0Lower3 = (unsigned char)outEntry->valueText[0];
                    else
                        c0Lower3 = (unsigned char)(outEntry->valueText[0] + 32);
                    if (outEntry->valueText[1] < 97 || outEntry->valueText[1] > 122)
                        c1Upper3 = (unsigned char)outEntry->valueText[1];
                    else
                        c1Upper3 = (unsigned char)(outEntry->valueText[1] - 32);
                    slnk_KeywordLookup_659A00[c1Upper3 | (c0Lower3 << 8)] = 1;
                    if (outEntry->valueText[0] < 65 || outEntry->valueText[0] > 90)
                        c0Lower4 = (unsigned char)outEntry->valueText[0];
                    else
                        c0Lower4 = (unsigned char)(outEntry->valueText[0] + 32);
                    if (outEntry->valueText[1] < 65 || outEntry->valueText[1] > 90)
                        c1Lower4 = (unsigned char)outEntry->valueText[1];
                    else
                        c1Lower4 = (unsigned char)(outEntry->valueText[1] + 32);
                    slnk_KeywordLookup_659A00[c1Lower4 | (c0Lower4 << 8)] = 1;
                }
            }
        }
        swe_SetCursorFrame_507178(0);
        insane_File_708644->Close_51D378(file);
        return 0;
    }
    else
    {
        lec_LogMessage_550950(CAN_T_OPEN_INDEX_FILE_S_60EA0C, fullPath);
        return -1;
    }
}
