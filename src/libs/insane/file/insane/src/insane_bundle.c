/**
 * @file insane_bundle.c
 * @brief INSANE Bundle module -- BUNDLE.nnn archive access,
 *        XOR-obfuscated hashed filename lookup, 3-pass search, and the
 *        bundle configuration setter.
 *        Registers @c LECMODULE=insane_bundle + @c DEBUG=insane_bundle +
 *        @c FILIO=insane_bundle.
 *
 * Original source file: D:\Scoundrel\Libs\insane\source\FILE\Bundle.c
 *
 * Implementation notes:
 *   - The original keeps per-function copies of the service-name,
 *     "$PRE_DISK_SWAP$", "rb", "\n" and Bundle.c literals; the port
 *     folds identical literals into one definition each.
 *   - @c bundle_ModuleVtable_634840.Init points at
 *     @c stdio_InitStdioModule_520A20 (the module is initialised through
 *     the module init table, not through this slot).
 *   - @c bundle_header is packed (102 B) with @c openFileHandle at
 *     unaligned +0x5E and @c currentFilePosition at unaligned +0x62.
 *   - @c bundle_DiskSwapPrompt reads its key with the CRT @c _getch
 *     (@c crt_lib_getch_5A4340 in the binary).
 *   - @c bundle_Seek (bundled path) and @c bundle_GetSize (bundled path)
 *     return a pointer value as @c int, not a position or a size.
 *   - Module requests @c "FILIO.chainto", @c "MEMORY.buffers" and
 *     @c "VIRTHERC.debug".
 */

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>  /* _getch -- console key read for the default disk-swap prompt */

#include "insane/bundle.h"
#include "insane/services.h"  /* struct virtherc_vtable */
#include "internal/insane_bundle_internal.h"
#include "internal/insane_memory_internal.h"

/* ------------------------------------------------------------------ */
/*  Byte-swap helper                                                    */
/* ------------------------------------------------------------------ */

/* Big-endian dword -> host. The original assembles the four bytes with
 * shifts and ORs; MSVC provides the equivalent _byteswap_ulong. */
#ifdef _MSC_VER
#  define BUNDLE_BSWAP32(x) _byteswap_ulong(x)
#else
#  define BUNDLE_BSWAP32(x) \
      (((x) >> 24) | (((x) & 0x00FF0000u) >> 8) | \
       (((x) & 0x0000FF00u) << 8) | ((x) << 24))
#endif

/* Archive tag 'BUND' (file offset 0) after byte swap: 0x42554E44 ==
 * 1112886852, the literal bundle_Startup compares against. */
#define BUNDLE_BUND_MAGIC 0x42554E44u

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_BUNDLE[] = "LECMODULE=insane_bundle";
static char DEBUG_INSANE_BUNDLE[]     = "DEBUG=insane_bundle";
static char FILIO_INSANE_BUNDLE[]     = "FILIO=insane_bundle";

static char FILIO_CHAINTO[]           = "FILIO.chainto";
static char MEMORY_BUFFERS[]          = "MEMORY.buffers";
static char VIRTHERC_DEBUG[]          = "VIRTHERC.debug";

static const char PRE_DISK_SWAP[]     = "$PRE_DISK_SWAP$";

static const char PLEASE_INSERT_DISK_D_R_ETRY_F_AIL[] =
    "Please insert Disk #%d.  (R)etry (F)ail.\n";

static const char BUNDLE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] =
    "Bundle Module: Cannot allocate filio services.";
static const char BUNDLE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] =
    "Bundle Module: Cannot allocate memory services.";
static const char BUNDLE_MODULE_CANNOT_ALLOCATE_MEMORY_FOR_BUNDLE_HEADER[] =
    "Bundle Module: Cannot allocate memory for Bundle Header.";
static const char BUNDLE_MODULE_INVALID_BUNDLE_FILE_FOUND[] =
    "Bundle Module: Invalid Bundle file found.";

static const char BUNDLE_C[] =
    "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Bundle.c";

/* Debug trace formats (only emitted when @c VIRTHERC.debug is
 * available and @c bundle_DebugFlags bit 19 is set). */
static char CLOSING_ALL_BUNDLES[]      = "Closing all bundles.\n";
static char OPEN_UNBUNDLED_S_S[]       = "Open unbundled %s (%s)\n";
static char LOOKING_FOR_FILE_S_HASH_HX[] = "Looking for file %s (hash=%hx)\n";
static char CANNOT_FIND_S_S[]          = "Cannot find %s (%s)\n";
static char BUNDLER_MEMORY_ALLOC_FAIL[] = "Bundler: memory alloc failed.\n";
static char OPENING_BUNDLE_S[]         = "Opening bundle %s\n";
static char FAILED_OPENING_BUNDLE_S[]  = "Failed opening bundle %s\n";
static char S_S[]                      = "%s%s";
static const char LOG_NEWLINE[]        = "\n";

/* Debug vtable info strings. */
static char FILE_BUNDLER[]                   = "File Bundler";
static char INSANE_FILE_BUNDLER_DEBUG[]      = "Insane File Bundler Debug";
static char THE_DEBUGGING_INTERFACE[]        =
    "The debugging interface for the INSANCE file bundling system.";

static char RB_MODE[] = "rb";
static char WT_MODE[] = "wt";

/* stdio's Init, referenced by the module vtable Init slot. */
extern int __cdecl stdio_InitStdioModule_520A20(struct lec_share *share, void *param);

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable    *bundle_MemoryService_6B89C0;
struct lec_share                *bundle_Share_6B89C4;
struct insane_filio_vtable      *bundle_FilioService_6B89C8;
struct virtherc_vtable          *bundle_DebugService_6B89CC;
void                            *bundle_Config_6B8DC8;

struct list_head  bundle_List_6B8DB8;

int                              bundle_DebugFlags_6B8DCC;
void                            *bundle_LogFile_6B8FA0;
char                             bundle_EmptyString_6B9070[4];

/** Original: lec_DiskSwapCallback (@ 0x634768), static initial value
 *  &bundle_DiskSwapPrompt_51E6B0. Written only by
 *  bundle_SetConfig_51E765, read only by bundle_ReopenFile_51FA04. */
lec_disk_swap_callback_t lec_DiskSwapCallback_634768 = &bundle_DiskSwapPrompt_51E6B0;

/* lec_BundlePath / lec_DataPath / lec_LogPath / lec_ExtraPath /
 * lec_ConfigStrings / lec_ConfigStringCount are defined in
 * lecshare_config.c (declared in lecshare/config.h). */

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/** Original: bundle_ModuleVtable (Bundle.c @ 0x634840).
 *  Init slot holds stdio's Init. */
struct lec_module_vtable bundle_ModuleVtable_634840 = {
    &stdio_InitStdioModule_520A20,
    &bundle_Shutdown_51E8B4,
    &bundle_Startup_51E8EB,
    &bundle_Cleanup_51EBD3
};

/** Original: bundle_FilioVtable (Bundle.c @ 0x634850). 7-slot FILIO. */
struct insane_filio_vtable bundle_FilioVtable_634850 = {
    (void *(__cdecl *)(const char *, const char *))                  &bundle_Open_51ED88,
    (int   (__cdecl *)(void *))                       &bundle_CloseHandle_51F6D7,
    (int   (__cdecl *)(void *, void *, int))          &bundle_Read_51F725,
    (int   (__cdecl *)(void *, void *, unsigned int)) &bundle_Write_51F86C,
    (int   (__cdecl *)(void *))                       &bundle_Tell_51F89F,
    (int   (__cdecl *)(void *, int, int))             &bundle_Seek_51F8CF,
    (int   (__cdecl *)(void *))                       &bundle_GetSize_51F989
};

/** Original: bundle_DebugVtable (Bundle.c @ 0x634870). */
struct bundle_debug_vtable bundle_DebugVtable_634870 = {
    &bundle_DebugGetInfo_51F9B1,
    &bundle_DebugSetFlags_51F9ED,
    &bundle_DebugGetFlags_51F9FA
};

/* ------------------------------------------------------------------ */
/*  CRT toupper                                                         */
/* ------------------------------------------------------------------ */

/* The binary calls the MSVC CRT toupper (crt_lib_toupper_5A2B90) with a
 * sign-extended char. With the default C locale it maps only 'a'..'z'
 * and returns every other value, including negative ones, unchanged.
 * The host CRT toupper must not receive negative values (debug CRT
 * asserts), so the C-locale mapping is reproduced here. */
static int bundle_CrtToupper(int c) {
    return (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c;
}

/* ------------------------------------------------------------------ */
/*  Directory checks (not in the original)                             */
/* ------------------------------------------------------------------ */

/* The hash mask is 16 bits wide and a hash table slot holds a 16-bit
 * entry index, so a directory has at most 0x10000 slots and 0xFFFF
 * entries. */
#define BUNDLE_MAX_SLOTS 0x10000
#define BUNDLE_MAX_ENTRIES 0xFFFF
#define BUNDLE_BNHD_MAX_LENGTH \
    (sizeof(struct bundle_raw_header) + 2u * BUNDLE_MAX_SLOTS + sizeof(struct bundle_entry) * BUNDLE_MAX_ENTRIES)

/* Guard (not in the original): the BNHD payload of @p bnhdSize bytes holds
 * the header, the hash table and every entry, with a power-of-two slot
 * count. The binary uses the counts unchecked. */
static int bundle_IsDirectoryValid(const struct bundle_raw_header *raw, unsigned int bnhdSize)
{
    unsigned int slots = (unsigned int)raw->slotCount;
    unsigned int entries = (unsigned int)raw->entryCount;

    if (raw->slotCount <= 0 || slots > BUNDLE_MAX_SLOTS || (slots & (slots - 1)) != 0)
    {
        return 0;
    }
    if (raw->entryCount < 0 || entries > BUNDLE_MAX_ENTRIES)
    {
        return 0;
    }
    return sizeof(struct bundle_raw_header) + 2u * slots + sizeof(struct bundle_entry) * entries <= bnhdSize;
}

/* Size of the full-path buffers of bundle_Open_51ED88. */
#define BUNDLE_FULL_PATH_SIZE 204

/* Guard (not in the original): @p path, with the data path in front when
 * it is relative, fits the full-path buffers of bundle_Open_51ED88
 * (collapsing "\\\\" pairs only shortens it). */
static int bundle_FullPathFits(const char *path)
{
    size_t length = strlen(path);

    if (length == 0)
    {
        return 0;
    }
    if (*path != '\\' && path[1] != ':')
    {
        length += strlen(lec_DataPath_6B8DD0);
    }
    return length < BUNDLE_FULL_PATH_SIZE;
}

/* ------------------------------------------------------------------ */
/*  Disk-swap prompt + module lifecycle.                                */
/* ------------------------------------------------------------------ */

int __cdecl bundle_DiskSwapPrompt_51E6B0(int diskIndex, int attempt) {
    (void)attempt;  /* the original reads only the first argument */
    printf(PLEASE_INSERT_DISK_D_R_ETRY_F_AIL, diskIndex + 1);
    /* Unbuffered, no-echo console key read as in the original;
     * the game installs its own callback, so this default only runs in
     * console hosts. */
    return _getch() == 'f';
}

int __cdecl bundle_InitBundleModule_51E6D8(struct lec_share *share, void *param) {
    int i;
    bundle_Share_6B89C4 = share;
    bundle_Config_6B8DC8 = param;
    for (i = 0; i < 5; ++i) {
        lec_ConfigStrings_6B89D0[i][0] = 0;
    }
    lec_ConfigStringCount_634838 = 1;
    bundle_Share_6B89C4->RegisterService_50BB16(LECMODULE_INSANE_BUNDLE, &bundle_ModuleVtable_634840);
    bundle_Share_6B89C4->RegisterService_50BB16(DEBUG_INSANE_BUNDLE,     &bundle_DebugVtable_634870);
    bundle_Share_6B89C4->RegisterService_50BB16(FILIO_INSANE_BUNDLE,     &bundle_FilioVtable_634850);
    return 0;
}

int bundle_SetConfig_51E765(int configId, ...) {
    const char *value;
    lec_disk_swap_callback_t callback;
    char *row;
    va_list argPtr;

    va_start(argPtr, configId);
    while (configId) {
        switch (configId) {
        case LEC_CFG_BUNDLE_PATH:
            value = va_arg(argPtr, const char *);
            strcpy(lec_BundlePath_634770, value);
            break;
        case LEC_CFG_DATA_PATH:
            value = va_arg(argPtr, const char *);
            strcpy(lec_DataPath_6B8DD0, value);
            break;
        case LEC_CFG_LOG_PATH:
            value = va_arg(argPtr, const char *);
            strcpy(lec_LogPath_6B8E98, value);
            break;
        case LEC_CFG_DISK_SWAP_CALLBACK:
            callback = va_arg(argPtr, lec_disk_swap_callback_t);
            lec_DiskSwapCallback_634768 = callback;
            break;
        case LEC_CFG_EXTRA_PATH:
            value = va_arg(argPtr, const char *);
            strcpy(lec_ExtraPath_6B8FA8, value);
            break;
        case LEC_CFG_ADD_CONFIG_STRING:
            value = va_arg(argPtr, const char *);
            row = lec_ConfigStrings_6B89D0[lec_ConfigStringCount_634838++];
            strcpy(row, value);
            break;
        default:
            va_end(argPtr);
            return -1;
        }
        configId = va_arg(argPtr, int);
    }
    va_end(argPtr);
    return 0;
}

int bundle_Shutdown_51E8B4(void) {
    bundle_Share_6B89C4->UnregisterService_50BBDE(FILIO_INSANE_BUNDLE);
    bundle_Share_6B89C4->UnregisterService_50BBDE(DEBUG_INSANE_BUNDLE);
    return bundle_Share_6B89C4->UnregisterService_50BBDE(LECMODULE_INSANE_BUNDLE);
}

int bundle_Startup_51E8EB(void) {
    void                        *bundleFile;
    char                         bundlePath[200];
    struct bundle_header        *header;
    int                          i;
    struct bundle_chunk_prologue chunkHeader;
    unsigned int                 bnhdSize;

    bundle_FilioService_6B89C8 = (struct insane_filio_vtable *)
        bundle_Share_6B89C4->GetService_50BC78(FILIO_CHAINTO, bundle_Config_6B8DC8);
    bundle_MemoryService_6B89C0 = (struct memory_buffers_vtable *)
        bundle_Share_6B89C4->GetService_50BC78(MEMORY_BUFFERS, bundle_Config_6B8DC8);
    bundle_DebugService_6B89CC = (struct virtherc_vtable *)
        bundle_Share_6B89C4->GetService_50BC78(VIRTHERC_DEBUG, bundle_Config_6B8DC8);

    if (!bundle_FilioService_6B89C8) {
        bundle_Share_6B89C4->Printf_50C66C(BUNDLE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
        return -1;
    }
    if (!bundle_MemoryService_6B89C0) {
        bundle_Share_6B89C4->Printf_50C66C(BUNDLE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
        return -1;
    }

    list_Init_550A90(&bundle_List_6B8DB8);
    for (i = 0; i < 50; ++i) {
        sprintf(bundlePath, lec_BundlePath_634770, i);
        bundleFile = bundle_FilioService_6B89C8->Open(bundlePath, RB_MODE);
        if (!bundleFile) {
            break;
        }
        /* Guard (not in the original): a file shorter than the prologue is
         * invalid; the binary reads the magic from uninitialised stack. */
        if (bundle_FilioService_6B89C8->Read(bundleFile, &chunkHeader, 16) != 16)
        {
            chunkHeader.bundId = 0;
        }
        if (BUNDLE_BSWAP32(chunkHeader.bundId) == BUNDLE_BUND_MAGIC) {
            bnhdSize = BUNDLE_BSWAP32(chunkHeader.bnhdLength);
            /* Guard (not in the original): a BNHD length outside what a
             * directory can hold makes the bundle invalid instead of an
             * unbounded allocation. */
            if (bnhdSize < sizeof(struct bundle_raw_header) || bnhdSize > BUNDLE_BNHD_MAX_LENGTH)
            {
                bundle_Share_6B89C4->Printf_50C66C(BUNDLE_MODULE_INVALID_BUNDLE_FILE_FOUND);
                bundle_FilioService_6B89C8->Close(bundleFile);
                continue;
            }
            header = (struct bundle_header *)bundle_MemoryService_6B89C0
                ->Alloc_55032D((int)(bnhdSize + 102), BUNDLE_C, 278);
            if (header) {
                /* Guard (not in the original): a truncated directory or
                 * counts that do not fit it make the bundle invalid; the
                 * binary trusts them and later reads past the block. */
                if (bundle_FilioService_6B89C8->Read(bundleFile, &header[1], (int)bnhdSize) != (int)bnhdSize ||
                    !bundle_IsDirectoryValid((const struct bundle_raw_header *)&header[1], bnhdSize))
                {
                    bundle_MemoryService_6B89C0->Free_550477(header, BUNDLE_C, 278);
                    bundle_Share_6B89C4->Printf_50C66C(BUNDLE_MODULE_INVALID_BUNDLE_FILE_FOUND);
                    bundle_FilioService_6B89C8->Close(bundleFile);
                    continue;
                }
                list_Insert_550ABD(&header->node,
                                   (struct list_node *)&bundle_List_6B8DB8.last,
                                   1);
                header->bundleIndex    = i;
                strcpy(header->filename, bundlePath);
                header->headerData     = (struct bundle_raw_header *)&header[1];
                header->entryHashTable = (uint16_t *)((char *)header->headerData + 34);
                header->entries        = (struct bundle_entry *)
                    (header->entryHashTable + header->headerData->slotCount);
                header->baseOffset     = (int)(bnhdSize + 24);
                header->hashMask       = (uint16_t)(header->headerData->slotCount - 1);
                header->openFileHandle = NULL;
                header->currentFilePosition = -1;
            } else {
                bundle_Share_6B89C4->Printf_50C66C(BUNDLE_MODULE_CANNOT_ALLOCATE_MEMORY_FOR_BUNDLE_HEADER);
            }
        } else {
            bundle_Share_6B89C4->Printf_50C66C(BUNDLE_MODULE_INVALID_BUNDLE_FILE_FOUND);
        }
        bundle_FilioService_6B89C8->Close(bundleFile);
    }
    if (lec_LogPath_6B8E98[0]) {
        bundle_LogFile_6B8FA0 = bundle_FilioService_6B89C8->Open(lec_LogPath_6B8E98,
                                                                  WT_MODE);
    }
    return 0;
}

void bundle_Cleanup_51EBD3(void) {
    struct bundle_header *entry;

    if (bundle_LogFile_6B8FA0) {
        bundle_FilioService_6B89C8->Close(bundle_LogFile_6B8FA0);
        bundle_LogFile_6B8FA0 = NULL;
    }
    while (bundle_List_6B8DB8.last
           != (struct list_node *)&bundle_List_6B8DB8) {
        entry = (struct bundle_header *)bundle_List_6B8DB8.last;
        list_Unlink_550B29(bundle_List_6B8DB8.last);
        if (entry) {
            bundle_MemoryService_6B89C0->Free_550477(entry, BUNDLE_C, 345);
        }
    }
    bundle_Share_6B89C4->ReleaseService_50BDBD(bundle_FilioService_6B89C8);
    bundle_Share_6B89C4->ReleaseService_50BDBD(bundle_MemoryService_6B89C0);
    if (bundle_DebugService_6B89CC) {
        bundle_Share_6B89C4->ReleaseService_50BDBD(bundle_DebugService_6B89CC);
    }
}

/* ------------------------------------------------------------------ */
/*  Bundle selection + filename hash.                                   */
/* ------------------------------------------------------------------ */

int bundle_FindLastDataBundle_51EC8A(void) {
    void          *bundleFile;
    char           buffer[52];   /* archive name, then the 16-byte prologue */
    const unsigned char *bytes;
    unsigned int   bundLength;
    unsigned int   bnhdLength;
    int            i;
    int            lastIndex;

    lastIndex = -1;
    for (i = 0; i < 10; ++i) {
        sprintf(buffer, lec_BundlePath_634770, i);
        bundleFile = bundle_FilioService_6B89C8->Open(buffer, RB_MODE);
        if (bundleFile) {
            bundle_FilioService_6B89C8->Read(bundleFile, buffer, 16);
            bytes = (const unsigned char *)buffer;
            bundLength = ((unsigned int)bytes[4] << 24) | ((unsigned int)bytes[5] << 16)
                       | ((unsigned int)bytes[6] << 8)  |  (unsigned int)bytes[7];
            bnhdLength = ((unsigned int)bytes[12] << 24) | ((unsigned int)bytes[13] << 16)
                       | ((unsigned int)bytes[14] << 8)  |  (unsigned int)bytes[15];
            if (bundLength > bnhdLength + 100u) {
                lastIndex = i;
            }
            bundle_FilioService_6B89C8->Close(bundleFile);
        }
    }
    return lastIndex;
}

int __cdecl bundle_HashFilename_51F621(char *filename, unsigned char *headerData) {
    unsigned int hash;
    unsigned int rollingHash;
    int          i;
    int          j;

    hash = (unsigned int)strlen(filename);
    if (!*headerData) {
        for (i = 0; filename[i]; ++i) {
            hash += (unsigned int)bundle_CrtToupper((signed char)filename[i]);
        }
    } else {
        rollingHash = 0xABCD;
        for (j = 0; filename[j]; ++j) {
            rollingHash = rollingHash * 37
                        + (unsigned int)bundle_CrtToupper((signed char)filename[j]);
            hash ^= rollingHash;
        }
    }
    return (int)hash;
}

/* ------------------------------------------------------------------ */
/*  bundle_Open                                                         */
/* ------------------------------------------------------------------ */

struct bundle_file_handle *__cdecl bundle_Open_51ED88(char *path, char *mode) {
    struct bundle_file_handle *handle;
    struct bundle_header      *closeIter;
    struct bundle_header      *bundle;
    char                       extraPath[200];
    char fullPath[BUNDLE_FULL_PATH_SIZE];
    char encodedName[BUNDLE_FULL_PATH_SIZE];
    char                      *relPath;
    int                        hash;
    int                        startSlot;
    int                        pos;
    int                        idx;
    int                        pass;
    int                        mainBundleIndex;
    int pathFits;

    mainBundleIndex = -1;
    hash = 0;  /* uninitialised in the original; only read after hashing */

    /* Disk-swap invalidation path: close every bundle's archive file,
     * leave the list intact. */
    if (!strcmp(path, PRE_DISK_SWAP)) {
        for (closeIter = (struct bundle_header *)bundle_List_6B8DB8.first;
             closeIter != (struct bundle_header *)&bundle_List_6B8DB8.last;
             closeIter = (struct bundle_header *)closeIter->node.next) {
            if (closeIter->openFileHandle) {
                bundle_FilioService_6B89C8->Close(closeIter->openFileHandle);
                closeIter->openFileHandle = NULL;
            }
        }
        if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
            bundle_DebugService_6B89CC->Printf_5B8A7E(CLOSING_ALL_BUNDLES);
        }
        return NULL;
    }

    handle = (struct bundle_file_handle *)bundle_MemoryService_6B89C0
        ->Alloc_55032D(16, BUNDLE_C, 458);
    if (!handle) {
        if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
            bundle_DebugService_6B89CC->Printf_5B8A7E(BUNDLER_MEMORY_ALLOC_FAIL);
        }
        return NULL;
    }
    handle->chainHandle = NULL;

    /* Guard (not in the original): the full path is built in fixed
     * buffers. When it does not fit, the extra path and the bundles are
     * skipped and the raw path goes to the next FILIO layer; the binary
     * overruns the stack buffers. */
    pathFits = bundle_FullPathFits(path);

    /* ExtraPath override: compose @p path against DataPath (collapsing
     * every "\\\\" pair), drop a leading "X:", open ExtraPath + rest. */
    if (lec_ExtraPath_6B8FA8[0] && pathFits)
    {
        if (*path == '\\' || path[1] == ':') {
            fullPath[0] = 0;
        } else {
            strcpy(fullPath, lec_DataPath_6B8DD0);
        }
        idx = 0;
        pos = (int)strlen(fullPath);
        while (1) {
            if (path[idx] != '\\' || path[idx + 1] != '\\') {
                fullPath[pos++] = path[idx];
            }
            if (!path[idx]) {
                break;
            }
            ++idx;
        }
        relPath = &fullPath[fullPath[1] != ':' ? 0 : 2];
        /* Guard (not in the original): extra path + relative path must fit. */
        if (strlen(lec_ExtraPath_6B8FA8) + strlen(relPath) < sizeof(extraPath))
        {
            strcpy(extraPath, lec_ExtraPath_6B8FA8);
            strcat(extraPath, relPath);
            handle->chainHandle = bundle_FilioService_6B89C8->Open(extraPath, mode);
        }
        if (handle->chainHandle) {
            if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
                bundle_DebugService_6B89CC->Printf_5B8A7E(OPEN_UNBUNDLED_S_S, mode, path);
            }
            return handle;
        }
    }

    /* Bundle search only for read-only modes: [0] 'r'/'R', [1] != '+',
     * and ([1] == 0 or [2] != '+'). */
    if (pathFits &&
        (struct bundle_header *)bundle_List_6B8DB8.first != (struct bundle_header *)&bundle_List_6B8DB8.last &&
        (*mode == 'r' || *mode == 'R') && mode[1] != '+' && (!mode[1] || mode[2] != '+'))
    {
        if (*path == '\\' || path[1] == ':') {
            fullPath[0] = 0;
        } else {
            strcpy(fullPath, lec_DataPath_6B8DD0);
        }
        idx = 0;
        pos = (int)strlen(fullPath);
        while (1) {
            if (path[idx] != '\\' || path[idx + 1] != '\\') {
                fullPath[pos++] = path[idx];
            }
            if (!path[idx]) {
                break;
            }
            ++idx;
        }
        relPath = &fullPath[fullPath[1] != ':' ? 0 : 2];

        if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
            /* Deviation: the original prints (bundle->hashMask & hash) from the
             * locals bundle and hash before either is assigned (stack
             * contents). The port prints with bundle = first list entry
             * and hash = 0. */
            bundle = (struct bundle_header *)bundle_List_6B8DB8.first;
            bundle_DebugService_6B89CC->Printf_5B8A7E(LOOKING_FOR_FILE_S_HASH_HX, relPath,
                                                      hash & bundle->hashMask);
        }
        if (bundle_LogFile_6B8FA0) {
            bundle_FilioService_6B89C8->Write(bundle_LogFile_6B8FA0,
                                              relPath, (unsigned int)strlen(relPath));
            bundle_FilioService_6B89C8->Write(bundle_LogFile_6B8FA0,
                                              (char *)LOG_NEWLINE,
                                              (unsigned int)strlen(LOG_NEWLINE));
        }

        /* Hash mode comes from the first bundle's BNHD payload. */
        if ((struct bundle_header *)bundle_List_6B8DB8.first
            != (struct bundle_header *)&bundle_List_6B8DB8.last) {
            hash = bundle_HashFilename_51F621(
                relPath,
                (unsigned char *)((struct bundle_header *)bundle_List_6B8DB8.first)->headerData);
        }

        /* No archive open: find the last data bundle for pass 1. */
        for (bundle = (struct bundle_header *)bundle_List_6B8DB8.first;
             bundle != (struct bundle_header *)&bundle_List_6B8DB8.last;
             bundle = (struct bundle_header *)bundle->node.next) {
            if (bundle->openFileHandle) {
                break;
            }
        }
        if (bundle == (struct bundle_header *)&bundle_List_6B8DB8.last) {
            mainBundleIndex = bundle_FindLastDataBundle_51EC8A();
        }

        /* Three-pass search:
         *   pass 0: bundles with an open archive file
         *   pass 1: closed bundles with bundleIndex == mainBundleIndex
         *   pass 2: closed bundles with bundleIndex != mainBundleIndex */
        for (pass = 0; pass < 3; ++pass) {
            for (bundle = (struct bundle_header *)bundle_List_6B8DB8.first;
                 bundle != (struct bundle_header *)&bundle_List_6B8DB8.last;
                 bundle = (struct bundle_header *)bundle->node.next) {

                if (!((pass == 0 && bundle->openFileHandle)
                      || (pass == 1 && !bundle->openFileHandle
                          && bundle->bundleIndex == mainBundleIndex)
                      || (pass == 2 && !bundle->openFileHandle
                          && bundle->bundleIndex != mainBundleIndex))) {
                    continue;
                }

                /* XOR-encode the uppercased name including the
                 * terminator (which becomes the key byte). */
                for (pos = 0; ; ++pos) {
                    encodedName[pos] = (char)(bundle_CrtToupper((signed char)relPath[pos])
                                              ^ bundle->headerData->xorKey);
                    if (!relPath[pos]) {
                        break;
                    }
                }

                if (bundle->entryHashTable) {
                    startSlot = bundle->entryHashTable[bundle->hashMask & hash];
                } else {
                    startSlot = 0;
                }

                for (idx = startSlot; idx < bundle->headerData->entryCount; ++idx) {
                    const char *entryName = bundle->entries[idx].encryptedName;
                    /* Walk until either side reaches the key byte or
                     * the bytes differ; match when both end together.
                     * Guard (not in the original): the walk stops at the end
                     * of the 200-byte name field, so a name without its
                     * terminator matches nothing; the binary reads on into
                     * the next entries. */
                    for (pos = 0; pos < (int)sizeof(bundle->entries[idx].encryptedName) &&
                                  encodedName[pos] != bundle->headerData->xorKey &&
                                  entryName[pos] != bundle->headerData->xorKey && entryName[pos] == encodedName[pos];
                         ++pos)
                    {
                        ;
                    }
                    if (pos < (int)sizeof(bundle->entries[idx].encryptedName) &&
                        encodedName[pos] == bundle->headerData->xorKey && entryName[pos] == bundle->headerData->xorKey)
                    {
                        handle->readPosition = 0;
                        handle->bundleHeader = bundle;
                        handle->entryData    = &bundle->entries[idx];
                        return handle;
                    }
                }
            }
        }
    }

    /* Chain fallback with the raw path. */
    handle->chainHandle = bundle_FilioService_6B89C8->Open(path, mode);
    if (handle->chainHandle) {
        if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
            bundle_DebugService_6B89CC->Printf_5B8A7E(OPEN_UNBUNDLED_S_S, mode, path);
        }
        return handle;
    }
    if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
        bundle_DebugService_6B89CC->Printf_5B8A7E(CANNOT_FIND_S_S, mode, path);
    }
    if (handle) {
        bundle_MemoryService_6B89C0->Free_550477(handle, BUNDLE_C, 659);
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/*  FILIO vtable slots.                                                */
/* ------------------------------------------------------------------ */

void __cdecl bundle_CloseHandle_51F6D7(struct bundle_file_handle *handle) {
    if (handle->chainHandle) {
        bundle_FilioService_6B89C8->Close(handle->chainHandle);
    }
    if (handle) {
        bundle_MemoryService_6B89C0->Free_550477(handle, BUNDLE_C, 684);
    }
}

int __cdecl bundle_Read_51F725(struct bundle_file_handle *handle, void *buffer, int size) {
    int result;

    if (handle->chainHandle) {
        return bundle_FilioService_6B89C8->Read(handle->chainHandle, buffer, size);
    }
    /* Guard (not in the original): an entry with a negative offset or
     * length, or one that ends past INT_MAX in the archive, reads nothing;
     * the remaining length is compared without the overflowing sum. */
    if (handle->entryData->dataOffset < 0 || handle->entryData->dataLength < 0 ||
        handle->entryData->dataOffset > INT_MAX - handle->bundleHeader->baseOffset - handle->entryData->dataLength)
    {
        return 0;
    }
    if (size > handle->entryData->dataLength - handle->readPosition)
    {
        size = handle->entryData->dataLength - handle->readPosition;
    }
    if (size <= 0) {
        return 0;
    }
    if (!handle->bundleHeader->openFileHandle
        && bundle_ReopenFile_51FA04(handle->bundleHeader)) {
        return 0;
    }
    {
        int targetPos = handle->readPosition
                      + handle->entryData->dataOffset
                      + handle->bundleHeader->baseOffset;
        if (handle->bundleHeader->currentFilePosition != targetPos) {
            handle->bundleHeader->currentFilePosition = targetPos;
            bundle_FilioService_6B89C8->Seek(handle->bundleHeader->openFileHandle,
                                             targetPos, 0);
        }
    }
    result = bundle_FilioService_6B89C8->Read(handle->bundleHeader->openFileHandle,
                                              buffer, size);
    handle->bundleHeader->currentFilePosition += result;
    handle->readPosition += result;
    return result;
}

int __cdecl bundle_Write_51F86C(struct bundle_file_handle *handle, void *data, int size) {
    if (handle->chainHandle) {
        return (int)bundle_FilioService_6B89C8->Write(handle->chainHandle,
                                                     data, (unsigned int)size);
    }
    return 0;
}

int __cdecl bundle_Tell_51F89F(struct bundle_file_handle *handle) {
    if (handle->chainHandle) {
        return bundle_FilioService_6B89C8->Tell(handle->chainHandle);
    }
    return handle->readPosition;
}

int __cdecl bundle_Seek_51F8CF(struct bundle_file_handle *handle, int offset, int origin) {
    if (handle->chainHandle) {
        return bundle_FilioService_6B89C8->Seek(handle->chainHandle, offset, origin);
    }
    switch (origin) {
    case 0:
        handle->readPosition = offset;
        break;
    case 1:
        handle->readPosition += offset;
        break;
    case 2:
        handle->readPosition = handle->entryData->dataLength + offset;
        break;
    }
    if (handle->readPosition < 0) {
        handle->readPosition = 0;
    }
    if (handle->readPosition > handle->entryData->dataLength) {
        handle->readPosition = handle->entryData->dataLength;
        /* No return statement in the original: eax holds entryData. */
        return (int)(intptr_t)handle->entryData;
    }
    /* No return statement in the original: eax holds the handle. */
    return (int)(intptr_t)handle;
}

int __cdecl bundle_GetSize_51F989(struct bundle_file_handle *handle) {
    int result = (int)(intptr_t)handle;
    if (handle->chainHandle) {
        return bundle_FilioService_6B89C8->GetSize(handle->chainHandle);
    }
    /* No return statement in the original: eax holds the handle. */
    return result;
}

/* ------------------------------------------------------------------ */
/*  Debug vtable.                                                      */
/* ------------------------------------------------------------------ */

char *__cdecl bundle_DebugGetInfo_51F9B1(int infoType) {
    switch (infoType) {
    case 0: return FILE_BUNDLER;
    case 1: return INSANE_FILE_BUNDLER_DEBUG;
    case 2: return THE_DEBUGGING_INTERFACE;
    default: return bundle_EmptyString_6B9070;
    }
}

int __cdecl bundle_DebugSetFlags_51F9ED(int flags) {
    bundle_DebugFlags_6B8DCC = flags;
    return flags;
}

int bundle_DebugGetFlags_51F9FA(void) {
    return bundle_DebugFlags_6B8DCC;
}

/* ------------------------------------------------------------------ */
/*  Bundle archive reopen (prefix retry loop).                          */
/* ------------------------------------------------------------------ */

int __cdecl bundle_ReopenFile_51FA04(struct bundle_header *header) {
    struct bundle_header *scan;
    char                  path[264];
    int                   prefixIndex;
    int                   attempt;

    attempt = 0;
    if (header->openFileHandle) {
        return 0;
    }

    /* Only one archive file is open at a time: close all others. */
    for (scan = (struct bundle_header *)bundle_List_6B8DB8.first;
         scan != (struct bundle_header *)&bundle_List_6B8DB8.last;
         scan = (struct bundle_header *)scan->node.next) {
        if (scan->openFileHandle) {
            bundle_FilioService_6B89C8->Close(scan->openFileHandle);
            scan->openFileHandle = NULL;
        }
    }

    do {
        for (prefixIndex = 0; prefixIndex < lec_ConfigStringCount_634838; ++prefixIndex) {
            sprintf(path, S_S, lec_ConfigStrings_6B89D0[prefixIndex], header->filename);
            header->openFileHandle = bundle_FilioService_6B89C8->Open(path, RB_MODE);
            if (header->openFileHandle) {
                if (bundle_DebugService_6B89CC
                    && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
                    bundle_DebugService_6B89CC->Printf_5B8A7E(OPENING_BUNDLE_S, path);
                }
                bundle_FilioService_6B89C8->Seek(header->openFileHandle, 0, 2);
                header->currentFilePosition =
                    bundle_FilioService_6B89C8->Tell(header->openFileHandle);
                if (header->currentFilePosition > header->baseOffset) {
                    return 0;
                }
                bundle_FilioService_6B89C8->Close(header->openFileHandle);
                header->openFileHandle = NULL;
            }
        }
        if (bundle_DebugService_6B89CC && (bundle_DebugFlags_6B8DCC & 0x80000) != 0) {
            bundle_DebugService_6B89CC->Printf_5B8A7E(FAILED_OPENING_BUNDLE_S, header->filename);
        }
    } while (!lec_DiskSwapCallback_634768(header->bundleIndex, attempt++));
    return -1;
}
