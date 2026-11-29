#pragma once

/**
 * @file resource.h
 * @brief Localized text-resource loader (TextResource.c).
 *
 * Loads the per-language slice of a packed text resource (e.g. "front") via the
 * gsys resource system, XOR-decrypts the dialog payload, and resolves string
 * ids / SAY-table keys (the latter through the config layer). Owns the index
 * tables freed by text_Shutdown.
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
 * @param isSayText 0 = string table (decrypted at load), else SAY table.
 * @return Always 1.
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
 *
 * Original: TextResource.c
 */
char *__cdecl text_GetString_48CD2A(int stringId);

/**
 * @brief Decode a SAY-table entry into the scratch buffer.
 */
void __cdecl text_DecodeSayEntry_48CD69(int sayIndex);

/**
 * @brief Resolve the currently-decoded SAY entry.
 */
char *__cdecl text_FindCurrentSayEntry_48CE1A(void);

/**
 * @brief Shut down the text system + free the index tables.
 *
 * Original: TextResource.c
 */
void __cdecl text_Shutdown_48CE2C(void);

#ifdef __cplusplus
}
#endif
