/**
 * @file insane_stdfile.c
 * @brief stdfile, the FILE service of the game on top of the FILIO chain (stdfile.h).
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "insane/stdfile.h"
#include "internal/insane_stdfile_internal.h"

/* ------------------------------------------------------------------ */
/*  Names of the services                                              */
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

/** The four functions of the module. */
struct lec_module_vtable stdfile_ModuleVtable_634168 = {
    &stdfile_InitStdfileModule_51D2A0,
    &stdfile_Shutdown_51D2E1,
    &stdfile_Startup_51D307,
    (void (__cdecl *)(void))&stdfile_Cleanup_51D349
};

/** The table of the FILE service. */
struct stdfile_file_vtable stdfile_FileVtable_634178 = {
    &stdfile_Open_51D360,     &stdfile_Close_51D378, &stdfile_Read_51D38D,   &stdfile_Write_51D3A9,
    &stdfile_Tell_51D3C5,     &stdfile_Seek_51D3DA,  &stdfile_Flush_51D3F6,  &stdfile_GetSizeViaTell_51D40B,
    &stdfile_ReadLine_51D467, &stdfile_Eof_51D4E2,   &stdfile_Printf_51D50C, &stdfile_GetChar_51D56D,
    &stdfile_PutChar_51D5AD};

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
/*  Functions passed on to the FILIO layer below                       */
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

int __cdecl stdfile_Flush_51D3F6(void *handle)
{
    return stdfile_FilioService_6B8990->Flush(handle);
}

/* ------------------------------------------------------------------ */
/*  Functions of stdfile itself                                        */
/* ------------------------------------------------------------------ */

int __cdecl stdfile_GetSizeViaTell_51D40B(void *handle)
{
    int savedPos;
    int size;

    savedPos = stdfile_FilioService_6B8990->Tell(handle);

    /* Guard: without a position to go back to, the file is not moved. */
    if (savedPos < 0)
    {
        return 0;
    }

    size = -1;

    /* Guard: the size is 0 when a call fails, also the last one: a caller could not read the file from its position. */
    if (stdfile_FilioService_6B8990->Seek(handle, 0, SEEK_END) >= 0)
    {
        size = stdfile_FilioService_6B8990->Tell(handle);
    }

    if (stdfile_FilioService_6B8990->Seek(handle, savedPos, SEEK_SET) < 0 || size < 0)
    {
        return 0;
    }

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

int __cdecl stdfile_Eof_51D4E2(void *handle)
{
    int pos;

    pos = stdfile_Tell_51D3C5(handle);

    /* Guard: an unknown position counts as the end, so that a loop up to the end stops. */
    return pos < 0 || pos >= stdfile_GetSizeViaTell_51D40B(handle);
}

int stdfile_Printf_51D50C(void *handle, char *format, ...)
{
    va_list args;
    char buffer[500];
    char *text;
    int length;
    int result;

    va_start(args, format);
    length = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    /* Guard: a text that cannot be formatted is not written. */
    if (length < 0)
    {
        return 0;
    }

    text = buffer;

    /* Guard: a text that does not fit the buffer gets a memory block. Without memory nothing is written. */
    if (length >= (int)sizeof(buffer))
    {
        text = (char *)malloc((size_t)length + 1);

        if (text == NULL)
        {
            return 0;
        }

        va_start(args, format);
        vsnprintf(text, (size_t)length + 1, format, args);
        va_end(args);
    }

    /* The text ends at its first 0, which %c can put into it. */
    result = stdfile_FilioService_6B8990->Write(handle, text, (unsigned int)strlen(text));

    if (text != buffer)
    {
        free(text);
    }

    return result;
}

int __cdecl stdfile_GetChar_51D56D(void *handle)
{
    unsigned char readByte;

    /* Guard: a negative result is a failed read, not a byte. */
    if (stdfile_FilioService_6B8990->Read(handle, &readByte, 1) > 0)
    {
        return readByte;
    }

    return -1;
}

int __cdecl stdfile_PutChar_51D5AD(void *handle, unsigned char ch)
{
    /* Guard: a negative result is a failed write. */
    if (stdfile_FilioService_6B8990->Write(handle, &ch, 1) > 0)
    {
        return ch;
    }

    return -1;
}
