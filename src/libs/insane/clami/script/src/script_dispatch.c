/**
 * @file script_dispatch.c
 * @brief Core dispatcher: ExecuteStep state machine, CompileStep
 *        wrapper, Compile driver, ExecuteStatement.
 *
 * The dispatcher is a @c do { switch(state) ... } while(!singleStep)
 * loop over the per-thread @c frames[fp].state field. State-id
 * ranges encode opcode semantics:
 *
 *   0       entry / dispatch
 *   5/6     execute / skip-mode mirror
 *   7       compile-tokenize (state-7 token-pop path)
 *   8       and 0x46-0x4E -> HandleControlFlow
 *   9       EvalExpression
 *   10/11   ParseOperator (binary/unary)
 *   12      ParseIdentifier
 *   13      ParseDeclDelim
 *   14      ParseCallDelim
 *   15      ParseMiscBlock
 *   17-40   HandleOperator (operator precedence range)
 *   145-168 HandleOperator (skip-mode mirrors)
 *   50-65   HandleAssignment
 *   1-4     HandleScope
 *
 * The state-machine doc lives in [[engine/Scripting]].
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <string.h>

#include "lecshare/types.h"
#include "lecshare/log.h"
#include "script/types.h"
#include "script/service.h"

#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Globals owned by this TU.                                           */
/* ------------------------------------------------------------------ */

/* Top-of-iteration error code latch -- the binary takes its address via
 * a (_DWORD *) cast and writes through it. The port keeps the storage
 * here as a plain int. */
int script_ErrorCode_6B4980;

/* Compile / ExecuteStatement diagnostics. */
static char NOT_ENOUGH_MEMORY_TO_COMPILE_SCRIP_63342C[] =
    "Not enough memory to compile script";
static char NOT_ENUF_MEMORY_TO_COMPILE_633474[] =
    "Not enuf memory to compile";
static char SORRY_KEYWORD_NOT_YET_IMPLEMENTED_633CF4[] =
    "Sorry, Keyword not yet implemented";
static char CODE_C_6333C0[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_6333E4[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633408[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633450[] = "F:\\btm\\insane\\source\\clami\\Code.c";

/* ------------------------------------------------------------------ */
/*  CompileStep -- thin wrapper around ExecuteStep.                    */
/* ------------------------------------------------------------------ */

/** @brief Drives one (or many) compile steps through the dispatcher. */
int __cdecl script_CompileStep_512F57(struct script_thread *thread,
                                       int singleStep,
                                       char *outputBase,
                                       int *outputPtr,
                                       int outputLimit)
{
    int result;

    script_CompileOutputBase_6B4960  = outputBase;
    script_CompileOutputPtr_6B4964   = outputPtr;
    script_CompileOutputLimit_6B4968 = outputLimit;
    script_IsCompiling_6B4974        = 1;
    thread->frames[thread->frameStackPtr + 1].result =
        (thread->frames[thread->frameStackPtr + 1].result & 1) | 2;
    result = script_ExecuteStep_512FD0(thread, singleStep);
    script_IsCompiling_6B4974 = 0;
    return result;
}

/* ------------------------------------------------------------------ */
/*  ExecuteStep -- the core state-machine dispatcher.                  */
/* ------------------------------------------------------------------ */

/** @brief Core CLAMI VM execution loop.
 *  Original: CODE.C */
int __cdecl script_ExecuteStep_512FD0(struct script_thread *thread, int singleStep)
{
    int v4;
    int v5;

    do {
        switch (thread->frames[thread->frameStackPtr].state) {
            case 0:
                if (thread->ip >= thread->codeEnd) {
                    return -1;
                }
                v4 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 5;
                    thread->frames[thread->frameStackPtr + 1].result = v4 != 0;
                    continue;
                }
                return -203;

            case 5:
            case 6:
                script_LastFrameState_6B496C =
                    thread->frames[thread->frameStackPtr--].state;
                thread->lastToken = (short)script_GetNextToken_51A398(thread, 0);
                if (thread->lastToken >= 0) {
                    if (script_LastFrameState_6B496C == 6 || thread->lastToken == 34) {
                        continue;
                    }
                    if (thread->lastToken != 31) {
                        script_ErrorCode_6B4980 =
                            script_CompileStatement_51380B(thread, thread->lastToken);
                        if (script_ErrorCode_6B4980) {
                            return script_LogError_519AEA(script_ErrorCode_6B4980);
                        }
                        script_ErrorCode_6B4980 =
                            script_ExecuteStatement_51507E(thread, thread->lastToken);
                        if (script_ErrorCode_6B4980) {
                            return script_LogError_519AEA(script_ErrorCode_6B4980);
                        }
                        continue;
                    }
                    v5 = thread->frames[++thread->frameStackPtr].result;
                    if (thread->frameStackPtr < 50) {
                        thread->frames[thread->frameStackPtr].state = 8;
                        thread->frames[thread->frameStackPtr + 1].result = v5 != 0;
                        continue;
                    }
                    return -203;
                } else if (thread->frames[thread->frameStackPtr].state) {
                    return script_LogError_519AEA(thread->lastToken);
                } else {
                    return -1;
                }

            case 7:
                thread->lastToken = (short)script_GetNextToken_51A398(thread, 1);
                --thread->frameStackPtr;
                if (thread->lastToken >= 0) {
                    continue;
                }
                if (thread->lastToken != -202) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                while (thread->frames[thread->frameStackPtr].state == 19
                       || thread->frames[thread->frameStackPtr].state == 147)
                {
                    --thread->frameStackPtr;
                }
                if (thread->frames[thread->frameStackPtr].state) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                return -1;

            case 8:
            case 0x46: case 0x47: case 0x48: case 0x49: case 0x4A:
            case 0x4B: case 0x4C: case 0x4D: case 0x4E:
                thread->lastToken = (short)script_HandleControlFlow_516B91(thread);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                return 0;

            case 9:
                thread->lastToken = (short)script_EvalExpression_51ADF5(
                    thread,
                    &thread->tokenData1,
                    (unsigned int *)&thread->tokenData2);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            case 0xA:
                thread->lastToken = (short)script_ParseOperator_51BC84(thread, 0);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            case 0xB:
                thread->lastToken = (short)script_ParseOperator_51BC84(thread, 1);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            case 0xC:
                thread->lastToken = (short)script_ParseIdentifier_51A841(
                    thread,
                    &thread->tokenData1,
                    (unsigned int *)&thread->tokenData2);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            case 0xD:
                thread->lastToken = (short)script_ParseDeclDelim_51ABFE(thread);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            case 0xE:
                thread->lastToken = (short)script_ParseCallDelim_51C12C(
                    thread,
                    thread->frames[thread->frameStackPtr].arrayIndex);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            case 0xF:
                thread->lastToken = (short)script_ParseMiscBlock_51A05B(
                    thread,
                    &thread->tokenData1,
                    &thread->tokenData2);
                if (thread->lastToken < 0) {
                    return script_LogError_519AEA(thread->lastToken);
                }
                --thread->frameStackPtr;
                continue;

            default:
                break;
        }

        /* HandleOperator dispatch covers two ranges: 17-40 and 145-168
         * (the latter are skip-mode mirrors of the former). */
        while ((thread->frames[thread->frameStackPtr].state >= 17
                 && thread->frames[thread->frameStackPtr].state <= 40)
               || (thread->frames[thread->frameStackPtr].state >= 145
                    && thread->frames[thread->frameStackPtr].state <= 168))
        {
            script_ErrorCode_6B4980 =
                script_HandleOperator_513F69(
                    thread,
                    thread->lastToken,
                    &thread->codeBase[thread->tokenData1],
                    thread->tokenData2);
            if (script_ErrorCode_6B4980) {
                return script_LogError_519AEA(script_ErrorCode_6B4980);
            }
        }
        while (thread->frames[thread->frameStackPtr].state >= 50
               && thread->frames[thread->frameStackPtr].state <= 65)
        {
            script_ErrorCode_6B4980 = script_HandleAssignment_5153C3(
                thread,
                thread->lastToken,
                &thread->codeBase[thread->tokenData1],
                thread->tokenData2);
            if (script_ErrorCode_6B4980) {
                return script_LogError_519AEA(script_ErrorCode_6B4980);
            }
        }
        while (thread->frames[thread->frameStackPtr].state >= 1
               && thread->frames[thread->frameStackPtr].state <= 4)
        {
            script_ErrorCode_6B4980 = script_HandleScope_51663C(
                thread,
                thread->lastToken,
                &thread->codeBase[thread->tokenData1],
                thread->tokenData2);
            if (script_ErrorCode_6B4980) {
                return script_LogError_519AEA(script_ErrorCode_6B4980);
            }
        }
    } while (!singleStep);

    return 0;
}

/* ------------------------------------------------------------------ */
/*  ExecuteStatement -- token-class dispatcher used by state 5.        */
/* ------------------------------------------------------------------ */

/** @brief Sets up frame stack for variable declarations / modifiers.
 *  Original: CODE.C */
int __cdecl script_ExecuteStatement_51507E(struct script_thread *thread, int token)
{
    int v3;
    int v4;
    int v5;
    int v6;
    int v7;

    switch (token) {
        case 9:
            v7 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) {
                return -203;
            }
            thread->frames[thread->frameStackPtr].state = 50;
            thread->frames[thread->frameStackPtr + 1].result = v7 != 0;
            thread->frames[thread->frameStackPtr].flags = 1;
            v6 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 6;
                thread->frames[thread->frameStackPtr + 1].result = v6 != 0;
                return 0;
            }
            return -203;

        case 10:
            v5 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) {
                return -203;
            }
            thread->frames[thread->frameStackPtr].state = 50;
            thread->frames[thread->frameStackPtr + 1].result = v5 != 0;
            thread->frames[thread->frameStackPtr].flags = 2;
            v4 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 6;
                thread->frames[thread->frameStackPtr + 1].result = v4 != 0;
                return 0;
            }
            return -203;

        case 11:
        case 12:
            lec_LogMessage_550950(SORRY_KEYWORD_NOT_YET_IMPLEMENTED_633CF4);
            return -201;

        default:
            if (token < 13 || token > 26) {
                return 0;
            }
            v3 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) {
                return -203;
            }
            thread->frames[thread->frameStackPtr].state = 50;
            thread->frames[thread->frameStackPtr + 1].result = v3 != 0;
            thread->frames[thread->frameStackPtr].flags = 0;
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Compile -- driver that runs the compiler thread to completion.     */
/* ------------------------------------------------------------------ */

/** @brief Compiles CLAMI source to bytecode.
 *  Original: CODE.C */
int __cdecl script_Compile_510534(int stringId, int compileFlags)
{
    int   Thread_510A49;
    int   v5 = 0;
    char *outputBase;
    struct script_code_entry *dst;
    struct script_code_entry *dsta;
    int   v9;
    struct script_code_block *block = NULL;
    int   outputPtr = 0;
    struct script_code_block *v12;
    int   codeEndOffset;

    script_CleanupStringRefs_50FF08(stringId);
    codeEndOffset = script_CodeEntries_6B491C[stringId - 1]->codeCapacity;
    outputBase = (char *)script_MemoryService_6B4820->Alloc_55032D(
        3 * codeEndOffset + 2048, CODE_C_6333C0, 1358);
    v9 = (outputBase != 0) - 1;
    if (outputBase != 0) {
        memset(outputBase, 0, (size_t)(3 * codeEndOffset + 2048));
        Thread_510A49 = script_CreateThread_510A49(
            stringId, 0, 0, codeEndOffset, 101010);
        if (Thread_510A49) {
            v12 = &script_CodeBlocks_6B4920[Thread_510A49 - 1];
            v12->thread.frames[0].state = compileFlags;
            do {
                for (block = v12;
                     block->prevBlock
                         && script_CodeBlocks_6B4920[block->prevBlock - 1].stringId;
                     block = &script_CodeBlocks_6B4920[block->prevBlock - 1])
                {
                    ;
                }
                v5 = script_CompileStep_512F57(
                    &block->thread,
                    script_CompilerState_6B4928,
                    outputBase,
                    &outputPtr,
                    3 * codeEndOffset + 2000);
                if (v5) {
                    if (v5 != -1) {
                        script_ReportError_511079(block, block->thread.ip);
                        v9 = v5;
                    }
                    script_ClearCodeBlock_510C44(block);
                }
            } while (!v5 || block != v12);
        }
        if (v5 == -1) {
            outputBase[outputPtr++] = 0;
            dst = (struct script_code_entry *)script_MemoryService_6B4820->Alloc_55032D(
                codeEndOffset + outputPtr + 269, CODE_C_6333E4, 1398);
            v9 = (dst != 0) - 1;
            if (dst != 0) {
                memset(dst, 0, (size_t)(codeEndOffset + outputPtr + 269));
                dsta = script_CodeEntries_6B491C[stringId - 1];
                script_CodeEntries_6B491C[stringId - 1] = dst;
                memcpy(script_CodeEntries_6B491C[stringId - 1],
                       dsta,
                       (size_t)(codeEndOffset + 268));
                memcpy(&script_CodeEntries_6B491C[stringId - 1]->code[codeEndOffset],
                       outputBase,
                       (size_t)outputPtr);
                script_CodeEntries_6B491C[stringId - 1]->compiledStart = codeEndOffset;
                script_CodeEntries_6B491C[stringId - 1]->compiledEnd   =
                    outputPtr + codeEndOffset;
                if (dsta) {
                    script_MemoryService_6B4820->Free_550477(
                        dsta, CODE_C_633408, 1409);
                }
            } else {
                script_Share_6B4830->Printf_50C66C(
                    NOT_ENOUGH_MEMORY_TO_COMPILE_SCRIP_63342C);
            }
        }
        if (outputBase) {
            script_MemoryService_6B4820->Free_550477(
                outputBase, CODE_C_633450, 1415);
        }
    } else {
        script_Share_6B4830->Printf_50C66C(NOT_ENUF_MEMORY_TO_COMPILE_633474);
    }
    return v9;
}
