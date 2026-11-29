/**
 * @file script_debug.c
 * @brief 3-slot DEBUG=insane_clami_debug service vtable bodies +
 *        builtin-table accessors + Sleep + the source-position helper.
 *
 * Original source file: CODE.C
 */

#include <stddef.h>

#include "script/types.h"
#include "script/service.h"

#include "internal/script_internal.h"

/* String literals used by the DEBUG vtable. */
static char CLAMI_6335A4[]                                                = "Clami";
static char CLAMI_SCRIPT_DEBUG_6335AC[]                                   = "Clami Script Debug.";
static char THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_CLAMI_SCRIPTING_MODULE_6335C0[] =
    "This is the debugging interface for the Clami Scripting module.";

char *__cdecl script_dbg_GetInfo_511679(int query)
{
    switch (query) {
        case 0: return CLAMI_6335A4;
        case 1: return CLAMI_SCRIPT_DEBUG_6335AC;
        case 2: return THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_CLAMI_SCRIPTING_MODULE_6335C0;
        default: break;
    }
    return script_dbg_EmptyString_6B4930;
}

int __cdecl script_dbg_SetFlags_5116B5(int flags)
{
    script_DebugFlags_6B4924 = flags;
    return flags;
}

int __cdecl script_dbg_GetFlags_5116C2(void)
{
    return script_DebugFlags_6B4924;
}

/* ------------------------------------------------------------------ */
/*  Builtin-table accessors (4 vtable slots).                          */
/* ------------------------------------------------------------------ */

int __cdecl script_GetBuiltinFuncCount_511041(void)
{
    return script_BuiltinFuncCount_6B4904;
}

int __cdecl script_GetBuiltinConstCount_51104B(void)
{
    return script_BuiltinConstCount_6B4914;
}

struct script_builtin_func *__cdecl script_GetBuiltinFunc_511055(int index)
{
    return &script_BuiltinFuncsActive_6B4834[index];
}

struct script_builtin_const *__cdecl script_GetBuiltinConst_511068(int index)
{
    return &script_BuiltinConstsActive_6B482C[index];
}

/* ------------------------------------------------------------------ */
/*  Sleep builtin support.                                              */
/* ------------------------------------------------------------------ */

int __cdecl script_Sleep_512F00(struct swe_tick_context **threadCtx)
{
    *(int *)((char *)threadCtx + 8) = 1;
    return 0;
}

int __cdecl script_PosToLineCol_5113CE(int stringId, int *outCol, int *outLine, char *pos)
{
    char  v7;
    char  v8;
    int   v9;
    int   v10;
    char *v5;
    char *v6;

    v7  = 13;
    v9  = 0;
    v10 = 0;

    v5 = script_CodeEntries_6B491C[stringId - 1]->code;
    v6 = v5 + script_CodeEntries_6B491C[stringId - 1]->codeCapacity;

    if (pos < v6) {
        v6 = pos;
    }
    while (v5 <= v6) {
        v8 = v7;
        v7 = *v5++;
        ++v10;
        if (v8 == 10) {
            ++v9;
            v10 = 0;
        }
    }
    if (outLine) {
        *outLine = v9;
    }
    if (outCol) {
        *outCol = v10;
    }
    return v9;
}
