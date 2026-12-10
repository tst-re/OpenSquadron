#pragma once

/**
 * @file srad.h
 * @brief SRAD -- the RADIO SCROBJECT type driver. A RADIO object in an SLB
 *        menu is an @ref srad_instance (736 bytes: the common
 *        @ref sobj_instance_base header + on/off labels, a multi-line script
 *        text block, colours, and the per-line layout cache). The driver
 *        registers a 19-slot @ref scrobject_vtable; per frame the framework
 *        calls Refresh (measure the labels + split the script into lines) /
 *        Interpolate (mark dirty on a state/flag change) / Render (background
 *        + bevelled frame + per-line on/off label and script text).
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_radio -- lifecycle vtable.
 *   - @c SCROBJECT=radio     -- the type-driver vtable.
 *
 * Namespace prefix: srad_ (module Init / Shutdown and the driver slots).
 *
 * Original source file: Fett\source\O_radio.c
 */

#include <stddef.h>          /* offsetof */

#include "swe/sobj.h"        /* sobj_instance_base, scrobject_vtable, sobj_instance */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "gui/gui.h"         /* gui types (unused: the editor forms are stubbed) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A RADIO screen object instance (736 bytes).
 *
 * The colour words are ARGB dwords (alpha in bits 24..31); every reader
 * and writer handles them as one dword (shift / mask, %lx load / save).
 *
 * Original: srad_instance.
 */
struct srad_instance {
    struct sobj_instance_base base;     /**< +0x000 Common 480-byte SCROBJECT header. */
    char   onLabel[21];                 /**< +0x1E0 Label drawn on the checked line (default "On"). */
    char   offLabel[23];                /**< +0x1F5 Label drawn on the other lines (default "Off"). */
    char  *scriptText;                  /**< +0x20C Heap-owned script text block (one radio line per text line). */
    int    field_210;                   /**< +0x210 First %ld of the "%ld %lx" load / save line; no other reader. */
    unsigned int textColor;             /**< +0x214 ARGB DrawText colour of the labels and script lines. */
    unsigned int textBackColor;         /**< +0x218 ARGB text background (DrawText blitMode argument); not saved. */
    int    thicknessCell;               /**< +0x21C Form "Thickness" edit cell; never rendered or saved. */
    int    spacingCell;                 /**< +0x220 Form "Spacing" edit cell (Create sets 1); never rendered or saved. */
    unsigned int borderColorCell;       /**< +0x224 Form "Border" R/G/B/A edit cells (Create sets 0xFFFFFFFF); never rendered or saved. */
    int    currentLine;                 /**< +0x228 Index of the checked script line (OnClick, SetProperty 0x100). */
    int    lineHeight;                  /**< +0x22C Measured line height. */
    int    labelWidth;                  /**< +0x230 Measured width of the wider label. */
    int    scriptLineCount;             /**< +0x234 Number of script lines (at most 20). */
    int    scriptLineOffsets[20];       /**< +0x238 Byte offset of each line in scriptText. */
    int    scriptLineLengths[20];       /**< +0x288 Byte length of each line. */
    int    dirtyFlag;                   /**< +0x2D8 Drawn-since-change flag (Interpolate sets it, the editors clear it). */
    int    cachedFlags;                 /**< +0x2DC (pressed ? 2 : 0) | selected of the last Interpolate. */
};
_Static_assert(offsetof(struct srad_instance, base) == 0x000, "srad_instance.base at +0x000");
_Static_assert(offsetof(struct srad_instance, onLabel) == 0x1E0, "srad_instance.onLabel at +0x1E0");
_Static_assert(offsetof(struct srad_instance, offLabel) == 0x1F5, "srad_instance.offLabel at +0x1F5");
_Static_assert(offsetof(struct srad_instance, scriptText) == 0x20C, "srad_instance.scriptText at +0x20C");
_Static_assert(offsetof(struct srad_instance, field_210) == 0x210, "srad_instance.field_210 at +0x210");
_Static_assert(offsetof(struct srad_instance, textColor) == 0x214, "srad_instance.textColor at +0x214");
_Static_assert(offsetof(struct srad_instance, textBackColor) == 0x218, "srad_instance.textBackColor at +0x218");
_Static_assert(offsetof(struct srad_instance, thicknessCell) == 0x21C, "srad_instance.thicknessCell at +0x21C");
_Static_assert(offsetof(struct srad_instance, spacingCell) == 0x220, "srad_instance.spacingCell at +0x220");
_Static_assert(offsetof(struct srad_instance, borderColorCell) == 0x224, "srad_instance.borderColorCell at +0x224");
_Static_assert(offsetof(struct srad_instance, currentLine) == 0x228, "srad_instance.currentLine at +0x228");
_Static_assert(offsetof(struct srad_instance, lineHeight) == 0x22C, "srad_instance.lineHeight at +0x22C");
_Static_assert(offsetof(struct srad_instance, labelWidth) == 0x230, "srad_instance.labelWidth at +0x230");
_Static_assert(offsetof(struct srad_instance, scriptLineCount) == 0x234, "srad_instance.scriptLineCount at +0x234");
_Static_assert(offsetof(struct srad_instance, scriptLineOffsets) == 0x238, "srad_instance.scriptLineOffsets at +0x238");
_Static_assert(offsetof(struct srad_instance, scriptLineLengths) == 0x288, "srad_instance.scriptLineLengths at +0x288");
_Static_assert(offsetof(struct srad_instance, dirtyFlag) == 0x2D8, "srad_instance.dirtyFlag at +0x2D8");
_Static_assert(offsetof(struct srad_instance, cachedFlags) == 0x2DC, "srad_instance.cachedFlags at +0x2DC");
_Static_assert(sizeof(struct srad_instance) == 736, "srad_instance must be 736 bytes");


/* ------------------------------------------------------------------ */
/*  Module globals (defined in srad.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable  srad_ModuleVtable_6141F0;
extern struct scrobject_vtable   srad_ObjectVtable_614200;
extern struct lec_share         *srad_Share_66C6B8;
extern void                     *srad_Config_66EDD0;

/* ------------------------------------------------------------------ */
/*  Module lifecycle + the SCROBJECT vtable functions.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init (lec_module_vtable slot 0) of swe_radio.
 * @param share LecShare service registry.
 * @param config Module parameter from the init table (stored, never read).
 * @return Always 0.
 * @details Stores @p share / @p config and registers LECMODULE=swe_radio -> srad_ModuleVtable_6141F0
 *          and SCROBJECT=radio -> srad_ObjectVtable_614200.
 */
int __cdecl srad_Init_4F9BB0(struct lec_share *share, void *config);
/**
 * @brief Module Shutdown -- unregisters the services.
 */
int __cdecl srad_Shutdown_4F9BF1(void);
/**
 * @brief Module Startup -- no-op.
 */
int __cdecl srad_Startup_4F9C17(void);
/**
 * @brief Module Cleanup -- no-op.
 */
void __cdecl srad_Cleanup_4F9C1E(void);

/**
 * @brief Object Query (scrobject_vtable +0x00): radio type strings.
 * @param cmd 0 "Radio", 1 short description, 2 long description, 3 type tag "RADO", 4 "Radio", 5 editor
 *       hotkey "r".
 * @return The string; srad_str_Empty_66EDE8 for any other cmd.
 */
char *__cdecl srad_Query_4F9C23(int cmd);
/**
 * @brief Object Create (scrobject_vtable +0x04): allocates a 736-byte radio.
 * @param outInstance Receives the new instance (NULL on failure).
 * @return 0 on success, -1 when the allocation failed.
 * @details Memory.Alloc(736, O_radio.c, 180), zero-filled; textColor = srad_DefaultTextColor_61424C
 *          (0xFFFFFFFF), textBackColor = srad_DefaultTextBackColor_614250 (0xFF000000), borderColorCell
 *          = 0xFFFFFFFF, spacingCell = 1 (the form "Spacing" cell), onLabel "On", offLabel "Off".
 *
 * Original: O_radio.c
 */
int __cdecl srad_Create_4F9C88(struct srad_instance **outInstance);
/**
 * @brief Object Destroy (scrobject_vtable +0x08): frees scriptText and the instance.
 * @param instance Address of the instance pointer.
 * @return Not meaningful (callers ignore it).
 * @details Logs "Free Null handle." (line 210) / "Free Null object." (line 211); frees scriptText (line
 *          213) and the instance (line 215), then clears *instance.
 *
 * Original: O_radio.c
 */
int __cdecl srad_Destroy_4F9D51(struct srad_instance **instance);
/**
 * @brief Object Load (scrobject_vtable +0x0C): reads the radio body of an SLB object.
 * @param fileHandle File handle (File.ReadLine / Tell / Seek).
 * @param instance Radio instance.
 * @return 0 on success, -1 when the text buffer cannot be allocated (one more line is read and "Can't
 *         allocate memory for radio text buffer" logged).
 *
 * Original: O_radio.c
 */
int __cdecl srad_Load_4F9E13(void *fileHandle, struct srad_instance *instance);
/**
 * @brief Object Save (scrobject_vtable +0x10): writes the radio body.
 * @param fileHandle File handle.
 * @param instance Radio instance.
 * @param indentLevel Number of leading spaces.
 * @return Always 0.
 * @details Indent = @p indentLevel spaces; lines "%s %ld %lx" (field_210, textColor), onLabel,
 *          offLabel, two empty lines, TSTART, the raw scriptText (File.Write, plus a newline when it
 *          does not end in one), TEND.
 */
int __cdecl srad_Save_4FA0DD(void *fileHandle, struct srad_instance *instance, int indentLevel);
/**
 * @brief Class Cleanup -- no-op.
 */
void __cdecl srad_ObjCleanup_4FA27B(void);
/**
 * @brief Class Finalize -- no-op.
 */
void __cdecl srad_Finalize_4FA280(void);
/**
 * @brief PostLoad -- no-op.
 */
void __cdecl srad_PostLoad_4FA285(void);
/**
 * @brief Object Refresh (scrobject_vtable +0x20): line layout and hit quad.
 * @param radio Radio instance.
 * @param force Pushed as 1 by every caller; not read.
 * @return Not meaningful (callers ignore it).
 * @details stateFlags: clears 0x8, sets 0x10 and 0x2. lineHeight = max height of the two labels;
 *          scriptText is split at CR/LF into at most 20 lines (scriptLineOffsets / scriptLineLengths;
 *          empty lines skipped), lineHeight grows to the tallest line. NULL or empty text gives
 *          scriptLineCount 1 and lineHeight 12. labelWidth = max label width; quadVerts = the label
 *          column (rect.x .. rect.x + labelWidth + 14, full rect height). dirtyFlag = 0.
 */
int __cdecl srad_Refresh_4FA28A(struct srad_instance *radio, int force);
/**
 * @brief Object Interpolate (scrobject_vtable +0x24): dirty-rect bookkeeping.
 * @param radio Radio instance.
 * @param progress 16.16 animation progress (not read).
 * @param forceRedraw Non-zero forces the dirty rect. The caller passes a fourth argument (time) that is
 *       not read.
 * @return Not meaningful (callers ignore it).
 * @details state = (stateFlags & 0x1000 ? 2 : 0) | (stateFlags & 0x4 ? 1 : 0). Adds base.rect to the
 *          dirty list and sets dirtyFlag when not drawn yet, when state differs from cachedFlags and
 *          (stateFlags & 0xE00) == 0x600, or when forceRedraw. cachedFlags = state.
 */
int __cdecl srad_Interpolate_4FA5DF(struct srad_instance *radio, int progress, int forceRedraw);
/**
 * @brief Object Render (scrobject_vtable +0x28): background, frame and the lines.
 * @param radio Radio instance.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle. Callers pass two more arguments (editColor, showMenuBar) that are not
 *       read.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: with clipRect NULL the original passes its uninitialised local clip rect to every draw call;
 *        the port computes the framed rect before the test, so that path draws with the framed rect.
 */
int __cdecl srad_Render_4FA683(struct srad_instance *radio,
                               struct insane_bitmap *bitmap, struct rect_xywh *clipRect);
/**
 * @brief Object Modify (scrobject_vtable +0x2C, CTL+M in the original editor): "Edit Text". Stub in the
 *        playable build; the details describe the original.
 * @param radio Radio instance.
 * @return Not meaningful (callers ignore it).
 * @details Gui.EditDialog(0, "^f02Edit Text", 100, &scriptText, scriptText or "") lets the user edit
 *          the script text (the dialog replaces the buffer), then Refresh(radio, 1).
 */
int __cdecl srad_Modify_4FA944(struct srad_instance *radio);
/**
 * @brief Object EditProperties (scrobject_vtable +0x30): "Radio Properties" form (stub).
 * @param radio Radio instance.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl srad_EditProperties_4FA9A8(struct srad_instance *radio);
/**
 * @brief ImportFile -- no-op.
 */
void __cdecl srad_ImportFile_4FAD1D(void);
/**
 * @brief Export -- no-op.
 */
void __cdecl srad_Export_4FAD22(void);
/**
 * @brief DragOverride -- returns 0 (no override).
 */
int __cdecl srad_DragOverride_4FAD27(void);
/**
 * @brief Object OnClick (scrobject_vtable +0x40): selects the clicked line.
 * @param radio Radio instance.
 * @param x Click x (not read).
 * @param y Click y, screen coordinates.
 * @param buttons Mouse button state; 0 does nothing.
 * @return Always 0.
 * @details When @p buttons != 0: y is clamped to [rect.y, rect.y + rect.height - 1], line =
 *          scriptLineCount * (y - rect.y) / rect.height (signed idiv); when it differs from
 *          currentLine, currentLine = line and dirtyFlag = 0.
 *
 * Quirk: rect.height is not checked before the division (4FADB0).
 */
int __cdecl srad_OnClick_4FAD2E(struct srad_instance *radio, int x, int y, int buttons);
/**
 * @brief Object SetProperty (scrobject_vtable +0x44): propId 0x100 = current line.
 * @param radio Radio instance.
 * @param propId Property id.
 * @param value New line index. The caller passes three more arguments that are not read.
 * @return Always 0.
 * @details propId 0x100 with value != currentLine: currentLine = value, dirtyFlag = 0. Any other propId
 *          is ignored.
 */
int __cdecl srad_SetProperty_4FADE4(struct srad_instance *radio, int propId, int value);
/**
 * @brief Object GetProperty (scrobject_vtable +0x48): propId 0x100 = current line.
 * @param radio Radio instance.
 * @param propId Property id.
 * @param outValue Receives currentLine. The caller passes three more OUT pointers that are not written.
 * @return Always 0.
 * @details propId 0x100 and @p outValue != NULL: *outValue = currentLine (dword store).
 */
int __cdecl srad_GetProperty_4FAE1B(struct srad_instance *radio, int propId, int *outValue);

#ifdef __cplusplus
}
#endif
