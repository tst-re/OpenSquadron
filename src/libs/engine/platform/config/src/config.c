/**
 * @file config.c
 * @brief Line-based key/value config table with bsearch lookup.
 *
 * Faithful port of the binary's config.c: loads a CR/LF-terminated text file
 * (optionally 'ENCR'-XOR obfuscated with key 0xDD), C-unescapes + uppercases
 * each line, builds a sorted char* table, and resolves "\\SECTION\\fallback"
 * keys via bsearch.
 *
 * Original source file: config.c.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/config.h"

/* ------------------------------------------------------------------ */
/*  Globals (config.c .data).                                          */
/* ------------------------------------------------------------------ */

/** @brief Sorted table of char* into the file body. Original: config_Base (0x64C71C). */
static char **config_Base_64C71C;
/** @brief Decrypted file body. Original: config_Block (0x64C720). */
static char  *config_Block_64C720;
/** @brief Number of entries in the table. Original: config_NumOfElements (0x64C728). */
static size_t config_NumOfElements_64C728;

/* ------------------------------------------------------------------ */
/*  Internal helpers.                                                  */
/* ------------------------------------------------------------------ */

/** @brief qsort/bsearch comparator for the config entry table. */
static int __cdecl config_CompareFunction_4C84C9(const void *lhs, const void *rhs)
{
    return strcmp(*(const char **)lhs, *(const char **)rhs);
}

/** @brief Decode C-style escape sequences from src into dst, in place if dst == src. */
static int __cdecl config_UnescapeCString_4C863D(char *dst, char *src)
{
    char *dstStart = dst;

    while (*src) {
        if (*src == '\\') {
            if (isdigit((unsigned char)src[1])) {
                int  octIndex = 1;
                char octValue = 0;
                while (octIndex < 4)
                    octValue = (char)((src[octIndex++] - 48) | (8 * octValue));
                *dst++ = octValue;
                src += 4;
            } else {
                switch (src[1]) {
                    case '"':  *dst++ = 34; src += 2; break;
                    case '\'': *dst++ = 39; src += 2; break;
                    case '?':  *dst++ = 63; src += 2; break;
                    case 'X':
                    case 'x':
                        if (isxdigit((unsigned char)src[2]) && isxdigit((unsigned char)src[3])) {
                            int hiNibble, loNibble;
                            if (isdigit((unsigned char)src[2]))
                                hiNibble = src[2] - 48;
                            else
                                hiNibble = tolower((unsigned char)src[2]) - 87;
                            if (isdigit((unsigned char)src[3]))
                                loNibble = src[3] - 48;
                            else
                                loNibble = tolower((unsigned char)src[3]) - 87;
                            *dst++ = (char)(loNibble | (16 * hiNibble));
                            src += 4;
                        } else if (isdigit((unsigned char)src[2])) {
                            /* single decimal digit only; a single hex letter takes the default path */
                            *dst++ = (char)(src[2] - 48);
                            src += 3;
                        } else {
                            ++src;
                        }
                        break;
                    case '\\': *dst++ = 92; src += 2; break;
                    case 'a':  *dst++ = 7;  src += 2; break;
                    case 'b':  *dst++ = 8;  src += 2; break;
                    case 'f':  *dst++ = 12; src += 2; break;
                    case 'n':  *dst++ = 10; src += 2; break;
                    case 'r':  *dst++ = 13; src += 2; break;
                    case 't':  *dst++ = 9;  src += 2; break;
                    case 'v':  *dst++ = 11; src += 2; break;
                    default:   ++src; break;
                }
            }
        } else {
            *dst++ = *src++;
        }
    }
    *dst = 0;
    return (int)(dst - dstStart);
}

/* ------------------------------------------------------------------ */
/*  Public API.                                                        */
/* ------------------------------------------------------------------ */

int __cdecl config_LoadFile_4C8210(char *filename)
{
    FILE  *file;
    int    i;
    char  *tab;
    char  *lineEnd;
    int    magic;
    size_t bodySize;
    char  *lineStart;
    int    lineIndex;

    config_NumOfElements_64C728 = 0;
    file = fopen(filename, "rb");
    if (!file)
        return 0;
    fread(&magic, 4u, 1u, file);
    fseek(file, 0, 2);
    bodySize = ftell(file);
    fseek(file, 0, 0);
    config_Block_64C720 = (char *)malloc(bodySize);
    fread(config_Block_64C720, bodySize, 1u, file);
    fclose(file);
    if (magic == 0x454E4352 /* MSVC 'ENCR' constant: bytes "RCNE" on disk */) {
        /* decode in place, shifting the body down over the 4-byte header */
        bodySize -= 4;
        for (i = 0; i < (int)bodySize; ++i)
            config_Block_64C720[i] = config_Block_64C720[i + 4] ^ 0xDD;
    }
    /* pass 1: count lines (a line ends at a run of CR/LF) */
    lineStart = config_Block_64C720;
    do {
        while (lineStart < &config_Block_64C720[bodySize] && *lineStart != '\r' && *lineStart != '\n')
            ++lineStart;
        if (lineStart < &config_Block_64C720[bodySize]) {
            while (lineStart < &config_Block_64C720[bodySize] && (*lineStart == '\r' || *lineStart == '\n'))
                ++lineStart;
        }
        ++config_NumOfElements_64C728;
    } while (lineStart < &config_Block_64C720[bodySize - 1]);
    config_Base_64C71C = (char **)malloc(4 * config_NumOfElements_64C728);
    /* pass 2: NUL-terminate, unescape, cut at TAB, upper-case */
    lineStart = config_Block_64C720;
    lineIndex = 0;
    do {
        for (lineEnd = lineStart; lineEnd < &config_Block_64C720[bodySize] && *lineEnd != '\r' && *lineEnd != '\n'; ++lineEnd)
            ;
        if (lineEnd < &config_Block_64C720[bodySize]) {
            while (lineEnd < &config_Block_64C720[bodySize] && (*lineEnd == '\r' || *lineEnd == '\n'))
                *lineEnd++ = 0;
        }
        config_UnescapeCString_4C863D(lineStart, lineStart);
        tab = strchr(lineStart, '\t');
        if (tab)
            *tab = 0;
        _strupr(lineStart);
        config_Base_64C71C[lineIndex++] = lineStart;
        lineStart = lineEnd;
    } while (lineEnd < &config_Block_64C720[bodySize - 1]);
    /* sorted for bsearch in config_FindEntry */
    qsort(config_Base_64C71C, config_NumOfElements_64C728, 4u, config_CompareFunction_4C84C9);
    return 1;
}

void __cdecl config_Cleanup_4C84E2(void)
{
    if (config_Block_64C720)
        free(config_Block_64C720);
    if (config_Base_64C71C)
        free(config_Base_64C71C);
}

char *__cdecl config_FindEntry_4C8516(char *key)
{
    size_t       len;
    char        *lookupKey;
    char         keyBuf[256];
    const char **hit;
    char        *sep;
    char        *fallback;

    lookupKey = keyBuf;
    if (!key)
        return 0;
    if (!*key)
        return key;
    if (*key != '\\')
        return key;
    /* [NOT-BIT-FAITHFUL] NULL-pointer-arithmetic guard.
     *
     * The binary computes @c fallback = strchr(key + 1, '\\') + 1
     * unconditionally. A "\\SECTION\\default" key yields the pointer to the
     * inline default text; but a key with NO second backslash (just
     * "\\SECTION") makes strchr return NULL, so the binary's @c NULL + 1 is
     * the bogus pointer @c 0x00000001. Callers (e.g. the high-scores renderer)
     * feed the result straight into @c sprintf("%s", ...) -> hard crash. The
     * binary got away with this because its shipped text keys always carried an
     * inline default (or @c config_Block_64C720 was populated so the miss path
     * below never returned the bogus fallback). In this direct seam the config
     * block is not loaded and some keys lack the default, so guard the NULL
     * case with an empty string. Byte-identical whenever a second '\\' exists. */
    {
        char *defaultSep = strchr(key + 1, '\\');
        fallback = defaultSep ? defaultSep + 1 : (char *)"";
    }
    if (!config_Block_64C720)
        return fallback;
    /* copies key without the leading backslash; not NUL-terminated if the key is >= 254 chars */
    strncpy(keyBuf, key + 1, 0xFEu);
    sep = strchr(keyBuf, '\\');
    if (sep)
        *sep = 0;
    _strupr(keyBuf);
    hit = (const char **)bsearch(&lookupKey, config_Base_64C71C, config_NumOfElements_64C728,
                                 4u, config_CompareFunction_4C84C9);
    if (!hit)
        return fallback;
    len = strlen(*hit);
    if ((*hit)[len + 1])
        return (char *)&(*hit)[len + 1];
    else
        return key;
}
