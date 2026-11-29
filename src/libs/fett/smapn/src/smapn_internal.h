#pragma once

/**
 * @file smapn_internal.h
 * @brief Internal cross-file declarations for the swe_mapnode type drivers.
 *
 * The two SCROBJECT driver vtables (mapnode_node / mapnode_map) live in
 * smapn_module.c, their slot bodies and FormDialog control tables in
 * smapn_node.c (Map Node driver) and smapn_map.c (Nav Map driver). This header
 * declares the instance layouts, the module-private track lists, counters and
 * editor globals, and every slot body.
 *
 * Namespace prefix: smapn_
 * Original source file: D:\Scoundrel\Code\Fett\source\O_map.c
 */

#include <stddef.h>              /* offsetof */
#include <string.h>              /* memcpy */

#include "swe/sobj.h"            /* struct sobj_instance_base, scrobject_vtable */
#include "gui/gui.h"             /* struct gui_form_control, gui_form_def */
#include "hal/types.h"           /* struct hal_color_rgba */
#include "list/list.h"           /* struct list_head, struct list_node */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Heap instance types.                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief mapnode_node heap instance (1104 bytes, O_map.c line 250).
 *
 * The colours are hal_color_rgba (r, g, b, a bytes) in the binary. They are
 * declared as the identical little-endian 32-bit word (r = bits 0..7,
 * a = bits 24..31) because Load / Save (%lx), Create (defaults) and every draw
 * call handle them as one dword; only the property form splits them into bytes.
 *
 * Original: smapn_node_instance.
 */
struct smapn_node_instance {
    struct sobj_instance_base base;            /**< +0x000 */
    struct list_node track;                    /**< +0x1E0 link in smapn_TrackList1_66C530 */
    char   nodeName[50];                       /**< +0x1E8 */
    char   aliasName[50];                      /**< +0x21A label of the Nav Map edge arrow when set */
    int    nodeFlags;                          /**< +0x24C bit0 right / bit1 centre label; 0x100 current, 0x200 in view, 0x400 linked to current (MapRefresh) */
    unsigned int textColor;                    /**< +0x250 hal_color_rgba as a dword */
    unsigned int circleColor;                  /**< +0x254 hal_color_rgba as a dword */
    unsigned int lineColor;                    /**< +0x258 hal_color_rgba as a dword */
    int    nodeRadius;                         /**< +0x25C */
    int    labelOffsetX;                       /**< +0x260 */
    int    labelOffsetY;                       /**< +0x264 */
    char   reserved268[16];                    /**< +0x268 not accessed (the three skipped Load lines) */
    int    childCount;                         /**< +0x278 */
    char   childNames[8][50];                  /**< +0x27C */
    int    childCenterX[8];                    /**< +0x40C centre of the linked node, -1 when unresolved */
    int    childCenterY[8];                    /**< +0x42C */
    int    drawn;                              /**< +0x44C Interpolate added the dirty rects; Refresh clears */
};
_Static_assert(offsetof(struct smapn_node_instance, base) == 0x000, "smapn_node_instance.base at +0x000");
_Static_assert(offsetof(struct smapn_node_instance, track) == 0x1E0, "smapn_node_instance.track at +0x1E0");
_Static_assert(offsetof(struct smapn_node_instance, nodeName) == 0x1E8, "smapn_node_instance.nodeName at +0x1E8");
_Static_assert(offsetof(struct smapn_node_instance, aliasName) == 0x21A, "smapn_node_instance.aliasName at +0x21A");
_Static_assert(offsetof(struct smapn_node_instance, nodeFlags) == 0x24C, "smapn_node_instance.nodeFlags at +0x24C");
_Static_assert(offsetof(struct smapn_node_instance, textColor) == 0x250, "smapn_node_instance.textColor at +0x250");
_Static_assert(offsetof(struct smapn_node_instance, circleColor) == 0x254, "smapn_node_instance.circleColor at +0x254");
_Static_assert(offsetof(struct smapn_node_instance, lineColor) == 0x258, "smapn_node_instance.lineColor at +0x258");
_Static_assert(offsetof(struct smapn_node_instance, nodeRadius) == 0x25C, "smapn_node_instance.nodeRadius at +0x25C");
_Static_assert(offsetof(struct smapn_node_instance, labelOffsetX) == 0x260, "smapn_node_instance.labelOffsetX at +0x260");
_Static_assert(offsetof(struct smapn_node_instance, labelOffsetY) == 0x264, "smapn_node_instance.labelOffsetY at +0x264");
_Static_assert(offsetof(struct smapn_node_instance, reserved268) == 0x268, "smapn_node_instance.reserved268 at +0x268");
_Static_assert(offsetof(struct smapn_node_instance, childCount) == 0x278, "smapn_node_instance.childCount at +0x278");
_Static_assert(offsetof(struct smapn_node_instance, childNames) == 0x27C, "smapn_node_instance.childNames at +0x27C");
_Static_assert(offsetof(struct smapn_node_instance, childCenterX) == 0x40C, "smapn_node_instance.childCenterX at +0x40C");
_Static_assert(offsetof(struct smapn_node_instance, childCenterY) == 0x42C, "smapn_node_instance.childCenterY at +0x42C");
_Static_assert(offsetof(struct smapn_node_instance, drawn) == 0x44C, "smapn_node_instance.drawn at +0x44C");
_Static_assert(sizeof(struct smapn_node_instance) == 1104, "smapn_node_instance must be 1104 bytes");

/**
 * @brief mapnode_map (Nav Map) heap instance (888 bytes, O_map.c line 1024).
 *
 * Colours: hal_color_rgba in the binary, declared as dwords for the same reason
 * as in @ref smapn_node_instance.
 *
 * Original: smapn_map_instance.
 */
struct smapn_map_instance {
    struct sobj_instance_base base;            /**< +0x000 */
    struct list_node track;                    /**< +0x1E0 link in smapn_TrackList2_66C550 */
    char   mapPath[200];                       /**< +0x1E8 view file directory */
    char   mapType[64];                        /**< +0x2B0 view file name */
    char   currentNodeName[52];                /**< +0x2F0 */
    unsigned int textColor;                    /**< +0x324 label colour */
    unsigned int hiTextColor;                  /**< +0x328 label colour of the current node */
    unsigned int nodeColor;                    /**< +0x32C circle colour */
    unsigned int hiNodeColor;                  /**< +0x330 circle colour of the current node */
    unsigned int linkColor;                    /**< +0x334 link line colour */
    int    reserved338;                        /**< +0x338 not accessed */
    int    horizSlide;                         /**< +0x33C */
    int    vertSlide;                          /**< +0x340 */
    int    alphaStart;                         /**< +0x344 start opacity */
    int    alphaEnd;                           /**< +0x348 final opacity */
    int    reserved34C;                        /**< +0x34C %ld before the colours on the 2nd Load/Save line */
    int    viewCenterX;                        /**< +0x350 view centre (world X) */
    int    viewCenterY;                        /**< +0x354 view centre (world Y) */
    int    reserved358;                        /**< +0x358 3rd int of the 1st Load/Save line */
    int    isCurrentLink;                      /**< +0x35C Interpolate cache: linkId is the current link */
    int    linkId;                             /**< +0x360 slnk owner id */
    int    drawn;                              /**< +0x364 Interpolate added the dirty rects */
    int    offsetX;                            /**< +0x368 current slide offset X */
    int    offsetY;                            /**< +0x36C current slide offset Y */
    int    alpha;                              /**< +0x370 current opacity 0..255 */
    int    prevFlags;                          /**< +0x374 Interpolate cache: bit0 SELECTED, bit1 PRESSED */
};
_Static_assert(offsetof(struct smapn_map_instance, base) == 0x000, "smapn_map_instance.base at +0x000");
_Static_assert(offsetof(struct smapn_map_instance, track) == 0x1E0, "smapn_map_instance.track at +0x1E0");
_Static_assert(offsetof(struct smapn_map_instance, mapPath) == 0x1E8, "smapn_map_instance.mapPath at +0x1E8");
_Static_assert(offsetof(struct smapn_map_instance, mapType) == 0x2B0, "smapn_map_instance.mapType at +0x2B0");
_Static_assert(offsetof(struct smapn_map_instance, currentNodeName) == 0x2F0, "smapn_map_instance.currentNodeName at +0x2F0");
_Static_assert(offsetof(struct smapn_map_instance, textColor) == 0x324, "smapn_map_instance.textColor at +0x324");
_Static_assert(offsetof(struct smapn_map_instance, hiTextColor) == 0x328, "smapn_map_instance.hiTextColor at +0x328");
_Static_assert(offsetof(struct smapn_map_instance, nodeColor) == 0x32C, "smapn_map_instance.nodeColor at +0x32C");
_Static_assert(offsetof(struct smapn_map_instance, hiNodeColor) == 0x330, "smapn_map_instance.hiNodeColor at +0x330");
_Static_assert(offsetof(struct smapn_map_instance, linkColor) == 0x334, "smapn_map_instance.linkColor at +0x334");
_Static_assert(offsetof(struct smapn_map_instance, reserved338) == 0x338, "smapn_map_instance.reserved338 at +0x338");
_Static_assert(offsetof(struct smapn_map_instance, horizSlide) == 0x33C, "smapn_map_instance.horizSlide at +0x33C");
_Static_assert(offsetof(struct smapn_map_instance, vertSlide) == 0x340, "smapn_map_instance.vertSlide at +0x340");
_Static_assert(offsetof(struct smapn_map_instance, alphaStart) == 0x344, "smapn_map_instance.alphaStart at +0x344");
_Static_assert(offsetof(struct smapn_map_instance, alphaEnd) == 0x348, "smapn_map_instance.alphaEnd at +0x348");
_Static_assert(offsetof(struct smapn_map_instance, reserved34C) == 0x34C, "smapn_map_instance.reserved34C at +0x34C");
_Static_assert(offsetof(struct smapn_map_instance, viewCenterX) == 0x350, "smapn_map_instance.viewCenterX at +0x350");
_Static_assert(offsetof(struct smapn_map_instance, viewCenterY) == 0x354, "smapn_map_instance.viewCenterY at +0x354");
_Static_assert(offsetof(struct smapn_map_instance, reserved358) == 0x358, "smapn_map_instance.reserved358 at +0x358");
_Static_assert(offsetof(struct smapn_map_instance, isCurrentLink) == 0x35C, "smapn_map_instance.isCurrentLink at +0x35C");
_Static_assert(offsetof(struct smapn_map_instance, linkId) == 0x360, "smapn_map_instance.linkId at +0x360");
_Static_assert(offsetof(struct smapn_map_instance, drawn) == 0x364, "smapn_map_instance.drawn at +0x364");
_Static_assert(offsetof(struct smapn_map_instance, offsetX) == 0x368, "smapn_map_instance.offsetX at +0x368");
_Static_assert(offsetof(struct smapn_map_instance, offsetY) == 0x36C, "smapn_map_instance.offsetY at +0x36C");
_Static_assert(offsetof(struct smapn_map_instance, alpha) == 0x370, "smapn_map_instance.alpha at +0x370");
_Static_assert(offsetof(struct smapn_map_instance, prevFlags) == 0x374, "smapn_map_instance.prevFlags at +0x374");
_Static_assert(sizeof(struct smapn_map_instance) == 888, "smapn_map_instance must be 888 bytes");

/**
 * @brief Node that owns a smapn_TrackList1_66C530 entry (entry - 0x1E0).
 * @param entry Track list entry (&node->track).
 * @return The node instance.
 */
static inline struct smapn_node_instance *smapn_NodeFromTrack(struct list_node *entry)
{
    return (struct smapn_node_instance *)((char *)entry - offsetof(struct smapn_node_instance, track));
}

/**
 * @brief The dword colour as the hal_color_rgba the binary passes by value.
 * @param argb Colour dword (r = bits 0..7, a = bits 24..31).
 * @return The same four bytes as hal_color_rgba.
 */
static inline struct hal_color_rgba smapn_ColorRgba(unsigned int argb)
{
    struct hal_color_rgba color;
    memcpy(&color, &argb, sizeof(color));
    return color;
}

/* ------------------------------------------------------------------ */
/*  Module-private lists, counters and editor globals.                 */
/* ------------------------------------------------------------------ */

extern struct list_head smapn_TrackList1_66C530;  /* Map Node instances */
extern struct list_head smapn_TrackList2_66C550;  /* Nav Map instances  */
extern int smapn_NodeInstanceCount_66C564;
extern int smapn_MapInstanceCount_66C330;

/* Defaults for NodeCreate, written back by NodeEditProperties. */
extern int smapn_TextAlignMode_66C6A0;
extern int smapn_DefaultLabelOffsetX_66C6A4;
extern int smapn_DefaultLabelOffsetY_66C6A8;
extern unsigned int smapn_DefaultTextColor_61307C;
extern unsigned int smapn_DefaultCircleColor_613080;
extern unsigned int smapn_DefaultLineColor_613084;

extern int smapn_LoadingGuard_66C6AC;
extern int smapn_PrevKeyState_66AFA0;
extern char smapn_LineBuffer_66C338[504];

/* ------------------------------------------------------------------ */
/*  Map Node driver slot bodies (smapn_node.c).                        */
/* ------------------------------------------------------------------ */

int  __cdecl smapn_NodeCreate_4F5CDC(struct smapn_node_instance **outInstance);
int  __cdecl smapn_NodeDestroy_4F5E11(struct smapn_node_instance **instance);
int  __cdecl smapn_NodeLoad_4F5EAB(void *file, struct smapn_node_instance *node);
int  __cdecl smapn_NodeSave_4F6080(void *file, struct smapn_node_instance *node, int indent);
void __cdecl smapn_NodeObjCleanup_4F6239(void);
void __cdecl smapn_NodeFinalize_4F623E(void);
struct smapn_node_instance *__cdecl smapn_NodePostLoad_4F6243(struct smapn_node_instance *node);
int  __cdecl smapn_NodeRefresh_4F6251(struct smapn_node_instance *node, int force);
int  __cdecl smapn_NodeInterpolate_4F665C(struct smapn_node_instance *node, int progress, int forceRedraw);
int  __cdecl smapn_NodeRender_4F6B3B(struct smapn_node_instance *node,
                                     struct insane_bitmap *bitmap, struct rect_xywh *clipRect);
int  __cdecl smapn_NodeModify_4F6D29(struct smapn_node_instance *node);
int  __cdecl smapn_NodeEditProperties_4F6E9C(struct smapn_node_instance *node);
char *__cdecl smapn_ChooseNodeDialog_4F7538(char *title);
void __cdecl smapn_NodeImportFile_4F7638(void);
void __cdecl smapn_NodeExport_4F763D(void);
int  __cdecl smapn_NodeDragOverride_4F7642(struct smapn_node_instance *node, int handle);
int  __cdecl smapn_NodeOnClick_4F7650(void);
int  __cdecl smapn_NodeSetProperty_4F7657(void);
int  __cdecl smapn_NodeGetProperty_4F765E(void);

/* ------------------------------------------------------------------ */
/*  Nav Map driver slot bodies (smapn_map.c).                          */
/* ------------------------------------------------------------------ */

int  __cdecl smapn_MapCreate_4F76CA(struct smapn_map_instance **outInstance);
int  __cdecl smapn_MapDestroy_4F7875(struct smapn_map_instance **instance);
int  __cdecl smapn_MapLoad_4F797E(void *file, struct smapn_map_instance *map);
int  __cdecl smapn_MapSave_4F7B6F(void *file, struct smapn_map_instance *map, int indent);
void __cdecl smapn_MapObjCleanup_4F7CE4(void);
void __cdecl smapn_MapFinalize_4F7CE9(void);
struct smapn_map_instance *__cdecl smapn_MapPostLoad_4F7CEE(struct smapn_map_instance *map);
int  __cdecl smapn_MapRefresh_4F7CFC(struct smapn_map_instance *map, int force);
int  __cdecl smapn_MapInterpolate_4F803D(struct smapn_map_instance *map, int progress, int forceRedraw);
int  __cdecl smapn_MapRender_4F82B7(struct smapn_map_instance *map,
                                    struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                    int editColor, int showMenuBar);
int  __cdecl smapn_MapModify_4F940E(struct smapn_map_instance *map);
int  __cdecl smapn_MapEditProperties_4F9458(struct smapn_map_instance *map);
int  __cdecl smapn_MapBrowseFile_4F9A87(struct smapn_map_instance *map);
void __cdecl smapn_MapExport_4F9AFE(void);
int  __cdecl smapn_MapDragOverride_4F9B03(void);
int  __cdecl smapn_MapOnClick_4F9B0A(void);
int  __cdecl smapn_MapSetProperty_4F9B11(void);
int  __cdecl smapn_MapGetProperty_4F9B18(void);
int  __cdecl smapn_ReloadMapView_4F9B1F(struct smapn_map_instance *map);

#ifdef __cplusplus
}
#endif
