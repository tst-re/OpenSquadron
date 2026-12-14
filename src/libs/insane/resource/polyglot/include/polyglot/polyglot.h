#pragma once

/**
 * @file polyglot.h
 * @brief POLYGLOT -- the localization string table. Loads a KEY\tVALUE
 *        text file (optionally XOR-"encrypted"), sorts it for binary
 *        search, and resolves @c "/KEY/fallback" lookups to the localized
 *        value (or the fallback). This is the text source the SWE text
 *        SCROBJECT (@c stxt) pulls display strings from.
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=insane_polyglot -- lifecycle vtable.
 *   - @c POLYGLOT=insane_polyglot  -- the 4-slot @ref polyglot_vtable
 *                                     (Load / Free / GetString / SetMode).
 *
 * Namespace prefix: polyglot_
 * Original source file: Polyglot.c (F:\btm\insane\source\resource\Polyglot.c)
 */

#include "insane/memory.h"   /* struct memory_buffers_vtable */
#include "insane/filio.h"    /* struct insane_filio_vtable */
#include "lecshare/types.h"  /* struct lec_share */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A loaded localization table.
 *
 * Original: polyglot_handle (16 bytes).
 */
struct polyglot_handle {
    char *rawData;     /**< +0x00 The raw file buffer (keys + values, NUL-split). */
    char **strings;    /**< +0x04 Sorted array of key pointers into rawData. */
    int   stringCount; /**< +0x08 Number of key/value entries. */
    int   mode;        /**< +0x0C 0=normal, 1=return raw key, 2=return fallback. */
};
_Static_assert(sizeof(struct polyglot_handle) == 16, "polyglot_handle must be 16 bytes");

/**
 * @brief 4-slot service vtable exposed via @c POLYGLOT=insane_polyglot.
 *
 * Original: polyglot_vtable (16 bytes).
 */
struct polyglot_vtable {
    int (__cdecl *Load_550E4D)(struct polyglot_handle **outHandle, const char *path);
    struct polyglot_handle **(__cdecl *Free_55113D)(struct polyglot_handle **handlePtr);
    const char *(__cdecl *GetString_5511FD)(struct polyglot_handle *handle, const char *keyPath);
    int (__cdecl *SetMode_551354)(struct polyglot_handle *handle, int param, int mode);
};
_Static_assert(sizeof(struct polyglot_vtable) == 16, "polyglot_vtable must be 16 bytes");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in polyglot.c)                             */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable      polyglot_ModuleVtable_6392A8;
extern struct polyglot_vtable        polyglot_PolyglotVtable_6392B8;
extern struct memory_buffers_vtable *polyglot_MemoryService_6CF62C;
extern struct insane_filio_vtable   *polyglot_FileService_6CF630;
extern struct polyglot_handle       *polyglot_DefaultHandle_6CF634;
extern struct lec_share             *polyglot_Share_6CF638;
extern void                         *polyglot_Config_6CF63C;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare module Init: keep the share pointer and register both services.
 * @param share LecShare dispatch table.
 * @param param Init-table parameter, the fallback configuration of Startup (0 here).
 * @return 0.
 */
int __cdecl polyglot_InitPolyglotModule_550D40(struct lec_share *share, void *param);

/**
 * @brief LecShare module Shutdown: unregister POLYGLOT, then LECMODULE.
 * @return Result of the second UnregisterService call.
 */
int polyglot_Shutdown_550D81(void);

/**
 * @brief LecShare module Startup: acquire the MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 (and a log line) if either service is missing.
 *
 * Quirk: both lookups run before either result is checked, so the service that was found stays acquired
 *        when the other one fails.
 */
int polyglot_Startup_550DA7(void);

/**
 * @brief LecShare module Cleanup: release the MEMORY and FILE services.
 * @return Result of the second ReleaseService call; the service pointers are not cleared.
 */
int polyglot_Cleanup_550E24(void);

/**
 * @brief Load a localization table from a file (POLYGLOT slot 0).
 * @param outHandle Receives the handle (NULL = default handle); set even if the open fails.
 * @param path KEY<TAB>VALUE text, CR LF lines; optional "RCNE" signature, then XOR 0xDD (docs/formats/tab.md).
 * @return 0 on success, 1 if an allocation, the open or the size query fails (the table is then empty).
 * @details VT (0x0B) in a value becomes LF; keys are upper-cased and sorted for bsearch.
 *
 * Guards: the buffer ends with two NULs, so a last line without CR LF ends there; a
 *        line without TAB is a key with an empty value; an empty file has no entries; rawData/strings/
 *        stringCount are zeroed before the open (the original leaves them uninitialised).
 * Original: Polyglot.c
 */
int __cdecl polyglot_Load_550E4D(struct polyglot_handle **outHandle, const char *path);

/**
 * @brief strchr variant: searching for the terminating NUL returns NULL.
 * @param str  String to search.
 * @param c    Character to find.
 * @return Pointer to the first match, or NULL.
 *
 * Original: Polyglot.c
 */
const char *__cdecl polyglot_FindChar_5510EE(const char *str, char c);

/**
 * @brief qsort/bsearch comparator: strcmp of the two char * keys the elements point to.
 * @param a Element of polyglot_handle.strings.
 * @param b Element of polyglot_handle.strings.
 * @return strcmp result.
 */
int __cdecl polyglot_CompareKeys_551124(const void *a, const void *b);

/**
 * @brief Free a string table (POLYGLOT slot 1): raw data, key array and handle, then clear *handlePtr.
 * @param handlePtr  Address of the handle pointer (NULL = default handle); nothing happens if it holds NULL.
 * @return handlePtr.
 *
 * Original: Polyglot.c
 */
struct polyglot_handle **__cdecl polyglot_Free_55113D(struct polyglot_handle **handlePtr);

/**
 * @brief Look up a localized string by "/KEY/fallback" key path (POLYGLOT slot 2).
 * @param handle String table (NULL = default).
 * @param keyPath "/KEY/fallback"; empty or not starting with '/' is returned unchanged.
 * @return NULL if keyPath is NULL. Mode 1: keyPath. Mode 2, no table or no data: the fallback (text
 *         after the 2nd '/', else keyPath). Mode 0: the value of the upper-cased key (first 99 chars),
 *         else the fallback; an empty value gives keyPath.
 *
 * Quirk: strncpy leaves the 100-byte key buffer unterminated for keys of 99 or more characters.
 */
const char *__cdecl polyglot_GetString_5511FD(struct polyglot_handle *handle, const char *keyPath);

/**
 * @brief Set the lookup mode of a table (POLYGLOT slot 3): 0 normal, 1 raw key, 2 fallback.
 * @param handle String table (NULL = default).
 * @param param Must be 1.
 * @param mode New mode, stored without a range check.
 * @return 0 on success, -1 if there is no table or param != 1.
 */
int __cdecl polyglot_SetMode_551354(struct polyglot_handle *handle, int param, int mode);

#ifdef __cplusplus
}
#endif
