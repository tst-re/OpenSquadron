#pragma once

/**
 * @file directory.h
 * @brief INSANE Directory module -- virtual directory operations
 *        over a configurable @c FILE.io service + raw Win32 / CRT
 *        filesystem calls.
 *
 * Registers @c LECMODULE=insane_directory + @c DIRECTORY=insane_directory.
 * The published vtable is 9 slots, 36 bytes: 8 function pointers
 * plus one reserved NULL slot. Binding to @c insane_Directory_708604
 * happens at runtime via LecShare @c BatchSubscribe (the pointer
 * lives in zero-initialised storage, so it starts as @c NULL).
 *
 * Dependencies:
 *   - @c FILE.io  -- top-level FILE service (5.6 StdFile publishes
 *                   @c FILE=insane_stdfile; config maps @c FILE.io
 *                   to it)
 *   - Win32 @c FindFirstFileA / @c FindNextFileA / @c GetDriveTypeA
 *   - CRT @c _chdrive / @c _getdrive / @c _getcwd / @c rename /
 *         @c remove
 *
 * No Memory / Debug / state -- simplest module alongside StdFile.
 *
 * Namespace prefix: directory_
 * Original source file: directory.c
 */

#include "lecshare/types.h"
#include "insane/filio.h"

#ifdef __cplusplus
extern "C" {
#endif

#include <windef.h>  /* BOOL, LPCSTR */

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 30-byte drive entry produced by @ref directory_ListDrives_5210A1.
 *        @c letter is the uppercase drive letter (e.g. @c 'C'),
 *        @c colon is always @c ':', @c name is reserved (unused
 *        by shipped code, left empty).
 *
 * Original: directory_drive_entry (typelib index 231).
 */
struct directory_drive_entry {
    char letter;
    char colon;
    char name[28];
};

/**
 * @brief 9-slot @c DIRECTORY=insane_directory service vtable (36 B).
 *        Slot 7 @c Delete_520C76 is the module function
 *        directory_Delete_520C76 (a wrapper over the CRT @c remove);
 *        slot 8 @c reserved is always NULL in shipped code.
 *
 * Original: directory_vtable (typelib index 230). The decompiler fix D1 applied
 * during 5.7 recon retyped slots 2-4 from the pre-5.7 speculative
 * names (@c ChDir / @c MakePath / @c CreateDir) to the actual
 * semantics (@c GetParentDir / @c ResolvePath / @c ListDrives) and
 * the slot-8 @c EnumDrives_MkDir slot to @c reserved.
 */
struct directory_vtable {
    int  (__cdecl *FindFiles_520C87)   (const char *basePath, void *outList, int maxEntries,
                                         const char *pattern, char flags);
    BOOL (__cdecl *GetCwd_520DF7)      (char *buffer, int bufSize);
    int  (__cdecl *GetParentDir_520E7D)(char *outBuffer, char *path);
    int  (__cdecl *ResolvePath_520F09) (char *outPath, char *basePath, char *relativePath, int bufSize);
    int  (__cdecl *ListDrives_5210A1)  (struct directory_drive_entry *outList, int maxEntries);
    BOOL (__cdecl *FileExists_520C39)  (LPCSTR path);
    int  (__cdecl *Rename_520C61)      (char *oldFilename, char *newFilename);
    int  (__cdecl *Delete_520C76)      (const char *path);
    void *reserved;                                           /* slot 8, NULL */
};

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init -- register @c LECMODULE=insane_directory and @c DIRECTORY=insane_directory.
 * @return Always 0.
 */
int __cdecl directory_InitDirectoryModule_520B50(struct lec_share *share, void *param);

/**
 * @brief Unregister both services.
 */
int directory_Shutdown_520B91(void);

/**
 * @brief Resolve @c FILE.io (top-level FILE service).
 * @return 0 on success, -1 on miss.
 * @details Prints error diagnostic if unavailable.
 */
int directory_Startup_520BB7(void);

/**
 * @brief Release @c FILE service.
 */
int directory_Cleanup_520BF9(void);

/**
 * @brief Change current drive via CRT @c _chdrive.
 * @param drive Drive number (1=A, 2=B, 3=C, ...).
 * @param outResult Pointer to int; writes @c 1 on entry (not a status -- pre-call assignment, preserved
 *       verbatim from the binary).
 * @return @c _chdrive result (0=success, -1=fail).
 * @details Internal helper; NOT part of the public vtable.
 *
 * Original: directory.c
 */
int __cdecl directory_SetDrive_520C10(int drive, int *outResult);

/**
 * @brief Get current drive via CRT @c _getdrive.
 * @details Internal helper; NOT part of the public vtable.
 */
int __cdecl directory_GetDrive_520C2A(int *outDrive);

/**
 * @brief Check whether a file exists by opening it with @c FindFirstFileA.
 *
 * Quirk: the @c HANDLE returned by @c FindFirstFileA is NEVER closed via @c FindClose -- this is a real
 *        handle leak in the original binary. Preserved verbatim. Observable only at very high call
 *        frequency.
 */
BOOL __cdecl directory_FileExists_520C39(LPCSTR path);

/**
 * @brief CRT @c rename wrapper.
 */
int __cdecl directory_Rename_520C61(char *oldFilename, char *newFilename);

/** @brief Delete a file (DIRECTORY slot 7): calls the CRT @c remove. */
int __cdecl directory_Delete_520C76(const char *path);

/**
 * @brief Enumerate files / directories under @p basePath matching @p pattern.
 * @details Two passes: directories first (if @p flags bit 0 is clear) then files (if bit 1 clear).
 *          Skips entries starting with @c '.'. 64 bytes per entry in @p outList.
 *
 * Quirk: each pass opens a @c HANDLE via @c FindFirstFileA but never calls @c FindClose -- two handle
 *        leaks per call, preserved verbatim.
 */
int __cdecl directory_FindFiles_520C87(const char *basePath, void *outList, int maxEntries,
                                        const char *pattern, char flags);

/**
 * @brief Get cwd with @c '\\' appended when the path does not already end in @c ':' / @c '\\' / @c '/'.
 * @return 0 on success (@c _getcwd succeeded), 1 on failure.
 */
BOOL __cdecl directory_GetCwd_520DF7(char *buffer, int bufSize);

/**
 * @brief Strip the last path component of @p path into @p outBuffer.
 * @return 0 on success, -1 on invalid shape.
 * @details Requires @p path length >= 3 and ending in @c '\\'.
 */
int __cdecl directory_GetParentDir_520E7D(char *outBuffer, char *path);

/**
 * @brief Resolve @p relativePath against @p basePath into @p outPath (bufSize).
 * @return Always 0.
 * @details Handles @c "X:" drive-letter prefixes (uses @c SetDrive round-trip to pick up the target
 *          drive's cwd), @c '\\' root, @c ".." parent, @c "." identity, and normal @c "component"
 *          concatenation.
 */
int __cdecl directory_ResolvePath_520F09(char *outPath, char *basePath, char *relativePath, int bufSize);

/**
 * @brief Enumerate available drive letters @c A..@c Z, keeping those where @c GetDriveTypeA returns @c
 *        FIXED (3), @c REMOTE (4), @c CDROM (5), or @c REMOVABLE (2).
 * @return Count of drives written into @p outList.
 */
int __cdecl directory_ListDrives_5210A1(struct directory_drive_entry *outList, int maxEntries);

/* ------------------------------------------------------------------ */
/*  Module vtables + state globals                                     */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable    directory_ModuleVtable_635040;
extern struct directory_vtable     directory_DirectoryVtable_635050;

extern struct insane_filio_vtable *directory_FileService_6B90C8;
extern struct lec_share           *directory_Share_6B90CC;
extern void                       *directory_Config_6B90D0;

/** @brief Single-character path separator ("\\"). The decompiler mis-recovered
 *         as empty string pre-5.7 D2 fix; now correctly typed as
 *         char[2] = "\\".
 *  Original: directory_asc (directory.c @ 0x635128) */
extern char directory_asc_635128[2];

/** @brief Second copy of the path separator -- MSVC 6 per-function
 *         literal pool. Used by @c ResolvePath; the @c GetCwd copy
 *         lives at @ref directory_asc_635128.
 *  Original: directory_asc (directory.c @ 0x63512C) */
extern char directory_asc_63512C[2];

/**
 * @brief Canonical application-wide DIRECTORY service pointer.
 *        Bound at runtime via LecShare @c BatchSubscribe against
 *        the @c "DIRECTORY.app" alias in @c lec_ModuleInitTable.
 *        Consumed by ~20+ callsites (SWE / GUI directory-picker,
 *        resource manager, save-game locator).
 *
 * Initial value: @c NULL (address 0x708604 lies past the raw end of the
 * .data section, so it is zero-initialised). Tests assign a real vtable
 * before calling.
 *
 * Original: insane_Directory (lec.c @ 0x708604).
 */
extern struct directory_vtable *insane_Directory_708604;

#ifdef __cplusplus
}
#endif
