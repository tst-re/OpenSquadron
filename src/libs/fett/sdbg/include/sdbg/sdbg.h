#pragma once

/**
 * @file sdbg.h
 * @brief SDBG -- the SWE DEBUG module (the @c LECMODULE=swe_debug service).
 *
 * Despite the @c s* prefix, SDBG is NOT a SCROBJECT type driver: it has no
 * 19-slot @c scrobject_vtable and no per-object instance struct. It is a
 * debug-window manager. The module owns a debug panel @ref gui_window and a
 * registry of "DEBUG"-type sub-services (each an @ref insane_debug_vtable:
 * GetInfo(0) is the menu label, SetFlags(-1 / 0) activates / deactivates it),
 * lets the user choose which one is active via a ChoiceDialog, and renders
 * the engine's VirtHerc terminal output into the panel.
 *
 * Registers a single LecShare service:
 *   - @c LECMODULE=swe_debug -- the 4-slot lifecycle @ref lec_module_vtable.
 *
 * There is NO @c SCROBJECT= registration (SDBG is not a fill type).
 *
 * Namespace prefix: sdbg_
 *
 * Original source file: Fett\source\Debug.c
 */

#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "gui/gui.h"         /* struct gui_window */
#include "insane/services.h" /* struct insane_debug_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Module globals (defined in sdbg.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable     sdbg_ModuleVtable_60EC48;

extern int                          sdbg_ActivePanel_669A30;
extern struct lec_share            *sdbg_Share_669A34;
extern char                        *sdbg_ServiceNames_669A38[20];
extern struct insane_debug_vtable  *sdbg_ServiceVtables_669A88[20];
extern struct gui_window           *sdbg_PanelWindow_669AD8;
extern int                          sdbg_Visible_669ADC;
extern void                        *sdbg_Config_669AE0;
extern int                          sdbg_WindowX_669AE8;
extern int                          sdbg_WindowY_669AEC;
extern int                          sdbg_WindowW_669AF0;
extern int                          sdbg_WindowH_669AF4;
extern int                          sdbg_ServiceCount_669AF8;

/* ------------------------------------------------------------------ */
/*  Module lifecycle + window procedure.                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the SWE debug module.
 * @param share LecShare service registry.
 * @param param Module parameter (stored in sdbg_Config_669AE0, not read elsewhere).
 * @return Always 0.
 * @details Caches the LecShare registry + module param, then registers the LECMODULE=swe_debug
 *          lifecycle vtable. There is no SCROBJECT registration.
 */
int __cdecl sdbg_Init_4F26B0(struct lec_share *share, void *param);
/**
 * @brief LecShare Shutdown -- unregisters LECMODULE=swe_debug.
 */
int sdbg_Shutdown_4F26DD(void);
/**
 * @brief Startup -- enumerate all DEBUG services + set the default rect.
 *
 * Original: Debug.c
 */
int sdbg_Startup_4F26F2(void);
/**
 * @brief Cleanup -- destroy the window + deactivate/release services.
 */
void sdbg_Cleanup_4F2872(void);
/**
 * @brief Create/destroy the debug panel to match the visible flag.
 */
int sdbg_ToggleWindow_4F28E8(void);
/**
 * @brief The debug panel's window procedure.
 * @param window The debug panel window.
 * @param msg Message id.
 * @param submsg Sub-message id.
 * @return Always 0.
 * @details msg 5 / submsg 0 -- open a ChoiceDialog to pick the active debug module. msg 5 / submsg 30
 *          -- close the debug window (clears the visible flag). msg 10 -- render the VirtHerc terminal
 *          output into the panel.
 */
int __cdecl sdbg_DebugPanelWndProc_4F2A55(struct gui_window *window, int msg, int submsg);

#ifdef __cplusplus
}
#endif
