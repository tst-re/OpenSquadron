/**
 * @file script_dispatch.c
 * @brief Runs a thread of a script step by step, starts declarations and compiles a script.
 *
 * A thread has a stack of states (enum script_state); script_ExecuteStep_512FD0 runs the one on top. It reads the items
 * of the code itself and leaves the other states to the handlers in script_handlers.c. The language and the evaluation
 * are described in docs/architecture/insane/clami.md.
 */

#include <stddef.h>
#include <string.h>

#include "insane/memory.h"
#include "lecshare/log.h"
#include "lecshare/types.h"
#include "script/service.h"
#include "script/types.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

int script_ErrorCode_6B4980;

/* ------------------------------------------------------------------ */
/*  Strings.                                                          */
/* ------------------------------------------------------------------ */

static char NOT_ENOUGH_MEMORY_TO_COMPILE_SCRIP_63342C[] = "Not enough memory to compile script";
static char NOT_ENUF_MEMORY_TO_COMPILE_633474[] = "Not enuf memory to compile";
static char SORRY_KEYWORD_NOT_YET_IMPLEMENTED_633CF4[] = "Sorry, Keyword not yet implemented";

/* The memory service gets the source file of each allocation and release. */
static char CODE_C_6333C0[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_6333E4[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633408[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633450[] = "F:\\btm\\insane\\source\\clami\\Code.c";

/** The `param` of the thread that compiles a script. */
#define SCRIPT_PARAM_COMPILER 101010

/** Bytes behind the limit of the compiled code that belong to its buffer. */
#define SCRIPT_CODE_RESERVE 48

/* ------------------------------------------------------------------ */
/*  Running a step.                                                   */
/* ------------------------------------------------------------------ */

int __cdecl script_CompileStep_512F57(struct script_thread *thread, int singleStep, char *outputBase, int *outputPtr,
                                      int outputLimit)
{
    int *skipFlags = &thread->frames[thread->frameStackPtr + 1].result;
    int result;

    script_CompileOutputBase_6B4960 = outputBase;
    script_CompileOutputPtr_6B4964 = outputPtr;
    script_CompileOutputLimit_6B4968 = outputLimit;
    script_IsCompiling_6B4974 = 1;

    /* The compiler reads the code without carrying it out. */
    *skipFlags = (*skipFlags & 1) | 2;
    result = script_ExecuteStep_512FD0(thread, singleStep);
    script_IsCompiling_6B4974 = 0;
    return result;
}

/** @brief Returns whether a state lies between two others or is one of them. */
static int script_IsBetween(int state, int first, int last)
{
    return state >= first && state <= last;
}

/** @brief Gets the state on top of the stack. */
static int script_TopState(const struct script_thread *thread)
{
    return thread->frames[thread->frameStackPtr].state;
}

/** @brief Reports an error of a statement. */
static int script_FailStatement(int errorCode)
{
    script_ErrorCode_6B4980 = errorCode;
    return errorCode ? script_LogError_519AEA(errorCode) : 0;
}

/**
 * @brief Reads the token that a statement starts with and starts the statement, or leaves the token to the state below.
 *
 * @return 0, SCRIPT_ENDED or an error.
 */
static int script_ReadStatement(struct script_thread *thread)
{
    int rc;

    script_LastFrameState_6B496C = thread->frames[thread->frameStackPtr--].state;
    thread->lastToken = (short)script_GetNextToken_51A398(thread, 0);

    if (thread->lastToken < 0)
    {
        /* Quirk: at the top level every error ends the script like the end of its code, without a message. */
        return script_TopState(thread) != SCRIPT_STATE_BODY ? script_LogError_519AEA(thread->lastToken) : SCRIPT_ENDED;
    }

    if (script_LastFrameState_6B496C == SCRIPT_STATE_TOKEN || thread->lastToken == SCRIPT_TOKEN_JUMP)
    {
        return 0;
    }

    if (thread->lastToken == SCRIPT_TOKEN_EXPRESSION)
    {
        return script_PushState(thread, SCRIPT_STATE_EXPRESSION);
    }

    rc = script_FailStatement(script_CompileStatement_51380B(thread, thread->lastToken));
    return rc ? rc : script_FailStatement(script_ExecuteStatement_51507E(thread, thread->lastToken));
}

/**
 * @brief Looks at the next token for the state below.
 *
 * @return 0, SCRIPT_ENDED or an error.
 */
static int script_PeekToken(struct script_thread *thread)
{
    thread->lastToken = (short)script_GetNextToken_51A398(thread, 1);
    --thread->frameStackPtr;

    if (thread->lastToken >= 0)
    {
        return 0;
    }

    if (thread->lastToken != SCRIPT_ERROR_END_OF_CODE)
    {
        return script_LogError_519AEA(thread->lastToken);
    }

    /* An `if` without `else` may end the code. */
    while (script_TopState(thread) == SCRIPT_STATE_IF_NEXT || script_TopState(thread) == SCRIPT_STATE_IF_NEXT_FALSE)
    {
        --thread->frameStackPtr;
    }

    return script_TopState(thread) != SCRIPT_STATE_BODY ? script_LogError_519AEA(thread->lastToken) : SCRIPT_ENDED;
}

/** @brief Reads the item that a state from SCRIPT_STATE_READ_OPERAND to SCRIPT_STATE_READ_PROCEDURE stands for. */
static int script_ReadItem(struct script_thread *thread)
{
    switch (script_TopState(thread))
    {
        case SCRIPT_STATE_READ_OPERAND:
            return script_EvalExpression_51ADF5(thread, &thread->tokenData1, (unsigned int *)&thread->tokenData2);
        case SCRIPT_STATE_READ_OPERATOR:
            return script_ParseOperator_51BC84(thread, 0);
        case SCRIPT_STATE_READ_PREFIX:
            return script_ParseOperator_51BC84(thread, 1);
        case SCRIPT_STATE_READ_NAME:
            return script_ParseIdentifier_51A841(thread, &thread->tokenData1, (unsigned int *)&thread->tokenData2);
        case SCRIPT_STATE_READ_DECLARATION:
            return script_ParseDeclDelim_51ABFE(thread);
        case SCRIPT_STATE_READ_DELIMITER:
            return script_ParseCallDelim_51C12C(thread, thread->frames[thread->frameStackPtr].arrayIndex);
        default:
            return script_ParseMiscBlock_51A05B(thread, &thread->tokenData1, &thread->tokenData2);
    }
}

/** @brief Runs the states of statements, then those of declarations, then those of parameters, while one is on top. */
static int script_RunHandlers(struct script_thread *thread)
{
    int rc;

    while (script_IsBetween(script_TopState(thread), SCRIPT_STATE_IF, SCRIPT_STATE_BLOCK) ||
           script_IsBetween(script_TopState(thread), SCRIPT_STATE_IF + SCRIPT_STATE_FALSE,
                            SCRIPT_STATE_BLOCK + SCRIPT_STATE_FALSE))
    {
        rc = script_FailStatement(script_HandleOperator_513F69(
            thread, thread->lastToken, &thread->codeBase[thread->tokenData1], thread->tokenData2));

        if (rc)
        {
            return rc;
        }
    }

    while (script_IsBetween(script_TopState(thread), SCRIPT_STATE_DECLARATION, SCRIPT_STATE_DECLARATION_TEXT))
    {
        rc = script_FailStatement(script_HandleAssignment_5153C3(
            thread, thread->lastToken, &thread->codeBase[thread->tokenData1], thread->tokenData2));

        if (rc)
        {
            return rc;
        }
    }

    while (script_IsBetween(script_TopState(thread), SCRIPT_STATE_PARAMETERS, SCRIPT_STATE_PARAMETER_NAME))
    {
        rc = script_FailStatement(script_HandleScope_51663C(thread, thread->lastToken,
                                                            &thread->codeBase[thread->tokenData1], thread->tokenData2));

        if (rc)
        {
            return rc;
        }
    }

    return 0;
}

int __cdecl script_ExecuteStep_512FD0(struct script_thread *thread, int singleStep)
{
    int state;
    int rc;

    do
    {
        state = script_TopState(thread);

        if (state == SCRIPT_STATE_BODY)
        {
            rc = thread->ip >= thread->codeEnd ? SCRIPT_ENDED : script_PushState(thread, SCRIPT_STATE_STATEMENT);
        }
        else if (state == SCRIPT_STATE_STATEMENT || state == SCRIPT_STATE_TOKEN)
        {
            rc = script_ReadStatement(thread);
        }
        else if (state == SCRIPT_STATE_NEXT_TOKEN)
        {
            rc = script_PeekToken(thread);
        }
        else if (state == SCRIPT_STATE_EXPRESSION ||
                 script_IsBetween(state, SCRIPT_STATE_EXPRESSION_START, SCRIPT_STATE_CALL_AGAIN))
        {
            /* A step of an expression ends here: a called function may let the thread wait. */
            thread->lastToken = (short)script_HandleControlFlow_516B91(thread);
            return thread->lastToken < 0 ? script_LogError_519AEA(thread->lastToken) : 0;
        }
        else if (script_IsBetween(state, SCRIPT_STATE_READ_OPERAND, SCRIPT_STATE_READ_PROCEDURE))
        {
            thread->lastToken = (short)script_ReadItem(thread);

            if (thread->lastToken < 0)
            {
                return script_LogError_519AEA(thread->lastToken);
            }

            --thread->frameStackPtr;
            rc = 0;
        }
        else
        {
            rc = script_RunHandlers(thread);
        }
    } while (!rc && !singleStep);

    return rc;
}

/* ------------------------------------------------------------------ */
/*  Declarations.                                                     */
/* ------------------------------------------------------------------ */

/** @brief Enters the state of a declaration with the flags of its modifier. */
static int script_PushDeclaration(struct script_thread *thread, int flags)
{
    int rc = script_PushState(thread, SCRIPT_STATE_DECLARATION);

    if (!rc)
    {
        thread->frames[thread->frameStackPtr].flags = (short)flags;
    }

    return rc;
}

int __cdecl script_ExecuteStatement_51507E(struct script_thread *thread, int token)
{
    int rc;

    switch (token)
    {
        case SCRIPT_TOKEN_STATIC:
        case SCRIPT_TOKEN_PUBLIC:
            rc = script_PushDeclaration(thread, token == SCRIPT_TOKEN_STATIC ? SCRIPT_DECLARATION_STATIC
                                                                             : SCRIPT_DECLARATION_PUBLIC);

            /* The type follows. */
            return rc ? rc : script_PushState(thread, SCRIPT_STATE_TOKEN);

        case SCRIPT_TOKEN_UNSIGNED:
        case SCRIPT_TOKEN_SIGNED:
            lec_LogMessage_550950(SORRY_KEYWORD_NOT_YET_IMPLEMENTED_633CF4);
            return SCRIPT_ERROR_SYNTAX;

        default:
            return token >= SCRIPT_TOKEN_FIRST_TYPE && token <= SCRIPT_TOKEN_LAST_TYPE
                       ? script_PushDeclaration(thread, 0)
                       : 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Compiling a script.                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Puts the compiled code behind the source text of a script.
 *
 * @return 0, or -1 without memory.
 */
static int script_AddCompiledCode(int stringId, const char *output, int outputSize)
{
    struct script_code_entry *oldEntry;
    struct script_code_entry *newEntry;
    int sourceSize = script_CodeEntries_6B491C[stringId - 1]->codeCapacity;
    int size = sourceSize + outputSize + (int)sizeof(*newEntry) + 1;

    newEntry = script_MemoryService_6B4820->Alloc_55032D(size, CODE_C_6333E4, 1398);

    if (!newEntry)
    {
        script_Share_6B4830->Printf_50C66C(NOT_ENOUGH_MEMORY_TO_COMPILE_SCRIP_63342C);
        return -1;
    }

    oldEntry = script_CodeEntries_6B491C[stringId - 1];
    memset(newEntry, 0, (size_t)size);
    memcpy(newEntry, oldEntry, (size_t)sourceSize + sizeof(*newEntry));
    memcpy(&newEntry->code[sourceSize], output, (size_t)outputSize);
    newEntry->compiledStart = sourceSize;
    newEntry->compiledEnd = sourceSize + outputSize;
    script_CodeEntries_6B491C[stringId - 1] = newEntry;
    script_MemoryService_6B4820->Free_550477(oldEntry, CODE_C_633408, 1409);
    return 0;
}

int __cdecl script_Compile_510534(int stringId, int compileFlags)
{
    struct script_code_block *root;
    struct script_code_block *block;
    char *outputBase;
    int outputPtr = 0;
    int outputLimit;
    int threadId;
    int stepResult = 0;
    int result = 0;

    script_CleanupStringRefs_50FF08(stringId);
    outputLimit = 3 * script_CodeEntries_6B491C[stringId - 1]->codeCapacity + 2000;
    outputBase = script_MemoryService_6B4820->Alloc_55032D(outputLimit + SCRIPT_CODE_RESERVE, CODE_C_6333C0, 1358);

    if (!outputBase)
    {
        script_Share_6B4830->Printf_50C66C(NOT_ENUF_MEMORY_TO_COMPILE_633474);
        return -1;
    }

    memset(outputBase, 0, (size_t)outputLimit + SCRIPT_CODE_RESERVE);
    threadId = script_CreateThread_510A49(stringId, 0, 0, script_CodeEntries_6B491C[stringId - 1]->codeCapacity,
                                          SCRIPT_PARAM_COMPILER);

    if (threadId)
    {
        root = &script_CodeBlocks_6B4920[threadId - 1];
        root->thread.frames[0].state = compileFlags;

        do
        {
            block = root;

            while (block->prevBlock && script_CodeBlocks_6B4920[block->prevBlock - 1].stringId)
            {
                block = &script_CodeBlocks_6B4920[block->prevBlock - 1];
            }

            stepResult = script_CompileStep_512F57(&block->thread, script_CompilerState_6B4928, outputBase, &outputPtr,
                                                   outputLimit);

            if (stepResult)
            {
                if (stepResult != SCRIPT_ENDED)
                {
                    script_ReportError_511079(block, block->thread.ip);
                    result = stepResult;
                }

                script_ClearCodeBlock_510C44(block);
            }
        } while (!stepResult || block != root);
    }

    if (stepResult == SCRIPT_ENDED)
    {
        outputBase[outputPtr++] = 0;
        result = script_AddCompiledCode(stringId, outputBase, outputPtr);
    }

    script_MemoryService_6B4820->Free_550477(outputBase, CODE_C_633450, 1415);
    return result;
}
