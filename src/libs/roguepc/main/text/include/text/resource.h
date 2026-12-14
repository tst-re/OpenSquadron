#pragma once

/**
 * @file resource.h
 * @brief Localized text-resource loader (TextResource.c).
 *
 * Loads the per-language slice of a packed text resource (e.g. "front") via the
 * gsys resource system, decrypts the string payload, and resolves string ids /
 * SAY-table keys (the latter through the config layer). Owns the index tables
 * freed by text_Shutdown. Format: docs/formats/txt.md.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\main\TextResource.c
 */

#include <stddef.h>  /* offsetof */
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 28-byte on-disk header of a packed text resource.
 *
 * languageOffsets[i] .. languageOffsets[i + 1] is the byte range of
 * language i in the resource; @c languageCount clamps the active language.
 *
 * Original: text_resource_header.
 */
struct text_resource_header {
    uint16_t languageCount;      /**< +0x00 number of languages */
    uint16_t stringCount;        /**< +0x02 strings per language (-> text_EntryCount) */
    int      languageOffsets[6]; /**< +0x04 per-language byte offsets */
};
_Static_assert(offsetof(struct text_resource_header, languageCount) == 0x00, "languageCount @ 0x00");
_Static_assert(offsetof(struct text_resource_header, stringCount) == 0x02, "stringCount @ 0x02");
_Static_assert(offsetof(struct text_resource_header, languageOffsets) == 0x04, "languageOffsets @ 0x04");
_Static_assert(sizeof(struct text_resource_header) == 28, "text_resource_header must be 28 bytes");

/**
 * @brief Loads the active-language slice of a packed text resource.
 * @param resourceName Resource name in the DATA archive.
 * @param isSayText 0 = string table (decrypted at load), else SAY table (entries decrypted one at a time by
 *        text_DecodeSayEntry_48CD69).
 * @return 1 when the table is loaded; 0 (guard; the original always returns 1) when the header
 *         or the offset table does not fit the resource, or the allocation fails: the table is then empty.
 * @details A language past @c languageCount resets the active language to 0. A table from an earlier load is
 *          not freed. Guards: the block ends with a NUL; the SAY table keeps its own
 *          entry count, so loading it does not change the bound of text_GetString_48CD2A.
 */
int __cdecl text_LoadResource_48CA90(char *resourceName, char isSayText);

/**
 * @brief Init text system: load LNGM.DAT language config + the text resource.
 *
 * Original: TextResource.c
 */
void __cdecl text_Init_48CCF2(char *resourceName);

/**
 * @brief Load a voice-line SAY table.
 */
void __cdecl text_LoadSayResource_48CD17(char *resourceName);

/**
 * @brief Resolve a string id to its localized text.
 * @return NULL for an id outside the loaded table, else the result of config_FindEntry_4C8516 for the string.
 *
 * Original: TextResource.c
 */
char *__cdecl text_GetString_48CD2A(int stringId);

/**
 * @brief Decode a SAY-table entry into the scratch buffer, upper-cased.
 * @details Guards: an index outside the table gives an empty entry; the last entry ends
 *          at the end of the table; the entry is cut to 383 bytes and ends with a NUL.
 */
void __cdecl text_DecodeSayEntry_48CD69(int sayIndex);

/**
 * @brief Resolve the currently-decoded SAY entry.
 */
char *__cdecl text_FindCurrentSayEntry_48CE1A(void);

/**
 * @brief Shut down the text system + free the index tables.
 * @details Guard: the entry counts are reset, so later lookups find nothing.
 *
 * Original: TextResource.c
 */
void __cdecl text_Shutdown_48CE2C(void);

#ifdef __cplusplus
}
#endif
