/**
 * @file str.c
 * @brief String utilities (0x503E74..0x505849): search, compare, trim and the
 *        text-buffer parsers of the SLB / script loaders.
 *
 * The original sign-extends every character (movsx) before comparing or
 * passing it to toupper / tolower, so a byte >= 0x80 is a negative number. The
 * port keeps that: ToUpperSigned / ToLowerSigned map through the unsigned C
 * library function and convert the result back to signed char, which is what
 * the original's toupper returns for such a value in the C locale (unchanged).
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "str/str.h"

/* %ld / %lx formats: the binary keeps them as plain char[] data at 0x619CA0 / 0x619CA4. */
static char LD_619CA0[] = "%ld";
static char LX_619CA4[] = "%lx";

static int ToUpperSigned(char c) { return (int)(signed char)toupper((unsigned char)c); }
static int ToLowerSigned(char c) { return (int)(signed char)tolower((unsigned char)c); }

//----- (00503E74) --------------------------------------------------------
char *__cdecl str_StriStr_503E74(char *haystack, char *needle)
{
    int upperHay;
    int i;
    int needleLen;

    needleLen = (int)strlen(needle);
    while (*haystack) {
        for (i = 0; ; ++i) {
            if (i >= needleLen) {
                return haystack;
            }
            upperHay = ToUpperSigned(haystack[i]);
            if (upperHay != ToUpperSigned(needle[i])) {
                break;
            }
        }
        ++haystack;
    }
    return 0;
}

//----- (00505220) --------------------------------------------------------
void __cdecl str_TrimString_505220(char *dest, char *source)
{
    while (*source && (*source == ' ' || *source == '\t')) {
        ++source;
    }
    strcpy(dest, source);
    if (*dest) {
        if (dest[strlen(dest) - 1] == '\n' || dest[strlen(dest) - 1] == '\r') {
            dest[strlen(dest) - 1] = 0;
        }
        if (*dest && (dest[strlen(dest) - 1] == '\n' || dest[strlen(dest) - 1] == '\r')) {
            dest[strlen(dest) - 1] = 0;
        }
    }
}

//----- (00505307) --------------------------------------------------------
char *__cdecl str_SkipTokens_505307(char *str, int count)
{
    while (*str == ' ' || *str == '\t') {
        ++str;
    }
    while (count--) {
        while (*str == ' ' || *str == '\t') {
            ++str;
        }
        while (*str && *str != ' ' && *str != '\t') {
            ++str;
        }
    }
    return str;
}

//----- (0050538E) --------------------------------------------------------
char *__cdecl str_ReadLong_50538E(char *buffer, int *outValue)
{
    *outValue = 0;
    sscanf(buffer, LD_619CA0, outValue);
    while (*buffer > 0 && *buffer <= ' ') {
        ++buffer;
    }
    while (*buffer < 0 || *buffer > ' ') {
        ++buffer;
    }
    return buffer;
}

//----- (005053F4) --------------------------------------------------------
char *__cdecl str_ReadHexLong_5053F4(char *buffer, int *outValue)
{
    *outValue = 0;
    sscanf(buffer, LX_619CA4, outValue);
    while (*buffer > 0 && *buffer <= ' ') {
        ++buffer;
    }
    while (*buffer < 0 || *buffer > ' ') {
        ++buffer;
    }
    return buffer;
}

//----- (0050545A) --------------------------------------------------------
char *__cdecl str_ReadToken_50545A(char *input, char *output, int maxLen)
{
    while (*input > 0 && *input <= ' ') {
        ++input;
    }
    if (maxLen > 0) {
        while (*input < 0 || *input > ' ') {
            if (!--maxLen) {
                break;
            }
            *output++ = *input++;
        }
        *output = 0;
    }
    return input;
}

//----- (005054DB) --------------------------------------------------------
char *__cdecl str_ReadLine_5054DB(char *input, char *output, int maxLen)
{
    if (maxLen > 0) {
        while (*input < 0 || *input >= ' ') {
            if (!--maxLen) {
                break;
            }
            *output++ = *input++;
        }
        while (*input > 0 && *input < ' ') {
            ++input;
        }
        *output = 0;
    }
    return input;
}

//----- (00505553) --------------------------------------------------------
char *__cdecl str_SkipLines_505553(char *input, int count)
{
    while (count--) {
        while (*input && *input != '\n' && *input != '\r') {
            ++input;
        }
        while (*input == '\n' || *input == '\r') {
            ++input;
        }
    }
    return input;
}

//----- (00505714) --------------------------------------------------------
int __cdecl str_StriCmpRaw_505714(char *str1, char *str2)
{
    int lowerCh1;
    int lowerCh1Again;

    while (*str1 && *str2) {
        if (*str1 == '\'' || *str1 == '[' || *str1 == ']') {
            ++str1;
        } else if (*str2 == '\'' || *str2 == '[' || *str2 == ']') {
            ++str2;
        } else {
            lowerCh1 = ToLowerSigned(*str1);
            if (lowerCh1 != ToLowerSigned(*str2)) {
                lowerCh1Again = ToLowerSigned(*str1);
                return lowerCh1Again <= ToLowerSigned(*str2) ? -1 : 1;
            }
            if (!*str1) {   /* dead: the loop condition excludes a NUL here */
                return 0;
            }
            ++str1;
            ++str2;
        }
    }
    if (*str1 == *str2) {
        return 0;
    }
    return *str1 <= *str2 ? -1 : 1;
}

//----- (00505849) --------------------------------------------------------
int __cdecl str_StriCmp_505849(char *str1, char *str2)
{
    int upperCh1;
    int value1;

    if (*str1 == '[') {
        ++str1;
    }
    if (*str2 == '[') {
        ++str2;
    }
    if (*str1 < '0' || *str1 > '9' || *str2 < '0' || *str2 > '9') {
        while (1) {
            upperCh1 = ToUpperSigned(*str1);
            if (upperCh1 != ToUpperSigned(*str2)) {
                break;
            }
            if (!*str1 && !*str2) {
                return 0;
            }
            ++str1;
            ++str2;
        }
    }
    if (*str1 == '[' || *str1 == ']') {
        ++str1;
    }
    if (*str2 == '[' || *str2 == ']') {
        ++str2;
    }
    if (!*str1) {
        return -1;
    }
    if (!*str2) {
        return 1;
    }
    if (*str1 < '0' || *str1 > '9' || *str2 < '0' || *str2 > '9') {
        return str_StriCmpRaw_505714(str1, str2);
    }
    value1 = atoi(str1);
    return value1 - atoi(str2);
}
