#pragma once

/**
 * @file sanim.h
 * @brief SANIM -- the ANIM SCROBJECT type driver. An ANIM object in an SLB
 *        menu is a @ref sanim_instance (1052 bytes: the common
 *        @ref sobj_instance_base header + the animation playback fields). The
 *        driver registers a 19-slot @ref scrobject_vtable; per frame the
 *        framework calls Refresh (open the ANIM stream from its paths) /
 *        Interpolate (decode + composite the next frames when auto-playing) /
 *        Render (decode + blit the current frame on demand).
 *
 * SANIM does not decode video itself -- it drives the INSANE @b animplay
 * service (creating an @ref animplay_handle) and configures @b blocky16 as the
 * frame codec via @ref blocky16_Configure_52C5E1, registering its own composite
 * callbacks (@ref sanim_RenderCallback_4F39D1 on-demand /
 * @ref sanim_BlockyCallback_4F3A55 auto-play). The animplay service then drives
 * blocky16 to decode frames, invoking the registered callback to blit each one.
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_anim -- lifecycle vtable.
 *   - @c SCROBJECT=anim     -- the type-driver vtable.
 *
 * Namespace prefix: sanim_ (driver).
 * Original source file: Fett\source\O_anim.c
 */

#include "swe/sobj.h"        /* sobj_instance_base, scrobject_vtable, sobj_instance */
#include "insane/services.h" /* animplay / video / gui slots, struct animplay_handle */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "gui/gui.h"         /* struct gui_file_filter */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief An ANIM screen object instance (1052 bytes).
 *
 * Original: sanim_instance.
 */
struct sanim_instance {
    struct sobj_instance_base base;       /**< +0x000 Common 480-byte SCROBJECT header. */
    char   animBasePath[200];             /**< +0x1E0 Base path as loaded and saved (editable copy). */
    char   animFileName[64];              /**< +0x2A8 File name as loaded and saved (editable copy). */
    char   backupBasePath[200];           /**< +0x2E8 Committed base path (used by Refresh). */
    char   backupFileName[64];            /**< +0x3B0 Committed file name (used by Refresh). */
    int    fps;                           /**< +0x3F0 Playback frame rate (0 = static). */
    int    loopCount;                     /**< +0x3F4 Loaded and saved only; no code reads it. */
    int    playFlags;                     /**< +0x3F8 Play type: bit0 = Direct Blit (Interpolate blits each frame
                                               straight to the screen), bit1 = Sound (Interpolate decodes, Render
                                               draws nothing); neither = Normal (Render decodes into the view). */
    struct animplay_handle *animHandle;   /**< +0x3FC Open animplay stream (0 = none). */
    int    offsetX;                       /**< +0x400 Frame X offset: the frame is drawn at rect.x - offsetX (loaded and
                                               saved, no property-form control). */
    int    offsetY;                       /**< +0x404 Frame Y offset: the frame is drawn at rect.y - offsetY
                                               (property form "YShift", 0..100). */
    int    playOnce;                      /**< +0x408 Non-zero for the "... Once" types (form Type index >= 3). Both
                                               branches that test it at end-of-stream set endOfStream, so Once and
                                               Loop play the same. */
    int    maxFrameSize;                  /**< +0x40C Largest frame in bytes: AnimPlay Open arg 5 (form
                                               "Max Frame Size", 64000..2000000). */
    int    spoolSize;                     /**< +0x410 Stream spool buffer in bytes: AnimPlay Open arg 4 (form
                                               "Spool Size", 64000..2000000). */
    int    dirtyFlag;                     /**< +0x414 Render-ready / dirty state. */
    int    endOfStream;                   /**< +0x418 End-of-stream reached. */
};
_Static_assert(offsetof(struct sanim_instance, base) == 0x000, "sanim_instance.base at +0x000");
_Static_assert(offsetof(struct sanim_instance, animBasePath) == 0x1E0, "sanim_instance.animBasePath at +0x1E0");
_Static_assert(offsetof(struct sanim_instance, animFileName) == 0x2A8, "sanim_instance.animFileName at +0x2A8");
_Static_assert(offsetof(struct sanim_instance, backupBasePath) == 0x2E8, "sanim_instance.backupBasePath at +0x2E8");
_Static_assert(offsetof(struct sanim_instance, backupFileName) == 0x3B0, "sanim_instance.backupFileName at +0x3B0");
_Static_assert(offsetof(struct sanim_instance, fps) == 0x3F0, "sanim_instance.fps at +0x3F0");
_Static_assert(offsetof(struct sanim_instance, loopCount) == 0x3F4, "sanim_instance.loopCount at +0x3F4");
_Static_assert(offsetof(struct sanim_instance, playFlags) == 0x3F8, "sanim_instance.playFlags at +0x3F8");
_Static_assert(offsetof(struct sanim_instance, animHandle) == 0x3FC, "sanim_instance.animHandle at +0x3FC");
_Static_assert(offsetof(struct sanim_instance, offsetX) == 0x400, "sanim_instance.offsetX at +0x400");
_Static_assert(offsetof(struct sanim_instance, offsetY) == 0x404, "sanim_instance.offsetY at +0x404");
_Static_assert(offsetof(struct sanim_instance, playOnce) == 0x408, "sanim_instance.playOnce at +0x408");
_Static_assert(offsetof(struct sanim_instance, maxFrameSize) == 0x40C, "sanim_instance.maxFrameSize at +0x40C");
_Static_assert(offsetof(struct sanim_instance, spoolSize) == 0x410, "sanim_instance.spoolSize at +0x410");
_Static_assert(offsetof(struct sanim_instance, dirtyFlag) == 0x414, "sanim_instance.dirtyFlag at +0x414");
_Static_assert(offsetof(struct sanim_instance, endOfStream) == 0x418, "sanim_instance.endOfStream at +0x418");
_Static_assert(sizeof(struct sanim_instance) == 1052, "sanim_instance must be 1052 bytes");


/* ------------------------------------------------------------------ */
/*  Module globals (defined in sanim.c)                                */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable   sanim_ModuleVtable_60ED58;
extern struct scrobject_vtable    sanim_ObjectVtable_60ED68;
extern struct lec_share          *sanim_Share_669B00;
extern void                      *sanim_Config_669BD0;

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init (lec_module_vtable slot 0) -- registers the services.
 * @param share LEC share interface.
 * @param config Module parameter (stored, not read).
 * @return Always 0.
 * @details Stores @p share + @p config, then registers LECMODULE=swe_anim (lifecycle vtable) +
 *          SCROBJECT=anim (the 19-slot type-driver vtable).
 */
int __cdecl sanim_Init_4F2C20(struct lec_share *share, void *config);
/**
 * @brief LecShare Shutdown -- unregisters the services.
 */
int sanim_Shutdown_4F2C61(void);
/**
 * @brief Startup -- no-op.
 */
int sanim_Startup_4F2C87(void);
/**
 * @brief Cleanup -- no-op.
 */
void sanim_Cleanup_4F2C8E(void);

/* ------------------------------------------------------------------ */
/*  SCROBJECT vtable -- metadata + instance lifecycle.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief scrobject Query (slot 0x00) -- object type strings.
 * @param cmd 0 "Animation", 1 short description, 2 long description, 3 tag "ANIM", 4 type name
 *       "Animation", 5 menu hotkey "a".
 * @return The string, or an empty string for any other cmd.
 */
char *__cdecl sanim_Query_4F2C93(int cmd);
/**
 * @brief scrobject Create (slot 0x04) -- allocates a zeroed 1052-byte instance.
 * @param outInstance Receives the instance (NULL on failure).
 * @return 0, or -1 when the allocation fails.
 * @details Defaults: fps 12, spoolSize 512000, maxFrameSize 512000.
 *
 * Original: O_anim.c
 */
int __cdecl sanim_Create_4F2CF8(struct sanim_instance **outInstance);
/**
 * @brief scrobject Destroy (slot 0x08) -- closes the stream and frees the instance.
 * @param instance Pointer to the instance pointer.
 * @return The log result, or the address @p instance; the slot callers ignore it.
 * @details Calls sanim_StopPlayback_4F39CC, logs "Free Null handle." (line 215) / "Free Null object."
 *          (line 216) for a NULL pointer / instance, closes an open AnimPlay handle, frees the instance
 *          and clears @p *instance.
 *
 * Quirk: @p *instance is read before @p instance is checked for NULL (the original dereferences a NULL
 *        @p instance the same way).
 * Original: O_anim.c
 */
int __cdecl sanim_Destroy_4F2D80(struct sanim_instance **instance);
/**
 * @brief scrobject Load (slot 0x0C) -- reads the ANIM block of an SLB view.
 * @param file File handle.
 * @param instance Instance to fill.
 * @return Always 0.
 * @details Line 1 ("ANIM", 199) skipped; line 2 (199) "%lx %d %d" playFlags fps loopCount; line 3 (79)
 *          "%ld %ld %d %d %d" maxFrameSize spoolSize offsetX offsetY playOnce; line 4 skipped; line 5
 *          base path; line 6 file name (each SkipTokens + TrimString, 79). Copies both into
 *          backupBasePath / backupFileName.
 */
int __cdecl sanim_Load_4F2E21(void *file, struct sanim_instance *instance);
/**
 * @brief scrobject Save (slot 0x10) -- writes the ANIM block in the Load format.
 * @param file File handle.
 * @param instance Instance to write.
 * @param indent Number of single-space indent units.
 * @return Always 0.
 * @details playFlags in hex, an empty fourth line, then base path and file name; each line starts with
 *          @p indent single-space units.
 */
int __cdecl sanim_Save_4F2FAB(void *file, struct sanim_instance *instance, int indent);
/**
 * @brief No-op.
 */
void sanim_ObjCleanup_4F30E4(void);
/**
 * @brief No-op.
 */
void sanim_Finalize_4F30E9(void);
/**
 * @brief scrobject PostLoad (slot 0x1C, per-instance pass 3 of sobj_FinalizeLoad_4EEC5D) -- no work.
 * @param instance The instance (not read).
 */
void __cdecl sanim_PostLoad_4F30EE(struct sanim_instance *instance);

/* ------------------------------------------------------------------ */
/*  Content path -- playback pipeline.                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief scrobject Refresh (slot 0x20) -- (re)opens the animation stream.
 * @param instance The instance.
 * @return Not meaningful (callers ignore it).
 * @details Closes an open handle, then when backupFileName is set opens backupBasePath + backupFileName
 *          with Open(&animHandle, path, fps ? fps : 1, spoolSize, maxFrameSize, 12); on success clears
 *          endOfStream. Always clears dirtyFlag. The slot callers push a second (force) argument that
 *          is not read.
 *
 * Quirk: the empty sanim_StopPlayback_4F39CC is called after the Close and again after a successful
 *        Open when the Sound bit (playFlags bit1) is clear.
 */
int __cdecl sanim_Refresh_4F30FC(struct sanim_instance *instance);
/**
 * @brief scrobject Interpolate (slot 0x24) -- per-frame stream pump.
 * @param instance The instance.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: Loop and Once types behave the same -- both branches of the playOnce test at status 4 set
 *        endOfStream, and loopCount is never read, so every animation plays once.
 */
int __cdecl sanim_Interpolate_4F3201(struct sanim_instance *instance);
/**
 * @brief scrobject Render (slot 0x28) -- decodes and draws the Normal type into the view bitmap.
 * @param instance The instance.
 * @param bitmap Target bitmap.
 * @param clipRect Dirty clip rect, or NULL.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: with @p clipRect NULL the intersection rect is never written and the original uses
 *        uninitialised stack memory as the decode clip; the port zero-initialises it
 *        (sobj_RenderInstance_4F05F6 always passes a dirty rect).
 */
int __cdecl sanim_Render_4F3412(struct sanim_instance *instance,
                                struct insane_bitmap *bitmap, struct rect_xywh *clipRect);
/**
 * @brief scrobject Modify (slot 0x2C, "Modify..." / CTL+M in the original editor) -- re-opens the animation.
 * @param instance The instance.
 * @return The sanim_Refresh_4F30FC result.
 */
int __cdecl sanim_Modify_4F3630(struct sanim_instance *instance);

/* ------------------------------------------------------------------ */
/*  Editor (stubs in the playable build).                              */
/* ------------------------------------------------------------------ */

/**
 * @brief scrobject EditProperties (slot 0x30) -- "Anim Properties" SettingsDialog with 5 entries.
 *        Stub in the playable build; the details describe the original.
 * @param instance The instance.
 * @return The dialog result (non-zero = cancelled), or the Refresh result.
 * @details Type list (Normal / Direct Blit / Sound x Loop / Once; index = (bit1 ? 2 : bit0) + (playOnce
 *          ? 3 : 0)), YShift -> offsetY (0..100), Frame Rate -> fps (0..50), Spool Size -> spoolSize
 *          and Max Frame Size -> maxFrameSize (64000..2000000). On OK writes the values back, clears
 *          playFlags bits 0 and 1, sets bit (index % 3 - 1) for index % 3 of 1 or 2 (a byte-wide OR),
 *          sets playOnce = index >= 3 and calls Refresh.
 */
int __cdecl sanim_EditProperties_4F3643(struct sanim_instance *instance);
/**
 * @brief scrobject ImportFile (slot 0x34) -- "^f02Import Background Animation..." file dialog.
 *        Stub in the playable build; the details describe the original.
 * @param instance The instance.
 * @return The dialog result, or the Refresh result.
 * @details FileDialog (*.snm / *.snt / *.*) on animBasePath / animFileName; on OK copies them to the
 *          backup slots and calls Refresh.
 */
int __cdecl sanim_ImportAnimation_4F3806(struct sanim_instance *instance);
/**
 * @brief Slot 14 -- no-op.
 */
void sanim_Export_4F389B(void);
/**
 * @brief Slot 15 -- returns 0.
 */
int sanim_DragOverride_4F38A0(void);
/**
 * @brief OnClick -- returns 0.
 */
int sanim_OnClick_4F38A7(void);
/**
 * @brief scrobject SetProperty (slot 0x44, script SetVal).
 * @param instance The instance.
 * @param propId Property id.
 * @param pathOrValue propId 1: base path; propId 3: the frame rate as an int.
 * @param fileName propId 1: file name.
 * @param force propId 1: non-zero re-opens even when the path is unchanged.
 * @return Always 0.
 * @details propId 1 (source_anim): when both strings are set and either differs (case-insensitive) from
 *          the backup path / name, or @p force is set, copies them to backupBasePath / backupFileName
 *          and calls Refresh. propId 3 (framerate): fps = (int)pathOrValue, Refresh. Other ids
 *          (including the forwarded base ids 257..266) are ignored. The slot callers push a sixth
 *          argument that is not read.
 */
int __cdecl sanim_SetProperty_4F38AE(struct sanim_instance *instance, int propId,
                                     char *pathOrValue, char *fileName, int force);
/**
 * @brief scrobject GetProperty (slot 0x48, script GetVal).
 * @param instance The instance.
 * @param propId Property id.
 * @param outValue Receives the value (may be NULL).
 * @return Always 0.
 * @details propId 2 (stream_status): *outValue = animHandle != NULL && !endOfStream (dword store). The
 *          slot callers push out2..out4, not read.
 */
int __cdecl sanim_GetProperty_4F3976(struct sanim_instance *instance, int propId, int *outValue);

/* ------------------------------------------------------------------ */
/*  Playback callbacks + teardown (non-vtable).                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Stop playback -- no-op (original is a stub).
 *
 * Original: O_anim.c
 */
void sanim_StopPlayback_4F39CC(void);
/**
 * @brief blocky16 blit callback of Render (installed with Configure(1, cb, 0)), also called directly by
 *        Render.
 * @param targetBitmap Bitmap to draw into.
 * @param clipRect Clip rect.
 * @param x Destination X.
 * @param y Destination Y.
 * @param frameBitmap Decoded frame, or NULL for the last decoded one.
 * @param palette Frame palette.
 * @param convTable Colour conversion table.
 * @return Always 1.
 * @details @p frameBitmap set: stores @p convTable in sanim_ConvTable_669BD8 and blits @p frameBitmap
 *          into @p targetBitmap (bitmap_BlitDefault_52EAA7). @p frameBitmap NULL: Configure(3,
 *          &cachedFrame, 0) fetches blocky16's last decoded bitmap and blits it with the saved
 *          sanim_ConvTable_669BD8 (nothing when there is none).
 *
 * Original: O_anim.c
 */
int __cdecl sanim_RenderCallback_4F39D1(struct insane_bitmap *targetBitmap, struct rect_xywh *clipRect,
                                        int x, int y, struct insane_bitmap *frameBitmap,
                                        unsigned short *palette, int *convTable);
/**
 * @brief blocky16 blit callback of Interpolate for the Direct Blit / Sound types.
 * @param targetBitmap DecodeFrame render bitmap (Video->GetInfo()), not read.
 * @param clipRect Clip rect.
 * @param x Destination X.
 * @param y Destination Y.
 * @param frameBitmap Decoded frame (NULL: nothing to do).
 * @param palette Frame palette, not read.
 * @param convTable Colour conversion table.
 * @return Always 0.
 * @details Blits the decoded frame straight to the screen with Video->BlitLookup(frameBitmap, x, y,
 *          clipRect, convTable), bracketed by sanim_BlitActive_6BEE90 = 1 / 0, and stores @p convTable
 *          in sanim_ConvTable_669BD8.
 *
 * Quirk: sanim_FrameSkipCount_60EE10 starts at 1, so the first direct-blit frame of the process is
 *        counted away instead of blitted.
 */
int __cdecl sanim_BlockyCallback_4F3A55(struct insane_bitmap *targetBitmap, struct rect_xywh *clipRect,
                                        int x, int y, int *frameBitmap,
                                        unsigned short *palette, int *convTable);

#ifdef __cplusplus
}
#endif
