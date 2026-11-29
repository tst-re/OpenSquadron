/**
 * @file text_resource.c
 * @brief Localized text-resource loader (TextResource.c).
 *
 * Loads the active-language slice of a packed text resource via the gsys
 * resource system, XOR-decrypts the dialog payload (rolling seed 0xF5), and
 * resolves string ids + SAY-table keys (the latter through the config layer).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\main\TextResource.c
 */

#include <stdint.h>
#include <string.h>

#include "text/resource.h"
#include "text/font.h"          /* text_LanguageId_704226 */
#include "config/config.h"      /* config_LoadFile / config_FindEntry */
#include "gsys/resource.h"      /* gsys_LoadResource / GetData / UnloadResource */
#include "gsys/memory.h"        /* gsys_Malloc_5846F0 / gsys_free_584960 */
#include "gsys/log.h"           /* gsys_ReportFatalAssert */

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
 * the original condition. The port maps it to gsys_ReportFatalAssert, which
 * logs, writes ASSERT_FAIL.LOG and aborts (project-wide convention).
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

/* ------------------------------------------------------------------ */
/*  TextResource.c functions.                                          */
/* ------------------------------------------------------------------ */

int __cdecl text_LoadResource_48CA90(char *resourceName, char isSayText)
{
    char         xorKey;
    int          handleIndex;
    int          sliceSize;
    unsigned int payloadLeft;
    int          saySliceSize;
    uint8_t     *payload;

    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0,
                                           game_DataResourceId_7051F0, resourceName, 1);
    if (gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex, 0, 28,
                            &text_ResourceHeader_64C388))
        _assert(RES_NEQ_FALSE_5FC564, TEXT_RESOURCE_C_5FC530, 51);
    text_EntryCount_64C200 = text_ResourceHeader_64C388.stringCount;
    if (text_LanguageId_704226 >= (int)text_ResourceHeader_64C388.languageCount)
        text_LanguageId_704226 = 0;  /* out-of-range language: the global itself is reset (original behaviour, kept) */
    if (isSayText) {
        saySliceSize = text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226 + 1]
                     - text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226];
        text_SayIndexTable_64C3A8 = (uint16_t *)gsys_Malloc_5846F0(saySliceSize, 0);
        if (!text_SayIndexTable_64C3A8)
            _assert(TEXT_SAY_INDEX_TAB_NEQ_NULL_5FC638, TEXT_RESOURCE_C_5FC604, 79);
        if (gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex,
                                text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226],
                                saySliceSize, text_SayIndexTable_64C3A8))
            _assert(RES_NEQ_FALSE_5FC684, TEXT_RESOURCE_C_5FC650, 81);
        gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
    } else {
        sliceSize = text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226 + 1]
                  - text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226];
        text_IndexTable_64C3A4 = (uint16_t *)gsys_Malloc_5846F0(sliceSize, 0);
        if (!text_IndexTable_64C3A4)
            _assert(TEXT_INDEX_TAB_NEQ_NULL_5FC5A8, TEXT_RESOURCE_C_5FC574, 63);
        if (gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex,
                                text_ResourceHeader_64C388.languageOffsets[text_LanguageId_704226],
                                sliceSize, text_IndexTable_64C3A4))
            _assert(RES_NEQ_FALSE_5FC5F4, TEXT_RESOURCE_C_5FC5C0, 65);
        gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
        /* Rolling XOR over the payload after the WORD offsets: key starts at
         * 0xF5, key ^= decrypted byte. */
        payload = (uint8_t *)&text_IndexTable_64C3A4[text_EntryCount_64C200];
        payloadLeft = (unsigned int)sliceSize - 2 * text_EntryCount_64C200;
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
    char  prev;
    char *p;
    char  decoded;

    /* table[i] is a BYTE offset from the table base (0x48CDA6 `add edx,ecx`).
     * The copy length comes from the table and is not bounded by the 384-byte
     * buffer (original behaviour, kept). */
    memcpy(text_SayDecodeBuf_64C208,
           (char *)text_SayIndexTable_64C3A8 + text_SayIndexTable_64C3A8[sayIndex],
           text_SayIndexTable_64C3A8[sayIndex + 1] - text_SayIndexTable_64C3A8[sayIndex]);
    p = text_SayDecodeBuf_64C208;
    prev = -11;
    while (1) {
        decoded = prev ^ *p;
        prev = *p;
        if (decoded >= 97 && decoded <= 122)
            decoded -= 32;
        *p = decoded;
        if (!decoded)
            break;
        ++p;  /* runs until a decoded NUL, not to the copied length (original behaviour, kept) */
    }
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
}
