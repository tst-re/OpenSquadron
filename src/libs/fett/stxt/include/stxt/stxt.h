#pragma once

/**
 * @file stxt.h
 * @brief STXT -- the TEXT SCROBJECT type driver. A TEXT object in an SLB
 *        menu is an @ref stxt_instance (900 bytes: the common
 *        @ref sobj_instance_base header + text-specific fields). The driver
 *        registers a 19-slot @ref scrobject_vtable; per frame the framework
 *        calls Refresh (pull text) / Interpolate (eased slide/alpha) /
 *        Render (draw background + frame + glyphs).
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_text -- lifecycle vtable.
 *   - @c SCROBJECT=text     -- the type-driver vtable.
 *
 * Namespace prefix: stxt_ (driver) + swe_ (the two module-init fns that
 * physically live in SWE.C in the original).
 *
 * Original source file: O_Text.c
 */

#include <stddef.h>         /* offsetof */
#include "swe/sobj.h"        /* sobj_instance_base, scrobject_vtable, sobj_instance */
#include "insane/services.h" /* struct gui_window */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

struct database_handle;

/**
 * @brief A TEXT screen object instance (900 bytes).
 *
 * Original: stxt_instance.
 */
struct stxt_instance {
    struct sobj_instance_base base; /**< +0x000 Common 480-byte SCROBJECT header. */
    void  *textBuffer1;             /**< +0x1E0 Embedded text (polyglot key / script text). */
    void  *textBuffer2;             /**< +0x1E4 Resolved text: "^fNN" font marker + text. */
    int    textSkipOffset;          /**< +0x1E8 Offset of the visible text inside textBuffer2. */
    int    unused_1EC;              /**< +0x1EC Never referenced. */
    int    displayFlags;            /**< +0x1F0 0x1 right, 0x2 centre, 0x4 autowrap, 0x8 scrollbar always,
                                         0x10 scrollbar auto, 0x20 scrollbar left, 0x80 database source,
                                         0x100 valign bottom, 0x200 valign centre, 0x400 rollover highlight. */
    unsigned int linkColor;         /**< +0x1F4 Text link colour. */
    unsigned int linkHighlightColor;/**< +0x1F8 Highlighted link / rollover text colour. */
    int    paddingTop;              /**< +0x1FC */
    int    paddingBottom;           /**< +0x200 */
    int    paddingLeft;             /**< +0x204 */
    int    paddingRight;            /**< +0x208 */
    int    fontId;                  /**< +0x20C */
    struct database_handle *dbHandle; /**< +0x210 Database handle (NULL = none). */
    int    dbLine;                  /**< +0x214 Database line. */
    int    dbField;                 /**< +0x218 Database field index. */
    char   textPath[200];           /**< +0x21C */
    char   textFile[64];            /**< +0x2E4 */
    int    horizSlide;              /**< +0x324 */
    int    vertSlide;               /**< +0x328 */
    int    alphaStart;              /**< +0x32C */
    int    alphaEnd;                /**< +0x330 */
    struct rect_xywh contentRect; /**< +0x334 base.rect shrunk by the paddings (and the scrollbar). */
    struct gui_window *scrollbarWindow;     /**< +0x344 Scrollbar window made by Render. */
    struct gui_window *prevScrollbarWindow; /**< +0x348 Previous bar, destroyed after the next Render. */
    int    uniqueId;                /**< +0x34C smapn unique id. */
    int    scrollOffset;            /**< +0x350 Scroll position (set by the scrollbar callback). */
    int    hasBeenDrawn;            /**< +0x354 */
    int    linkActive;              /**< +0x358 */
    struct rect_xywh dirtyRect;   /**< +0x35C */
    int    cachedSlideX;            /**< +0x36C Current slide offsets, as of the last Interpolate. */
    int    cachedSlideY;            /**< +0x370 */
    int    cachedAlpha;             /**< +0x374 */
    int    cachedVisibility;        /**< +0x378 */
    int    cachedFlags;             /**< +0x37C */
    int    textEndY;                /**< +0x380 Y just below the text last drawn by Render. */
};

_Static_assert(sizeof(struct stxt_instance) == 900, "stxt_instance must be 900 bytes");
_Static_assert(offsetof(struct stxt_instance, linkColor) == 0x1F4, "linkColor offset");
_Static_assert(offsetof(struct stxt_instance, paddingTop) == 0x1FC, "paddingTop offset");
_Static_assert(offsetof(struct stxt_instance, paddingRight) == 0x208, "paddingRight offset");
_Static_assert(offsetof(struct stxt_instance, dbHandle) == 0x210, "dbHandle offset");
_Static_assert(offsetof(struct stxt_instance, contentRect) == 0x334, "contentRect offset");
_Static_assert(offsetof(struct stxt_instance, scrollbarWindow) == 0x344, "scrollbarWindow offset");
_Static_assert(offsetof(struct stxt_instance, scrollOffset) == 0x350, "scrollOffset offset");
_Static_assert(offsetof(struct stxt_instance, cachedSlideX) == 0x36C, "cachedSlideX offset");
_Static_assert(offsetof(struct stxt_instance, textEndY) == 0x380, "textEndY offset");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in stxt.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable  stxt_ModuleVtable_617318;
extern struct scrobject_vtable   stxt_ObjectVtable_617328;
extern struct lec_share         *stxt_Share_672988;
extern void                     *stxt_Config_672990;

/* ------------------------------------------------------------------ */
/*  Module lifecycle (swe_*) + the SCROBJECT vtable functions.         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init: register LECMODULE=swe_text and SCROBJECT=text.
 * @param share LecShare dispatch table.
 * @param param Init-table parameter, stored and not read afterwards.
 * @return Always 0.
 */
int __cdecl stxt_Init_4FC5E0(struct lec_share *share, void *param);

/**
 * @brief Module Shutdown: unregister the SCROBJECT and LECMODULE services.
 * @return Result of the last UnregisterService call.
 */
int stxt_Shutdown_4FC621(void);

/**
 * @brief Module Startup (lifecycle vtable slot): no-op.
 * @return Always 0.
 */
int stxt_Startup_4FC647(void);

/**
 * @brief Module Cleanup (lifecycle vtable slot): no-op.
 */
void stxt_Cleanup_4FC64E(void);

/**
 * @brief Query type metadata (scrobject slot 0).
 * @param cmd 0 = name, 1 = short description, 2 = long description, 3 = prefix ("TEXT"), 4 = type name
 *       ("Text"), 5 = char id ("T").
 * @return String pointer, or the shared empty string for an unknown cmd.
 */
char *__cdecl stxt_Query_4FC653(int cmd);

/**
 * @brief Allocate and initialise a 900-byte text instance (scrobject slot 1).
 * @param outInstance Receives the new instance (NULL if the allocation failed).
 * @return 0 on success, -1 if the allocation failed.
 * @details Seeds the link colours, a unique id, paddings of 5 and alpha 255/255 (see Stxt.md).
 */
int __cdecl stxt_Create_4FC6B8(struct stxt_instance **outInstance);

/**
 * @brief Free a text instance with its buffers, database handle and scrollbar windows (scrobject slot
 *        2).
 * @param instanceHandle Address of the instance pointer; set to NULL on exit.
 * @return Not a meaningful result (the slot is typed int).
 *
 * Quirk: (*instanceHandle)->uniqueId is read before the NULL checks, so the "Free Null ..." log
 *        messages are unreachable.
 */
int __cdecl stxt_Destroy_4FC796(struct stxt_instance **instanceHandle);

/**
 * @brief Load a text object from a scene file (scrobject slot 3).
 * @param fileHandle Open scene file.
 * @param instance Object to fill.
 * @return 0 on success, -1 if the text buffer allocation failed.
 * @details Reads the lines Save writes (see Stxt.md, "Text format"); the script text up to a TEND token
 *          becomes textBuffer1; a zero alphaStart/alphaEnd pair becomes 255/255.
 */
int __cdecl stxt_Load_4FC91D(void *fileHandle, struct stxt_instance *instance);

/**
 * @brief Save a text object to a scene file (scrobject slot 4); the format is that of Load.
 * @param fileHandle Open scene file.
 * @param instance Object to write.
 * @param indentLevel Number of TABs of indentation.
 * @return Always 0.
 *
 * Quirk: the 80-byte indent buffer is not bounds-checked against indentLevel.
 */
int __cdecl stxt_Save_4FCCC9(void *fileHandle, struct stxt_instance *instance, int indentLevel);

/**
 * @brief Cleanup slot (scrobject slot 5): release all hyperlink data (slnk_FreeAllLinks).
 */
void stxt_ObjCleanup_4FCEF9(void);

/**
 * @brief Finalize slot (scrobject slot 6): no-op.
 */
void stxt_Finalize_4FCF03(void);

/**
 * @brief PostLoad slot (scrobject slot 7): no-op.
 * @param instance Ignored.
 */
void __cdecl stxt_PostLoad_4FCF08(int instance);

/**
 * @brief Resolve the display text and lay the object out (scrobject slot 8).
 * @param text Text object.
 * @return Not a meaningful result (the slot is typed int).
 * @details Rebuilds textBuffer2 as "^fNN" + text from the database or the polyglot table, parses
 *          hyperlinks, moves the scrollbar window aside and recomputes contentRect (see Stxt.md,
 *          "Refresh").
 *
 * Quirk: the font marker uses two decimal digits of fontId without clamping.
 */
int __cdecl stxt_Refresh_4FCF16(struct stxt_instance *text);

/**
 * @brief Per-frame update (scrobject slot 9): eased alpha and slide offsets, dirty-rectangle upkeep.
 * @param text Text object.
 * @param t 16.16 fixed-point progress.
 * @param forceRedraw Non-zero forces the dirty-rect update.
 * @return slideX (a leftover; the slot is typed int).
 * @details Rebuilds the dirty rectangle only when the cached values differ (see Stxt.md,
 *          "Interpolate").
 */
int __cdecl stxt_Interpolate_4FD52A(struct stxt_instance *text, int t, int forceRedraw);

/**
 * @brief Draw background, frame, text and scrollbar into a dirty rectangle (scrobject slot 10).
 * @param text Text object.
 * @param bitmap Target bitmap.
 * @param clipRect Dirty rectangle to draw into.
 * @param editColor Not read.
 * @param addDirtyRect Not read.
 * @return Not a meaningful result (the slot is typed int).
 * @details Nothing is drawn when the slid and grown object rectangle misses clipRect; see Stxt.md,
 *          "Render".
 *
 * Quirk: the original leaves its draw rectangle uninitialised when clipRect is NULL; callers pass a
 *        rectangle.
 */
int __cdecl stxt_Render_4FD870(struct stxt_instance *text, struct insane_bitmap *bitmap,
                               struct rect_xywh *clipRect, int editColor, int addDirtyRect);

/**
 * @brief Scrollbar callback installed by Render; stores the scroll position and invalidates the links.
 * @param scrollbar Scrollbar window.
 * @param msg Message (5 = value changed; others are ignored).
 * @param submsg Sub-message.
 * @param text Owning text object.
 * @param scrollPos New scroll position.
 * @return Always 0.
 */
int __cdecl stxt_ScrollCallback_4FDFED(struct gui_window *scrollbar, int msg,
                                       int submsg, struct stxt_instance *text, int scrollPos);

/**
 * @brief Edit the text source of the object (scrobject slot 11, editor): database path or text dialog.
 * @param text Text object.
 * @return Result of stxt_Refresh_4FCF16, which it always runs last.
 */
int __cdecl stxt_Modify_4FE063(struct stxt_instance *text);

/**
 * @brief Editor dialog for the common properties of a text object (scrobject slot 12).
 * @param text Text object.
 * @return Non-zero if the dialog was cancelled, otherwise the result of stxt_Refresh_4FCF16.
 * @details Control-to-field mapping: see Stxt.md, "Modify and the editor forms".
 *
 * Quirk: stateFlags bit 0x20 is only ever set (by Action 3 / 4) and never cleared by this dialog.
 */
int __cdecl stxt_EditProperties_4FE135(struct stxt_instance *text);

/**
 * @brief ImportFile slot (scrobject slot 13): no-op.
 */
void stxt_ImportFile_4FEC86(void);

/**
 * @brief Export slot (scrobject slot 14): no-op.
 */
void stxt_Export_4FEC8B(void);

/**
 * @brief DragOverride slot (scrobject slot 15).
 * @return Always 0.
 */
int stxt_DragOverride_4FEC90(void);

/**
 * @brief OnClick slot (scrobject slot 16): no click handling; the slot's arguments are not declared or
 *        read.
 * @return Always 0.
 */
int stxt_OnClick_4FEC97(void);

/**
 * @brief Set a text property (scrobject slot 17).
 * @param text Text object.
 * @param propId Selector: 1 database source, 2 embedded text, 3 alphaEnd, 4 clear text, 5 alignment, 6
 *       font, 257 refresh, 268 move; others are ignored (details in Stxt.md).
 * @param param1 Path or text pointer, or integer value.
 * @param param2 File name pointer, or integer value.
 * @param param3 Integer value (dbLine, or start delay for 268).
 * @param param4 Integer value (dbField, or duration for 268).
 * @return Always 0.
 */
int __cdecl stxt_SetProperty_4FEC9E(struct stxt_instance *text, int propId, char *param1, char *param2, int param3, int param4);

/**
 * @brief Get a text property (scrobject slot 18); results go through the out pointers, a NULL one is
 *        skipped.
 * @param text Text object.
 * @param propId Selector: 1 database source, 2 text, 3 alphaEnd, 4 text end y, 5 alignment, 6 font, 7
 *       textBuffer2; others are ignored (details in Stxt.md).
 * @param out1 First result pointer.
 * @param out2 Second result pointer.
 * @param out3 Third result pointer (propId 1 only).
 * @param out4 Fourth result pointer (propId 1 only).
 * @return Always 0.
 *
 * Quirk: propId 1 writes through out3 and out4 although the scrobject vtable declares only two outputs.
 */
int __cdecl stxt_GetProperty_4FF076(struct stxt_instance *text, int propId, void *out1, void *out2, void *out3, void *out4);

#ifdef __cplusplus
}
#endif
