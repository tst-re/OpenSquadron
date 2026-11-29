/**
 * @file sobj_module.c
 * @brief swe_object module registration and its LECMODULE lifecycle vtable.
 *
 * Service-name strings use writable char[] storage (lecshare edits names in
 * place).
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include "swe/sobj.h"

#include <lecshare/types.h>

/* ------------------------------------------------------------------ */
/*  Service-name constants                                             */
/* ------------------------------------------------------------------ */

static char LECMODULE_SWE_OBJECT_60E314[] = "LECMODULE=swe_object";
static char LECMODULE_SWE_OBJECT_60E32C[] = "LECMODULE=swe_object";

/* ------------------------------------------------------------------ */
/*  Module globals                                                     */
/* ------------------------------------------------------------------ */

struct lec_share *sobj_Share_6596E4;
void             *sobj_Config_659838;

struct lec_module_vtable sobj_ModuleVtable_60E298 =
{
    &sobj_Init_4EC790,
    &sobj_Shutdown_4EC7BD,
    &sobj_Startup_4EC7D2,
    &sobj_Cleanup_4EC7DC
};

//----- (004EC790) --------------------------------------------------------
int __cdecl sobj_Init_4EC790(struct lec_share *share, void *params)
{
    sobj_Share_6596E4 = share;
    sobj_Config_659838 = params;
    share->RegisterService_50BB16(LECMODULE_SWE_OBJECT_60E314, &sobj_ModuleVtable_60E298);
    return 0;
}

//----- (004EC7BD) --------------------------------------------------------
int __cdecl sobj_Shutdown_4EC7BD(void)
{
    return sobj_Share_6596E4->UnregisterService_50BBDE(LECMODULE_SWE_OBJECT_60E32C);
}

//----- (004EC7D2) --------------------------------------------------------
int __cdecl sobj_Startup_4EC7D2(void)
{
    return sobj_InitObjects_4EC7E6();
}

//----- (004EC7DC) --------------------------------------------------------
void __cdecl sobj_Cleanup_4EC7DC(void)
{
    sobj_DestroyAllAndRelease_4EC973();
}
