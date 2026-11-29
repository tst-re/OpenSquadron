/**
 * @file script_lifecycle.c
 * @brief Module Init / Shutdown / Startup / ParseConfig + globals
 *        + InitGlobals / ClearGlobals + AllocState.
 *
 * Original source file: CODE.C
 */

#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "lecshare/types.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name + log-message string literals.                        */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_CLAMI_SCRIPT_632D68[] = "LECMODULE=insane_clami_script";
static char LECMODULE_INSANE_CLAMI_SCRIPT_632DE8[] = "LECMODULE=insane_clami_script";
char        SCRIPT_INSANE_CLAMI_632D88[]            = "SCRIPT=insane_clami";
char        SCRIPT_INSANE_CLAMI_632DD4[]            = "SCRIPT=insane_clami";
static char DEBUG_INSANE_CLAMI_DEBUG_632D9C[]       = "DEBUG=insane_clami_debug";
static char DEBUG_INSANE_CLAMI_DEBUG_632DB8[]       = "DEBUG=insane_clami_debug";

/* Startup-side service names. */
static char MEMORY_WORKSPACE_632E08[]                  = "MEMORY.workspace";
static char FILE_IO_632E1C[]                           = "FILE.io";
static char SYMTABLE_VARIABLES_632E24[]                = "SYMTABLE.variables";
static char VIRTHERC_DEBUG_632E38[]                    = "VIRTHERC.debug";
static char SCRIPT_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_632E48[] =
    "Script Module: Cannot allocate memory services.";
static char SCRIPT_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_632E78[] =
    "Script Module: Cannot allocate file services.";
static char SCRIPT_MODULE_CANNOT_ALLOCATE_SYMTABLE_SERVICES_632EA8[] =
    "Script Module: Cannot allocate symtable services.";

/* AllocState allocation tags. */
static char CODE_C_632EDC[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_632F00[] = "F:\\btm\\insane\\source\\clami\\Code.c";

/* code_block array + capacity (allocated by AllocState). */
struct script_code_block *script_CodeBlocks_6B4920;
int                       script_CodeBlockCount_632D48 = 100;

/* ------------------------------------------------------------------ */
/*  Defaults: 1-entry builtin func table + 2-entry const table.        */
/* ------------------------------------------------------------------ */

struct script_builtin_func script_BuiltinFuncs_632C90[2] = {
    { "sleep", (void *)&script_Sleep_512F00, 0, 1, 0, 0 },
    { NULL,    NULL,                          0, 0, 0, 0 }
};

struct script_builtin_const script_BuiltinConsts_632CC0[3] = {
    { "TRUE",  1 },
    { "FALSE", 0 },
    { NULL,    0 }
};

struct script_builtin_func  *script_BuiltinFuncsPtr_632CD8  = &script_BuiltinFuncs_632C90[0];
struct script_builtin_const *script_BuiltinConstsPtr_632CDC = &script_BuiltinConsts_632CC0[0];

int script_StringCapacity_632D44 = 100;
int script_AutoCompile_632D4C    = 1;

/* ------------------------------------------------------------------ */
/*  28-keyword lexer table.                                             */
/* ------------------------------------------------------------------ */

struct script_keyword_entry script_KeywordTable_633B20[28] = {
    { "for",      3 },
    { "if",       2 },
    { "while",    5 },
    { "break",    5 },
    { "continue", 8 },
    { "do",       2 },
    { "else",     4 },
    { "goto",     4 },
    { "return",   6 },
    { "static",   6 },
    { "public",   6 },
    { "unsigned", 8 },
    { "signed",   6 },
    { "char",     4 },
    { "uchar",    5 },
    { "short",    5 },
    { "ushort",   6 },
    { "long",     4 },
    { "ulong",    5 },
    { "int",      3 },
    { "uint",     4 },
    { "#define",  7 },
    { "string",   6 },
    { "pchar",    5 },
    { "pshort",   6 },
    { "plong",    5 },
    { "pint",     4 },
    { "#proc",    5 }
};

/* ------------------------------------------------------------------ */
/*  Globals (definitions for the script_internal.h externs).            */
/* ------------------------------------------------------------------ */

struct lec_share                *script_Share_6B4830;
void                            *script_Config_6B4910;
struct memory_buffers_vtable    *script_MemoryService_6B4820;
struct stdfile_file_vtable      *script_FileService_6B4828;
struct insane_symtable_vtable   *script_SymtableService_6B4918;
struct virtherc_vtable          *script_VirthercService_6B4908;
int                              script_DefaultCapacity1_6B490C;
int                              script_DefaultCapacity2_6B4824;
struct script_builtin_func      *script_BuiltinFuncsActive_6B4834;
int                              script_BuiltinFuncCount_6B4904;
struct script_builtin_const     *script_BuiltinConstsActive_6B482C;
int                              script_BuiltinConstCount_6B4914;
struct insane_symtable_vtable   *script_SymtablePtr_6B4970;
struct script_builtin_func      *script_FuncsPtr_6B4958;
int                              script_FuncCount_6B4978;
struct script_builtin_const     *script_ConstsPtr_6B495C;
int                              script_ConstCount_6B497C;
char                            *script_CompileOutputBase_6B4960;
int                             *script_CompileOutputPtr_6B4964;
int                              script_CompileOutputLimit_6B4968;
int                              script_IsCompiling_6B4974;
struct script_code_entry       **script_CodeEntries_6B491C;
int                              script_DebugFlags_6B4924;
char                             script_dbg_EmptyString_6B4930[4] = { 0, 0, 0, 0 };
char                             script_LineBuffer_6B4838[200];

/* ------------------------------------------------------------------ */
/*  Module + service vtables                                           */
/* ------------------------------------------------------------------ */

struct lec_module_vtable script_ModuleVtable_632CE0 = {
    &script_InitClamiScriptModule_50DB50,
    &script_Shutdown_50DC94,
    &script_Startup_50DCCB,
    &script_Cleanup_50DDC0
};

struct insane_script_vtable script_ScriptVtable_632CF0 = {
    &script_Reset_50DFEF,
    &script_LoadCode_50F421,
    &script_ReleaseString_50FE7E,
    &script_Save_50E82E,
    &script_Load_50EED9,
    &script_LoadFromText_50E0B5,
    &script_SaveToText_50E643,
    &script_GetSource_51002C,
    &script_IsRunning_510F79,
    &script_Execute_510881,
    &script_StopThread_510913,
    &script_IsParamRunning_510FDB,
    &script_Tick_510C8E,
    &script_GetBuiltinFuncCount_511041,
    &script_GetBuiltinFunc_511055,
    &script_GetBuiltinConstCount_51104B,
    &script_GetBuiltinConst_511068
};

struct script_debug_vtable script_DebugVtable_632D38 = {
    &script_dbg_GetInfo_511679,
    &script_dbg_SetFlags_5116B5,
    &script_dbg_GetFlags_5116C2
};

/* ------------------------------------------------------------------ */
/*  Module Init                                                         */
/* ------------------------------------------------------------------ */

int __cdecl script_InitClamiScriptModule_50DB50(struct lec_share *share, void *param)
{
    script_Share_6B4830 = share;
    script_Config_6B4910 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_CLAMI_SCRIPT_632D68,
                                  (void *)&script_ModuleVtable_632CE0);
    script_Share_6B4830->RegisterService_50BB16(SCRIPT_INSANE_CLAMI_632D88,
                                                (void *)&script_ScriptVtable_632CF0);
    script_Share_6B4830->RegisterService_50BB16(DEBUG_INSANE_CLAMI_DEBUG_632D9C,
                                                (void *)&script_DebugVtable_632D38);
    script_DefaultCapacity1_6B490C = 40;
    script_DefaultCapacity2_6B4824 = 40;
    script_BuiltinFuncsPtr_632CD8  = script_BuiltinFuncs_632C90;
    script_BuiltinConstsPtr_632CDC = script_BuiltinConsts_632CC0;
    return 0;
}

int script_ParseConfig_50DBCE(int key, ...)
{
    va_list ap;
    int     k;
    int     value;

    va_start(ap, key);
    k = key;
    for (;;) {
        if (!k) {
            va_end(ap);
            return 0;
        }
        switch (k) {
            case 1:
                value = va_arg(ap, int);
                script_DefaultCapacity1_6B490C = value;
                break;
            case 2:
                value = va_arg(ap, int);
                script_DefaultCapacity2_6B4824 = value;
                break;
            case 3:
                value = va_arg(ap, int);
                script_BuiltinFuncsPtr_632CD8 = (struct script_builtin_func *)(intptr_t)value;
                break;
            case 4:
                value = va_arg(ap, int);
                script_BuiltinConstsPtr_632CDC = (struct script_builtin_const *)(intptr_t)value;
                break;
            default:
                va_end(ap);
                return -1;
        }
        k = va_arg(ap, int);
    }
}

/* ------------------------------------------------------------------ */
/*  Globals init / clear                                               */
/* ------------------------------------------------------------------ */

int __cdecl script_InitGlobals_512F20(struct script_builtin_func *funcsPtr,
                                       int funcCount,
                                       struct script_builtin_const *constsPtr,
                                       int constCount,
                                       struct insane_symtable_vtable *symtableVtable)
{
    script_SymtablePtr_6B4970 = symtableVtable;
    script_FuncsPtr_6B4958    = funcsPtr;
    script_FuncCount_6B4978   = funcCount;
    script_ConstsPtr_6B495C   = constsPtr;
    script_ConstCount_6B497C  = constCount;
    return 0;
}

void __cdecl script_ClearGlobals_512F52(void)
{
    /* empty in the original */
}

/* ------------------------------------------------------------------ */
/*  Module Shutdown / Startup / AllocState                             */
/* ------------------------------------------------------------------ */

int __cdecl script_Shutdown_50DC94(void)
{
    script_Share_6B4830->UnregisterService_50BBDE(DEBUG_INSANE_CLAMI_DEBUG_632DB8);
    script_Share_6B4830->UnregisterService_50BBDE(SCRIPT_INSANE_CLAMI_632DD4);
    return script_Share_6B4830->UnregisterService_50BBDE(LECMODULE_INSANE_CLAMI_SCRIPT_632DE8);
}

int __cdecl script_Startup_50DCCB(void)
{
    script_MemoryService_6B4820 = (struct memory_buffers_vtable *)
        script_Share_6B4830->GetService_50BC78(MEMORY_WORKSPACE_632E08, script_Config_6B4910);
    script_FileService_6B4828 = (struct stdfile_file_vtable *)
        script_Share_6B4830->GetService_50BC78(FILE_IO_632E1C, script_Config_6B4910);
    script_SymtableService_6B4918 = (struct insane_symtable_vtable *)
        script_Share_6B4830->GetService_50BC78(SYMTABLE_VARIABLES_632E24, script_Config_6B4910);
    script_VirthercService_6B4908 = (struct virtherc_vtable *)
        script_Share_6B4830->GetService_50BC78(VIRTHERC_DEBUG_632E38, script_Config_6B4910);

    if (script_MemoryService_6B4820) {
        if (script_FileService_6B4828) {
            if (script_SymtableService_6B4918) {
                return script_AllocState_50DE1C(
                    script_DefaultCapacity1_6B490C,
                    script_DefaultCapacity2_6B4824,
                    script_BuiltinFuncsPtr_632CD8,
                    script_BuiltinConstsPtr_632CDC);
            } else {
                script_Share_6B4830->Printf_50C66C(
                    SCRIPT_MODULE_CANNOT_ALLOCATE_SYMTABLE_SERVICES_632EA8);
                return -1;
            }
        } else {
            script_Share_6B4830->Printf_50C66C(
                SCRIPT_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_632E78);
            return -1;
        }
    } else {
        script_Share_6B4830->Printf_50C66C(
            SCRIPT_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_632E48);
        return -1;
    }
}

int __cdecl script_AllocState_50DE1C(int stringCapacity,
                                      int codeBlockCapacity,
                                      struct script_builtin_func *builtinFuncs,
                                      struct script_builtin_const *builtinConsts)
{
    int inited;

    for (script_BuiltinFuncCount_6B4904 = 0;
         builtinFuncs[script_BuiltinFuncCount_6B4904].name;
         ++script_BuiltinFuncCount_6B4904)
    {
        ;
    }
    for (script_BuiltinConstCount_6B4914 = 0;
         builtinConsts[script_BuiltinConstCount_6B4914].name;
         ++script_BuiltinConstCount_6B4914)
    {
        ;
    }
    script_BuiltinFuncsActive_6B4834  = builtinFuncs;
    script_BuiltinConstsActive_6B482C = builtinConsts;
    script_StringCapacity_632D44      = stringCapacity;
    script_CodeBlockCount_632D48      = codeBlockCapacity;

    script_CodeEntries_6B491C = (struct script_code_entry **)script_MemoryService_6B4820->Alloc_55032D(
        4 * stringCapacity, CODE_C_632EDC, 373);
    inited = (script_CodeEntries_6B491C != 0) - 1;
    if (script_CodeEntries_6B491C == 0) {
        return inited;
    }
    memset(script_CodeEntries_6B491C, 0, (size_t)(4 * script_StringCapacity_632D44));

    script_CodeBlocks_6B4920 = (struct script_code_block *)
        script_MemoryService_6B4820->Alloc_55032D(
            21700 * script_CodeBlockCount_632D48, CODE_C_632F00, 376);
    inited = (script_CodeBlocks_6B4920 != 0) - 1;
    if (script_CodeBlocks_6B4920 == 0) {
        return inited;
    }
    memset(script_CodeBlocks_6B4920, 0,
           (size_t)(21700 * script_CodeBlockCount_632D48));

    inited = script_InitGlobals_512F20(builtinFuncs,
                                        script_BuiltinFuncCount_6B4904,
                                        builtinConsts,
                                        script_BuiltinConstCount_6B4914,
                                        script_SymtableService_6B4918);
    if (inited == 0) {
        return 0;
    }
    return inited;
}
