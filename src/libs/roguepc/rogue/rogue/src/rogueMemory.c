/**
 * @file rogueMemory.c
 * @brief Rogue Memory module -- @c MEMORY=rogue and @c MEMORY=rogue_debug
 *        allocator vtables backed by CRT @c malloc / @c free with a
 *        4-byte size header and a single live-byte usage counter.
 *
 * Original source file: rogueMemory.c (the name is inferred; the module
 * has no assertion strings of its own). The game selects this module when
 * @c game_ModuleFlags_658830.useNativeMemory is set, which
 * @c FettMain_Initialize_4DBF00 does on the first run, so the shipped game
 * always uses @c MEMORY=rogue.
 *
 * Faithful-port quirks preserved verbatim:
 *
 *   1. @c malloc / @c free (the statically linked CRT), not
 *      @c HeapAlloc / @c HeapFree.
 *   2. @c rogueMemory_AllocVtable_60B380 and
 *      @c rogueMemory_DebugVtable_60B390 hold pointer-identical entries.
 *      Two distinct .data slots, same three function pointers. The
 *      @c "rogue_debug" service exists so a module list that requests
 *      it receives an allocator instead of failing -- there is no
 *      extra debug instrumentation.
 *   3. @c rogueMemory_Realloc_4EA135 dereferences NULL when @c ptr is
 *      NULL: the size compare reads @c *Block, and @c Block == NULL when
 *      @c ptr == NULL. @c rogueMemory_Free_4EA0FC(NULL) faults the same
 *      way. Tests do not exercise these paths.
 *   4. @c rogueMemory_Realloc_4EA135 implements realloc as
 *      @c malloc(new) + @c memcpy(min(old,new)) + @c free(old) instead
 *      of calling the CRT @c realloc. Preserved.
 *   5. @c usageAfterFree in @c rogueMemory_Realloc_4EA135 is left
 *      uninitialised in the binary when @c ptr == NULL; the port sets it to
 *      0. That path faults earlier (quirk 3).
 *   6. MSVC 6 literal pool: each service name appears at two distinct
 *      .rdata addresses (one per Register / Unregister callsite). The
 *      port folds each pair into one mutable buffer; behaviour is
 *      byte-identical because @c lec_RegisterService compares names
 *      byte-wise.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "boot/log.h"          /* app_LogPrintf_587A50 */
#include "gsys/memory.h"       /* gsys_GetCurrentFreeMemory_584B00 */
#include "rogue/memory.h"
#include "internal/rogueMemory_internal.h"

/* ------------------------------------------------------------------ */
/*  Cross-TU globals (defined here, declared extern in the internal   */
/*  header).                                                          */
/* ------------------------------------------------------------------ */

struct lec_share *rogueMemory_Share_65881C;
void             *rogueMemory_Config_658820;
int               rogueMemory_TotalUsage_658824;

/* ------------------------------------------------------------------ */
/*  Service-name literals (writable -- LecShare RegisterService strips */
/*  whitespace in place, so .rdata-only would crash).                  */
/* ------------------------------------------------------------------ */

/* MSVC 6 emitted two copies of every service name (one per caller).
 * We fold each pair into one mutable buffer; byte-wise comparisons
 * inside LecShare make this transparent. */

static char LECMODULE_ROGUE_MEMORY[] = "LECMODULE=rogue_memory";
static char MEMORY_ROGUE[]           = "MEMORY=rogue";
static char MEMORY_ROGUE_DEBUG[]     = "MEMORY=rogue_debug";

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/** Original: rogueMemory_ModuleVtable (rogueMemory.c @ 0x60B370). */
struct lec_module_vtable rogueMemory_ModuleVtable_60B370 = {
    &rogueMemory_InitMemoryModule_4EA020,
    &rogueMemory_Shutdown_4EA080,
    NULL,
    NULL
};

/** Original: rogueMemory_AllocVtable (rogueMemory.c @ 0x60B380). */
struct rogueMemory_vtable rogueMemory_AllocVtable_60B380 = {
    &rogueMemory_Alloc_4EA0B7,
    &rogueMemory_Free_4EA0FC,
    &rogueMemory_Realloc_4EA135
};

/** Original: rogueMemory_DebugVtable (rogueMemory.c @ 0x60B390).
 *  Pointer-identical to AllocVtable -- see quirk 2 in the file header. */
struct rogueMemory_vtable rogueMemory_DebugVtable_60B390 = {
    &rogueMemory_Alloc_4EA0B7,
    &rogueMemory_Free_4EA0FC,
    &rogueMemory_Realloc_4EA135
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl rogueMemory_InitMemoryModule_4EA020(struct lec_share *share, void *param) {
    rogueMemory_Share_65881C = share;
    rogueMemory_Config_658820 = param;
    share->RegisterService_50BB16(LECMODULE_ROGUE_MEMORY, &rogueMemory_ModuleVtable_60B370);
    rogueMemory_Share_65881C->RegisterService_50BB16(MEMORY_ROGUE,       &rogueMemory_AllocVtable_60B380);
    rogueMemory_Share_65881C->RegisterService_50BB16(MEMORY_ROGUE_DEBUG, &rogueMemory_DebugVtable_60B390);
    rogueMemory_TotalUsage_658824 = 0;
    return 0;
}

int rogueMemory_Shutdown_4EA080(void) {
    rogueMemory_Share_65881C->UnregisterService_50BBDE(MEMORY_ROGUE_DEBUG);
    rogueMemory_Share_65881C->UnregisterService_50BBDE(MEMORY_ROGUE);
    return rogueMemory_Share_65881C->UnregisterService_50BBDE(LECMODULE_ROGUE_MEMORY);
}

/* ------------------------------------------------------------------ */
/*  Allocator trio.                                                    */
/* ------------------------------------------------------------------ */

void *__cdecl rogueMemory_Alloc_4EA0B7(int size) {
    unsigned int *block;

    block = (unsigned int *)malloc((size_t)(size + 4));
    if (!block) {
        return NULL;
    }
    *block = (unsigned int)size;
    rogueMemory_TotalUsage_658824 += size + 4;
    return block + 1;
}

void __cdecl rogueMemory_Free_4EA0FC(void *ptr) {
    rogueMemory_TotalUsage_658824 -= (int)(*((unsigned int *)ptr - 1) + 4u);
    free((char *)ptr - 4);
}

void *__cdecl rogueMemory_Realloc_4EA135(void *ptr, int newSize) {
    size_t        copyBytes;
    unsigned int *newBlock;
    void         *newUserPtr;
    int           usageAfterFree;
    size_t       *block;

    block = (size_t *)ptr;
    usageAfterFree = 0; /* see quirk 5 -- left undefined in the binary */
    if (ptr) {
        block = (size_t *)((char *)ptr - 4);
        usageAfterFree = rogueMemory_TotalUsage_658824 - (int)(*((unsigned int *)ptr - 1) + 4u);
    }
    if (newSize >= (int)*block) {
        copyBytes = *block;
    } else {
        copyBytes = (size_t)newSize;
    }
    newBlock = (unsigned int *)malloc((size_t)(newSize + 4));
    if (!newBlock) {
        return NULL;
    }
    *newBlock = (unsigned int)newSize;
    newUserPtr = newBlock + 1;
    memcpy(newUserPtr, ptr, copyBytes);
    free(block);
    rogueMemory_TotalUsage_658824 = usageAfterFree + newSize + 4;
    return newUserPtr;
}

/* ------------------------------------------------------------------ */
/*  Usage log + aligned copy.                                          */
/* ------------------------------------------------------------------ */

/** Original: rogueMemory_LogCounter (rogueMemory.c @ 0x658828). Running
 *  number printed in front of every usage log line. */
int rogueMemory_LogCounter_658828;

/** Original: ANSI_60B43C (.data string "ANSI"): the memory-service name shown
 *  in the usage log line. */
static const char ANSI_60B43C[] = "ANSI";

void __cdecl rogueMemory_LogMemoryUsage_4EA1E6(const char *label) {
    int freeGsysMemory;

    ++rogueMemory_LogCounter_658828;
    freeGsysMemory = gsys_GetCurrentFreeMemory_584B00();
    app_LogPrintf_587A50("  %d. *** (%s) Free GSYS Memory = %d\n",
                         rogueMemory_LogCounter_658828, label, freeGsysMemory);
    app_LogPrintf_587A50("  %d. *** (%s) Total INSANE(%s) Usage = %d\n",
                         rogueMemory_LogCounter_658828, label, ANSI_60B43C,
                         rogueMemory_TotalUsage_658824);
}

void __cdecl rogueMemory_Copy_4EA239(void *dst, const void *src, int size) {
    int            bytesLeft;
    unsigned char *srcCursor;
    unsigned char *dstCursor;
    unsigned char *alignedEnd;

    bytesLeft = size;
    srcCursor = (unsigned char *)src;
    dstCursor = (unsigned char *)dst;
    if (size > 0) {
        if (((unsigned char)(uintptr_t)dst & 1) != 0) {
            *(unsigned char *)dst = *(const unsigned char *)src;
            bytesLeft = size - 1;
            srcCursor = (unsigned char *)src + 1;
            dstCursor = (unsigned char *)dst + 1;
        }
        if (bytesLeft >= 2) {
            if (((unsigned char)(uintptr_t)dstCursor & 3) != 0) {
                *(unsigned short *)dstCursor = *(unsigned short *)srcCursor;
                srcCursor += 2;
                dstCursor += 2;
                bytesLeft -= 2;
            }
            if (bytesLeft >= 4) {
                if (((unsigned char)(uintptr_t)dstCursor & 7) != 0) {
                    *(unsigned int *)dstCursor = *(unsigned int *)srcCursor;
                    dstCursor += 4;
                    srcCursor += 4;
                    bytesLeft -= 4;
                }
                if (bytesLeft >= 8) {
                    alignedEnd = (unsigned char *)((uintptr_t)(dstCursor + bytesLeft) & 0xFFFFFFF8u);
                    bytesLeft &= 7;
                    while (dstCursor != alignedEnd) {
                        __asm {
                            mov eax, srcCursor
                            mov edx, dstCursor
                            fld qword ptr [eax]
                            fstp qword ptr [edx]
                        }
                        srcCursor += 8;
                        dstCursor += 8;
                    }
                }
                if (bytesLeft >= 4) {
                    *(unsigned int *)dstCursor = *(unsigned int *)srcCursor;
                    dstCursor += 4;
                    srcCursor += 4;
                    bytesLeft -= 4;
                }
            }
            if (bytesLeft >= 2) {
                *(unsigned short *)dstCursor = *(unsigned short *)srcCursor;
                srcCursor += 2;
                dstCursor += 2;
                bytesLeft -= 2;
            }
        }
        if (bytesLeft >= 1) {
            *dstCursor = *srcCursor;
        }
    }
}
