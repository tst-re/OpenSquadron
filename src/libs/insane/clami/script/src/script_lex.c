/**
 * @file script_lex.c
 * @brief Lexer leaves -- ExtractName, GetToken, SkipWhitespace,
 *        CheckBytecodeJump, EmitJump, PatchJump, LogError.
 *
 * Original source file: CODE.C
 */

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "lecshare/types.h"
#include "lecshare/log.h"
#include "script/types.h"
#include "script/service.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Error message strings (per LogError). 31 entries.                  */
/* ------------------------------------------------------------------ */

static char OUT_OF_MEMORY_SPACE_ALLOC_FAILED_633D80[]            = "Out of Memory. Space Alloc Failed.";
static char SYNTAX_ERROR_633DA4[]                                = "Syntax error.";
static char UNEXPECTED_END_OF_FILE_633DB4[]                      = "Unexpected end of file.";
static char NESTING_STACK_OVERFLOW__633DCC[]                     = "Nesting stack overflow.";
static char ILLEGAL_OPERAND_FOUND_EVALUATING_EXPRESSION_633DE4[] = "Illegal operand found evaluating expression.";
static char OPERAND_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E14[] = "Operand stack overflow evaluating expression.";
static char ILLEGAL_OPERATOR_FOUND_EVALUATING_EXPRESSION_633E44[] = "Illegal operator found evaluating expression.";
static char OPERATOR_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E74[] = "Operator stack overflow evaluating expression.";
static char UNEXPECTED_RB_FOUND_MISMATCHED_PARENTHESES_633EA4[]  = "Unexpected ')' found. Mismatched parentheses.";
static char UNEXPECTED_RCB_FOUND_MISMATCHED_BRACES_633ED4[]      = "Unexpected '}' found. Mismatched braces.";
static char UNEXPECTED_ELSE_FOUND_633F00[]                       = "Unexpected 'else' found.";
static char MISSING_QUOTE_633F1C[]                               = "Missing '\"' quote.";
static char EXPRESSION_IS_NOT_STATIC__633F30[]                   = "Expression is not static.";
static char FUNCTION_UNKNOWN_633F4C[]                            = "Function Unknown.";
static char VARIABLE_UNKNOWN__633F60[]                           = "Variable Unknown.";
static char MISSING_WHILE_KEYWORD_633F74[]                       = "Missing 'while' keyword.";
static char SYNTAX_ERROR_RB_EXPECTED_633F90[]                    = "Syntax Error. '(' expected.";
static char SYNTAX_ERROR_LB_EXPECTED_633FAC[]                    = "Syntax Error. ')' expected.";
static char SYNTAX_ERROR_RCB_EXPECTED_633FC8[]                   = "Syntax Error. '}' expected.";
static char SYNTAX_ERROR_RSB_EXPECTED_633FE4[]                   = "Syntax Error. ']' expected.";
static char SYNTAX_ERROR_VARIABLE_TYPE_EXPECTED_634000[]         = "Syntax Error. Variable type expected.";
static char SYNTAX_ERROR_SYMBOL_NAME_EXPECTED_634028[]           = "Syntax Error. Symbol Name expected.";
static char SYNTAX_ERROR_SEMICOLON_EXPECTED_63404C[]             = "Syntax Error. ';' expected.";
static char RECEIVED_WRONG_NUMBER_OF_PARAMETERS_634068[]         = "Received wrong number of parameters.";
static char CANNOT_ASSIGN_A_VALUE_TO_AN_EXPRESSION_634090[]      = "Cannot assign a value to an expression.";
static char ATTEMPTED_DIVIDE_BY_ZERO_6340B8[]                    = "Attempted divide-by-zero.";
static char CAN_ONLY_RETURN_ADDRESS_OF_VARIABLE_6340D4[]         = "Can only return address of variable.";
static char ARRAY_INDEX_OUT_OF_BOUNDS_6340FC[]                   = "Array Index out of bounds.";
static char MALFORMED_CONDITIONAL_EXPRESSION_634118[]            = "Malformed conditional expression.";
static char POINTER_VARIABLE_EXPECTED_63413C[]                   = "Pointer variable expected.";
static char NOT_ENOUGH_SPACE_TO_COMPILE_SCRIPT_633D5C[]          = "Not enough Space to compile script.";

int __cdecl script_LogError_519AEA(int errorCode)
{
    switch (errorCode) {
        case -238: lec_LogMessage_550950(NOT_ENOUGH_SPACE_TO_COMPILE_SCRIPT_633D5C); break;
        case -237: lec_LogMessage_550950(POINTER_VARIABLE_EXPECTED_63413C); break;
        case -236: lec_LogMessage_550950(MALFORMED_CONDITIONAL_EXPRESSION_634118); break;
        case -235: lec_LogMessage_550950(ARRAY_INDEX_OUT_OF_BOUNDS_6340FC); break;
        case -233: lec_LogMessage_550950(CAN_ONLY_RETURN_ADDRESS_OF_VARIABLE_6340D4); break;
        case -232: lec_LogMessage_550950(ATTEMPTED_DIVIDE_BY_ZERO_6340B8); break;
        case -230: lec_LogMessage_550950(CANNOT_ASSIGN_A_VALUE_TO_AN_EXPRESSION_634090); break;
        case -229: lec_LogMessage_550950(RECEIVED_WRONG_NUMBER_OF_PARAMETERS_634068); break;
        case -228: lec_LogMessage_550950(SYNTAX_ERROR_SEMICOLON_EXPECTED_63404C); break;
        case -227: lec_LogMessage_550950(SYNTAX_ERROR_SYMBOL_NAME_EXPECTED_634028); break;
        case -226: lec_LogMessage_550950(SYNTAX_ERROR_VARIABLE_TYPE_EXPECTED_634000); break;
        case -224: lec_LogMessage_550950(SYNTAX_ERROR_RSB_EXPECTED_633FE4); break;
        case -223: lec_LogMessage_550950(SYNTAX_ERROR_RCB_EXPECTED_633FC8); break;
        case -222: lec_LogMessage_550950(SYNTAX_ERROR_LB_EXPECTED_633FAC); break;
        case -221: lec_LogMessage_550950(SYNTAX_ERROR_RB_EXPECTED_633F90); break;
        case -220: lec_LogMessage_550950(MISSING_WHILE_KEYWORD_633F74); break;
        case -218: lec_LogMessage_550950(VARIABLE_UNKNOWN__633F60); break;
        case -217: lec_LogMessage_550950(FUNCTION_UNKNOWN_633F4C); break;
        case -216: lec_LogMessage_550950(EXPRESSION_IS_NOT_STATIC__633F30); break;
        case -215: lec_LogMessage_550950(MISSING_QUOTE_633F1C); break;
        case -211: lec_LogMessage_550950(UNEXPECTED_ELSE_FOUND_633F00); break;
        case -210: lec_LogMessage_550950(UNEXPECTED_RCB_FOUND_MISMATCHED_BRACES_633ED4); break;
        case -209: lec_LogMessage_550950(UNEXPECTED_RB_FOUND_MISMATCHED_PARENTHESES_633EA4); break;
        case -208: lec_LogMessage_550950(OPERATOR_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E74); break;
        case -207: lec_LogMessage_550950(ILLEGAL_OPERATOR_FOUND_EVALUATING_EXPRESSION_633E44); break;
        case -206: lec_LogMessage_550950(OPERAND_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E14); break;
        case -205: lec_LogMessage_550950(ILLEGAL_OPERAND_FOUND_EVALUATING_EXPRESSION_633DE4); break;
        case -203: lec_LogMessage_550950(NESTING_STACK_OVERFLOW__633DCC); break;
        case -202: lec_LogMessage_550950(UNEXPECTED_END_OF_FILE_633DB4); break;
        case -201: lec_LogMessage_550950(SYNTAX_ERROR_633DA4); break;
        case -200: lec_LogMessage_550950(OUT_OF_MEMORY_SPACE_ALLOC_FAILED_633D80); break;
        default:   return errorCode;
    }
    return errorCode;
}

void __cdecl script_ExtractName_5116CC(char *dest, char *src)
{
    while (*src && (*src == 32 || *src == 9))
    {
        ++src;
    }
    strcpy(dest, src);
    /* Guard: an empty name has no last character to trim. */
    if (!*dest)
    {
        return;
    }
    if (dest[strlen(dest) - 1] == 10 || dest[strlen(dest) - 1] == 13)
    {
        dest[strlen(dest) - 1] = 0;
    }
    if (*dest && dest[strlen(dest) - 1] == 10 || dest[strlen(dest) - 1] == 13)
    {
        dest[strlen(dest) - 1] = 0;
    }
}

char *__cdecl script_GetToken_511798(char *str, int n)
{
    while (n--) {
        while (*str == 32 || *str == 9) {
            ++str;
        }
        while (*str && *str != 32 && *str != 9) {
            ++str;
        }
    }
    return str;
}

int __cdecl script_SkipWhitespace_51A229(struct script_thread *thread)
{
    while (1) {
        while (1) {
            while (thread->ip < thread->codeEnd
                   && *(unsigned char *)thread->ip <= 0x20u)
            {
                ++thread->ip;
            }
            if (thread->ip >= thread->codeEnd) {
                return -1;
            }
            if (*thread->ip != '/' || thread->ip[1] != '*') {
                break;
            }
            for (thread->ip += 2;
                 thread->ip < thread->codeEnd
                 && (*thread->ip != '*' || thread->ip[1] != '/');
                 ++thread->ip)
            {
                ;
            }
            if (thread->ip >= thread->codeEnd) {
                return -2;
            }
            thread->ip += 2;
        }
        if (*thread->ip != '/' || thread->ip[1] != '/') {
            break;
        }
        for (thread->ip += 2;
             thread->ip < thread->codeEnd
             && *thread->ip != '\n'
             && *thread->ip != '\r'
             && *thread->ip;
             ++thread->ip)
        {
            ;
        }
        if (thread->ip >= thread->codeEnd) {
            return -3;
        }
        ++thread->ip;
    }
    return 0;
}

int __cdecl script_CheckBytecodeJump_51A7B2(struct script_thread *thread, int peekOnly)
{
    int v3;

    if (thread->ip + 1 >= thread->codeEnd) {
        return 0;
    }
    if (*thread->ip != 36 || thread->ip[1] != 106) {
        return 0;
    }
    if (!thread->frames[thread->frameStackPtr + 1].result) {
        if (!peekOnly) {
            thread->ip += 9;
        }
        return 0;
    }
    v3 = *((unsigned char *)thread->ip + 2);
    if (!peekOnly) {
        thread->ip += *(int *)(thread->ip + 3);
    }
    return v3;
}

/* ------------------------------------------------------------------ */
/*  Compile-output emitters.                                           */
/* ------------------------------------------------------------------ */

int __cdecl script_EmitJump_519DC8(struct script_thread *thread)
{
    if (script_IsCompiling_6B4974) {
        /* Guard: the frame has 16 bits for the place of the jump. */
        if (*script_CompileOutputPtr_6B4964 > SHRT_MAX)
        {
            return SCRIPT_ERROR_NO_CODE_SPACE;
        }

        thread->frames[thread->frameStackPtr].arrayIndex =
            (short)*(unsigned short *)script_CompileOutputPtr_6B4964;
        if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned char *)(script_CompileOutputBase_6B4960
                           + (*script_CompileOutputPtr_6B4964)++) = 36;
        if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned char *)(script_CompileOutputBase_6B4960
                           + (*script_CompileOutputPtr_6B4964)++) = 106;
        if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned char *)(script_CompileOutputBase_6B4960
                           + (*script_CompileOutputPtr_6B4964)++) = 0;
        if (*script_CompileOutputPtr_6B4964 + 4 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(int *)(script_CompileOutputBase_6B4960
                 + *script_CompileOutputPtr_6B4964) = 0;
        *script_CompileOutputPtr_6B4964 += 6;
    }
    return 0;
}

int __cdecl script_PatchJump_519EF7(struct script_thread *thread)
{
    int v2;

    if (script_IsCompiling_6B4974) {
        v2 = *script_CompileOutputPtr_6B4964;
        *script_CompileOutputPtr_6B4964 =
            thread->frames[thread->frameStackPtr].arrayIndex;
        if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned char *)(script_CompileOutputBase_6B4960
                           + (*script_CompileOutputPtr_6B4964)++) = 36;
        if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned char *)(script_CompileOutputBase_6B4960
                           + (*script_CompileOutputPtr_6B4964)++) = 106;
        if (*script_CompileOutputPtr_6B4964 + 1 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(unsigned char *)(script_CompileOutputBase_6B4960
                           + (*script_CompileOutputPtr_6B4964)++) =
            (unsigned char)thread->lastToken;
        if (*script_CompileOutputPtr_6B4964 + 4 > script_CompileOutputLimit_6B4968) {
            return -238;
        }
        *(int *)(script_CompileOutputBase_6B4960
                 + *script_CompileOutputPtr_6B4964) =
            v2 - thread->frames[thread->frameStackPtr].arrayIndex;
        *script_CompileOutputPtr_6B4964 += 6;
        *script_CompileOutputPtr_6B4964 = v2;
    }
    return 0;
}
