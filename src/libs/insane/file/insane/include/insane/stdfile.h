#pragma once

/**
 * @file stdfile.h
 * @brief INSANE StdFile module -- top-level @c FILE=insane_stdfile
 *        facade. The vtable is bound to @c insane_File_708644, which 46
 *        functions of the executable use (SLB / script loaders, config and
 *        text parsers).
 *
 * Thin facade over the FILIO service resolved as @c FILIO.chainto in Startup
 * (the init table gives the chain selector @c "FILIO=insane_cache", so the
 * stack is FILE -> cache -> bundle -> stdio). Seven slots forward to FILIO
 * unchanged (Open, Close, Read, Write, Tell, Seek, GetSize); six are added by
 * this module:
 *
 *   - @c GetSizeViaTell -- Tell + Seek(END) + Tell + Seek(saved position).
 *     The FILIO slot +0x18 is GetSize in cache / bundle / zfilio and Flush in
 *     stdio, so sizes are measured with cursor arithmetic instead; the
 *     executable calls @c GetSizeViaTell and never the @c GetSize slot.
 *   - @c ReadLine      -- GetChar loop, at most maxLen bytes, stops after a
 *                         line feed; terminated with 0 only after a line feed
 *                         that leaves room and after the end of file.
 *   - @c Eof           -- Tell >= GetSizeViaTell.
 *   - @c Printf        -- vsprintf into a 500-byte stack buffer, then FILIO
 *                         Write.
 *   - @c GetChar       -- 1-byte Read, 0-255 or -1.
 *   - @c PutChar       -- 1-byte Write, returns the byte or -1.
 *
 * The module keeps no state beyond the cached service pointers and allocates
 * nothing per file; it registers no debug service and does not use
 * @c MEMORY.buffers.
 *
 * Namespace prefix: stdfile_
 * Original source file: not recorded.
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
 * @brief 13-slot service vtable published as @c FILE=insane_stdfile.
 *        52 bytes on Win32.
 *
 * Original: stdfile_file_vtable (typelib index 222).
 */
struct stdfile_file_vtable {
    void  *(__cdecl *Open_51D360)        (const char *path, const char *mode);
    int    (__cdecl *Close_51D378)       (void *handle);
    int    (__cdecl *Read_51D38D)        (void *handle, void *buffer, int size);
    int    (__cdecl *Write_51D3A9)       (void *handle, void *buffer, unsigned int size);
    int    (__cdecl *Tell_51D3C5)        (void *handle);
    int    (__cdecl *Seek_51D3DA)        (void *handle, int offset, int origin);
    int    (__cdecl *GetSize_51D3F6)     (void *handle);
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
 * @brief Module Init -- register @c LECMODULE=insane_stdfile and @c FILE=insane_stdfile.
 * @return Always 0.
 */
int __cdecl stdfile_InitStdfileModule_51D2A0(struct lec_share *share, void *param);

/**
 * @brief Unregister both services.
 */
int stdfile_Shutdown_51D2E1(void);

/**
 * @brief Resolve @c FILIO.chainto.
 * @return 0 on success, -1 if FILIO unavailable.
 * @details No Memory / Debug dependencies.
 */
int stdfile_Startup_51D307(void);

/**
 * @brief Release FILIO service.
 */
int stdfile_Cleanup_51D349(void);

/* --- Pass-through slots --- */

/** @brief Open a file through the FILIO service (pass-through). */
void *__cdecl stdfile_Open_51D360(const char *path, const char *mode);
/** @brief Close a file handle through the FILIO service (pass-through). */
int   __cdecl stdfile_Close_51D378(void *handle);
/** @brief Read from a file through the FILIO service (pass-through). */
int   __cdecl stdfile_Read_51D38D(void *handle, void *buffer, int size);
/** @brief Write to a file through the FILIO service (pass-through). */
int   __cdecl stdfile_Write_51D3A9(void *handle, void *buffer, unsigned int size);
/** @brief Current file position through the FILIO service (pass-through). */
int   __cdecl stdfile_Tell_51D3C5(void *handle);
/** @brief Seek in a file through the FILIO service (pass-through). */
int   __cdecl stdfile_Seek_51D3DA(void *handle, int offset, int origin);
/** @brief File size, measured with Tell / Seek on the FILIO service (the GetSize slot is not used). */
int   __cdecl stdfile_GetSize_51D3F6(void *handle);

/* --- Value-add slots --- */

/**
 * @brief File size measured with Tell + Seek(END) + Tell + Seek(saved position); the position is
 *        unchanged and the results of the two Seek calls are ignored.
 * @details Does not use the FILIO @c GetSize slot.
 */
int __cdecl stdfile_GetSizeViaTell_51D40B(void *handle);

/**
 * @brief Read one line with GetChar, at most @p maxLen bytes (not maxLen - 1).
 * @details A line feed stays in @p buf. @p buf is terminated with 0 only after a line feed that leaves
 *          room (i + 1 < maxLen) and after the end of file when something was read; a full buffer, or a
 *          line feed in the last position, leaves it unterminated. @p maxLen <= 0 writes nothing.
 *          Returns @p buf cast to @c int, or 0 at the end of file with no data (a read error looks the
 *          same).
 */
int __cdecl stdfile_ReadLine_51D467(void *handle, char *buf, int maxLen);

/**
 * @brief 1 when Tell >= GetSizeViaTell (position at or beyond the end, no failed read needed), else 0.
 * @details Position unchanged.
 */
int __cdecl stdfile_Eof_51D4E2(void *handle);

/**
 * @brief vsprintf into a 500-byte stack buffer without a length limit, then FILIO Write(handle, buffer,
 *        strlen).
 * @details Returns the Write result.
 */
int stdfile_Printf_51D50C(void *handle, char *format, ...);

/**
 * @brief Read one byte via FILIO Read(1) into an uninitialised 4-byte local and return its low byte.
 * @return 0..255, or -1 when Read returned 0.
 */
int __cdecl stdfile_GetChar_51D56D(void *handle);

/**
 * @brief Write one byte via FILIO Write(1) from the argument slot.
 * @return The byte (0..255), or -1 when Write returned 0.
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
 * @brief Application-wide @c FILE service pointer. The executable binds it to
 *        @ref stdfile_FileVtable_634178 through the @c "FILE.app" entry of
 *        its interface table (LecShare BatchSubscribe). The port defines the
 *        symbol (NULL until bound); tests may assign it directly.
 *
 * Original: insane_File (0x708644).
 */
extern struct stdfile_file_vtable  *insane_File_708644;

#ifdef __cplusplus
}
#endif
