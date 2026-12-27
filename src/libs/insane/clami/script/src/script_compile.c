/**
 * @file script_compile.c
 * @brief Parser / lexer / expression-evaluator bodies.
 *
 * The compile-side cycle members that do not cross into the runtime
 * side (ExecuteStep, Compile, CompileStep, Tick and the Handle* family
 * live in script_dispatch.c / script_handlers.c / script_tick.c).
 *
 * Functions in this TU:
 *   - script_GetNextToken_51A398    (lexer entry; depth 1)
 *   - script_ParseIdentifier_51A841 (depth 1)
 *   - script_ParseDeclDelim_51ABFE  (depth 1)
 *   - script_ParseMiscBlock_51A05B  (depth 1)
 *   - script_ParseCallDelim_51C12C  (depth 1)
 *   - script_ParseOperator_51BC84   (depth 1)
 *   - script_InternString_518207    (depth 1)
 *   - script_ResolveVar_518BCB      (depth 1)
 *   - script_ReduceStack_518E5D     (depth 1)
 *   - script_EvalOperator_51927D    (depth 0)
 *   - script_EvalExpression_51ADF5  (depth 2)
 *   - script_CompileStatement_51380B(depth: cycle-bound; pure frame
 *                                    stack mutation, no runtime calls)
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lecshare/types.h"
#include "lecshare/log.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Operator precedence + right-assoc tables (CODE.C @ 0x633A90 /     */
/*  0x633AD0 / 0x633B10).                                              */
/* ------------------------------------------------------------------ */

/* script_OpRightAssoc_633A90: 64-byte table indexed by token id.
 * 1 = right-associative (assignment family + unary), 0 = left.
 * Both this table and the precedence table below begin with a 0x00, so the
 * data exporter -- which renders byte arrays as C string literals --
 * terminated on the first byte and emitted "". They were reconstructed by
 * inference, and the reconstruction ended each run six entries early: token
 * ids 54..59 are right-associative here and precedence 2 below. Both rows
 * are now transcribed straight from the EXE. */
const char script_OpRightAssoc_633A90[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  0,  0,  0,  0,  1,  1,
     1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
     1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  0,  0,  0,  0
};

/* script_OpPrecedence_633AD0: 64-byte table indexed by token id.
 * Higher number = higher precedence. */
const char script_OpPrecedence_633AD0[64] = {
     0, 14, 14, 14, 14, 13, 13, 13, 12, 12, 11, 11, 10, 10, 10, 10,
     9,  9,  8,  7,  6,  5,  4,  3,  3,  2, 15,  0,  0,  0,  0,  2,
     2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,
     2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  0,  0,  0,  0
};

/* script_TypeSizes_633B10: 16-byte size table. Element bytes per
 * variable type. Type 0..3 = char/uchar/short/ushort, 4..13 = int /
 * pointer types (4 bytes), 14..15 = string handle (1 byte each). */
const unsigned char script_TypeSizes_633B10[16] = {
    1, 1, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 1, 1
};

/* Rewind checkpoint used by EvalExpression to backtrack
 * compile-output pointer when an identifier turns out to be a
 * builtin func or const. */
int script_CompileCheckpoint_6B4954;

/* Last-popped frame state, written and read by ExecuteStep. */
int script_LastFrameState_6B496C;

/* ------------------------------------------------------------------ */
/*  Local string literals.                                              */
/* ------------------------------------------------------------------ */

static char STRING_08X_633D18[]                   = "$STRING_%08X";
static char SORRY_NOT_IMPLEMENTED_YET_633CD8[]     = "Sorry, not implemented yet";
static char UNKNOWN_OPERAND_S_633D44[]             = "Unknown operand '%s'";
static char LX_634158[]                            = "%lx";
static char LO_63415C[]                            = "%lo";
static char LD_634160[]                            = "%ld";

/* ------------------------------------------------------------------ */
/*  Compile-output emit helpers (avoid the 4-line write-a-byte         */
/*  pattern that recurs throughout the parser).                        */
/* ------------------------------------------------------------------ */

static inline int script_compile_putc(unsigned char b)
{
    if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }
    *(unsigned char *)(script_CompileOutputBase_6B4960
                       + (*script_CompileOutputPtr_6B4964)++) = b;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  ResolveVar                                                         */
/* ------------------------------------------------------------------ */

int __cdecl script_ResolveVar_518BCB(struct script_thread *thread,
                                      char *name,
                                      int nameLen,
                                      int arrayIdx,
                                      int isDeref,
                                      int *outValue)
{
    int    delta;
    int    Count;
    int    v7;
    char   Destination[80];
    void **v11;
    int    v12 = 0;       /* outType from VarFetchN */
    int    v13 = 0;       /* outCount from VarFetchN */
    int    isArray;

    delta = (thread->frames[thread->frameStackPtr].flags & SCRIPT_FRAME_INCREMENT) != 0;
    if ((thread->frames[thread->frameStackPtr].flags & SCRIPT_FRAME_DECREMENT) != 0)
    {
        delta = -1;
    }
    if (thread->frames[thread->frameStackPtr + 1].result) {
        return 0;
    }
    v11 = script_SymtablePtr_6B4970->VarFetchN_51294D(
        thread->runtimeScope, name, &v12, &v13, (size_t)nameLen);
    if (!v11) {
        Count = (nameLen <= (int)sizeof(Destination) - 1) ? nameLen : (int)sizeof(Destination) - 1;
        strncpy(Destination, name, (size_t)Count);
        v7 = (nameLen <= (int)sizeof(Destination) - 1) ? nameLen : (int)sizeof(Destination) - 1;
        Destination[v7] = 0;
        lec_LogMessage_550950(UNKNOWN_OPERAND_S_633D44, Destination);
        return SCRIPT_ERROR_UNKNOWN_VARIABLE;
    }
    isArray = v13 > 1;
    if (isArray && !isDeref) {
        if ((thread->frames[thread->frameStackPtr].flags & (SCRIPT_FRAME_INCREMENT | SCRIPT_FRAME_DECREMENT)) != 0)
        {
            return SCRIPT_ERROR_POINTER_EXPECTED;
        }
        *outValue = (int)(intptr_t)v11;
        return 0;
    }
    if (isArray || !isDeref) {
        *outValue = delta + script_SymtablePtr_6B4970->VarGetVal_512A8A(
                                v11, arrayIdx);
        if (delta) {
            script_SymtablePtr_6B4970->VarSetVal_512BBF(
                v11, arrayIdx, *outValue);
        }
        return 0;
    }
    switch (v12) {
        case SYMTABLE_TYPE_PCHAR:
            *outValue = delta + *((char *)*v11 + arrayIdx);
            if (delta) {
                *((unsigned char *)*v11 + arrayIdx) = (unsigned char)*outValue;
            }
            return 0;
        case SYMTABLE_TYPE_PSHORT:
            *outValue = delta + *((short *)*v11 + arrayIdx);
            if (delta) {
                *((short *)*v11 + arrayIdx) = (short)*outValue;
            }
            return 0;
        case SYMTABLE_TYPE_PLONG:
        case SYMTABLE_TYPE_PINT:
            *outValue = delta + *((int *)*v11 + arrayIdx);
            if (delta) {
                *((int *)*v11 + arrayIdx) = *outValue;
            }
            return 0;
        default:
            return SCRIPT_ERROR_POINTER_EXPECTED;
    }
}

/* ------------------------------------------------------------------ */
/*  InternString                                                       */
/* ------------------------------------------------------------------ */

int __cdecl script_InternString_518207(struct script_thread *thread,
                                        char *strData,
                                        int strLen,
                                        int *outPtr)
{
    int    v5;
    int    v6;
    int    v7;
    int    j;
    int    v9;
    int    v10;
    char   Buffer[40];
    int    i;
    int    v13;
    int   *v14;
    unsigned char v15[4];

    (void)thread;

    if (strLen < 8) {
        v13 = strLen << 12;
        for (i = 0; i < strLen; ++i) {
            v13 += (unsigned char)strData[i];
        }
    } else {
        v13 = *(int *)&strData[strLen - 4]
            + *(int *)strData
            + (strLen << 12);
    }

    for (i = 0; ; ++i) {
        sprintf(Buffer, STRING_08X_633D18, i + v13);
        v14 = (int *)script_SymtablePtr_6B4970->VarFetch_512923(
                  0, Buffer, 0, (int *)v15);
        if (!v14) {
            break;
        }
        if (v13 == *v14 && strLen == v14[1]) {
            v9 = 0;
            for (j = 0; v9 < strLen; ++j) {
                v10 = strData[v9];
                if (v10 == '\\' && v9 < strLen - 1)
                {
                    switch (strData[v9 + 1]) {
                        case '0': case '1': case '2':
                            if (v9 < strLen - 3) {
                                v10 = (strData[v9 + 3] - '0') | (8 * strData[v9 + 2] - 8 * '0') |
                                      ((strData[v9 + 1] - '0') << 6);
                                v9 += 3;
                            }
                            break;
                        case '\\': ++v9; break;
                        case 'n':
                            ++v9;
                            v10 = '\n';
                            break;
                        case 'r':
                            ++v9;
                            v10 = '\r';
                            break;
                        case 't':
                            ++v9;
                            v10 = '\t';
                            break;
                        default: break;
                    }
                }
                if (*((char *)v14 + j + 8) != v10) {
                    break;
                }
                ++v9;
            }
            if (v9 >= strLen) {
                *outPtr = (int)(intptr_t)(v14 + 2);
                return 0;
            }
            break;
        }
    }

    v14 = (int *)script_SymtablePtr_6B4970->VarAlloc_5125C1(0, Buffer, SYMTABLE_TYPE_DATA, strLen + 9);
    if (!v14) {
        return SCRIPT_ERROR_NO_MEMORY;
    }
    *v14    = v13;
    v14[1]  = strLen;
    v6 = 0;
    v5 = 0;
    while (v6 < strLen) {
        v7 = (unsigned char)strData[v6];
        if (v7 == '\\' && v6 < strLen - 1)
        {
            switch (strData[v6 + 1]) {
                case '0': case '1': case '2':
                    if (v6 < strLen - 3) {
                        v7 = (strData[v6 + 3] - '0') | (8 * strData[v6 + 2] + 0x80) | ((strData[v6 + 1] - '0') << 6);
                        v7 &= 0xFF;
                        v6 += 3;
                    }
                    break;
                case '\\': ++v6; break;
                case 'n':
                    ++v6;
                    v7 = '\n';
                    break;
                case 'r':
                    ++v6;
                    v7 = '\r';
                    break;
                case 't':
                    ++v6;
                    v7 = '\t';
                    break;
                default: break;
            }
        }
        *((unsigned char *)v14 + v5 + 8) = (unsigned char)v7;
        ++v6;
        ++v5;
    }
    *((unsigned char *)v14 + v5 + 8) = 0;
    *outPtr = (int)(intptr_t)(v14 + 2);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  EvalOperator                                                       */
/* ------------------------------------------------------------------ */

/** @brief Divides as `/` does. Guard: -2147483648 / -1 has no result in 32 bits and stopped the game; it stays. */
static int script_Divide(int dividend, int divisor)
{
    return divisor == -1 ? (int)(0u - (unsigned int)dividend) : dividend / divisor;
}

/** @brief Gives the remainder as `%` does. Guard: the remainder of a division by -1 is 0 without a division. */
static int script_Remainder(int dividend, int divisor)
{
    return divisor == -1 ? 0 : dividend % divisor;
}

int __cdecl script_EvalOperator_51927D(struct script_thread *thread, int lhsIdx, int rhsIdx, int opIdx, int *outValue)
{
    struct script_ctrl_frame *frame = &thread->ctrl[thread->frameStackPtr];
    int *lhsVar;
    int *rhsVar;
    int lhsValue = frame->operands[lhsIdx].resolvedValue;
    int rhsValue = frame->operands[rhsIdx].resolvedValue;
    int op = frame->operators[opIdx];
    int value = 0;
    int varType = 0;
    int varCount = 0;
    int lhsElemIdx;
    int rhsElemIdx;
    int lhsIndexed;
    int rhsIndexed;
    int isArray;

    if (op >= SCRIPT_OP_COMPOUND || op == SCRIPT_OP_ASSIGN)
    {
        /* An assignment; the compound ones are the operator + SCRIPT_OP_COMPOUND. */
        if (frame->operands[lhsIdx].nameOffset < 0)
        {
            return SCRIPT_ERROR_NOT_ASSIGNABLE;
        }

        lhsVar = script_SymtablePtr_6B4970->VarFetchN_51294D(
            thread->runtimeScope, &thread->codeBase[frame->operands[lhsIdx].nameOffset], &varType, &varCount,
            (size_t)frame->operands[lhsIdx].nameLength);

        if (!lhsVar)
        {
            return SCRIPT_ERROR_UNKNOWN_VARIABLE;
        }

        lhsIndexed = frame->operands[lhsIdx].arrayIndex >= 0;
        isArray = varCount > 1;
        lhsElemIdx = lhsIndexed ? frame->operands[lhsIdx].arrayIndex : 0;

        if (op >= SCRIPT_OP_COMPOUND)
        {
            op -= SCRIPT_OP_COMPOUND;
        }

        lhsValue = script_SymtablePtr_6B4970->VarGetVal_512A8A(lhsVar, lhsElemIdx);

        if ((op == SCRIPT_OP_DIVIDE || op == SCRIPT_OP_REMAINDER) && !rhsValue)
        {
            return SCRIPT_ERROR_DIVISION_BY_ZERO;
        }

        switch (op)
        {
            case SCRIPT_OP_MULTIPLY:
                value = rhsValue * lhsValue;
                break;
            case SCRIPT_OP_DIVIDE:
                value = script_Divide(lhsValue, rhsValue);
                break;
            case SCRIPT_OP_REMAINDER:
                value = script_Remainder(lhsValue, rhsValue);
                break;
            case SCRIPT_OP_ADD:
                value = rhsValue + lhsValue;
                break;
            case SCRIPT_OP_SUBTRACT:
                value = lhsValue - rhsValue;
                break;
            case SCRIPT_OP_SHIFT_LEFT:
                value = lhsValue << rhsValue;
                break;
            case SCRIPT_OP_SHIFT_RIGHT:
                value = lhsValue >> rhsValue;
                break;
            case SCRIPT_OP_BIT_AND:
                value = rhsValue & lhsValue;
                break;
            case SCRIPT_OP_BIT_XOR:
                value = rhsValue ^ lhsValue;
                break;
            case SCRIPT_OP_BIT_OR:
                value = rhsValue | lhsValue;
                break;
            case SCRIPT_OP_ASSIGN:
                value = rhsValue;
                break;
            default:
                break;
        }

        if (isArray && !lhsIndexed)
        {
            return SCRIPT_ERROR_POINTER_EXPECTED;
        }

        if (isArray || !lhsIndexed)
        {
            if (script_SymtablePtr_6B4970->VarSetVal_512BBF(lhsVar, lhsElemIdx, value))
            {
                return SCRIPT_ERROR_NOT_STORED;
            }
        }
        else
        {
            /* An element of the memory that a pointer variable points to. */
            switch (varType)
            {
                case SYMTABLE_TYPE_PCHAR:
                    ((unsigned char *)(intptr_t)*lhsVar)[lhsElemIdx] = (unsigned char)value;
                    break;
                case SYMTABLE_TYPE_PSHORT:
                    ((short *)(intptr_t)*lhsVar)[lhsElemIdx] = (short)value;
                    break;
                case SYMTABLE_TYPE_PLONG:
                case SYMTABLE_TYPE_PINT:
                    ((int *)(intptr_t)*lhsVar)[lhsElemIdx] = value;
                    break;
                default:
                    break;
            }
        }
    }
    else if (op == SCRIPT_OP_ADDRESS)
    {
        /* The address of a variable or element. */
        if (frame->operands[rhsIdx].nameOffset < 0)
        {
            return SCRIPT_ERROR_NO_ADDRESS;
        }

        rhsVar = script_SymtablePtr_6B4970->VarFetchN_51294D(
            thread->runtimeScope, &thread->codeBase[frame->operands[rhsIdx].nameOffset], &varType, &varCount,
            (size_t)frame->operands[rhsIdx].nameLength);

        if (!rhsVar)
        {
            return SCRIPT_ERROR_UNKNOWN_VARIABLE;
        }

        rhsIndexed = frame->operands[rhsIdx].arrayIndex >= 0;
        isArray = varCount > 1;
        rhsElemIdx = rhsIndexed ? frame->operands[rhsIdx].arrayIndex : 0;

        if (isArray)
        {
            if (rhsElemIdx >= varCount)
            {
                return SCRIPT_ERROR_INDEX_RANGE;
            }

            *outValue = (int)(intptr_t)rhsVar + script_TypeSizes_633B10[varType] * rhsElemIdx;
            return 0;
        }

        if (!rhsIndexed)
        {
            *outValue = (int)(intptr_t)rhsVar;
            return 0;
        }

        switch (varType)
        {
            case SYMTABLE_TYPE_PCHAR:
                *outValue = *rhsVar + rhsElemIdx;
                return 0;
            case SYMTABLE_TYPE_PSHORT:
                *outValue = *rhsVar + 2 * rhsElemIdx;
                return 0;
            case SYMTABLE_TYPE_PLONG:
            case SYMTABLE_TYPE_PINT:
                *outValue = *rhsVar + 4 * rhsElemIdx;
                return 0;
            default:
                return SCRIPT_ERROR_POINTER_EXPECTED;
        }
    }
    else if (op == SCRIPT_OP_COLON)
    {
        /* The ':' of a '?:' pair: the condition is the operand below the true branch. */
        if (opIdx < 1 || lhsIdx < 1 || frame->operators[opIdx - 1] != SCRIPT_OP_QUESTION)
        {
            return SCRIPT_ERROR_BAD_CONDITIONAL;
        }

        *outValue = frame->operands[lhsIdx - 1].resolvedValue ? lhsValue : rhsValue;
        return 0;
    }

    /* Guard: a division by 0 ends the script, as it does for the compound assignments. */
    if ((op == SCRIPT_OP_DIVIDE || op == SCRIPT_OP_REMAINDER) && !rhsValue)
    {
        return SCRIPT_ERROR_DIVISION_BY_ZERO;
    }

    switch (op)
    {
        case SCRIPT_OP_NOT:
            value = rhsValue == 0;
            break;
        case SCRIPT_OP_COMPLEMENT:
            value = ~rhsValue;
            break;
        case SCRIPT_OP_NEGATE:
            value = -rhsValue;
            break;
        case SCRIPT_OP_MULTIPLY:
            value = rhsValue * lhsValue;
            break;
        case SCRIPT_OP_DIVIDE:
            value = script_Divide(lhsValue, rhsValue);
            break;
        case SCRIPT_OP_REMAINDER:
            value = script_Remainder(lhsValue, rhsValue);
            break;
        case SCRIPT_OP_ADD:
            value = rhsValue + lhsValue;
            break;
        case SCRIPT_OP_SUBTRACT:
            value = lhsValue - rhsValue;
            break;
        case SCRIPT_OP_SHIFT_LEFT:
            value = lhsValue << rhsValue;
            break;
        case SCRIPT_OP_SHIFT_RIGHT:
            value = lhsValue >> rhsValue;
            break;
        case SCRIPT_OP_LESS:
            value = lhsValue < rhsValue;
            break;
        case SCRIPT_OP_LESS_EQUAL:
            value = lhsValue <= rhsValue;
            break;
        case SCRIPT_OP_GREATER:
            value = lhsValue > rhsValue;
            break;
        case SCRIPT_OP_GREATER_EQUAL:
            value = lhsValue >= rhsValue;
            break;
        case SCRIPT_OP_EQUAL:
            value = lhsValue == rhsValue;
            break;
        case SCRIPT_OP_NOT_EQUAL:
            value = lhsValue != rhsValue;
            break;
        case SCRIPT_OP_BIT_AND:
            value = rhsValue & lhsValue;
            break;
        case SCRIPT_OP_BIT_XOR:
            value = rhsValue ^ lhsValue;
            break;
        case SCRIPT_OP_BIT_OR:
            value = rhsValue | lhsValue;
            break;
        case SCRIPT_OP_AND:
            value = lhsValue && rhsValue;
            break;
        case SCRIPT_OP_OR:
            value = lhsValue || rhsValue;
            break;
        case SCRIPT_OP_QUESTION:
            value = rhsValue;
            break;
        default:
            break;
    }

    *outValue = value;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  ReduceStack                                                         */
/* ------------------------------------------------------------------ */

int __cdecl script_ReduceStack_518E5D(struct script_thread *thread, int token)
{
    int v3;
    int i;
    struct script_ctrl_frame *cf = &thread->ctrl[thread->frameStackPtr];

    for (i = 1; cf->operandPtr >= 2
                /* Reduce only while the top two operands (operandPtr-1 and
          * operandPtr-2) carry the same scopeMarker. */
                && cf->operands[cf->operandPtr - 1].scopeMarker == cf->operands[cf->operandPtr - 2].scopeMarker &&
                ((token == SCRIPT_OP_CLOSE && i) || token == SCRIPT_OP_END ||
                 script_OpPrecedence_633AD0[token] <
                     script_OpPrecedence_633AD0[(unsigned char)cf->operators[cf->operatorPtr - 1]] ||
                 (script_OpPrecedence_633AD0[token] ==
                      script_OpPrecedence_633AD0[(unsigned char)cf->operators[cf->operatorPtr - 1]] &&
                  !script_OpRightAssoc_633A90[(unsigned char)cf->operators[cf->operatorPtr - 1]]));
         i = 0)
    {
        if (!thread->frames[thread->frameStackPtr + 1].result) {
            v3 = script_EvalOperator_51927D(
                thread,
                cf->operandPtr - 2,
                cf->operandPtr - 1,
                cf->operatorPtr - 1,
                &cf->operands[cf->operandPtr - 2].resolvedValue);
            if (v3) {
                return v3;
            }
        }
        /* The result lands in operands[operandPtr-2] (EvalOperator's
         * outValue); that slot becomes a temp (nameOffset = -1) in the
         * current scope. */
        cf->operands[cf->operandPtr - 2].scopeMarker = cf->scopeCounter;
        cf->operands[cf->operandPtr - 2].nameOffset  = -1;
        --cf->operatorPtr;
        --cf->operandPtr;
    }
    /* The top operand (operandPtr-1) moves to the current scope. */
    cf->operands[cf->operandPtr - 1].scopeMarker = cf->scopeCounter;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Lexer: GetNextToken                                                */
/* ------------------------------------------------------------------ */

int __cdecl script_GetNextToken_51A398(struct script_thread *thread, int peekOnly)
{
    int   result;
    int   v3;
    int   v4;
    int   v5;
    int   v6;
    int   i;
    char *ip;

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        if (script_CheckBytecodeJump_51A7B2(thread, peekOnly)) {
            return SCRIPT_TOKEN_JUMP;
        }
        v5 = *((unsigned char *)thread->ip + 2);
        if (!peekOnly) {
            thread->ip += 4;
        }
        return v5;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    ip = thread->ip;
    switch (*thread->ip) {
        case '{':
            ++thread->ip;
            v6 = SCRIPT_TOKEN_BLOCK_BEGIN;
            break;
        case '}':
            ++thread->ip;
            v6 = SCRIPT_TOKEN_BLOCK_END;
            break;
        case ')':
            ++thread->ip;
            v6 = SCRIPT_TOKEN_CLOSE;
            break;
        default:
            for (i = 0; ; ++i) {
                unsigned char follow;
                if (i >= SCRIPT_KEYWORD_COUNT)
                {
                    v6 = SCRIPT_TOKEN_EXPRESSION;
                    goto LABEL_40;
                }
                if (strncmp(thread->ip,
                            script_KeywordTable_633B20[i].keyword,
                            (size_t)script_KeywordTable_633B20[i].length) != 0)
                {
                    continue;
                }
                follow = (unsigned char)
                    thread->ip[script_KeywordTable_633B20[i].length];
                if (((follow >= 'a') && (follow <= 'z')) || ((follow >= 'A') && (follow <= 'Z')) ||
                    ((follow >= '0') && (follow <= '9')) || follow == '_')
                {
                    continue;
                }
                break;
            }
            thread->ip += script_KeywordTable_633B20[i].length;
            switch (i) {
                case SCRIPT_TOKEN_FOR:
                case SCRIPT_TOKEN_IF:
                case SCRIPT_TOKEN_WHILE:
                    if (script_SkipWhitespace_51A229(thread)) {
                        result = SCRIPT_ERROR_END_OF_CODE;
                    } else {
                        v3 = *(unsigned char *)thread->ip++;
                        if (v3 == '(')
                        {
                            v6 = i;
                            goto LABEL_40;
                        }
                        result = SCRIPT_ERROR_OPEN_EXPECTED;
                    }
                    break;
                case SCRIPT_TOKEN_BREAK:
                case SCRIPT_TOKEN_CONTINUE:
                    if (script_SkipWhitespace_51A229(thread)) {
                        result = SCRIPT_ERROR_END_OF_CODE;
                    } else {
                        v4 = *(unsigned char *)thread->ip++;
                        if (v4 == ';')
                        {
                            v6 = i;
                            goto LABEL_40;
                        }
                        result = SCRIPT_ERROR_SEMICOLON_EXPECTED;
                    }
                    break;
                default:
                    v6 = i;
                    goto LABEL_40;
            }
            return result;
    }

LABEL_40:
    if (script_IsCompiling_6B4974 && !peekOnly) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('s') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)v6) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('\n') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    if (peekOnly) {
        thread->ip = ip;
    }
    return v6;
}

/* ------------------------------------------------------------------ */
/*  Parser: ParseMiscBlock                                             */
/* ------------------------------------------------------------------ */

int __cdecl script_ParseMiscBlock_51A05B(struct script_thread *thread,
                                          int *outOffset, int *outLen)
{
    int v4;
    int v5;

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        thread->ip += 3;
        return 1;
    }
    *outOffset = (int)(thread->ip - thread->codeBase);
    do {
        if (script_SkipWhitespace_51A229(thread)) {
            return SCRIPT_ERROR_END_OF_CODE;
        }
        v4 = *(unsigned char *)thread->ip++;
    } while (v4 != '{');

    v5 = 1;
    while (v5) {
        if (script_SkipWhitespace_51A229(thread)) {
            return SCRIPT_ERROR_END_OF_CODE;
        }
        if (*thread->ip == '{')
        {
            ++v5;
        }
        else if (*thread->ip == '}')
        {
            --v5;
        }
        ++thread->ip;
    }
    *outLen = (int)(thread->ip - thread->codeBase) - *outOffset;
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('p') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('\n') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Parser: ParseIdentifier                                            */
/* ------------------------------------------------------------------ */

int __cdecl script_ParseIdentifier_51A841(struct script_thread *thread,
                                           int *outOffset,
                                           unsigned int *outLen)
{
    int v4;
    int v6;

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        int v5 = *((unsigned char *)thread->ip + 2);
        *outLen    = *((unsigned char *)thread->ip + 3);
        *outOffset = (int)(thread->ip - thread->codeBase + 4);
        thread->ip += *outLen + 4;
        return v5;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    *outOffset = (int)(thread->ip - thread->codeBase);
    while (thread->ip < thread->codeEnd &&
           (((*(unsigned char *)thread->ip >= 'a') && (*(unsigned char *)thread->ip <= 'z')) ||
            ((*(unsigned char *)thread->ip >= 'A') && (*(unsigned char *)thread->ip <= 'Z')) ||
            ((*(unsigned char *)thread->ip >= '0') && (*(unsigned char *)thread->ip <= '9')) || *thread->ip == '_'))
    {
        ++thread->ip;
    }
    *outLen = (unsigned int)((thread->ip - thread->codeBase) - *outOffset);
    if (!*outLen) {
        return SCRIPT_ERROR_NAME_EXPECTED;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        v6 = SCRIPT_NAME_END_OTHER;
    } else {
        v4 = *(unsigned char *)thread->ip++;
        switch (v4) {
            case '(':
                v6 = SCRIPT_NAME_END_CALL;
                break;
            case ')':
                v6 = SCRIPT_NAME_END_CLOSE;
                break;
            case ',':
                v6 = SCRIPT_NAME_END_COMMA;
                break;
            case ';':
                v6 = SCRIPT_NAME_END_SEMICOLON;
                break;
            case '=':
                v6 = SCRIPT_NAME_END_ASSIGN;
                break;
            case '[':
                v6 = SCRIPT_NAME_END_INDEX;
                break;
            case ']':
                v6 = SCRIPT_NAME_END_INDEX_CLOSE;
                break;
            default:
                --thread->ip;
                v6 = SCRIPT_NAME_END_OTHER;
                break;
        }
    }
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('y') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)v6) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)*outLen) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if ((int)(*outLen + *script_CompileOutputPtr_6B4964)
                > script_CompileOutputLimit_6B4968) {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        memcpy(&script_CompileOutputBase_6B4960[*script_CompileOutputPtr_6B4964],
               &thread->codeBase[*outOffset],
               *outLen);
        *script_CompileOutputPtr_6B4964 += *outLen;
    }
    return v6;
}

/* ------------------------------------------------------------------ */
/*  Parser: ParseDeclDelim                                             */
/* ------------------------------------------------------------------ */

int __cdecl script_ParseDeclDelim_51ABFE(struct script_thread *thread)
{
    int   v2;
    int v3 = SCRIPT_DECLARATION_OTHER;
    char *ip = thread->ip;

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        int v4 = *((unsigned char *)thread->ip + 2);
        thread->ip += 3;
        return v4;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    v2 = *(unsigned char *)thread->ip++;
    switch (v2) {
        case ',':
            v3 = SCRIPT_DECLARATION_COMMA;
            goto LABEL_21;
        case ';':
            v3 = SCRIPT_DECLARATION_SEMICOLON;
            goto LABEL_21;
        case '=':
            if (script_SkipWhitespace_51A229(thread)) {
                return SCRIPT_ERROR_END_OF_CODE;
            }
            if (*thread->ip == '{')
            {
                ++thread->ip;
                v3 = SCRIPT_DECLARATION_LIST;
                goto LABEL_21;
            }
            if (*thread->ip == '"')
            {
                v3 = SCRIPT_DECLARATION_TEXT;
                goto LABEL_21;
            }
            ++thread->ip;
            break;
    }
    thread->ip = ip;
LABEL_21:
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('d') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)v3) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    return v3;
}

/* ------------------------------------------------------------------ */
/*  Parser: ParseCallDelim                                             */
/* ------------------------------------------------------------------ */

int __cdecl script_ParseCallDelim_51C12C(struct script_thread *thread, int parenMode)
{
    int  v4;
    int  v5;
    char v3;

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        v4 = script_CheckBytecodeJump_51A7B2(thread, 0);
        if (!v4) {
            v4 = *((unsigned char *)thread->ip + 2);
            thread->ip += 3;
        }
        return v4;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    switch (*thread->ip) {
        case ')':
            if (parenMode) {
                v5 = SCRIPT_DELIMITER_NONE;
                break;
            }
            ++thread->ip;
            v5 = SCRIPT_DELIMITER_CLOSE;
            break;
        case ',':
            ++thread->ip;
            v5 = SCRIPT_DELIMITER_COMMA;
            break;
        case ';':
            ++thread->ip;
            v5 = SCRIPT_DELIMITER_SEMICOLON;
            break;
        case ']':
            ++thread->ip;
            v5 = SCRIPT_DELIMITER_INDEX_CLOSE;
            break;
        case '}':
            ++thread->ip;
            if (script_SkipWhitespace_51A229(thread)) {
                return SCRIPT_ERROR_SEMICOLON_EXPECTED;
            }
            v3 = *thread->ip;
            if (v3 == ',')
            {
                ++thread->ip;
                v5 = SCRIPT_DELIMITER_LIST_COMMA;
            }
            else if (v3 == ';')
            {
                ++thread->ip;
                v5 = SCRIPT_DELIMITER_LIST_SEMICOLON;
            }
            else
            {
                return SCRIPT_ERROR_SEMICOLON_EXPECTED;
            }
            break;
        default:
            v5 = SCRIPT_DELIMITER_NONE;
            break;
    }
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('t') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)v5) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    return v5;
}

/* ------------------------------------------------------------------ */
/*  Parser: ParseOperator                                              */
/* ------------------------------------------------------------------ */

int __cdecl script_ParseOperator_51BC84(struct script_thread *thread, int isUnary)
{
    int v3;
    int v5 = 0;
    int compound_eligible = 0;

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        int v4 = *((unsigned char *)thread->ip + 2);
        thread->ip += 3;
        return v4;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    v3 = *(unsigned char *)thread->ip++;
    switch (v3) {
        case '!':
            if (*thread->ip == '=')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_NOT_EQUAL;
            }
            else
            {
                v5 = SCRIPT_OP_NOT;
            }
            break;
        case '%':
            v5 = SCRIPT_OP_REMAINDER;
            compound_eligible = 1;
            break;
        case '&':
            if (*thread->ip == '&')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_AND;
                break;
            }
            if (isUnary)
            {
                v5 = SCRIPT_OP_ADDRESS;
                break;
            }
            v5 = SCRIPT_OP_BIT_AND;
            compound_eligible = 1;
            break;
        case ')':
            v5 = SCRIPT_OP_CLOSE;
            break;
        case '*':
            v5 = SCRIPT_OP_MULTIPLY;
            compound_eligible = 1;
            break;
        case '+':
            if (*thread->ip == '+')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_INCREMENT;
                break;
            }
            v5 = SCRIPT_OP_ADD;
            compound_eligible = 1;
            break;
        case '-':
            if (*thread->ip == '-')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_DECREMENT;
                break;
            }
            if (isUnary)
            {
                v5 = SCRIPT_OP_NEGATE;
                break;
            }
            v5 = SCRIPT_OP_SUBTRACT;
            compound_eligible = 1;
            break;
        case '/':
            v5 = SCRIPT_OP_DIVIDE;
            compound_eligible = 1;
            break;
        case ':':
            v5 = SCRIPT_OP_COLON;
            break;
        case '<':
            if (*thread->ip == '=')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_LESS_EQUAL;
                break;
            }
            if (*thread->ip == '<')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_SHIFT_LEFT;
                compound_eligible = 1;
                break;
            }
            v5 = SCRIPT_OP_LESS;
            break;
        case '=':
            if (*thread->ip == '=')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_EQUAL;
            }
            else
            {
                v5 = SCRIPT_OP_ASSIGN;
            }
            break;
        case '>':
            if (*thread->ip == '=')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_GREATER_EQUAL;
                break;
            }
            if (*thread->ip == '>')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_SHIFT_RIGHT;
                compound_eligible = 1;
                break;
            }
            v5 = SCRIPT_OP_GREATER;
            break;
        case '?':
            v5 = SCRIPT_OP_QUESTION;
            break;
        case '^':
            v5 = SCRIPT_OP_BIT_XOR;
            compound_eligible = 1;
            break;
        case '|':
            if (*thread->ip == '|')
            {
                ++thread->ip;
                v5 = SCRIPT_OP_OR;
            }
            else
            {
                v5 = SCRIPT_OP_BIT_OR;
                compound_eligible = 1;
            }
            break;
        case '~':
            v5 = SCRIPT_OP_COMPLEMENT;
            break;
        default:
            return SCRIPT_ERROR_BAD_OPERATOR;
    }
    if (compound_eligible && *thread->ip == '=')
    {
        ++thread->ip;
        v5 += SCRIPT_OP_COMPOUND;
    }
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('o') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)v5) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    return v5;
}

/* ------------------------------------------------------------------ */
/*  EvalExpression                                                      */
/* ------------------------------------------------------------------ */

int __cdecl script_EvalExpression_51ADF5(struct script_thread *thread,
                                          int *outData1,
                                          unsigned int *outData2)
{
    int    result;
    int    v4;
    int    v5;
    signed v6;
    int    v7;
    int    v8;
    int    j;
    int    i;
    int    v11;
    int    v12;
    int    v13;
    char  *Buffer;
    int    v17 = 0;       /* "saw bytecode prefix" */
    int    v18 = 0;       /* numeric scratch */

    if (thread->ip >= thread->codeEnd) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        v17 = 1;
        switch (thread->ip[1]) {
            case 'f':
                *outData1 = *((unsigned short *)thread->ip + 1);
                thread->ip += 4;
                return SCRIPT_OPERAND_FUNCTION;
            case 'i':
                v11 = *((unsigned char *)thread->ip + 2);
                thread->ip += 3;
                return v11;
            case 'k':
                *outData1 = *(int *)(thread->ip + 2);
                thread->ip += 8;
                return SCRIPT_OPERAND_VALUE;
            case 'q':
                *outData2 = *((unsigned short *)thread->ip + 1);
                *outData1 = (int)(thread->ip - thread->codeBase + 4);
                thread->ip += *outData2 + 5;
                return SCRIPT_OPERAND_COMPILED_TEXT;
            default:
                goto LABEL_90;
        }
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return SCRIPT_ERROR_END_OF_CODE;
    }
    if (*thread->ip == '-' && thread->ip[1] == '-')
    {
        thread->ip += 2;
        v12 = SCRIPT_OPERAND_DECREMENT;
        goto LABEL_135;
    }
    if (*thread->ip == '+' && thread->ip[1] == '+')
    {
        thread->ip += 2;
        v12 = SCRIPT_OPERAND_INCREMENT;
        goto LABEL_135;
    }
    switch (*thread->ip) {
        case '(':
            ++thread->ip;
            v12 = SCRIPT_OPERAND_PAREN;
            goto LABEL_135;
        case '~':
            v12 = SCRIPT_OPERAND_COMPLEMENT;
            goto LABEL_135_NOIP;
        case '!':
            v12 = SCRIPT_OPERAND_NOT;
            goto LABEL_135_NOIP;
        case '-':
            v12 = SCRIPT_OPERAND_NEGATE;
            goto LABEL_135_NOIP;
        case '&':
            v12 = SCRIPT_OPERAND_ADDRESS;
            goto LABEL_135_NOIP;
    }

    if (((unsigned char)*thread->ip >= '0') && ((unsigned char)*thread->ip <= '9'))
    {
        if (*thread->ip == '0' && thread->ip[1] == 'x')
        {
            thread->ip += 2;
            Buffer = thread->ip;
            while (thread->ip < thread->codeEnd &&
                   (((unsigned char)*thread->ip >= '0' && (unsigned char)*thread->ip <= '9') ||
                    ((unsigned char)*thread->ip >= 'a' && (unsigned char)*thread->ip <= 'f') ||
                    ((unsigned char)*thread->ip >= 'A' && (unsigned char)*thread->ip <= 'F')))
            {
                ++thread->ip;
            }
            if (thread->ip == Buffer)
            {
                return SCRIPT_ERROR_BAD_OPERAND;
            }
            sscanf(Buffer, LX_634158, &v18);
        }
        else if (*thread->ip == '0' && (unsigned char)thread->ip[1] >= '0' && (unsigned char)thread->ip[1] <= '9')
        {
            Buffer = thread->ip;
            while (thread->ip < thread->codeEnd && (unsigned char)*thread->ip >= '0' &&
                   (unsigned char)*thread->ip <= '7')
            {
                ++thread->ip;
            }
            if (thread->ip == Buffer)
            {
                return SCRIPT_ERROR_BAD_OPERAND;
            }
            sscanf(Buffer, LO_63415C, &v18);
        } else {
            Buffer = thread->ip;
            while (thread->ip < thread->codeEnd && (unsigned char)*thread->ip >= '0' &&
                   (unsigned char)*thread->ip <= '9')
            {
                ++thread->ip;
            }
            if (thread->ip == Buffer)
            {
                return SCRIPT_ERROR_BAD_OPERAND;
            }
            sscanf(Buffer, LD_634160, &v18);
        }
        *outData1 = v18;
        goto LABEL_117;
    }

    if (*thread->ip == '\'')
    {
        if (thread->ip[2] == '\'')
        {
            *outData1 = *((unsigned char *)thread->ip + 1);
            thread->ip += 3;
            goto LABEL_117;
        }
        if (thread->ip[1] == '\\' && thread->ip[3] == '\'')
        {
            switch (thread->ip[2]) {
                case '\\':
                    *outData1 = '\\';
                    thread->ip += 4;
                    goto LABEL_117;
                case 'n':
                    *outData1 = '\n';
                    thread->ip += 4;
                    goto LABEL_117;
                case 'r':
                    *outData1 = '\r';
                    thread->ip += 4;
                    goto LABEL_117;
                case 't':
                    *outData1 = '\t';
                    thread->ip += 4;
                    goto LABEL_117;
                default:
                    return SCRIPT_ERROR_SYNTAX;
            }
        }
        if (thread->ip[1] == '\\' && thread->ip[5] == '\'' && (unsigned char)thread->ip[2] >= '0' &&
            (unsigned char)thread->ip[2] <= '2')
        {
            *outData1 = ((unsigned char)thread->ip[4] - '0') | (8 * (unsigned char)thread->ip[3] - 8 * '0') |
                        (((unsigned char)thread->ip[2] - '0') << 6);
            thread->ip += 6;
            goto LABEL_117;
        }
        goto LABEL_90;
    }

    if (*thread->ip != '"')
    {
        goto LABEL_90;
    }

    /* String literal: compile $q + len + payload (escape processing). */
    *outData1 = (int)(++thread->ip - thread->codeBase);
    while (thread->ip < thread->codeEnd && *thread->ip && *thread->ip != '"')
    {
        ++thread->ip;
    }
    if (*thread->ip != '"')
    {
        return SCRIPT_ERROR_QUOTE_MISSING;
    }
    *outData2 = (unsigned int)(thread->ip - &thread->codeBase[*outData1]);
    ++thread->ip;
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('q') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        v4 = *script_CompileOutputPtr_6B4964;
        if (*script_CompileOutputPtr_6B4964 + 2 > script_CompileOutputLimit_6B4968) {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        *(unsigned short *)(script_CompileOutputBase_6B4960
                            + *script_CompileOutputPtr_6B4964) =
            (unsigned short)*outData2;
        *script_CompileOutputPtr_6B4964 += 2;
        v6 = 0;
        v5 = 0;
        while (v6 < (signed)*outData2) {
            v7 = (unsigned char)thread->codeBase[v6 + *outData1];
            if (v7 == '\\' && v6 < (int)(*outData2 - 1))
            {
                switch (thread->codeBase[v6 + 1 + *outData1]) {
                    case '0': case '1': case '2':
                        if (v6 < (int)(*outData2 - 3)) {
                            v7 = ((unsigned char)thread->codeBase[v6 + 3 + *outData1] - '0') |
                                 (8 * (unsigned char)thread->codeBase[v6 + 2 + *outData1] + 0x80) |
                                 (((unsigned char)thread->codeBase[v6 + 1 + *outData1] - '0') << 6);
                            v7 &= 0xFF;
                            v5 += 3;
                            v6 += 3;
                        }
                        break;
                    case '\\': ++v6; ++v5; break;
                    case 'n':
                        ++v6;
                        ++v5;
                        v7 = '\n';
                        break;
                    case 'r':
                        ++v6;
                        ++v5;
                        v7 = '\r';
                        break;
                    case 't':
                        ++v6;
                        ++v5;
                        v7 = '\t';
                        break;
                    default: break;
                }
            }
            if (script_compile_putc((unsigned char)v7) < 0)
            {
                return SCRIPT_ERROR_NO_CODE_SPACE;
            }
            ++v6;
        }
        v8 = *script_CompileOutputPtr_6B4964;
        *script_CompileOutputPtr_6B4964 = v4;
        if (*script_CompileOutputPtr_6B4964 + 2 > script_CompileOutputLimit_6B4968) {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        *(unsigned short *)(script_CompileOutputBase_6B4960
                            + *script_CompileOutputPtr_6B4964) =
            (unsigned short)(*outData2 - v5);
        *script_CompileOutputPtr_6B4964 += 2;
        *script_CompileOutputPtr_6B4964 = v8;
        if (script_compile_putc(0) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    return SCRIPT_OPERAND_TEXT;

LABEL_135_NOIP:
    /* Unary prefix without IP advance (the original advances IP only
     * for '(' via the case above). */
LABEL_135:
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('i') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc((unsigned char)v12) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }
    return v12;

LABEL_117:
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (script_compile_putc('k') < 0)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        if (*script_CompileOutputPtr_6B4964 + 4 > script_CompileOutputLimit_6B4968) {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
        *(int *)(script_CompileOutputBase_6B4960
                 + *script_CompileOutputPtr_6B4964) = *outData1;
        *script_CompileOutputPtr_6B4964 += 6;
    }
    return SCRIPT_OPERAND_VALUE;

LABEL_90:
    if (script_IsCompiling_6B4974) {
        script_CompileCheckpoint_6B4954 = *script_CompileOutputPtr_6B4964;
    }
    v13 = script_ParseIdentifier_51A841(thread, outData1, outData2);
    if (v13 < 0) {
        return v13;
    }
    if (v13 == SCRIPT_NAME_END_CALL)
    {
        if (!v17) {
            for (i = 0; i < script_FuncCount_6B4978; ++i) {
                if (!strncmp(script_FuncsPtr_6B4958[i].name,
                             &thread->codeBase[*outData1],
                             *outData2)
                    && *outData2 == strlen(script_FuncsPtr_6B4958[i].name))
                {
                    *outData1 = i;
                    if (script_IsCompiling_6B4974) {
                        *script_CompileOutputPtr_6B4964 = script_CompileCheckpoint_6B4954;
                        if (script_compile_putc(SCRIPT_CODE_MARK) < 0)
                        {
                            return SCRIPT_ERROR_NO_CODE_SPACE;
                        }
                        if (script_compile_putc('f') < 0)
                        {
                            return SCRIPT_ERROR_NO_CODE_SPACE;
                        }
                        if (*script_CompileOutputPtr_6B4964 + 2
                                > script_CompileOutputLimit_6B4968) {
                            return SCRIPT_ERROR_NO_CODE_SPACE;
                        }
                        *(unsigned short *)(script_CompileOutputBase_6B4960
                                            + *script_CompileOutputPtr_6B4964) =
                            (unsigned short)*outData1;
                        *script_CompileOutputPtr_6B4964 += 2;
                    }
                    return SCRIPT_OPERAND_FUNCTION;
                }
            }
        }
        return SCRIPT_OPERAND_PROCEDURE;
    }
    else if (v13 == SCRIPT_NAME_END_INDEX)
    {
        return SCRIPT_OPERAND_ELEMENT;
    }
    else
    {
        thread->ip = &thread->codeBase[*outData1 + *outData2];
        if (!v17) {
            for (j = 0; j < script_ConstCount_6B497C; ++j) {
                if (*outData2 == strlen(script_ConstsPtr_6B495C[j].name)
                    && !strncmp(&thread->codeBase[*outData1],
                                script_ConstsPtr_6B495C[j].name,
                                *outData2))
                {
                    *outData1 = script_ConstsPtr_6B495C[j].value;
                    if (script_IsCompiling_6B4974) {
                        *script_CompileOutputPtr_6B4964 = script_CompileCheckpoint_6B4954;
                    }
                    goto LABEL_117;
                }
            }
        }
        return SCRIPT_OPERAND_NAME;
    }
    /* unreachable */
    (void)result;
}

/* ------------------------------------------------------------------ */
/*  CompileStatement -- pure frame-stack mutator                       */
/* ------------------------------------------------------------------ */

int __cdecl script_CompileStatement_51380B(struct script_thread *thread, int token)
{
    int result;
    int v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14;

    switch (token) {
        case SCRIPT_TOKEN_FOR:
            v10 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
            {
                thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_FOR;
                thread->frames[thread->frameStackPtr + 1].result = v10 != 0;
                v9 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
                {
                    thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_EXPRESSION;
                    thread->frames[thread->frameStackPtr + 1].result = v9 != 0;
                    result = 0;
                }
                else
                {
                    result = SCRIPT_ERROR_TOO_MANY_STATES;
                }
            }
            else
            {
                result = SCRIPT_ERROR_TOO_MANY_STATES;
            }
            break;
        case SCRIPT_TOKEN_IF:
            v12 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
            {
                thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_IF;
                thread->frames[thread->frameStackPtr + 1].result = v12 != 0;
                v11 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
                {
                    thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_EXPRESSION;
                    thread->frames[thread->frameStackPtr + 1].result = v11 != 0;
                    result = 0;
                }
                else
                {
                    result = SCRIPT_ERROR_TOO_MANY_STATES;
                }
            }
            else
            {
                result = SCRIPT_ERROR_TOO_MANY_STATES;
            }
            break;
        case SCRIPT_TOKEN_WHILE:
            v6 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
            {
                thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_WHILE;
                thread->frames[thread->frameStackPtr + 1].result = v6 != 0;
                thread->frames[thread->frameStackPtr].nameOffset =
                    (int)(thread->ip - thread->codeBase);
                v5 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
                {
                    thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_EXPRESSION;
                    thread->frames[thread->frameStackPtr + 1].result = v5 != 0;
                    result = 0;
                }
                else
                {
                    result = SCRIPT_ERROR_TOO_MANY_STATES;
                }
            }
            else
            {
                result = SCRIPT_ERROR_TOO_MANY_STATES;
            }
            break;
        case SCRIPT_TOKEN_BREAK:
        case SCRIPT_TOKEN_CONTINUE:
        case SCRIPT_TOKEN_GOTO:
        case SCRIPT_TOKEN_UNKNOWN_1E:
            lec_LogMessage_550950(SORRY_NOT_IMPLEMENTED_YET_633CD8);
            result = SCRIPT_ERROR_SYNTAX;
            break;
        case SCRIPT_TOKEN_DO:
            v8 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
            {
                thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_DO;
                thread->frames[thread->frameStackPtr + 1].result = v8 != 0;
                thread->frames[thread->frameStackPtr].nameOffset =
                    (int)(thread->ip - thread->codeBase);
                v7 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
                {
                    thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_STATEMENT;
                    thread->frames[thread->frameStackPtr + 1].result = v7 != 0;
                    result = 0;
                }
                else
                {
                    result = SCRIPT_ERROR_TOO_MANY_STATES;
                }
            }
            else
            {
                result = SCRIPT_ERROR_TOO_MANY_STATES;
            }
            break;
        case SCRIPT_TOKEN_ELSE:
            result = SCRIPT_ERROR_UNEXPECTED_ELSE;
            break;
        case SCRIPT_TOKEN_RETURN:
            v4 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
            {
                thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_RETURN;
                thread->frames[thread->frameStackPtr + 1].result = v4 != 0;
                v3 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
                {
                    thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_EXPRESSION;
                    thread->frames[thread->frameStackPtr + 1].result = v3 != 0;
                    result = 0;
                }
                else
                {
                    result = SCRIPT_ERROR_TOO_MANY_STATES;
                }
            }
            else
            {
                result = SCRIPT_ERROR_TOO_MANY_STATES;
            }
            break;
        case SCRIPT_TOKEN_BLOCK_BEGIN:
            v14 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
            {
                thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_BLOCK;
                thread->frames[thread->frameStackPtr + 1].result = v14 != 0;
                v13 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < SCRIPT_MAX_FRAMES)
                {
                    thread->frames[thread->frameStackPtr].state = SCRIPT_STATE_STATEMENT;
                    thread->frames[thread->frameStackPtr + 1].result = v13 != 0;
                    result = 0;
                }
                else
                {
                    result = SCRIPT_ERROR_TOO_MANY_STATES;
                }
            }
            else
            {
                result = SCRIPT_ERROR_TOO_MANY_STATES;
            }
            break;
        case SCRIPT_TOKEN_BLOCK_END:
            if (thread->frames[thread->frameStackPtr].state == SCRIPT_STATE_BLOCK)
            {
                --thread->frameStackPtr;
                result = 0;
            }
            else
            {
                result = SCRIPT_ERROR_UNEXPECTED_BLOCK_END;
            }
            break;
        default:
            result = 0;
            break;
    }
    return result;
}
