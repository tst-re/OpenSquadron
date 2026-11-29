/**
 * @file lecshare_strings.c
 * @brief LecShare string helpers -- case-insensitive compares, whitespace
 *        stripper, and service-name length probe.
 *
 * Original module: lec (source file name not recorded in the binary) -- string-helper group.
 *
 * Faithful port: function bodies, control flow, and the accumulator-init
 * quirk in CompareNames / CompareNamesN are preserved verbatim.
 */

#include <ctype.h>

#include "lecshare/strings.h"

void __cdecl lec_StripWhitespace_50C673(char *str) {
    char *srcCursor;
    char *dstCursor;

    dstCursor = str;
    for (srcCursor = str; *srcCursor; ++srcCursor) {
        if (*srcCursor >= '!') {
            *dstCursor++ = *srcCursor;
        }
    }
    *dstCursor = 0;
}

int __cdecl lec_CompareNames_50C6D6(const char *str1, const char *str2) {
    int upper1;
    int ch1;
    int ch2;
    int diff;

    diff = -1;
    do {
        if (!*str1 && !*str2) {
            break;
        }
        ch1 = *str1++;
        upper1 = toupper(ch1);
        ch2 = *str2++;
        diff = upper1 - toupper(ch2);
    } while (!diff);
    return diff;
}

int __cdecl lec_CompareNamesN_50C757(const char *str1, const char *str2, int maxLen) {
    int charsLeft;
    int upper1;
    int ch1;
    int ch2;
    int diff;

    diff = -1;
    do {
        charsLeft = maxLen--;
        if (!charsLeft || (!*str1 && !*str2)) {
            break;
        }
        ch1 = *str1++;
        upper1 = toupper(ch1);
        ch2 = *str2++;
        diff = upper1 - toupper(ch2);
    } while (!diff);
    return diff;
}

int __cdecl lec_GetNameLength_50C5C2(const char *str) {
    const char *cursor;

    for (cursor = str; *cursor && *cursor != '.' && *cursor != '='; ++cursor) {
    }
    if (cursor > str && *cursor == '=') {
        do {
            --cursor;
        } while (cursor > str && *cursor && (*cursor < '!' || *cursor == ',' || *cursor == ';'));
        ++cursor;
    }
    return (int)(cursor - str);
}
