#pragma once

/**
 * @file sarr.h
 * @brief SARR -- the ARROW SCROBJECT type driver. An ARROW object in an SLB
 *        menu is an @ref sarr_instance (508 bytes: the common
 *        @ref sobj_instance_base header + the arrow's direction / head type /
 *        alpha ramp / animation state and a small per-frame render cache).
 *        The driver registers a 19-slot @ref scrobject_vtable; per frame the
 *        framework calls Interpolate (compute the animated shaft offset and
 *        mark the object dirty) / Render (rasterize the directional arrow --
 *        shaft + arrowhead tick marks -- onto the screen bitmap). The arrow
 *        has no real Refresh / Modify; its content path is
 *        Interpolate + Render only.
 *        Shipping SLBs contain no ARRW objects; in the original only the
 *        editor creates them. EditProperties is a stub in the playable build.
 *
 * Registers two LecShare services:
 *   - @c LECMODULE=swe_arrow -- lifecycle vtable.
 *   - @c SCROBJECT=arrow     -- the type-driver vtable.
 *
 * Namespace prefix: sarr_ (module Init / Shutdown and the driver slots).
 *
 * Original source file: Fett\source\O_arrow.c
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
 * @brief An ARROW screen object instance (508 bytes).
 *
 * Original: sarr_instance.
 */
struct sarr_instance {
    struct sobj_instance_base base;     /**< +0x000 Common 480-byte SCROBJECT header. */
    int    headType;                    /**< +0x1E0 0 = none, 1 = standard arrowhead. */
    int    directionIndex;              /**< +0x1E4 Index into sarr_DirectionLUT_614D60 (0..11, not range-checked). */
    int    alphaStart;                  /**< +0x1E8 Start Opacity form cell; loaded / saved only (Create 255). */
    int    alphaEnd;                    /**< +0x1EC Final Opacity form cell; loaded / saved only (Create 255). */
    int    animFlags;                   /**< +0x1F0 Animation mode in bits 0-1 (0=none,1=fwd,2=bwd). */
    int    dirtyFlag;                   /**< +0x1F4 hasBeenDrawn / dirty flag. */
    int    cachedOffset;                /**< +0x1F8 Last computed animated shaft offset. */
};
_Static_assert(offsetof(struct sarr_instance, base) == 0x000, "sarr_instance.base at +0x000");
_Static_assert(offsetof(struct sarr_instance, headType) == 0x1E0, "sarr_instance.headType at +0x1E0");
_Static_assert(offsetof(struct sarr_instance, directionIndex) == 0x1E4, "sarr_instance.directionIndex at +0x1E4");
_Static_assert(offsetof(struct sarr_instance, alphaStart) == 0x1E8, "sarr_instance.alphaStart at +0x1E8");
_Static_assert(offsetof(struct sarr_instance, alphaEnd) == 0x1EC, "sarr_instance.alphaEnd at +0x1EC");
_Static_assert(offsetof(struct sarr_instance, animFlags) == 0x1F0, "sarr_instance.animFlags at +0x1F0");
_Static_assert(offsetof(struct sarr_instance, dirtyFlag) == 0x1F4, "sarr_instance.dirtyFlag at +0x1F4");
_Static_assert(offsetof(struct sarr_instance, cachedOffset) == 0x1F8, "sarr_instance.cachedOffset at +0x1F8");
_Static_assert(sizeof(struct sarr_instance) == 508, "sarr_instance must be 508 bytes");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in sarr.c)                                 */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable  sarr_ModuleVtable_614D00;
extern struct scrobject_vtable   sarr_ObjectVtable_614D10;
extern struct lec_share         *sarr_Share_66EDF0;
extern void                     *sarr_Config_670184;

/** @brief Direction/head-orientation lookup table indexed by directionIndex
 *  (0..11). Each entry packs the shaft-direction bits (0x100/0x200 vertical,
 *  0x400/0x800 horizontal) with the per-corner arrowhead-tick bits
 *  (0x01..0x80). Consumed by sarr_Interpolate + sarr_Render. */
extern short sarr_DirectionLUT_614D60[12];

/* ------------------------------------------------------------------ */
/*  Module lifecycle + the SCROBJECT vtable functions.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the SWE arrow module.
 * @param share LecShare service registry.
 * @param config Module parameter from the init table (stored, never read).
 * @return Always 0.
 * @details Registers LECMODULE=swe_arrow + SCROBJECT=arrow (the 19-slot type-driver vtable) with the
 *          LecShare service registry.
 */
int __cdecl sarr_Init_4FAE40(struct lec_share *share, void *config);
/**
 * @brief Module Shutdown -- unregisters the services.
 */
int __cdecl sarr_Shutdown_4FAE81(void);
/**
 * @brief Startup -- no-op.
 */
int __cdecl sarr_Startup_4FAEA7(void);
/**
 * @brief Cleanup -- no-op.
 */
void __cdecl sarr_Cleanup_4FAEAE(void);

/**
 * @brief Query arrow object metadata.
 * @param cmd 0=name("Arrow"), 1=shortDesc, 2=longDesc, 3=prefix("ARRW"), 4=typeName("Arrow"),
 *       5=charId("a").
 * @return String pointer, or an empty string for an unknown cmd.
 */
char *__cdecl sarr_Query_4FAEB3(int cmd);
/**
 * @brief Allocate + initialise an arrow instance (508 bytes).
 * @param outInstance Receives the allocated instance.
 * @return 0 on success, -1 on allocation failure.
 * @details Memory.Alloc(508, O_arrow.c, 175), zero-filled; foreColor = 0xFFFFFFFF, stateFlags |=
 *          SOBJ_STATE_INACTIVE (0x1), alphaEnd = alphaStart = 255, headType = 1 (Standard);
 *          directionIndex 0 = Up.
 *
 * Original: O_arrow.c
 */
int __cdecl sarr_Create_4FAF18(struct sarr_instance **outInstance);
/**
 * @brief Free an arrow object instance.
 * @param instance Address of the instance pointer (zeroed on return).
 * @return Not meaningful (callers ignore it).
 * @details Logs "Free Null handle." (line 202) / "Free Null object." (line 203); frees the instance
 *          (line 205) and clears *instance.
 *
 * Original: O_arrow.c
 */
int __cdecl sarr_Destroy_4FAFBF(struct sarr_instance **instance);
/**
 * @brief Load an arrow object from an SLB file.
 * @param fileHandle File handle for ReadLine.
 * @param instance Arrow instance.
 * @return Always 0.
 * @details Lines: the AROW header (skipped, width 79); "%ld %d %d" -> animFlags, headType,
 *          directionIndex (199); "%d %d" -> alphaStart, alphaEnd (79); one skipped line (79). All reads
 *          go through sarr_LineBuffer_66EDF8.
 */
int __cdecl sarr_Load_4FB03A(void *fileHandle, struct sarr_instance *instance);
/**
 * @brief Save an arrow object to an SLB file.
 * @param fileHandle File handle.
 * @param instance Arrow instance.
 * @param indentLevel Number of leading spaces.
 * @return Always 0.
 * @details Writes the "AROW" header line, "animFlags headType directionIndex", "alphaStart alphaEnd",
 *          and a "0" placeholder line -- each indented by @p indentLevel single-space units.
 *
 * Quirk: the header written is AROW while the type tag is ARRW (Load skips the header line, so the
 *        round trip still works).
 */
int __cdecl sarr_Save_4FB0FD(void *fileHandle, struct sarr_instance *instance, int indentLevel);
/**
 * @brief No-op.
 */
void __cdecl sarr_ObjCleanup_4FB1D4(void);
/**
 * @brief No-op.
 */
void __cdecl sarr_Finalize_4FB1D9(void);
/**
 * @brief No-op.
 */
void __cdecl sarr_PostLoad_4FB1DE(void);
/**
 * @brief No-op -- arrow has no real Refresh.
 */
void __cdecl sarr_Refresh_4FB1E3(void);
/**
 * @brief Interpolate -- compute the animated shaft offset and mark dirty.
 * @param arrow Arrow instance.
 * @param progress 16.16 animation progress (0..0x10000).
 * @param forceRedraw Non-zero forces the dirty rect. The caller passes a fourth argument (time) that is
 *       not read.
 * @return Not meaningful (callers ignore it).
 * @details dir = sarr_DirectionLUT_614D60[directionIndex]; length = (dir & 0x500 ? rect.height - 4 : 0)
 *          + (dir & 0xA00 ? rect.width - 4 : 0); when animFlags & 3 (Forward / Backward) length =
 *          (progress * length) >> 16 (signed). Adds base.rect to the dirty list when forceRedraw, not
 *          drawn yet or the length changed; then dirtyFlag = 1, cachedOffset = length.
 *
 * Quirk: directionIndex is not range-checked against the 12-entry LUT (4FB1FD).
 */
int __cdecl sarr_Interpolate_4FB1E8(struct sarr_instance *arrow, int progress, int forceRedraw);
/**
 * @brief Object Render (scrobject_vtable +0x28): draws the arrow with 1-pixel lines.
 * @param arrow Arrow instance.
 * @param bitmap Destination bitmap. Callers pass three more arguments (clipRect, editColor,
 *       showMenuBar) that are not read.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: the clipRect argument is ignored (every line call pushes clip 0). Quirk: directionIndex is not
 *        range-checked against the 12-entry LUT (4FB2C9).
 */
int __cdecl sarr_Render_4FB2B4(struct sarr_instance *arrow,
                               struct insane_bitmap *bitmap);
/**
 * @brief No-op.
 */
void __cdecl sarr_Modify_4FBCD6(void);
/**
 * @brief Object EditProperties (scrobject_vtable +0x30): "Arrow Properties" form.
 * @param arrow Arrow instance.
 * @return Not meaningful (callers ignore it).
 *
 * Quirk: the R, G and B bytes of backColor are extracted into locals that are never used
 *        (4FBD2C..4FBD5B).
 */
int __cdecl sarr_EditProperties_4FBCDB(struct sarr_instance *arrow);
/**
 * @brief No-op.
 */
void __cdecl sarr_ImportFile_4FBFA2(void);
/**
 * @brief No-op.
 */
void __cdecl sarr_Export_4FBFA7(void);
/**
 * @brief Returns 0.
 */
int __cdecl sarr_DragOverride_4FBFAC(void);
/**
 * @brief Returns 0.
 */
int __cdecl sarr_OnClick_4FBFB3(void);
/**
 * @brief Returns 0.
 */
int __cdecl sarr_SetProperty_4FBFBA(void);
/**
 * @brief Returns 0.
 */
int __cdecl sarr_GetProperty_4FBFC1(void);

#ifdef __cplusplus
}
#endif
