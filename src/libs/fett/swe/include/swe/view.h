#pragma once

/**
 * @file view.h
 * @brief SWE view (SLB file) loader -- parse a SweetView Layout file into
 *        the current view: instances + the three view-level FCode scripts,
 *        recursively pulling in underlay/overlay layers.
 *
 * Namespace prefix: swe_
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 */

#include "list/list.h"   /* struct memory_track_entry */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  View-state globals (defined in swe_view.c)                         */
/* ------------------------------------------------------------------ */

extern char swe_CurrentBasePath_6AEC38[200];
extern char swe_CurrentFileName_6AED00[64];
extern char swe_UnderlayBasePath_6AE748[200];
extern char swe_UnderlayFileName_6AE810[64];
extern char swe_OverlayBasePath_6AE850[200];
extern char swe_OverlayFileName_6AE918[64];
extern char swe_LineBuffer_6AE960[200];

extern int  swe_SymTable_6AE6A4;        /**< script symbol-table handle for this view */
extern int  swe_ScriptEnter_6AE6A8;     /**< view-level Enter (event 101) script handle */
extern int  swe_ScriptLoop_6AE6AC;      /**< view-level Loop  (event 102) script handle */
extern int  swe_ScriptExit_6AE6B0;      /**< view-level Exit  (event 103) script handle */
extern int  swe_LayerCount_6AE6B4;      /**< number of loaded underlay/overlay layers (max 10) */
extern int  swe_LayerScriptEnter_6AE6B8[10];
extern int  swe_LayerScriptLoop_6AE6E0[10];
extern int  swe_LayerScriptExit_6AE708[10];

/* ------------------------------------------------------------------ */
/*  View loader API                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Tear down the current view: stop scripts, reset the symbol table, destroy all instances,
 *        release the view + layer script handles.
 */
int swe_ClearCurrentView_506421(void);

/**
 * @brief Post-load finalize: free the link table, then run each type
 *        driver's per-module Cleanup + Finalize and each instance's
 *        per-instance PostLoad + Refresh.
 */
void sobj_FinalizeLoad_4EEC5D(void);

/**
 * @brief Most views in a chain of underlay and overlay references that swe_ParseSLBFile_506B4F reads (a guard).
 * @details The first view counts, so the chain has at most SWE_MAX_VIEW_NESTING - 1 references.
 */
#define SWE_MAX_VIEW_NESTING 8

/**
 * @brief Parse an SLB file into the current (or a sub-/layer) view.
 * @param isSubView 0 = main view (clears old, stores paths); 1 = layer.
 * @param isNested 0 = top-level (cursor + finalize); 1 = recursive call.
 * @return 0 on success, -1 if the file could not be opened or its chain of references already holds
 *         @ref SWE_MAX_VIEW_NESTING views.
 * @details Opens @p basePath+@p fileName, reads the header + underlay reference (recursing if present),
 *          parses the OBJLIST into instances, loads the three view-level scripts, then reads the
 *          overlay reference (recursing if present). For the top-level view (@p isSubView == 0) it
 *          first clears the previous view and, when not nested, finalizes the load.
 *          Guard: the underlay and overlay names are read with field widths, the stored paths are cut
 *          to their buffers, and a reference is not followed when its chain already holds
 *          @ref SWE_MAX_VIEW_NESTING views, the first one included. Format: docs/formats/slb.md.
 */
int swe_ParseSLBFile_506B4F(char *basePath, char *fileName,
                            int isSubView, int isNested);

/**
 * @brief Load an SLB as an overlay (sub-view: isSubView=1, isNested=0).
 * @param basePath Base path (directory).
 * @param fileName SLB filename.
 * @return 0 on success, -1 on error.
 * @details Thin wrapper over @ref swe_ParseSLBFile_506B4F.
 */
int swe_LoadViewOverlay_506607(char *basePath, char *fileName);

/**
 * @brief File name of the current view.
 * @return swe_CurrentFileName_6AED00.
 */
char *__cdecl swe_GetCurrentFileName_5081C5(void);

#ifdef __cplusplus
}
#endif
