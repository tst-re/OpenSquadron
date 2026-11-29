#pragma once

/**
 * @file video.h
 * @brief Rogue Video module -- @c VIDEO=rogue and @c SPRITE=rogue services:
 *        surface lock, palette and brightness, blits between bitmaps and the
 *        locked primary surface, and a ten-slot software sprite layer.
 *
 * @verbatim
 *   callers (game, gui, sgfx, sanim, swe, rogueMouse)
 *           |
 *           v
 *   VIDEO=rogue  Blit / BlitLookup  (bitmap -> screen)
 *                Grab               (screen -> bitmap)
 *           |        ^
 *           |        |  sprite hooks: save backgrounds before a blit,
 *           |        |  restore + redraw sprites after it
 *           v        |
 *   SPRITE=rogue (10 slots, timer-driven UpdateSprites)
 *           |
 *           v
 *   hal_LockSurface_56EF80 -> hal_lock_info.pixels
 * @endverbatim
 *
 * Services resolved by Startup: @c MEMORY.workspace (frees the game's display
 * handle table in FreeBuffers), @c TIMER.sprite_thread (one-shot sprite timer
 * that re-arms itself: 39772 ticks idle, 3977 ticks after a sprite change or
 * while a blit is in progress) and @c BITMAP.workspace (three bitmaps per
 * sprite slot plus the BlitUp / Composite / BlitRow / CopyRect primitives).
 *
 * The @c __usercall functions of the module receive an EBX value that they
 * only forward to the next @c __usercall callee; the port keeps it as the
 * leading @c ebxCtx parameter and the cdecl vtable bridges pass 0.
 *
 * Namespace prefix: rogueVideo_
 * Original source file: D:\Scoundrel\Libs\crazyBastard\source\videoRogue\Pcvidi.c
 */

#include <stddef.h>           /* offsetof */
#include <windows.h>          /* BOOL */

#include "lecshare/types.h"
#include "insane/bitmap.h"
#include "insane/services.h"  /* struct rogueVideo_vtable (VIDEO service) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Screen descriptor                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Screen descriptor (0x68 bytes at 0x708580).
 *
 * @c bitmap describes the locked primary surface: Initialize fills its size
 * (640 x 480), pixel size, stride and channel layout from hal_lock_info, and
 * GetInfo returns its address. The blit functions pass it as the screen
 * format to BuildConvTable / BlitRow; its @c pixels word is never written
 * (the blits address hal_lock_info.pixels directly).
 *
 * Original: rogueVideo_screen (Pcvidi.c)
 */
struct rogueVideo_screen {
    struct insane_bitmap bitmap;      /**< +0x00 screen format (84 bytes) */
    int                  formatExtra; /**< +0x54 set to 1 by Initialize, never read */
    int                  blitNesting; /**< +0x58 blits in progress; SpriteFree skips its erase and the timer re-arms while non-zero */
    int                  spritePass;  /**< +0x5C non-zero while the sprite layer itself blits: BlitLookup / Grab skip the sprite hooks */
    int                  maxX;        /**< +0x60 4095; >= 256 selects the row-conversion path of BlitLookupRect / GrabRect */
    int                  maxY;        /**< +0x64 4095 */
};
_Static_assert(sizeof(struct insane_bitmap) == 0x54, "insane_bitmap must be 0x54 bytes");
_Static_assert(sizeof(struct rogueVideo_screen) == 0x68, "rogueVideo_screen must be 0x68 bytes");
_Static_assert(offsetof(struct rogueVideo_screen, formatExtra) == 0x54, "formatExtra @ 0x54");
_Static_assert(offsetof(struct rogueVideo_screen, blitNesting) == 0x58, "blitNesting @ 0x58");
_Static_assert(offsetof(struct rogueVideo_screen, spritePass) == 0x5C, "spritePass @ 0x5C");
_Static_assert(offsetof(struct rogueVideo_screen, maxX) == 0x60, "maxX @ 0x60");
_Static_assert(offsetof(struct rogueVideo_screen, maxY) == 0x64, "maxY @ 0x64");

/** @brief Screen descriptor. Original: rogueVideo_Screen (0x708580). */
extern struct rogueVideo_screen rogueVideo_Screen_708580;

/**
 * @brief Takes the video mutex and, on the first nesting level, locks the primary surface.
 * @param callerName Name tag of the caller (not used).
 * @return Non-zero (the new nesting level) on success, 0 when the surface lock failed.
 */
char __cdecl rogueVideo_Lock_4E7867(const char *callerName, ...);

/**
 * @brief Drops one nesting level (the last one unlocks the surface) and releases the video mutex.
 * @param callerName Name tag of the caller (not used).
 * @return ReleaseMutex's result.
 */
BOOL __cdecl rogueVideo_Unlock_4E78AC(const char *callerName, ...);

/* ------------------------------------------------------------------ */
/*  Sprite slot                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief One entry of the ten-slot sprite table (1112 bytes).
 *
 * A slot is free while @c spriteBitmap is NULL. The sprite is drawn by
 * compositing @c spriteBitmap over a copy of the saved background
 * (@c backgroundBitmap) in @c composeBitmap and blitting that to the screen;
 * hiding or moving it restores the background first.
 *
 * Original: rogueVideo_SpriteSlot (Pcvidi.c)
 */
struct rogueVideo_SpriteSlot {
    struct insane_bitmap *spriteBitmap;     /**< +0x00 image; format 12 (RGBA8888) on a colour screen, else the screen format */
    struct insane_bitmap *composeBitmap;    /**< +0x04 background + sprite, the bitmap blitted to the screen */
    struct insane_bitmap *backgroundBitmap; /**< +0x08 screen pixels under the sprite (restored on hide / move) */
    struct rect_xywh      rect;             /**< +0x0C target position (from targetX / targetY) + image size */
    struct rect_xywh      drawnRect;        /**< +0x1C screen rectangle the sprite currently occupies */
    struct rect_xywh      blitOverlap;      /**< +0x2C overlap with the blit in progress; width 0 = none */
    int                   userParam;        /**< +0x3C written by Create / SetPosition, never read */
    int                   isDrawn;          /**< +0x40 1 while the sprite is on screen */
    int                   busy;             /**< +0x44 edit counter; UpdateSprites skips the slot while non-zero */
    int                   visible;          /**< +0x48 requested visibility: Show = 1, Hide = 0 */
    int                   dirty;            /**< +0x4C change counter (image / position / re-grab) */
    int                   targetX;          /**< +0x50 requested X (copied to rect.x by UpdateSprites) */
    int                   targetY;          /**< +0x54 requested Y */
    unsigned int          palette[256];     /**< +0x58 ARGB palette used to composite the image */
};
_Static_assert(sizeof(struct rogueVideo_SpriteSlot) == 0x458, "rogueVideo_SpriteSlot must be 0x458 bytes");

/* ------------------------------------------------------------------ */
/*  Service vtables                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief 7-slot service vtable published as @c SPRITE=rogue (28 bytes).
 *
 * Sprite handles are 1-based (slot index + 1). Free / SetImage / Show / Hide /
 * SetPosition produce no result; their int return is the value the last call
 * inside the function leaves in EAX, which rogueMouse forwards as its own
 * return value, so the port keeps it instead of declaring the slots void.
 *
 * Original: rogueSprite_vtable (Pcvidi.c, 0x609A80)
 */
struct rogueSprite_vtable {
    int                   (__cdecl *Create_4E5E00)     (int *outHandle, int width, int height, int userParam);
    int                   (__cdecl *Free_4E5FFD)       (int *spriteHandle);
    int                   (__cdecl *SetImage_4E636D)   (int spriteId, struct insane_bitmap *srcBitmap, struct rect_xywh *srcRect);
    struct insane_bitmap *(__cdecl *GetBitmap_4E6615)  (int spriteId);
    int                   (__cdecl *Show_4E662C)       (int spriteId);
    int                   (__cdecl *Hide_4E6669)       (int spriteId);
    int                   (__cdecl *SetPosition_4E66A6)(int spriteId, int x, int y, int userParam);
};
_Static_assert(sizeof(struct rogueSprite_vtable) == 28, "rogueSprite_vtable must be 28 bytes");

/** @brief Lifecycle vtable registered as @c LECMODULE=rogue_video. Original: 0x609A40. */
extern struct lec_module_vtable rogueVideo_ModuleVtable_609A40;

/** @brief 11-slot @c VIDEO=rogue service vtable. Original: 0x609A50. */
extern struct rogueVideo_vtable rogueVideo_VideoVtable_609A50;

/** @brief 7-slot @c SPRITE=rogue service vtable. Original: 0x609A80. */
extern struct rogueSprite_vtable rogueVideo_SpriteVtable_609A80;

/* ------------------------------------------------------------------ */
/*  Module lifecycle                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Stores the share / config pointers and registers @c LECMODULE=rogue_video, @c VIDEO=rogue and
 *        @c SPRITE=rogue.
 * @param share LecShare instance.
 * @param param Module config pointer (passed to every GetService of Startup).
 * @return 0.
 *
 * Original: Pcvidi.c
 */
int __cdecl rogueVideo_InitVideoModule_4E7640(struct lec_share *share, void *param);

/**
 * @brief Parses a zero-terminated list of (command, value) int pairs.
 * @param command First command; 0 ends the list.
 * @return 0 when the list ends with 0, -1 on an unknown command.
 * @details Command 1 stores its value as the display mode (passed to Initialize); any other non-zero
 *          command stops the walk.
 */
int __cdecl rogueVideo_Configure_4E7696(int command, ...);

/**
 * @brief Unregisters @c SPRITE=rogue, @c VIDEO=rogue and @c LECMODULE=rogue_video, in that order.
 * @return Result of the last UnregisterService.
 */
int rogueVideo_Shutdown_4E76F3(void);

/**
 * @brief Resolves @c MEMORY.workspace, @c TIMER.sprite_thread and @c BITMAP.workspace (each with the
 *        module config), then runs Initialize and starts the sprite timer.
 * @return 0 on success; -1 if a service is missing (after printing a message); Initialize's non-zero
 *         result; -1 if no timer slot is free (after printing "Cannot allocate sprite timer").
 */
int rogueVideo_Startup_4E772A(void);

/**
 * @brief Releases the three services, drops the sprite-timer reference and frees the game's display
 *        handle table.
 */
void rogueVideo_Cleanup_4E7821(void);

/* ------------------------------------------------------------------ */
/*  VIDEO vtable slot bodies                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Slot 0: writes the screen size to the non-NULL outputs.
 * @return EAX left by the last store (no result).
 */
int __cdecl rogueVideo_GetBounds_4E7B79(int *outWidth, int *outHeight);

/**
 * @brief Slot 1: returns the screen descriptor (an insane_bitmap whose format fields describe the
 *        locked primary surface).
 */
struct insane_bitmap *__cdecl rogueVideo_GetInfo_4E7B9F(void);

/**
 * @brief Slot 2 body: BlitLookup with no conversion table.
 *
 * Original: Pcvidi.c
 */
int rogueVideo_Blit_4E7BA9(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect);

/**
 * @brief Copies the screen rectangle at (screenX, screenY) into a bitmap.
 * @param ebxCtx Forwarded EBX value.
 * @param dstBitmap Destination bitmap.
 * @param screenX Screen X of the bitmap origin.
 * @param screenY Screen Y of the bitmap origin.
 * @param clipRect Screen clip rectangle, or NULL.
 * @return -1 when the clipped area is empty, else Unlock's result.
 * @details The rectangle (bitmap size) is clipped to the screen and to @p clipRect. Under the video
 *          lock the copy runs through GrabRect; unless spritePass is set, the saved sprite backgrounds
 *          are then pasted over the grabbed pixels.
 *
 * Original: Pcvidi.c
 */
int rogueVideo_Grab_4E7CFE(unsigned int ebxCtx, struct insane_bitmap *dstBitmap, int screenX, int screenY, struct rect_xywh *clipRect);

/**
 * @brief Slot 10 body: blits @p srcBitmap to the screen at (dstX, dstY), clipped to the screen and @p
 *        clipRect, with sprite save / restore.
 * @param convTable 8-bit conversion table, or NULL to build one when needed.
 * @return The clip result (-1) when nothing is visible, else Unlock's result.
 *
 * Original: Pcvidi.c
 */
int rogueVideo_BlitLookup_4E7BC8(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect, int *convTable);

/**
 * @brief Slot 4: SetPaletteRange(palette, 0, 256).
 */
int __cdecl rogueVideo_SetPalette_4E7E11(int *palette);

/**
 * @brief Slot 5: copies @p count ARGB entries to the screen palette at @p startIndex with alpha forced
 *        to 0xFF, then clears the alpha of entry 0.
 * @return lec_LogMessage's result when the range is outside 0..256, else ApplyPalette's result (0).
 * @details A NULL @p palette skips the copy.
 *
 * Original: Pcvidi.c
 */
int __cdecl rogueVideo_SetPaletteRange_4E7E29(int *palette, int startIndex, int count);

/**
 * @brief VIDEO slot 6: fills entries startIndex .. startIndex + count - 1 of a local 256-entry palette
 *        with @p color and passes the local palette to ApplyPalette.
 * @param color ARGB colour.
 * @param startIndex First entry.
 * @param count Number of entries.
 * @return ApplyPalette's result (0).
 * @details The screen palette is not changed. The alpha byte written to each entry after the first is
 *          0xFF when the previously written index is non-zero, else 0; the first entry keeps the
 *          caller's alpha. There is no range check.
 */
int __cdecl rogueVideo_FillPaletteRange_4E7F12(int color, int startIndex, int count);

/**
 * @brief Slot 7: returns the 256-entry screen palette.
 *
 * Original: Pcvidi.c
 */
int *__cdecl rogueVideo_GetPalette_4E7F87(void);

/**
 * @brief Slot 8: stores the brightness level, rebuilds the brightness table and re-applies the screen
 *        palette.
 * @return SetPalette's result.
 *
 * Original: Pcvidi.c
 */
int __cdecl rogueVideo_SetBrightness_4E7F91(int level);

/**
 * @brief Slot 9: returns the brightness level (default 128).
 */
int __cdecl rogueVideo_GetBrightness_4E802F(void);

/* ------------------------------------------------------------------ */
/*  SPRITE vtable slot bodies                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Slot 0: allocates the first free slot and its three bitmaps.
 * @param outHandle Receives slot index + 1.
 * @param userParam Stored in the slot (never read).
 * @return 0, -101 when a bitmap cannot be created, -1 when all ten slots are used.
 */
int __cdecl rogueVideo_CreateSprite_4E5E00(int *outHandle, int width, int height, int userParam);

/**
 * @brief Frees a sprite: erases it from the screen when it is drawn and no blit is in progress, frees
 *        its three bitmaps and zeroes the handle.
 * @param spriteHandle Handle variable (0 = no sprite).
 * @return Not meaningful (callers ignore it).
 */
int __cdecl rogueVideo_SpriteFree_4E5FFD(int *spriteHandle);

/**
 * @brief Sets the sprite palette and image.
 * @param ebxCtx Forwarded EBX value (not used).
 * @param spriteId Sprite handle.
 * @param srcBitmap Source image.
 * @param srcRect Part of the source to use, or NULL for all of it.
 * @return Not meaningful (callers ignore it).
 * @details Palette: the source palette for an indexed source that has one, else the screen palette with
 *          alpha 0xFF on every entry except 255 (alpha 0). The image is filled with 255 (indexed
 *          source) or 0, then the source (or its @p srcRect part, placed at 0,0) is copied in; the
 *          sprite size becomes the source / rect size. Marks the slot and the sprite layer dirty.
 *
 * Original: Pcvidi.c
 */
int rogueVideo_SpriteSetImage_4E636D(unsigned int ebxCtx, int spriteId, struct insane_bitmap *srcBitmap, struct rect_xywh *srcRect);

/**
 * @brief Slot 3: returns the sprite image bitmap.
 */
struct insane_bitmap *__cdecl rogueVideo_SpriteGetBitmap_4E6615(int spriteId);

/**
 * @brief Slot 4: requests the sprite shown; returns the SetInterval EAX residue.
 */
int __cdecl rogueVideo_SpriteShow_4E662C(int spriteId);

/**
 * @brief Slot 5: requests the sprite hidden; returns the SetInterval EAX residue.
 */
int __cdecl rogueVideo_SpriteHide_4E6669(int spriteId);

/**
 * @brief Slot 6: moves the sprite to (x, y) when that differs from its current rectangle position.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl rogueVideo_SpriteSetPosition_4E66A6(int spriteId, int x, int y, int userParam);

/* ------------------------------------------------------------------ */
/*  Functions called from the game frame loop / FCode                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Sprite timer handler.
 * @param ebxCtx Forwarded EBX value.
 * @return SetInterval's result.
 * @details When sprites are dirty: while a blit is in progress, re-arms the timer for the next tick
 *          (3977); otherwise, unless the buffer mode is set, runs UpdateSprites under the video lock.
 *          Then re-arms for 39772 ticks.
 */
int rogueVideo_SpriteTimerCallback_4E6F13(unsigned int ebxCtx);

/**
 * @brief Fills the three bitmaps of every allocated sprite slot with 0.
 * @return Not meaningful (callers ignore it).
 */
int rogueVideo_ClearAllSprites_4E758A(unsigned int ebxCtx);

/**
 * @brief Sets the buffer mode under the video lock.
 * @details While it is 1, BlitLookupRect writes nothing to the screen and the sprite timer skips
 *          UpdateSprites.
 */
void __cdecl rogueVideo_UseBuffer_4E831C(char useBuffer);

/**
 * @brief FCode builtin @c SetGamma: sets the display gamma to @p gammaX10 / 10 under the video lock.
 * @return Unlock's result.
 *
 * Original: Pcvidi.c
 */
BOOL __cdecl rogueVideo_SetGamma_4E82E2(int gammaX10);

/**
 * @brief Seam: while non-zero, UpdateSprites and the sprite timer handler
 *        skip the sprite composite (the port starts the module before the
 *        display surface is lockable). The menu frame loop clears it.
 */
extern int rogueVideo_DevSuppressHalSprites;

#ifdef __cplusplus
}
#endif
