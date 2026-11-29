/**
 * @file smapn_node.c
 * @brief mapnode_node ("Map Node") SCROBJECT type driver.
 *
 * A Map Node is a named point drawn as a circle with a label and lines to up to
 * eight linked nodes (childNames, resolved to centres by NodeRefresh). While any
 * Nav Map exists the nodes are hidden and inactive and the map draws them.
 * Editor side: label nudging with the arrow keys, rename, alias, add / delete
 * link and the "MapNode Properties" form.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\O_map.c
 */

#include <stddef.h>
#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* sscanf */
#include <string.h>     /* memset, strcpy, strcat, _stricmp */

#include "smapn_internal.h"

#include "insane/services.h"        /* insane_Gui/Text/Keyboard/Memory_70xxxx */
#include "insane/memory.h"          /* struct memory_buffers_vtable */
#include "insane/stdfile.h"         /* insane_File_708644 */
#include "insane/bitmap.h"          /* bitmap_DrawLine_5309E0, bitmap_DrawCircle_5323B0 */
#include "list/list.h"              /* list_Insert_550ABD, list_Unlink_550B29 */
#include "lecshare/log.h"           /* lec_LogMessage_550950 */
#include "str/str.h"                /* str_TrimString_505220 */
#include "swe/sobj.h"               /* SOBJ_STATE_* */
#include "dirtyrect/dirtyrect.h"          /* dirtyrect_AddRectMerge_50309C */

/* ------------------------------------------------------------------ */
/*  .rdata string constants.                                           */
/* ------------------------------------------------------------------ */

static char O_MAP_C_6131F8[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char NODE_613220[]      = "Node";
static char O_MAP_C_613228[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char O_MAP_C_613270[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char O_MAP_C_6132B8[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char SPACE_613300[]     = " ";
static char S_S_613304[]       = "%s   %s\n";
static char S_S_613310[]       = "%s   %s\n";
static char S_LD_LX_LX_LX_61331C[] = "%s   %ld %lx %lx %lx\n";
static char S_D_D_D_613334[]   = "%s   %d %d %d\n";
static char S_0_613344[]       = "%s   0\n";
static char S_61334C[]         = "%s    \n";
static char S_613354[]         = "%s    \n";
static char S_D_61335C[]       = "%s   %d\n";
static char S_S_613368[]       = "%s   %s\n";

/* ------------------------------------------------------------------ */
/*  Editor globals.                                                    */
/* ------------------------------------------------------------------ */

/* Colours of the next new node (hal_color_rgba dwords; NodeEditProperties writes them back). */
unsigned int smapn_DefaultTextColor_61307C   = 0xFFFFFFFFu; /* r 255 g 255 b 255 a 255 */
unsigned int smapn_DefaultCircleColor_613080 = 0xFFFFC800u; /* r   0 g 200 b 255 a 255 */
unsigned int smapn_DefaultLineColor_613084   = 0xFF0000C8u; /* r 200 g   0 b   0 a 255 */

/* ------------------------------------------------------------------ */
/*  MapNode Properties FormDialog (22 controls).                       */
/* ------------------------------------------------------------------ */

/* ================================================================== */
/*  Map Node driver slots.                                             */
/* ================================================================== */

/** @brief Map Node slot +0x04 (Create): allocate and zero 1104 bytes, apply the defaults, register the node.
 *  Original: O_map.c */
int __cdecl smapn_NodeCreate_4F5CDC(struct smapn_node_instance **outInstance)
{
    struct smapn_node_instance *node;

    *outInstance = insane_Memory_708658->Alloc_55032D(1104, O_MAP_C_6131F8, 250);
    if (*outInstance == NULL)
        return (*outInstance != NULL) - 1;
    node = *outInstance;
    memset(*outInstance, 0, 1104);
    node->textColor   = smapn_DefaultTextColor_61307C;
    node->lineColor   = smapn_DefaultLineColor_613084;
    node->circleColor = smapn_DefaultCircleColor_613080;
    node->nodeRadius  = 3;
    strcpy(node->nodeName, NODE_613220);
    list_Insert_550ABD(&node->track, (struct list_node *)&smapn_TrackList1_66C530, 0);
    node->labelOffsetX = smapn_DefaultLabelOffsetX_66C6A4;
    node->labelOffsetY = smapn_DefaultLabelOffsetY_66C6A8;
    if (smapn_TextAlignMode_66C6A0 == 1)
        node->nodeFlags |= 2;
    else if (smapn_TextAlignMode_66C6A0 == 2)
        node->nodeFlags |= 1;
    ++smapn_NodeInstanceCount_66C564;
    return 0;
}

/** @brief Map Node slot +0x08 (Destroy): unlink and free the node and clear *instance.
 *  Original: O_map.c */
int __cdecl smapn_NodeDestroy_4F5E11(struct smapn_node_instance **instance)
{
    int retval;
    struct smapn_node_instance *node;

    node = *instance;
    if (!instance)
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_MAP_C_613228, 291);
    if (!node)
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_MAP_C_613270, 292);
    list_Unlink_550B29(&node->track);
    retval = --smapn_NodeInstanceCount_66C564;
    if (*instance) {
        insane_Memory_708658->Free_550477(*instance, O_MAP_C_6132B8, 298);
        retval = 0;
    }
    *instance = NULL;
    return retval;
}

/** @brief Map Node slot +0x0C (Load): reads the MPND body through smapn_LineBuffer_66C338: name (199),
 *  alias (79), "%ld %lx %lx %lx" nodeFlags textColor circleColor lineColor, "%d %d %d" nodeRadius
 *  labelOffsetX labelOffsetY, three ignored. */
int __cdecl smapn_NodeLoad_4F5EAB(void *file, struct smapn_node_instance *node)
{
    int i;

    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 199);
    str_TrimString_505220(node->nodeName, smapn_LineBuffer_66C338);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
    str_TrimString_505220(node->aliasName, smapn_LineBuffer_66C338);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 199);
    sscanf(smapn_LineBuffer_66C338, "%ld %lx %lx %lx",
           (long *)&node->nodeFlags, (unsigned long *)&node->textColor,
           (unsigned long *)&node->circleColor, (unsigned long *)&node->lineColor);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
    sscanf(smapn_LineBuffer_66C338, "%d %d %d",
           &node->nodeRadius, &node->labelOffsetX, &node->labelOffsetY);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
    insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
    sscanf(smapn_LineBuffer_66C338, "%d", &node->childCount);
    for (i = 0; i < node->childCount; ++i) {
        insane_File_708644->ReadLine_51D467(file, smapn_LineBuffer_66C338, 79);
        str_TrimString_505220(node->childNames[i], smapn_LineBuffer_66C338);
    }
    return 0;
}

/** @brief Map Node slot +0x10 (Save): writes the MPND body, each line prefixed with indent spaces and "
 *  ": name, alias, flags + colours, radius + label offsets, "0", two blank lines, childCount and the
 *  child names (inverse of NodeLoad). */
int __cdecl smapn_NodeSave_4F6080(void *file, struct smapn_node_instance *node, int indent)
{
    int i;
    int j;
    char indentStr[80];

    indentStr[0] = 0;
    for (i = 0; i < indent; ++i)
        strcat(indentStr, SPACE_613300);
    insane_File_708644->Printf_51D50C(file, S_S_613304, indentStr, node->nodeName);
    insane_File_708644->Printf_51D50C(file, S_S_613310, indentStr, node->aliasName);
    insane_File_708644->Printf_51D50C(file, S_LD_LX_LX_LX_61331C, indentStr,
                                      node->nodeFlags, node->textColor,
                                      node->circleColor, node->lineColor);
    insane_File_708644->Printf_51D50C(file, S_D_D_D_613334, indentStr,
                                      node->nodeRadius, node->labelOffsetX, node->labelOffsetY);
    insane_File_708644->Printf_51D50C(file, S_0_613344, indentStr);
    insane_File_708644->Printf_51D50C(file, S_61334C, indentStr);
    insane_File_708644->Printf_51D50C(file, S_613354, indentStr);
    insane_File_708644->Printf_51D50C(file, S_D_61335C, indentStr, node->childCount);
    for (j = 0; j < node->childCount; ++j)
        insane_File_708644->Printf_51D50C(file, S_S_613368, indentStr, node->childNames[j]);
    return 0;
}

/** @brief Map Node slot +0x14 (ObjCleanup, class pass 2 of the load): empty. */
void __cdecl smapn_NodeObjCleanup_4F6239(void)
{
}

/** @brief Map Node slot +0x18 (Finalize, class pass 4 of the load): empty. */
void __cdecl smapn_NodeFinalize_4F623E(void)
{
}

/** @brief Map Node slot +0x1C (PostLoad, per-instance pass 3): does nothing. */
struct smapn_node_instance *__cdecl smapn_NodePostLoad_4F6243(struct smapn_node_instance *node)
{
    return node;
}

/** @brief Map Node slot +0x20 (Refresh): resolves the links of this node. */
int __cdecl smapn_NodeRefresh_4F6251(struct smapn_node_instance *node, int force)
{
    int retval;
    int backIdx;
    int shiftIdx;
    int childIdx;
    struct smapn_node_instance *other = NULL;
    struct list_node *entry;

    (void)force;
    node->drawn = 0;
    if (node->base.rect.width != 20 || node->base.rect.height != 20) {
        node->base.rect.x = node->base.rect.x + node->base.rect.width / 2 - 10;
        node->base.rect.y = node->base.rect.y + node->base.rect.height / 2 - 10;
        node->base.rect.width = 20;
        node->base.rect.height = 20;
    }
    node->base.stateFlags |= SOBJ_STATE_NOHANDLES;
    if (smapn_MapInstanceCount_66C330) {
        node->base.stateFlags |= SOBJ_STATE_INACTIVE;
        node->base.stateFlags |= SOBJ_STATE_HIDDEN;
        retval = (int)(intptr_t)node;
        node->base.stateFlags |= SOBJ_STATE_RUNTIME;
    } else {
        node->base.stateFlags &= ~SOBJ_STATE_INACTIVE;
        node->base.stateFlags &= ~SOBJ_STATE_HIDDEN;
        retval = (int)(intptr_t)node;
        node->base.stateFlags &= ~SOBJ_STATE_RUNTIME;
    }
    for (childIdx = 0; childIdx < node->childCount; ++childIdx) {
        node->childCenterX[childIdx] = -1;
        node->childCenterY[childIdx] = -1;
        for (entry = smapn_TrackList1_66C530.first;
             entry != (struct list_node *)&smapn_TrackList1_66C530.last;
             entry = entry->next) {
            other = smapn_NodeFromTrack(entry);
            if (other != node && !_stricmp(other->nodeName, node->childNames[childIdx])) {
                other->drawn = 0;
                node->childCenterX[childIdx] = other->base.rect.width / 2 + other->base.rect.x;
                node->childCenterY[childIdx] = other->base.rect.height / 2 + other->base.rect.y;
                for (backIdx = 0; backIdx < other->childCount; ++backIdx) {
                    if (!_stricmp(node->nodeName, other->childNames[backIdx])) {
                        other->childCenterX[backIdx] = node->base.rect.width / 2 + node->base.rect.x;
                        other->childCenterY[backIdx] = node->base.rect.height / 2 + node->base.rect.y;
                        break;
                    }
                }
                if (backIdx >= other->childCount && other->childCount < 8) {
                    strcpy(other->childNames[other->childCount], node->nodeName);
                    other->childCenterX[other->childCount] = node->base.rect.width / 2 + node->base.rect.x;
                    other->childCenterY[other->childCount++] = node->base.rect.height / 2 + node->base.rect.y;
                }
                break;
            }
        }
        if (entry == (struct list_node *)&smapn_TrackList1_66C530.last) {
            --node->childCount;
            for (shiftIdx = childIdx; shiftIdx < node->childCount; ++shiftIdx) {
                /* Original bug: shifts other's arrays, not node's. */
                strcpy(other->childNames[shiftIdx], other->childNames[shiftIdx + 1]);
                other->childCenterX[shiftIdx] = other->childCenterX[shiftIdx + 1];
                other->childCenterY[shiftIdx] = other->childCenterY[shiftIdx + 1];
            }
            --childIdx;
        }
        retval = childIdx + 1;
    }
    return retval;
}

/** @brief Map Node slot +0x24 (Interpolate): editor input and dirty rects; does nothing while a Nav Map
 *  exists. */
int __cdecl smapn_NodeInterpolate_4F665C(struct smapn_node_instance *node, int progress, int forceRedraw)
{
    int retval;
    int lineH;
    int lineW;
    int lineY;
    int lineX;
    unsigned int keys;
    struct rect_xywh rect;
    int childIdx;

    (void)progress;
    retval = (int)(intptr_t)node;
    if (!smapn_MapInstanceCount_66C330) {
        if ((node->base.stateFlags & SOBJ_STATE_SELECTED) != 0) {
            keys = insane_Keyboard_70864C->IsKeyDown_4E8DA6(358) != 0;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(333))
                keys |= 2;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(331))
                keys |= 4;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(328))
                keys |= 8;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(336))
                keys |= 0x10;
            if ((keys & 1) != 0
                && (keys & 0x1E) != 0
                && ((smapn_PrevKeyState_66AFA0 & 1) == 0 || (smapn_PrevKeyState_66AFA0 & 0x1E) == 0)) {
                if ((keys & 2) != 0)
                    ++node->labelOffsetX;
                if ((keys & 4) != 0)
                    --node->labelOffsetX;
                if ((keys & 8) != 0)
                    --node->labelOffsetY;
                if ((keys & 0x10) != 0)
                    ++node->labelOffsetY;
                forceRedraw = 1;
            }
            retval = (int)keys;
            smapn_PrevKeyState_66AFA0 = (int)keys;
        }
        if (!node->drawn || forceRedraw) {
            rect.x = node->base.rect.width / 2 + node->base.rect.x - node->nodeRadius - 1;
            rect.y = node->base.rect.height / 2 + node->base.rect.y - node->nodeRadius - 1;
            rect.width = 2 * node->nodeRadius + 2;
            rect.height = 2 * node->nodeRadius + 2;
            dirtyrect_AddRectMerge_50309C(&rect);
            for (childIdx = 0; childIdx < node->childCount; ++childIdx) {
                if (node->childCenterX[childIdx] >= 0 && node->childCenterY[childIdx] >= 0) {
                    if (node->base.rect.width / 2 + node->base.rect.x >= node->childCenterX[childIdx])
                        lineX = node->childCenterX[childIdx];
                    else
                        lineX = node->base.rect.width / 2 + node->base.rect.x;
                    rect.x = lineX;
                    if (node->base.rect.height / 2 + node->base.rect.y >= node->childCenterY[childIdx])
                        lineY = node->childCenterY[childIdx];
                    else
                        lineY = node->base.rect.height / 2 + node->base.rect.y;
                    rect.y = lineY;
                    if (node->base.rect.width / 2 + node->base.rect.x - node->childCenterX[childIdx] >= 0)
                        lineW = node->base.rect.width / 2 + node->base.rect.x - node->childCenterX[childIdx];
                    else
                        lineW = node->childCenterX[childIdx] - (node->base.rect.width / 2 + node->base.rect.x);
                    rect.width = lineW + 1;
                    if (node->base.rect.height / 2 + node->base.rect.y - node->childCenterY[childIdx] >= 0)
                        lineH = node->base.rect.height / 2 + node->base.rect.y - node->childCenterY[childIdx];
                    else
                        lineH = node->childCenterY[childIdx] - (node->base.rect.height / 2 + node->base.rect.y);
                    rect.height = lineH + 1;
                    dirtyrect_AddRectMerge_50309C(&rect);
                }
            }
            rect.x = node->labelOffsetX + node->base.rect.width / 2 + node->base.rect.x;
            rect.y = node->labelOffsetY + node->base.rect.height / 2 + node->base.rect.y;
            rect.width = insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1,
                                                                    (unsigned char *)node->nodeName) + 2;
            rect.height = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1,
                                                                      (unsigned char *)node->nodeName) + 2;
            if ((node->nodeFlags & 1) != 0)
                rect.x -= rect.width;
            else if ((node->nodeFlags & 2) != 0)
                rect.x -= rect.width / 2;
            dirtyrect_AddRectMerge_50309C(&rect);
            retval = (int)(intptr_t)node;
            node->drawn = 1;
        }
    }
    return retval;
}

/** @brief Map Node slot +0x28 (Render): draws nothing while a Nav Map exists; otherwise the lines from
 *  the centre to every resolved child (lineColor), the circle (circleColor, centre +- nodeRadius) and
 *  the name with DrawText(font -1, ...,. */
int __cdecl smapn_NodeRender_4F6B3B(struct smapn_node_instance *node,
                                    struct insane_bitmap *bitmap, struct rect_xywh *clipRect)
{
    int retval;
    int align;
    int childIdx;

    retval = (int)(intptr_t)node;
    if (!smapn_MapInstanceCount_66C330) {
        for (childIdx = 0; childIdx < node->childCount; ++childIdx) {
            if (node->childCenterX[childIdx] >= 0 && node->childCenterY[childIdx] >= 0)
                bitmap_DrawLine_5309E0(bitmap, clipRect,
                                       node->base.rect.width / 2 + node->base.rect.x,
                                       node->base.rect.height / 2 + node->base.rect.y,
                                       node->childCenterX[childIdx], node->childCenterY[childIdx],
                                       node->lineColor);
        }
        bitmap_DrawCircle_5323B0(bitmap, clipRect,
                                 node->base.rect.width / 2 + node->base.rect.x - node->nodeRadius,
                                 node->base.rect.height / 2 + node->base.rect.y - node->nodeRadius,
                                 node->nodeRadius + node->base.rect.width / 2 + node->base.rect.x,
                                 node->nodeRadius + node->base.rect.height / 2 + node->base.rect.y,
                                 (int)node->circleColor);
        if ((node->nodeFlags & 2) != 0)
            align = 1;
        else
            align = (node->nodeFlags & 1) != 0 ? 2 : 0;
        return insane_Text_70862C->DrawText_554350(
                   (struct text_font *)-1, bitmap, clipRect,
                   node->labelOffsetX + node->base.rect.width / 2 + node->base.rect.x,
                   node->labelOffsetY + node->base.rect.height / 2 + node->base.rect.y,
                   (int)node->textColor, 0, align, NULL, node->nodeName);
    }
    return retval;
}

/** @brief Map Node slot +0x2C (Modify, editor CTL+M): renames the node. */
#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl smapn_NodeModify_4F6D29(struct smapn_node_instance *node)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/** @brief Map Node slot +0x30 (EditProperties): the "MapNode Properties" form. */
#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl smapn_NodeEditProperties_4F6E9C(struct smapn_node_instance *node)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/** @brief ListDialog over all nodes (editor only; stub in the playable build).
 *  Original: O_map.c */
#pragma warning(push)
#pragma warning(disable : 4100)
char *__cdecl smapn_ChooseNodeDialog_4F7538(char *title)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/** @brief Map Node slot +0x34 (ImportFile): empty. */
void __cdecl smapn_NodeImportFile_4F7638(void)
{
}

/** @brief Map Node slot +0x38 (Export): empty. */
void __cdecl smapn_NodeExport_4F763D(void)
{
}

/** @brief Map Node slot +0x3C (DragOverride): rejects every drag handle except 9. */
int __cdecl smapn_NodeDragOverride_4F7642(struct smapn_node_instance *node, int handle)
{
    (void)node;
    return handle != 9;
}

/** @brief Map Node slot +0x40 (OnClick): returns 0, arguments not read. */
int __cdecl smapn_NodeOnClick_4F7650(void)
{
    return 0;
}

/** @brief Map Node slot +0x44 (SetProperty): returns 0, arguments not read. */
int __cdecl smapn_NodeSetProperty_4F7657(void)
{
    return 0;
}

/** @brief Map Node slot +0x48 (GetProperty): returns 0, arguments not read. */
int __cdecl smapn_NodeGetProperty_4F765E(void)
{
    return 0;
}
