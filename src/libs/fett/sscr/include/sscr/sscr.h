#pragma once

/**
 * @file sscr.h
 * @brief SSCR -- the SCROLL SCROBJECT type driver. A SCROLL object in an SLB
 *        menu is an @ref sscr_instance (2864 bytes: the common
 *        @ref sobj_instance_base header + a database-backed scrolling list of
 *        text rows, a cached row-string array, colors, layout/padding, an
 *        animation slide/alpha block, and a child scrollbar widget). The
 *        driver registers a 19-slot @ref scrobject_vtable; per frame the
 *        framework calls Refresh (recompute the content rect + visible-row
 *        count, open the database, fill the row cache, (re)create the
 *        scrollbar) / Interpolate (fixed-point alpha + slide animation, mark
 *        dirty) / Render (sobj background + frame + the cached row text +
 *        scrollbar invalidate). Shipping SLBs contain no SCRL objects; in the
 *        original only the editor creates them.
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_scroll -- lifecycle vtable.
 *   - @c SCROBJECT=scroll     -- the type-driver vtable.
 *
 * Namespace prefix: sscr_ (module Init / Shutdown and the driver slots).
 *
 * The row data is read through @c database.lib (the .csv reader); see
 * @ref sscr_PopulateRowCache_4F4538.
 *
 * Original source file: Fett\source\O_scroll.c
 */

#include <stddef.h>          /* offsetof */

#include "swe/sobj.h"        /* sobj_instance_base, scrobject_vtable, sobj_instance */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "gui/gui.h"         /* struct gui_form_control, struct gui_form_def, gui_window */
#include "database/database.h" /* struct database_handle */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A SCROLL screen object instance (2864 bytes).
 *
 * Original: sscr_instance.
 */
struct sscr_instance {
    struct sobj_instance_base base;        /**< +0x000 Common 480-byte SCROBJECT header. */
    unsigned int          selectedTextColor; /**< +0x1E0 Selected-row text colour ARGB (only RGB used, OR-ed with the alpha). */
    unsigned int          selectedFillColor; /**< +0x1E4 Selected-row fill colour ARGB (FillRect behind the selected row). */
    char                 *rowCache[500];   /**< +0x1E8 Cached visible-row strings (heap-owned). */
    int                   fontId;          /**< +0x9B8 Font id of the row-height measure string; never written (0). */
    int                   displayFlags;    /**< +0x9BC 1 right / 2 centre justify, 4 scrollbar left / 8 none, 0x10 No Hilite / 0x20 Brighten. */
    int                   visibleRows;     /**< +0x9C0 Rows that fit in the content rect (1..500). */
    int                   totalRows;       /**< +0x9C4 Total record count of the database. */
    int                   rowHeight;       /**< +0x9C8 Measured row height (lineSpacing + font). */
    int                   paddingTop;      /**< +0x9CC */
    int                   paddingBottom;   /**< +0x9D0 */
    int                   paddingLeft;     /**< +0x9D4 */
    int                   paddingRight;    /**< +0x9D8 */
    int                   lineSpacing;     /**< +0x9DC */
    struct database_handle *dbHandle;      /**< +0x9E0 Open database handle (0 = closed). */
    int                   selectedItem;    /**< +0x9E4 Selected row index. */
    int                   displayFieldIndex;/**< +0x9E8 Database field index shown per row. */
    char                  dbPath[200];     /**< +0x9EC Database base path. */
    char                  dbFileName[64];  /**< +0xAB4 Database file name. */
    int                   horizSlide;      /**< +0xAF4 Animation start horizontal slide offset. */
    int                   vertSlide;       /**< +0xAF8 Animation start vertical slide offset. */
    int                   alphaStart;      /**< +0xAFC Animation start opacity. */
    int                   alphaEnd;        /**< +0xB00 Animation final opacity. */
    int                   scrollPos;       /**< +0xB04 Current scroll offset (top row). */
    struct rect_xywh    contentRect;     /**< +0xB08 Padded content rectangle. */
    struct gui_window    *scrollbar;       /**< +0xB18 Child scrollbar widget (0 = none). */
    int                   dirtyFlag;       /**< +0xB1C hasBeenDrawn / dirty flag. */
    int                   offsetX;         /**< +0xB20 Interpolated horizontal slide. */
    int                   offsetY;         /**< +0xB24 Interpolated vertical slide. */
    int                   alpha;           /**< +0xB28 Interpolated opacity. */
    int                   prevFlags;       /**< +0xB2C Cached (selected|pressed) state bits. */
};
_Static_assert(offsetof(struct sscr_instance, base) == 0x0, "sscr_instance.base at +0x0");
_Static_assert(offsetof(struct sscr_instance, selectedTextColor) == 0x1E0, "sscr_instance.selectedTextColor at +0x1E0");
_Static_assert(offsetof(struct sscr_instance, selectedFillColor) == 0x1E4, "sscr_instance.selectedFillColor at +0x1E4");
_Static_assert(offsetof(struct sscr_instance, rowCache) == 0x1E8, "sscr_instance.rowCache at +0x1E8");
_Static_assert(offsetof(struct sscr_instance, fontId) == 0x9B8, "sscr_instance.fontId at +0x9B8");
_Static_assert(offsetof(struct sscr_instance, displayFlags) == 0x9BC, "sscr_instance.displayFlags at +0x9BC");
_Static_assert(offsetof(struct sscr_instance, visibleRows) == 0x9C0, "sscr_instance.visibleRows at +0x9C0");
_Static_assert(offsetof(struct sscr_instance, totalRows) == 0x9C4, "sscr_instance.totalRows at +0x9C4");
_Static_assert(offsetof(struct sscr_instance, rowHeight) == 0x9C8, "sscr_instance.rowHeight at +0x9C8");
_Static_assert(offsetof(struct sscr_instance, paddingTop) == 0x9CC, "sscr_instance.paddingTop at +0x9CC");
_Static_assert(offsetof(struct sscr_instance, paddingBottom) == 0x9D0, "sscr_instance.paddingBottom at +0x9D0");
_Static_assert(offsetof(struct sscr_instance, paddingLeft) == 0x9D4, "sscr_instance.paddingLeft at +0x9D4");
_Static_assert(offsetof(struct sscr_instance, paddingRight) == 0x9D8, "sscr_instance.paddingRight at +0x9D8");
_Static_assert(offsetof(struct sscr_instance, lineSpacing) == 0x9DC, "sscr_instance.lineSpacing at +0x9DC");
_Static_assert(offsetof(struct sscr_instance, dbHandle) == 0x9E0, "sscr_instance.dbHandle at +0x9E0");
_Static_assert(offsetof(struct sscr_instance, selectedItem) == 0x9E4, "sscr_instance.selectedItem at +0x9E4");
_Static_assert(offsetof(struct sscr_instance, displayFieldIndex) == 0x9E8, "sscr_instance.displayFieldIndex at +0x9E8");
_Static_assert(offsetof(struct sscr_instance, dbPath) == 0x9EC, "sscr_instance.dbPath at +0x9EC");
_Static_assert(offsetof(struct sscr_instance, dbFileName) == 0xAB4, "sscr_instance.dbFileName at +0xAB4");
_Static_assert(offsetof(struct sscr_instance, horizSlide) == 0xAF4, "sscr_instance.horizSlide at +0xAF4");
_Static_assert(offsetof(struct sscr_instance, vertSlide) == 0xAF8, "sscr_instance.vertSlide at +0xAF8");
_Static_assert(offsetof(struct sscr_instance, alphaStart) == 0xAFC, "sscr_instance.alphaStart at +0xAFC");
_Static_assert(offsetof(struct sscr_instance, alphaEnd) == 0xB00, "sscr_instance.alphaEnd at +0xB00");
_Static_assert(offsetof(struct sscr_instance, scrollPos) == 0xB04, "sscr_instance.scrollPos at +0xB04");
_Static_assert(offsetof(struct sscr_instance, contentRect) == 0xB08, "sscr_instance.contentRect at +0xB08");
_Static_assert(offsetof(struct sscr_instance, scrollbar) == 0xB18, "sscr_instance.scrollbar at +0xB18");
_Static_assert(offsetof(struct sscr_instance, dirtyFlag) == 0xB1C, "sscr_instance.dirtyFlag at +0xB1C");
_Static_assert(offsetof(struct sscr_instance, offsetX) == 0xB20, "sscr_instance.offsetX at +0xB20");
_Static_assert(offsetof(struct sscr_instance, offsetY) == 0xB24, "sscr_instance.offsetY at +0xB24");
_Static_assert(offsetof(struct sscr_instance, alpha) == 0xB28, "sscr_instance.alpha at +0xB28");
_Static_assert(offsetof(struct sscr_instance, prevFlags) == 0xB2C, "sscr_instance.prevFlags at +0xB2C");
_Static_assert(sizeof(struct sscr_instance) == 2864, "sscr_instance must be 2864 bytes");


/* ------------------------------------------------------------------ */
/*  Module globals (defined in sscr.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable  sscr_ModuleVtable_610BC8;
extern struct scrobject_vtable   sscr_ObjectVtable_610BD8;
extern struct lec_share         *sscr_Share_66AF68;
extern void                     *sscr_Config_66AF6C;

/* ------------------------------------------------------------------ */
/*  Module lifecycle + the SCROBJECT vtable functions.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init (lec_module_vtable slot 0) of swe_scroll.
 * @param share LecShare service registry.
 * @param param Module parameter from the init table (stored, never read).
 * @return Always 0.
 * @details Stores @p share / @p param in sscr_Share_66AF68 / sscr_Config_66AF6C, then registers
 *          LECMODULE=swe_scroll -> sscr_ModuleVtable_610BC8 and SCROBJECT=scroll ->
 *          sscr_ObjectVtable_610BD8.
 */
int __cdecl sscr_Init_4F3AC0(struct lec_share *share, void *param);
/**
 * @brief Module Shutdown -- unregisters the services.
 */
int __cdecl sscr_Shutdown_4F3B01(void);
/**
 * @brief Module Startup -- no-op.
 */
int __cdecl sscr_Startup_4F3B27(void);
/**
 * @brief Module Cleanup -- no-op.
 */
void __cdecl sscr_Cleanup_4F3B2E(void);

/**
 * @brief Object Query (slot 0): driver metadata strings.
 * @param cmd 0 "Scroll", 1 short description, 2 long description, 3 tag "SCRL", 4 type name "Scroll", 5
 *       editor hotkey "s".
 * @return The string; sscr_str_Empty_66AF90 for any other cmd.
 */
char *__cdecl sscr_Query_4F3B33(int cmd);
/**
 * @brief Object Create (slot 1): allocate a zeroed 2864-byte scroll object with defaults.
 * @param outInstance Receives the new object (NULL on failure).
 * @return 0 on success, -1 when the allocation failed.
 * @details Memory.Alloc(2864, O_scroll.c, line 180), memset 0, then the four paddings = 5, alphaStart =
 *          alphaEnd = 255, selectedTextColor = 0xFF000000 (black), selectedFillColor = 0xFFFFFFFF
 *          (white).
 *
 * Original: O_scroll.c
 */
int __cdecl sscr_Create_4F3B98(struct sscr_instance **outInstance);
/**
 * @brief Object Destroy (slot 2): close the database, destroy the scrollbar and free the object.
 * @param instance Address of the object pointer; cleared on success.
 * @return Not meaningful (callers ignore it).
 * @details Logs "Free Null handle." (line 207) / "Free Null object." (line 208) for a NULL handle /
 *          object; otherwise database_Close_504529(dbHandle) when open, DestroyWindow(&scrollbar) when
 *          present, Free (line 213), *instance = NULL.
 *
 * Original: O_scroll.c
 */
int __cdecl sscr_Destroy_4F3C65(struct sscr_instance **instance);
/**
 * @brief Object Load (slot 3): read the SCRL record body.
 * @param file FILE service handle.
 * @param instance Scroll object being loaded.
 * @return Always 0.
 * @details Line 1 (tag line, width 79) is skipped. Line 2 (width 199) "%ld %lx %lx %d %d %d %d %d":
 *          displayFlags, selectedTextColor, selectedFillColor, paddingTop, paddingBottom, paddingLeft,
 *          paddingRight, lineSpacing. Line 3 "%d %d %d %d": horizSlide, vertSlide, alphaStart,
 *          alphaEnd. Line 4: dbPath, line 5: dbFileName (each str_SkipTokens(buf, 0) then
 *          str_TrimString). Line 6 "%d %d": selectedItem, displayFieldIndex. Lines 3..6 are read with
 *          width 79. fontId is not stored in the file.
 */
int __cdecl sscr_Load_4F3D22(void *file, struct sscr_instance *instance);
/**
 * @brief Object Save (slot 4): write the SCRL record (inverse of sscr_Load_4F3D22).
 * @param file FILE service handle.
 * @param instance Scroll object being saved.
 * @param indent Indent depth (one space per level).
 * @return Always 0.
 * @details Indent of one space per level, then "%sSCRL", "%s %ld %lx %lx %d %d %d %d %d", "%s %d %d %d
 *          %d", "%s %s" (dbPath), "%s %s" (dbFileName), "%s %d %d".
 */
int __cdecl sscr_Save_4F3EBD(void *file, struct sscr_instance *instance, int indent);
/**
 * @brief Class Cleanup -- no-op.
 */
void __cdecl sscr_ObjCleanup_4F4033(void);
/**
 * @brief Class Finalize -- no-op.
 */
void __cdecl sscr_Finalize_4F4038(void);
/**
 * @brief PostLoad -- no-op.
 */
void __cdecl sscr_PostLoad_4F403D(void);
/**
 * @brief Object Refresh (slot 8): lay out the list, (re)open the database, fill the row cache and
 *        rebuild the scrollbar.
 * @param instance Scroll object.
 * @param force Pushed as 1 by every caller; not read.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl sscr_Refresh_4F4042(struct sscr_instance *instance, int force);
/**
 * @brief GUI callback of the scrollbar: follow the thumb, refill the row cache and run the object's
 *        script.
 * @param scrollbar Scrollbar window (not read).
 * @param msg GUI message; only 5 is handled.
 * @param submsg Sub-message (7 = no position change, 31/32 force a frame).
 * @param instance Owning scroll object (callback user data).
 * @param scrollPos New first visible row.
 * @return Always 0.
 */
int __cdecl sscr_ScrollCallback_4F4487(struct gui_window *scrollbar, int msg, int submsg,
                                       struct sscr_instance *instance, int scrollPos);
/**
 * @brief Rebuild rowCache: one string per visible database row, starting at scrollPos.
 * @param instance Scroll object.
 * @details Frees every non-NULL entry of rowCache[500] (line 420), opens the database when dbHandle is
 *          NULL, then for each row from scrollPos while row < scrollPos + visibleRows and row <
 *          totalRows: database_SeekLine(row, 0), len = database_GetFieldLength(displayFieldIndex),
 *          Alloc(len + 1, line 432), database_ReadField into it and cut it at the first CR or LF.
 *
 * Original: O_scroll.c
 */
void __cdecl sscr_PopulateRowCache_4F4538(struct sscr_instance *instance);
/**
 * @brief Object Interpolate (slot 9): fade and slide state for a 16.16 progress, plus dirty-rect
 *        queuing.
 * @param instance Scroll object.
 * @param progress Animation progress, 16.16 fixed point (0x10000 = end).
 * @param forceRedraw Non-zero forces the dirty rects. Callers pass a fourth argument (time) that is not
 *       read.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl sscr_Interpolate_4F4757(struct sscr_instance *instance, int progress, int forceRedraw);
/**
 * @brief Object Render (slot 10): background, frame and the cached rows of the list.
 * @param instance Scroll object.
 * @param bitmap Target bitmap.
 * @param clipRect Optional clip rect. Callers pass two more arguments (editColor, showMenuBar) that are
 *       not read.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: with clipRect NULL the original uses its uninitialised local clip rect; the port computes the
 *        framed rect before the test, so that path draws with the framed rect.
 */
int __cdecl sscr_Render_4F499B(struct sscr_instance *instance,
                               struct insane_bitmap *bitmap, struct rect_xywh *clipRect);
/**
 * @brief Object Modify (slot 11; CTL+M and the "Set Database..." button in the original editor): pick
 *        the database.
 * @param instance Scroll object.
 * @return Refresh result (unused by the callers).
 * @details Closes dbHandle, then swe_UpdateDatabasePath_5085A3(dbPath, dbFileName, &selectedItem,
 *          &displayFieldIndex) (the SWE database picker; its file dialog is a stub in the playable build)
 *          and Refresh(instance, 1).
 */
int __cdecl sscr_Modify_4F4E08(struct sscr_instance *instance);
/**
 * @brief Object EditProperties (slot 12): the "Scroll Properties" form (27 controls). Editor only:
 *        the body is a stub in the playable build.
 * @param instance Scroll object.
 * @return Dialog result on cancel, Refresh result on OK.
 *
 * Quirk: the Foreground "A" spinner (control 26) edits alphaEnd (Final Opacity), not the alpha byte of
 *        foreColor, which is forced to 0xFF.
 */
int __cdecl sscr_EditProperties_4F4E7E(struct sscr_instance *instance);
/**
 * @brief ImportFile -- no-op.
 */
void __cdecl sscr_ImportFile_4F571A(void);
/**
 * @brief Export -- no-op.
 */
void __cdecl sscr_Export_4F571F(void);
/**
 * @brief DragOverride -- returns 0 (no override).
 */
int __cdecl sscr_DragOverride_4F5724(void);
/**
 * @brief Object OnClick (slot 16): select the clicked row.
 * @param instance Scroll object.
 * @param x Click x.
 * @param y Click y.
 * @return Always 0.
 * @details When (x, y) is inside contentRect: row = (y - contentRect.y) / rowHeight; if 0 <= row <
 *          visibleRows and row + scrollPos < totalRows, selectedItem = row + scrollPos and dirtyFlag =
 *          0. The fourth slot argument (buttons) is not read.
 *
 * Quirk: idiv by rowHeight is unchecked (4F5764).
 */
int __cdecl sscr_OnClick_4F572B(struct sscr_instance *instance, int x, int y);
/**
 * @brief Object SetProperty (slot 17): script access to the list.
 * @param instance Scroll object.
 * @param propId Property id.
 * @param param1 Path string (1) or integer value (4, 256).
 * @param param2 File name string (1).
 * @param param3 Selected row (1).
 * @param param4 Display field index (1).
 * @return Always 0.
 */
int __cdecl sscr_SetProperty_4F57C0(struct sscr_instance *instance, int propId,
                                    char *param1, char *param2, int param3, int param4);
/**
 * @brief Object GetProperty (slot 18).
 * @param instance Scroll object.
 * @param propId Property id.
 * @param out1 Receives the int value (4, 256) or the path string (1).
 * @param out2 Receives the file name (1).
 * @return Always 0.
 * @details 1: copies dbPath into @p out1 and dbFileName into @p out2 (each when non-NULL; out1 is then
 *          a char buffer); 4: *out1 = scrollPos; 256: *out1 = selectedItem (dword stores, 4F5B56 /
 *          4F5BA6). out3 / out4 of the slot are not read.
 */
int __cdecl sscr_GetProperty_4F5B1B(struct sscr_instance *instance, int propId,
                                    int *out1, char *out2);

#ifdef __cplusplus
}
#endif
