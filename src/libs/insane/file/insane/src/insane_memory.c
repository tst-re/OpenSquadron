/**
 * @file insane_memory.c
 * @brief INSANE Memory module -- plain allocator vtable forwarding to
 *        the CRT, plus a debug allocator that wraps every allocation in
 *        a @c (size_header + payload + guard_trailer) sandwich tracked
 *        in a bi-sentinel doubly-linked list.
 *
 * Original source file: MEMORY.C (milestone 4.2).
 *
 * Faithful port: the trailing-guard check, the re-alloc bookkeeping
 * quirk (if @c realloc fails, @c TrackAlloc is called with the @b old
 * block pointer and a @c "Re-UnAlloc" label -- re-registering the
 * still-live allocation under a new debug row), and the "status" /
 * "double-free" classifier are preserved one-to-one with the binary.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "insane/memory.h"

#include "internal/insane_memory_internal.h"

/* ------------------------------------------------------------------ */
/*  Cross-TU globals (defined here, declared extern in internal.h).    */
/* ------------------------------------------------------------------ */

struct lec_share               *memory_Share_6CE658;
void                           *memory_Config_6CE65C;
int                             memory_TotalUsage_6CE660;
int                             memory_PeakUsage_6CE664;
struct list_head memory_TrackList_6CE648;

/* ------------------------------------------------------------------ */
/*  Vtables (public API -- defined here, declared extern in memory.h). */
/* ------------------------------------------------------------------ */

/**
 * Original: memory_ModuleVtable (insane.c @ 0x639038).
 */
struct lec_module_vtable memory_ModuleVtable_639038 = {
    &memory_InitMemoryModule_5501C0,
    (int (__cdecl *)(void)) &memory_Shutdown_55022D,
    NULL,
    NULL
};

/**
 * Original: memory_AllocVtable (insane.c @ 0x639048).
 *
 * Slots forward directly to the CRT. @c malloc / @c free / @c realloc
 * are all @c __cdecl in MSVC, so the function pointers line up with
 * the vtable slot types with no adapter.
 */
struct memory_vtable memory_AllocVtable_639048 = {
    &malloc,
    &free,
    &realloc,
    NULL
};

/**
 * Original: memory_DebugVtable (insane.c @ 0x639058).
 */
struct memory_buffers_vtable memory_DebugVtable_639058 = {
    &memory_DebugAlloc_55032D,
    &memory_DebugFree_550477,
    &memory_DebugRealloc_5505F7
};

/* ------------------------------------------------------------------ */
/*  Service-name literals (writable -- stripped in place by            */
/*  lec_RegisterService_50BB16) and log-label constants (read-only).   */
/* ------------------------------------------------------------------ */

/* MSVC 6 emitted two copies of every service name -- one per caller.
 * We fold each pair into one mutable buffer; the behaviour is byte-
 * identical because lec_RegisterService compares names byte-wise. */

static char LECMODULE_INSANE_MEMORY[] = "LECMODULE=insane_memory";
static char MEMORY_INSANE[]            = "MEMORY=insane";
static char MEMORY_INSANE_DEBUG[]      = "MEMORY=insane_debug";

/* Log labels printed inside the tracking printfs. */

static const char ALLOC_639158[]       = "Alloc";
static const char FREE_639190[]        = "Free";
static const char RE_ALLOC_639294[]    = "Re-Alloc";
static const char RE_FREE_639280[]     = "Re-Free";
static const char RE_UN_ALLOC_639288[] = "Re-UnAlloc";
static const char UNFREED_639108[]     = "Unfreed";
static const char FREED_639110[]       = "Freed";
static const char FREED_TWICE_639118[] = "Freed Twice";
static const char OVERWRITTEN[]        = "OVERWRITTEN!!";

/* Trailer strings of the "all OK" lines. The original binary reads two zero
 * bytes of BSS (memory_OkTrailer_6CE66C, memory_FreeTwiceTrailer_6CE668) as
 * empty strings. Explicit empty-string constants keep the printf format
 * identical. */
static const char memory_OkTrailer_6CE66C[]        = "";
static const char memory_FreeTwiceTrailer_6CE668[] = "";

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl memory_InitMemoryModule_5501C0(struct lec_share *share, void *param) {
    memory_Share_6CE658 = share;
    memory_Config_6CE65C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_MEMORY, &memory_ModuleVtable_639038);
    memory_Share_6CE658->RegisterService_50BB16(MEMORY_INSANE,       &memory_AllocVtable_639048);
    memory_Share_6CE658->RegisterService_50BB16(MEMORY_INSANE_DEBUG, &memory_DebugVtable_639058);
    memory_TotalUsage_6CE660 = 0;
    list_Init_550A90(&memory_TrackList_6CE648);
    return 0;
}

void memory_Shutdown_55022D(void) {
    const char *statusText;
    struct memory_track_entry *entry;

    memory_Share_6CE658->UnregisterService_50BBDE(MEMORY_INSANE_DEBUG);
    memory_Share_6CE658->UnregisterService_50BBDE(MEMORY_INSANE);
    memory_Share_6CE658->UnregisterService_50BBDE(LECMODULE_INSANE_MEMORY);

    if (memory_TrackList_6CE648.first
        != (struct list_node *)&memory_TrackList_6CE648.last) {
        printf("\nMaximum Usage = %ld\n", (long)memory_PeakUsage_6CE664);
        printf("\nRequest Summary\n\n");
        while (memory_TrackList_6CE648.first
               != (struct list_node *)&memory_TrackList_6CE648.last) {
            entry = (struct memory_track_entry *)memory_TrackList_6CE648.first;
            if (entry->status <= 0) {
                if (entry->status)
                    statusText = FREED_TWICE_639118;
                else
                    statusText = FREED_639110;
                printf(
                    "%-16s,\tline %4d:\t%8ld bytes, [%08lx]\tstatus = %s\n",
                    entry->file,
                    entry->line,
                    (long)entry->size,
                    (unsigned long)(uintptr_t)entry->ptr,
                    statusText);
            } else {
                printf(
                    "%-16s,\tline %4d:\t%8ld bytes, [%08lx]\tstatus = %s\n",
                    entry->file,
                    entry->line,
                    (long)entry->size,
                    (unsigned long)(uintptr_t)entry->ptr,
                    UNFREED_639108);
            }
            list_Unlink_550B29(&entry->node);
            free(entry);      /* only the 28-byte entry, never the user block */
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Debug allocator trio.                                              */
/* ------------------------------------------------------------------ */

void *__cdecl memory_DebugAlloc_55032D(int size, const char *file, int line) {
    unsigned int *rawBlock;

    rawBlock = (unsigned int *)malloc((size_t)(size + 8));
    if (!rawBlock) {
        return NULL;
    }
    /* TrackAlloc prints and samples PeakUsage with the usage from BEFORE this
     * allocation; the size header and TotalUsage follow it. */
    memory_TrackAlloc_55038E(rawBlock, size, file, line, ALLOC_639158);
    *rawBlock = (unsigned int)size;
    memory_TotalUsage_6CE660 += size + 4;
    return rawBlock + 1;
}

void __cdecl memory_DebugFree_550477(void *userPtr, const char *file, int line) {
    int size = (int)*((unsigned int *)userPtr - 1);
    /* Lowered BEFORE the check: a failed (double) free still lowers it. */
    memory_TotalUsage_6CE660 -= size + 4;
    if (!memory_TrackFree_5504D3((char *)userPtr - 4, size, file, line, FREE_639190)) {
        free((char *)userPtr - 4);
    }
}

void *__cdecl memory_DebugRealloc_5505F7(void *userPtr, int size, const char *file, int line) {
    unsigned int *newRaw;
    int           usageWithoutOld = 0;   /* uninitialised in the original (NULL path only) */
    unsigned int *oldRaw = (unsigned int *)userPtr;

    if (userPtr) {
        oldRaw = (unsigned int *)userPtr - 1;
        usageWithoutOld = memory_TotalUsage_6CE660 - (int)(*((unsigned int *)userPtr - 1) + 4u);
    }
    /* userPtr == NULL dereferences NULL here, as in the original. */
    if (memory_TrackFree_5504D3(oldRaw, (int)*oldRaw, file, line, RE_FREE_639280)) {
        return NULL;
    }
    newRaw = (unsigned int *)realloc(oldRaw, (size_t)(size + 8));
    if (newRaw) {
        memory_TrackAlloc_55038E(newRaw, size, file, line, RE_ALLOC_639294);
        *newRaw = (unsigned int)size;
        /* TotalUsage changes only now: the printed usage was the old one. */
        memory_TotalUsage_6CE660 = usageWithoutOld + size + 4;
        return newRaw + 1;
    } else {
        memory_TrackAlloc_55038E(oldRaw, (int)*oldRaw, file, line, RE_UN_ALLOC_639288);
        return NULL;
    }
}

/* ------------------------------------------------------------------ */
/*  Tracking helpers.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl memory_TrackAlloc_55038E(void *block, int size, const char *file, int line, const char *label) {
    struct memory_track_entry *entry;
    struct memory_track_entry *i;

    /* Guard sentinel: store the raw block address past the user payload. */
    *(unsigned int *)((char *)block + size + 4) = (unsigned int)(uintptr_t)block;

    if (memory_TotalUsage_6CE660 > memory_PeakUsage_6CE664) {
        memory_PeakUsage_6CE664 = memory_TotalUsage_6CE660;
    }
    printf(
        "%-16s,\tline %4d:\t%s %8ld [%08lx] (usage = %ld)\n",
        file,
        line,
        label,
        (long)size,
        (unsigned long)(uintptr_t)block,
        (long)memory_TotalUsage_6CE660);

    /* Known address (reused, or a realloc that did not move): bump the status
     * and return, no new entry. */
    for (i = (struct memory_track_entry *)memory_TrackList_6CE648.first;
         i != (struct memory_track_entry *)&memory_TrackList_6CE648.last;
         i = (struct memory_track_entry *)i->node.next) {
        if (block == i->ptr) {
            ++i->status;
            return 0;
        }
    }

    /* Unknown address: insert a new entry at the FRONT of the list (before == 0
     * with the list head as anchor), so the shutdown report lists newest first.
     * If this malloc fails the block simply stays untracked. */
    entry = (struct memory_track_entry *)malloc(sizeof(struct memory_track_entry));
    if (entry) {
        entry->ptr = block;
        entry->size = size;
        entry->line = line;
        entry->file = file;
        entry->status = 1;
        list_Insert_550ABD(&entry->node, (struct list_node *)&memory_TrackList_6CE648, 0);
    }
    return 0;
}

int __cdecl memory_TrackFree_5504D3(void *block, int size, const char *file, int line, const char *label) {
    const char *okTrailer;
    const char *twiceTrailer;
    int         guardCorrupt;
    struct memory_track_entry *iterator;

    /* The guard is read BEFORE the list is searched. */
    guardCorrupt = *(unsigned int *)((char *)block + size + 4) != (unsigned int)(uintptr_t)block;

    for (iterator = (struct memory_track_entry *)memory_TrackList_6CE648.first; ;
         iterator = (struct memory_track_entry *)iterator->node.next) {
        if (iterator == (struct memory_track_entry *)&memory_TrackList_6CE648.last) {
            printf(
                "%-16s,\tline %4d:\t%s  %8ld [%08lx] (usage = %ld)  FREEING INVALID CHUNK!\n",
                file, line, label,
                (long)size,
                (unsigned long)(uintptr_t)block,
                (long)memory_TotalUsage_6CE660);
            return -2;
        }
        if (block == iterator->ptr) {
            break;
        }
    }

    if (--iterator->status >= 0) {
        okTrailer = guardCorrupt ? OVERWRITTEN : memory_OkTrailer_6CE66C;
        printf(
            "%-16s,\tline %4d:\t%s  %8ld [%08lx] (usage = %ld)  %s \n",
            file, line, label,
            (long)size,
            (unsigned long)(uintptr_t)block,
            (long)memory_TotalUsage_6CE660,
            okTrailer);
        return 0;
    } else {
        twiceTrailer = guardCorrupt ? OVERWRITTEN : memory_FreeTwiceTrailer_6CE668;
        printf(
            "%-16s,\tline %4d:\t%s  %8ld [%08lx] (usage = %ld)  %s FREE TWICE!!\n",
            file, line, label,
            (long)size,
            (unsigned long)(uintptr_t)block,
            (long)memory_TotalUsage_6CE660,
            twiceTrailer);
        return -1;
    }
}
