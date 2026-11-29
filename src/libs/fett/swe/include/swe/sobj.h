#pragma once

/**
 * @file sobj.h
 * @brief SWE script-object (SCROBJECT) instance model: the sentinel-linked
 *        scene-object list a loaded SLB layout becomes at runtime, the
 *        per-frame evaluate / render / input passes and the editor object
 *        commands.
 *
 * Field layouts are binary-faithful (@c sobj_instance_base == 480 B,
 * @c sobj_instance == 632 B, @c scrobject_vtable == 76 B).
 *
 * Namespace prefix: sobj_ / scrobject_
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include <stddef.h>              /* offsetof */

#include "insane/bitmap.h"       /* struct rect_xywh, struct insane_bitmap */
#include "list/list.h"           /* struct list_head, struct list_node */
#include "lecshare/types.h"      /* struct lec_share, lec_module_vtable */

#ifdef __cplusplus
extern "C" {
#endif

struct sobj_instance;
struct gui_form_def;
struct gui_form_control;

/**
 * @brief Point pair used by @c sobj_instance_base.quadVerts.
 *
 * Original: sobj_point.
 */
struct sobj_point {
    int x;
    int y;
};
_Static_assert(sizeof(struct sobj_point) == 8, "sobj_point must be 8 bytes");

/**
 * @brief Bits of @c sobj_instance_base.stateFlags.
 *
 * Original: sobj_state_flag.
 */
enum sobj_state_flag {
    SOBJ_STATE_INACTIVE            = 0x1,     /**< not hit at runtime (editor still hits it) */
    SOBJ_STATE_HITPOLY             = 0x2,     /**< hit test uses quadVerts instead of rect */
    SOBJ_STATE_SELECTED            = 0x4,
    SOBJ_STATE_LINK                = 0x8,     /**< click queues gotoBasePath/gotoFileName */
    SOBJ_STATE_CODE                = 0x10,    /**< click runs the attached script */
    SOBJ_STATE_FIRE_ON_PRESS       = 0x20,    /**< activate on the press edge instead of the release edge */
    SOBJ_STATE_NOHANDLES           = 0x40,    /**< editor overlay draws no handle boxes */
    SOBJ_STATE_RUNTIME             = 0x80,    /**< generated at runtime; not written to the SLB */
    SOBJ_STATE_HIDDEN              = 0x100,
    SOBJ_STATE_FRAME_STYLE0        = 0x200,   /**< three-bit driver frame style (bits 9..11) */
    SOBJ_STATE_FRAME_STYLE1        = 0x400,
    SOBJ_STATE_FRAME_STYLE2        = 0x800,
    SOBJ_STATE_PRESSED             = 0x1000,
    SOBJ_STATE_HELD                = 0x2000,  /**< locked against drags and nudges */
    SOBJ_STATE_ROLLOVER_START_STOP = 0x4000,
    SOBJ_STATE_AUTOHIDE            = 0x8000,
    SOBJ_STATE_OVERLAY             = 0x10000  /**< belongs to a sub-view; not written to the SLB */
};

/**
 * @brief Editor drag handle ids (see @ref sobj_GetDragHandle_4F00A7).
 *
 * Original: sobj_drag_handle.
 */
enum sobj_drag_handle {
    SOBJ_HANDLE_NONE      = 0,
    SOBJ_HANDLE_RECT_TL   = 1,
    SOBJ_HANDLE_RECT_TR   = 2,
    SOBJ_HANDLE_RECT_BR   = 3,
    SOBJ_HANDLE_RECT_BL   = 4,
    SOBJ_HANDLE_QUAD_V0   = 5,
    SOBJ_HANDLE_QUAD_V1   = 6,
    SOBJ_HANDLE_QUAD_V2   = 7,
    SOBJ_HANDLE_QUAD_V3   = 8,
    SOBJ_HANDLE_MOVE_RECT = 9,
    SOBJ_HANDLE_MOVE_QUAD = 10
};

/**
 * @brief 19-slot script-object driver vtable (TEXT/GRPH/ANIM/...). Slot order
 *        is binary-significant.
 *
 * Every instance parameter is the generic @c sobj_instance; each driver
 * casts it to its own instance type. The binary also hands the Render slot
 * an EBX value that no driver reads, so the port has no parameter for it.
 * Refresh is called with @c force = 1 by Object.c.
 *
 * Original: scrobject_vtable.
 */
struct scrobject_vtable {
    char *(__cdecl *Query)         (int cmd);                                               /**< +0x00 */
    int   (__cdecl *Create)        (void **outInstance);                                    /**< +0x04 */
    int   (__cdecl *Destroy)       (void **instance);                                       /**< +0x08 */
    int   (__cdecl *Load)          (void *fileHandle, struct sobj_instance *instance);      /**< +0x0C */
    int   (__cdecl *Save)          (void *fileHandle, struct sobj_instance *instance,
                                    int indent);                                            /**< +0x10 */
    void  (__cdecl *Cleanup)       (void);                                                  /**< +0x14 */
    void  (__cdecl *Finalize)      (void);                                                  /**< +0x18 */
    void  (__cdecl *PostLoad)      (struct sobj_instance *instance);                        /**< +0x1C */
    int   (__cdecl *Refresh)       (struct sobj_instance *instance, int force);             /**< +0x20 */
    int   (__cdecl *Interpolate)   (struct sobj_instance *instance, int progress, int refresh,
                                    int currentTime);                                       /**< +0x24 */
    int   (__cdecl *Render)        (struct sobj_instance *instance,
                                    struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                    int editColor, int showMenuBar);                        /**< +0x28 */
    int   (__cdecl *Modify)        (struct sobj_instance *instance);                        /**< +0x2C */
    int   (__cdecl *EditProperties)(struct sobj_instance *instance);                        /**< +0x30 */
    int   (__cdecl *ImportFile)    (struct sobj_instance *instance);                        /**< +0x34 */
    void  (__cdecl *Export)        (struct sobj_instance *instance);                        /**< +0x38 */
    int   (__cdecl *DragOverride)  (struct sobj_instance *instance, int handleId, int *mouseX,
                                    int *mouseY, int screenW, int screenH, int init);       /**< +0x3C */
    int   (__cdecl *OnClick)       (struct sobj_instance *instance, int x, int y, int button); /**< +0x40 */
    int   (__cdecl *SetProperty)   (struct sobj_instance *instance, int propId, char *param1,
                                    char *param2, int param3, int param4);                  /**< +0x44 */
    int   (__cdecl *GetProperty)   (struct sobj_instance *instance, int propId, void *out1,
                                    void *out2, void *out3, void *out4);                    /**< +0x48 */
};
_Static_assert(sizeof(struct scrobject_vtable) == 76, "scrobject_vtable must be 76 bytes");
_Static_assert(offsetof(struct scrobject_vtable, PostLoad) == 0x1C, "scrobject_vtable.PostLoad at +0x1C");
_Static_assert(offsetof(struct scrobject_vtable, Interpolate) == 0x24, "scrobject_vtable.Interpolate at +0x24");
_Static_assert(offsetof(struct scrobject_vtable, Refresh) == 0x20, "scrobject_vtable.Refresh at +0x20");
_Static_assert(offsetof(struct scrobject_vtable, Render) == 0x28, "scrobject_vtable.Render at +0x28");
_Static_assert(offsetof(struct scrobject_vtable, Modify) == 0x2C, "scrobject_vtable.Modify at +0x2C");
_Static_assert(offsetof(struct scrobject_vtable, SetProperty) == 0x44, "scrobject_vtable.SetProperty at +0x44");
_Static_assert(offsetof(struct scrobject_vtable, DragOverride) == 0x3C, "scrobject_vtable.DragOverride at +0x3C");
_Static_assert(offsetof(struct scrobject_vtable, GetProperty) == 0x48, "scrobject_vtable.GetProperty at +0x48");

/**
 * @brief 480-byte common header shared by all SCROBJECT instances.
 *
 * @c node is the list link (prev at +0x00, next at +0x04); walks follow
 * @c node.next from @c list.first toward the @c list.last sentinel.
 *
 * borderColor / foreColor / backColor are hal_color_rgba in the binary
 * (r, g, b, a bytes). They are declared as the identical 32-bit word
 * (little-endian: byte 0 = bits 0..7, alpha = bits 24..31) because
 * every reader and writer handles them as one dword (shift / mask, %lx
 * load / save, whole-colour arguments to the bitmap and text calls).
 *
 * Original: sobj_instance_base.
 */
struct sobj_instance_base {
    struct list_node         node;             /**< +0x000 */
    int                      typeIndex;        /**< +0x008 index into sobj_ObjectEntries_6596F0 */
    char                     name[40];         /**< +0x00C */
    struct rect_xywh         rect;             /**< +0x034 */
    struct sobj_point        quadVerts[4];     /**< +0x044 hit quad TL, TR, BR, BL */
    int                      borderThickness;  /**< +0x064 */
    int                      borderSpacing;    /**< +0x068 */
    unsigned int             borderColor;      /**< +0x06C hal_color_rgba as a dword */
    unsigned int             foreColor;        /**< +0x070 hal_color_rgba as a dword */
    unsigned int             backColor;        /**< +0x074 hal_color_rgba as a dword */
    int                      startTime;        /**< +0x078 */
    int                      duration;         /**< +0x07C */
    int                      easeIn;           /**< +0x080 */
    int                      easeOut;          /**< +0x084 */
    int                      rolloverSound;    /**< +0x088 */
    int                      activateSound;    /**< +0x08C */
    int                      unrolloverSound;  /**< +0x090 */
    int                      cursorFrame;      /**< +0x094 */
    unsigned int             stateFlags;       /**< +0x098 SOBJ_STATE_* bits */
    int                      scriptHandle;     /**< +0x09C compiled CODE block */
    const char              *symTable;         /**< +0x0A0 */
    char                     gotoBasePath[200];/**< +0x0A4 */
    char                     gotoFileName[64]; /**< +0x16C */
    struct scrobject_vtable *vtable;           /**< +0x1AC */
    char                     slaveName[44];    /**< +0x1B0 */
    int                      renderCache;      /**< +0x1DC 0 = re-evaluate on the next pass */
};
_Static_assert(offsetof(struct sobj_instance_base, node) == 0x00, "sobj_instance_base.node at +0x00");
_Static_assert(offsetof(struct sobj_instance_base, rect) == 0x34, "sobj_instance_base.rect at +0x34");
_Static_assert(offsetof(struct sobj_instance_base, borderThickness) == 0x64, "sobj_instance_base.borderThickness at +0x64");
_Static_assert(offsetof(struct sobj_instance_base, borderColor) == 0x6C, "sobj_instance_base.borderColor at +0x6C");
_Static_assert(offsetof(struct sobj_instance_base, foreColor) == 0x70, "sobj_instance_base.foreColor at +0x70");
_Static_assert(offsetof(struct sobj_instance_base, backColor) == 0x74, "sobj_instance_base.backColor at +0x74");
_Static_assert(offsetof(struct sobj_instance_base, rolloverSound) == 0x88, "sobj_instance_base.rolloverSound at +0x88");
_Static_assert(offsetof(struct sobj_instance_base, stateFlags) == 0x98, "sobj_instance_base.stateFlags at +0x98");
_Static_assert(offsetof(struct sobj_instance_base, gotoBasePath) == 0xA4, "sobj_instance_base.gotoBasePath at +0xA4");
_Static_assert(offsetof(struct sobj_instance_base, gotoFileName) == 0x16C, "sobj_instance_base.gotoFileName at +0x16C");
_Static_assert(offsetof(struct sobj_instance_base, vtable) == 0x1AC, "sobj_instance_base.vtable at +0x1AC");
_Static_assert(offsetof(struct sobj_instance_base, slaveName) == 0x1B0, "sobj_instance_base.slaveName at +0x1B0");
_Static_assert(offsetof(struct sobj_instance_base, renderCache) == 0x1DC, "sobj_instance_base.renderCache at +0x1DC");
_Static_assert(sizeof(struct sobj_instance_base) == 480, "sobj_instance_base must be 480 bytes");

/**
 * @brief 632-byte script-object instance: 480-byte header + 152-byte
 *        per-type trailer interpreted by the type driver.
 *
 * Original: sobj_instance.
 */
struct sobj_instance {
    struct sobj_instance_base base;
    char                      typeData[152];
};
_Static_assert(sizeof(struct sobj_instance) == 632, "sobj_instance must be 632 bytes");

/**
 * @brief Cached registry record for one SCROBJECT type driver.
 *
 * Original: sobj_entry.
 */
struct sobj_entry {
    struct scrobject_vtable *vtable;
    char                    *name;   /**< Query(0) */
    char                    *type;   /**< Query(3) type tag (TEXT, GRPH, ...) */
};
_Static_assert(sizeof(struct sobj_entry) == 12, "sobj_entry must be 12 bytes");

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

extern struct list_head      sobj_list_7085F0;              /**< sentinel list head */
extern struct sobj_entry     sobj_ObjectEntries_6596F0[20];
extern int                   sobj_ObjectCount_659988;       /**< registered type count */
extern int                   sobj_InstanceCount_659984;
extern int                   sobj_ObjectChars_6597E8[20];   /**< chooser hotkey chars (Query(5)) */
extern char                 *sobj_ObjectNames_659930[20];   /**< chooser names (Query(0)) */
extern struct sobj_instance *sobj_CurrentInstance_65998C;   /**< instance whose script runs */
extern struct sobj_instance *sobj_HiliteInstance_659990;    /**< hilited instance */
extern int                   sobj_BatchMode_659994;
extern int                   sobj_VerboseLogging_659998;
extern int                   sobj_InputStateValid_65999C;   /**< 0 = EvaluateAll runs the input pass */
extern char                  sobj_LastSearchName_659680[100];

extern int                   sobj_LastClickX_60E300;        /**< mouse X of the last full input pass */
extern int                   sobj_LastClickY_60E304;        /**< mouse Y of the last full input pass */
extern int                   sobj_LastClickTime_6599A0;     /**< time of the last full input pass */

extern struct rect_xywh      sobj_SnapRect_659670;          /**< rect at drag start */
extern struct sobj_point     sobj_SnapQuadVerts_659910[4];  /**< quad at drag start */
extern int                   sobj_SnapMouseX_6596E8;        /**< mouse X at drag start */
extern int                   sobj_SnapMouseY_6597E0;        /**< mouse Y at drag start */

extern int                   sobj_ListSelectedFilter_659908;/**< select-by-name list filter */
extern char                  sobj_ListItemText_659840[168]; /**< select-by-name row text */

extern struct gui_form_control sobj_SoundsFormControls_60E068[4]; /**< "Object Sounds" controls */
extern struct gui_form_def     sobj_SoundsFormDef_60E1D8;         /**< "Object Sounds" form */

extern struct lec_module_vtable sobj_ModuleVtable_60E298;
extern struct lec_share        *sobj_Share_6596E4;
extern void                    *sobj_Config_659838;

/* ------------------------------------------------------------------ */
/*  Module lifecycle                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Register the swe_object module under "LECMODULE=swe_object".
 * @param share Service registry.
 * @param params Module configuration pointer (stored only).
 * @return 0.
 */
int __cdecl sobj_Init_4EC790(struct lec_share *share, void *params);

/**
 * @brief Unregister "LECMODULE=swe_object".
 * @return UnregisterService result.
 */
int __cdecl sobj_Shutdown_4EC7BD(void);

/**
 * @brief Module Startup: cache the SCROBJECT type drivers.
 * @return 0 ok, -1 / -2 on service lookup failure.
 */
int __cdecl sobj_Startup_4EC7D2(void);

/**
 * @brief Module Cleanup: destroy every instance and release the drivers.
 */
void __cdecl sobj_Cleanup_4EC7DC(void);

/* ------------------------------------------------------------------ */
/*  Instance model                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Reset the list and cache every SCROBJECT driver.
 *
 * Original: Object.c
 */
int __cdecl sobj_InitObjects_4EC7E6(void);
/**
 * @brief Destroy all instances, then release every driver.
 */
void __cdecl sobj_DestroyAllAndRelease_4EC973(void);
/**
 * @brief Destroy every instance in the list.
 *
 * Original: Object.c
 */
void __cdecl sobj_DestroyAllInstances_4EC9B8(void);
/**
 * @brief Set the hilited instance and show its name on the explanation line.
 * @param instance Instance to hilite, or NULL to clear.
 * @details Unless batch mode is active, passes the instance name (or NULL) to insane_Game slot 10
 *          (UpdateExplanationLine_4DD0D2).
 */
void __cdecl sobj_SetHilite_4ECA7C(struct sobj_instance *instance);
/**
 * @brief Create an instance of a registered SCROBJECT type.
 * @param name Instance name.
 * @param typeIndex Index into sobj_ObjectEntries_6596F0.
 * @return New instance, or NULL (bad type or Create returned non-zero).
 * @details The driver's Create slot allocates the 632-byte record. The new instance is linked after the
 *          head sentinel (newest = list.first), the name is copied with an unbounded strcpy into
 *          base.name[40], rect = (0,0,100,100), quad = (0,0)(100,0)(100,100)(0,100), border/fore colour
 *          0xFFFFFFFF, back colour 0. All other base fields keep what the driver's Create left.
 *
 * Original: Object.c
 */
struct sobj_instance *__cdecl sobj_CreateInstance_4ECAC2(char *name, int typeIndex);
/**
 * @brief Destroy one instance.
 * @param instance Instance to destroy.
 * @return Driver Destroy result; for NULL the result of the log call.
 * @details Clears sobj_CurrentInstance_65998C / sobj_HiliteInstance_659990 when they point at it,
 *          releases its CODE block, unlinks the node and calls the driver's Destroy slot with the
 *          address of the local instance pointer.
 *
 * Original: Object.c
 */
int __cdecl sobj_DestroyInstance_4ECC05(struct sobj_instance *instance);
/**
 * @brief obj_ObjectActivate: activate an instance (type hook, link or script).
 * @param instance Instance clicked.
 * @param mouseX Mouse x.
 * @param mouseY Mouse y.
 * @param mouseBtn Current buttons.
 * @param prevMouseBtn Previous buttons.
 * @param reserved Pushed by every caller, not read.
 * @return 0 nothing done / handled by the type, -1 link queued, -2 script run.
 * @details The driver's OnClick receives mouseBtn + prevMouseBtn as its button argument; a non-zero
 *          result means the type handled the click. Otherwise a LINK instance queues
 *          gotoBasePath/gotoFileName, and a CODE instance with a script becomes
 *          sobj_CurrentInstance_65998C and runs it.
 */
int __cdecl sobj_HandleClick_4ECCA3(struct sobj_instance *instance, int mouseX, int mouseY,
                                    int mouseBtn, int prevMouseBtn, int reserved);
/**
 * @brief obj_ObjectSetVal: set a base or driver property.
 * @param instance Target instance (the verbose flag value in the sentinel call).
 * @param propId Property id.
 * @param arg1 First argument.
 * @param arg2 Second argument.
 * @param arg3 Third argument.
 * @param arg4 Fourth argument.
 * @return Driver SetProperty result; 0 for the sentinel or a NULL instance.
 *
 * Original: Object.c
 */
int __cdecl sobj_SetProperty_4ECD46(struct sobj_instance *instance, int propId, int arg1, int arg2,
                                    int arg3, int arg4);
/**
 * @brief obj_ObjectGetVal: read a base or driver property.
 * @param instance Target instance.
 * @param propId Property id.
 * @param out1 First output (or index / char buffer, see above).
 * @param out2 Second output.
 * @param out3 Third output.
 * @param out4 Fourth output.
 * @return 0 for base ids or a NULL instance, else the driver result.
 *
 * Original: Object.c
 */
int __cdecl sobj_GetProperty_4ED0A1(struct sobj_instance *instance, int propId, int *out1, int *out2,
                                    int *out3, int *out4);
/**
 * @brief Parse an OBJLIST section of an SLB layout into object instances.
 * @param file Open insane_File handle positioned at the OBJLIST line.
 * @param symTable Script symbol table for the CODE blocks.
 * @param isOverlay Non-zero for a sub-view.
 * @return Last instance created, NULL on an unknown type. The original returns an uninitialised local
 *         when the object count is <= 0; the port returns NULL there.
 *
 * Original: Object.c
 */
struct sobj_instance *__cdecl sobj_ParseObjList_4ED304(void *file, const char *symTable, int isOverlay);
/**
 * @brief Count the instances in the list.
 */
int __cdecl sobj_CountInstances_4EDB86(void);
/**
 * @brief obj_ObjectFind: find an instance by name.
 * @param name Instance name.
 * @return Matching instance, or NULL.
 * @details On a hit the literal "FOUND OBJECT!!!" (not the name) is copied into
 *          sobj_LastSearchName_659680; on a miss the miss is logged when sobj_VerboseLogging_659998 is
 *          set and the searched name is copied there.
 *
 * Original: Object.c
 */
struct sobj_instance *__cdecl sobj_FindByName_4EF02A(char *name);
/**
 * @brief obj_ObjectGetCurrent.
 */
struct sobj_instance *__cdecl sobj_GetCurrent_4EF0B3(void);
/**
 * @brief obj_ObjectGetHilite.
 */
struct sobj_instance *__cdecl sobj_GetHilite_4EF0BD(void);
/**
 * @brief Post-load passes over drivers and instances.
 */
void __cdecl sobj_FinalizeLoad_4EEC5D(void);

/* ------------------------------------------------------------------ */
/*  Per-frame passes                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-frame mouse / keyboard handler for screen objects.
 * @param bitmap Screen bitmap (transform bounds, redraw target).
 * @param renderPass Forwarded to sobj_EvaluateAll_4EED39 and the video Blit.
 * @param mouseX Cursor X.
 * @param mouseY Cursor Y.
 * @param mouseBtn Current button state (overwritten by the drag loop).
 * @param prevMouseBtn Button state of the previous frame.
 * @param currentTime game_State.elapsedTimeMs.
 * @param showMenuBar Non-zero = editor mode, 0 = runtime.
 * @param deselectEnabled &game_State.deselectEnabled: runtime deselect of instances before the hit one;
 *       set to 1 on a hit.
 */
void __cdecl sobj_EditorInput_4EDE73(struct insane_bitmap *bitmap, int *renderPass,
                                     int mouseX, int mouseY, int mouseBtn, int prevMouseBtn,
                                     int currentTime, int showMenuBar, int *deselectEnabled);

/**
 * @brief Per-frame evaluate of the script-object list: interpolate, clip the dirty rects, then render
 *        every visible instance.
 * @param bitmap Target bitmap (screen).
 * @param renderPass Forwarded to sobj_RenderInstance_4F05F6 (not read there).
 * @param currentTime Time handed to sobj_Interpolate_4F03C8.
 * @param showMenuBar Editor mode: adds dirty rects, clears them, draws overlays.
 */
void __cdecl sobj_EvaluateAll_4EED39(struct insane_bitmap *bitmap, int *renderPass,
                                     int currentTime, int showMenuBar);

/**
 * @brief Draw one instance into every non-empty dirty rect, plus the editor overlay (name label,
 *        handles, outline) in editor mode.
 * @param bitmap Target bitmap.
 * @param renderPass Not read.
 * @param instance Instance to draw.
 * @param editColor Packed colour of the overlay, also passed to Render.
 * @param showMenuBar Editor mode: draw the overlay.
 */
void __cdecl sobj_RenderInstance_4F05F6(struct insane_bitmap *bitmap, int *renderPass,
                                        struct sobj_instance *instance, int editColor,
                                        int showMenuBar);

/**
 * @brief Compute the eased 16.16 animation progress and hand it to the driver's Interpolate slot.
 * @param instance Instance to evaluate.
 * @param currentTime Current time (unit of startTime / duration).
 * @param refresh Forwarded to the driver; gates the dirty-rect add.
 * @param addDirtyRect Non-zero: add base.rect to the dirty list when refresh.
 */
void __cdecl sobj_Interpolate_4F03C8(struct sobj_instance *instance, int currentTime, int refresh,
                                     int addDirtyRect);

/* game_RunEditorInputPass_4EC2B4 (called by sobj_EvaluateAll_4EED39) is a
 * game.lib function: game/roguepc.h. */

/* ------------------------------------------------------------------ */
/*  Editor helpers                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Clear SELECTED and PRESSED on every instance except two.
 * @param keep1 Instance left untouched (may be NULL).
 * @param keep2 Second instance left untouched (may be NULL).
 * @param currentTime Time handed to sobj_Interpolate_4F03C8.
 * @param refresh Refresh / dirty-rect flag.
 * @details Walks first -> last. Each instance other than @p keep1 / @p keep2 with SELECTED or PRESSED
 *          set loses both bits, clears the hilite when it is the hilited instance, and is
 *          re-interpolated with @p refresh as both the refresh and the dirty-rect argument.
 *
 * Original: Object.c
 */
void __cdecl sobj_DeselectOthers_4EF997(struct sobj_instance *keep1, struct sobj_instance *keep2,
                                        int currentTime, int refresh);
/**
 * @brief Editor drag: snapshot (init != 0) or apply a mouse delta to the rect / hit quad for one drag
 *        handle.
 * @param instance Dragged instance.
 * @param handleId Handle id (enum sobj_drag_handle).
 * @param mouseX Mouse x (absolute).
 * @param mouseY Mouse y (absolute).
 * @param screenW Right clamp for handles 2/3.
 * @param screenH Bottom clamp for handles 3/4.
 * @param init Non-zero: take the snapshot instead of applying.
 */
void __cdecl sobj_ApplyTransformDelta_4EFA38(struct sobj_instance *instance, int handleId, int mouseX,
                                             int mouseY, int screenW, int screenH, int init);
/**
 * @brief Return the drag handle under the mouse.
 * @param instance Instance under test.
 * @param mouseX Mouse x.
 * @param mouseY Mouse y.
 * @return SOBJ_HANDLE_RECT_TL..SOBJ_HANDLE_MOVE_QUAD.
 * @details Pass 0 tests the rect corners (x,y), (x+w,y), (x+w,y+h), (x,y+h); pass 1 (HITPOLY only)
 *          tests quadVerts[0..3]. A corner hits when |dx| < 7 and |dy| < 7; the first hit returns
 *          corner + 4*pass + 1. Without a corner hit: MOVE_QUAD when HITPOLY and the point is inside
 *          the quad, else MOVE_RECT. The corners use x+w / y+h while the drawn boxes use x+w-1 / y+h-1.
 */
enum sobj_drag_handle __cdecl sobj_GetDragHandle_4F00A7(struct sobj_instance *instance, int mouseX,
                                                        int mouseY);
/**
 * @brief Hit test: is (x, y) inside the instance rect or its hit quad.
 * @param instance Instance under test.
 * @param x Point x.
 * @param y Point y.
 * @param ignoreNoHit Non-zero: test INACTIVE instances too (editor mode).
 * @param useQuad Non-zero: test the hit quad instead of the rect.
 * @param expand Non-zero: grow the bounds by 1 pixel.
 * @return Non-zero when inside.
 * @details Returns 0 at once for an INACTIVE instance unless @p ignoreNoHit. @p expand is normalised to
 *          0/1 and widens every bound by that many pixels (inclusive compares). Rect: rect.x - e <= x
 *          <= rect.x + w + e, same for y. Quad: y between the edges v0->v1 and v3->v2, x between the
 *          edges v0->v3 and v1->v2, each evaluated with signed 32-bit multiply / divide (truncation).
 *          There is no guard: a vertical top/bottom edge or a horizontal left/right edge divides by
 *          zero.
 *
 * Original: Object.c
 */
int __cdecl sobj_PointInObject_4F0251(struct sobj_instance *instance, int x, int y, int ignoreNoHit,
                                      int useQuad, int expand);

/* ------------------------------------------------------------------ */
/*  Shared draw core (sobj_draw.c)                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Fills an object's rectangle with its background colour.
 * @param objInstance Object whose appearance fields are read.
 * @param bitmap Target bitmap.
 * @param clipRect Clip rectangle (may be NULL).
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param alpha Effective alpha 0..255.
 * @details Starts from backColor. Frame-style bits (stateFlags & 0xE00): 0x800 with SELECTED raises the
 *          alpha byte by 48 and blends with it (nothing else is drawn); 0x600 darkens RGB to 3/4 when
 *          PRESSED, else lightens it towards white by 3/4 when SELECTED. Then alpha <= 3 draws nothing,
 *          alpha >= 254 a solid fill, otherwise an alpha-blended fill.
 */
void __cdecl sobj_DrawBackground_4F09A7(struct sobj_instance_base *objInstance,
                                        struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                        int x, int y, int width, int height, int alpha);

/**
 * @brief Draws the bevelled border around an object.
 * @param objInstance Object whose appearance fields are read.
 * @param bitmap Target bitmap.
 * @param clipRect Clip rectangle (may be NULL).
 * @param x Left edge of the content rectangle.
 * @param y Top edge of the content rectangle.
 * @param width Content width.
 * @param height Content height.
 * @param alpha Effective alpha 0..255.
 * @details borderColor is split into a light and a dark tone. Frame-style bits (stateFlags & 0xE00):
 *          0x200 raised, 0x400 sunken, 0x600 raised or sunken by PRESSED, otherwise flat. Draws
 *          borderSpacing .. borderSpacing + borderThickness - 1 concentric lines: HLine / VLine when
 *          alpha >= 254, one-pixel alpha fills otherwise.
 */
void __cdecl sobj_DrawFrame_4F0C44(struct sobj_instance_base *objInstance,
                                   struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                   int x, int y, int width, int height, int alpha);

/* ------------------------------------------------------------------ */
/*  Editor Object-menu commands (sobj_commands.c)                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Sets the editor action (none / link / code) of selected objects.
 * @param action 0 = no action, 1 = link to view, 2 = object code.
 * @param instance Single instance to update, or NULL for every instance.
 * @details Walks sobj_list_7085F0 from @p instance (or from the list head when it is NULL; with an
 *          instance only that one entry is visited). Only entries with SOBJ_STATE_SELECTED change: CODE
 *          and LINK are cleared, then action 1 sets LINK and opens the "Link to View" file dialog on
 *          gotoBasePath / gotoFileName, action 2 sets CODE and opens the script editor on scriptHandle
 *          with the object's symbol table. Other values leave both flags clear.
 */
/**
 * @brief ShowAutoHideObjects script builtin: hide or re-show auto-hide objects.
 * @param show Non-zero re-shows auto-hide objects, zero hides them.
 * @details show == 0: AUTOHIDE objects get HIDDEN + INACTIVE and are re-interpolated (currentTime 0,
 *          refresh, dirty rect); visible objects whose rect top-left lies strictly inside (12..516,
 *          65..439) are marked AUTOHIDE and hidden the same way. show != 0: AUTOHIDE objects get HIDDEN
 *          cleared and renderCache = 0; the INACTIVE bit set while hiding stays set.
 */
void __cdecl sobj_ShowAutoHideObjects_4F1214(int show);

#ifdef __cplusplus
}
#endif
