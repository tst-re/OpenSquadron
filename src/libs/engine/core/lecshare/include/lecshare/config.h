#pragma once

/**
 * @file config.h
 * @brief LecShare configuration state -- paths, module list + a parser
 *        that extracts @c KEY=value pairs from a flat string.
 *
 * Two groups of symbols:
 *   1. Globals. Bundle path, data path, log path, extra path, and a small
 *      stack of user-supplied config strings, read directly by the INSANE
 *      bundle module.
 *   2. The config parser (@ref lec_FindModuleInConfig_50C2AF) that powers
 *      @c GetService -- it locates an implementation name in a config
 *      string of the form "VIDEO=rogue MOUSE=insane TEXT.lang=en".
 *
 * The writer for the globals is @c bundle_SetConfig_51E765 (INSANE,
 * insane/bundle.h) -- a variadic pair-walker taking @c (id, value) pairs
 * terminated by @c id == 0. It also owns the disk-swap callback global
 * @c lec_DiskSwapCallback_634768.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary)
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Config IDs accepted by bundle_SetConfig_51E765.                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Selector IDs for @c bundle_SetConfig_51E765.
 *
 * @c LEC_CFG_END terminates the argument list (signalled by passing 0).
 * Anything other than the listed values causes @c bundle_SetConfig_51E765
 * to return -1.
 */
enum lec_config_id {
    LEC_CFG_END               = 0,  /**< Terminator. */
    LEC_CFG_BUNDLE_PATH       = 1,  /**< strcpy into @c lec_BundlePath_634770 */
    LEC_CFG_DATA_PATH         = 2,  /**< strcpy into @c lec_DataPath_6B8DD0 */
    LEC_CFG_LOG_PATH          = 3,  /**< strcpy into @c lec_LogPath_6B8E98 */
    LEC_CFG_DISK_SWAP_CALLBACK = 4, /**< assign @c lec_DiskSwapCallback_634768 */
    LEC_CFG_EXTRA_PATH        = 5,  /**< strcpy into @c lec_ExtraPath_6B8FA8 */
    LEC_CFG_ADD_CONFIG_STRING = 6   /**< push row into @c lec_ConfigStrings_6B89D0 */
};

/* ------------------------------------------------------------------ */
/*  Public array bounds -- needed by consumers that do sizeof().      */
/* ------------------------------------------------------------------ */

/** Row count of @ref lec_ConfigStrings_6B89D0. */
#define LEC_CONFIG_STRING_ROWS      5
/** Byte size of one row in @ref lec_ConfigStrings_6B89D0. */
#define LEC_CONFIG_STRING_LEN       200
/** Size of @ref lec_BundlePath_634770. */
#define LEC_BUNDLE_PATH_SIZE        200
/** Size of @ref lec_DataPath_6B8DD0. */
#define LEC_DATA_PATH_SIZE          200
/** Size of @ref lec_LogPath_6B8E98. */
#define LEC_LOG_PATH_SIZE           264
/** Size of @ref lec_ExtraPath_6B8FA8. */
#define LEC_EXTRA_PATH_SIZE         200

/* ------------------------------------------------------------------ */
/*  Globals (faithful to the original layout -- direct extern access   */
/*  matches how INSANE / BUNDLE / STDFILE read these in the original callers). */
/* ------------------------------------------------------------------ */

/**
 * @brief Bundle-path template. Initialised to "BUNDLE.%03d".
 *
 * Overwritten via @c bundle_SetConfig_51E765 with @c LEC_CFG_BUNDLE_PATH.
 * Used as the @c sprintf format for the archive names (one int argument).
 *
 * Original: lec_BundlePath (@ 0x634770)
 */
extern char lec_BundlePath_634770[LEC_BUNDLE_PATH_SIZE];

/**
 * @brief Index of the next slot in @ref lec_ConfigStrings_6B89D0.
 *
 * Initialised to 1 (slot 0 is reserved for external callers -- the
 * original binary ships that way and this port keeps it). Incremented
 * by @c bundle_SetConfig_51E765 case @c LEC_CFG_ADD_CONFIG_STRING.
 *
 * Original: lec_ConfigStringCount (@ 0x634838)
 */
extern int lec_ConfigStringCount_634838;

/* lec_DiskSwapCallback_634768 is defined and declared by the INSANE
 * bundle module (insane/bundle.h): its static initial value is the
 * bundle module's default prompt. */

/**
 * @brief 8 KB scratch buffer used by @ref lec_FindModuleInConfig_50C2AF
 *        to hold a zero-copy mutable replica of the caller's config string.
 *
 * Exposed because the original binary uses the buffer as a global; this
 * port keeps the same placement so that future lifecycle code (3.4) can
 * observe it for leak debugging if needed.
 *
 * Original: lec_ConfigParseBuffer (@ 0x6B0FF0)
 */
extern char lec_ConfigParseBuffer_6B0FF0[8192];

/**
 * @brief User-pushed config strings (5 slots, 200 bytes each).
 *
 * Populated by @c bundle_SetConfig_51E765 @c LEC_CFG_ADD_CONFIG_STRING.
 *
 * Original: lec_ConfigStrings (@ 0x6B89D0)
 */
extern char lec_ConfigStrings_6B89D0[LEC_CONFIG_STRING_ROWS][LEC_CONFIG_STRING_LEN];

/**
 * @brief Application data path. Not initialised by default.
 *
 * Original: lec_DataPath (@ 0x6B8DD0)
 */
extern char lec_DataPath_6B8DD0[LEC_DATA_PATH_SIZE];

/**
 * @brief Log-file path. Not initialised by default.
 *
 * Original: lec_LogPath (@ 0x6B8E98)
 */
extern char lec_LogPath_6B8E98[LEC_LOG_PATH_SIZE];

/**
 * @brief Extra resource path (fallback search directory).
 *        Not initialised by default.
 *
 * Original: lec_ExtraPath (@ 0x6B8FA8)
 */
extern char lec_ExtraPath_6B8FA8[LEC_EXTRA_PATH_SIZE];

/* ------------------------------------------------------------------ */
/*  Public API.                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Locate the implementation name for @p key within @p configString.
 * @param key Case-insensitive lookup key.
 * @param configString Config blob to parse (read-only, bounded to 0x1FFF bytes).
 * @return Pointer into @ref lec_ConfigParseBuffer_6B0FF0 or NULL.
 */
char *__cdecl lec_FindModuleInConfig_50C2AF(const char *key, char *configString);

#ifdef __cplusplus
}
#endif
