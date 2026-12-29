#pragma once

/**
 * @file stdfile.h
 * @brief stdfile, the FILE service: the functions with which the game and the INSANE libraries use files.
 *
 * The module publishes one table of 13 functions as @c FILE=insane_stdfile. It lies on top of the FILIO chain, which it
 * looks up as @c FILIO.chainto at the start; in the game that is the cache. The first seven functions pass the call on
 * unchanged and keep the contract in filio.h. The other six are made of them: the size of a file, the test for its end,
 * lines, characters and formatted text.
 *
 * The module keeps no state for a file. docs/architecture/insane/filio.md describes it with the chain.
 */

#include "lecshare/types.h"
#include "insane/filio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief The table of the FILE service.
 *
 * It starts with the seven functions of a FILIO layer, in the order of @c insane_filio_vtable, so it can stand for the
 * table of a layer.
 */
struct stdfile_file_vtable {
    void  *(__cdecl *Open_51D360)        (const char *path, const char *mode);
    int    (__cdecl *Close_51D378)       (void *handle);
    int    (__cdecl *Read_51D38D)        (void *handle, void *buffer, int size);
    int    (__cdecl *Write_51D3A9)       (void *handle, void *buffer, unsigned int size);
    int    (__cdecl *Tell_51D3C5)        (void *handle);
    int    (__cdecl *Seek_51D3DA)        (void *handle, int offset, int origin);
    int(__cdecl *Flush_51D3F6)(void *handle);
    int    (__cdecl *GetSizeViaTell_51D40B)(void *handle);
    int    (__cdecl *ReadLine_51D467)    (void *handle, char *buf, int maxLen);
    int    (__cdecl *Eof_51D4E2)         (void *handle);
    int           (*Printf_51D50C)       (void *handle, char *format, ...);
    int    (__cdecl *GetChar_51D56D)     (void *handle);
    int    (__cdecl *PutChar_51D5AD)     (void *handle, unsigned char ch);
};

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the services @c LECMODULE=insane_stdfile and @c FILE=insane_stdfile.
 * @param share Service table of lecshare.
 * @param param Text that names the next layer, such as "FILIO=insane_cache"; stays in use.
 * @return 0.
 */
int __cdecl stdfile_InitStdfileModule_51D2A0(struct lec_share *share, void *param);

/**
 * @brief Unregisters both services.
 * @return Result of the last call; nothing uses it.
 */
int stdfile_Shutdown_51D2E1(void);

/**
 * @brief Looks up the next layer, @c FILIO.chainto.
 * @return 0, or -1 when there is none.
 */
int stdfile_Startup_51D307(void);

/**
 * @brief Releases the next layer.
 * @return Result of the release; nothing uses it.
 */
int stdfile_Cleanup_51D349(void);

/* --- Passed on to the FILIO layer below: see insane_filio_vtable --- */

/** @brief Opens a file. */
void *__cdecl stdfile_Open_51D360(const char *path, const char *mode);
/** @brief Closes a file. */
int   __cdecl stdfile_Close_51D378(void *handle);
/** @brief Reads bytes. */
int   __cdecl stdfile_Read_51D38D(void *handle, void *buffer, int size);
/** @brief Writes bytes. */
int   __cdecl stdfile_Write_51D3A9(void *handle, void *buffer, unsigned int size);
/** @brief Gives the position. */
int   __cdecl stdfile_Tell_51D3C5(void *handle);
/** @brief Moves the position. */
int   __cdecl stdfile_Seek_51D3DA(void *handle, int offset, int origin);
/** @brief Writes buffered data to the file. */
int __cdecl stdfile_Flush_51D3F6(void *handle);

/* --- Functions of stdfile itself --- */

/**
 * @brief Gives the size of a file. The position stays.
 * @param handle Handle from Open.
 * @return Size in bytes; 0 also when the layer below cannot tell or move the position.
 */
int __cdecl stdfile_GetSizeViaTell_51D40B(void *handle);

/**
 * @brief Reads one line, with its line feed, and ends it with 0.
 * @param handle Handle from Open.
 * @param buf Destination of @p maxLen bytes.
 * @param maxLen Size of @p buf; 0 or less reads and writes nothing.
 * @return @p buf cast to @c int; 0 when the file ends or cannot be read before the first byte, then @p buf is not
 *         changed unless @p maxLen is 1.
 * @details Guard: a line of @p maxLen bytes or more is cut to @p maxLen - 1 bytes. The rest of it, up to and including
 *          its line feed, is read and dropped.
 */
int __cdecl stdfile_ReadLine_51D467(void *handle, char *buf, int maxLen);

/**
 * @brief Tells whether the position is at the end of a file or past it. The position stays.
 * @param handle Handle from Open.
 * @return 1 at the end, also of an empty file, and when the position or the size is not known; otherwise 0.
 */
int __cdecl stdfile_Eof_51D4E2(void *handle);

/**
 * @brief Writes formatted text of any length, up to its first 0.
 * @param handle Handle from Open.
 * @param format Format as for @c printf.
 * @return Result of Write: the number of bytes written. 0 when the text cannot be formatted or there is no memory for
 *         it; then nothing is written.
 */
int stdfile_Printf_51D50C(void *handle, char *format, ...);

/**
 * @brief Reads one byte.
 * @param handle Handle from Open.
 * @return The byte, 0 to 255; -1 at the end of the file or on an error.
 */
int __cdecl stdfile_GetChar_51D56D(void *handle);

/**
 * @brief Writes one byte.
 * @param handle Handle from Open.
 * @param ch The byte.
 * @return @p ch, or -1 when it was not written.
 */
int __cdecl stdfile_PutChar_51D5AD(void *handle, unsigned char ch);

/* ------------------------------------------------------------------ */
/*  Module vtables + state globals                                     */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable     stdfile_ModuleVtable_634168;
extern struct stdfile_file_vtable   stdfile_FileVtable_634178;

extern struct lec_share            *stdfile_Share_6B898C;
extern struct insane_filio_vtable  *stdfile_FilioService_6B8990;
extern void                        *stdfile_Config_6B8994;

/**
 * @brief The FILE service of the game. The interface table of the game sets it to @ref stdfile_FileVtable_634178
 *        (@c FILE.app); NULL until then.
 */
extern struct stdfile_file_vtable  *insane_File_708644;

#ifdef __cplusplus
}
#endif
