#pragma once

/**
 * @file imagebank.h
 * @brief IMAGEBANK -- the cached multi-image bank service consumed by the
 *        GRAPHIC SCROBJECT driver (sgfx). Publishes the 8-slot
 *        @c insane_imagebank_vtable (@c imagebank_ImagebankVtable_639628)
 *        bound into the @c IMAGEBANK=insane service slot
 *        (@ref insane_ImageBank_708620).
 *
 * A bank owns a contiguous heap block: a 32-byte handle header, followed
 * by a cache-slot array (16 bytes each) and an image-entry array
 * (20 bytes each, over-allocated by 10 entries). Image pixels are stored
 * per entry either raw (storageFormat 3) or RLE-compressed
 * (storageFormat 2); @ref imagebank_AcquireBitmap_551E27 lazily decodes a
 * requested frame into a bitmap cache slot with LRU eviction.
 *
 * The two @c image_ cache helpers (@ref image_SaveBack_552204 and
 * @ref image_LoadIntoCache_552380) physically live in Image.c in the
 * original and operate on imagebank's structs; they are folded into this
 * library.
 *
 * Namespace prefix: imagebank_ / image_
 * Original source file: Image.c (F:\btm\INSANE\source\RESOURCE\Image.c)
 */

#include <stddef.h>           /* offsetof for the layout guards */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct insane_bitmap_vtable */
#include "insane/services.h"  /* struct insane_imagebank_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 16-byte LRU cache slot -- holds a decoded bitmap for one image.
 *
 * @c bitmap is the first field so that @c &cacheSlot doubles as the
 * @c insane_bitmap** handle passed to the BITMAP service's Create/Free
 * slots. @c imageIndex is -1 when the slot is empty. @c flags carries
 * the dirty (bit 1) / keep-resident (bit 2) state; @c age is the LRU counter
 * (incremented on every acquire, reset to 0 on touch).
 *
 * Original: imagebank_cache_slot (Image.c).
 */
struct imagebank_cache_slot {
    struct insane_bitmap *bitmap;     /**< +0x00 Decoded frame bitmap (NULL = empty). */
    int                   imageIndex; /**< +0x04 Image entry this slot caches (-1 = none). */
    int                   flags;      /**< +0x08 Dirty (bit 1) / keep-resident (bit 2) state. */
    int                   age;        /**< +0x0C LRU age counter. */
};
_Static_assert(sizeof(struct imagebank_cache_slot) == 16, "imagebank_cache_slot must be 16 bytes");
_Static_assert(offsetof(struct imagebank_cache_slot, bitmap) == 0x00, "imagebank_cache_slot.bitmap @ 0x00");
_Static_assert(offsetof(struct imagebank_cache_slot, imageIndex) == 0x04, "imagebank_cache_slot.imageIndex @ 0x04");
_Static_assert(offsetof(struct imagebank_cache_slot, flags) == 0x08, "imagebank_cache_slot.flags @ 0x08");
_Static_assert(offsetof(struct imagebank_cache_slot, age) == 0x0C, "imagebank_cache_slot.age @ 0x0C");

/**
 * @brief 20-byte image entry -- one logical image's metadata + storage.
 *
 * @c storageFormat selects how @c rawData encodes the pixels: 2 = RLE
 * compressed, 3 = raw copy, 0 = none. @c dataSize is the byte count of
 * @c rawData.
 *
 * Original: imagebank_image (Image.c).
 */
struct imagebank_image {
    int   width;          /**< +0x00 Image width in pixels. */
    int   height;         /**< +0x04 Image height in pixels. */
    int   storageFormat;  /**< +0x08 0=none, 2=RLE, 3=raw. */
    int   dataSize;       /**< +0x0C Byte size of rawData. */
    void *rawData;        /**< +0x10 Stored pixel data (NULL = none). */
};
_Static_assert(sizeof(struct imagebank_image) == 20, "imagebank_image must be 20 bytes");
_Static_assert(offsetof(struct imagebank_image, width) == 0x00, "imagebank_image.width @ 0x00");
_Static_assert(offsetof(struct imagebank_image, height) == 0x04, "imagebank_image.height @ 0x04");
_Static_assert(offsetof(struct imagebank_image, storageFormat) == 0x08, "imagebank_image.storageFormat @ 0x08");
_Static_assert(offsetof(struct imagebank_image, dataSize) == 0x0C, "imagebank_image.dataSize @ 0x0C");
_Static_assert(offsetof(struct imagebank_image, rawData) == 0x10, "imagebank_image.rawData @ 0x10");

/**
 * @brief 32-byte bank handle header.
 *
 * Followed in the same allocation by the cache-slot array (at @c cache)
 * and the image-entry array (at @c images). @c capacity is the number of
 * image-entry slots physically allocated (imageCount + 10). @c pixelFormat
 * is forwarded to the BITMAP service Create when cache bitmaps are made.
 * Open allocates 36 header bytes but the cache starts at +32 (4 bytes of
 * slack, original behaviour, kept).
 *
 * Original: imagebank_handle (Image.c).
 */
struct imagebank_handle {
    int                          capacity;   /**< +0x00 Allocated image-entry slots. */
    int                          imageCount; /**< +0x04 Live image entries. */
    int                          cacheSize;  /**< +0x08 Cache-slot count. */
    int                          field_0C;   /**< +0x0C Unused. */
    int                          pixelFormat; /**< +0x10 BITMAP Create format of the cache bitmaps. */
    int                          flags;      /**< +0x14 Open flags (bit 0 = full cache, raw SaveBack). */
    struct imagebank_cache_slot *cache;      /**< +0x18 Cache-slot array. */
    struct imagebank_image      *images;     /**< +0x1C Image-entry array. */
};
_Static_assert(sizeof(struct imagebank_handle) == 32, "imagebank_handle must be 32 bytes");
_Static_assert(offsetof(struct imagebank_handle, capacity) == 0x00, "imagebank_handle.capacity @ 0x00");
_Static_assert(offsetof(struct imagebank_handle, imageCount) == 0x04, "imagebank_handle.imageCount @ 0x04");
_Static_assert(offsetof(struct imagebank_handle, cacheSize) == 0x08, "imagebank_handle.cacheSize @ 0x08");
_Static_assert(offsetof(struct imagebank_handle, pixelFormat) == 0x10, "imagebank_handle.pixelFormat @ 0x10");
_Static_assert(offsetof(struct imagebank_handle, flags) == 0x14, "imagebank_handle.flags @ 0x14");
_Static_assert(offsetof(struct imagebank_handle, cache) == 0x18, "imagebank_handle.cache @ 0x18");
_Static_assert(offsetof(struct imagebank_handle, images) == 0x1C, "imagebank_handle.images @ 0x1C");

/* ------------------------------------------------------------------ */
/*  Module-private service vtables + slot pointers (defined in         */
/*  imagebank.c).                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under
 *        @c LECMODULE=insane_imagebank.
 *
 * Original: imagebank_ModuleVtable (Image.c @ 0x639618).
 */
extern struct lec_module_vtable imagebank_ModuleVtable_639618;

/**
 * @brief 8-slot imagebank service vtable registered under
 *        @c IMAGEBANK=insane (and bound into @ref insane_ImageBank_708620).
 *
 * Original: imagebank_ImagebankVtable (Image.c @ 0x639628).
 */
extern struct insane_imagebank_vtable imagebank_ImagebankVtable_639628;

/* Workspace-memory + bitmap services resolved at Startup. */
extern struct memory_buffers_vtable *imagebank_MemoryService_6CF650;
extern struct insane_bitmap_vtable  *imagebank_BitmapService_6CF654;
extern struct lec_share             *imagebank_Share_6CF658;
extern void                         *imagebank_Config_6CF65C;


/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init: caches share/param and registers LECMODULE=insane_imagebank and IMAGEBANK=insane.
 * @param share LecShare API.
 * @param param Module config forwarded to GetService.
 * @return Always 0.
 */
int __cdecl imagebank_InitImagebankModule_5515D0(struct lec_share *share, void *param);

/**
 * @brief Module Shutdown: unregisters IMAGEBANK=insane and LECMODULE=insane_imagebank.
 * @return Result of the last UnregisterService.
 */
int __cdecl imagebank_Shutdown_551611(void);

/**
 * @brief Module Startup: acquires BITMAP.storage and MEMORY.workspace.
 * @return 0 on success, -1 (after a log line) when a service is missing.
 */
int __cdecl imagebank_Startup_551637(void);

/**
 * @brief Module Cleanup: releases the BITMAP and MEMORY services.
 */
void __cdecl imagebank_Cleanup_5516B4(void);

/**
 * @brief IMAGEBANK Open: creates a bank, one block holding the header, the cache slots and the image
 *        entries.
 * @param outHandle Receives the bank.
 * @param defaultWidth Width of every entry.
 * @param defaultHeight Height of every entry.
 * @param imageCount Number of entries; capacity = imageCount + 10.
 * @param cacheSlots Number of LRU cache slots.
 * @param pixelFormat BITMAP Create format for cached bitmaps.
 * @param flags Bit 0: at least one cache slot per image, and SaveBack stores raw pixels.
 * @return 0 on success, -101 when the Alloc fails.
 * @details Block size = 36 + 16*cacheSlots + 20*(imageCount+10); the header uses 32 bytes, the cache
 *          starts at +32. Cache slots start empty (imageIndex -1).
 *
 * Original: Image.c
 */
int __cdecl imagebank_Open_5516DD(struct imagebank_handle **outHandle, int defaultWidth, int defaultHeight,
                                  int imageCount, int cacheSlots, int pixelFormat, int flags);

/**
 * @brief IMAGEBANK Close: frees every rawData, every cached bitmap and the block, then clears
 *        *handlePtr.
 * @param handlePtr Bank to close; a NULL bank is a no-op.
 *
 * Original: Image.c
 */
void __cdecl imagebank_Close_55187C(struct imagebank_handle **handlePtr);

/**
 * @brief IMAGEBANK InsertImages: inserts @p count empty entries at @p insertIndex, growing the block
 *        when capacity is exceeded.
 * @param handlePtr Bank (may move on Realloc).
 * @param insertIndex First new entry.
 * @param count Entries to insert.
 * @param width Width of the new entries.
 * @param height Height of the new entries.
 * @return 0 on success, -1 when the Realloc fails.
 *
 * Original: Image.c
 */
int __cdecl imagebank_InsertImages_551992(struct imagebank_handle **handlePtr, int insertIndex,
                                          int count, int width, int height);

/**
 * @brief IMAGEBANK RemoveImages: removes @p count entries starting at @p removeIndex (count clamped to
 *        the end).
 * @param handlePtr Bank (may move on Realloc).
 * @param removeIndex First removed entry.
 * @param count Entries to remove.
 * @return 0 on success, -1 when the Realloc fails.
 *
 * Original: Image.c
 */
int __cdecl imagebank_RemoveImages_551B84(struct imagebank_handle **handlePtr, int removeIndex, int count);

/**
 * @brief IMAGEBANK GetWidth: width of an entry.
 * @param handle Bank.
 * @param index Entry index (not checked).
 * @return Width in pixels.
 */
int __cdecl imagebank_GetWidth_551DD8(struct imagebank_handle *handle, int index);

/**
 * @brief IMAGEBANK GetHeight: height of an entry.
 * @param handle Bank.
 * @param index Entry index (not checked).
 * @return Height in pixels.
 */
int __cdecl imagebank_GetHeight_551DF5(struct imagebank_handle *handle, int index);

/**
 * @brief IMAGEBANK GetCount: number of entries.
 * @param handle Bank.
 * @return imageCount.
 */
int __cdecl imagebank_GetCount_551E13(struct imagebank_handle *handle);

/**
 * @brief IMAGEBANK AcquireBitmap: returns a cached bitmap for an entry, evicting the oldest slot on a
 *        miss.
 * @param handle Bank.
 * @param imageIndex Entry to acquire (not checked).
 * @param flags Bit 0 = load the stored pixels, bit 1 = caller will write (slot becomes dirty), bit 2 =
 *       keep resident.
 * @return The slot's bitmap, or NULL when SaveBack or the BITMAP Create fails.
 * @details Every call ages all slots. Hit: a keep-resident dirty slot is saved back when the caller
 *          does not ask for bit 2, otherwise the pixels are reloaded when bit 0 is set. Miss: the slot
 *          with the highest age is saved back if dirty, its bitmap is recreated when the size differs,
 *          and the entry is loaded when bit 0 is set.
 */
struct insane_bitmap *__cdecl imagebank_AcquireBitmap_551E27(struct imagebank_handle *handle,
                                                             int imageIndex, int flags);

/**
 * @brief Stores the pixels of a cache slot's bitmap back into its image entry.
 * @param cacheSlot Cache slot whose bitmap is saved.
 * @param imageEntry Entry that receives rawData, dataSize and storageFormat.
 * @param handleFlags Bank flags.
 * @return 0 on success (also when compression or the shrinking Realloc fails), -1 when the Alloc fails.
 * @details Frees the previous rawData first. Size = bitmap height * stride. Bit 0 of @p handleFlags set
 *          = raw copy (storageFormat 3), clear = RLE-compressed with rle_Compress_5BACF0 into a block
 *          with 100 bytes of slack, shrunk to dataSize (storageFormat 2).
 */
int __cdecl image_SaveBack_552204(struct imagebank_cache_slot *cacheSlot,
                                  struct imagebank_image *imageEntry, int handleFlags);

/**
 * @brief Loads an image entry's stored pixels into a cache slot's bitmap.
 * @param cacheSlot Target cache slot (bitmap already created with the entry's size).
 * @param imageEntry Source entry.
 * @details storageFormat 2 = RLE (rle_DecodeBytes_550B80), 3 = raw copy, otherwise the bitmap is
 *          cleared to 0. A NULL rawData leaves the bitmap untouched for formats 2 and 3.
 *
 * Original: Image.c
 */
void __cdecl image_LoadIntoCache_552380(struct imagebank_cache_slot *cacheSlot,
                                        struct imagebank_image *imageEntry);

#ifdef __cplusplus
}
#endif
