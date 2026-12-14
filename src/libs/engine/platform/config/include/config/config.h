#pragma once

/**
 * @file config.h
 * @brief Line-based key/value config table (bsearch lookup) used by the text
 *        subsystem and the title menus.
 *
 * A config file is a set of CR/LF-terminated lines, optionally XOR-obfuscated
 * behind a 4-byte "RCNE" header. config_LoadFile parses and sorts them;
 * config_FindEntry resolves a "\SECTION\default" key via bsearch, returning
 * the override value, the inline default, or the key verbatim.
 *
 * Original source file: config.c.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Load a line-based config file into the sorted lookup table.
 * @param filename Path of the file to read (opened "rb"); format in docs/formats/tab.md.
 * @return 1 on success, 0 if the file cannot be opened (guard: or its size cannot be read,
 *         or the allocation fails).
 * @details A block from an earlier load is not freed. Guards: the block ends with two
 *          NULs, so a last line without CR or LF ends there; an empty file has no entries; an octal escape
 *          stops at the end of its line.
 */
int __cdecl config_LoadFile_4C8210(char *filename);

/**
 * @brief Free the config file body and the entry pointer table.
 * @details Guard: the pointers and the entry count are reset, so a later lookup returns
 *          the inline default; the original leaves them pointing at the freed memory.
 */
void __cdecl config_Cleanup_4C84E2(void);

/**
 * @brief Resolve a "\SECTION\default" key against the loaded config table.
 * @param key Lookup key, normally "\SECTION\default".
 * @return Resolved string; points into the caller's key or the file body.
 * @details The lookup key is the text after the first backslash up to the next one, upper-cased.
 *          Results: NULL for a NULL key; the key itself when it is empty, does not start with a
 *          backslash, or the matched value is empty; the inline default (the text after the second
 *          backslash) when no file is loaded or the lookup misses; otherwise the matched value (the
 *          byte after the NUL that ends the matched entry's key).
 */
char *__cdecl config_FindEntry_4C8516(char *key);

#ifdef __cplusplus
}
#endif
