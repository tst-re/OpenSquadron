/**
 * @file smapn_module.c
 * @brief swe_mapnode module registrar, LECMODULE lifecycle and the two SCROBJECT
 *        type-driver vtables (mapnode_node = "Map Node", mapnode_map = "Nav Map").
 *
 * The driver slot bodies and their FormDialog control tables live in
 * smapn_node.c (Map Node) and smapn_map.c (Nav Map); this file owns the
 * registrar, the two Query slots, the lifecycle (Init / Shutdown / Startup /
 * Cleanup) and the module-private track lists, counters and editor globals.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\O_map.c
 */

#include "smapn/module.h"
#include "smapn_internal.h"

#include "list/list.h"           /* list_head, list_Init_550A90 */
#include "swe/sobj.h"            /* struct scrobject_vtable, sobj_instance */
#include "lecshare/types.h"      /* struct lec_share */

/* ------------------------------------------------------------------ */
/*  Service-name constants (.rdata 0x6130EC..0x613164).                */
/* ------------------------------------------------------------------ */

static char LECMODULE_SWE_MAPNODE_6130EC[]  = "LECMODULE=swe_mapnode";
static char SCROBJECT_MAPNODE_NODE_613104[] = "SCROBJECT=mapnode_node";
static char SCROBJECT_MAPNODE_MAP_61311C[]  = "SCROBJECT=mapnode_map";
static char SCROBJECT_MAPNODE_MAP_613134[]  = "SCROBJECT=mapnode_map";
static char SCROBJECT_MAPNODE_NODE_61314C[] = "SCROBJECT=mapnode_node";
static char LECMODULE_SWE_MAPNODE_613164[]  = "LECMODULE=swe_mapnode";

/* ------------------------------------------------------------------ */
/*  Module-private globals (shared with smapn_node.c / smapn_map.c).   */
/* ------------------------------------------------------------------ */

struct lec_share *smapn_Share_66C544;
void             *smapn_Config_66C548;

struct list_head smapn_TrackList1_66C530;  /* Map Node instances */
struct list_head smapn_TrackList2_66C550;  /* Nav Map instances  */
int smapn_NodeInstanceCount_66C564;
int smapn_MapInstanceCount_66C330;

/* Defaults for NodeCreate, written back by NodeEditProperties. */
int smapn_TextAlignMode_66C6A0;
int smapn_DefaultLabelOffsetX_66C6A4;
int smapn_DefaultLabelOffsetY_66C6A8;

/* ReloadMapView re-entrancy guard (the overlay load creates new nodes). */
int smapn_LoadingGuard_66C6AC;

/* Edge-detection state of the Map Node label nudge keys (NodeInterpolate). */
int smapn_PrevKeyState_66AFA0;

/* Line buffer of NodeLoad (0x66C338..0x66C52F). */
char smapn_LineBuffer_66C338[504];

/* ------------------------------------------------------------------ */
/*  Query strings (.rdata 0x613180.. / 0x613488..).                    */
/* ------------------------------------------------------------------ */

static char MAP_NODE_613180[]   = "Map Node";
static char MAP_NODE_SCREEN_OBJECT_SHORT_DESCRIPTION_61318C[] = "Map Node Screen Object (Short description)";
static char MAP_NODE_SCREEN_OBJECT_LONG_DESCRIPTION_6131B8[]  = "Map Node Screen Object (Long description)";
static char MPND_6131E4[]       = "MPND";
static char MAP_NODE_6131EC[]   = "Map Node";
static char smapn_aN_NodeChar[] = "n";
static char smapn_str_Empty_66C6B0[] = "";

static char NAV_MAP_613488[]    = "Nav Map";
static char NAV_MAP_SCREEN_OBJECT_SHORT_DESCRIPTION_613490[] = "Nav Map Screen Object (Short description)";
static char NAV_MAP_SCREEN_OBJECT_LONG_DESCRIPTION_6134BC[]  = "Nav Map Screen Object (Long description)";
static char NVMP_6134E8[]       = "NVMP";
static char NAV_MAP_6134F0[]    = "Nav Map";
static char smapn_aM_MapChar[]  = "m";
static char smapn_str_Empty2_66C6B4[] = "";

/** @brief Map Node object slot +0x00 (Query). */
static char *__cdecl smapn_NodeQuery_4F5C77(int cmd)
{
    char *result;

    switch (cmd) {
        case 0:  result = MAP_NODE_613180; break;
        case 1:  result = MAP_NODE_SCREEN_OBJECT_SHORT_DESCRIPTION_61318C; break;
        case 2:  result = MAP_NODE_SCREEN_OBJECT_LONG_DESCRIPTION_6131B8; break;
        case 3:  result = MPND_6131E4; break;
        case 4:  result = MAP_NODE_6131EC; break;
        case 5:  result = smapn_aN_NodeChar; break;
        default: result = smapn_str_Empty_66C6B0; break;
    }
    return result;
}

/** @brief Nav Map object slot +0x00 (Query). */
static char *__cdecl smapn_MapQuery_4F7665(int cmd)
{
    char *result;

    switch (cmd) {
        case 0:  result = NAV_MAP_613488; break;
        case 1:  result = NAV_MAP_SCREEN_OBJECT_SHORT_DESCRIPTION_613490; break;
        case 2:  result = NAV_MAP_SCREEN_OBJECT_LONG_DESCRIPTION_6134BC; break;
        case 3:  result = NVMP_6134E8; break;
        case 4:  result = NAV_MAP_6134F0; break;
        case 5:  result = smapn_aM_MapChar; break;
        default: result = smapn_str_Empty2_66C6B4; break;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable smapn_ModuleVtable_612FD0 = {
    &smapn_Init_4F5BB0,
    &smapn_Shutdown_4F5C06,
    &smapn_Startup_4F5C3D,
    &smapn_Cleanup_4F5C72,
};

/* Casts: the slots take struct sobj_instance, the bodies this driver's own
 * instance type; the empty bodies read none of the arguments the slot passes
 * and the PostLoad bodies return their argument (EAX residue of a void slot).
 * Arguments are cdecl stack arguments, so the calls are unchanged. */
struct scrobject_vtable smapn_NodeVtable_612FE0 = {
    &smapn_NodeQuery_4F5C77,
    (int (__cdecl *)(void **))&smapn_NodeCreate_4F5CDC,
    (int (__cdecl *)(void **))&smapn_NodeDestroy_4F5E11,
    (int (__cdecl *)(void *, struct sobj_instance *))&smapn_NodeLoad_4F5EAB,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&smapn_NodeSave_4F6080,
    &smapn_NodeObjCleanup_4F6239,
    &smapn_NodeFinalize_4F623E,
    (void (__cdecl *)(struct sobj_instance *))&smapn_NodePostLoad_4F6243,
    (int (__cdecl *)(struct sobj_instance *, int))&smapn_NodeRefresh_4F6251,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&smapn_NodeInterpolate_4F665C,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&smapn_NodeRender_4F6B3B,
    (int (__cdecl *)(struct sobj_instance *))&smapn_NodeModify_4F6D29,
    (int (__cdecl *)(struct sobj_instance *))&smapn_NodeEditProperties_4F6E9C,
    (int (__cdecl *)(struct sobj_instance *))&smapn_NodeImportFile_4F7638,
    (void (__cdecl *)(struct sobj_instance *))&smapn_NodeExport_4F763D,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&smapn_NodeDragOverride_4F7642,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&smapn_NodeOnClick_4F7650,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&smapn_NodeSetProperty_4F7657,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&smapn_NodeGetProperty_4F765E,
};

/* Casts: as for smapn_NodeVtable_612FE0. Slot +0x34 (ImportFile) is
 * smapn_MapBrowseFile_4F9A87, which takes the instance like every ImportFile. */
struct scrobject_vtable smapn_MapVtable_613030 = {
    &smapn_MapQuery_4F7665,
    (int (__cdecl *)(void **))&smapn_MapCreate_4F76CA,
    (int (__cdecl *)(void **))&smapn_MapDestroy_4F7875,
    (int (__cdecl *)(void *, struct sobj_instance *))&smapn_MapLoad_4F797E,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&smapn_MapSave_4F7B6F,
    &smapn_MapObjCleanup_4F7CE4,
    &smapn_MapFinalize_4F7CE9,
    (void (__cdecl *)(struct sobj_instance *))&smapn_MapPostLoad_4F7CEE,
    (int (__cdecl *)(struct sobj_instance *, int))&smapn_MapRefresh_4F7CFC,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&smapn_MapInterpolate_4F803D,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&smapn_MapRender_4F82B7,
    (int (__cdecl *)(struct sobj_instance *))&smapn_MapModify_4F940E,
    (int (__cdecl *)(struct sobj_instance *))&smapn_MapEditProperties_4F9458,
    (int (__cdecl *)(struct sobj_instance *))&smapn_MapBrowseFile_4F9A87,
    (void (__cdecl *)(struct sobj_instance *))&smapn_MapExport_4F9AFE,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&smapn_MapDragOverride_4F9B03,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&smapn_MapOnClick_4F9B0A,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&smapn_MapSetProperty_4F9B11,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&smapn_MapGetProperty_4F9B18,
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl smapn_Init_4F5BB0(struct lec_share *share, void *config)
{
    smapn_Share_66C544 = share;
    smapn_Config_66C548 = config;
    share->RegisterService_50BB16(LECMODULE_SWE_MAPNODE_6130EC, &smapn_ModuleVtable_612FD0);
    smapn_Share_66C544->RegisterService_50BB16(SCROBJECT_MAPNODE_NODE_613104, &smapn_NodeVtable_612FE0);
    smapn_Share_66C544->RegisterService_50BB16(SCROBJECT_MAPNODE_MAP_61311C, &smapn_MapVtable_613030);
    return 0;
}

int __cdecl smapn_Shutdown_4F5C06(void)
{
    smapn_Share_66C544->UnregisterService_50BBDE(SCROBJECT_MAPNODE_MAP_613134);
    smapn_Share_66C544->UnregisterService_50BBDE(SCROBJECT_MAPNODE_NODE_61314C);
    return smapn_Share_66C544->UnregisterService_50BBDE(LECMODULE_SWE_MAPNODE_613164);
}

int __cdecl smapn_Startup_4F5C3D(void)
{
    list_Init_550A90(&smapn_TrackList1_66C530);
    list_Init_550A90(&smapn_TrackList2_66C550);
    smapn_NodeInstanceCount_66C564 = 0;
    smapn_MapInstanceCount_66C330 = 0;
    return 0;
}

void __cdecl smapn_Cleanup_4F5C72(void)
{
}
