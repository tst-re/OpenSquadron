#pragma once

/**
 * @file dirtyrect.h
 * @brief Dirty-rectangle accumulator: the per-frame list of screen regions
 *        that changed and must be cleared and re-rendered.
 *
 * Up to @ref DIRTYRECT_MAX rects; @ref dirtyrect_AddRectMerge_50309C
 * coalesces rects that overlap (cascading the merge) so the list stays small.
 * Registered as @c LECMODULE=swe_dirtyrect with a 3-slot
 * @c DEBUG=swe_dirtyrect_debug interface.
 *
 * Namespace prefix: dirtyrect_
 * Original source file: D:\Scoundrel\Code\Fett\source\Dirty.c
 */

#include "insane/bitmap.h"      /* struct rect_xywh */
#include "lecshare/types.h"     /* struct lec_share, lec_module_vtable */

#ifdef __cplusplus
extern "C" {
#endif

struct insane_debug_vtable;
struct virtherc_vtable;

/** @brief Capacity of the dirty-rect list. */
#define DIRTYRECT_MAX 50

/* ------------------------------------------------------------------ */
/*  Module globals (Dirty.c).                                          */
/* ------------------------------------------------------------------ */

extern struct lec_share         *dirtyrect_Share_6A5F78;            /**< module share */
extern struct virtherc_vtable   *dirtyrect_VirthercService_6A5F7C;  /**< console for the dump (NULL = none) */
extern struct rect_xywh          dirtyrect_Rects_6A5F80[DIRTYRECT_MAX]; /**< the rect list */
extern int                       dirtyrect_Reserved_6A62A0[4];      /**< unreferenced module data */
extern void                     *dirtyrect_Config_6A62B0;           /**< module config handle */
extern int                       dirtyrect_RectCount_6A62B4;        /**< entries in use */
extern int                       dirtyrect_VerboseLevel_6A62B8;     /**< debug level; 0xC0000000 enables the dump */
extern char                      dirtyrect_EmptyString_6A62BC[4];   /**< "" for unknown info queries */

/** @brief Module lifecycle vtable registered as @c LECMODULE=swe_dirtyrect (0x6196D8). */
extern struct lec_module_vtable   dirtyrect_ModuleVtable_6196D8;

/** @brief Debug interface registered as @c DEBUG=swe_dirtyrect_debug (0x6196E8). */
extern struct insane_debug_vtable dirtyrect_DebugVtable_6196E8;

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module slot 0: stores share/param and registers LECMODULE=swe_dirtyrect and
 *        DEBUG=swe_dirtyrect_debug.
 * @param share LEC share.
 * @param param Module parameter, kept in dirtyrect_Config_6A62B0.
 * @return 0.
 */
int __cdecl dirtyrect_Init_502EE0(struct lec_share *share, void *param);

/**
 * @brief Module slot 1: unregisters the DEBUG and LECMODULE services.
 * @return The UnregisterService result for the LECMODULE entry.
 */
int __cdecl dirtyrect_Shutdown_502F21(void);

/**
 * @brief Module slot 2: clears the rect list and acquires the VIRTHERC.dump_rects console service.
 * @return 0.
 */
int __cdecl dirtyrect_Startup_502F47(void);

/**
 * @brief Module slot 3: releases the console service when it was acquired.
 * @return ReleaseService result, or 0 when no service was acquired.
 */
int __cdecl dirtyrect_Cleanup_502F74(void);

/* ------------------------------------------------------------------ */
/*  Rect list.                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Prints the dirty rects to the VirtHerc console (when enabled) and empties the list.
 */
void __cdecl dirtyrect_FlushAndDump_502F94(void);

/**
 * @brief Adds a dirty rect given by position and size.
 * @param x Left.
 * @param y Top.
 * @param width Width (<= 0 ignored).
 * @param height Height (<= 0 ignored).
 */
void __cdecl dirtyrect_AddRect_50306E(int x, int y, int width, int height);

/**
 * @brief Adds a dirty rect, merging it with overlapping entries.
 * @param rect Rect to add.
 *
 * Quirk: on overflow the rect is merged into entry 0, which can grow to cover most of the screen.
 * Original: Dirty.c
 */
void __cdecl dirtyrect_AddRectMerge_50309C(struct rect_xywh *rect);

/**
 * @brief Number of dirty rects accumulated this frame.
 * @return dirtyrect_RectCount_6A62B4.
 */
int __cdecl dirtyrect_GetCount_50327E(void);

/**
 * @brief Returns a dirty rect by index (logs on an out-of-range index).
 * @param index Entry index, valid 0..count-1.
 * @return Pointer to the entry (also when out of range).
 *
 * Quirk: the pointer is returned even after the log message.
 * Original: Dirty.c
 */
struct rect_xywh *__cdecl dirtyrect_GetRect_503288(int index);

/* ------------------------------------------------------------------ */
/*  DEBUG interface slots.                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Debug slot 0: module name, title or help text.
 * @param query 0 = name, 1 = title, 2 = help text.
 * @return Static string (dirtyrect_EmptyString_6A62BC for unknown queries).
 */
char *__cdecl dirtyrect_DebugGetInfo_5032C0(int query);

/**
 * @brief Debug slot 1: sets dirtyrect_VerboseLevel_6A62B8.
 * @param level New level (bits 0xC0000000 enable the console dump).
 * @return @p level.
 */
int __cdecl dirtyrect_DebugSetVerbose_5032FC(int level);

/**
 * @brief Debug slot 2: returns dirtyrect_VerboseLevel_6A62B8.
 * @return Verbose level.
 */
int __cdecl dirtyrect_DebugGetVerbose_503309(void);

#ifdef __cplusplus
}
#endif
