/**
 * @file resource.c
 * @brief INSANE resource module -- registrar, lifecycle, and the
 *        whole-file Load/Free service slots.
 *
 * Faithful 1:1 port of RESOURCE.C
 * (F:\\btm\\INSANE\\source\\RESOURCE\\Resource.c).
 *
 * All six functions are REAL ports -- the lifecycle siblings drive the
 * lec_share registry, and Load/Free call through the already-ported
 * MEMORY (memory_buffers_vtable) and FILE.io (insane_filio_vtable)
 * service vtables.
 *
 * Service-name strings are reproduced verbatim from the binary
 * (.rdata constants). They are register-side service names, so they live
 * in writable static char[] storage -- lecshare strips whitespace from
 * the name in place.
 */

#include "resource/resource.h"

#include <lecshare/types.h>          /* lec_share, lec_module_vtable */
#include <insane/memory.h>           /* memory_buffers_vtable */
#include <insane/filio.h>            /* insane_filio_vtable */

/* ------------------------------------------------------------------ */
/*  Service-name / log-string constants (binary .rdata; see data.c).   */
/*  Register-side names use writable storage; read-only log/path        */
/*  strings stay const.                                                 */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_RESOURCE_6394E0[] = "LECMODULE=insane_resource";
static char RESOURCE_INSANE_6394FC[]           = "RESOURCE=insane";
static char RESOURCE_INSANE_63950C[]           = "RESOURCE=insane";
static char LECMODULE_INSANE_RESOURCE_63951C[] = "LECMODULE=insane_resource";
static char MEMORY_WORKSPACE_639538[]          = "MEMORY.workspace";
static char FILE_IO_63954C[]                   = "FILE.io";

static const char RESOURCE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_639554[] =
    "Resource Module: Cannot allocate memory services.";
static const char RESOURCE_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_639588[] =
    "Resource Module: Cannot allocate file services.";
static char       RB_6395B8[]                  = "rb";
static const char RESOURCE_C_6395BC[] =
    "F:\\btm\\INSANE\\source\\RESOURCE\\Resource.c";
static const char RESOURCE_C_6395E8[] =
    "F:\\btm\\INSANE\\source\\RESOURCE\\Resource.c";

/* ------------------------------------------------------------------ */
/*  Module-private globals (BSS, NULL-init).                           */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *resource_MemoryService_6CF640;
struct insane_filio_vtable   *resource_FileService_6CF644;
struct lec_share             *resource_Share_6CF648;
void                         *resource_Config_6CF64C;

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable resource_ModuleVtable_6394C8 =
{
    &resource_InitResourceModule_5513A0,
    &resource_Shutdown_5513E1,
    &resource_Startup_551407,
    &resource_Cleanup_551484
};

struct insane_resource_vtable resource_ResourceVtable_6394D8 =
{
    &resource_Load_5514AD,
    &resource_Free_551598
};

/* ------------------------------------------------------------------ */
/*  Function definitions.                                              */
/* ------------------------------------------------------------------ */

/* Original: resource_InitResourceModule_5513A0 (RESOURCE.C @ 0x5513A0) */
int __cdecl resource_InitResourceModule_5513A0(struct lec_share *share, void *param)
{
    resource_Share_6CF648 = share;
    resource_Config_6CF64C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_RESOURCE_6394E0, &resource_ModuleVtable_6394C8);
    resource_Share_6CF648->RegisterService_50BB16(RESOURCE_INSANE_6394FC, &resource_ResourceVtable_6394D8);
    return 0;
}

/* Original: resource_Shutdown_5513E1 (RESOURCE.C @ 0x5513E1) */
int resource_Shutdown_5513E1(void)
{
    resource_Share_6CF648->UnregisterService_50BBDE(RESOURCE_INSANE_63950C);
    return resource_Share_6CF648->UnregisterService_50BBDE(LECMODULE_INSANE_RESOURCE_63951C);
}

/* Original: resource_Startup_551407 (RESOURCE.C @ 0x551407) */
int resource_Startup_551407(void)
{
    resource_MemoryService_6CF640 = (struct memory_buffers_vtable *)resource_Share_6CF648->GetService_50BC78(
                                        MEMORY_WORKSPACE_639538,
                                        resource_Config_6CF64C);
    resource_FileService_6CF644 = (struct insane_filio_vtable *)resource_Share_6CF648->GetService_50BC78(
                                        FILE_IO_63954C,
                                        resource_Config_6CF64C);
    if ( resource_MemoryService_6CF640 )
    {
        if ( resource_FileService_6CF644 )
        {
            return 0;
        }
        else
        {
            resource_Share_6CF648->Printf_50C66C(RESOURCE_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_639588);
            return -1;
        }
    }
    else
    {
        resource_Share_6CF648->Printf_50C66C(RESOURCE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_639554);
        return -1;
    }
}

/* Original: resource_Cleanup_551484 (RESOURCE.C @ 0x551484) */
int resource_Cleanup_551484(void)
{
    resource_Share_6CF648->ReleaseService_50BDBD(resource_MemoryService_6CF640);
    return resource_Share_6CF648->ReleaseService_50BDBD(resource_FileService_6CF644);
}

/* Original: resource_Load_5514AD (RESOURCE.C @ 0x5514AD) */
int __cdecl resource_Load_5514AD(void **outData, int *outSize, const char *path)
{
    void *v4; /* file handle */
    int   v5; /* file size */

    v4 = resource_FileService_6CF644->Open((char *)path, RB_6395B8);
    if ( !v4 )
        return -103;
    resource_FileService_6CF644->Seek(v4, 0, 2);
    v5 = resource_FileService_6CF644->Tell(v4);
    if ( outSize )
        *outSize = v5;
    *outData = resource_MemoryService_6CF640->Alloc_55032D(v5, RESOURCE_C_6395BC, 136);
    if ( *outData != 0 )
    {
        resource_FileService_6CF644->Seek(v4, 0, 0);
        resource_FileService_6CF644->Read(v4, *outData, v5);
        resource_FileService_6CF644->Close(v4);
        return 0;
    }
    else
    {
        resource_FileService_6CF644->Close(v4);
        return -101;
    }
}

/* Original: resource_Free_551598 (RESOURCE.C @ 0x551598) */
int *__cdecl resource_Free_551598(void **dataPtr)
{
    int *result;

    result = (int *)dataPtr;
    if ( *dataPtr )
    {
        resource_MemoryService_6CF640->Free_550477(*dataPtr, RESOURCE_C_6395E8, 158);
        result = (int *)*dataPtr;
    }
    *dataPtr = 0;
    return result;
}
