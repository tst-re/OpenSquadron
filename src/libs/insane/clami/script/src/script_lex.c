/**
 * @file script_lex.c
 * @brief Skips blanks and comments, reads and writes the jumps of compiled code, logs errors, and splits the lines of
 *        a text file.
 */

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "lecshare/log.h"
#include "lecshare/types.h"
#include "script/service.h"
#include "script/types.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Error messages.                                                   */
/* ------------------------------------------------------------------ */

static char OUT_OF_MEMORY_SPACE_ALLOC_FAILED_633D80[] = "Out of Memory. Space Alloc Failed.";
static char SYNTAX_ERROR_633DA4[] = "Syntax error.";
static char UNEXPECTED_END_OF_FILE_633DB4[] = "Unexpected end of file.";
static char NESTING_STACK_OVERFLOW__633DCC[] = "Nesting stack overflow.";
static char ILLEGAL_OPERAND_FOUND_EVALUATING_EXPRESSION_633DE4[] = "Illegal operand found evaluating expression.";
static char OPERAND_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E14[] = "Operand stack overflow evaluating expression.";
static char ILLEGAL_OPERATOR_FOUND_EVALUATING_EXPRESSION_633E44[] = "Illegal operator found evaluating expression.";
static char OPERATOR_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E74[] = "Operator stack overflow evaluating expression.";
static char UNEXPECTED_RB_FOUND_MISMATCHED_PARENTHESES_633EA4[] = "Unexpected ')' found. Mismatched parentheses.";
static char UNEXPECTED_RCB_FOUND_MISMATCHED_BRACES_633ED4[] = "Unexpected '}' found. Mismatched braces.";
static char UNEXPECTED_ELSE_FOUND_633F00[] = "Unexpected 'else' found.";
static char MISSING_QUOTE_633F1C[] = "Missing '\"' quote.";
static char EXPRESSION_IS_NOT_STATIC__633F30[] = "Expression is not static.";
static char FUNCTION_UNKNOWN_633F4C[] = "Function Unknown.";
static char VARIABLE_UNKNOWN__633F60[] = "Variable Unknown.";
static char MISSING_WHILE_KEYWORD_633F74[] = "Missing 'while' keyword.";
static char SYNTAX_ERROR_RB_EXPECTED_633F90[] = "Syntax Error. '(' expected.";
static char SYNTAX_ERROR_LB_EXPECTED_633FAC[] = "Syntax Error. ')' expected.";
static char SYNTAX_ERROR_RCB_EXPECTED_633FC8[] = "Syntax Error. '}' expected.";
static char SYNTAX_ERROR_RSB_EXPECTED_633FE4[] = "Syntax Error. ']' expected.";
static char SYNTAX_ERROR_VARIABLE_TYPE_EXPECTED_634000[] = "Syntax Error. Variable type expected.";
static char SYNTAX_ERROR_SYMBOL_NAME_EXPECTED_634028[] = "Syntax Error. Symbol Name expected.";
static char SYNTAX_ERROR_SEMICOLON_EXPECTED_63404C[] = "Syntax Error. ';' expected.";
static char RECEIVED_WRONG_NUMBER_OF_PARAMETERS_634068[] = "Received wrong number of parameters.";
static char CANNOT_ASSIGN_A_VALUE_TO_AN_EXPRESSION_634090[] = "Cannot assign a value to an expression.";
static char ATTEMPTED_DIVIDE_BY_ZERO_6340B8[] = "Attempted divide-by-zero.";
static char CAN_ONLY_RETURN_ADDRESS_OF_VARIABLE_6340D4[] = "Can only return address of variable.";
static char ARRAY_INDEX_OUT_OF_BOUNDS_6340FC[] = "Array Index out of bounds.";
static char MALFORMED_CONDITIONAL_EXPRESSION_634118[] = "Malformed conditional expression.";
static char POINTER_VARIABLE_EXPECTED_63413C[] = "Pointer variable expected.";
static char NOT_ENOUGH_SPACE_TO_COMPILE_SCRIPT_633D5C[] = "Not enough Space to compile script.";

int __cdecl script_LogError_519AEA(int errorCode)
{
    char *message;

    switch (errorCode)
    {
        case SCRIPT_ERROR_NO_MEMORY:
            message = OUT_OF_MEMORY_SPACE_ALLOC_FAILED_633D80;
            break;
        case SCRIPT_ERROR_SYNTAX:
            message = SYNTAX_ERROR_633DA4;
            break;
        case SCRIPT_ERROR_END_OF_CODE:
            message = UNEXPECTED_END_OF_FILE_633DB4;
            break;
        case SCRIPT_ERROR_TOO_MANY_STATES:
            message = NESTING_STACK_OVERFLOW__633DCC;
            break;
        case SCRIPT_ERROR_BAD_OPERAND:
            message = ILLEGAL_OPERAND_FOUND_EVALUATING_EXPRESSION_633DE4;
            break;
        case SCRIPT_ERROR_TOO_MANY_OPERANDS:
            message = OPERAND_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E14;
            break;
        case SCRIPT_ERROR_BAD_OPERATOR:
            message = ILLEGAL_OPERATOR_FOUND_EVALUATING_EXPRESSION_633E44;
            break;
        case SCRIPT_ERROR_TOO_MANY_OPERATORS:
            message = OPERATOR_STACK_OVERFLOW_EVALUATING_EXPRESSION_633E74;
            break;
        case SCRIPT_ERROR_UNEXPECTED_CLOSE:
            message = UNEXPECTED_RB_FOUND_MISMATCHED_PARENTHESES_633EA4;
            break;
        case SCRIPT_ERROR_UNEXPECTED_BLOCK_END:
            message = UNEXPECTED_RCB_FOUND_MISMATCHED_BRACES_633ED4;
            break;
        case SCRIPT_ERROR_UNEXPECTED_ELSE:
            message = UNEXPECTED_ELSE_FOUND_633F00;
            break;
        case SCRIPT_ERROR_QUOTE_MISSING:
            message = MISSING_QUOTE_633F1C;
            break;
        case SCRIPT_ERROR_NOT_STATIC:
            message = EXPRESSION_IS_NOT_STATIC__633F30;
            break;
        case SCRIPT_ERROR_UNKNOWN_FUNCTION:
            message = FUNCTION_UNKNOWN_633F4C;
            break;
        case SCRIPT_ERROR_UNKNOWN_VARIABLE:
            message = VARIABLE_UNKNOWN__633F60;
            break;
        case SCRIPT_ERROR_WHILE_EXPECTED:
            message = MISSING_WHILE_KEYWORD_633F74;
            break;
        case SCRIPT_ERROR_OPEN_EXPECTED:
            message = SYNTAX_ERROR_RB_EXPECTED_633F90;
            break;
        case SCRIPT_ERROR_CLOSE_EXPECTED:
            message = SYNTAX_ERROR_LB_EXPECTED_633FAC;
            break;
        case SCRIPT_ERROR_BLOCK_END_EXPECTED:
            message = SYNTAX_ERROR_RCB_EXPECTED_633FC8;
            break;
        case SCRIPT_ERROR_INDEX_CLOSE_EXPECTED:
            message = SYNTAX_ERROR_RSB_EXPECTED_633FE4;
            break;
        case SCRIPT_ERROR_TYPE_EXPECTED:
            message = SYNTAX_ERROR_VARIABLE_TYPE_EXPECTED_634000;
            break;
        case SCRIPT_ERROR_NAME_EXPECTED:
            message = SYNTAX_ERROR_SYMBOL_NAME_EXPECTED_634028;
            break;
        case SCRIPT_ERROR_SEMICOLON_EXPECTED:
            message = SYNTAX_ERROR_SEMICOLON_EXPECTED_63404C;
            break;
        case SCRIPT_ERROR_ARGUMENT_COUNT:
            message = RECEIVED_WRONG_NUMBER_OF_PARAMETERS_634068;
            break;
        case SCRIPT_ERROR_NOT_ASSIGNABLE:
            message = CANNOT_ASSIGN_A_VALUE_TO_AN_EXPRESSION_634090;
            break;
        case SCRIPT_ERROR_DIVISION_BY_ZERO:
            message = ATTEMPTED_DIVIDE_BY_ZERO_6340B8;
            break;
        case SCRIPT_ERROR_NO_ADDRESS:
            message = CAN_ONLY_RETURN_ADDRESS_OF_VARIABLE_6340D4;
            break;
        case SCRIPT_ERROR_INDEX_RANGE:
            message = ARRAY_INDEX_OUT_OF_BOUNDS_6340FC;
            break;
        case SCRIPT_ERROR_BAD_CONDITIONAL:
            message = MALFORMED_CONDITIONAL_EXPRESSION_634118;
            break;
        case SCRIPT_ERROR_POINTER_EXPECTED:
            message = POINTER_VARIABLE_EXPECTED_63413C;
            break;
        case SCRIPT_ERROR_NO_CODE_SPACE:
            message = NOT_ENOUGH_SPACE_TO_COMPILE_SCRIPT_633D5C;
            break;
        default:
            return errorCode;
    }

    lec_LogMessage_550950(message);
    return errorCode;
}

/* ------------------------------------------------------------------ */
/*  Lines of a text file.                                             */
/* ------------------------------------------------------------------ */

/** @brief Removes a CR or LF at the end of a text. */
static void script_TrimLineEnd(char *text)
{
    size_t length = strlen(text);

    /* Guard: an empty text has no last character. */
    if (length && (text[length - 1] == '\n' || text[length - 1] == '\r'))
    {
        text[length - 1] = 0;
    }
}

void __cdecl script_ExtractName_5116CC(char *dest, char *src)
{
    while (*src == ' ' || *src == '\t')
    {
        ++src;
    }

    strcpy(dest, src);
    script_TrimLineEnd(dest);
    script_TrimLineEnd(dest);
}

char *__cdecl script_GetToken_511798(char *str, int n)
{
    while (n--)
    {
        while (*str == ' ' || *str == '\t')
        {
            ++str;
        }

        while (*str && *str != ' ' && *str != '\t')
        {
            ++str;
        }
    }

    return str;
}

/* ------------------------------------------------------------------ */
/*  Blanks and comments.                                              */
/* ------------------------------------------------------------------ */

/** @brief Returns whether the code goes on with the two characters. */
static int script_IsAt(const struct script_thread *thread, const char *mark)
{
    return thread->ip[0] == mark[0] && thread->ip[1] == mark[1];
}

int __cdecl script_SkipWhitespace_51A229(struct script_thread *thread)
{
    for (;;)
    {
        while (thread->ip < thread->codeEnd && (unsigned char)*thread->ip <= ' ')
        {
            ++thread->ip;
        }

        if (thread->ip >= thread->codeEnd)
        {
            return -1;
        }

        if (script_IsAt(thread, "/*"))
        {
            thread->ip += 2;

            while (thread->ip < thread->codeEnd && !script_IsAt(thread, "*/"))
            {
                ++thread->ip;
            }

            if (thread->ip >= thread->codeEnd)
            {
                return -2;
            }

            thread->ip += 2;
        }
        else if (script_IsAt(thread, "//"))
        {
            thread->ip += 2;

            while (thread->ip < thread->codeEnd && *thread->ip && *thread->ip != '\n' && *thread->ip != '\r')
            {
                ++thread->ip;
            }

            if (thread->ip >= thread->codeEnd)
            {
                return -3;
            }

            ++thread->ip;
        }
        else
        {
            return 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Jumps of compiled code.                                           */
/* ------------------------------------------------------------------ */

/** Size of a jump: SCRIPT_CODE_MARK, `j`, the last token before its target, its length in 4 bytes, and 2 bytes that are
 *  not used. */
#define SCRIPT_JUMP_SIZE 9

/** Bytes of a jump that must lie within the limit of the compiled code. */
#define SCRIPT_JUMP_WRITTEN 7

int __cdecl script_CheckBytecodeJump_51A7B2(struct script_thread *thread, int peekOnly)
{
    int jumpType;
    int length;

    if (thread->ip + 1 >= thread->codeEnd || thread->ip[0] != SCRIPT_CODE_MARK || thread->ip[1] != 'j')
    {
        return 0;
    }

    /* A jump is taken when the code behind it is skipped. */
    if (!thread->frames[thread->frameStackPtr + 1].result)
    {
        if (!peekOnly)
        {
            thread->ip += SCRIPT_JUMP_SIZE;
        }

        return 0;
    }

    jumpType = (unsigned char)thread->ip[2];

    if (!peekOnly)
    {
        memcpy(&length, &thread->ip[3], sizeof(length));
        thread->ip += length;
    }

    return jumpType;
}

/** @brief Writes a jump at a place of the compiled code. */
static void script_WriteJump(int position, int token, int length)
{
    char *jump = &script_CompileOutputBase_6B4960[position];

    jump[0] = SCRIPT_CODE_MARK;
    jump[1] = 'j';
    jump[2] = (char)token;
    memcpy(&jump[3], &length, sizeof(length));
}

int __cdecl script_EmitJump_519DC8(struct script_thread *thread)
{
    int position;

    if (!script_IsCompiling_6B4974)
    {
        return 0;
    }

    position = *script_CompileOutputPtr_6B4964;

    /* Guard: the frame has 16 bits for the place of the jump. */
    if (position > SHRT_MAX || position + SCRIPT_JUMP_WRITTEN > script_CompileOutputLimit_6B4968)
    {
        return SCRIPT_ERROR_NO_CODE_SPACE;
    }

    thread->frames[thread->frameStackPtr].arrayIndex = (short)position;
    script_WriteJump(position, 0, 0);
    *script_CompileOutputPtr_6B4964 += SCRIPT_JUMP_SIZE;
    return 0;
}

int __cdecl script_PatchJump_519EF7(struct script_thread *thread)
{
    int position = thread->frames[thread->frameStackPtr].arrayIndex;

    if (script_IsCompiling_6B4974)
    {
        script_WriteJump(position, thread->lastToken, *script_CompileOutputPtr_6B4964 - position);
    }

    return 0;
}
