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
        return -238;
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

    delta = (thread->frames[thread->frameStackPtr].flags & 8) != 0;
    if ((thread->frames[thread->frameStackPtr].flags & 0x10) != 0) {
        delta = -1;
    }
    if (thread->frames[thread->frameStackPtr + 1].result) {
        return 0;
    }
    v11 = script_SymtablePtr_6B4970->VarFetchN_51294D(
        thread->runtimeScope, name, &v12, &v13, (size_t)nameLen);
    if (!v11) {
        Count = (nameLen <= 79) ? nameLen : 79;
        strncpy(Destination, name, (size_t)Count);
        v7 = (nameLen <= 79) ? nameLen : 79;
        Destination[v7] = 0;
        lec_LogMessage_550950(UNKNOWN_OPERAND_S_633D44, Destination);
        return -218;
    }
    isArray = v13 > 1;
    if (isArray && !isDeref) {
        if ((thread->frames[thread->frameStackPtr].flags & 0x18) != 0) {
            return -237;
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
        case 10:
            *outValue = delta + *((char *)*v11 + arrayIdx);
            if (delta) {
                *((unsigned char *)*v11 + arrayIdx) = (unsigned char)*outValue;
            }
            return 0;
        case 11:
            *outValue = delta + *((short *)*v11 + arrayIdx);
            if (delta) {
                *((short *)*v11 + arrayIdx) = (short)*outValue;
            }
            return 0;
        case 12:
        case 13:
            *outValue = delta + *((int *)*v11 + arrayIdx);
            if (delta) {
                *((int *)*v11 + arrayIdx) = *outValue;
            }
            return 0;
        default:
            return -237;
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
                if (v10 == 92 && v9 < strLen - 1) {
                    switch (strData[v9 + 1]) {
                        case '0': case '1': case '2':
                            if (v9 < strLen - 3) {
                                v10 = (strData[v9 + 3] - 48)
                                    | (8 * strData[v9 + 2] - 384)
                                    | ((strData[v9 + 1] - 48) << 6);
                                v9 += 3;
                            }
                            break;
                        case '\\': ++v9; break;
                        case 'n':  ++v9; v10 = 10; break;
                        case 'r':  ++v9; v10 = 13; break;
                        case 't':  ++v9; v10 = 9;  break;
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

    v14 = (int *)script_SymtablePtr_6B4970->VarAlloc_5125C1(
              0, Buffer, 15, strLen + 9);
    if (!v14) {
        return -200;
    }
    *v14    = v13;
    v14[1]  = strLen;
    v6 = 0;
    v5 = 0;
    while (v6 < strLen) {
        v7 = (unsigned char)strData[v6];
        if (v7 == 92 && v6 < strLen - 1) {
            switch (strData[v6 + 1]) {
                case '0': case '1': case '2':
                    if (v6 < strLen - 3) {
                        v7 = (strData[v6 + 3] - 48)
                           | (8 * strData[v6 + 2] + 0x80)
                           | ((strData[v6 + 1] - 48) << 6);
                        v7 &= 0xFF;
                        v6 += 3;
                    }
                    break;
                case '\\': ++v6; break;
                case 'n':  ++v6; v7 = 10; break;
                case 'r':  ++v6; v7 = 13; break;
                case 't':  ++v6; v7 = 9;  break;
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

int __cdecl script_EvalOperator_51927D(struct script_thread *thread,
                                        int lhsIdx,
                                        int rhsIdx,
                                        int opIdx,
                                        int *outValue)
{
    int     v8;
    int     v9 = 0;
    int     arrayIndex;
    int     v11 = 0;
    int     v12;
    int     resolvedValue;
    int     v14;
    int     v15;
    void  **v16;
    void  **v17;
    int     v18 = 0;
    int     v19 = 0;
    int     v20;
    int     v21;
    struct script_ctrl_frame *cf;

    cf = &thread->ctrl[thread->frameStackPtr];
    resolvedValue = cf->operands[lhsIdx].resolvedValue;
    v12           = cf->operands[rhsIdx].resolvedValue;
    v20           = cf->operators[opIdx];

    if (v20 >= 30 || v20 == 25) {
        if (cf->operands[lhsIdx].nameOffset < 0) {
            return -230;
        }
        v16 = script_SymtablePtr_6B4970->VarFetchN_51294D(
            thread->runtimeScope,
            &thread->codeBase[cf->operands[lhsIdx].nameOffset],
            &v18, &v19,
            (size_t)cf->operands[lhsIdx].nameLength);
        if (!v16) {
            return -218;
        }
        v14 = cf->operands[lhsIdx].arrayIndex >= 0;
        v21 = v19 > 1;
        if (cf->operands[lhsIdx].arrayIndex >= 0) {
            arrayIndex = cf->operands[lhsIdx].arrayIndex;
        } else {
            arrayIndex = 0;
        }
        if (v20 >= 30) {
            v20 -= 30;
        }
        resolvedValue = script_SymtablePtr_6B4970->VarGetVal_512A8A(
                            v16, arrayIndex);
        if ((v20 == 6 || v20 == 7) && !v12) {
            return -232;
        }
        switch (v20) {
            case 5:  v11 = v12 * resolvedValue; break;
            case 6:  v11 = resolvedValue / v12; break;
            case 7:  v11 = resolvedValue % v12; break;
            case 8:  v11 = v12 + resolvedValue; break;
            case 9:  v11 = resolvedValue - v12; break;
            case 10: v11 = resolvedValue << v12; break;
            case 11: v11 = resolvedValue >> v12; break;
            case 18: v11 = v12 & resolvedValue; break;
            case 19: v11 = v12 ^ resolvedValue; break;
            case 20: v11 = v12 | resolvedValue; break;
            case 25: v11 = v12; break;
            default: break;
        }
        if (v21 && !v14) {
            return -237;
        }
        if (v21 || !v14) {
            if (script_SymtablePtr_6B4970->VarSetVal_512BBF(
                    v16, arrayIndex, v11))
            {
                return -2;
            }
        } else {
            switch (v18) {
                case 10: *((unsigned char *)*v16 + arrayIndex) = (unsigned char)v11; break;
                case 11: *((short *)*v16 + arrayIndex) = (short)v11; break;
                case 12:
                case 13: *((int *)*v16 + arrayIndex) = v11; break;
                default: break;
            }
        }
        goto LABEL_73;
    }

    if (v20 != 4) {
        if (v20 == 23) {
            if (opIdx < 1 || lhsIdx < 1 || cf->operators[opIdx - 1] != 24) {
                return -236;
            }
            /* ':' of a '?:' pair: the condition is the operand below
             * the true branch. */
            if (cf->operands[lhsIdx - 1].resolvedValue) {
                v8 = resolvedValue;
            } else {
                v8 = v12;
            }
            *outValue = v8;
            return 0;
        }
        goto LABEL_73;
    }

    /* op == 4: address-of */
    if (cf->operands[rhsIdx].nameOffset < 0) {
        return -233;
    }
    v17 = script_SymtablePtr_6B4970->VarFetchN_51294D(
        thread->runtimeScope,
        &thread->codeBase[cf->operands[rhsIdx].nameOffset],
        &v18, &v19,
        (size_t)cf->operands[rhsIdx].nameLength);
    if (!v17) {
        return -218;
    }
    v15 = cf->operands[rhsIdx].arrayIndex >= 0;
    v21 = v19 > 1;
    if (cf->operands[rhsIdx].arrayIndex >= 0) {
        v9 = cf->operands[rhsIdx].arrayIndex;
    } else {
        v9 = 0;
    }
    if (v21) {
        if (v9 >= v19) {
            return -235;
        }
        *outValue = (int)(intptr_t)v17 + script_TypeSizes_633B10[v18] * v9;
        return 0;
    }
    if (!v15) {
        *outValue = (int)(intptr_t)v17;
        return 0;
    }
    switch (v18) {
        case 10: *outValue = (int)(intptr_t)*v17 + v9;     return 0;
        case 11: *outValue = (int)(intptr_t)*v17 + 2 * v9; return 0;
        case 12:
        case 13: *outValue = (int)(intptr_t)*v17 + 4 * v9; return 0;
        default: return -237;
    }

LABEL_73:
    switch (v20) {
        case 1:  v11 = (v12 == 0); break;
        case 2:  v11 = ~v12; break;
        case 3:  v11 = -v12; break;
        case 5:  v11 = v12 * resolvedValue; break;
        case 6:  v11 = resolvedValue / v12; break;
        case 7:  v11 = resolvedValue % v12; break;
        case 8:  v11 = v12 + resolvedValue; break;
        case 9:  v11 = resolvedValue - v12; break;
        case 10: v11 = resolvedValue << v12; break;
        case 11: v11 = resolvedValue >> v12; break;
        case 12: v11 = (resolvedValue <  v12); break;
        case 13: v11 = (resolvedValue <= v12); break;
        case 14: v11 = (resolvedValue >  v12); break;
        case 15: v11 = (resolvedValue >= v12); break;
        case 16: v11 = (resolvedValue == v12); break;
        case 17: v11 = (resolvedValue != v12); break;
        case 18: v11 = v12 & resolvedValue; break;
        case 19: v11 = v12 ^ resolvedValue; break;
        case 20: v11 = v12 | resolvedValue; break;
        case 21: v11 = (resolvedValue && v12); break;
        case 22: v11 = (resolvedValue || v12); break;
        case 24: v11 = v12; break;
        default: break;
    }
    *outValue = v11;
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

    for (i = 1;
         cf->operandPtr >= 2
         /* Reduce only while the top two operands (operandPtr-1 and
          * operandPtr-2) carry the same scopeMarker. */
         && cf->operands[cf->operandPtr - 1].scopeMarker
            == cf->operands[cf->operandPtr - 2].scopeMarker
         && (   (token == 26 && i)
             || token == 29
             || script_OpPrecedence_633AD0[token]
                  < script_OpPrecedence_633AD0[(unsigned char)cf->operators[cf->operatorPtr - 1]]
             || (script_OpPrecedence_633AD0[token]
                  == script_OpPrecedence_633AD0[(unsigned char)cf->operators[cf->operatorPtr - 1]]
                 && !script_OpRightAssoc_633A90[(unsigned char)cf->operators[cf->operatorPtr - 1]]));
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
        return -202;
    }
    if (*thread->ip == 36) {
        if (script_CheckBytecodeJump_51A7B2(thread, peekOnly)) {
            return 34;
        }
        v5 = *((unsigned char *)thread->ip + 2);
        if (!peekOnly) {
            thread->ip += 4;
        }
        return v5;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return -202;
    }
    ip = thread->ip;
    switch (*thread->ip) {
        case '{':
            ++thread->ip;
            v6 = 28;
            break;
        case '}':
            ++thread->ip;
            v6 = 29;
            break;
        case ')':
            ++thread->ip;
            v6 = 33;
            break;
        default:
            for (i = 0; ; ++i) {
                unsigned char follow;
                if (i >= 28) {
                    v6 = 31;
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
                if (((follow >= 0x61u) && (follow <= 0x7Au))
                    || ((follow >= 0x41u) && (follow <= 0x5Au))
                    || ((follow >= 0x30u) && (follow <= 0x39u))
                    || follow == 95)
                {
                    continue;
                }
                break;
            }
            thread->ip += script_KeywordTable_633B20[i].length;
            switch (i) {
                case 0: case 1: case 2:
                    if (script_SkipWhitespace_51A229(thread)) {
                        result = -202;
                    } else {
                        v3 = *(unsigned char *)thread->ip++;
                        if (v3 == 40) {
                            v6 = i;
                            goto LABEL_40;
                        }
                        result = -221;
                    }
                    break;
                case 3: case 4:
                    if (script_SkipWhitespace_51A229(thread)) {
                        result = -202;
                    } else {
                        v4 = *(unsigned char *)thread->ip++;
                        if (v4 == 59) {
                            v6 = i;
                            goto LABEL_40;
                        }
                        result = -228;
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
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(115) < 0) return -238;
        if (script_compile_putc((unsigned char)v6) < 0) return -238;
        if (script_compile_putc(10) < 0) return -238;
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
        return -202;
    }
    if (*thread->ip == 36) {
        thread->ip += 3;
        return 1;
    }
    *outOffset = (int)(thread->ip - thread->codeBase);
    do {
        if (script_SkipWhitespace_51A229(thread)) {
            return -202;
        }
        v4 = *(unsigned char *)thread->ip++;
    } while (v4 != 123);

    v5 = 1;
    while (v5) {
        if (script_SkipWhitespace_51A229(thread)) {
            return -202;
        }
        if (*thread->ip == 123) {
            ++v5;
        } else if (*thread->ip == 125) {
            --v5;
        }
        ++thread->ip;
    }
    *outLen = (int)(thread->ip - thread->codeBase) - *outOffset;
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(112) < 0) return -238;
        if (script_compile_putc(10) < 0) return -238;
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
        return -202;
    }
    if (*thread->ip == 36) {
        int v5 = *((unsigned char *)thread->ip + 2);
        *outLen    = *((unsigned char *)thread->ip + 3);
        *outOffset = (int)(thread->ip - thread->codeBase + 4);
        thread->ip += *outLen + 4;
        return v5;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return -202;
    }
    *outOffset = (int)(thread->ip - thread->codeBase);
    while (thread->ip < thread->codeEnd
           && (((*(unsigned char *)thread->ip >= 0x61u)
                 && (*(unsigned char *)thread->ip <= 0x7Au))
               || ((*(unsigned char *)thread->ip >= 0x41u)
                    && (*(unsigned char *)thread->ip <= 0x5Au))
               || ((*(unsigned char *)thread->ip >= 0x30u)
                    && (*(unsigned char *)thread->ip <= 0x39u))
               || *thread->ip == 95))
    {
        ++thread->ip;
    }
    *outLen = (unsigned int)((thread->ip - thread->codeBase) - *outOffset);
    if (!*outLen) {
        return -227;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        v6 = 8;
    } else {
        v4 = *(unsigned char *)thread->ip++;
        switch (v4) {
            case '(': v6 = 4; break;
            case ')': v6 = 6; break;
            case ',': v6 = 5; break;
            case ';': v6 = 1; break;
            case '=': v6 = 2; break;
            case '[': v6 = 3; break;
            case ']': v6 = 7; break;
            default:  --thread->ip; v6 = 8; break;
        }
    }
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(121) < 0) return -238;
        if (script_compile_putc((unsigned char)v6) < 0) return -238;
        if (script_compile_putc((unsigned char)*outLen) < 0) return -238;
        if ((int)(*outLen + *script_CompileOutputPtr_6B4964)
                > script_CompileOutputLimit_6B4968) {
            return -238;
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
    int   v3 = 5;
    char *ip = thread->ip;

    if (thread->ip >= thread->codeEnd) {
        return -202;
    }
    if (*thread->ip == 36) {
        int v4 = *((unsigned char *)thread->ip + 2);
        thread->ip += 3;
        return v4;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return -202;
    }
    v2 = *(unsigned char *)thread->ip++;
    switch (v2) {
        case ',': v3 = 2; goto LABEL_21;
        case ';': v3 = 1; goto LABEL_21;
        case '=':
            if (script_SkipWhitespace_51A229(thread)) {
                return -202;
            }
            if (*thread->ip == 123) {
                ++thread->ip;
                v3 = 3;
                goto LABEL_21;
            }
            if (*thread->ip == 34) {
                v3 = 4;
                goto LABEL_21;
            }
            ++thread->ip;
            break;
    }
    thread->ip = ip;
LABEL_21:
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(100) < 0) return -238;
        if (script_compile_putc((unsigned char)v3) < 0) return -238;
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
        return -202;
    }
    if (*thread->ip == 36) {
        v4 = script_CheckBytecodeJump_51A7B2(thread, 0);
        if (!v4) {
            v4 = *((unsigned char *)thread->ip + 2);
            thread->ip += 3;
        }
        return v4;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return -202;
    }

    switch (*thread->ip) {
        case ')':
            if (parenMode) {
                v5 = 0;
                break;
            }
            ++thread->ip;
            v5 = 1;
            break;
        case ',': ++thread->ip; v5 = 2; break;
        case ';': ++thread->ip; v5 = 3; break;
        case ']': ++thread->ip; v5 = 4; break;
        case '}':
            ++thread->ip;
            if (script_SkipWhitespace_51A229(thread)) {
                return -228;
            }
            v3 = *thread->ip;
            if (v3 == 44) {
                ++thread->ip;
                v5 = 7;
            } else if (v3 == 59) {
                ++thread->ip;
                v5 = 6;
            } else {
                return -228;
            }
            break;
        default: v5 = 0; break;
    }
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(116) < 0) return -238;
        if (script_compile_putc((unsigned char)v5) < 0) return -238;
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
        return -202;
    }
    if (*thread->ip == 36) {
        int v4 = *((unsigned char *)thread->ip + 2);
        thread->ip += 3;
        return v4;
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return -202;
    }
    v3 = *(unsigned char *)thread->ip++;
    switch (v3) {
        case '!':
            if (*thread->ip == 61) { ++thread->ip; v5 = 17; } else v5 = 1;
            break;
        case '%': v5 = 7; compound_eligible = 1; break;
        case '&':
            if (*thread->ip == 38) { ++thread->ip; v5 = 21; break; }
            if (isUnary) { v5 = 4; break; }
            v5 = 18; compound_eligible = 1; break;
        case ')': v5 = 26; break;
        case '*': v5 = 5; compound_eligible = 1; break;
        case '+':
            if (*thread->ip == 43) { ++thread->ip; v5 = 27; break; }
            v5 = 8; compound_eligible = 1; break;
        case '-':
            if (*thread->ip == 45) { ++thread->ip; v5 = 28; break; }
            if (isUnary) { v5 = 3; break; }
            v5 = 9; compound_eligible = 1; break;
        case '/': v5 = 6; compound_eligible = 1; break;
        case ':': v5 = 23; break;
        case '<':
            if (*thread->ip == 61) { ++thread->ip; v5 = 13; break; }
            if (*thread->ip == 60) { ++thread->ip; v5 = 10; compound_eligible = 1; break; }
            v5 = 12; break;
        case '=':
            if (*thread->ip == 61) { ++thread->ip; v5 = 16; }
            else                    v5 = 25;
            break;
        case '>':
            if (*thread->ip == 61) { ++thread->ip; v5 = 15; break; }
            if (*thread->ip == 62) { ++thread->ip; v5 = 11; compound_eligible = 1; break; }
            v5 = 14; break;
        case '?': v5 = 24; break;
        case '^': v5 = 19; compound_eligible = 1; break;
        case '|':
            if (*thread->ip == 124) { ++thread->ip; v5 = 22; }
            else { v5 = 20; compound_eligible = 1; }
            break;
        case '~': v5 = 2; break;
        default:  return -207;
    }
    if (compound_eligible && *thread->ip == 61) {
        ++thread->ip;
        v5 += 30;
    }
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(111) < 0) return -238;
        if (script_compile_putc((unsigned char)v5) < 0) return -238;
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
        return -202;
    }
    if (*thread->ip == 36) {
        v17 = 1;
        switch (thread->ip[1]) {
            case 'f':
                *outData1 = *((unsigned short *)thread->ip + 1);
                thread->ip += 4;
                return 3;
            case 'i':
                v11 = *((unsigned char *)thread->ip + 2);
                thread->ip += 3;
                return v11;
            case 'k':
                *outData1 = *(int *)(thread->ip + 2);
                thread->ip += 8;
                return 4;
            case 'q':
                *outData2 = *((unsigned short *)thread->ip + 1);
                *outData1 = (int)(thread->ip - thread->codeBase + 4);
                thread->ip += *outData2 + 5;
                return 8;
            default:
                goto LABEL_90;
        }
    }
    if (script_SkipWhitespace_51A229(thread)) {
        return -202;
    }
    if (*thread->ip == 45 && thread->ip[1] == 45) {
        thread->ip += 2;
        v12 = 13;
        goto LABEL_135;
    }
    if (*thread->ip == 43 && thread->ip[1] == 43) {
        thread->ip += 2;
        v12 = 14;
        goto LABEL_135;
    }
    switch (*thread->ip) {
        case '(': ++thread->ip; v12 = 1;  goto LABEL_135;
        case '~':                v12 = 10; goto LABEL_135_NOIP;
        case '!':                v12 = 9;  goto LABEL_135_NOIP;
        case '-':                v12 = 11; goto LABEL_135_NOIP;
        case '&':                v12 = 12; goto LABEL_135_NOIP;
    }

    if (((unsigned char)*thread->ip >= 0x30u)
        && ((unsigned char)*thread->ip <= 0x39u))
    {
        if (*thread->ip == 48 && thread->ip[1] == 120) {
            thread->ip += 2;
            Buffer = thread->ip;
            while (thread->ip < thread->codeEnd
                   && (((unsigned char)*thread->ip >= 0x30u
                        && (unsigned char)*thread->ip <= 0x39u)
                       || ((unsigned char)*thread->ip >= 0x61u
                            && (unsigned char)*thread->ip <= 0x66u)
                       || ((unsigned char)*thread->ip >= 0x41u
                            && (unsigned char)*thread->ip <= 0x46u)))
            {
                ++thread->ip;
            }
            if (thread->ip == Buffer) return -205;
            sscanf(Buffer, LX_634158, &v18);
        } else if (*thread->ip == 48
                   && (unsigned char)thread->ip[1] >= 0x30u
                   && (unsigned char)thread->ip[1] <= 0x39u)
        {
            Buffer = thread->ip;
            while (thread->ip < thread->codeEnd
                   && (unsigned char)*thread->ip >= 0x30u
                   && (unsigned char)*thread->ip <= 0x37u)
            {
                ++thread->ip;
            }
            if (thread->ip == Buffer) return -205;
            sscanf(Buffer, LO_63415C, &v18);
        } else {
            Buffer = thread->ip;
            while (thread->ip < thread->codeEnd
                   && (unsigned char)*thread->ip >= 0x30u
                   && (unsigned char)*thread->ip <= 0x39u)
            {
                ++thread->ip;
            }
            if (thread->ip == Buffer) return -205;
            sscanf(Buffer, LD_634160, &v18);
        }
        *outData1 = v18;
        goto LABEL_117;
    }

    if (*thread->ip == 39) {
        if (thread->ip[2] == 39) {
            *outData1 = *((unsigned char *)thread->ip + 1);
            thread->ip += 3;
            goto LABEL_117;
        }
        if (thread->ip[1] == 92 && thread->ip[3] == 39) {
            switch (thread->ip[2]) {
                case '\\': *outData1 = 92; thread->ip += 4; goto LABEL_117;
                case 'n':  *outData1 = 10; thread->ip += 4; goto LABEL_117;
                case 'r':  *outData1 = 13; thread->ip += 4; goto LABEL_117;
                case 't':  *outData1 = 9;  thread->ip += 4; goto LABEL_117;
                default:   return -201;
            }
        }
        if (thread->ip[1] == 92
            && thread->ip[5] == 39
            && (unsigned char)thread->ip[2] >= 0x30u
            && (unsigned char)thread->ip[2] <= 0x32u)
        {
            *outData1 = ((unsigned char)thread->ip[4] - 48)
                      | (8 * (unsigned char)thread->ip[3] - 384)
                      | (((unsigned char)thread->ip[2] - 48) << 6);
            thread->ip += 6;
            goto LABEL_117;
        }
        goto LABEL_90;
    }

    if (*thread->ip != 34) {
        goto LABEL_90;
    }

    /* String literal: compile $q + len + payload (escape processing). */
    *outData1 = (int)(++thread->ip - thread->codeBase);
    while (thread->ip < thread->codeEnd && *thread->ip && *thread->ip != 34) {
        ++thread->ip;
    }
    if (*thread->ip != 34) {
        return -215;
    }
    *outData2 = (unsigned int)(thread->ip - &thread->codeBase[*outData1]);
    ++thread->ip;
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(113) < 0) return -238;
        v4 = *script_CompileOutputPtr_6B4964;
        if (*script_CompileOutputPtr_6B4964 + 2 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned short *)(script_CompileOutputBase_6B4960
                            + *script_CompileOutputPtr_6B4964) =
            (unsigned short)*outData2;
        *script_CompileOutputPtr_6B4964 += 2;
        v6 = 0;
        v5 = 0;
        while (v6 < (signed)*outData2) {
            v7 = (unsigned char)thread->codeBase[v6 + *outData1];
            if (v7 == 92 && v6 < (int)(*outData2 - 1)) {
                switch (thread->codeBase[v6 + 1 + *outData1]) {
                    case '0': case '1': case '2':
                        if (v6 < (int)(*outData2 - 3)) {
                            v7 = ((unsigned char)thread->codeBase[v6 + 3 + *outData1] - 48)
                               | (8 * (unsigned char)thread->codeBase[v6 + 2 + *outData1] + 0x80)
                               | (((unsigned char)thread->codeBase[v6 + 1 + *outData1] - 48) << 6);
                            v7 &= 0xFF;
                            v5 += 3;
                            v6 += 3;
                        }
                        break;
                    case '\\': ++v6; ++v5; break;
                    case 'n':  ++v6; ++v5; v7 = 10; break;
                    case 'r':  ++v6; ++v5; v7 = 13; break;
                    case 't':  ++v6; ++v5; v7 = 9;  break;
                    default: break;
                }
            }
            if (script_compile_putc((unsigned char)v7) < 0) return -238;
            ++v6;
        }
        v8 = *script_CompileOutputPtr_6B4964;
        *script_CompileOutputPtr_6B4964 = v4;
        if (*script_CompileOutputPtr_6B4964 + 2 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned short *)(script_CompileOutputBase_6B4960
                            + *script_CompileOutputPtr_6B4964) =
            (unsigned short)(*outData2 - v5);
        *script_CompileOutputPtr_6B4964 += 2;
        *script_CompileOutputPtr_6B4964 = v8;
        if (script_compile_putc(0) < 0) return -238;
    }
    return 7;

LABEL_135_NOIP:
    /* Unary prefix without IP advance (the original advances IP only
     * for '(' via the case above). */
LABEL_135:
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(105) < 0) return -238;
        if (script_compile_putc((unsigned char)v12) < 0) return -238;
    }
    return v12;

LABEL_117:
    if (script_IsCompiling_6B4974) {
        if (script_compile_putc(36) < 0) return -238;
        if (script_compile_putc(107) < 0) return -238;
        if (*script_CompileOutputPtr_6B4964 + 4 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(int *)(script_CompileOutputBase_6B4960
                 + *script_CompileOutputPtr_6B4964) = *outData1;
        *script_CompileOutputPtr_6B4964 += 6;
    }
    return 4;

LABEL_90:
    if (script_IsCompiling_6B4974) {
        script_CompileCheckpoint_6B4954 = *script_CompileOutputPtr_6B4964;
    }
    v13 = script_ParseIdentifier_51A841(thread, outData1, outData2);
    if (v13 < 0) {
        return v13;
    }
    if (v13 == 4) {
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
                        if (script_compile_putc(36)  < 0) return -238;
                        if (script_compile_putc(102) < 0) return -238;
                        if (*script_CompileOutputPtr_6B4964 + 2
                                > script_CompileOutputLimit_6B4968) {
                            return -238;
                        }
                        *(unsigned short *)(script_CompileOutputBase_6B4960
                                            + *script_CompileOutputPtr_6B4964) =
                            (unsigned short)*outData1;
                        *script_CompileOutputPtr_6B4964 += 2;
                    }
                    return 3;
                }
            }
        }
        return 2;
    } else if (v13 == 3) {
        return 6;
    } else {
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
        return 5;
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
        case 0:
            v10 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 25;
                thread->frames[thread->frameStackPtr + 1].result = v10 != 0;
                v9 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 8;
                    thread->frames[thread->frameStackPtr + 1].result = v9 != 0;
                    result = 0;
                } else result = -203;
            } else result = -203;
            break;
        case 1:
            v12 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 17;
                thread->frames[thread->frameStackPtr + 1].result = v12 != 0;
                v11 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 8;
                    thread->frames[thread->frameStackPtr + 1].result = v11 != 0;
                    result = 0;
                } else result = -203;
            } else result = -203;
            break;
        case 2:
            v6 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 22;
                thread->frames[thread->frameStackPtr + 1].result = v6 != 0;
                thread->frames[thread->frameStackPtr].nameOffset =
                    (int)(thread->ip - thread->codeBase);
                v5 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 8;
                    thread->frames[thread->frameStackPtr + 1].result = v5 != 0;
                    result = 0;
                } else result = -203;
            } else result = -203;
            break;
        case 3: case 4: case 7: case 30:
            lec_LogMessage_550950(SORRY_NOT_IMPLEMENTED_YET_633CD8);
            result = -201;
            break;
        case 5:
            v8 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 35;
                thread->frames[thread->frameStackPtr + 1].result = v8 != 0;
                thread->frames[thread->frameStackPtr].nameOffset =
                    (int)(thread->ip - thread->codeBase);
                v7 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 5;
                    thread->frames[thread->frameStackPtr + 1].result = v7 != 0;
                    result = 0;
                } else result = -203;
            } else result = -203;
            break;
        case 6: result = -211; break;
        case 8:
            v4 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 39;
                thread->frames[thread->frameStackPtr + 1].result = v4 != 0;
                v3 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 8;
                    thread->frames[thread->frameStackPtr + 1].result = v3 != 0;
                    result = 0;
                } else result = -203;
            } else result = -203;
            break;
        case 28:
            v14 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 40;
                thread->frames[thread->frameStackPtr + 1].result = v14 != 0;
                v13 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 5;
                    thread->frames[thread->frameStackPtr + 1].result = v13 != 0;
                    result = 0;
                } else result = -203;
            } else result = -203;
            break;
        case 29:
            if (thread->frames[thread->frameStackPtr].state == 40) {
                --thread->frameStackPtr;
                result = 0;
            } else result = -210;
            break;
        default:
            result = 0;
            break;
    }
    return result;
}
