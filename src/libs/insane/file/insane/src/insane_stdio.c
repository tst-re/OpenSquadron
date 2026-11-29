/**
 * @file insane_stdio.c
 * @brief INSANE stdio module (STDIO.C): C runtime FILE wrappers behind the
 *        FILIO=insane_stdio service.
 *
 * Init registers two services: LECMODULE=insane_stdio (lifecycle vtable) and
 * FILIO=insane_stdio (Open, Close, Read, Write, Tell, Seek, Flush over FILE
 * handles). Startup and Cleanup do nothing; Shutdown unregisters both.
 *
 * Notes:
 *   - The binary holds each service name twice (0x634FE4 / 0x635024 for
 *     LECMODULE, 0x634FFC / 0x635010 for FILIO); one writable buffer per name
 *     is used here, because RegisterService trims whitespace in place.
 *   - stdio_ModuleVtable_634FB8.Init is stdio_InitStdioModule_520A20, the same
 *     function that is the Init slot of bundle_ModuleVtable_634840.
 *   - stdio_Open_520A93 calls remove(path) before fopen when the first
 *     character of the mode is 'w'.
 *   - Read and Write call fread / fwrite with an element size of 1.
 */

#include <stdio.h>
#include <string.h>

#include "insane/stdio.h"
#include "internal/insane_stdio_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

/* The binary has two copies of each name at 0x634FE4/0x635024
 * (LECMODULE=insane_stdio) and 0x634FFC/0x635010 (FILIO=insane_stdio),
 * emitted by MSVC 6's per-function literal pool. Folded into one
 * writable buffer each; @c lec_RegisterService_50BB16 trims whitespace
 * in place and would fault on read-only storage. */
static char LECMODULE_INSANE_STDIO[] = "LECMODULE=insane_stdio";
static char FILIO_INSANE_STDIO[]     = "FILIO=insane_stdio";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

/**
 * Original: stdio_Share (STDIO.C @ 0x6B90C0).
 * Cached @c lec_share* from the last Init call.
 */
struct lec_share *stdio_Share_6B90C0;

/**
 * Original: stdio_Config (STDIO.C @ 0x6B90C4).
 * Cached Init @p param; never read back.
 */
void *stdio_Config_6B90C4;

/**
 * Original: stdio_ModuleVtable (STDIO.C @ 0x634FB8).
 *
 * Init slot points at @c &stdio_InitStdioModule_520A20 -- see the
 * module-file header block for the shared-with-bundle quirk.
 */
struct lec_module_vtable stdio_ModuleVtable_634FB8 = {
    /* Init     */ &stdio_InitStdioModule_520A20,
    /* Shutdown */ &stdio_Shutdown_520A61,
    /* Startup  */ &stdio_Startup_520A87,
    /* Cleanup  */ &stdio_Cleanup_520A8E
};

/**
 * Original: stdio_FilioVtable (STDIO.C @ 0x634FC8).
 *
 * Typed @c FILE*-handle vtable. ABI-compatible with the generic
 * @ref insane_filio_vtable (both are seven 4-byte function pointers on
 * Win32); a consumer that takes the pointer through
 * @c GetService("FILIO=insane_stdio") may reinterpret it as the
 * generic type.
 */
struct stdio_filio_vtable stdio_FilioVtable_634FC8 = {
    &stdio_Open_520A93,
    &stdio_Close_520ABF,
    &stdio_Read_520AD0,
    &stdio_Write_520AEB,
    &stdio_Tell_520B06,
    &stdio_Seek_520B17,
    &stdio_Flush_520B30
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl stdio_InitStdioModule_520A20(struct lec_share *share, void *param) {
    stdio_Share_6B90C0 = share;
    stdio_Config_6B90C4 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_STDIO,
                                  &stdio_ModuleVtable_634FB8);
    stdio_Share_6B90C0->RegisterService_50BB16(FILIO_INSANE_STDIO,
                                               &stdio_FilioVtable_634FC8);
    return 0;
}

int stdio_Shutdown_520A61(void) {
    stdio_Share_6B90C0->UnregisterService_50BBDE(FILIO_INSANE_STDIO);
    return stdio_Share_6B90C0->UnregisterService_50BBDE(LECMODULE_INSANE_STDIO);
}

int stdio_Startup_520A87(void) {
    return 0;
}

void stdio_Cleanup_520A8E(void) {
    /* no-op in the binary */
}

/* ------------------------------------------------------------------ */
/*  FILIO vtable slots.                                                */
/* ------------------------------------------------------------------ */

FILE *__cdecl stdio_Open_520A93(char *path, char *mode) {
    if (*mode == 'w') {
        remove(path);
    }
    return fopen(path, mode);
}

int __cdecl stdio_Close_520ABF(FILE *stream) {
    return fclose(stream);
}

size_t __cdecl stdio_Read_520AD0(FILE *stream, void *buffer, size_t size) {
    return fread(buffer, 1u, size, stream);
}

size_t __cdecl stdio_Write_520AEB(FILE *stream, void *buffer, size_t size) {
    return fwrite(buffer, 1u, size, stream);
}

int __cdecl stdio_Tell_520B06(FILE *stream) {
    return ftell(stream);
}

int __cdecl stdio_Seek_520B17(FILE *stream, int offset, int origin) {
    return fseek(stream, offset, origin);
}

int __cdecl stdio_Flush_520B30(FILE *stream) {
    return fflush(stream);
}
