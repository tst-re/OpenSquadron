/**
 * @file script_call.c
 * @brief The function-call machinery: CallBuiltin, SpawnUserFunc,
 *        CreateThread, CreateProc.
 *
 * @c CallBuiltin closes the cycle by going through @c SpawnUserFunc
 * (-> @c Compile -> @c CompileStep -> @c ExecuteStep -> back into
 * @c HandleControlFlow). @c CreateThread / @c CreateProc are
 * lower-depth members that don't recurse.
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lecshare/types.h"
#include "lecshare/log.h"
#include "insane/memory.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* String literals used by CallBuiltin / CreateThread. */
static char ERROR_CALLING_FUNCTION_S_633D28[] =
    "Error calling function '%s'";
static char SUB_6333B8[]                          = "SUB_";
static char CODE_HAS_NO_LINES_633490[]            = "Code has no lines";
static char MAXIMUM_THREAD_COUNT_EXCEEDED_6334A4[] =
    "Maximum thread count exceeded";

/* ------------------------------------------------------------------ */
/*  CreateProc -- materialises a #proc body as a child code-entry.     */
/* ------------------------------------------------------------------ */

/** @brief Creates a @c #proc from inline source code. */
int *__cdecl script_CreateProc_51027D(int parentScope,
                                       int childScope,
                                       int refScope,
                                       char *funcName,
                                       int nameLen,
                                       char *codeStart,
                                       char *codeEnd)
{
    int    Code_50F421;
    void **v9;
    char   Destination[200];
    int   *v11;

    (void)refScope;

    v9 = script_SymtableService_6B4918->VarFetchN_51294D(
        parentScope, funcName, 0, 0, (size_t)nameLen);
    v11 = (int *)script_SymtableService_6B4918->VarAllocN_5125EB(parentScope, funcName, SYMTABLE_TYPE_PROCEDURE, 4,
                                                                 (size_t)nameLen);
    if (v11 == (int *)v9) {
        script_ReleaseString_50FE7E(*v11);
    }
    if (!v11) {
        return 0;
    }
    strcpy(Destination, SUB_6333B8);
    strncpy(&Destination[4], funcName, (size_t)nameLen);
    Destination[nameLen + 4] = 0;
    Code_50F421 = script_LoadCode_50F421(
        codeStart, childScope, Destination, (int)(codeEnd - codeStart), 0);
    *v11 = Code_50F421;
    if (*v11) {
        return v11;
    }
    script_SymtableService_6B4918->VarFree_5128C2(v11);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  SpawnUserFunc -- spawns a child thread for a user-defined call.    */
/* ------------------------------------------------------------------ */

/** @brief Spawns a child thread for a user-defined function call. */
int __cdecl script_SpawnUserFunc_510367(int parentScope, int callerIdx,
                                         char *funcName, int nameLen)
{
    int   codeEndOffset;
    struct script_code_block *v6;
    int   i;
    int   Thread_510A49;
    struct script_code_block *v9;
    int   v10 = 0;
    int  *v11;

    v11 = (int *)script_SymtableService_6B4918->VarFetchN_51294D(
        parentScope, funcName, &v10, 0, (size_t)nameLen);
    if (!v11 || v10 != SYMTABLE_TYPE_PROCEDURE || !script_CodeEntries_6B491C[*v11 - 1])
    {
        return 0;
    }
    if (script_AutoCompile_632D4C && !script_CodeEntries_6B491C[*v11 - 1]->compiledStart) {
        script_Compile_510534(*v11, SCRIPT_STATE_PARAMETERS);
    }
    v9 = &script_CodeBlocks_6B4920[callerIdx - 1];
    if (script_CodeEntries_6B491C[*v11 - 1]->compiledStart) {
        codeEndOffset = script_CodeEntries_6B491C[*v11 - 1]->compiledEnd;
    } else {
        codeEndOffset = script_CodeEntries_6B491C[*v11 - 1]->codeCapacity;
    }
    Thread_510A49 = script_CreateThread_510A49(
        *v11,
        callerIdx,
        script_CodeEntries_6B491C[*v11 - 1]->compiledStart,
        codeEndOffset,
        v9->thread.param);
    v6 = &script_CodeBlocks_6B4920[Thread_510A49 - 1];
    for (i = 0; i < v9->thread.ctrl[v9->thread.frameStackPtr].argCount; ++i) {
        v6->thread.ctrl[0].args[i] = v9->thread.ctrl[v9->thread.frameStackPtr].args[i];
    }
    v6->thread.ctrl[0].argCount  =
        v9->thread.ctrl[v9->thread.frameStackPtr].argCount;
    v6->thread.ctrl[0].argReadIdx = 0;
    v6->thread.frames[0].state = SCRIPT_STATE_PARAMETERS;
    return Thread_510A49;
}

/* ------------------------------------------------------------------ */
/*  CreateThread -- allocates a code-block slot + initialises thread.  */
/* ------------------------------------------------------------------ */

/** @brief Allocates a fresh script execution thread.
 *  Original: CODE.C */
int __cdecl script_CreateThread_510A49(int stringId, int parentThread,
                                        int codeOffset, int codeEndOffset, int param)
{
    int i;
    struct script_code_block *v7;
    struct script_code_entry *entry;

    if ((uintptr_t)script_CodeEntries_6B491C[stringId - 1]
            + offsetof(struct script_code_entry, code) == 0)
    {
        script_Share_6B4830->Printf_50C66C(CODE_HAS_NO_LINES_633490);
        return 0;
    }

    for (i = 0;
         i < script_CodeBlockCount_632D48 && script_CodeBlocks_6B4920[i].stringId;
         ++i)
    {
        ;
    }
    if (i < script_CodeBlockCount_632D48) {
        v7 = &script_CodeBlocks_6B4920[i];
        if (parentThread) {
            v7->parentThread = parentThread;
            script_CodeBlocks_6B4920[parentThread - 1].prevBlock = i + 1;
        } else {
            v7->prevBlock    = 0;
            v7->parentThread = 0;
        }
        v7->thread.param = param;
        v7->stringId     = stringId;
        entry = script_CodeEntries_6B491C[stringId - 1];
        v7->thread.ip       = &entry->code[codeOffset];
        v7->thread.codeBase = &entry->code[codeOffset];
        v7->thread.codeEnd  = &entry->code[codeEndOffset];
        v7->thread.selfId        = i + 1;
        v7->thread.frameStackPtr = 0;
        v7->thread.frames[0].state = SCRIPT_STATE_BODY;
        v7->thread.frames[1].result = 0;
        v7->thread.isRoot           = (parentThread == 0);
        v7->thread.entryScopeIndex   = entry->scopeIndex;
        v7->thread.entryParentScope  = entry->parentScope;
        v7->thread.runtimeScope      =
            script_SymtableService_6B4918->AllocEntry_512494(v7->thread.entryScopeIndex);
        v7->thread.tickGroupId       = 0;
        v7->thread.delayStartTicks = 0;
        return i + 1;
    } else {
        script_Share_6B4830->Printf_50C66C(MAXIMUM_THREAD_COUNT_EXCEEDED_6334A4);
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  CallBuiltin -- builtin / user-func dispatch.                       */
/* ------------------------------------------------------------------ */

/** @brief Invokes a builtin or spawns a user-defined function call. */
int __cdecl script_CallBuiltin_518651(struct script_thread *thread,
                                       int funcIdx, int nameLen, int *outResult)
{
    int  v5;
    int  v6;
    int  Count;
    char Destination[80];

    if (thread->frames[thread->frameStackPtr].varType == SCRIPT_OPERAND_FUNCTION)
    {
        if (thread->ctrl[thread->frameStackPtr].argCount
                < -script_FuncsPtr_6B4958[funcIdx].expectedArgs
            || (script_FuncsPtr_6B4958[funcIdx].expectedArgs >= 0
                && script_FuncsPtr_6B4958[funcIdx].expectedArgs
                    != thread->ctrl[thread->frameStackPtr].argCount))
        {
            return SCRIPT_ERROR_ARGUMENT_COUNT;
        }
        if (!thread->frames[thread->frameStackPtr + 1].result) {
            if ((script_FuncsPtr_6B4958[funcIdx].flags & 1) != 0) {
                v5 = ((int (__cdecl *)(void **, int, int, int, int, int, int, int,
                                       int, int, int, int, int, int, int, int, int))
                       script_FuncsPtr_6B4958[funcIdx].handler)(
                    (void **)&thread->tickContext,
                    thread->ctrl[thread->frameStackPtr].args[0],
                    thread->ctrl[thread->frameStackPtr].args[1],
                    thread->ctrl[thread->frameStackPtr].args[2],
                    thread->ctrl[thread->frameStackPtr].args[3],
                    thread->ctrl[thread->frameStackPtr].args[4],
                    thread->ctrl[thread->frameStackPtr].args[5],
                    thread->ctrl[thread->frameStackPtr].args[6],
                    thread->ctrl[thread->frameStackPtr].args[7],
                    thread->ctrl[thread->frameStackPtr].args[8],
                    thread->ctrl[thread->frameStackPtr].args[9],
                    thread->ctrl[thread->frameStackPtr].args[10],
                    thread->ctrl[thread->frameStackPtr].args[11],
                    thread->ctrl[thread->frameStackPtr].args[12],
                    thread->ctrl[thread->frameStackPtr].args[13],
                    thread->ctrl[thread->frameStackPtr].args[14],
                    thread->ctrl[thread->frameStackPtr].args[15]);
            } else {
                v5 = ((int (__cdecl *)(int, int, int, int, int, int, int, int,
                                       int, int, int, int, int, int, int, int))
                       script_FuncsPtr_6B4958[funcIdx].handler)(
                    thread->ctrl[thread->frameStackPtr].args[0],
                    thread->ctrl[thread->frameStackPtr].args[1],
                    thread->ctrl[thread->frameStackPtr].args[2],
                    thread->ctrl[thread->frameStackPtr].args[3],
                    thread->ctrl[thread->frameStackPtr].args[4],
                    thread->ctrl[thread->frameStackPtr].args[5],
                    thread->ctrl[thread->frameStackPtr].args[6],
                    thread->ctrl[thread->frameStackPtr].args[7],
                    thread->ctrl[thread->frameStackPtr].args[8],
                    thread->ctrl[thread->frameStackPtr].args[9],
                    thread->ctrl[thread->frameStackPtr].args[10],
                    thread->ctrl[thread->frameStackPtr].args[11],
                    thread->ctrl[thread->frameStackPtr].args[12],
                    thread->ctrl[thread->frameStackPtr].args[13],
                    thread->ctrl[thread->frameStackPtr].args[14],
                    thread->ctrl[thread->frameStackPtr].args[15]);
            }
            *outResult = v5;
        }
        if ((script_FuncsPtr_6B4958[funcIdx].flags & 4) != 0) {
            *outResult = (int)*(short *)outResult;
        }
        if ((script_FuncsPtr_6B4958[funcIdx].flags & 8) != 0) {
            *outResult = (int)*(char *)outResult;
        }
        thread->frames[0].result = *outResult;
        return 0;
    }
    if (thread->frames[thread->frameStackPtr + 1].result
        || script_SpawnUserFunc_510367(
            thread->entryScopeIndex,
            thread->selfId,
            &thread->codeBase[funcIdx],
            nameLen))
    {
        return 0;
    }
    Count = (nameLen <= 79) ? nameLen : 79;
    strncpy(Destination, &thread->codeBase[funcIdx], (size_t)Count);
    v6 = (nameLen <= 79) ? nameLen : 79;
    Destination[v6] = 0;
    lec_LogMessage_550950(ERROR_CALLING_FUNCTION_S_633D28, Destination);
    return SCRIPT_ERROR_UNKNOWN_FUNCTION;
}
