#pragma once

/**
 * @file strings.h
 * @brief LecShare string helpers -- name comparison and normalisation.
 *
 * These four primitives underpin the service registry: service names are
 * compared case-insensitively, normalised via @ref lec_StripWhitespace_50C673
 * before registration, and split on '.' / '=' via
 * @ref lec_GetNameLength_50C5C2 to separate the type prefix from the
 * implementation suffix (e.g. "VIDEO=rogue" -> "VIDEO" + "rogue").
 *
 * Quirks preserved from the original binary:
 *   - @c lec_CompareNames on two empty strings returns -1 (not 0).
 *     Same for @c lec_CompareNamesN with either empty inputs or
 *     @c maxLen == 0. The functions initialise their result accumulator
 *     to -1 and only overwrite it when characters are actually compared.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary)
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Strip whitespace / control characters from a string in-place.
 * @param str String to clean; modified in place.
 * @details Only bytes whose signed value is in 0x21..0x7F are kept: blanks and control characters are
 *          dropped, and so are bytes >= 0x80 (the compare is on a sign-extended char). Remaining
 *          characters are compacted toward the start of the buffer and a terminating NUL is written.
 *          Safe to call on an empty string.
 */
void __cdecl lec_StripWhitespace_50C673(char *str);

/**
 * @brief Case-insensitive, NUL-terminated string comparison.
 * @param str1 First operand.
 * @param str2 Second operand.
 * @return 0 when equal, non-zero signed difference otherwise.
 * @details Returns 0 only when both strings are the same up to and including the terminating NUL. When
 *          one string is a prefix of the other, the return value is the signed difference of the first
 *          non-matching character (uppercased).
 *
 * Quirk: when called with two empty strings the function returns -1 because the accumulator is
 *        initialised to -1 and the pre-test breaks before any characters are read.
 */
int __cdecl lec_CompareNames_50C6D6(const char *str1, const char *str2);

/**
 * @brief Case-insensitive string comparison bounded by @p maxLen.
 * @param str1 First operand.
 * @param str2 Second operand.
 * @param maxLen Maximum number of characters to compare.
 * @return 0 when equal, non-zero signed difference otherwise.
 * @details Stops at either (a) @p maxLen characters consumed, or (b) both strings reaching their NUL
 *          simultaneously.
 *
 * Quirk: if @p maxLen is zero or negative, or both strings are empty on entry, the function returns -1
 *        (same rationale as @ref lec_CompareNames_50C6D6). The budget is checked before the NUL test,
 *        so running out of budget after equal characters returns 0.
 */
int __cdecl lec_CompareNamesN_50C757(const char *str1, const char *str2, int maxLen);

/**
 * @brief Length of a service-name prefix up to '.' or '='.
 * @param str NUL-terminated input string.
 * @return Byte count of the name portion.
 * @details Walks @p str until a '.', '=', or NUL is encountered. If the halt was caused by '=',
 *          trailing whitespace / separator characters (bytes with value < '!' as a signed char, i.e.
 *          also bytes >= 0x80, plus ',' and ';') are trimmed from the end before the length is
 *          returned. Examples (in / out): "VIDEO" -> 5 "VIDEO=rogue" -> 5 "VIDEO .x" -> 6 (the scan
 *          stops at '.', and trimming only happens when it stopped at '=', so the blank is counted)
 *          "VIDEO =rogue" -> 5 (trailing space before '=' trimmed)
 */
int __cdecl lec_GetNameLength_50C5C2(const char *str);

#ifdef __cplusplus
}
#endif
