/**
 * @file insane_stdfile.c
 * @brief INSANE StdFile module -- top-level @c FILE=insane_stdfile
 *        facade. Registers @c LECMODULE=insane_stdfile and
 *        @c FILE=insane_stdfile and publishes the vtable that
 *        @c insane_File_708644 is bound to.
 *
 * Behaviour kept from the binary:
 *   - @c stdfile_Printf formats with vsprintf into a 500-byte stack buffer,
 *     no length limit.
 *   - @c stdfile_ReadLine stores at most maxLen bytes and terminates the
 *     buffer only after a line feed that leaves room and after the end of
 *     file; it returns the buf pointer cast to int, or 0 at the end of file
 *     with no data.
 *   - @c stdfile_GetSizeViaTell measures the size with Tell / Seek on the
 *     FILIO service and restores the position; the FILIO GetSize slot is not
 *     used.
 *   - Two copies of each service-name literal in the binary (0x6341AC /
 *     0x6341F0 and 0x6341C8 / 0x6341DC) are one buffer here.
 *   - The @c insane_File_708644 global lives at 0x708644 in the binary, far
 *     from this module; the port defines it here, NULL until bound.
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "insane/stdfile.h"
#include "internal/insane_stdfile_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_STDFILE[] = "LECMODULE=insane_stdfile";
static char FILE_INSANE_STDFILE[]      = "FILE=insane_stdfile";

static char FILIO_CHAINTO[]            = "FILIO.chainto";

static const char STDFILE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] =
    "StdFile Module: Cannot allocate filio services.";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct lec_share            *stdfile_Share_6B898C;
struct insane_filio_vtable  *stdfile_FilioService_6B8990;
void                        *stdfile_Config_6B8994;

/** The application-wide FILE service pointer; NULL until it is bound to
 *  @ref stdfile_FileVtable_634178. */
struct stdfile_file_vtable  *insane_File_708644;

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/** Original: stdfile_ModuleVtable (0x634168). */
struct lec_module_vtable stdfile_ModuleVtable_634168 = {
    &stdfile_InitStdfileModule_51D2A0,
    &stdfile_Shutdown_51D2E1,
    &stdfile_Startup_51D307,
    (void (__cdecl *)(void))&stdfile_Cleanup_51D349
};

/** Original: stdfile_FileVtable (0x634178). 13 slots. */
struct stdfile_file_vtable stdfile_FileVtable_634178 = {
    &stdfile_Open_51D360,
    &stdfile_Close_51D378,
    &stdfile_Read_51D38D,
    &stdfile_Write_51D3A9,
    &stdfile_Tell_51D3C5,
    &stdfile_Seek_51D3DA,
    &stdfile_GetSize_51D3F6,
    &stdfile_GetSizeViaTell_51D40B,
    &stdfile_ReadLine_51D467,
    &stdfile_Eof_51D4E2,
    &stdfile_Printf_51D50C,
    &stdfile_GetChar_51D56D,
    &stdfile_PutChar_51D5AD
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl stdfile_InitStdfileModule_51D2A0(struct lec_share *share, void *param) {
    stdfile_Share_6B898C = share;
    stdfile_Config_6B8994 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_STDFILE, &stdfile_ModuleVtable_634168);
    stdfile_Share_6B898C->RegisterService_50BB16(FILE_INSANE_STDFILE, &stdfile_FileVtable_634178);
    return 0;
}

int stdfile_Shutdown_51D2E1(void) {
    stdfile_Share_6B898C->UnregisterService_50BBDE(FILE_INSANE_STDFILE);
    return stdfile_Share_6B898C->UnregisterService_50BBDE(LECMODULE_INSANE_STDFILE);
}

int stdfile_Startup_51D307(void) {
    stdfile_FilioService_6B8990 = (struct insane_filio_vtable *)
        stdfile_Share_6B898C->GetService_50BC78(FILIO_CHAINTO, stdfile_Config_6B8994);
    if (stdfile_FilioService_6B8990) {
        return 0;
    }
    stdfile_Share_6B898C->Printf_50C66C(STDFILE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
    return -1;
}

int stdfile_Cleanup_51D349(void) {
    return stdfile_Share_6B898C->ReleaseService_50BDBD(stdfile_FilioService_6B8990);
}

/* ------------------------------------------------------------------ */
/*  Pass-through slots.                                                */
/* ------------------------------------------------------------------ */

void *__cdecl stdfile_Open_51D360(const char *path, const char *mode) {
    return stdfile_FilioService_6B8990->Open(path, mode);
}

int __cdecl stdfile_Close_51D378(void *handle) {
    return stdfile_FilioService_6B8990->Close(handle);
}

int __cdecl stdfile_Read_51D38D(void *handle, void *buffer, int size) {
    return stdfile_FilioService_6B8990->Read(handle, buffer, size);
}

int __cdecl stdfile_Write_51D3A9(void *handle, void *buffer, unsigned int size) {
    return (int)stdfile_FilioService_6B8990->Write(handle, buffer, size);
}

int __cdecl stdfile_Tell_51D3C5(void *handle) {
    return stdfile_FilioService_6B8990->Tell(handle);
}

int __cdecl stdfile_Seek_51D3DA(void *handle, int offset, int origin) {
    return stdfile_FilioService_6B8990->Seek(handle, offset, origin);
}

int __cdecl stdfile_GetSize_51D3F6(void *handle) {
    return stdfile_FilioService_6B8990->GetSize(handle);
}

/* ------------------------------------------------------------------ */
/*  Value-add slots.                                                   */
/* ------------------------------------------------------------------ */

int __cdecl stdfile_GetSizeViaTell_51D40B(void *handle) {
    int savedPos;
    int size;

    savedPos = stdfile_FilioService_6B8990->Tell(handle);
    stdfile_FilioService_6B8990->Seek(handle, 0, 2);
    size = stdfile_FilioService_6B8990->Tell(handle);
    stdfile_FilioService_6B8990->Seek(handle, savedPos, 0);
    return size;
}

int __cdecl stdfile_ReadLine_51D467(void *handle, char *buf, int maxLen) {
    int i;
    int ch;

    /* Guard: at most maxLen - 1 bytes are stored, so the buffer always ends
     * with 0; the rest of a longer line, up to and including its line feed,
     * is read and dropped, so the next call starts at the next line. */
    for (i = 0; i < maxLen - 1; ++i)
    {
        ch = stdfile_GetChar_51D56D(handle);
        if (ch == -1) {
            if (!i) {
                return 0;
            }
            buf[i] = 0;
            return (int)(intptr_t)buf;
        }
        buf[i] = (char)ch;
        if (ch == '\n')
        {
            buf[i + 1] = 0;
            return (int)(intptr_t)buf;
        }
    }
    if (maxLen > 0)
    {
        buf[i] = 0;
        ch = stdfile_GetChar_51D56D(handle);
        if (ch == -1 && !i)
        {
            return 0;
        }
        while (ch != -1 && ch != '\n')
        {
            ch = stdfile_GetChar_51D56D(handle);
        }
    }
    return (int)(intptr_t)buf;
}

int __cdecl stdfile_Eof_51D4E2(void *handle) {
    int pos;
    pos = stdfile_Tell_51D3C5(handle);
    return pos >= stdfile_GetSizeViaTell_51D40B(handle);
}

int stdfile_Printf_51D50C(void *handle, char *format, ...) {
    va_list args;
    char    buffer[500];
    size_t  len;
    int     result;

    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    len = strlen(buffer);
    result = (int)stdfile_FilioService_6B8990->Write(handle, buffer, (unsigned int)len);
    return result;
}

int __cdecl stdfile_GetChar_51D56D(void *handle) {
    int readByte = 0;   /* uninitialised 4-byte local in the binary; only the low byte is written */
    if (stdfile_FilioService_6B8990->Read(handle, &readByte, 1)) {
        return readByte & 0xFF;
    }
    return -1;
}

int __cdecl stdfile_PutChar_51D5AD(void *handle, unsigned char ch) {
    if (stdfile_FilioService_6B8990->Write(handle, &ch, 1)) {
        return (int)ch;
    }
    return -1;
}
