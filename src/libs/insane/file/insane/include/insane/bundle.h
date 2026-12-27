#pragma once

/**
 * @file bundle.h
 * @brief INSANE Bundle module -- BUNDLE.nnn archive access.
 *
 * Registers @c FILIO=insane_bundle + @c DEBUG=insane_bundle +
 * @c LECMODULE=insane_bundle. On @c Startup the module scans the
 * archive names produced by @ref lec_BundlePath_634770 (default
 * "BUNDLE.%03d") for indices 0..49, stopping at the first name that
 * cannot be opened, and loads the BNHD chunk of every archive whose
 * file starts with the 'BUND' tag onto an internal track list. On
 * @c Open it walks a 3-pass search (bundles with an open archive file
 * -> the last data-carrying bundle -> every other bundle) performing a
 * hashed, XOR-obfuscated, case-insensitive filename match, falling back
 * to the lower FILIO chain when the bundle search misses.
 *
 * Archive layout (IFF-like, chunk tags and lengths big-endian):
 * @code
 *   +0x00  'BUND'   +0x04 BUND length (file size - 8)
 *   +0x08  'BNHD'   +0x0C BNHD length (n)
 *   +0x10  BNHD payload (n bytes, little-endian fields):
 *          struct bundle_raw_header                     (0x22 bytes)
 *          uint16_t hashTable[slotCount]                (first entry per slot)
 *          struct bundle_entry entries[entryCount]      (252 bytes each)
 *   +0x10+n 'BNDT'  BNDT length, then the file data (dataOffset is
 *          relative to file offset n + 24)
 * @endcode
 * An archive with BUND length <= BNHD length + 100 carries no file data
 * (header-only bundle).
 *
 * Dependencies:
 *   - @c FILIO.chainto    (lower FILIO layer)
 *   - @c MEMORY.buffers   (buffer-pool allocator)
 *   - @c VIRTHERC.debug   (optional; debug traces)
 *
 * Configuration is written by @ref bundle_SetConfig_51E765 into the
 * @c lec_* globals (bundle path, data path, log path, extra path,
 * search-prefix rows) and @ref lec_DiskSwapCallback_634768.
 *
 * Namespace prefix: bundle_ (module functions), lec_ (config globals).
 * Original source file: D:\Scoundrel\Libs\insane\source\FILE\Bundle.c
 */

#include <stddef.h>
#include <stdint.h>

#include "lecshare/types.h"
#include "lecshare/config.h"  /* lec_BundlePath, lec_DataPath, ... */
#include "insane/filio.h"
#include "insane/memory.h"
#include "insane/cache.h"   /* struct virtherc_vtable (forward) */
#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations for types defined in the internal header. */
struct list_head;

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Archive prologue: the first 16 bytes of a BUNDLE file. All
 *        four fields are stored big-endian.
 *
 * Original: read as a 16-byte local buffer by bundle_Startup and
 * bundle_FindLastDataBundle (Bundle.c).
 */
struct bundle_chunk_prologue {
    uint32_t bundId;      /* +0x00 'BUND' (0x42554E44 after byte swap) */
    uint32_t bundLength;  /* +0x04 file size - 8 */
    uint32_t bnhdId;      /* +0x08 'BNHD' */
    uint32_t bnhdLength;  /* +0x0C BNHD payload size */
};

/**
 * @brief Fixed 0x22-byte prefix of the BNHD payload. Little-endian,
 *        unaligned fields.
 *
 * @c hashMode selects the filename hash (non-zero: rolling hash, see
 * @ref bundle_HashFilename_51F621); @c slotCount is the hash-table size
 * (a power of two); @c entryCount bounds the entry search; @c xorKey
 * obfuscates every entry name.
 *
 * Original: bundle_raw_header (Bundle.c)
 */
#pragma pack(push, 1)
struct bundle_raw_header {
    uint8_t hashMode;     /* +0x00 0x0C in the shipped archives */
    uint8_t reserved_01[5]; /* +0x01 never read; zero in the shipped archives */
    int32_t slotCount;    /* +0x06 hash slots (0x8000 shipped) */
    int32_t entryCount;   /* +0x0A number of bundle_entry records */
    char    xorKey;       /* +0x0E name XOR key (0xAA shipped); sign-extended on read */
    uint8_t reserved_0F[19]; /* +0x0F never read; zero in the shipped archives */
};
#pragma pack(pop)

_Static_assert(sizeof(struct bundle_raw_header) == 0x22,                "bundle_raw_header size");
_Static_assert(offsetof(struct bundle_raw_header, hashMode)   == 0x00, "bundle_raw_header.hashMode offset");
_Static_assert(offsetof(struct bundle_raw_header, reserved_01) == 0x01, "bundle_raw_header.reserved_01 offset");
_Static_assert(offsetof(struct bundle_raw_header, slotCount)  == 0x06, "bundle_raw_header.slotCount offset");
_Static_assert(offsetof(struct bundle_raw_header, entryCount) == 0x0A, "bundle_raw_header.entryCount offset");
_Static_assert(offsetof(struct bundle_raw_header, xorKey)     == 0x0E, "bundle_raw_header.xorKey offset");
_Static_assert(offsetof(struct bundle_raw_header, reserved_0F) == 0x0F, "bundle_raw_header.reserved_0F offset");
_Static_assert(sizeof(struct bundle_chunk_prologue) == 16,              "bundle_chunk_prologue size");

/**
 * @brief Per-file entry inside a bundle. 252 bytes each; the entries
 *        array sits directly inside the BNHD payload.
 *
 * @c encryptedName bytes are the uppercased name XORed with
 * @c bundle_raw_header.xorKey; the terminator is stored as the key byte
 * itself (0 ^ key), and comparison walks until both sides reach the key
 * byte. @c dataOffset is relative to @c bundle_header.baseOffset.
 *
 * Original: bundle_entry (Bundle.c)
 */
struct bundle_entry {
    char encryptedName[200];
    int  dataLength;
    int  dataOffset;
    char reserved_D0[44]; /* +0xD0 never read; zero in the shipped archives */
};

/**
 * @brief Per-bundle header (102 bytes, packed). Allocated by
 *        @ref bundle_Startup_51E8EB together with the BNHD payload,
 *        which follows it in the same block (@c headerData == @c &hdr[1]).
 *
 * @c hashMask is @c slotCount - 1 and masks the filename hash into a
 * @c entryHashTable slot. @c openFileHandle is the archive file opened
 * on demand by @ref bundle_ReopenFile_51FA04; @c currentFilePosition
 * caches its file position (-1 = unknown).
 *
 * Original: bundle_header (Bundle.c)
 */
#pragma pack(push, 1)
struct bundle_header {
    struct list_node          node;                /* +0x00 list node (prev/next) */
    char                      filename[64];        /* +0x08 archive name */
    int                       bundleIndex;         /* +0x48 index passed to the path format */
    struct bundle_raw_header *headerData;          /* +0x4C BNHD payload (this + 0x66) */
    uint16_t                 *entryHashTable;      /* +0x50 headerData + 0x22 */
    struct bundle_entry      *entries;             /* +0x54 entryHashTable + slotCount */
    int                       baseOffset;          /* +0x58 BNHD length + 24 = BNDT payload offset */
    uint16_t                  hashMask;            /* +0x5C slotCount - 1 */
    void                     *openFileHandle;      /* +0x5E unaligned ptr */
    int                       currentFilePosition; /* +0x62 unaligned int */
};
#pragma pack(pop)

/**
 * @brief Per-open handle (16 bytes). Allocated by
 *        @ref bundle_Open_51ED88 and freed by
 *        @ref bundle_CloseHandle_51F6D7.
 *
 * A non-NULL @c chainHandle means "unbundled" -- every op delegates
 * to the lower FILIO. When @c chainHandle is NULL the @c bundleHeader
 * + @c entryData + @c readPosition triple locates the bytes inside
 * the archive file.
 *
 * Original: bundle_file_handle (Bundle.c)
 */
struct bundle_file_handle {
    void                 *chainHandle;
    int                   readPosition;
    struct bundle_header *bundleHeader;
    struct bundle_entry  *entryData;
};

/**
 * @brief 3-slot debug vtable published as @c DEBUG=insane_bundle.
 * Original: bundle_debug_vtable (Bundle.c)
 */
struct bundle_debug_vtable {
    char *(__cdecl *GetInfo_51F9B1)(int infoType);
    int   (__cdecl *SetFlags_51F9ED)(int flags);
    int   (__cdecl *GetFlags_51F9FA)(void);
};

/**
 * @brief Disk-swap callback type stored in @ref lec_DiskSwapCallback_634768.
 *
 * Called by @ref bundle_ReopenFile_51FA04 with the bundle index and a
 * retry counter starting at 0. Returns 0 to retry, non-zero to give up.
 */
typedef int (__cdecl *lec_disk_swap_callback_t)(int diskIndex, int attempt);

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Default disk-swap callback: prints "Please insert Disk #n" (@p diskIndex + 1) and reads one
 *        key without echo.
 * @param diskIndex Bundle index of the archive that could not be opened.
 * @param attempt Retry counter; ignored.
 * @return 1 (give up) when the key is lowercase 'f', otherwise 0 (retry).
 */
int __cdecl bundle_DiskSwapPrompt_51E6B0(int diskIndex, int attempt);

/**
 * @brief Module Init -- clear the 5 search-prefix rows, set @ref lec_ConfigStringCount_634838 to 1 (row
 *        0 = empty prefix), register @c LECMODULE, @c DEBUG and @c FILIO services.
 * @param share Shared service registry.
 * @param param Fallback configuration string for @c GetService.
 * @return Always 0.
 */
int __cdecl bundle_InitBundleModule_51E6D8(struct lec_share *share, void *param);

/**
 * @brief Set one or more bundle configuration values.
 * @param configId First config ID; 0 terminates.
 * @param ... Alternating values + follow-up IDs.
 * @return 0 on success; -1 at the first unknown ID (pairs already processed stay applied).
 * @details Takes @c (enum lec_config_id, value) pairs terminated by @c LEC_CFG_END. Value types: paths
 *          (1, 2, 3, 5) and config rows (6) take @c const @c char*, the callback (4) takes a @ref
 *          lec_disk_swap_callback_t. No length checks; id 6 has no row bound.
 */
int bundle_SetConfig_51E765(int configId, ...);

/**
 * @brief Unregister all three services.
 * @return Result of the last UnregisterService call.
 */
int bundle_Shutdown_51E8B4(void);

/**
 * @brief Resolve @c FILIO.chainto + @c MEMORY.buffers + optional @c VIRTHERC.debug, initialise the
 *        bundle track list, and load the BNHD chunk of every archive @c sprintf(lec_BundlePath, i), i =
 *        0..49, until the first name that fails to open.
 * @return 0 on success; -1 if FILIO or MEMORY is unavailable.
 * @details Files without the 'BUND' tag are reported and skipped. Opens the log file when @c
 *          lec_LogPath_6B8E98 is set.
 *
 * Original: Bundle.c
 */
int bundle_Startup_51E8EB(void);

/**
 * @brief Close the log file, drain the bundle track list freeing every header, release the FILIO,
 *        MEMORY and (if held) DEBUG services.
 * @details Archive files still open in @c openFileHandle are not closed.
 *
 * Original: Bundle.c
 */
void bundle_Cleanup_51EBD3(void);

/**
 * @brief Return the highest index 0..9 whose archive (@c sprintf(lec_BundlePath, i)) opens and carries
 *        file data: BUND length > BNHD length + 100 (unsigned compare).
 * @return Index of the last data bundle, or -1 when none qualifies.
 */
int bundle_FindLastDataBundle_51EC8A(void);

/** Size of a buffer for @ref bundle_GetFullPath, terminator included. */
#define BUNDLE_FULL_PATH_SIZE 204

/**
 * @brief Build the full path under which the bundles hold a file.
 * @param path Path as the game opens it.
 * @param fullPath Receives the full path, or an empty string when the result is 0.
 * @return 1, or 0 when @p path is empty or, with the data path, too long for the buffer.
 * @details A path that starts with neither a backslash nor a drive gets the data path in front. Repeated backslashes
 *          in @p path become one, and a drive ("X:") is cut off. The case stays as it is; the names in a bundle are
 *          upper case.
 */
int bundle_GetFullPath(const char *path, char fullPath[BUNDLE_FULL_PATH_SIZE]);

/**
 * @brief Open a file: below the extra path, in the bundles, or in the next layer.
 * @param path Path to open. "$PRE_DISK_SWAP$" closes the archive files and opens nothing.
 * @param mode Mode string of @c fopen. Only a read-only mode looks in the bundles.
 * @return New 16-byte handle, or NULL.
 * @details The search order of the bundles: one whose archive file is open, the main data bundle, the others in the
 *          order of their numbers.
 *
 * Original: Bundle.c
 */
struct bundle_file_handle *__cdecl bundle_Open_51ED88(char *path, char *mode);

/**
 * @brief Filename hash used by the bundle entry lookup.
 * @param filename Name to hash.
 * @param headerData BNHD payload; byte 0 is the hash mode.
 * @return The hash (32-bit, wrapping).
 * @details Starts at @c strlen(filename). Every character is uppercased with C-locale @c toupper
 *          semantics on its sign-extended value (only 'a'..'z' change; bytes >= 0x80 contribute
 *          negative values): - @c headerData[0] != 0: @c rolling = 0xABCD, then per character @c
 *          rolling = rolling * 37 + c and @c hash ^= rolling. - @c headerData[0] == 0: @c hash += c.
 */
int __cdecl bundle_HashFilename_51F621(char *filename, unsigned char *headerData);

/**
 * @brief Close handle: delegate @c chainHandle close to lower FILIO (if set) and free the 16-byte
 *        block.
 * @param handle Handle from @ref bundle_Open_51ED88.
 *
 * Original: Bundle.c
 */
void __cdecl bundle_CloseHandle_51F6D7(struct bundle_file_handle *handle);

/**
 * @brief Read.
 * @return Bytes read, or 0.
 * @details Unbundled: passthrough. Bundled: clamp to @c entryData->dataLength - @c readPosition, reopen
 *          the archive if closed, seek to @c baseOffset + @c entryData->dataOffset + @c readPosition
 *          when the cached position differs, read into @p buffer, advance both cursors by the result.
 */
int __cdecl bundle_Read_51F725(struct bundle_file_handle *handle, void *buffer, int size);

/**
 * @brief Write.
 * @details Bundled entries are read-only (returns 0); unbundled passes through to lower FILIO.
 */
int __cdecl bundle_Write_51F86C(struct bundle_file_handle *handle, void *data, int size);

/**
 * @brief Tell (tracked readPosition / delegate).
 */
int __cdecl bundle_Tell_51F89F(struct bundle_file_handle *handle);

/**
 * @brief Seek.
 * @return Unbundled: lower Seek result. Bundled: not a position -- the handle pointer as @c int, or the
 *         @c entryData pointer as @c int when the position was clamped to @c dataLength.
 * @details Unbundled: returns the lower FILIO Seek result. Bundled: origin 0 sets, 1 adds, 2 sets
 *          relative to @c entryData->dataLength; any other origin leaves @c readPosition unchanged. The
 *          position is then clamped to @c [0, dataLength].
 */
int __cdecl bundle_Seek_51F8CF(struct bundle_file_handle *handle, int offset, int origin);

/**
 * @brief Flush.
 * @details Unbundled: passthrough. Bundled: returns the handle pointer as @c int, not @c
 *          entryData->dataLength.
 */
int __cdecl bundle_Flush_51F989(struct bundle_file_handle *handle);

/**
 * @brief Debug vtable: info strings (0=name, 1=desc, 2=detail, else "").
 */
char *__cdecl bundle_DebugGetInfo_51F9B1(int infoType);

/**
 * @brief Debug vtable: set flags, return new value.
 */
int __cdecl bundle_DebugSetFlags_51F9ED(int flags);

/**
 * @brief Debug vtable: read flags.
 */
int bundle_DebugGetFlags_51F9FA(void);

/**
 * @brief Open @p header's archive on demand.
 * @return 0 on success (or when already open), -1 when the callback gives up.
 * @details Closes every open archive file of the track list first (only one is open at a time), then
 *          tries @c lec_ConfigStrings_6B89D0[j] + @c header->filename for each prefix row. A file is
 *          accepted when its size (Seek end + Tell) is greater than @c baseOffset (signed). When every
 *          prefix fails, calls @c lec_DiskSwapCallback_634768(header->bundleIndex, attempt++) (attempt
 *          starts at 0) and retries the prefixes while it returns 0.
 */
int __cdecl bundle_ReopenFile_51FA04(struct bundle_header *header);

/* ------------------------------------------------------------------ */
/*  Module vtables + state globals (declared extern; defined in .c)    */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable         bundle_ModuleVtable_634840;
extern struct insane_filio_vtable       bundle_FilioVtable_634850;
extern struct bundle_debug_vtable       bundle_DebugVtable_634870;

extern struct memory_buffers_vtable    *bundle_MemoryService_6B89C0;
extern struct lec_share                *bundle_Share_6B89C4;
extern struct insane_filio_vtable      *bundle_FilioService_6B89C8;
extern struct virtherc_vtable          *bundle_DebugService_6B89CC;
extern void                            *bundle_Config_6B8DC8;

extern int                              bundle_DebugFlags_6B8DCC;
extern void                            *bundle_LogFile_6B8FA0;
extern char                             bundle_EmptyString_6B9070[4];

/**
 * @brief Disk-swap callback used by @ref bundle_ReopenFile_51FA04.
 *        Statically initialised to @ref bundle_DiskSwapPrompt_51E6B0;
 *        replaced via @ref bundle_SetConfig_51E765 id 4.
 *
 * Original: lec_DiskSwapCallback (@ 0x634768)
 */
extern lec_disk_swap_callback_t         lec_DiskSwapCallback_634768;

/* The lec_BundlePath / lec_DataPath / lec_LogPath / lec_ExtraPath /
 * lec_ConfigStrings / lec_ConfigStringCount declarations come from
 * lecshare/config.h (included above). */

#ifdef __cplusplus
}
#endif
