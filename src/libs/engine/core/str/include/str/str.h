#pragma once

/**
 * @file str.h
 * @brief String utilities of the Scoundrel engine (str_ namespace, 0x503E74..0x505849).
 *
 * Ten small routines: a case-insensitive substring search and two comparisons,
 * a line cleaner, and the parsers the SLB / script loaders use to walk a text
 * buffer (skip tokens or lines, read a long, a hex long, a token or a line).
 * Eight of them are FCode builtins (strcmpi, strstri, str_SkipTokens,
 * str_SkipLines, str_ReadLong, str_ReadHexLong, str_ReadToken, str_ReadLine).
 *
 * Only the C runtime is used. Characters are compared as signed char (the
 * original sign-extends every byte), so bytes >= 0x80 are negative numbers.
 *
 * Original source file: unknown (the executable has no assertion strings for
 * it); the functions are interleaved with database_* in address order.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Case-insensitive substring search.
 * @details Returns a pointer into @p haystack to the first position where the first strlen(needle)
 *          characters match @p needle (toupper on both sides), or NULL. Never reads past the NUL of @p
 *          haystack. An empty needle returns @p haystack when it is not empty and NULL when it is empty
 *          too (unlike strstr). FCode builtin: strstri.
 */
char *__cdecl str_StriStr_503E74(char *haystack, char *needle);

/**
 * @brief Copy @p source to @p dest without leading blanks and a trailing line break.
 */
void __cdecl str_TrimString_505220(char *dest, char *source);

/**
 * @brief Trim as @ref str_TrimString_505220 does, then cut the result to fit @p dest.
 * @param dest Receives at most @p destSize - 1 characters and a terminating 0.
 * @param destSize Size of @p dest in bytes; 0 writes nothing.
 * @param source Text to trim; not changed.
 * @details Guard for fixed-size fields filled from file lines: the same result as
 *          @ref str_TrimString_505220 when it fits, never a write past @p dest.
 */
void __cdecl str_TrimStringTo(char *dest, size_t destSize, const char *source);

/**
 * @brief Skip @p count blank-delimited tokens (blanks are space and tab only).
 * @details Leading blanks are skipped first; CR / LF belong to a token. FCode builtin str_SkipTokens.
 */
char *__cdecl str_SkipTokens_505307(char *str, int count);

/**
 * @brief Parse a decimal long and return the pointer past the token.
 * @details *outValue is zeroed first and set by sscanf("%ld"); the returned pointer comes from the skip
 *          loops (characters 1..0x20, then the token). FCode builtin str_ReadLong.
 */
char *__cdecl str_ReadLong_50538E(char *buffer, int *outValue);

/**
 * @brief Parse a hexadecimal long ("%lx") and return the pointer past the token.
 * @details FCode builtin str_ReadHexLong.
 */
char *__cdecl str_ReadHexLong_5053F4(char *buffer, int *outValue);

/**
 * @brief Copy the next token (characters above 0x20) into @p output.
 * @details Skips characters 1..0x20 first, even when @p maxLen <= 0. Writes at most maxLen - 1
 *          characters and a NUL; nothing is written when maxLen <= 0. FCode builtin str_ReadToken.
 */
char *__cdecl str_ReadToken_50545A(char *input, char *output, int maxLen);

/**
 * @brief Copy one line into @p output and return the start of the next line.
 * @details Copies characters >= 0x20 (a TAB ends the copy), at most maxLen - 1 of them, then skips the
 *          whole run of characters 1..0x1F. With maxLen <= 0 nothing happens and @p input is returned.
 *          FCode builtin str_ReadLine.
 */
char *__cdecl str_ReadLine_5054DB(char *input, char *output, int maxLen);

/**
 * @brief Skip @p count lines; a run of CR / LF counts as one line break.
 * @details count <= 0 returns @p input; a negative count is not rejected (about 2^32 harmless passes
 *          once the pointer sits on the terminator). FCode builtin str_SkipLines.
 */
char *__cdecl str_SkipLines_505553(char *input, int count);

/**
 * @brief Case-insensitive compare that ignores apostrophes and square brackets.
 * @details tolower compare while both strings have characters (one side skipped per pass when it is ' [
 *          ]); once one string ends the rest is compared raw, signed. Returns -1, 0 or 1.
 */
int __cdecl str_StriCmpRaw_505714(char *str1, char *str2);

/**
 * @brief Case-insensitive compare with natural ordering of numbers.
 * @details A leading '[' is skipped; both strings are walked with toupper until the first difference
 *          (skipped when both start with a digit); then one '[' or ']' per string is skipped, an empty
 *          first string gives -1 (tested first), an empty second string 1; if both current characters
 *          are digits the result is atoi(str1) - atoi(str2), otherwise str_StriCmpRaw_505714. "A12"
 *          against "A9" gives 3; "1a" against "1b" gives 0. FCode builtin strcmpi.
 */
int __cdecl str_StriCmp_505849(char *str1, char *str2);

#ifdef __cplusplus
}
#endif
