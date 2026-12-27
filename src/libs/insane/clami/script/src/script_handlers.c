/**
 * @file script_handlers.c
 * @brief The states of the interpreter behind script_ExecuteStep_512FD0: statements, declarations, the parameters of a
 *        procedure and expressions.
 *
 * Each handler runs one step of the state on top of the stack. It enters the states that read what comes next with
 * script_PushState and goes on when they have ended. The states are described in script_codes.h, the language in
 * docs/architecture/insane/clami.md.
 */

#include <stdint.h>
#include <string.h>

#include "lecshare/types.h"
#include "script/service.h"
#include "script/types.h"
#include "symtable/service.h"
#include "symtable/types.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  The state stack.                                                  */
/* ------------------------------------------------------------------ */

/** @brief Gets the state on top of the stack. */
static struct script_frame *script_TopFrame(struct script_thread *thread)
{
    return &thread->frames[thread->frameStackPtr];
}

/** @brief Returns whether the states above the current one only read the code, without carrying it out. */
static int script_IsSkipping(const struct script_thread *thread)
{
    return thread->frames[thread->frameStackPtr + 1].result != 0;
}

/**
 * @brief Sets whether the states above the current one only read the code. Bit 0 comes from the states below and stays.
 */
static void script_SetSkipping(struct script_thread *thread, int isSkipping)
{
    int *flags = &thread->frames[thread->frameStackPtr + 1].result;

    *flags = (*flags & 1) | (isSkipping ? 2 : 0);
}

/** @brief Ends the current state. */
static int script_PopState(struct script_thread *thread)
{
    --thread->frameStackPtr;
    return 0;
}

/**
 * @brief Enters the state that reads a delimiter.
 *
 * @param thread The running script.
 * @param parenMode Nonzero inside parentheses, where a `)` is left to the operators.
 * @return 0, or SCRIPT_ERROR_TOO_MANY_STATES.
 */
static int script_PushDelimiter(struct script_thread *thread, int parenMode)
{
    int rc = script_PushState(thread, SCRIPT_STATE_READ_DELIMITER);

    if (!rc)
    {
        script_TopFrame(thread)->arrayIndex = (short)parenMode;
    }

    return rc;
}

/** @brief Starts a jump over what follows and enters a state. */
static int script_PushBehindJump(struct script_thread *thread, int state)
{
    int rc = script_EmitJump_519DC8(thread);

    return rc ? rc : script_PushState(thread, state);
}

/** @brief Gets the offset of the instruction pointer in the code. */
static int script_CodeOffset(const struct script_thread *thread)
{
    return (int)(thread->ip - thread->codeBase);
}

/* ------------------------------------------------------------------ */
/*  Statements.                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Goes on behind the condition of `if` or `while`: a false condition skips what follows.
 *
 * @param thread The running script.
 * @param token The delimiter behind the condition.
 * @param bodyState The state for the statement that follows.
 */
static int script_EnterBody(struct script_thread *thread, int token, int bodyState)
{
    int isTrue = thread->frames[0].result != 0;

    if (token != SCRIPT_DELIMITER_CLOSE)
    {
        return SCRIPT_ERROR_CLOSE_EXPECTED;
    }

    script_TopFrame(thread)->state = isTrue ? bodyState : bodyState + SCRIPT_STATE_FALSE;
    script_SetSkipping(thread, !isTrue);
    return script_PushBehindJump(thread, SCRIPT_STATE_STATEMENT);
}

/** @brief Goes back to an earlier place of a loop. */
static int script_Repeat(struct script_thread *thread, int offset, int state, int nextState)
{
    script_TopFrame(thread)->state = state;
    thread->ip = &thread->codeBase[offset];
    return script_PushState(thread, nextState);
}

int __cdecl script_HandleOperator_513F69(struct script_thread *thread, int token, char *nameAddr, int nameLen)
{
    struct script_frame *frame = script_TopFrame(thread);

    (void)nameAddr;
    (void)nameLen;

    switch (frame->state)
    {
        case SCRIPT_STATE_IF:
            return script_EnterBody(thread, token, SCRIPT_STATE_IF_BODY);

        case SCRIPT_STATE_IF_BODY:
        case SCRIPT_STATE_IF_BODY_FALSE:
            script_PatchJump_519EF7(thread);
            ++frame->state;
            return script_PushState(thread, SCRIPT_STATE_NEXT_TOKEN);

        case SCRIPT_STATE_IF_NEXT:
        case SCRIPT_STATE_IF_NEXT_FALSE:
            if (token != SCRIPT_TOKEN_ELSE)
            {
                return script_PopState(thread);
            }

            ++frame->state;
            return script_PushState(thread, SCRIPT_STATE_TOKEN);

        case SCRIPT_STATE_ELSE:
        case SCRIPT_STATE_ELSE_FALSE:
            script_SetSkipping(thread, frame->state == SCRIPT_STATE_ELSE);
            ++frame->state;
            return script_PushBehindJump(thread, SCRIPT_STATE_STATEMENT);

        case SCRIPT_STATE_ELSE_BODY:
        case SCRIPT_STATE_ELSE_BODY_FALSE:
        case SCRIPT_STATE_WHILE_BODY_FALSE:
        case SCRIPT_STATE_FOR_BODY_FALSE:
            script_PatchJump_519EF7(thread);
            return script_PopState(thread);

        case SCRIPT_STATE_WHILE:
            return script_EnterBody(thread, token, SCRIPT_STATE_WHILE_BODY);

        case SCRIPT_STATE_WHILE_BODY:
            script_PatchJump_519EF7(thread);

            if (script_IsSkipping(thread))
            {
                return script_PopState(thread);
            }

            return script_Repeat(thread, frame->nameOffset, SCRIPT_STATE_WHILE, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_FOR:
            if (token == SCRIPT_DELIMITER_SEMICOLON)
            {
                ++frame->state;
                frame->nameOffset = script_CodeOffset(thread);
            }
            else if (token != SCRIPT_DELIMITER_COMMA)
            {
                return SCRIPT_ERROR_SEMICOLON_EXPECTED;
            }

            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_FOR_CONDITION:
            if (token == SCRIPT_DELIMITER_SEMICOLON)
            {
                frame->state = thread->frames[0].result ? SCRIPT_STATE_FOR_SKIPPED : SCRIPT_STATE_FOR_SKIPPED_FALSE;
                frame->nameLength = script_CodeOffset(thread);
                script_SetSkipping(thread, 1);
            }
            else if (token != SCRIPT_DELIMITER_COMMA)
            {
                return SCRIPT_ERROR_SEMICOLON_EXPECTED;
            }

            return script_PushBehindJump(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_FOR_SKIPPED:
        case SCRIPT_STATE_FOR_SKIPPED_FALSE:
            if (frame->state == SCRIPT_STATE_FOR_SKIPPED)
            {
                script_SetSkipping(thread, 0);
            }

            script_PatchJump_519EF7(thread);

            /* Quirk: behind a comma a statement is read, so in compiled code a list in the third part is an error. */
            if (token == SCRIPT_DELIMITER_CLOSE)
            {
                ++frame->state;
            }
            else if (token != SCRIPT_DELIMITER_COMMA)
            {
                return SCRIPT_ERROR_CLOSE_EXPECTED;
            }

            return script_PushBehindJump(thread, SCRIPT_STATE_STATEMENT);

        case SCRIPT_STATE_FOR_BODY:
            script_PatchJump_519EF7(thread);

            if (script_IsSkipping(thread))
            {
                return script_PopState(thread);
            }

            return script_Repeat(thread, frame->nameLength, SCRIPT_STATE_FOR_STEP, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_FOR_STEP:
            return script_Repeat(thread, frame->nameOffset, SCRIPT_STATE_FOR_CONDITION, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_DO:
            ++frame->state;
            return script_PushState(thread, SCRIPT_STATE_TOKEN);

        case SCRIPT_STATE_DO_WHILE:
            if (token != SCRIPT_TOKEN_WHILE)
            {
                return SCRIPT_ERROR_WHILE_EXPECTED;
            }

            ++frame->state;
            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_DO_CONDITION:
            if (token != SCRIPT_DELIMITER_CLOSE)
            {
                return SCRIPT_ERROR_CLOSE_EXPECTED;
            }

            if (thread->frames[0].result && !script_IsSkipping(thread))
            {
                return script_Repeat(thread, frame->nameOffset, SCRIPT_STATE_DO, SCRIPT_STATE_STATEMENT);
            }

            ++frame->state;
            return script_PushDelimiter(thread, 0);

        case SCRIPT_STATE_DO_END:
            return token == SCRIPT_DELIMITER_SEMICOLON ? script_PopState(thread) : SCRIPT_ERROR_SEMICOLON_EXPECTED;

        case SCRIPT_STATE_RETURN:
            --thread->frameStackPtr;
            return frame->result ? 0 : SCRIPT_ENDED;

        case SCRIPT_STATE_BLOCK:
            return script_PushState(thread, SCRIPT_STATE_STATEMENT);

        default:
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Declarations.                                                     */
/* ------------------------------------------------------------------ */

/** @brief Returns whether a token is the name of a type. */
static int script_IsTypeToken(int token)
{
    return token >= SCRIPT_TOKEN_FIRST_TYPE && token <= SCRIPT_TOKEN_LAST_TYPE;
}

/** @brief Gets the type of the declaration or parameter that is read (enum symtable_type). */
static int script_DeclaredType(struct script_thread *thread)
{
    return script_TopFrame(thread)->varType - SCRIPT_TOKEN_FIRST_TYPE;
}

/** @brief Keeps the place of a name for a later step. */
static void script_KeepName(struct script_thread *thread, int nameOffset, int nameLen)
{
    script_TopFrame(thread)->nameOffset = nameOffset;
    script_TopFrame(thread)->nameLength = nameLen;
}

/** @brief Goes on with the next name of a declaration. */
static int script_NextName(struct script_thread *thread)
{
    script_TopFrame(thread)->state = SCRIPT_STATE_DECLARATION_NAME;
    return script_PushState(thread, SCRIPT_STATE_READ_NAME);
}

/** @brief Gets the scope that a declared variable belongs to. */
static int script_VariableScope(struct script_thread *thread)
{
    if (script_TopFrame(thread)->flags & SCRIPT_DECLARATION_PUBLIC)
    {
        return 0;
    }

    if (script_TopFrame(thread)->flags & SCRIPT_DECLARATION_STATIC)
    {
        return thread->entryScopeIndex;
    }

    /* The top level of a script declares for the view. */
    return thread->isRoot && thread->frameStackPtr == 1 ? thread->entryParentScope : thread->runtimeScope;
}

/**
 * @brief Creates a declared variable.
 *
 * @return 0, or SCRIPT_ERROR_NO_MEMORY, also for a variable that exists with another type or size.
 */
static int script_DeclareVariable(struct script_thread *thread, char *name, int nameLen, int count)
{
    int declScope = script_VariableScope(thread);
    void *existing = script_SymtablePtr_6B4970->VarFetchN_51294D(declScope, name, 0, 0, (size_t)nameLen);
    void *var = script_SymtablePtr_6B4970->VarAllocN_5125EB(declScope, name, script_DeclaredType(thread), count,
                                                            (size_t)nameLen);

    if (!var)
    {
        return SCRIPT_ERROR_NO_MEMORY;
    }

    if (var == existing && declScope != thread->runtimeScope)
    {
        script_TopFrame(thread)->flags |= SCRIPT_DECLARATION_EXISTING;
    }

    return 0;
}

/**
 * @brief Returns whether the values of a declaration are stored: not in skipped code, and not from an existing variable
 *        on, also for the names behind it.
 */
static int script_StoresValues(struct script_thread *thread)
{
    return !script_IsSkipping(thread) && !(script_TopFrame(thread)->flags & SCRIPT_DECLARATION_EXISTING);
}

/** @brief Finds the variable whose values are read. */
static void *script_FindDeclared(struct script_thread *thread, int *outCount)
{
    const struct script_frame *frame = script_TopFrame(thread);

    return script_SymtablePtr_6B4970->VarFetchN_51294D(thread->runtimeScope, &thread->codeBase[frame->nameOffset], 0,
                                                       outCount, (size_t)frame->nameLength);
}

/** @brief Stores the value of the expression that was read in an element of the declared variable. */
static int script_StoreValue(struct script_thread *thread, int index)
{
    void *var = script_FindDeclared(thread, NULL);

    if (!var)
    {
        return SCRIPT_ERROR_UNKNOWN_VARIABLE;
    }

    return script_SymtablePtr_6B4970->VarSetVal_512BBF(var, index, thread->frames[0].result) ? SCRIPT_ERROR_NOT_STORED
                                                                                             : 0;
}

/** @brief Stores the text that was read in the declared array. */
static int script_StoreText(struct script_thread *thread)
{
    const char *text = (const char *)(intptr_t)thread->frames[0].result;
    int varCapacity = 0;
    char *var = script_FindDeclared(thread, &varCapacity);

    if (!var)
    {
        return SCRIPT_ERROR_UNKNOWN_VARIABLE;
    }

    if (strlen(text) + 1 > (size_t)varCapacity)
    {
        return SCRIPT_ERROR_INDEX_RANGE;
    }

    strcpy(var, text);
    return 0;
}

/** @brief Goes on behind the name of a declaration. */
static int script_HandleDeclaredName(struct script_thread *thread, int token, char *nameAddr, int nameLen)
{
    struct script_frame *frame = script_TopFrame(thread);
    int rc;

    switch (token)
    {
        case SCRIPT_NAME_END_SEMICOLON:
        case SCRIPT_NAME_END_ASSIGN:
        case SCRIPT_NAME_END_COMMA:
            if (!script_IsSkipping(thread))
            {
                rc = script_DeclareVariable(thread, nameAddr, nameLen, 1);

                if (rc)
                {
                    return rc;
                }
            }

            if (token == SCRIPT_NAME_END_SEMICOLON)
            {
                return script_PopState(thread);
            }

            if (token == SCRIPT_NAME_END_COMMA)
            {
                return script_PushState(thread, SCRIPT_STATE_READ_NAME);
            }

            frame->state = SCRIPT_STATE_DECLARATION_VALUE;
            script_KeepName(thread, (int)(nameAddr - thread->codeBase), nameLen);
            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_NAME_END_INDEX:
            frame->state = SCRIPT_STATE_DECLARATION_SIZE;
            script_KeepName(thread, (int)(nameAddr - thread->codeBase), nameLen);
            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_NAME_END_CALL:
            frame->state = SCRIPT_STATE_DECLARATION_BODY;
            script_KeepName(thread, (int)(nameAddr - thread->codeBase), nameLen);
            return script_PushState(thread, SCRIPT_STATE_READ_PROCEDURE);

        default:
            return SCRIPT_ERROR_SEMICOLON_EXPECTED;
    }
}

/** @brief Creates the procedure whose body was read. */
static int script_DeclareProcedure(struct script_thread *thread, char *code, int codeLen)
{
    const struct script_frame *frame = script_TopFrame(thread);
    int procScope = thread->entryParentScope;

    if (frame->flags & SCRIPT_DECLARATION_PUBLIC)
    {
        procScope = 0;
    }
    else if (frame->flags & SCRIPT_DECLARATION_STATIC)
    {
        procScope = thread->entryScopeIndex;
    }

    return script_CreateProc_51027D(procScope, thread->entryScopeIndex, thread->selfId,
                                    &thread->codeBase[frame->nameOffset], frame->nameLength, code, &code[codeLen])
               ? 0
               : SCRIPT_ERROR_NO_MEMORY;
}

/** @brief Goes on behind the size of an array. */
static int script_HandleDeclaredSize(struct script_thread *thread, int token)
{
    struct script_frame *frame = script_TopFrame(thread);
    int arraySize = thread->frames[0].result;
    int rc;

    if (token != SCRIPT_DELIMITER_INDEX_CLOSE)
    {
        return SCRIPT_ERROR_INDEX_CLOSE_EXPECTED;
    }

    if (!script_IsSkipping(thread))
    {
        /* Quirk: an array has at least two elements; one element would make it a plain variable. */
        rc = script_DeclareVariable(thread, &thread->codeBase[frame->nameOffset], frame->nameLength,
                                    arraySize <= 1 ? 2 : arraySize);

        if (rc)
        {
            return rc;
        }
    }

    frame->state = SCRIPT_STATE_DECLARATION_SIZE_END;
    return script_PushState(thread, SCRIPT_STATE_READ_DECLARATION);
}

int __cdecl script_HandleAssignment_5153C3(struct script_thread *thread, int token, char *nameAddr, int nameLen)
{
    struct script_frame *frame = script_TopFrame(thread);
    int rc = 0;

    switch (frame->state)
    {
        case SCRIPT_STATE_DECLARATION:
            if (!script_IsTypeToken(token))
            {
                return SCRIPT_ERROR_TYPE_EXPECTED;
            }

            frame->varType = (short)token;
            return script_NextName(thread);

        case SCRIPT_STATE_DECLARATION_NAME:
            return script_HandleDeclaredName(thread, token, nameAddr, nameLen);

        case SCRIPT_STATE_DECLARATION_BODY:
            /* The token is 0 for source text. In compiled code the procedure exists already. */
            if (!token)
            {
                rc = script_DeclareProcedure(thread, nameAddr, nameLen);
            }

            return rc ? rc : script_PopState(thread);

        case SCRIPT_STATE_DECLARATION_SIZE:
            return script_HandleDeclaredSize(thread, token);

        case SCRIPT_STATE_DECLARATION_SIZE_END:
            switch (token)
            {
                case SCRIPT_DECLARATION_SEMICOLON:
                    return script_PopState(thread);
                case SCRIPT_DECLARATION_COMMA:
                    return script_NextName(thread);
                case SCRIPT_DECLARATION_LIST:
                    frame->state = SCRIPT_STATE_DECLARATION_LIST;
                    break;
                case SCRIPT_DECLARATION_TEXT:
                    frame->state = SCRIPT_STATE_DECLARATION_TEXT;
                    break;
                default:
                    return SCRIPT_ERROR_SEMICOLON_EXPECTED;
            }

            frame->arrayIndex = 0;
            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_DECLARATION_VALUE:
        case SCRIPT_STATE_DECLARATION_TEXT:
            if (script_StoresValues(thread))
            {
                rc = frame->state == SCRIPT_STATE_DECLARATION_VALUE ? script_StoreValue(thread, 0)
                                                                    : script_StoreText(thread);
            }

            if (rc)
            {
                return rc;
            }

            if (token == SCRIPT_DELIMITER_COMMA)
            {
                return script_NextName(thread);
            }

            /* Quirk: 8 also ends the declaration of a value. No delimiter has this number; only a `$t` in the text of a
             * script, which is read as compiled code, can give it. */
            if (token == SCRIPT_DELIMITER_SEMICOLON || (token == 8 && frame->state == SCRIPT_STATE_DECLARATION_VALUE))
            {
                return script_PopState(thread);
            }

            return SCRIPT_ERROR_SEMICOLON_EXPECTED;

        case SCRIPT_STATE_DECLARATION_LIST:
            if (script_StoresValues(thread))
            {
                rc = script_StoreValue(thread, frame->arrayIndex++);
            }

            if (rc)
            {
                return rc;
            }

            switch (token)
            {
                case SCRIPT_DELIMITER_COMMA:
                    return script_PushState(thread, SCRIPT_STATE_EXPRESSION);
                case SCRIPT_DELIMITER_LIST_SEMICOLON:
                    return script_PopState(thread);
                case SCRIPT_DELIMITER_LIST_COMMA:
                    return script_NextName(thread);
                default:
                    return SCRIPT_ERROR_BLOCK_END_EXPECTED;
            }

        default:
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Parameters of a procedure.                                        */
/* ------------------------------------------------------------------ */

/** @brief Creates a parameter as a variable of the call, with the value of its argument. */
static int script_BindParameter(struct script_thread *thread, char *nameAddr, int nameLen)
{
    const struct script_ctrl_frame *ctrl = &thread->ctrl[thread->frameStackPtr];
    void *paramVar;

    if (ctrl->argReadIdx >= ctrl->argCount)
    {
        return SCRIPT_ERROR_ARGUMENT_COUNT;
    }

    paramVar = script_SymtablePtr_6B4970->VarAllocN_5125EB(thread->runtimeScope, nameAddr, script_DeclaredType(thread),
                                                           1, (size_t)nameLen);

    if (!paramVar)
    {
        return SCRIPT_ERROR_NO_MEMORY;
    }

    return script_SymtablePtr_6B4970->VarSetVal_512BBF(paramVar, 0, ctrl->args[ctrl->argReadIdx])
               ? SCRIPT_ERROR_NOT_STORED
               : 0;
}

/** @brief Ends the parameters and starts the body of the procedure when every argument has been used. */
static int script_EndParameters(struct script_thread *thread)
{
    const struct script_ctrl_frame *ctrl = &thread->ctrl[thread->frameStackPtr];

    if (!script_IsSkipping(thread) && ctrl->argReadIdx != ctrl->argCount)
    {
        return SCRIPT_ERROR_ARGUMENT_COUNT;
    }

    script_TopFrame(thread)->state = SCRIPT_STATE_BODY;
    return 0;
}

int __cdecl script_HandleScope_51663C(struct script_thread *thread, int token, char *nameAddr, int nameLen)
{
    struct script_frame *frame = script_TopFrame(thread);
    int rc;

    switch (frame->state)
    {
        case SCRIPT_STATE_PARAMETERS:
            frame->state = SCRIPT_STATE_PARAMETERS_END;
            return script_PushDelimiter(thread, 0);

        case SCRIPT_STATE_PARAMETERS_END:
            if (token == SCRIPT_DELIMITER_CLOSE)
            {
                return script_EndParameters(thread);
            }

            frame->state = SCRIPT_STATE_PARAMETER_TYPE;
            return script_PushState(thread, SCRIPT_STATE_TOKEN);

        case SCRIPT_STATE_PARAMETER_TYPE:
            if (!script_IsTypeToken(token))
            {
                return SCRIPT_ERROR_TYPE_EXPECTED;
            }

            frame->varType = (short)token;
            frame->state = SCRIPT_STATE_PARAMETER_NAME;
            return script_PushState(thread, SCRIPT_STATE_READ_NAME);

        case SCRIPT_STATE_PARAMETER_NAME:
            if (token != SCRIPT_NAME_END_COMMA && token != SCRIPT_NAME_END_CLOSE)
            {
                return SCRIPT_ERROR_CLOSE_EXPECTED;
            }

            if (!script_IsSkipping(thread))
            {
                rc = script_BindParameter(thread, nameAddr, nameLen);

                if (rc)
                {
                    return rc;
                }
            }

            ++thread->ctrl[thread->frameStackPtr].argReadIdx;

            if (token == SCRIPT_NAME_END_CLOSE)
            {
                return script_EndParameters(thread);
            }

            frame->state = SCRIPT_STATE_PARAMETER_TYPE;
            return script_PushState(thread, SCRIPT_STATE_TOKEN);

        default:
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Expressions.                                                      */
/* ------------------------------------------------------------------ */

/** @brief Gets the operands and operators of the expression that is read. */
static struct script_ctrl_frame *script_Expression(struct script_thread *thread)
{
    return &thread->ctrl[thread->frameStackPtr];
}

/** @brief Gets the place for the next operand. */
static struct script_operand *script_NextOperand(struct script_thread *thread)
{
    struct script_ctrl_frame *expression = script_Expression(thread);

    return &expression->operands[expression->operandPtr];
}

/** @brief Starts an expression. */
static int script_StartExpression(struct script_thread *thread)
{
    struct script_ctrl_frame *expression = script_Expression(thread);

    expression->operandPtr = 0;
    expression->operatorPtr = 0;
    expression->scopeCounter = 0;
    expression->operands[0].nameOffset = -1;
    script_TopFrame(thread)->flags = 0;
    script_TopFrame(thread)->state = SCRIPT_STATE_EXPRESSION_START;
    return script_PushDelimiter(thread, 0);
}

/** @brief Ends an expression with a value and hands its delimiter to the state below. */
static int script_EndExpression(struct script_thread *thread, int value)
{
    thread->frames[0].result = value;
    --thread->frameStackPtr;
    return thread->lastToken;
}

/** @brief Reads what follows an operand. */
static int script_ReadOperandEnd(struct script_thread *thread)
{
    int scopeCounter = script_Expression(thread)->scopeCounter;

    script_TopFrame(thread)->state = SCRIPT_STATE_OPERAND_END;
    return script_PushDelimiter(thread, scopeCounter);
}

/** @brief Adds an operand to the expression. Its name was set before when it has one. */
static int script_AddOperand(struct script_thread *thread, int value)
{
    struct script_ctrl_frame *expression = script_Expression(thread);
    struct script_operand *operand = script_NextOperand(thread);

    operand->scopeMarker = expression->scopeCounter;
    operand->resolvedValue = value;
    ++expression->operandPtr;

    if (expression->operandPtr >= (int)(sizeof(expression->operands) / sizeof(expression->operands[0])))
    {
        return SCRIPT_ERROR_TOO_MANY_OPERANDS;
    }

    script_NextOperand(thread)->nameOffset = -1;
    return script_ReadOperandEnd(thread);
}

/**
 * @brief Adds a variable or an element to the expression.
 *
 * @param thread The running script.
 * @param nameOffset Offset of the name in the code.
 * @param nameLen Length of the name.
 * @param index Index of the element, or -1 for a variable.
 */
static int script_AddVariable(struct script_thread *thread, int nameOffset, int nameLen, int index)
{
    struct script_operand *operand = script_NextOperand(thread);
    int isElement = index != -1;
    int value = 0;
    int rc;

    operand->nameOffset = nameOffset;
    operand->nameLength = nameLen;
    operand->arrayIndex = index;
    rc = script_ResolveVar_518BCB(thread, &thread->codeBase[nameOffset], nameLen, isElement ? index : 0, isElement,
                                  &value);
    return rc ? rc : script_AddOperand(thread, value);
}

/** @brief Calls the function whose arguments were read. */
static int script_CallFunction(struct script_thread *thread)
{
    struct script_frame *frame = script_TopFrame(thread);
    int value = 0;
    int rc;

    thread->repeatCall = 0;
    rc = script_CallBuiltin_518651(thread, frame->nameOffset, frame->nameLength, &value);

    if (rc)
    {
        return rc;
    }

    frame->state = thread->repeatCall ? SCRIPT_STATE_CALL_AGAIN : SCRIPT_STATE_CALL_END;
    return 0;
}

/** @brief Goes on behind an operand or a prefix operator. */
static int script_HandleOperand(struct script_thread *thread)
{
    struct script_frame *frame = script_TopFrame(thread);
    int value = 0;
    int rc;

    switch (thread->lastToken)
    {
        case SCRIPT_OPERAND_PAREN:
            ++script_Expression(thread)->scopeCounter;
            return script_PushState(thread, SCRIPT_STATE_READ_OPERAND);

        case SCRIPT_OPERAND_DECREMENT:
            frame->flags |= SCRIPT_FRAME_DECREMENT;
            return script_PushState(thread, SCRIPT_STATE_READ_OPERAND);

        case SCRIPT_OPERAND_INCREMENT:
            frame->flags |= SCRIPT_FRAME_INCREMENT;
            return script_PushState(thread, SCRIPT_STATE_READ_OPERAND);

        case SCRIPT_OPERAND_PROCEDURE:
        case SCRIPT_OPERAND_FUNCTION:
            frame->varType = thread->lastToken;
            script_KeepName(thread, thread->tokenData1, thread->tokenData2);
            frame->state = SCRIPT_STATE_CALL;
            return script_PushDelimiter(thread, 0);

        case SCRIPT_OPERAND_VALUE:
            return script_AddOperand(thread, thread->tokenData1);

        case SCRIPT_OPERAND_NAME:
            return script_AddVariable(thread, thread->tokenData1, thread->tokenData2, -1);

        case SCRIPT_OPERAND_ELEMENT:
            script_KeepName(thread, thread->tokenData1, thread->tokenData2);
            frame->state = SCRIPT_STATE_INDEX;
            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_OPERAND_TEXT:
            if (!script_IsSkipping(thread))
            {
                rc = script_InternString_518207(thread, &thread->codeBase[thread->tokenData1], thread->tokenData2,
                                                &value);

                if (rc)
                {
                    return rc;
                }
            }

            return script_AddOperand(thread, value);

        case SCRIPT_OPERAND_COMPILED_TEXT:
            return script_AddOperand(thread, (int)(intptr_t)&thread->codeBase[thread->tokenData1]);

        case SCRIPT_OPERAND_NEGATE:
        case SCRIPT_OPERAND_ADDRESS:
            frame->flags |= SCRIPT_FRAME_PREFIX;
            return script_AddOperand(thread, 0);

        case SCRIPT_OPERAND_NOT:
        case SCRIPT_OPERAND_COMPLEMENT:
            /* A prefix operator is computed like one with two operands; the left one is 0. */
            return script_AddOperand(thread, 0);

        default:
            return SCRIPT_ERROR_BAD_OPERAND;
    }
}

/** @brief Goes on behind the index of an element. */
static int script_HandleIndex(struct script_thread *thread)
{
    const struct script_frame *frame = script_TopFrame(thread);
    int index = thread->frames[0].result;

    if (thread->lastToken != SCRIPT_DELIMITER_INDEX_CLOSE)
    {
        return SCRIPT_ERROR_INDEX_CLOSE_EXPECTED;
    }

    if (index < 0)
    {
        return SCRIPT_ERROR_INDEX_RANGE;
    }

    return script_AddVariable(thread, frame->nameOffset, frame->nameLength, index);
}

/** @brief Goes on behind an argument of a call. */
static int script_HandleArgument(struct script_thread *thread)
{
    struct script_ctrl_frame *ctrl = script_Expression(thread);

    if (thread->lastToken != SCRIPT_DELIMITER_COMMA && thread->lastToken != SCRIPT_DELIMITER_CLOSE)
    {
        return SCRIPT_ERROR_CLOSE_EXPECTED;
    }

    if (ctrl->argCount >= (int)(sizeof(ctrl->args) / sizeof(ctrl->args[0])))
    {
        return SCRIPT_ERROR_ARGUMENT_COUNT;
    }

    ctrl->args[ctrl->argCount++] = thread->frames[0].result;
    return thread->lastToken == SCRIPT_DELIMITER_COMMA ? script_PushState(thread, SCRIPT_STATE_EXPRESSION)
                                                       : script_CallFunction(thread);
}

/** @brief Goes on behind an operand: with the end of the expression or an operator. */
static int script_HandleOperandEnd(struct script_thread *thread)
{
    struct script_frame *frame = script_TopFrame(thread);
    const struct script_ctrl_frame *expression = script_Expression(thread);
    int resultValue = 0;
    int rc;

    if (!thread->lastToken)
    {
        frame->state = SCRIPT_STATE_OPERATOR;
        return script_PushState(thread, frame->flags & SCRIPT_FRAME_PREFIX ? SCRIPT_STATE_READ_PREFIX
                                                                           : SCRIPT_STATE_READ_OPERATOR);
    }

    rc = script_ReduceStack_518E5D(thread, SCRIPT_OP_END);

    if (rc)
    {
        return rc;
    }

    if (!script_IsSkipping(thread) && expression->operandPtr >= 1)
    {
        resultValue = expression->operands[expression->operandPtr - 1].resolvedValue;
    }

    return script_EndExpression(thread, resultValue);
}

/** @brief Changes the variable in front of `++` or `--`; the value of the operand stays. */
static int script_ApplyPostfix(struct script_thread *thread)
{
    const struct script_ctrl_frame *expression = script_Expression(thread);
    const struct script_operand *operand;
    int step = thread->lastToken == SCRIPT_OP_DECREMENT ? -1 : 1;
    int varType = 0;
    int varCount = 0;
    int isIndexed;
    int elemIdx;
    void *var;

    if (expression->operandPtr < 1)
    {
        return SCRIPT_ERROR_NOT_ASSIGNABLE;
    }

    operand = &expression->operands[expression->operandPtr - 1];

    if (operand->nameOffset < 0)
    {
        return SCRIPT_ERROR_NOT_ASSIGNABLE;
    }

    var = script_SymtablePtr_6B4970->VarFetchN_51294D(thread->runtimeScope, &thread->codeBase[operand->nameOffset],
                                                      &varType, &varCount, (size_t)operand->nameLength);

    if (!var)
    {
        return 0;
    }

    isIndexed = operand->arrayIndex >= 0;
    elemIdx = isIndexed ? operand->arrayIndex : 0;

    if (varCount > 1 && !isIndexed)
    {
        return SCRIPT_ERROR_POINTER_EXPECTED;
    }

    if (varCount > 1 || !isIndexed)
    {
        script_SymtablePtr_6B4970->VarSetVal_512BBF(var, elemIdx,
                                                    script_SymtablePtr_6B4970->VarGetVal_512A8A(var, elemIdx) + step);
        return 0;
    }

    /* An element of the memory that a pointer variable points to. */
    switch (varType)
    {
        case SYMTABLE_TYPE_PCHAR:
            (*(char **)var)[elemIdx] = (char)((*(char **)var)[elemIdx] + step);
            return 0;
        case SYMTABLE_TYPE_PSHORT:
            (*(short **)var)[elemIdx] = (short)((*(short **)var)[elemIdx] + step);
            return 0;
        case SYMTABLE_TYPE_PLONG:
        case SYMTABLE_TYPE_PINT:
            (*(int **)var)[elemIdx] += step;
            return 0;
        default:
            return SCRIPT_ERROR_POINTER_EXPECTED;
    }
}

/** @brief Goes on behind an operator, a `)` or a postfix operator. */
static int script_HandleOperatorToken(struct script_thread *thread)
{
    struct script_ctrl_frame *expression = script_Expression(thread);
    int rc = 0;

    if (thread->lastToken == SCRIPT_OP_DECREMENT || thread->lastToken == SCRIPT_OP_INCREMENT)
    {
        if (!script_IsSkipping(thread))
        {
            rc = script_ApplyPostfix(thread);
        }

        return rc ? rc : script_ReadOperandEnd(thread);
    }

    if (thread->lastToken == SCRIPT_OP_CLOSE && !expression->scopeCounter--)
    {
        return SCRIPT_ERROR_UNEXPECTED_CLOSE;
    }

    rc = script_ReduceStack_518E5D(thread, thread->lastToken);

    if (rc)
    {
        return rc;
    }

    if (thread->lastToken == SCRIPT_OP_CLOSE)
    {
        return script_ReadOperandEnd(thread);
    }

    expression->operators[expression->operatorPtr++] = thread->lastToken;

    if (expression->operatorPtr >= (int)(sizeof(expression->operators) / sizeof(expression->operators[0])))
    {
        return SCRIPT_ERROR_TOO_MANY_OPERATORS;
    }

    script_TopFrame(thread)->state = SCRIPT_STATE_OPERAND;
    return script_PushState(thread, SCRIPT_STATE_READ_OPERAND);
}

int __cdecl script_HandleControlFlow_516B91(struct script_thread *thread)
{
    struct script_frame *frame = script_TopFrame(thread);

    switch (frame->state)
    {
        case SCRIPT_STATE_EXPRESSION_START:
            if (thread->lastToken)
            {
                /* An empty expression. */
                return script_EndExpression(thread, 1);
            }

            frame->state = SCRIPT_STATE_OPERAND;
            return script_PushState(thread, SCRIPT_STATE_READ_OPERAND);

        case SCRIPT_STATE_OPERAND:
            return script_HandleOperand(thread);

        case SCRIPT_STATE_INDEX:
            return script_HandleIndex(thread);

        case SCRIPT_STATE_CALL:
            script_Expression(thread)->argCount = 0;

            /* Quirk: the name is taken again from the token before; script_HandleOperand has kept it already. */
            script_KeepName(thread, thread->tokenData1, thread->tokenData2);

            if (thread->lastToken)
            {
                return script_CallFunction(thread);
            }

            frame->state = SCRIPT_STATE_ARGUMENT;
            return script_PushState(thread, SCRIPT_STATE_EXPRESSION);

        case SCRIPT_STATE_ARGUMENT:
            return script_HandleArgument(thread);

        case SCRIPT_STATE_CALL_END:
            return script_AddOperand(thread, thread->frames[0].result);

        case SCRIPT_STATE_OPERAND_END:
            return script_HandleOperandEnd(thread);

        case SCRIPT_STATE_OPERATOR:
            return script_HandleOperatorToken(thread);

        case SCRIPT_STATE_CALL_AGAIN:
            return script_CallFunction(thread);

        default:
            return script_StartExpression(thread);
    }
}
