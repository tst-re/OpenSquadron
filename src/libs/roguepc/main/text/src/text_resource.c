/**
 * @file text_resource.c
 * @brief Localized text-resource loader (TextResource.c).
 *
 * Loads the active-language slice of a packed text resource via the gsys
 * resource system, decrypts the string payload (XOR with the previous
 * encrypted byte, seed 0xF5), and resolves string ids + SAY-table keys (the
 * latter through the config layer). Format: docs/formats/txt.md.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\main\TextResource.c
 */

#include <stdint.h>
#include <string.h>

#include "text/resource.h"
#include "game/level_state.h"   /* text_LanguageId_704226 */
#include "config/config.h"      /* config_LoadFile / config_FindEntry */
#include "gsys/resource.h"      /* gsys_LoadResource / GetData / UnloadResource / GetResourceLength */
#include "gsys/memory.h"        /* gsys_Malloc_5846F0 / gsys_free_584960 */
#include "gsys/log.h"           /* gsys_ReportAssert, gsys_log_588F60 */

/* Resource-thread + DATA-archive ids (game.lib globals; resolved at exe link). */
extern int game_ThreadIndex_704FF0;
extern int game_DataResourceId_7051F0;

/* Forced-language option latched from LNGM.DAT (game.lib, game_settings.c). */
extern int game_ForceOption_64C724;

/* Language-config file name, read from .rdata 0x5FC694 (lower-case in the
 * shipped image; the decompiler export blanked the string). */
static char LNGM_DAT_5FC694[] = "lngm.dat";

/* Assert messages and file name (.rdata 0x5FC530..0x5FC684). */
static char TEXT_RESOURCE_C_5FC530[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\TextResource.c";
static char RES_NEQ_FALSE_5FC564[]               = "res == FALSE";
static char TEXT_RESOURCE_C_5FC574[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\TextResource.c";
static char TEXT_INDEX_TAB_NEQ_NULL_5FC5A8[]     = "TextIndexTab != NULL";
static char TEXT_RESOURCE_C_5FC5C0[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\TextResource.c";
static char RES_NEQ_FALSE_5FC5F4[]               = "res == FALSE";
static char TEXT_RESOURCE_C_5FC604[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\TextResource.c";
static char TEXT_SAY_INDEX_TAB_NEQ_NULL_5FC638[] = "TextSayIndexTab != NULL";
static char TEXT_RESOURCE_C_5FC650[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\TextResource.c";
static char RES_NEQ_FALSE_5FC684[]               = "res == FALSE";

/*
 * Original _assert(msg, file, line), compiled into the retail EXE, where it can
 * return (Ignore) and the code after it runs. Every use sits inside an if of
 * the original condition. The port maps it to gsys_ReportAssert, which logs,
 * writes ASSERT_FAIL.LOG and returns.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Globals (TextResource.c .data).                                    */
/* ------------------------------------------------------------------ */

/** @brief String count of the loaded resource. Original: text_EntryCount (0x64C200). */
uint16_t text_EntryCount_64C200;
/** @brief SAY-entry decode scratch buffer. Original: text_SayDecodeBuf (0x64C208). */
char text_SayDecodeBuf_64C208[384];
/** @brief 28-byte resource header. Original: text_ResourceHeader (0x64C388). */
struct text_resource_header text_ResourceHeader_64C388;
/** @brief String table (stringCount WORD byte offsets + decrypted payload). Original: text_IndexTable (0x64C3A4). */
uint16_t *text_IndexTable_64C3A4;
/** @brief SAY table (WORD byte offsets + encrypted entries). Original: text_SayIndexTable (0x64C3A8). */
uint16_t *text_SayIndexTable_64C3A8;

/* Guard state: the SAY table keeps its own entry count
 * and size, so loading it no longer changes the bound text_GetString checks,
 * and its last entry ends at the end of the table. */
static uint16_t text_SayEntryCount;
static int text_SayTableSize;

/* ------------------------------------------------------------------ */
/*  Checks (guards).                                                   */
/* ------------------------------------------------------------------ */

/* Guard: every language block of @p header lies after
 * the header, inside the resource of @p resourceLength bytes, and holds the
 * offset table. The original reads the block of the active language with no
 * check. */
static int text_IsHeaderValid(const struct text_resource_header *header, int resourceLength)
{
    _Static_assert(sizeof(header->languageOffsets) / sizeof(header->languageOffsets[0]) == TEXT_LANGUAGE_COUNT + 1,
                   "languageOffsets[] has one slot more than there are languages");
    int language;
    int start;
    int end;

    if (header->languageCount < 1 || header->languageCount > TEXT_LANGUAGE_COUNT)
    {
        return 0;
    }
    for (language = 0; language < header->languageCount; ++language)
    {
        start = header->languageOffsets[language];
        end = header->languageOffsets[language + 1];
        if (start < (int)sizeof(*header) || end < start || end > resourceLength)
        {
            return 0;
        }
        if (end - start < 2 * (int)header->stringCount)
        {
            return 0;
        }
    }
    return 1;
}

/* Guard: every string offset of a block of
 * @p blockSize bytes points past the offset table and inside the block (the
 * loader puts a NUL at offset @p blockSize). */
static int text_AreOffsetsValid(const uint16_t *table, int count, int blockSize)
{
    int i;

    for (i = 0; i < count; ++i)
    {
        if (table[i] < 2 * count || table[i] > blockSize)
        {
            return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  TextResource.c functions.                                          */
/* ------------------------------------------------------------------ */

int __cdecl text_LoadResource_48CA90(char *resourceName, char isSayText)
{
    char         xorKey;
    int          handleIndex;
    int          sliceSize;
    unsigned int payloadLeft;
    int stringCount;
    uint8_t     *payload;
    uint16_t **table;

    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0,
                                           game_DataResourceId_7051F0, resourceName, 1);
    if (gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex, 0, 28,
                            &text_ResourceHeader_64C388))
        _assert(RES_NEQ_FALSE_5FC564, TEXT_RESOURCE_C_5FC530, 51);
    table = isSayText ? &text_SayIndexTable_64C3A8 : &text_IndexTable_64C3A4;
    /* A table from an earlier load is not freed: strings handed out from it
     * may still be in use (original behaviour, kept).
     * Guard: the count stays 0 until the new table is
     * checked. */
    *table = 0;
    if (isSayText)
    {
        text_SayEntryCount = 0;
    }
    else
    {
        text_EntryCount_64C200 = 0;
    }
    /* Guard: a header whose blocks do not fit the
     * resource leaves the table empty. */
    if (!text_IsHeaderValid(&text_ResourceHeader_64C388,
                            gsys_GetResourceLength_587480(game_DataResourceId_7051F0, resourceName)))
    {
        gsys_log_588F60("text_LoadResource(): \"%s\" has a damaged header\n", resourceName);
        gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
        return 0;
    }
    stringCount = text_ResourceHeader_64C388.stringCount;
    if (text_LanguageId_704226 >= (int)text_ResourceHeader_64C388.languageCount)
    {
        /* out-of-range language: the global itself is reset (original behaviour, kept) */
        text_LanguageId_704226 = TEXT_LANGUAGE_ENGLISH;
    }
    sliceSize = text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226 + 1] -
                text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226];
    /* Guard: one byte more, for a NUL after the block,
     * so the last string ends inside the buffer. */
    *table = (uint16_t *)gsys_Malloc_5846F0(sliceSize + 1, 0);
    if (!*table)
    {
        if (isSayText)
        {
            _assert(TEXT_SAY_INDEX_TAB_NEQ_NULL_5FC638, TEXT_RESOURCE_C_5FC604, 79);
        }
        else
        {
            _assert(TEXT_INDEX_TAB_NEQ_NULL_5FC5A8, TEXT_RESOURCE_C_5FC574, 63);
        }
        gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
        return 0; /* guard: the original goes on and reads into NULL */
    }
    if (gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex,
                            text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226], sliceSize, *table))
    {
        if (isSayText)
        {
            _assert(RES_NEQ_FALSE_5FC684, TEXT_RESOURCE_C_5FC650, 81);
        }
        else
        {
            _assert(RES_NEQ_FALSE_5FC5F4, TEXT_RESOURCE_C_5FC5C0, 65);
        }
    }
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
    ((uint8_t *)*table)[sliceSize] = 0;
    /* Guard: string offsets outside the block leave
     * the table empty. */
    if (!text_AreOffsetsValid(*table, stringCount, sliceSize))
    {
        gsys_log_588F60("text_LoadResource(): \"%s\" has a damaged offset table\n", resourceName);
        gsys_free_584960(*table);
        *table = 0;
        return 0;
    }
    if (isSayText)
    {
        /* SAY entries stay encrypted; text_DecodeSayEntry decrypts one at a time. */
        text_SayEntryCount = (uint16_t)stringCount;
        text_SayTableSize = sliceSize;
    }
    else
    {
        text_EntryCount_64C200 = (uint16_t)stringCount;
        /* Decrypt the payload after the WORD offsets in place: each plain
         * byte is the encrypted byte XOR the previous encrypted byte, 0xF5
         * before the first (key ^= plain leaves the encrypted byte in key). */
        payload = (uint8_t *)&text_IndexTable_64C3A4[stringCount];
        payloadLeft = (unsigned int)sliceSize - 2 * stringCount;
        xorKey = -11;
        while (payloadLeft) {
            *payload ^= xorKey;
            xorKey ^= *payload++;
            --payloadLeft;
        }
    }
    return 1;
}

void __cdecl text_Init_48CCF2(char *resourceName)
{
    game_ForceOption_64C724 = config_LoadFile_4C8210(LNGM_DAT_5FC694);
    text_LoadResource_48CA90(resourceName, 0);
}

void __cdecl text_LoadSayResource_48CD17(char *resourceName)
{
    text_LoadResource_48CA90(resourceName, 1);
}

char *__cdecl text_GetString_48CD2A(int stringId)
{
    if (stringId < 0 || stringId >= text_EntryCount_64C200)
        return 0;
    else
        /* table[id] is a BYTE offset from the table base (0x48CD56 `add ecx,eax`). */
        return config_FindEntry_4C8516(
            (char *)text_IndexTable_64C3A4 + text_IndexTable_64C3A4[stringId]);
}

void __cdecl text_DecodeSayEntry_48CD69(int sayIndex)
{
    char prev;
    char *p;
    char decoded;
    unsigned int start;
    unsigned int end;
    unsigned int length;
    unsigned int i;

    /* Guard: an index outside the table gives an empty
     * entry; the original reads the table at any index. */
    if (!text_SayIndexTable_64C3A8 || sayIndex < 0 || sayIndex >= text_SayEntryCount)
    {
        text_SayDecodeBuf_64C208[0] = 0;
        return;
    }
    /* table[i] is a BYTE offset from the table base (0x48CDA6 `add edx,ecx`).
     * Guard: the last entry ends at the end of the
     * table (the original takes table[count], the first payload bytes), and
     * the copy is cut to the 384-byte buffer. */
    start = text_SayIndexTable_64C3A8[sayIndex];
    end = sayIndex + 1 < text_SayEntryCount ? text_SayIndexTable_64C3A8[sayIndex + 1] : (unsigned int)text_SayTableSize;
    length = end > start ? end - start : 0;
    if (length > sizeof(text_SayDecodeBuf_64C208) - 1)
    {
        length = sizeof(text_SayDecodeBuf_64C208) - 1;
    }
    memcpy(text_SayDecodeBuf_64C208, (char *)text_SayIndexTable_64C3A8 + start, length);
    /* Each entry is encrypted on its own: plain = encrypted XOR the previous
     * encrypted byte, 0xF5 before the first; a-z are upper-cased. */
    p = text_SayDecodeBuf_64C208;
    prev = -11;
    for (i = 0; i < length; ++i)
    {
        decoded = prev ^ *p;
        prev = *p;
        if (decoded >= 97 && decoded <= 122)
            decoded -= 32;
        *p = decoded;
        if (!decoded)
            return;
        ++p;
    }
    /* Guard: an entry without a NUL ends at its last
     * byte; the original decodes on into the buffer until a NUL comes out. */
    *p = 0;
}

char *__cdecl text_FindCurrentSayEntry_48CE1A(void)
{
    return config_FindEntry_4C8516(text_SayDecodeBuf_64C208);
}

void __cdecl text_Shutdown_48CE2C(void)
{
    config_Cleanup_4C84E2();
    if (text_IndexTable_64C3A4)
        gsys_free_584960(text_IndexTable_64C3A4);
    if (text_SayIndexTable_64C3A8)
        gsys_free_584960(text_SayIndexTable_64C3A8);
    text_SayIndexTable_64C3A8 = 0;
    text_IndexTable_64C3A4 = 0;
    /* Guard: no lookup reads the freed tables. */
    text_EntryCount_64C200 = 0;
    text_SayEntryCount = 0;
}
