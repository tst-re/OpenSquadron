/**
 * @file smapn_map.c
 * @brief mapnode_map ("Nav Map") SCROBJECT type driver.
 *
 * A Nav Map draws the Map Nodes of the view inside its rect at 2x zoom around
 * viewCenter: link lines, circles (the current node highlighted) and labels
 * laid out without overlap; nodes linked to the current node but outside the
 * view get an edge arrow. MapRefresh registers the nodes linked to the current
 * node as explicit "~CODE" links. Editor side: view panning with the arrow
 * keys, the "MapNode Properties" and "Map Animation Properties" forms and the
 * "Use Map View..." file browser, which reloads the node set from a view file.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\O_map.c
 */

#include <stddef.h>
#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* sscanf */
#include <string.h>     /* memset, strcpy, strcat, strlen, _stricmp */

#include "smapn_internal.h"

#include "slnk/links.h"             /* slnk_AllocUniqueId / FreeUniqueId / GetCurrentLinkId / AddExplicitLink */
#include "insane/services.h"        /* insane_Gui/Text/Keyboard/Memory_70xxxx */
#include "insane/memory.h"          /* struct memory_buffers_vtable */
#include "insane/stdfile.h"         /* insane_File_708644 */
#include "insane/bitmap.h"          /* bitmap_DrawLine_5309E0, bitmap_DrawCircle_5323B0 */
#include "rect/rect.h"              /* rect_IntersectRect_5507E3, rect_PointInRect_5508FB */
#include "list/list.h"              /* list_Insert_550ABD, list_Unlink_550B29 */
#include "lecshare/log.h"           /* lec_LogMessage_550950 */
#include "str/str.h"                /* str_TrimString_505220, str_SkipTokens_505307 */
#include "swe/sobj.h"               /* sobj_DestroyInstance_4ECC05, sobj_DrawBackground/Frame */
#include "dirtyrect/dirtyrect.h"          /* dirtyrect_AddRect_50306E */
#include "swe/view.h"               /* swe_LoadViewOverlay_506607 */

/* ------------------------------------------------------------------ */
/*  .rdata string constants.                                           */
/* ------------------------------------------------------------------ */

static char O_MAP_C_6134F8[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char O_MAP_C_613520[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char O_MAP_C_613568[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char O_MAP_C_6135B0[]   = "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c";
static char asc_613608[]       = " ";
static char S_D_D_D_61360C[]   = "%s   %d %d %d\n";
static char S_LD_LX_LX_LX_LX_LX_61361C[] = "%s   %ld %lx %lx %lx %lx %lx\n";
static char S_D_D_D_D_61363C[] = "%s   %d %d %d %d\n";
static char S_S_613650[]       = "%s   %s\n";
static char S_S_61365C[]       = "%s   %s\n";
static char S_S_613668[]       = "%s   %s\n";
static char CODE_613674[]      = "~CODE";
static char C_61367C[]         = "%c";
static char F02_MOVE_TO_NODE_613680[]  = "^f02Move to node:";

/* Line buffer of MapLoad (0x66AFA8..0x66C32F). */
char smapn_MapLineBuffer_66AFA8[5000];

/* ------------------------------------------------------------------ */
/*  Map Animation Properties FormDialog (12 controls).                 */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  Nav Map "MapNode Properties" FormDialog (43 controls).             */
/* ------------------------------------------------------------------ */

/* ================================================================== */
/*  Nav Map driver slots.                                              */
/* ================================================================== */

/** @brief Nav Map slot +0x04 (Create): allocate and zero 888 bytes, register the map, set default colours.
 *  Original: O_map.c */
int __cdecl smapn_MapCreate_4F76CA(struct smapn_map_instance **outInstance)
{
    struct smapn_node_instance *firstNode;
    struct smapn_node_instance *node;
    struct list_node *entry;
    struct smapn_map_instance *map;

    *outInstance = insane_Memory_708658->Alloc_55032D(888, O_MAP_C_6134F8, 1024);
    if (*outInstance == NULL)
        return (*outInstance != NULL) - 1;
    map = *outInstance;
    memset(*outInstance, 0, 888);
    list_Insert_550ABD(&map->track, (struct list_node *)&smapn_TrackList2_66C550, 0);
    ++smapn_MapInstanceCount_66C330;
    map->textColor   = 0xFFA0A0A0u;
    map->hiTextColor = 0xFFFFFFFFu;
    map->linkColor   = 0xFF0000B4u;
    map->nodeColor   = 0xFF803C3Cu;
    map->hiNodeColor = 0xFFFF7878u;
    map->linkId = slnk_AllocUniqueId_4F1E90();
    if (smapn_NodeInstanceCount_66C564) {
        firstNode = smapn_NodeFromTrack(smapn_TrackList1_66C530.first);
        map->viewCenterX = firstNode->base.rect.x + firstNode->base.rect.width / 2;
        map->viewCenterY = firstNode->base.rect.height / 2 + firstNode->base.rect.y;
        strcpy(map->currentNodeName, firstNode->nodeName);
        for (entry = smapn_TrackList1_66C530.first;
             entry != (struct list_node *)&smapn_TrackList1_66C530.last;
             entry = entry->next) {
            node = smapn_NodeFromTrack(entry);
            node->base.stateFlags |= SOBJ_STATE_INACTIVE;
            node->drawn = 0;
        }
    }
    return 0;
}

/** @brief Nav Map slot +0x08 (Destroy): free links, unlink the map; the last map also destroys every node.
 *  Original: O_map.c */
int __cdecl smapn_MapDestroy_4F7875(struct smapn_map_instance **instance)
{
    int retval;
    struct list_node *entry;
    struct smapn_map_instance *map;

    map = *instance;
    if (!instance)
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_MAP_C_613520, 1079);
    if (!map)
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_MAP_C_613568, 1080);
    if (map->linkId)
        slnk_FreeUniqueId_4F1EA7(map->linkId);
    list_Unlink_550B29(&map->track);
    if (!--smapn_MapInstanceCount_66C330) {
        for (entry = smapn_TrackList1_66C530.first;
             entry != (struct list_node *)&smapn_TrackList1_66C530.last;
             entry = smapn_TrackList1_66C530.first)
            sobj_DestroyInstance_4ECC05((struct sobj_instance *)smapn_NodeFromTrack(entry));
    }
    if (*instance)
        insane_Memory_708658->Free_550477(*instance, O_MAP_C_6135B0, 1102);
    retval = (int)(intptr_t)instance;
    *instance = NULL;
    return retval;
}

/** @brief Nav Map slot +0x0C (Load): two stack arguments (file, map) like every Load. */
int __cdecl smapn_MapLoad_4F797E(void *file, struct smapn_map_instance *map)
{
    char *pathText;
    char *typeText;
    char *nodeText;

    insane_File_708644->ReadLine_51D467(file, smapn_MapLineBuffer_66AFA8, 79);
    sscanf(smapn_MapLineBuffer_66AFA8, "%d %d %d", &map->viewCenterX, &map->viewCenterY, &map->reserved358);
    insane_File_708644->ReadLine_51D467(file, smapn_MapLineBuffer_66AFA8, 79);
    sscanf(smapn_MapLineBuffer_66AFA8, "%ld %lx %lx %lx %lx %lx",
           (long *)&map->reserved34C, (unsigned long *)&map->textColor, (unsigned long *)&map->hiTextColor,
           (unsigned long *)&map->nodeColor, (unsigned long *)&map->hiNodeColor,
           (unsigned long *)&map->linkColor);
    insane_File_708644->ReadLine_51D467(file, smapn_MapLineBuffer_66AFA8, 79);
    sscanf(smapn_MapLineBuffer_66AFA8, "%d %d %d %d",
           &map->horizSlide, &map->vertSlide, &map->alphaStart, &map->alphaEnd);
    if (!map->alphaStart && !map->alphaEnd) {
        map->alphaEnd = 255;
        map->alphaStart = 255;
    }
    insane_File_708644->ReadLine_51D467(file, smapn_MapLineBuffer_66AFA8, 79);
    pathText = str_SkipTokens_505307(smapn_MapLineBuffer_66AFA8, 0);
    str_TrimString_505220(map->mapPath, pathText);
    insane_File_708644->ReadLine_51D467(file, smapn_MapLineBuffer_66AFA8, 79);
    typeText = str_SkipTokens_505307(smapn_MapLineBuffer_66AFA8, 0);
    str_TrimString_505220(map->mapType, typeText);
    insane_File_708644->ReadLine_51D467(file, smapn_MapLineBuffer_66AFA8, 79);
    nodeText = str_SkipTokens_505307(smapn_MapLineBuffer_66AFA8, 0);
    str_TrimString_505220(map->currentNodeName, nodeText);
    /* The original forwards the EBX it was entered with (only the cursor frame
     * of the overlay load reads it); the Load slot carries no such value. */
    smapn_ReloadMapView_4F9B1F(map);
    return 0;
}

/** @brief Nav Map slot +0x10 (Save): inverse of MapLoad, each line prefixed with indent spaces and " ". */
int __cdecl smapn_MapSave_4F7B6F(void *file, struct smapn_map_instance *map, int indent)
{
    int i;
    char indentStr[80];

    indentStr[0] = 0;
    for (i = 0; i < indent; ++i)
        strcat(indentStr, asc_613608);
    insane_File_708644->Printf_51D50C(file, S_D_D_D_61360C, indentStr,
                                      map->viewCenterX, map->viewCenterY, map->reserved358);
    insane_File_708644->Printf_51D50C(file, S_LD_LX_LX_LX_LX_LX_61361C, indentStr,
                                      map->reserved34C, map->textColor, map->hiTextColor,
                                      map->nodeColor, map->hiNodeColor, map->linkColor);
    insane_File_708644->Printf_51D50C(file, S_D_D_D_D_61363C, indentStr,
                                      map->horizSlide, map->vertSlide, map->alphaStart, map->alphaEnd);
    insane_File_708644->Printf_51D50C(file, S_S_613650, indentStr, map->mapPath);
    insane_File_708644->Printf_51D50C(file, S_S_61365C, indentStr, map->mapType);
    insane_File_708644->Printf_51D50C(file, S_S_613668, indentStr, map->currentNodeName);
    return 0;
}

/** @brief Nav Map slot +0x14 (ObjCleanup, class pass 2 of the load): empty. */
void __cdecl smapn_MapObjCleanup_4F7CE4(void)
{
}

/** @brief Nav Map slot +0x18 (Finalize, class pass 4 of the load): empty. */
void __cdecl smapn_MapFinalize_4F7CE9(void)
{
}

/** @brief Nav Map slot +0x1C (PostLoad, per-instance pass 3): does nothing. */
struct smapn_map_instance *__cdecl smapn_MapPostLoad_4F7CEE(struct smapn_map_instance *map)
{
    return map;
}

/** @brief Nav Map slot +0x20 (Refresh): marks the nodes and registers the links to the current node. */
int __cdecl smapn_MapRefresh_4F7CFC(struct smapn_map_instance *map, int force)
{
    int retval;
    struct rect_xywh viewRect;
    int childIdx;
    struct smapn_node_instance *node;
    struct list_node *entry;

    (void)force;
    if (map->linkId)
        slnk_FreeUniqueId_4F1EA7(map->linkId);
    for (entry = smapn_TrackList1_66C530.first;
         entry != (struct list_node *)&smapn_TrackList1_66C530.last;
         entry = entry->next) {
        node = smapn_NodeFromTrack(entry);
        node->nodeFlags &= ~0x700;
    }
    for (entry = smapn_TrackList1_66C530.first;
         entry != (struct list_node *)&smapn_TrackList1_66C530.last;
         entry = entry->next) {
        node = smapn_NodeFromTrack(entry);
        if (map->currentNodeName[0]) {
            if (!_stricmp(map->currentNodeName, node->nodeName)) {
                node->nodeFlags |= 0x100;
                map->viewCenterX = node->base.rect.width / 2 + node->base.rect.x;
                map->viewCenterY = node->base.rect.height / 2 + node->base.rect.y;
            }
            for (childIdx = 0; childIdx < node->childCount; ++childIdx) {
                if (!_stricmp(map->currentNodeName, node->childNames[childIdx])) {
                    node->nodeFlags |= 0x400;
                    if (node->aliasName[0])
                        slnk_AddExplicitLink_4F1DA8(node->aliasName, (int)strlen(node->aliasName),
                                                    CODE_613674, strlen(CODE_613674),
                                                    smapn_ColorRgba(map->textColor),
                                                    smapn_ColorRgba(map->hiTextColor),
                                                    map->linkId, (int)(intptr_t)node);
                    slnk_AddExplicitLink_4F1DA8(node->nodeName, (int)strlen(node->nodeName),
                                                CODE_613674, strlen(CODE_613674),
                                                smapn_ColorRgba(map->textColor),
                                                smapn_ColorRgba(map->hiTextColor),
                                                map->linkId, (int)(intptr_t)node);
                }
            }
        }
    }
    viewRect.width = (map->base.rect.width << 8) / 512;
    viewRect.height = (map->base.rect.height << 8) / 512;
    viewRect.x = map->viewCenterX - viewRect.width / 2;
    viewRect.y = map->viewCenterY - viewRect.height / 2;
    retval = (int)(intptr_t)smapn_TrackList1_66C530.first;
    for (entry = smapn_TrackList1_66C530.first;
         entry != (struct list_node *)&smapn_TrackList1_66C530.last;
         entry = entry->next) {
        node = smapn_NodeFromTrack(entry);
        retval = rect_PointInRect_5508FB(&viewRect,
                                         node->base.rect.x + node->base.rect.width / 2,
                                         node->base.rect.y + node->base.rect.height / 2);
        if (retval) {
            retval = (int)(intptr_t)node;
            node->nodeFlags |= 0x200;
        }
    }
    map->drawn = 0;
    return retval;
}

/** @brief Nav Map slot +0x24 (Interpolate): slide and fade animation. */
int __cdecl smapn_MapInterpolate_4F803D(struct smapn_map_instance *map, int progress, int forceRedraw)
{
    int retval;
    int slideY;
    int slideX;
    unsigned char alphaNow;
    int isCurrent;
    int flagBits;

    flagBits = ((map->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0)
             | ((map->base.stateFlags & SOBJ_STATE_SELECTED) != 0);
    alphaNow = (unsigned char)((((map->alphaEnd - map->alphaStart) * progress) >> 16) + map->alphaStart);
    isCurrent = map->linkId == slnk_GetCurrentLinkId_4F220A(NULL);
    slideX = map->horizSlide - ((map->horizSlide * progress) >> 16);
    slideY = map->vertSlide - ((map->vertSlide * progress) >> 16);
    if (!map->drawn
        || slideX != map->offsetX
        || slideY != map->offsetY
        || alphaNow != map->alpha
        || ((flagBits & 3) != (map->prevFlags & 3) && (map->base.stateFlags & 0xE00) == 0x600)
        || isCurrent != map->isCurrentLink
        || forceRedraw) {
        dirtyrect_AddRect_50306E(
            map->offsetX + map->base.rect.x - map->base.borderThickness - map->base.borderSpacing,
            map->offsetY + map->base.rect.y - map->base.borderThickness - map->base.borderSpacing,
            map->base.borderSpacing + map->base.borderThickness + map->base.borderSpacing
                + map->base.borderThickness + map->base.rect.width,
            map->base.borderSpacing + map->base.borderThickness + map->base.borderSpacing
                + map->base.borderThickness + map->base.rect.height);
        dirtyrect_AddRect_50306E(
            slideX + map->base.rect.x - map->base.borderThickness - map->base.borderSpacing,
            slideY + map->base.rect.y - map->base.borderThickness - map->base.borderSpacing,
            map->base.borderSpacing + map->base.borderThickness + map->base.borderSpacing
                + map->base.borderThickness + map->base.rect.width,
            map->base.borderSpacing + map->base.borderThickness + map->base.borderSpacing
                + map->base.borderThickness + map->base.rect.height);
        map->isCurrentLink = isCurrent;
        map->drawn = 1;
    }
    map->alpha = alphaNow;
    map->prevFlags = flagBits;
    retval = slideX;
    map->offsetX = slideX;
    map->offsetY = slideY;
    return retval;
}

/** @brief Nav Map slot +0x28 (Render): draws the node graph inside the map rect. */
int __cdecl smapn_MapRender_4F82B7(struct smapn_map_instance *map,
                                   struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                   int editColor, int showMenuBar)
{
    int retval;
    int font;
    unsigned int labelColor;
    int layoutY;
    int clampedY;
    int boundedY;
    char *arrowLabel;
    int swapY;
    int swapX;
    char *swapText;
    int swapped;
    int arrowChar;
    int centerY;
    int centerX;
    int nodeX;
    int labelLayoutY[50];
    int labelX[50];
    int idx;
    struct rect_xywh drawClip = { 0, 0, 0, 0 };
    int childY;
    struct smapn_node_instance *node;
    int labelCount;
    char *selectedLabel;
    struct rect_xywh arrowClip;
    int childX;
    char *labelText[50];
    int labelY[50];
    struct list_node *entry;
    struct rect_xywh labelArea;
    int nodeY;

    (void)editColor;
    retval = 0;
    selectedLabel = NULL;
    if (!clipRect
        || (drawClip.x = map->offsetX + map->base.rect.x - map->base.borderSpacing - map->base.borderThickness,
            drawClip.y = map->offsetY + map->base.rect.y - map->base.borderSpacing - map->base.borderThickness,
            drawClip.width = map->base.rect.width + 2 * (map->base.borderThickness + map->base.borderSpacing),
            drawClip.height = map->base.rect.height + 2 * (map->base.borderThickness + map->base.borderSpacing),
            (retval = rect_IntersectRect_5507E3(&drawClip, &drawClip, clipRect)) == 0)) {
        sobj_DrawBackground_4F09A7(&map->base, bitmap, &drawClip,
                                   map->offsetX + map->base.rect.x, map->offsetY + map->base.rect.y,
                                   map->base.rect.width, map->base.rect.height,
                                   (int)((((map->base.backColor >> 24) & 0xFF) * (unsigned int)map->alpha) >> 8));
        sobj_DrawFrame_4F0C44(&map->base, bitmap, &drawClip,
                              map->offsetX + map->base.rect.x, map->offsetY + map->base.rect.y,
                              map->base.rect.width, map->base.rect.height,
                              (int)((((map->base.borderColor >> 24) & 0xFF) * (unsigned int)map->alpha) >> 8));
        if (showMenuBar && (map->base.stateFlags & SOBJ_STATE_SELECTED) != 0) {
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(333))
                ++map->viewCenterX;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(331))
                --map->viewCenterX;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(328))
                --map->viewCenterY;
            if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(336))
                ++map->viewCenterY;
            map->drawn = 0;
        }
        arrowClip = map->base.rect;
        labelArea = arrowClip;
        arrowClip.width += 8;
        arrowClip.height += 12;
        if (labelArea.width > 16 && labelArea.height > 16) {
            labelArea.x += 8;
            labelArea.y += 8;
            labelArea.width -= 16;
            labelArea.height -= 9;
        }
        labelArea.x += map->offsetX;
        labelArea.y += map->offsetY;
        arrowClip.x += map->offsetX;
        arrowClip.y += map->offsetY;

        /* Pass 1: link lines of the nodes in view. */
        for (entry = smapn_TrackList1_66C530.first;
             entry != (struct list_node *)&smapn_TrackList1_66C530.last;
             entry = entry->next) {
            node = smapn_NodeFromTrack(entry);
            if ((node->nodeFlags & 0x200) != 0) {
                nodeX = map->offsetX + map->base.rect.width / 2 + map->base.rect.x
                      + ((node->base.rect.width / 2 + node->base.rect.x - map->viewCenterX) << 9 >> 8);
                nodeY = map->offsetY + map->base.rect.height / 2 + map->base.rect.y
                      + ((node->base.rect.height / 2 + node->base.rect.y - map->viewCenterY) << 9 >> 8);
                for (idx = 0; idx < node->childCount; ++idx) {
                    if (node->childCenterX[idx] >= 0 && node->childCenterY[idx] >= 0) {
                        childX = map->offsetX + map->base.rect.width / 2 + map->base.rect.x
                               + ((node->childCenterX[idx] - map->viewCenterX) << 9 >> 8);
                        childY = map->offsetY + map->base.rect.height / 2 + map->base.rect.y
                               + ((node->childCenterY[idx] - map->viewCenterY) << 9 >> 8);
                        bitmap_DrawLine_5309E0(bitmap, &drawClip,
                                               nodeX, nodeY, childX, childY, map->linkColor);
                    }
                }
            }
        }

        /* Pass 2: circles of the nodes in view. */
        for (entry = smapn_TrackList1_66C530.first;
             entry != (struct list_node *)&smapn_TrackList1_66C530.last;
             entry = entry->next) {
            node = smapn_NodeFromTrack(entry);
            if ((node->nodeFlags & 0x200) != 0) {
                nodeX = map->offsetX + map->base.rect.width / 2 + map->base.rect.x
                      + ((node->base.rect.width / 2 + node->base.rect.x - map->viewCenterX) << 9 >> 8);
                nodeY = map->offsetY + map->base.rect.height / 2 + map->base.rect.y
                      + ((node->base.rect.height / 2 + node->base.rect.y - map->viewCenterY) << 9 >> 8);
                if ((node->nodeFlags & 0x100) != 0)
                    bitmap_DrawCircle_5323B0(bitmap, &drawClip,
                                             nodeX - node->nodeRadius, nodeY - node->nodeRadius,
                                             node->nodeRadius + nodeX, node->nodeRadius + nodeY,
                                             (int)map->hiNodeColor);
                else
                    bitmap_DrawCircle_5323B0(bitmap, &drawClip,
                                             nodeX - node->nodeRadius, nodeY - node->nodeRadius,
                                             node->nodeRadius + nodeX, node->nodeRadius + nodeY,
                                             (int)map->nodeColor);
            }
        }

        /* Pass 3: labels in view, edge arrows of the linked nodes out of view. */
        labelCount = 0;
        for (entry = smapn_TrackList1_66C530.first;
             entry != (struct list_node *)&smapn_TrackList1_66C530.last;
             entry = entry->next) {
            node = smapn_NodeFromTrack(entry);
            if ((node->nodeFlags & 0x200) != 0 && labelCount < 50) {
                labelX[labelCount] = map->offsetX + map->base.rect.width / 2 + map->base.rect.x
                                   + ((node->base.rect.width / 2 + node->base.rect.x - map->viewCenterX) << 9 >> 8);
                labelY[labelCount] = map->base.rect.height / 2 + map->base.rect.y
                                   + ((node->base.rect.height / 2 + node->base.rect.y - map->viewCenterY) << 9 >> 8)
                                   + map->offsetY - 15;
                labelText[labelCount] = node->nodeName;
                if ((node->nodeFlags & 0x100) != 0)
                    selectedLabel = labelText[labelCount];
                ++labelCount;
            } else if ((node->nodeFlags & 0x400) != 0) {
                arrowChar = 32;
                nodeX = map->offsetX + map->base.rect.width / 2 + map->base.rect.x
                      + ((node->base.rect.width / 2 + node->base.rect.x - map->viewCenterX) << 9 >> 8);
                nodeY = map->offsetY + map->base.rect.height / 2 + map->base.rect.y
                      + ((node->base.rect.height / 2 + node->base.rect.y - map->viewCenterY) << 9 >> 8);
                centerX = map->offsetX + map->base.rect.width / 2 + map->base.rect.x;
                centerY = map->offsetY + map->base.rect.height / 2 + map->base.rect.y;
                if (nodeX >= map->offsetX + map->base.rect.x) {
                    if (nodeX > map->offsetX + map->base.rect.width + map->base.rect.x) {
                        nodeY = (map->offsetX + map->base.rect.width + map->base.rect.x - centerX)
                              * (nodeY - centerY) / (nodeX - centerX) + centerY;
                        nodeX = map->offsetX + map->base.rect.width + map->base.rect.x;
                        arrowChar = 30;
                    }
                } else {
                    nodeY = (map->offsetX + map->base.rect.x - centerX) * (nodeY - centerY) / (nodeX - centerX)
                          + centerY;
                    nodeX = map->offsetX + map->base.rect.x;
                    arrowChar = 29;
                }
                if (nodeY >= map->offsetY + map->base.rect.y) {
                    if (nodeY > map->offsetY + map->base.rect.height + map->base.rect.y) {
                        nodeX = (map->offsetY + map->base.rect.height + map->base.rect.y - centerY)
                              * (nodeX - centerX) / (nodeY - centerY) + centerX;
                        nodeY = map->offsetY + map->base.rect.height + map->base.rect.y;
                        arrowChar = 28;
                    }
                } else {
                    nodeX = (map->offsetY + map->base.rect.y - centerY) * (nodeX - centerX) / (nodeY - centerY)
                          + centerX;
                    nodeY = map->offsetY + map->base.rect.y;
                    arrowChar = 27;
                }
                font = insane_Gui_708640->GetFont_556BF7();
                insane_Text_70862C->DrawTextf_5551CA((struct text_font *)(intptr_t)font, bitmap, &drawClip,
                                                     nodeX, nodeY, (int)map->textColor, 0, 4, &arrowClip,
                                                     C_61367C, arrowChar);
                if (labelCount < 50) {
                    labelX[labelCount] = nodeX;
                    labelY[labelCount] = nodeY + 3;
                    if (node->aliasName[0])
                        arrowLabel = node->aliasName;
                    else
                        arrowLabel = node->nodeName;
                    labelText[labelCount++] = arrowLabel;
                }
            }
        }

        /* Bubble sort by y. */
        swapped = 1;
        while (swapped) {
            swapped = 0;
            for (idx = 0; idx < labelCount - 1; ++idx) {
                if (labelY[idx] > labelY[idx + 1]) {
                    swapText = labelText[idx];
                    labelText[idx] = labelText[idx + 1];
                    labelText[idx + 1] = swapText;
                    swapX = labelX[idx];
                    labelX[idx] = labelX[idx + 1];
                    labelX[idx + 1] = swapX;
                    swapY = labelY[idx];
                    labelY[idx] = labelY[idx + 1];
                    labelY[idx + 1] = swapY;
                    swapped = 1;
                }
            }
        }

        /* Clamp into labelArea (14 px kept free at the bottom). */
        for (idx = 0; idx < labelCount; ++idx) {
            if (labelY[idx] <= labelArea.y + labelArea.height - 14) {
                if (labelY[idx] >= labelArea.y)
                    clampedY = labelY[idx];
                else
                    clampedY = labelArea.y;
                boundedY = clampedY;
            } else {
                boundedY = labelArea.y + labelArea.height - 14;
            }
            labelY[idx] = boundedY;
        }

        /* Layout: minimal positions 10 px apart, the last label at least at its own y,
         * then from the bottom up each label as low as its y allows. */
        for (idx = 0; ; ++idx) {
            retval = idx;
            if (idx >= labelCount)
                break;
            labelLayoutY[idx] = 10 * idx + labelArea.y;
        }
        if (labelCount) {
            retval = labelY[labelCount - 1];
            if (retval > labelLayoutY[labelCount - 1]) {
                retval = labelY[labelCount - 1];
                labelLayoutY[labelCount - 1] = retval;
            }
        }
        for (idx = labelCount - 2; idx >= 0; --idx) {
            retval = idx;
            if (labelY[idx] > labelLayoutY[idx]) {
                if (labelY[idx] >= labelLayoutY[idx + 1] - 10) {
                    retval = labelLayoutY[idx + 1] - 10;
                    layoutY = retval;
                } else {
                    retval = idx;
                    layoutY = labelY[idx];
                }
                labelLayoutY[idx] = layoutY;
            }
        }
        for (idx = 0; idx < labelCount; ++idx) {
            if (labelText[idx] == selectedLabel)
                labelColor = map->hiTextColor;
            else
                labelColor = map->textColor;
            insane_Text_70862C->DrawText_554350((struct text_font *)-1, bitmap, &drawClip,
                                                labelX[idx], labelLayoutY[idx], (int)labelColor,
                                                0, 5, &labelArea, labelText[idx]);
            retval = idx + 1;
        }
    }
    return retval;
}

/** @brief Nav Map slot +0x2C (Modify, editor CTL+M): "Move to node:" ChooseNodeDialog; copies the
 *  picked name to currentNodeName and runs MapRefresh (re-centres the view). */
int __cdecl smapn_MapModify_4F940E(struct smapn_map_instance *map)
{
    char *nodeName;

    nodeName = smapn_ChooseNodeDialog_4F7538(F02_MOVE_TO_NODE_613680);
    if (nodeName) {
        strcpy(map->currentNodeName, nodeName);
        return smapn_MapRefresh_4F7CFC(map, 1);
    }
    return (int)(intptr_t)nodeName;
}

/** @brief Nav Map slot +0x30 (EditProperties): the "MapNode Properties" form of the Nav Map. */
#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl smapn_MapEditProperties_4F9458(struct smapn_map_instance *map)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/** @brief Nav Map slot +0x34 (ImportFile; also the Set Map. */
#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl smapn_MapBrowseFile_4F9A87(struct smapn_map_instance *map)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/** @brief Nav Map slot +0x38 (Export): empty. */
void __cdecl smapn_MapExport_4F9AFE(void)
{
}

/** @brief Nav Map slot +0x3C (DragOverride): returns 0 (every handle allowed), arguments not read. */
int __cdecl smapn_MapDragOverride_4F9B03(void)
{
    return 0;
}

/** @brief Nav Map slot +0x40 (OnClick): returns 0, arguments not read. */
int __cdecl smapn_MapOnClick_4F9B0A(void)
{
    return 0;
}

/** @brief Nav Map slot +0x44 (SetProperty): returns 0, arguments not read. */
int __cdecl smapn_MapSetProperty_4F9B11(void)
{
    return 0;
}

/** @brief Nav Map slot +0x48 (GetProperty): returns 0, arguments not read. */
int __cdecl smapn_MapGetProperty_4F9B18(void)
{
    return 0;
}

/** @brief Reloads the node set of the map view.
 *  Original: O_map.c */
int __cdecl smapn_ReloadMapView_4F9B1F(struct smapn_map_instance *map)
{
    int retval;

    retval = (int)(intptr_t)map;
    if (map->mapType[0] && !smapn_LoadingGuard_66C6AC) {
        smapn_LoadingGuard_66C6AC = 1;
        while (smapn_NodeInstanceCount_66C564 > 0)
            sobj_DestroyInstance_4ECC05((struct sobj_instance *)smapn_NodeFromTrack(smapn_TrackList1_66C530.first));
        retval = swe_LoadViewOverlay_506607(map->mapPath, map->mapType);
        map->drawn = 0;
        smapn_LoadingGuard_66C6AC = 0;
    }
    return retval;
}
