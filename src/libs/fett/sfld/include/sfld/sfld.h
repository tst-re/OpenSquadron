#pragma once

/**
 * @file sfld.h
 * @brief SFLD -- the FIELD (text-input) SCROBJECT type driver. A FIELD object
 *        in an SLB menu is an @ref sfld_instance (500 bytes: the common
 *        @ref sobj_instance_base header + a live edit @ref gui_window pointer,
 *        a max-character-count, and a couple of saved ints). The driver
 *        registers a 19-slot @ref scrobject_vtable; the content path creates
 *        (or refreshes) a GUI TextInput widget the size of the object's rect,
 *        and the property accessor pulls the widget's text back out.
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_string -- lifecycle vtable.
 *   - @c SCROBJECT=string     -- the type-driver vtable.
 *
 * Note the binary's internal type name is "string" (the registration keys)
 * while the user-facing metadata name is "Field". Namespace prefix: sfld_.
 *
 * Original source file: Fett\source\O_field.c
 */

#include "swe/sobj.h"        /* sobj_instance_base, scrobject_vtable, sobj_instance */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "gui/gui.h"         /* struct gui_window (the live edit control) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A FIELD (text-input) screen object instance (500 bytes).
 *
 * Original: sfld_instance.
 */
struct sfld_instance {
    struct sobj_instance_base base;     /**< +0x000 Common 480-byte SCROBJECT header. */
    struct gui_window *guiWindow;       /**< +0x1E0 Live text-input window (NULL until rendered). */
    int    maxCharCount;                /**< +0x1E4 Max character count (default 20, property form 1..50). */
    int    field_1E8;                   /**< +0x1E8 Loaded and saved only; no code reads it. */
    int    flags;                       /**< +0x1EC Loaded and saved (hex) only; no code reads it. */
    int    dirtyFlag;                   /**< +0x1F0 Rect queued as dirty by Interpolate (0 = queue again). */
};
_Static_assert(offsetof(struct sfld_instance, base) == 0x000, "sfld_instance.base at +0x000");
_Static_assert(offsetof(struct sfld_instance, guiWindow) == 0x1E0, "sfld_instance.guiWindow at +0x1E0");
_Static_assert(offsetof(struct sfld_instance, maxCharCount) == 0x1E4, "sfld_instance.maxCharCount at +0x1E4");
_Static_assert(offsetof(struct sfld_instance, field_1E8) == 0x1E8, "sfld_instance.field_1E8 at +0x1E8");
_Static_assert(offsetof(struct sfld_instance, flags) == 0x1EC, "sfld_instance.flags at +0x1EC");
_Static_assert(offsetof(struct sfld_instance, dirtyFlag) == 0x1F0, "sfld_instance.dirtyFlag at +0x1F0");
_Static_assert(sizeof(struct sfld_instance) == 500, "sfld_instance must be 500 bytes");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in sfld.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable  sfld_ModuleVtable_615190;
extern struct scrobject_vtable   sfld_ObjectVtable_6151A0;
extern struct lec_share         *sfld_Share_670198;
extern void                     *sfld_Config_670268;

/* ------------------------------------------------------------------ */
/*  Module lifecycle + the SCROBJECT vtable functions.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the SWE string (field) module.
 * @param share LecShare service registry.
 * @param param Module parameter (stored in sfld_Config_670268, not read elsewhere).
 * @return Always 0.
 * @details Registers LECMODULE=swe_string + SCROBJECT=string (the 19-slot type-driver vtable) with the
 *          LecShare service registry.
 */
int __cdecl sfld_Init_4FBFD0(struct lec_share *share, void *param);
/**
 * @brief LecShare Shutdown -- unregisters the services.
 */
int sfld_Shutdown_4FC011(void);
/**
 * @brief Startup -- no-op.
 */
int sfld_Startup_4FC037(void);
/**
 * @brief Cleanup -- no-op.
 */
void sfld_Cleanup_4FC03E(void);

/**
 * @brief Query field object metadata.
 * @param cmd 0=name("Field"), 1=shortDesc, 2=longDesc, 3=prefix("FELD"), 4=typeName("Field"),
 *       5=charId("f").
 * @return String pointer, or an empty string for an unknown cmd.
 */
char *__cdecl sfld_Query_4FC043(int cmd);
/**
 * @brief Allocate + initialise a field instance (500 bytes).
 * @param outInstance Receives the allocated instance.
 * @return 0 on success, -1 on allocation failure.
 * @details Zeroes the instance and sets the default max character count of 20.
 *
 * Original: O_field.c
 */
int __cdecl sfld_Create_4FC0A8(struct sfld_instance **outInstance);
/**
 * @brief Free a field instance.
 * @param instance Pointer to the instance pointer (zeroed on return).
 * @return The log result on the error paths, else the address @p instance; the slot callers ignore it.
 * @details Logs "Free Null handle." (line 191) / "Free Null object." (line 192) for a NULL handle /
 *          object; otherwise destroys the text-input window when there is one, frees the instance (line
 *          196) and clears @p *instance.
 *
 * Quirk: @p *instance is read before @p instance is checked for NULL (the original dereferences a NULL
 *        @p instance the same way).
 * Original: O_field.c
 */
int __cdecl sfld_Destroy_4FC116(struct sfld_instance **instance);
/**
 * @brief Load a field object from an SLB file.
 * @param file File handle for ReadLine.
 * @param field Field instance being loaded.
 * @return Always 0.
 * @details Line 1 (tag line, width 199) is skipped; line 2 "%lx %d %d" -> flags, maxCharCount,
 *          field_1E8; two more lines (width 79) are skipped. flags and field_1E8 are only loaded and
 *          saved.
 */
int __cdecl sfld_Load_4FC1B2(void *file, struct sfld_instance *field);
/**
 * @brief Save a field object to an SLB file.
 * @param file File handle.
 * @param field Field instance being saved.
 * @param indent Number of single-space indent units.
 * @return Always 0.
 * @details Writes a "FELD" header line, the flags(hex) + maxCharCount + field_1E8 line, and two empty
 *          lines, each starting with @p indent single-space units.
 */
int __cdecl sfld_Save_4FC252(void *file, struct sfld_instance *field, int indent);
/**
 * @brief No-op.
 */
void sfld_ObjCleanup_4FC313(void);
/**
 * @brief No-op.
 */
void sfld_Finalize_4FC318(void);
/**
 * @brief scrobject PostLoad (slot 0x1C, per-instance pass 3) -- no work.
 * @param field Loaded field instance (copied to a local, otherwise not used).
 */
void __cdecl sfld_PostLoad_4FC31D(struct sfld_instance *field);
/**
 * @brief Refresh -- destroy the edit window and clear the dirty flag.
 * @param field Field instance.
 * @return Not meaningful (callers ignore it).
 * @details The next Render creates the window again. The slot callers push a second (force) argument
 *          that is not read.
 */
int __cdecl sfld_Refresh_4FC32B(struct sfld_instance *field);
/**
 * @brief Interpolate -- queue the field rect as dirty once.
 * @param field Field instance.
 * @return Not meaningful (callers ignore it).
 * @details When dirtyFlag is 0: dirtyrect_AddRectMerge_50309C(&base.rect) and dirtyFlag = 1. The slot
 *          callers push progress, refresh and time arguments that are not read.
 */
int __cdecl sfld_Interpolate_4FC367(struct sfld_instance *field);
/**
 * @brief scrobject Render (slot 0x28) -- keeps a GUI text-input widget over the field rect.
 * @param field Field instance.
 * @param bitmap Target bitmap (not read).
 * @param clipRect Optional clip rect; NULL = whole field.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: with @p clipRect NULL and an existing window the original passes its uninitialised local rect
 *        to InvalidateRect; the port zero-initialises it (sobj_RenderInstance_4F05F6 always passes a
 *        dirty rect).
 */
int __cdecl sfld_Render_4FC39D(struct sfld_instance *field,
                               struct insane_bitmap *bitmap, struct rect_xywh *clipRect);
/**
 * @brief GUI callback of the text-input widget -- msg 5 clears dirtyFlag so the field is queued again.
 * @param window The edit window (unused).
 * @param msg Message id (5 == CLICK).
 * @param submsg Sub-message (unused).
 * @param field The owning field instance.
 * @return Always 0.
 */
int __cdecl sfld_TextInputCallback_4FC4A2(struct gui_window *window, int msg, int submsg, struct sfld_instance *field);
/**
 * @brief scrobject Modify (slot 0x2C, CTL+M in the original editor) -- re-runs sfld_Refresh_4FC32B.
 * @param field Field instance.
 * @return The Refresh result (unused by the caller).
 */
int __cdecl sfld_Modify_4FC4C5(struct sfld_instance *field);
/**
 * @brief Edit the field's max-character-count via the SettingsDialog (stub in the playable build).
 * @param field Field instance.
 * @return The Refresh result on OK, else the dialog's (non-zero) return.
 * @details Opens a single-value SettingsDialog ("Field Properties" / "Max character count", range
 *          1..50) seeded with the current count; on OK, commits the new count and re-runs Refresh.
 */
int __cdecl sfld_EditProperties_4FC4D8(struct sfld_instance *field);
/**
 * @brief No-op.
 */
void sfld_ImportFile_4FC534(void);
/**
 * @brief No-op.
 */
void sfld_Export_4FC539(void);
/**
 * @brief Returns 0.
 */
int sfld_DragOverride_4FC53E(void);
/**
 * @brief OnClick -- returns 0.
 */
int sfld_OnClick_4FC545(void);
/**
 * @brief scrobject SetProperty (slot 0x44) -- stub.
 * @param field Field instance (not used).
 * @param propId Property id (not used).
 * @return Always 0.
 *
 * Quirk: the original copies @p field and @p propId into locals and returns 0; the other four slot
 *        arguments are not read.
 */
int __cdecl sfld_SetProperty_4FC54C(struct sfld_instance *field, int propId);
/**
 * @brief Get a field property.
 * @param field The field instance.
 * @param propId Property id (1 = text).
 * @param outBuffer Receives the text.
 * @return Always 0.
 * @details propId 1 copies the widget text into @p outBuffer: when @p outBuffer, guiWindow and its
 *          callback (+0x50) are all set, calls callback(window, 12, 24, 0, outBuffer, 0, 0, 0) and
 *          drops its result. The slot callers push three more out arguments that are not read.
 */
int __cdecl sfld_GetProperty_4FC564(struct sfld_instance *field, int propId, char *outBuffer);

#ifdef __cplusplus
}
#endif
