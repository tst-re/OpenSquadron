/**
 * @file dirtyrect.c
 * @brief Dirty-rectangle accumulator (Dirty.c): module registration, the
 *        rect list (add / merge / query / flush) and the DEBUG interface.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Dirty.c
 */

#include <string.h>     /* memmove */

#include "dirtyrect/dirtyrect.h"

#include "insane/services.h"  /* struct virtherc_vtable, insane_VirtHerc_708618, insane_debug_vtable */
#include "lecshare/log.h"     /* lec_LogMessage_550950 */
#include "rect/rect.h"        /* rect_UnionRect_5506F0, rect_IntersectRect_5507E3 */

/* ------------------------------------------------------------------ */
/*  String constants (binary .rdata).                                  */
/* ------------------------------------------------------------------ */

static char LECMODULE_SWE_DIRTYRECT_6196F4[]   = "LECMODULE=swe_dirtyrect";
static char DEBUG_SWE_DIRTYRECT_DEBUG_61970C[] = "DEBUG=swe_dirtyrect_debug";
static char DEBUG_SWE_DIRTYRECT_DEBUG_619728[] = "DEBUG=swe_dirtyrect_debug";
static char LECMODULE_SWE_DIRTYRECT_619744[]   = "LECMODULE=swe_dirtyrect";
static char VIRTHERC_DUMP_RECTS_61975C[]       = "VIRTHERC.dump_rects";
static char DIRTY_RECTANGLES_619770[]          = "Dirty Rectangles\n";
static char D_D_D_D_619784[]                   = "   (%d,%d,%d,%d)\n";
static char DIRTY_C_619798[]                   = "D:\\Scoundrel\\Code\\Fett\\source\\Dirty.c";
static char DIRTY_RECTANGLES_6197E4[]          = "Dirty Rectangles";
static char SWEET_DIRTY_RECTANGLE_SYSTEM_6197F8[] = "SWEET Dirty Rectangle System.";
static char THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_SWEET_DIRTY_RECTANGLES_MODULE_619818[] =
    "This is the debugging interface for the SWEET dirty-rectangles module.";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct lec_share       *dirtyrect_Share_6A5F78;
struct virtherc_vtable *dirtyrect_VirthercService_6A5F7C;
struct rect_xywh        dirtyrect_Rects_6A5F80[DIRTYRECT_MAX];
int                     dirtyrect_Reserved_6A62A0[4];
void                   *dirtyrect_Config_6A62B0;
int                     dirtyrect_RectCount_6A62B4;
int                     dirtyrect_VerboseLevel_6A62B8;
char                    dirtyrect_EmptyString_6A62BC[4];

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable dirtyrect_ModuleVtable_6196D8 =
{
    &dirtyrect_Init_502EE0,
    &dirtyrect_Shutdown_502F21,
    &dirtyrect_Startup_502F47,
    &dirtyrect_Cleanup_502F74
};

struct insane_debug_vtable dirtyrect_DebugVtable_6196E8 =
{
    &dirtyrect_DebugGetInfo_5032C0,
    &dirtyrect_DebugSetVerbose_5032FC,
    &dirtyrect_DebugGetVerbose_503309
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl dirtyrect_Init_502EE0(struct lec_share *share, void *param)
{
    dirtyrect_Share_6A5F78 = share;
    dirtyrect_Config_6A62B0 = param;
    share->RegisterService_50BB16(LECMODULE_SWE_DIRTYRECT_6196F4, &dirtyrect_ModuleVtable_6196D8);
    dirtyrect_Share_6A5F78->RegisterService_50BB16(DEBUG_SWE_DIRTYRECT_DEBUG_61970C,
                                                   &dirtyrect_DebugVtable_6196E8);
    return 0;
}

int __cdecl dirtyrect_Shutdown_502F21(void)
{
    dirtyrect_Share_6A5F78->UnregisterService_50BBDE(DEBUG_SWE_DIRTYRECT_DEBUG_619728);
    return dirtyrect_Share_6A5F78->UnregisterService_50BBDE(LECMODULE_SWE_DIRTYRECT_619744);
}

int __cdecl dirtyrect_Startup_502F47(void)
{
    dirtyrect_RectCount_6A62B4 = 0;
    dirtyrect_VirthercService_6A5F7C = (struct virtherc_vtable *)
        dirtyrect_Share_6A5F78->GetService_50BC78(VIRTHERC_DUMP_RECTS_61975C, dirtyrect_Config_6A62B0);
    return 0;
}

int __cdecl dirtyrect_Cleanup_502F74(void)
{
    if (dirtyrect_VirthercService_6A5F7C)
        return dirtyrect_Share_6A5F78->ReleaseService_50BDBD(dirtyrect_VirthercService_6A5F7C);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Rect list.                                                         */
/* ------------------------------------------------------------------ */

void __cdecl dirtyrect_FlushAndDump_502F94(void)
{
    int consoleHeight;
    int consoleWidth;
    int i;

    if (dirtyrect_VirthercService_6A5F7C && (dirtyrect_VerboseLevel_6A62B8 & 0xC0000000) != 0) {
        consoleHeight = dirtyrect_VirthercService_6A5F7C->GetHeight_5B8C13();
        consoleWidth = dirtyrect_VirthercService_6A5F7C->GetWidth_5B8C20();
        dirtyrect_VirthercService_6A5F7C->DrawBox_5B8BE8(0, 0, consoleWidth, consoleHeight, ' ');
        dirtyrect_VirthercService_6A5F7C->SetCursor_5B89A6(0, 0);
        dirtyrect_VirthercService_6A5F7C->Printf_5B8A7E(DIRTY_RECTANGLES_619770);
        for (i = 0; i < dirtyrect_RectCount_6A62B4; ++i)
            insane_VirtHerc_708618->Printf_5B8A7E(D_D_D_D_619784,
                                                  dirtyrect_Rects_6A5F80[i].x,
                                                  dirtyrect_Rects_6A5F80[i].y,
                                                  dirtyrect_Rects_6A5F80[i].width,
                                                  dirtyrect_Rects_6A5F80[i].height);
    }
    dirtyrect_RectCount_6A62B4 = 0;
}

void __cdecl dirtyrect_AddRect_50306E(int x, int y, int width, int height)
{
    struct rect_xywh rect;

    rect.x = x;
    rect.y = y;
    rect.width = width;
    rect.height = height;
    dirtyrect_AddRectMerge_50309C(&rect);
}

void __cdecl dirtyrect_AddRectMerge_50309C(struct rect_xywh *rect)
{
    struct rect_xywh overlap;
    int i;
    int j;
    int mergedIndex;

    if (rect->width > 0 && rect->height > 0) {
        for (i = dirtyrect_RectCount_6A62B4 - 1; ; --i) {
            if (i < 0) {
                if (dirtyrect_RectCount_6A62B4 >= DIRTYRECT_MAX)
                    rect_UnionRect_5506F0(dirtyrect_Rects_6A5F80, dirtyrect_Rects_6A5F80, rect);
                else
                    dirtyrect_Rects_6A5F80[dirtyrect_RectCount_6A62B4++] = *rect;
                return;
            }
            if (!rect_IntersectRect_5507E3(&overlap, rect, &dirtyrect_Rects_6A5F80[i]))
                break;
        }
        mergedIndex = i;
        rect_UnionRect_5506F0(&dirtyrect_Rects_6A5F80[i], &dirtyrect_Rects_6A5F80[i], rect);
        for (j = dirtyrect_RectCount_6A62B4 - 1; j >= 0; --j) {
            if (j != mergedIndex
                && !rect_IntersectRect_5507E3(&overlap, &dirtyrect_Rects_6A5F80[mergedIndex],
                                              &dirtyrect_Rects_6A5F80[j])) {
                rect_UnionRect_5506F0(&dirtyrect_Rects_6A5F80[j], &dirtyrect_Rects_6A5F80[j],
                                      &dirtyrect_Rects_6A5F80[mergedIndex]);
                memmove(&dirtyrect_Rects_6A5F80[mergedIndex],
                        &dirtyrect_Rects_6A5F80[mergedIndex + 1],
                        16 * (dirtyrect_RectCount_6A62B4 - mergedIndex - 1));
                if (j <= mergedIndex)
                    mergedIndex = j;
                else
                    mergedIndex = j - 1;
                j = --dirtyrect_RectCount_6A62B4;
            }
        }
    }
}

int __cdecl dirtyrect_GetCount_50327E(void)
{
    return dirtyrect_RectCount_6A62B4;
}

struct rect_xywh *__cdecl dirtyrect_GetRect_503288(int index)
{
    if (index < 0 || index >= dirtyrect_RectCount_6A62B4)
        lec_LogMessage_550950("%s, line %d: Error, invalid index", DIRTY_C_619798, 243);
    return &dirtyrect_Rects_6A5F80[index];
}

/* ------------------------------------------------------------------ */
/*  DEBUG interface slots.                                             */
/* ------------------------------------------------------------------ */

char *__cdecl dirtyrect_DebugGetInfo_5032C0(int query)
{
    switch (query) {
        case 0:
            return DIRTY_RECTANGLES_6197E4;
        case 1:
            return SWEET_DIRTY_RECTANGLE_SYSTEM_6197F8;
        case 2:
            return THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_SWEET_DIRTY_RECTANGLES_MODULE_619818;
    }
    return dirtyrect_EmptyString_6A62BC;
}

int __cdecl dirtyrect_DebugSetVerbose_5032FC(int level)
{
    dirtyrect_VerboseLevel_6A62B8 = level;
    return level;
}

int __cdecl dirtyrect_DebugGetVerbose_503309(void)
{
    return dirtyrect_VerboseLevel_6A62B8;
}
