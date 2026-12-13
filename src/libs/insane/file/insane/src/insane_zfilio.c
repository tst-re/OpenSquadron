/**
 * @file insane_zfilio.c
 * @brief INSANE ZFilio module -- transparent zlib decompression FILIO
 *        layer. Registers @c LECMODULE=insane_zfilio +
 *        @c FILIO=insane_zfilio.
 *
 * Original source file: zfilio.c (alloc-site literal
 * "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\zfilio\\zfilio.c"
 * confirms).
 *
 * Faithful-port quirks preserved verbatim:
 *   - MSVC 6 per-function literal pool: 2x "LECMODULE=insane_zfilio"
 *     (0x6345A0, 0x634600), 3x "FILIO=insane_zfilio" in module
 *     (0x6345B8, 0x6345EC) + 1 in lec_ModuleInitTable (0x60D7B4),
 *     3x "zfilio.c" alloc-site (0x6346A8, 0x6346F8, 0x634730).
 *     Folded in port.
 *   - The binary's gzip stream layer (zlib_* at 0x5211E4..0x522528) is its own
 *     copy of zlib 1.0.9's gzio.c with the FILIO service wired in; it is
 *     ported in insane_zlib.c and the compression core comes from the vendored
 *     lib/zlib-1.0.9.
 *   - Vtable slot 6 is Flush, not GetSize (the generic filio vtable names the
 *     slot GetSize). zfilio_Flush_51E665 calls zlib_Flush_521FB7(file, 4)
 *     (a gzflush with Z_FINISH) for a compressed handle and slot 6 of the
 *     lower layer otherwise; it never returns a size.
 *   - zfilio_Configure_51E061 does not consume the value of a pair when the
 *     extension table is full, so that value is read as the next command.
 *   - @c zfilio_Read's lazy-seek pattern: the compressed path
 *     reseeks via @c zlib_Seek_522148 only when @c zlibPosition diverges from
 *     @c logicalPosition; both are advanced by @p size after a
 *     successful read regardless of how many bytes @c zlib_Read_521A4B
 *     actually returns. Observable as a "position drift" if a
 *     short read happens; preserved from the binary.
 *   - @c zfilio_Open reads the 4-byte uncompressed-size footer by
 *     opening a second FILIO handle to the same path (the
 *     compressed one is already held by zlib), seeking to the end
 *     minus 4, reading 4 bytes, and closing the second handle.
 *     The binary does the same via @c zfilio_FilioService_708690
 *     calls; port uses the same global pointer.
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "insane/zfilio.h"
#include "insane/services.h"  /* struct virtherc_vtable */
#include "internal/insane_zfilio_internal.h"

#include "insane/zlib_gz.h"

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_ZFILIO[] = "LECMODULE=insane_zfilio";
static char FILIO_INSANE_ZFILIO[]     = "FILIO=insane_zfilio";

static char FILIO_CHAINTO[]           = "FILIO.chainto";
static char MEMORY_BUFFERS[]          = "MEMORY.buffers";
static char VIRTHERC_DEBUG[]          = "VIRTHERC.debug";

static char GZ_EXTENSION[]            = ".gz";

static char TOO_MANY_ZFILIO_EXTENSION_SET[] = "Too many zfilio extension set";
static const char ZFILE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] =
    "Zfile Module: Cannot allocate filio services.";
static const char ZFILE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] =
    "Zfile Module: Cannot allocate memory services.";
static char ZFILE_MEMORY_ALLOC_FAIL[] = "Zfile Memory Alloc fail";

static const char ZFILIO_C[] =
    "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\zfilio\\zfilio.c";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable    *zfilio_MemoryService_6B89AC;
struct lec_share                *zfilio_Share_6B89B0;
struct virtherc_vtable    *zfilio_DebugService_6B89B4;
void                            *zfilio_Config_6B89B8;
struct insane_filio_vtable      *zfilio_FilioService_708690;

int    zfilio_ExtensionCount_634498 = 1;
int    zfilio_DebugFlags_634568     = 1;

char  *zfilio_CompressedExtensions_6344A0[50] = {
    GZ_EXTENSION, /* slot 0 default */
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL
};

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/** Original: zfilio_ModuleVtable (zfilio.c @ 0x634570). */
struct lec_module_vtable zfilio_ModuleVtable_634570 = {
    &zfilio_InitZFilioModule_51E020,
    &zfilio_Shutdown_51E0F6,
    &zfilio_Startup_51E11C,
    &zfilio_Cleanup_51E1B5
};

/** Original: zfilio_FilioVtable (zfilio.c @ 0x634580). 7-slot FILIO. */
struct insane_filio_vtable zfilio_FilioVtable_634580 = {
    (void *(__cdecl *)(const char *, const char *))                  &zfilio_Open_51E1FA,
    (int   (__cdecl *)(void *))                       &zfilio_Close_51E3F9,
    (int   (__cdecl *)(void *, void *, int))          &zfilio_Read_51E460,
    (int   (__cdecl *)(void *, void *, unsigned int)) &zfilio_Write_51E515,
    (int   (__cdecl *)(void *))                       &zfilio_Tell_51E596,
    (int   (__cdecl *)(void *, int, int))             &zfilio_Seek_51E5E1,
    (int   (__cdecl *)(void *))                       &zfilio_Flush_51E665
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl zfilio_InitZFilioModule_51E020(struct lec_share *share, void *param) {
    zfilio_Share_6B89B0 = share;
    zfilio_Config_6B89B8 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_ZFILIO, &zfilio_ModuleVtable_634570);
    zfilio_Share_6B89B0->RegisterService_50BB16(FILIO_INSANE_ZFILIO, &zfilio_FilioVtable_634580);
    return 0;
}

int __cdecl zfilio_Configure_51E061(int command, ...) {
    va_list args;
    char   *ext;

    va_start(args, command);
    while (command) {
        if (command != 1) {
            va_end(args);
            return -1;
        }
        if (zfilio_ExtensionCount_634498 >= 50) {
            /* table full: the message is printed and the value of this pair is not consumed */
            if (zfilio_DebugService_6B89B4) {
                zfilio_DebugService_6B89B4->Printf_5B8A7E(TOO_MANY_ZFILIO_EXTENSION_SET);
            }
        } else {
            ext = va_arg(args, char *);
            zfilio_CompressedExtensions_6344A0[zfilio_ExtensionCount_634498++] = ext;
        }
        command = va_arg(args, int);
    }
    va_end(args);
    return 0;
}

int __cdecl zfilio_Shutdown_51E0F6(void) {
    zfilio_Share_6B89B0->UnregisterService_50BBDE(FILIO_INSANE_ZFILIO);
    return zfilio_Share_6B89B0->UnregisterService_50BBDE(LECMODULE_INSANE_ZFILIO);
}

int __cdecl zfilio_Startup_51E11C(void) {
    zfilio_FilioService_708690 = (struct insane_filio_vtable *)
        zfilio_Share_6B89B0->GetService_50BC78(FILIO_CHAINTO, zfilio_Config_6B89B8);
    zfilio_MemoryService_6B89AC = (struct memory_buffers_vtable *)
        zfilio_Share_6B89B0->GetService_50BC78(MEMORY_BUFFERS, zfilio_Config_6B89B8);
    zfilio_DebugService_6B89B4 = (struct virtherc_vtable *)
        zfilio_Share_6B89B0->GetService_50BC78(VIRTHERC_DEBUG, zfilio_Config_6B89B8);

    if (!zfilio_FilioService_708690) {
        zfilio_Share_6B89B0->Printf_50C66C(ZFILE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
        return -1;
    }
    if (!zfilio_MemoryService_6B89AC) {
        zfilio_Share_6B89B0->Printf_50C66C(ZFILE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
        return -1;
    }
    return 0;
}

void __cdecl zfilio_Cleanup_51E1B5(void) {
    zfilio_Share_6B89B0->ReleaseService_50BDBD(zfilio_FilioService_708690);
    zfilio_Share_6B89B0->ReleaseService_50BDBD(zfilio_MemoryService_6B89AC);
    if (zfilio_DebugService_6B89B4) {
        zfilio_Share_6B89B0->ReleaseService_50BDBD(zfilio_DebugService_6B89B4);
    }
}

/* ------------------------------------------------------------------ */
/*  FILIO vtable slots.                                                */
/* ------------------------------------------------------------------ */

struct zfilio_handle *__cdecl zfilio_Open_51E1FA(char *path, char *mode) {
    struct zfilio_handle *handle;
    char                 *dot;
    int                   i;
    void                 *sizeProbe;
    int                   footer;

    handle = (struct zfilio_handle *)zfilio_MemoryService_6B89AC
        ->Alloc_55032D(20, ZFILIO_C, 211);
    if (!handle) {
        if (zfilio_DebugService_6B89B4 && (zfilio_DebugFlags_634568 & 1) != 0) {
            zfilio_DebugService_6B89B4->Printf_5B8A7E(ZFILE_MEMORY_ALLOC_FAIL);
        }
        return NULL;
    }
    handle->fileHandle = NULL;
    handle->isCompressed = 0;

    /* Compressed-extension match only for read-only opens. */
    if ((*mode == 'r' || *mode == 'R')
        && mode[1] != '+'
        && (!mode[1] || mode[2] != '+')) {

        for (i = 0; i < zfilio_ExtensionCount_634498; ++i) {
            dot = strrchr(path, '.');
            if (dot && !_strcmpi(dot, zfilio_CompressedExtensions_6344A0[i])) {
                handle->fileHandle = (void *)zlib_OpenFile_5211E4(path, mode);
                if (!handle->fileHandle) {
                    break;
                }
                handle->isCompressed = 1;
                handle->zlibPosition = 0;
                handle->logicalPosition = 0;
                /* Read the 4-byte uncompressed-size footer via a
                 * second lower-FILIO handle on the same path. */
                /* Guard (not in the original): without a second handle or
                 * with a file shorter than 4 bytes the size is 0; the binary
                 * calls through a NULL handle or keeps an uninitialised
                 * footer. */
                footer = 0;
                sizeProbe = zfilio_FilioService_708690->Open(path, mode);
                if (sizeProbe)
                {
                    zfilio_FilioService_708690->Seek(sizeProbe, -4, 2);
                    if (zfilio_FilioService_708690->Read(sizeProbe, &footer, 4) != 4)
                    {
                        footer = 0;
                    }
                    zfilio_FilioService_708690->Close(sizeProbe);
                }
                handle->uncompressedSize = footer;
                return handle;
            }
        }
    }

    /* Uncompressed path: delegate to lower FILIO. */
    handle->fileHandle = zfilio_FilioService_708690->Open(path, mode);
    if (handle->fileHandle) {
        return handle;
    }
    if (handle) {
        zfilio_MemoryService_6B89AC->Free_550477(handle, ZFILIO_C, 266);
    }
    return NULL;
}

void __cdecl zfilio_Close_51E3F9(struct zfilio_handle *handle) {
    if (handle->fileHandle) {
        if (handle->isCompressed) {
            zlib_Close_5224A2((gz_stream *)handle->fileHandle);
        } else {
            zfilio_FilioService_708690->Close(handle->fileHandle);
        }
    }
    if (handle) {
        zfilio_MemoryService_6B89AC->Free_550477(handle, ZFILIO_C, 292);
    }
}

int __cdecl zfilio_Read_51E460(struct zfilio_handle *handle, void *buffer, int size) {
    int result = 0;

    if (handle->fileHandle) {
        if (handle->isCompressed) {
            if (handle->zlibPosition != handle->logicalPosition) {
                zlib_Seek_522148((gz_stream *)handle->fileHandle, handle->logicalPosition, 0);
                handle->zlibPosition = handle->logicalPosition;
            }
            result = zlib_Read_521A4B((gz_stream *)handle->fileHandle, buffer, (unsigned int)size);
            /* Binary advances by the requested @p size regardless of
             * the actual bytes returned -- potential position drift
             * on short reads. Preserved verbatim. */
            handle->zlibPosition    += size;
            handle->logicalPosition += size;
        } else {
            return zfilio_FilioService_708690->Read(handle->fileHandle, buffer, size);
        }
    }
    return result;
}

int __cdecl zfilio_Write_51E515(struct zfilio_handle *handle, void *data, unsigned int size) {
    unsigned int result = 0;

    if (handle->fileHandle) {
        if (handle->isCompressed) {
            result = (unsigned int)zlib_Write_521E08((gz_stream *)handle->fileHandle, data, size);
            handle->zlibPosition    += (int)size;
            handle->logicalPosition += (int)size;
        } else {
            return (int)zfilio_FilioService_708690->Write(handle->fileHandle, data, size);
        }
    }
    return (int)result;
}

int __cdecl zfilio_Tell_51E596(struct zfilio_handle *handle) {
    if (handle->fileHandle) {
        if (handle->isCompressed) {
            return handle->logicalPosition;
        }
        return zfilio_FilioService_708690->Tell(handle->fileHandle);
    }
    return 0;
}

int __cdecl zfilio_Seek_51E5E1(struct zfilio_handle *handle, int offset, int origin) {
    int result = (int)(intptr_t)handle;

    if (handle->fileHandle) {
        if (handle->isCompressed) {
            result = origin;
            if (origin) {
                if (origin == 1) {
                    result = (int)(intptr_t)handle;
                    handle->logicalPosition += offset;
                } else if (origin == 2) {
                    result = (int)(intptr_t)handle;
                    handle->logicalPosition = offset + handle->uncompressedSize;
                }
            } else {
                handle->logicalPosition = offset;
            }
        } else {
            return zfilio_FilioService_708690->Seek(handle->fileHandle, offset, origin);
        }
    }
    return result;
}

int __cdecl zfilio_Flush_51E665(struct zfilio_handle *handle) {
    int result = (int)(intptr_t)handle;

    if (handle->fileHandle) {
        if (handle->isCompressed) {
            return zlib_Flush_521FB7((gz_stream *)handle->fileHandle, 4);
        }
        return zfilio_FilioService_708690->GetSize(handle->fileHandle);
    }
    return result; /* no return on this path: EAX still holds the handle pointer */
}
