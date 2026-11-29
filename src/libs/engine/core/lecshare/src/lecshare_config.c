/**
 * @file lecshare_config.c
 * @brief LecShare configuration globals and parser (FindModuleInConfig).
 *
 * Original module: lec (source file name not recorded in the binary) -- config parser @ 0x50C2AF.
 *
 * Globals are defined here and declared in <lecshare/config.h>. Layout
 * matches the original binary (sizes match the original data).
 * Their writer (bundle_SetConfig_51E765) and the disk-swap callback global
 * (lec_DiskSwapCallback_634768) live in the INSANE bundle module.
 */

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "lecshare/config.h"
#include "lecshare/strings.h"

/* ------------------------------------------------------------------ */
/*  Module-scope constants used only inside this translation unit.    */
/* ------------------------------------------------------------------ */

/**
 * @brief Upper bound on the number of bytes copied from the caller-supplied
 *        config string into @ref lec_ConfigParseBuffer_6B0FF0.
 *
 * Matches the literal @c 0x1FFF in the original. One byte short of the
 * 8 KB buffer so that the trailing NUL always fits.
 */
#define LEC_CONFIG_PARSE_MAX_CHARS  0x1FFF

/* ------------------------------------------------------------------ */
/*  Global definitions (declared extern in config.h).                  */
/* ------------------------------------------------------------------ */

/**
 * Original: lec_BundlePath (@ 0x634770).
 *
 * Initialised to the bundle filename template used by the original at boot.
 * The storage is 200 bytes (up to lec_ConfigStringCount_634838).
 */
char lec_BundlePath_634770[LEC_BUNDLE_PATH_SIZE] = "BUNDLE.%03d";

/**
 * Original: lec_ConfigStringCount (@ 0x634838).
 *
 * Starts at 1; slot 0 of @ref lec_ConfigStrings_6B89D0 is reserved.
 */
int lec_ConfigStringCount_634838 = 1;

/**
 * Original: lec_ConfigParseBuffer (@ 0x6B0FF0).
 */
char lec_ConfigParseBuffer_6B0FF0[8192];

/**
 * Original: lec_ConfigStrings (@ 0x6B89D0).
 */
char lec_ConfigStrings_6B89D0[LEC_CONFIG_STRING_ROWS][LEC_CONFIG_STRING_LEN];

/**
 * Original: lec_DataPath (@ 0x6B8DD0).
 */
char lec_DataPath_6B8DD0[LEC_DATA_PATH_SIZE];

/**
 * Original: lec_LogPath (@ 0x6B8E98).
 */
char lec_LogPath_6B8E98[LEC_LOG_PATH_SIZE];

/**
 * Original: lec_ExtraPath (@ 0x6B8FA8).
 */
char lec_ExtraPath_6B8FA8[LEC_EXTRA_PATH_SIZE];

/* ------------------------------------------------------------------ */
/*  Public API.                                                       */
/* ------------------------------------------------------------------ */

char *__cdecl lec_FindModuleInConfig_50C2AF(const char *key, char *configString) {
    int keyUpper;
    int textKeyEnded;
    size_t termIndex;
    size_t copyLen;
    int dotFallback;
    const char *keyCursor;
    char *textCursor;
    char *candidate;

    candidate = 0;
    dotFallback = 0;
    if (strlen(configString) >= LEC_CONFIG_PARSE_MAX_CHARS) {
        copyLen = LEC_CONFIG_PARSE_MAX_CHARS;
    } else {
        copyLen = strlen(configString);
    }
    strncpy(lec_ConfigParseBuffer_6B0FF0, configString, copyLen);
    if (strlen(configString) >= LEC_CONFIG_PARSE_MAX_CHARS) {
        termIndex = LEC_CONFIG_PARSE_MAX_CHARS;
    } else {
        termIndex = strlen(configString);
    }
    lec_ConfigParseBuffer_6B0FF0[termIndex] = 0;
    textCursor = lec_ConfigParseBuffer_6B0FF0;
    while (*textCursor) {
        while (*textCursor && (*textCursor < '!' || *textCursor == ',' || *textCursor == ';')) {
            ++textCursor;
        }
        for (keyCursor = key; *textCursor; ++keyCursor) {
            if (!*keyCursor) {
                break;
            }
            keyUpper = toupper((unsigned char)*keyCursor);
            if (keyUpper != toupper((unsigned char)*textCursor)) {
                break;
            }
            ++textCursor;
        }
        if (!*keyCursor && *textCursor == '.') {
            keyCursor = key;
        }
        textKeyEnded = !*textCursor || *textCursor < '!' || *textCursor == '=';
        while (*textCursor && *textCursor != '=') {
            ++textCursor;
        }
        if (!*textCursor) {
            return candidate;
        }
        ++textCursor;
        while (*textCursor && (*textCursor < '!' || *textCursor == ',' || *textCursor == ';')) {
            ++textCursor;
        }
        if (!textKeyEnded || *keyCursor) {
            if (*keyCursor == '.') {
                candidate = textCursor;
                dotFallback = 1;
            }
        } else {
            candidate = textCursor;
        }
        while (*textCursor && *textCursor >= '!' && *textCursor != ',' && *textCursor != ';') {
            ++textCursor;
        }
        if (!*keyCursor || dotFallback) {
            if (*textCursor) {
                *textCursor++ = 0;
            } else {
                dotFallback = 0;
            }
            if (!dotFallback) {
                return candidate;
            }
            dotFallback = 0;
        }
        while (*textCursor && (*textCursor < '!' || *textCursor == ',' || *textCursor == ';')) {
            ++textCursor;
        }
    }
    return candidate;
}
