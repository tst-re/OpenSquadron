/**
 * @file script_compile.c
 * @brief Reads the parts of a script: tokens, names, operands, operators and delimiters, from source text and from
 *        compiled code, writes the compiled code, and computes expressions.
 *
 * The same functions compile and run a script. While script_IsCompiling_6B4974 is set, every function that reads an
 * item from source text also writes it as compiled code: SCRIPT_CODE_MARK, a letter for the kind, and its value. The
 * state machine that calls them is in script_dispatch.c and script_handlers.c. The language and the evaluation are
 * described in docs/architecture/insane/clami.md.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lecshare/log.h"
#include "lecshare/types.h"
#include "script/service.h"
#include "script/types.h"
#include "symtable/service.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Tables.                                                           */
/* ------------------------------------------------------------------ */

/** By operator (enum script_operator): 1 when operators of the same level group from the right. */
const char script_OpRightAssoc_633A90[64] = {
    0,                      /* 0: not used */
    0, 0, 0, 0,             /* 1 to 4: ! ~ and - & before an operand */
    0, 0, 0,                /* 5 to 7: * / % */
    0, 0,                   /* 8, 9: + - */
    0, 0,                   /* 10, 11: << >> */
    0, 0, 0, 0,             /* 12 to 15: < <= > >= */
    0, 0,                   /* 16, 17: == != */
    0, 0, 0,                /* 18 to 20: & ^ | */
    0, 0,                   /* 21, 22: && || */
    1, 1,                   /* 23, 24: : ? */
    1,                      /* 25: = */
    0,                      /* 26: ) */
    0, 0, 0,                /* 27 to 29: ++ -- and the end of the expression */
    1,                      /* 30: not used */
    1, 1, 1, 1, 1, 1, 1, 1, /* 31 to 38: compound assignments, 30 + operator */
    1, 1, 1, 1, 1, 1, 1, 1, /* 39 to 46 */
    1, 1, 1, 1, 1, 1, 1, 1, /* 47 to 54 */
    1, 1, 1, 1, 1,          /* 55 to 59 */
    0, 0, 0, 0,             /* 60 to 63: not used */
};

/** By operator (enum script_operator): its level; an operator of a higher level applies first. */
const char script_OpPrecedence_633AD0[64] = {
    0,                          /* 0: not used */
    14, 14, 14, 14,             /* 1 to 4: ! ~ and - & before an operand */
    13, 13, 13,                 /* 5 to 7: * / % */
    12, 12,                     /* 8, 9: + - */
    11, 11,                     /* 10, 11: << >> */
    10, 10, 10, 10,             /* 12 to 15: < <= > >= */
    9,  9,                      /* 16, 17: == != */
    8,  7,  6,                  /* 18 to 20: & ^ | */
    5,  4,                      /* 21, 22: && || */
    3,  3,                      /* 23, 24: : ? */
    2,                          /* 25: = */
    15,                         /* 26: ) */
    0,  0,  0,                  /* 27 to 29: ++ -- and the end of the expression */
    0,                          /* 30: not used */
    2,  2,  2,  2,  2, 2, 2, 2, /* 31 to 38: compound assignments, 30 + operator */
    2,  2,  2,  2,  2, 2, 2, 2, /* 39 to 46 */
    2,  2,  2,  2,  2, 2, 2, 2, /* 47 to 54 */
    2,  2,  2,  2,  2,          /* 55 to 59 */
    0,  0,  0,  0,              /* 60 to 63: not used */
};

/** By type (enum symtable_type): the size of an element in bytes. */
const unsigned char script_TypeSizes_633B10[16] = {
    1, 1,       /* 0, 1: char, uchar */
    2, 2,       /* 2, 3: short, ushort */
    4, 4,       /* 4, 5: long, ulong */
    4, 4,       /* 6, 7: int, uint */
    4,          /* 8: #define */
    4,          /* 9: string */
    4, 4, 4, 4, /* 10 to 13: pchar, pshort, plong, pint */
    1,          /* 14: procedure */
    1,          /* 15: string literal with its length */
};

/* ------------------------------------------------------------------ */
/*  Module state and strings.                                         */
/* ------------------------------------------------------------------ */

/** Where the compiled code of the last name starts: a builtin name is written again as its number or value. */
int script_CompileCheckpoint_6B4954;

/** The state, 5 (SCRIPT_STATE_STATEMENT) or 6, in which the last token of a statement was read. */
int script_LastFrameState_6B496C;

static char STRING_08X_633D18[] = "$STRING_%08X";
static char SORRY_NOT_IMPLEMENTED_YET_633CD8[] = "Sorry, not implemented yet";
static char UNKNOWN_OPERAND_S_633D44[] = "Unknown operand '%s'";
static char LX_634158[] = "%lx";
static char LO_63415C[] = "%lo";
static char LD_634160[] = "%ld";

/* ------------------------------------------------------------------ */
/*  Characters.                                                       */
/* ------------------------------------------------------------------ */

/** @brief Returns whether a character is a decimal digit. */
static int script_IsDigit(char ch)
{
    return ch >= '0' && ch <= '9';
}

/** @brief Returns whether a character can be part of a name. */
static int script_IsNameChar(char ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || script_IsDigit(ch) || ch == '_';
}

/** @brief Computes the value of three octal digits. Other characters are not checked. */
static int script_OctalValue(const char *digits)
{
    const unsigned char *bytes = (const unsigned char *)digits;

    return (bytes[2] - '0') | (8 * bytes[1] - 8 * '0') | ((bytes[0] - '0') << 6);
}

/**
 * @brief Reads one character of a string literal.
 *
 * @param text The character, or the backslash of an escape.
 * @param remaining Number of characters of the literal from there on.
 * @param outRead Receives the number of characters read.
 * @return The character; an escape without a meaning is the backslash alone. An octal value is not cut to 8 bits.
 */
static int script_ReadTextChar(const char *text, int remaining, int *outRead)
{
    *outRead = 1;

    if (text[0] != '\\' || remaining < 2)
    {
        return text[0];
    }

    switch (text[1])
    {
        case '0':
        case '1':
        case '2':
            if (remaining < 4)
            {
                return '\\';
            }

            *outRead = 4;
            return script_OctalValue(&text[1]);
        case '\\':
            *outRead = 2;
            return '\\';
        case 'n':
            *outRead = 2;
            return '\n';
        case 'r':
            *outRead = 2;
            return '\r';
        case 't':
            *outRead = 2;
            return '\t';
        default:
            return '\\';
    }
}

/* ------------------------------------------------------------------ */
/*  Compiled code.                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Writes bytes to the compiled code.
 *
 * @return 0, or SCRIPT_ERROR_NO_CODE_SPACE.
 */
static int script_PutBytes(const void *bytes, int size)
{
    if (*script_CompileOutputPtr_6B4964 + size > script_CompileOutputLimit_6B4968)
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    memcpy(&script_CompileOutputBase_6B4960[*script_CompileOutputPtr_6B4964], bytes, (size_t)size);
    *script_CompileOutputPtr_6B4964 += size;
    return 0;
}

/** @brief Writes the start of an item: the mark and the letter of its kind. */
static int script_PutItem(char kind)
{
    const char bytes[2] = {SCRIPT_CODE_MARK, kind};

    return script_PutBytes(bytes, (int)sizeof(bytes));
}

/** @brief Writes an item with a value of one byte. */
static int script_PutByteItem(char kind, int value)
{
    const char bytes[3] = {SCRIPT_CODE_MARK, kind, (char)value};

    return script_PutBytes(bytes, (int)sizeof(bytes));
}

/** @brief Reads the value of an item with a value of one byte; the instruction pointer stays. */
static int script_ItemValue(const struct script_thread *thread)
{
    return (unsigned char)thread->ip[2];
}

/** @brief Reads the value of an item with a value of two bytes; the instruction pointer stays. */
static int script_ItemWord(const struct script_thread *thread)
{
    uint16_t value;

    memcpy(&value, &thread->ip[2], sizeof(value));
    return value;
}

/* ------------------------------------------------------------------ */
/*  Values.                                                           */
/* ------------------------------------------------------------------ */

int __cdecl script_ResolveVar_518BCB(struct script_thread *thread, char *name, int nameLen, int arrayIdx, int isDeref,
                                     int *outValue)
{
    const struct script_frame *frame = &thread->frames[thread->frameStackPtr];
    char nameBuf[80];
    int nameCopyLen;
    int incDec = (frame->flags & SCRIPT_FRAME_INCREMENT) != 0;
    int *var;
    int varType = 0;
    int varCount = 0;
    int isArray;

    if (frame->flags & SCRIPT_FRAME_DECREMENT)
    {
        incDec = -1;
    }

    if (thread->frames[thread->frameStackPtr + 1].result)
    {
        return 0;
    }

    var = script_SymtablePtr_6B4970->VarFetchN_51294D(thread->runtimeScope, name, &varType, &varCount, (size_t)nameLen);

    if (!var)
    {
        nameCopyLen = nameLen < (int)sizeof(nameBuf) ? nameLen : (int)sizeof(nameBuf) - 1;
        strncpy(nameBuf, name, (size_t)nameCopyLen);
        nameBuf[nameCopyLen] = 0;
        lec_LogMessage_550950(UNKNOWN_OPERAND_S_633D44, nameBuf);
        return SCRIPT_ERROR_UNKNOWN_VARIABLE;
    }

    isArray = varCount > 1;

    if (isArray && !isDeref)
    {
        if (frame->flags & (SCRIPT_FRAME_INCREMENT | SCRIPT_FRAME_DECREMENT))
        {
            return SCRIPT_ERROR_POINTER_EXPECTED;
        }

        *outValue = (int)(intptr_t)var;
        return 0;
    }

    if (isArray || !isDeref)
    {
        *outValue = incDec + script_SymtablePtr_6B4970->VarGetVal_512A8A(var, arrayIdx);

        if (incDec)
        {
            script_SymtablePtr_6B4970->VarSetVal_512BBF(var, arrayIdx, *outValue);
        }

        return 0;
    }

    /* An element of the memory that a pointer variable points to. */
    switch (varType)
    {
        case SYMTABLE_TYPE_PCHAR:
        {
            char *element = (char *)(intptr_t)*var + arrayIdx;

            *outValue = incDec + *element;

            if (incDec)
            {
                *element = (char)*outValue;
            }

            return 0;
        }

        case SYMTABLE_TYPE_PSHORT:
        {
            short *element = (short *)(intptr_t)*var + arrayIdx;

            *outValue = incDec + *element;

            if (incDec)
            {
                *element = (short)*outValue;
            }

            return 0;
        }

        case SYMTABLE_TYPE_PLONG:
        case SYMTABLE_TYPE_PINT:
        {
            int *element = (int *)(intptr_t)*var + arrayIdx;

            *outValue = incDec + *element;

            if (incDec)
            {
                *element = *outValue;
            }

            return 0;
        }

        default:
            return SCRIPT_ERROR_POINTER_EXPECTED;
    }
}

/** What precedes the text of an interned string literal. */
struct script_text_header
{
    int hash;   /**< Hash of the literal. */
    int length; /**< Length of the literal as written, with its escapes. */
};

_Static_assert(sizeof(struct script_text_header) == 8, "script_text_header must be 8 bytes.");

/** @brief Returns whether an interned text equals a string literal. */
static int script_TextEquals(const char *text, const char *strData, int strLen)
{
    int cmpIdx = 0;
    int read;

    while (cmpIdx < strLen)
    {
        if (*text != script_ReadTextChar(&strData[cmpIdx], strLen - cmpIdx, &read))
        {
            return 0;
        }

        ++text;
        cmpIdx += read;
    }

    return 1;
}

int __cdecl script_InternString_518207(struct script_thread *thread, char *strData, int strLen, int *outPtr)
{
    struct script_text_header *strVar;
    char varName[40];
    char *text;
    int varCount;
    int hash = strLen << 12;
    int srcIdx;
    int read;
    int i;

    (void)thread;

    if (strLen < 8)
    {
        for (i = 0; i < strLen; ++i)
        {
            hash += (unsigned char)strData[i];
        }
    }
    else
    {
        int first;
        int last;

        memcpy(&first, strData, sizeof(first));
        memcpy(&last, &strData[strLen - 4], sizeof(last));
        hash += first + last;
    }

    /* Quirk: a different literal with the same hash and length shares the variable, and its text replaces the first. */
    for (i = 0;; ++i)
    {
        sprintf(varName, STRING_08X_633D18, i + hash);
        strVar = script_SymtablePtr_6B4970->VarFetch_512923(0, varName, 0, &varCount);

        if (!strVar)
        {
            break;
        }

        if (strVar->hash == hash && strVar->length == strLen)
        {
            if (script_TextEquals((char *)(strVar + 1), strData, strLen))
            {
                *outPtr = (int)(intptr_t)(strVar + 1);
                return 0;
            }

            break;
        }
    }

    strVar =
        script_SymtablePtr_6B4970->VarAlloc_5125C1(0, varName, SYMTABLE_TYPE_DATA, strLen + (int)sizeof(*strVar) + 1);

    if (!strVar)
    {
        return SCRIPT_ERROR_NO_MEMORY;
    }

    strVar->hash = hash;
    strVar->length = strLen;
    text = (char *)(strVar + 1);

    for (srcIdx = 0; srcIdx < strLen; srcIdx += read)
    {
        *text++ = (char)script_ReadTextChar(&strData[srcIdx], strLen - srcIdx, &read);
    }

    *text = 0;
    *outPtr = (int)(intptr_t)(strVar + 1);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Operators.                                                        */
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

/** @brief Returns whether the last waiting operator applies before the operator @p token. */
static int script_AppliesFirst(const struct script_ctrl_frame *frame, int token)
{
    int waiting = (unsigned char)frame->operators[frame->operatorPtr - 1];

    return script_OpPrecedence_633AD0[token] < script_OpPrecedence_633AD0[waiting] ||
           (script_OpPrecedence_633AD0[token] == script_OpPrecedence_633AD0[waiting] &&
            !script_OpRightAssoc_633A90[waiting]);
}

int __cdecl script_ReduceStack_518E5D(struct script_thread *thread, int token)
{
    struct script_ctrl_frame *frame = &thread->ctrl[thread->frameStackPtr];
    int isFirst = 1;
    int rc;

    /* Operands of different parentheses are not joined. A ')' applies one operator, the end of the expression all. */
    while (frame->operandPtr >= 2 &&
           frame->operands[frame->operandPtr - 1].scopeMarker == frame->operands[frame->operandPtr - 2].scopeMarker &&
           ((token == SCRIPT_OP_CLOSE && isFirst) || token == SCRIPT_OP_END || script_AppliesFirst(frame, token)))
    {
        struct script_operand *result = &frame->operands[frame->operandPtr - 2];

        if (!thread->frames[thread->frameStackPtr + 1].result)
        {
            rc = script_EvalOperator_51927D(thread, frame->operandPtr - 2, frame->operandPtr - 1,
                                            frame->operatorPtr - 1, &result->resolvedValue);

            if (rc)
            {
                return rc;
            }
        }

        result->scopeMarker = frame->scopeCounter;
        result->nameOffset = -1;
        --frame->operatorPtr;
        --frame->operandPtr;
        isFirst = 0;
    }

    frame->operands[frame->operandPtr - 1].scopeMarker = frame->scopeCounter;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Tokens, names and delimiters.                                     */
/* ------------------------------------------------------------------ */

/** @brief Finds the keyword at the instruction pointer; SCRIPT_KEYWORD_COUNT when there is none. */
static int script_FindKeyword(const struct script_thread *thread)
{
    int i;

    for (i = 0; i < SCRIPT_KEYWORD_COUNT; ++i)
    {
        const struct script_keyword_entry *entry = &script_KeywordTable_633B20[i];

        if (!strncmp(thread->ip, entry->keyword, (size_t)entry->length) &&
            !script_IsNameChar(thread->ip[entry->length]))
        {
            break;
        }
    }

    return i;
}

/**
 * @brief Reads the character that must follow a keyword.
 *
 * @return 0, @p error for another character, or SCRIPT_ERROR_END_OF_CODE.
 */
static int script_ExpectChar(struct script_thread *thread, char expected, int error)
{
    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    return *thread->ip++ == expected ? 0 : error;
}

int __cdecl script_GetNextToken_51A398(struct script_thread *thread, int peekOnly)
{
    char *savedIp;
    int token;
    int rc = 0;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        if (script_CheckBytecodeJump_51A7B2(thread, peekOnly))
        {
            return SCRIPT_TOKEN_JUMP;
        }

        token = script_ItemValue(thread);

        if (!peekOnly)
        {
            thread->ip += 4;
        }

        return token;
    }

    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    savedIp = thread->ip;

    switch (*thread->ip)
    {
        case '{':
            ++thread->ip;
            token = SCRIPT_TOKEN_BLOCK_BEGIN;
            break;
        case '}':
            ++thread->ip;
            token = SCRIPT_TOKEN_BLOCK_END;
            break;
        case ')':
            ++thread->ip;
            token = SCRIPT_TOKEN_CLOSE;
            break;
        default:
            token = script_FindKeyword(thread);

            if (token == SCRIPT_KEYWORD_COUNT)
            {
                token = SCRIPT_TOKEN_EXPRESSION;
                break;
            }

            thread->ip += script_KeywordTable_633B20[token].length;

            if (token == SCRIPT_TOKEN_FOR || token == SCRIPT_TOKEN_IF || token == SCRIPT_TOKEN_WHILE)
            {
                rc = script_ExpectChar(thread, '(', SCRIPT_ERROR_OPEN_EXPECTED);
            }
            else if (token == SCRIPT_TOKEN_BREAK || token == SCRIPT_TOKEN_CONTINUE)
            {
                rc = script_ExpectChar(thread, ';', SCRIPT_ERROR_SEMICOLON_EXPECTED);
            }

            break;
    }

    if (rc)
    {
        return rc;
    }

    if (peekOnly)
    {
        thread->ip = savedIp;
    }
    else if (script_IsCompiling_6B4974 && (script_PutByteItem('s', token) || script_PutBytes("\n", 1)))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    return token;
}

int __cdecl script_ParseMiscBlock_51A05B(struct script_thread *thread, int *outOffset, int *outLen)
{
    int braceDepth = 1;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        thread->ip += 3;
        return 1;
    }

    *outOffset = (int)(thread->ip - thread->codeBase);

    do
    {
        if (script_SkipWhitespace_51A229(thread))
        {
            return SCRIPT_ERROR_END_OF_CODE;
        }
    } while (*thread->ip++ != '{');

    /* Quirk: strings are not known here, so a brace in a string counts. */
    while (braceDepth)
    {
        if (script_SkipWhitespace_51A229(thread))
        {
            return SCRIPT_ERROR_END_OF_CODE;
        }

        if (*thread->ip == '{')
        {
            ++braceDepth;
        }
        else if (*thread->ip == '}')
        {
            --braceDepth;
        }

        ++thread->ip;
    }

    *outLen = (int)(thread->ip - thread->codeBase) - *outOffset;
    return script_IsCompiling_6B4974 ? script_PutByteItem('p', '\n') : 0;
}

/** @brief Reads the character behind a name; SCRIPT_NAME_END_OTHER leaves it. */
static int script_ReadNameEnd(struct script_thread *thread)
{
    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_NAME_END_OTHER;
    }

    switch (*thread->ip++)
    {
        case '(':
            return SCRIPT_NAME_END_CALL;
        case ')':
            return SCRIPT_NAME_END_CLOSE;
        case ',':
            return SCRIPT_NAME_END_COMMA;
        case ';':
            return SCRIPT_NAME_END_SEMICOLON;
        case '=':
            return SCRIPT_NAME_END_ASSIGN;
        case '[':
            return SCRIPT_NAME_END_INDEX;
        case ']':
            return SCRIPT_NAME_END_INDEX_CLOSE;
        default:
            --thread->ip;
            return SCRIPT_NAME_END_OTHER;
    }
}

int __cdecl script_ParseIdentifier_51A841(struct script_thread *thread, int *outOffset, unsigned int *outLen)
{
    int delimToken;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        delimToken = script_ItemValue(thread);
        *outLen = (unsigned char)thread->ip[3];
        *outOffset = (int)(thread->ip - thread->codeBase + 4);
        thread->ip += *outLen + 4;
        return delimToken;
    }

    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    *outOffset = (int)(thread->ip - thread->codeBase);

    while (thread->ip < thread->codeEnd && script_IsNameChar(*thread->ip))
    {
        ++thread->ip;
    }

    *outLen = (unsigned int)((thread->ip - thread->codeBase) - *outOffset);

    if (!*outLen)
    {
        return SCRIPT_ERROR_NAME_EXPECTED;
    }

    delimToken = script_ReadNameEnd(thread);

    if (script_IsCompiling_6B4974)
    {
        const char length = (char)*outLen;

        if (script_PutByteItem('y', delimToken) || script_PutBytes(&length, 1) ||
            script_PutBytes(&thread->codeBase[*outOffset], (int)*outLen))
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }
    }

    return delimToken;
}

/**
 * @brief Reads what follows a declared variable from source text.
 *
 * @return A value of enum script_declaration_end, or SCRIPT_ERROR_END_OF_CODE.
 */
static int script_ReadDeclarationEnd(struct script_thread *thread)
{
    char *savedIp = thread->ip;

    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    switch (*thread->ip++)
    {
        case ',':
            return SCRIPT_DECLARATION_COMMA;
        case ';':
            return SCRIPT_DECLARATION_SEMICOLON;
        case '=':
            if (script_SkipWhitespace_51A229(thread))
            {
                return SCRIPT_ERROR_END_OF_CODE;
            }

            if (*thread->ip == '{')
            {
                ++thread->ip;
                return SCRIPT_DECLARATION_LIST;
            }

            if (*thread->ip == '"')
            {
                return SCRIPT_DECLARATION_TEXT;
            }

            break;
        default:
            break;
    }

    thread->ip = savedIp;
    return SCRIPT_DECLARATION_OTHER;
}

int __cdecl script_ParseDeclDelim_51ABFE(struct script_thread *thread)
{
    int delimToken;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        delimToken = script_ItemValue(thread);
        thread->ip += 3;
        return delimToken;
    }

    delimToken = script_ReadDeclarationEnd(thread);

    if (delimToken >= 0 && script_IsCompiling_6B4974 && script_PutByteItem('d', delimToken))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    return delimToken;
}

/**
 * @brief Reads what follows an operand from source text.
 *
 * @return A value of enum script_delimiter, or an error.
 */
static int script_ReadDelimiter(struct script_thread *thread, int parenMode)
{
    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    switch (*thread->ip)
    {
        case ')':
            if (parenMode)
            {
                return SCRIPT_DELIMITER_NONE;
            }

            ++thread->ip;
            return SCRIPT_DELIMITER_CLOSE;
        case ',':
            ++thread->ip;
            return SCRIPT_DELIMITER_COMMA;
        case ';':
            ++thread->ip;
            return SCRIPT_DELIMITER_SEMICOLON;
        case ']':
            ++thread->ip;
            return SCRIPT_DELIMITER_INDEX_CLOSE;
        case '}':
            ++thread->ip;

            if (script_SkipWhitespace_51A229(thread))
            {
                return SCRIPT_ERROR_SEMICOLON_EXPECTED;
            }

            if (*thread->ip == ',')
            {
                ++thread->ip;
                return SCRIPT_DELIMITER_LIST_COMMA;
            }

            if (*thread->ip == ';')
            {
                ++thread->ip;
                return SCRIPT_DELIMITER_LIST_SEMICOLON;
            }

            return SCRIPT_ERROR_SEMICOLON_EXPECTED;
        default:
            return SCRIPT_DELIMITER_NONE;
    }
}

int __cdecl script_ParseCallDelim_51C12C(struct script_thread *thread, int parenMode)
{
    int delimToken;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        delimToken = script_CheckBytecodeJump_51A7B2(thread, 0);

        if (!delimToken)
        {
            delimToken = script_ItemValue(thread);
            thread->ip += 3;
        }

        return delimToken;
    }

    delimToken = script_ReadDelimiter(thread, parenMode);

    if (delimToken >= 0 && script_IsCompiling_6B4974 && script_PutByteItem('t', delimToken))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    return delimToken;
}

/** @brief Reads the character @p ch when it is next. */
static int script_TakeChar(struct script_thread *thread, char ch)
{
    if (*thread->ip != ch)
    {
        return 0;
    }

    ++thread->ip;
    return 1;
}

/**
 * @brief Reads an operator from source text, without the `=` of a compound assignment.
 *
 * @param thread The running script.
 * @param isUnary Whether `-` and `&` stand before an operand.
 * @param outCanAssign Receives 1 when a `=` behind it makes it a compound assignment.
 * @return A value of enum script_operator, or SCRIPT_ERROR_BAD_OPERATOR.
 */
static int script_ReadOperator(struct script_thread *thread, int isUnary, int *outCanAssign)
{
    *outCanAssign = 0;

    switch (*thread->ip++)
    {
        case '!':
            return script_TakeChar(thread, '=') ? SCRIPT_OP_NOT_EQUAL : SCRIPT_OP_NOT;
        case '~':
            return SCRIPT_OP_COMPLEMENT;
        case ')':
            return SCRIPT_OP_CLOSE;
        case ':':
            return SCRIPT_OP_COLON;
        case '?':
            return SCRIPT_OP_QUESTION;
        case '=':
            return script_TakeChar(thread, '=') ? SCRIPT_OP_EQUAL : SCRIPT_OP_ASSIGN;
        case '*':
            *outCanAssign = 1;
            return SCRIPT_OP_MULTIPLY;
        case '/':
            *outCanAssign = 1;
            return SCRIPT_OP_DIVIDE;
        case '%':
            *outCanAssign = 1;
            return SCRIPT_OP_REMAINDER;
        case '^':
            *outCanAssign = 1;
            return SCRIPT_OP_BIT_XOR;
        case '+':
            if (script_TakeChar(thread, '+'))
            {
                return SCRIPT_OP_INCREMENT;
            }

            *outCanAssign = 1;
            return SCRIPT_OP_ADD;
        case '-':
            if (script_TakeChar(thread, '-'))
            {
                return SCRIPT_OP_DECREMENT;
            }

            if (isUnary)
            {
                return SCRIPT_OP_NEGATE;
            }

            *outCanAssign = 1;
            return SCRIPT_OP_SUBTRACT;
        case '&':
            if (script_TakeChar(thread, '&'))
            {
                return SCRIPT_OP_AND;
            }

            if (isUnary)
            {
                return SCRIPT_OP_ADDRESS;
            }

            *outCanAssign = 1;
            return SCRIPT_OP_BIT_AND;
        case '|':
            if (script_TakeChar(thread, '|'))
            {
                return SCRIPT_OP_OR;
            }

            *outCanAssign = 1;
            return SCRIPT_OP_BIT_OR;
        case '<':
            if (script_TakeChar(thread, '='))
            {
                return SCRIPT_OP_LESS_EQUAL;
            }

            *outCanAssign = script_TakeChar(thread, '<');
            return *outCanAssign ? SCRIPT_OP_SHIFT_LEFT : SCRIPT_OP_LESS;
        case '>':
            if (script_TakeChar(thread, '='))
            {
                return SCRIPT_OP_GREATER_EQUAL;
            }

            *outCanAssign = script_TakeChar(thread, '>');
            return *outCanAssign ? SCRIPT_OP_SHIFT_RIGHT : SCRIPT_OP_GREATER;
        default:
            return SCRIPT_ERROR_BAD_OPERATOR;
    }
}

int __cdecl script_ParseOperator_51BC84(struct script_thread *thread, int isUnary)
{
    int opToken;
    int canAssign;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        opToken = script_ItemValue(thread);
        thread->ip += 3;
        return opToken;
    }

    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    opToken = script_ReadOperator(thread, isUnary, &canAssign);

    if (opToken < 0)
    {
        return opToken;
    }

    if (canAssign && script_TakeChar(thread, '='))
    {
        opToken += SCRIPT_OP_COMPOUND;
    }

    if (script_IsCompiling_6B4974 && script_PutByteItem('o', opToken))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    return opToken;
}

/* ------------------------------------------------------------------ */
/*  Operands.                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Reads an operand from compiled code.
 *
 * @return A value of enum script_operand_kind; -1 for a name, which is left to script_ParseIdentifier_51A841.
 */
static int script_ReadCompiledOperand(struct script_thread *thread, int *outData1, unsigned int *outData2)
{
    int kind;

    switch (thread->ip[1])
    {
        case 'f':
            *outData1 = script_ItemWord(thread);
            thread->ip += 4;
            return SCRIPT_OPERAND_FUNCTION;
        case 'i':
            kind = script_ItemValue(thread);
            thread->ip += 3;
            return kind;
        case 'k':
            memcpy(outData1, &thread->ip[2], sizeof(*outData1));
            thread->ip += 8;
            return SCRIPT_OPERAND_VALUE;
        case 'q':
            *outData2 = (unsigned int)script_ItemWord(thread);
            *outData1 = (int)(thread->ip - thread->codeBase + 4);
            thread->ip += *outData2 + 5;
            return SCRIPT_OPERAND_COMPILED_TEXT;
        default:
            return -1;
    }
}

/**
 * @brief Reads a `(` or a prefix operator from source text.
 *
 * @return A value of enum script_operand_kind; 0 when something else is next. `!`, `~`, `-` and `&` are not consumed:
 *         script_ParseOperator_51BC84 reads them.
 */
static int script_ReadPrefix(struct script_thread *thread)
{
    switch (*thread->ip)
    {
        case '(':
            ++thread->ip;
            return SCRIPT_OPERAND_PAREN;
        case '~':
            return SCRIPT_OPERAND_COMPLEMENT;
        case '!':
            return SCRIPT_OPERAND_NOT;
        case '&':
            return SCRIPT_OPERAND_ADDRESS;
        case '-':
            if (thread->ip[1] != '-')
            {
                return SCRIPT_OPERAND_NEGATE;
            }

            thread->ip += 2;
            return SCRIPT_OPERAND_DECREMENT;
        case '+':
            if (thread->ip[1] != '+')
            {
                return 0;
            }

            thread->ip += 2;
            return SCRIPT_OPERAND_INCREMENT;
        default:
            return 0;
    }
}

/** @brief Returns whether a character is a digit of a number with the given base (8, 10 or 16). */
static int script_IsDigitOf(char ch, int base)
{
    if (base == 16 && ((ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F')))
    {
        return 1;
    }

    return ch >= '0' && ch <= (base == 8 ? '7' : '9');
}

/**
 * @brief Reads a decimal, octal (`0...`) or hexadecimal (`0x...`) number from source text.
 *
 * @return 0, or SCRIPT_ERROR_BAD_OPERAND when no digit follows `0x`.
 */
static int script_ReadNumber(struct script_thread *thread, int *outValue)
{
    char *format = LD_634160;
    char *digits;
    int base = 10;

    if (thread->ip[0] == '0' && thread->ip[1] == 'x')
    {
        thread->ip += 2;
        format = LX_634158;
        base = 16;
    }
    else if (thread->ip[0] == '0' && script_IsDigit(thread->ip[1]))
    {
        format = LO_63415C;
        base = 8;
    }

    digits = thread->ip;

    while (thread->ip < thread->codeEnd && script_IsDigitOf(*thread->ip, base))
    {
        ++thread->ip;
    }

    if (thread->ip == digits)
    {
        return SCRIPT_ERROR_BAD_OPERAND;
    }

    *outValue = 0;
    sscanf(digits, format, outValue);
    return 0;
}

/**
 * @brief Reads a character literal from source text.
 *
 * @return 1 when there is one, 0 when it has another form, or SCRIPT_ERROR_SYNTAX for an unknown escape.
 */
static int script_ReadCharacter(struct script_thread *thread, int *outValue)
{
    const char *ip = thread->ip;

    if (ip[2] == '\'')
    {
        *outValue = (unsigned char)ip[1];
        thread->ip += 3;
        return 1;
    }

    if (ip[1] == '\\' && ip[3] == '\'')
    {
        switch (ip[2])
        {
            case '\\':
                *outValue = '\\';
                break;
            case 'n':
                *outValue = '\n';
                break;
            case 'r':
                *outValue = '\r';
                break;
            case 't':
                *outValue = '\t';
                break;
            default:
                return SCRIPT_ERROR_SYNTAX;
        }

        thread->ip += 4;
        return 1;
    }

    if (ip[1] == '\\' && ip[5] == '\'' && ip[2] >= '0' && ip[2] <= '2')
    {
        *outValue = script_OctalValue(&ip[2]);
        thread->ip += 6;
        return 1;
    }

    return 0;
}

/** @brief Writes a string literal to the compiled code: its length without the escapes, its characters and a 0. */
static int script_PutText(const char *text, int length)
{
    uint16_t textLen = 0;
    int lenPatchPos;
    int srcIdx;
    int read;

    if (script_PutItem('q'))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    lenPatchPos = *script_CompileOutputPtr_6B4964;

    if (script_PutBytes(&textLen, (int)sizeof(textLen)))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    for (srcIdx = 0; srcIdx < length; srcIdx += read)
    {
        const char ch = (char)script_ReadTextChar(&text[srcIdx], length - srcIdx, &read);

        if (script_PutBytes(&ch, 1))
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }

        ++textLen;
    }

    memcpy(&script_CompileOutputBase_6B4960[lenPatchPos], &textLen, sizeof(textLen));
    return script_PutBytes("", 1);
}

/**
 * @brief Reads a string literal from source text.
 *
 * @return SCRIPT_OPERAND_TEXT or an error.
 */
static int script_ReadText(struct script_thread *thread, int *outOffset, unsigned int *outLen)
{
    ++thread->ip;
    *outOffset = (int)(thread->ip - thread->codeBase);

    while (thread->ip < thread->codeEnd && *thread->ip && *thread->ip != '"')
    {
        ++thread->ip;
    }

    if (*thread->ip != '"')
    {
        return SCRIPT_ERROR_QUOTE_MISSING;
    }

    *outLen = (unsigned int)(thread->ip - &thread->codeBase[*outOffset]);
    ++thread->ip;

    if (script_IsCompiling_6B4974 && script_PutText(&thread->codeBase[*outOffset], (int)*outLen))
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    return SCRIPT_OPERAND_TEXT;
}

/**
 * @brief Finishes a number, a character or a builtin constant.
 *
 * @return SCRIPT_OPERAND_VALUE or SCRIPT_ERROR_NO_CODE_SPACE.
 */
static int script_FinishValue(int value)
{
    if (script_IsCompiling_6B4974)
    {
        if (script_PutItem('k') || script_PutBytes(&value, (int)sizeof(value)))
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }

        /* The reader skips two bytes behind the value; they are not set. */
        *script_CompileOutputPtr_6B4964 += 2;
    }

    return SCRIPT_OPERAND_VALUE;
}

/** @brief Returns whether a name in the code equals @p name. */
static int script_NameEquals(const char *name, const char *code, unsigned int length)
{
    return length == strlen(name) && !strncmp(name, code, length);
}

/**
 * @brief Finishes a name in front of `(`: a builtin function or a procedure.
 *
 * @return SCRIPT_OPERAND_FUNCTION, SCRIPT_OPERAND_PROCEDURE or SCRIPT_ERROR_NO_CODE_SPACE.
 */
static int script_FinishCall(struct script_thread *thread, int *outData1, unsigned int nameLen)
{
    uint16_t number;
    int i;

    for (i = 0; i < script_FuncCount_6B4978; ++i)
    {
        if (script_NameEquals(script_FuncsPtr_6B4958[i].name, &thread->codeBase[*outData1], nameLen))
        {
            *outData1 = i;

            if (script_IsCompiling_6B4974)
            {
                number = (uint16_t)i;
                *script_CompileOutputPtr_6B4964 = script_CompileCheckpoint_6B4954;

                if (script_PutItem('f') || script_PutBytes(&number, (int)sizeof(number)))
                {
                    return SCRIPT_ERROR_NO_CODE_SPACE;
                }
            }

            return SCRIPT_OPERAND_FUNCTION;
        }
    }

    return SCRIPT_OPERAND_PROCEDURE;
}

/**
 * @brief Reads a name as an operand: a call, an element, a builtin constant or a variable.
 *
 * @param thread The running script.
 * @param isBytecode Whether the name comes from compiled code, where builtin names are already replaced.
 * @param outData1 Receives the offset of the name, the number of the function or the value of the constant.
 * @param outData2 Receives the length of the name.
 * @return A value of enum script_operand_kind or an error.
 */
static int script_ReadNameOperand(struct script_thread *thread, int isBytecode, int *outData1, unsigned int *outData2)
{
    int identResult;
    int i;

    if (script_IsCompiling_6B4974)
    {
        script_CompileCheckpoint_6B4954 = *script_CompileOutputPtr_6B4964;
    }

    identResult = script_ParseIdentifier_51A841(thread, outData1, outData2);

    if (identResult < 0)
    {
        return identResult;
    }

    if (identResult == SCRIPT_NAME_END_CALL)
    {
        return isBytecode ? SCRIPT_OPERAND_PROCEDURE : script_FinishCall(thread, outData1, *outData2);
    }

    if (identResult == SCRIPT_NAME_END_INDEX)
    {
        return SCRIPT_OPERAND_ELEMENT;
    }

    /* The character behind the name is read again, as an operator or delimiter. */
    thread->ip = &thread->codeBase[*outData1 + *outData2];

    for (i = 0; !isBytecode && i < script_ConstCount_6B497C; ++i)
    {
        if (script_NameEquals(script_ConstsPtr_6B495C[i].name, &thread->codeBase[*outData1], *outData2))
        {
            *outData1 = script_ConstsPtr_6B495C[i].value;

            if (script_IsCompiling_6B4974)
            {
                *script_CompileOutputPtr_6B4964 = script_CompileCheckpoint_6B4954;
            }

            return script_FinishValue(*outData1);
        }
    }

    return SCRIPT_OPERAND_NAME;
}

int __cdecl script_EvalExpression_51ADF5(struct script_thread *thread, int *outData1, unsigned int *outData2)
{
    int kind;
    int rc;

    if (thread->ip >= thread->codeEnd)
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    if (*thread->ip == SCRIPT_CODE_MARK)
    {
        kind = script_ReadCompiledOperand(thread, outData1, outData2);
        return kind >= 0 ? kind : script_ReadNameOperand(thread, 1, outData1, outData2);
    }

    if (script_SkipWhitespace_51A229(thread))
    {
        return SCRIPT_ERROR_END_OF_CODE;
    }

    kind = script_ReadPrefix(thread);

    if (kind)
    {
        return script_IsCompiling_6B4974 && script_PutByteItem('i', kind) ? SCRIPT_ERROR_NO_CODE_SPACE : kind;
    }

    if (script_IsDigit(*thread->ip))
    {
        rc = script_ReadNumber(thread, outData1);
        return rc ? rc : script_FinishValue(*outData1);
    }

    if (*thread->ip == '"')
    {
        return script_ReadText(thread, outData1, outData2);
    }

    if (*thread->ip == '\'')
    {
        rc = script_ReadCharacter(thread, outData1);

        if (rc)
        {
            return rc < 0 ? rc : script_FinishValue(*outData1);
        }
    }

    return script_ReadNameOperand(thread, 0, outData1, outData2);
}

/* ------------------------------------------------------------------ */
/*  Statements.                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Enters a state. The state inherits whether the statement is skipped.
 *
 * @return 0, or SCRIPT_ERROR_TOO_MANY_STATES.
 */
static int script_PushState(struct script_thread *thread, int state)
{
    int isSkipped = thread->frames[++thread->frameStackPtr].result != 0;

    if (thread->frameStackPtr >= SCRIPT_MAX_FRAMES)
    {
        return SCRIPT_ERROR_TOO_MANY_STATES;
    }

    thread->frames[thread->frameStackPtr].state = state;
    thread->frames[thread->frameStackPtr + 1].result = isSkipped;
    return 0;
}

/** @brief Enters the state of a statement and then the state that reads its first part. */
static int script_PushStatement(struct script_thread *thread, int state, int firstState)
{
    int rc = script_PushState(thread, state);

    return rc ? rc : script_PushState(thread, firstState);
}

/** @brief Enters the state of a loop, which comes back to the current place, and then the state of its first part. */
static int script_PushLoop(struct script_thread *thread, int state, int firstState)
{
    int rc = script_PushState(thread, state);

    if (rc)
    {
        return rc;
    }

    thread->frames[thread->frameStackPtr].nameOffset = (int)(thread->ip - thread->codeBase);
    return script_PushState(thread, firstState);
}

int __cdecl script_CompileStatement_51380B(struct script_thread *thread, int token)
{
    switch (token)
    {
        case SCRIPT_TOKEN_FOR:
            return script_PushStatement(thread, SCRIPT_STATE_FOR, SCRIPT_STATE_EXPRESSION);
        case SCRIPT_TOKEN_IF:
            return script_PushStatement(thread, SCRIPT_STATE_IF, SCRIPT_STATE_EXPRESSION);
        case SCRIPT_TOKEN_WHILE:
            return script_PushLoop(thread, SCRIPT_STATE_WHILE, SCRIPT_STATE_EXPRESSION);
        case SCRIPT_TOKEN_DO:
            return script_PushLoop(thread, SCRIPT_STATE_DO, SCRIPT_STATE_STATEMENT);
        case SCRIPT_TOKEN_RETURN:
            return script_PushStatement(thread, SCRIPT_STATE_RETURN, SCRIPT_STATE_EXPRESSION);
        case SCRIPT_TOKEN_BLOCK_BEGIN:
            return script_PushStatement(thread, SCRIPT_STATE_BLOCK, SCRIPT_STATE_STATEMENT);
        case SCRIPT_TOKEN_BLOCK_END:
            if (thread->frames[thread->frameStackPtr].state != SCRIPT_STATE_BLOCK)
            {
                return SCRIPT_ERROR_UNEXPECTED_BLOCK_END;
            }

            --thread->frameStackPtr;
            return 0;
        case SCRIPT_TOKEN_ELSE:
            return SCRIPT_ERROR_UNEXPECTED_ELSE;
        case SCRIPT_TOKEN_BREAK:
        case SCRIPT_TOKEN_CONTINUE:
        case SCRIPT_TOKEN_GOTO:
        case SCRIPT_TOKEN_UNKNOWN_1E:
            lec_LogMessage_550950(SORRY_NOT_IMPLEMENTED_YET_633CD8);
            return SCRIPT_ERROR_SYNTAX;
        default:
            return 0;
    }
}
