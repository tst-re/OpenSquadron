#pragma once

/**
 * @file sgfx.h
 * @brief SGFX -- the GRAPHIC SCROBJECT type driver. A GRAPHIC object in an SLB
 *        menu is an @ref sgfx_instance (2932 bytes: the common
 *        @ref sobj_instance_base header + image / crop / animation fields). The
 *        driver registers a 19-slot @ref scrobject_vtable; per frame the
 *        framework calls Refresh (reload the image) / Interpolate (eased
 *        slide/alpha + frame advance) / Render (blit the image into the screen
 *        bitmap, tiled + cropped + alpha-blended).
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_graphic -- lifecycle vtable.
 *   - @c SCROBJECT=graphic     -- the type-driver vtable.
 *
 * Namespace prefix: sgfx_ (driver). The image bytes are decoded through the
 * insane READANIM reader + cached in @ref sgfx_cache_entry records; the
 * runtime blit goes through the insane IMAGEBANK service.
 *
 * Original source file: O_Graph.c
 */

#include "swe/sobj.h"        /* sobj_instance_base, scrobject_vtable, sobj_instance */
#include "insane/services.h" /* struct gui_window, IMAGEBANK / READANIM slots */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief One palette entry: red, green, blue, alpha bytes.
 *
 * Same layout as hal_color_rgba (4 bytes); declared here because sgfx does not
 * depend on the hal library.
 */
struct sgfx_palette_entry {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
};
_Static_assert(sizeof(struct sgfx_palette_entry) == 4, "sgfx_palette_entry must be 4 bytes");

/**
 * @brief A GRAPHIC screen object instance (2932 bytes).
 *
 * Original: sgfx_instance (struct #817).
 */
struct sgfx_instance {
    struct sobj_instance_base base;     /**< +0x000 Common 480-byte SCROBJECT header. */
    int    imageBankHandle;             /**< +0x1E0 IMAGEBANK handle (0 = none). */
    int    colorModel;                  /**< +0x1E4 */
    int    cropLeft;                    /**< +0x1E8 */
    int    cropTop;                     /**< +0x1EC */
    int    cropWidth;                   /**< +0x1F0 Width of the cropped area (not a right edge). */
    int    cropHeight;                  /**< +0x1F4 Height of the cropped area (not a bottom edge). */
    int    imageWidth;                  /**< +0x1F8 */
    int    imageHeight;                 /**< +0x1FC */
    char   altImagePath[200];           /**< +0x200 */
    char   imagePath[64];               /**< +0x2C8 */
    struct sgfx_palette_entry palette[256];        /**< +0x308 Frame palette (R,G,B,A). */
    struct sgfx_palette_entry flippedPalette[256]; /**< +0x708 Brightened copy of palette (rollover "Brighten"). */
    int    animMode;                    /**< +0xB08 */
    int    animFps;                     /**< +0xB0C */
    int    fwdLoopDelay;                /**< +0xB10 */
    int    revLoopDelay;                /**< +0xB14 */
    int    horizSlide;                  /**< +0xB18 */
    int    vertSlide;                   /**< +0xB1C */
    int    alphaStart;                  /**< +0xB20 */
    int    alphaEnd;                    /**< +0xB24 */
    int    brightness;                  /**< +0xB28 Image brightness, -100..100. */
    int    contrast;                    /**< +0xB2C Image contrast, -100..100. */
    int    transparentColor;            /**< +0xB30 Palette index treated as transparent (Simple transparency). */
    int    renderFlags;                 /**< +0xB34 */
    struct rect_xywh dirtyRect;       /**< +0xB38 */
    int    prevOffsetX;                 /**< +0xB48 */
    int    prevOffsetY;                 /**< +0xB4C */
    int    prevAlpha;                   /**< +0xB50 */
    int    prevFlags;                   /**< +0xB54 */
    int    drawn;                       /**< +0xB58 "Already drawn" flag; 0 forces a redraw in sgfx_Interpolate. */
    int    totalFrames;                 /**< +0xB5C */
    int    animFrame;                   /**< +0xB60 */
    int    delayCounter;                /**< +0xB64 */
    int    pingpongDir;                 /**< +0xB68 */
    int    lastTime;                    /**< +0xB6C */
    int    timeAccum;                   /**< +0xB70 */
};

/**
 * @brief A decoded-image cache record (1048 bytes).
 *
 * One per distinct source image path; holds the decoded frame pointers +
 * palette so repeated GRAPHIC objects sharing an image decode once.
 *
 * Original: sgfx_cache_entry (struct #836).
 */
struct sgfx_cache_entry {
    char *filename;                /**< +0x000 Source image path (cache key). */
    int   frameCount;              /**< +0x004 */
    int   width;                   /**< +0x008 */
    int   height;                  /**< +0x00C */
    int   colorModel;              /**< +0x010 */
    struct sgfx_palette_entry palette[256]; /**< +0x014 */
    struct insane_bitmap **framePtrs;   /**< +0x414 Per-frame decoded bitmaps. */
};

/* ------------------------------------------------------------------ */
/*  Module globals (defined in sgfx.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable  sgfx_ModuleVtable_618AA0;
extern struct scrobject_vtable   sgfx_ObjectVtable_618AB0;
extern struct lec_share         *sgfx_Share_6729C8;
extern void                     *sgfx_Param_6A5E4C;

/* Image decode cache (defined in sgfx.c). */
extern struct sgfx_cache_entry   sgfx_CacheEntries_6729E8[200];
extern int                       sgfx_LoadedCount_6A5F64;

/* ------------------------------------------------------------------ */
/*  Image decode cache + bitmap transforms (internal helpers).         */
/* ------------------------------------------------------------------ */

/**
 * @brief Free every entry of the decoded-image cache (file name, frame bitmaps, pointer array) and reset the count.
 * @return Not meaningful (loop-counter residue; callers ignore it).
 *
 * Original: O_Graph.c
 */
int sgfx_FreeAllGraphics_50168B(void);
/**
 * @brief Find a decoded image in the cache by file path (case-insensitive).
 * @param filePath Image file path.
 * @return The entry, or NULL if not found or if its first match has a missing frame (the search stops
 *         there).
 */
struct sgfx_cache_entry *__cdecl sgfx_CacheLookup_50224F(char *filePath);
/**
 * @brief Get one frame bitmap of a cache entry and copy out its palette.
 * @param cacheEntry Cache entry, or NULL.
 * @param frameIndex Frame index (not range-checked).
 * @param outPalette Receives the 1024-byte palette (256 x 4 bytes); may be NULL.
 * @return The frame bitmap, or NULL when cacheEntry is NULL.
 */
struct insane_bitmap *__cdecl sgfx_CacheGetFrame_5022F1(struct sgfx_cache_entry *cacheEntry, int frameIndex, void *outPalette);
/**
 * @brief Add a new, empty entry to the image cache (copies the file name, allocates cleared frame pointers).
 * @param filePath    Image file path.
 * @param width       Image width.
 * @param height      Image height.
 * @param colorModel  Pixel format of the frames.
 * @param frameCount  Number of frames.
 * @return The new entry, or NULL when the 200-slot cache is full or an allocation failed.
 *
 * Quirk: the slot counter is incremented before the allocations, so a failed allocation still uses a slot.
 * Original: O_Graph.c
 */
struct sgfx_cache_entry *__cdecl sgfx_CacheStore_50238C(char *filePath, int width, int height,
                                                        int colorModel, int frameCount);
/**
 * @brief Read size, colour model and frame count of a cache entry; each output pointer may be NULL.
 * @param cacheEntry Cache entry, or NULL.
 * @param outWidth Receives the width.
 * @param outHeight Receives the height.
 * @param outColorModel Receives the colour model.
 * @param outFrameCount Receives the frame count.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl sgfx_CacheGetInfo_5024DD(struct sgfx_cache_entry *cacheEntry, int *outWidth,
                                     int *outHeight, int *outColorModel, int *outFrameCount);
/**
 * @brief Flip a bitmap left to right, replacing it in place (new bitmap in colorModel, old one freed).
 * @param bitmapPtr   Pointer to the bitmap pointer to replace.
 * @param colorModel  Pixel format of the new bitmap.
 * @return 0 on success; -1 on failure (logs "Can't alloc work bitmap.", *bitmapPtr unchanged).
 *
 * Original: O_Graph.c
 */
int __cdecl sgfx_FlipBitmapH_50252E(struct insane_bitmap **bitmapPtr, int colorModel);
/**
 * @brief Flip a bitmap top to bottom, replacing it in place (new bitmap in colorModel, old one freed).
 * @param bitmapPtr   Pointer to the bitmap pointer to replace.
 * @param colorModel  Pixel format of the new bitmap.
 * @return 0 on success; -1 on failure (logs "Can't alloc work bitmap.").
 *
 * Original: O_Graph.c
 */
int __cdecl sgfx_FlipBitmapV_5025BE(struct insane_bitmap **bitmapPtr, int colorModel);
/**
 * @brief Rotate a bitmap 90 degrees clockwise, replacing it in place (width and height swap).
 * @param bitmapPtr   Pointer to the bitmap pointer to replace.
 * @param colorModel  Pixel format of the new bitmap.
 * @return 0 on success; -1 on failure (logs "Can't alloc work bitmap.").
 *
 * Original: O_Graph.c
 */
int __cdecl sgfx_RotateBitmap_50264E(struct insane_bitmap **bitmapPtr, int colorModel);
/**
 * @brief Load the image of a Graphic into a new ImageBank, applying crop, size, palette, rotate/mirror
 *        and scaling.
 * @param ebxCtx The original's EBX render context, passed on to the bitmap functions.
 * @param instance Graphic instance; its ImageBank, palettes, crop and size are updated.
 * @param basePath Directory (altImagePath).
 * @param fileName File name (imagePath); empty only sets totalFrames = 1.
 * @param autoSize 0 keeps object and crop size; 1 and 2 crop to the whole image (1 also resizes the
 *       object).
 * @return 0 on success, otherwise the error code of the failed step (also logged).
 * @details Frames come from the image cache or the ReadAnim reader; the full per-frame rules are in
 *          Sgfx.md, "LoadImage".
 *
 * Quirk: frames converted from the cache are not freed one by one, only the last one.
 * Original: O_Graph.c
 */
int __cdecl sgfx_LoadImage_5017BC(int ebxCtx, struct sgfx_instance *instance,
                                  const char *basePath, const char *fileName, int autoSize);

/* ------------------------------------------------------------------ */
/*  Module lifecycle + the SCROBJECT vtable functions.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init: register LECMODULE=swe_graphic and SCROBJECT=graphic.
 * @param share LecShare dispatch table.
 * @param param Module parameter.
 * @return Always 0.
 */
int __cdecl sgfx_Init_4FF1F0(struct lec_share *share, void *param);
/**
 * @brief Module Shutdown: unregister SCROBJECT, then LECMODULE.
 */
int sgfx_Shutdown_4FF231(void);
/**
 * @brief Module Startup: build the import dialog's file-mask list ("*<ext>" per ReadAnim extension,
 *        plus "*.*").
 * @return Always 0.
 */
int sgfx_Startup_4FF257(void);
/**
 * @brief Module Cleanup: free all cached graphics.
 */
int sgfx_Cleanup_4FF347(void);

/**
 * @brief Query type metadata (scrobject slot 0).
 * @param command 0 = name, 1 = short description, 2 = long description, 3 = prefix, 4 = type name, 5 =
 *       char id.
 * @return String for the requested field.
 */
char *__cdecl sgfx_Query_4FF351(int command);
/**
 * @brief Allocate and initialise a 2932-byte graphic instance (scrobject slot 1).
 * @param outInstance  Receives the instance (0 on failure).
 * @return 0 on success, -1 on allocation failure.
 * @details Defaults: renderFlags 1, prevOffsetX/Y -1, alpha 255/255, totalFrames 1.
 *
 * Original: O_Graph.c
 */
int __cdecl sgfx_Create_4FF3B6(struct sgfx_instance **outInstance);
/**
 * @brief Free a graphic instance and close its ImageBank handle (scrobject slot 2).
 * @param handle  Address of the instance pointer; nulled on return. NULL or a NULL *handle only logs.
 * @return handle, or the log-call result for NULL arguments (callers do not use it).
 *
 * Quirk: *handle is read before handle itself is tested.
 * Original: O_Graph.c
 */
int __cdecl sgfx_Destroy_4FF465(struct sgfx_instance **handle);
/**
 * @brief Read the graphic object's properties from a script file (scrobject slot 3).
 * @param file File handle.
 * @param instance Instance to fill.
 * @return Always 0.
 * @details Line layout: see Sgfx.md, "Text format". Lines are read with a limit of 79 characters.
 */
int __cdecl sgfx_Load_4FF501(void *file, struct sgfx_instance *instance);
/**
 * @brief Write the graphic object's properties to a script file (scrobject slot 4); the format is that
 *        of Load.
 * @param file File handle.
 * @param instance Instance to write.
 * @param indent Indentation depth (tabs).
 * @return Always 0.
 *
 * Quirk: the 80-byte indent buffer is not bounds-checked.
 */
int __cdecl sgfx_Save_4FF71B(void *file, struct sgfx_instance *instance, int indent);
/**
 * @brief ObjCleanup slot (scrobject slot 5): no-op.
 */
void sgfx_ObjCleanup_4FF901(void);
/**
 * @brief Finalize slot (scrobject slot 6): no-op.
 */
void sgfx_Finalize_4FF906(void);
/**
 * @brief PostLoad slot (scrobject slot 7): no-op.
 */
void sgfx_PostLoad_4FF90B(void);
/**
 * @brief Reload the image from its stored paths (no auto-size) and clear drawn to force a redraw
 *        (scrobject slot 8).
 * @param instance Graphic instance.
 * @return Result of sgfx_LoadImage_5017BC.
 *
 * Quirk: the binary's ebx render context folds to 0 in this 1-parameter slot form.
 */
int __cdecl sgfx_Refresh_4FF910(struct sgfx_instance *instance);
/**
 * @brief Per-frame update (scrobject slot 9): animation frame, eased slide and alpha, dirty rectangle.
 * @param instance Graphic instance.
 * @param t Slide/fade position, 16.16 fixed point (0 .. 0x10000).
 * @param forceRedraw Non-zero forces the dirty-rectangle update.
 * @param currentTime Current time in milliseconds.
 * @return Not meaningful (callers ignore it).
 * @details The frame advances at most every 1000 / animFps ms (modes forward, reverse, ping-pong,
 *          random); the rules and redraw conditions are in Sgfx.md, "Update and render".
 */
int __cdecl sgfx_Interpolate_4FF94D(struct sgfx_instance *instance, int t, int forceRedraw, int currentTime);
/**
 * @brief Draw background, frame and the current image frame into the canvas (scrobject slot 10).
 * @param instance Graphic instance.
 * @param canvas Bitmap drawn into.
 * @param clipRect Clip rectangle in canvas coordinates.
 * @param editColor Not used.
 * @param addDirtyRect Not used.
 * @return Not meaningful (callers ignore it).
 * @details The image blits with alpha blending (bitmap_Composite) when prevAlpha < 254 or renderFlags
 *          has 0x1004, else with bitmap_BlitUp; see Sgfx.md, "Update and render".
 *
 * Quirk: the draw rectangle is computed before the clip test, so it is always initialised (the binary
 *        does not).
 */
int __cdecl sgfx_Render_4FFFD7(struct sgfx_instance *instance,
                               struct insane_bitmap *canvas, struct rect_xywh *clipRect,
                               int editColor, int addDirtyRect);
/**
 * @brief Editor (slot 11): "Manipulate graphic" dialog to mirror horizontally or vertically or rotate
 *        90 deg CW/CCW.
 * @param instance Graphic instance; nothing happens without an ImageBank handle.
 * @return Not meaningful (callers ignore it).
 * @details The choice toggles renderFlags bits 0x08 / 0x10 / 0x20 and swaps the crop and image axes;
 *          the image is then reloaded. See Sgfx.md, "Editors".
 */
int __cdecl sgfx_Modify_50037A(struct sgfx_instance *instance);
/**
 * @brief Editor (slot 12): the "Graphic Properties" form (pointer, hotspot, rollover, activation,
 *        action, border, colours).
 * @param instance Graphic instance.
 * @return 0 when the form was confirmed (values written back), otherwise the non-zero form result.
 * @details Editor only: the body is a stub in the playable build.
 */
int __cdecl sgfx_EditProperties_5005F6(struct sgfx_instance *instance);
/**
 * @brief Import dialog (slot 13): choose an image file, copy the paths into the instance and load it with autoSize 1.
 * @param instance  Graphic instance.
 * @return 1 when the dialog was cancelled, otherwise the result of sgfx_LoadImage_5017BC.
 *
 * Original: O_Graph.c
 */
int __cdecl sgfx_ImportImage_501111(struct sgfx_instance *instance);
/**
 * @brief Export slot (slot 14): identity passthrough.
 * @param instance Graphic instance.
 * @return instance.
 */
struct sgfx_instance *__cdecl sgfx_Export_5011AB(struct sgfx_instance *instance);
/**
 * @brief Slot 15: dragging a corner handle changes the crop rectangle instead of the object rectangle.
 * @param instance Graphic instance.
 * @param handleId Corner handle: 1 TL, 2 TR, 3 BR, 4 BL.
 * @param mouseX Mouse X (in/out; moved back when the delta had to be limited).
 * @param mouseY Mouse Y (in/out).
 * @param screenW Not used.
 * @param screenH Not used.
 * @param init Non-zero: store the reference crop and mouse position; zero: apply the delta to it.
 * @return Always 0.
 */
int __cdecl sgfx_TransformOverride_5011B9(struct sgfx_instance *instance, int handleId,
                                          int *mouseX, int *mouseY, int screenW, int screenH, int init);
/**
 * @brief OnClick slot (slot 16): no click handling.
 * @return Always 0.
 */
int sgfx_OnClick_5026DE(void);
/**
 * @brief Set a graphic property (slot 17); unknown propIds do nothing.
 * @param instance Graphic instance.
 * @param propId 1 image paths, 2 brightness/contrast, 3 animFrame, 4 close ImageBank, 5 alphaEnd, 6
 *       transform bits, 7 copy from another instance, 8 crop rectangle, 268 slide move (table in
 *       Sgfx.md, "Properties").
 * @param arg1 First argument; a pointer for propId 1 and 7, otherwise an integer carried in a char *.
 * @param arg2 Second argument.
 * @param arg3 Third argument.
 * @param arg4 Fourth argument.
 * @return Always 0.
 */
int __cdecl sgfx_SetProperty_5026E5(struct sgfx_instance *instance, int propId,
                                    char *arg1, char *arg2, int arg3, int arg4);
/**
 * @brief Get a graphic property (slot 18); every output pointer may be NULL, unknown propIds change
 *        nothing.
 * @param instance Graphic instance.
 * @param propId 1 image paths, 2 brightness/contrast, 3 animFrame/totalFrames, 5 alphaEnd, 6 transform
 *       bits, 8 crop rectangle (table in Sgfx.md, "Properties").
 * @param out1 First output.
 * @param out2 Second output.
 * @param out3 Third output.
 * @param out4 Fourth output.
 * @return Always 0.
 */
int __cdecl sgfx_GetProperty_502D50(struct sgfx_instance *instance, int propId,
                                    int *out1, int *out2, int *out3, int *out4);

#ifdef __cplusplus
}
#endif
