#pragma once

/**
 * @file script_codes.h
 * @brief The numbers that the parser, the interpreter and the compiled code of a script use: tokens, operators, kinds
 *        of operands and delimiters, states and errors.
 *
 * The values are part of the compiled code or indexes of tables, so they stay as they are.
 */

/** Number of entries of script_KeywordTable_633B20. */
#define SCRIPT_KEYWORD_COUNT 28

/** Number of states a thread can hold (struct script_thread). */
#define SCRIPT_MAX_FRAMES 50

/** The first byte of an item in compiled code; a letter for its kind follows. */
#define SCRIPT_CODE_MARK '$'

/**
 * @brief What a statement starts with, as script_GetNextToken_51A398 reads it.
 *
 * The values below SCRIPT_KEYWORD_COUNT are the indexes of script_KeywordTable_633B20.
 */
enum script_token
{
    SCRIPT_TOKEN_FOR = 0,
    SCRIPT_TOKEN_IF = 1,
    SCRIPT_TOKEN_WHILE = 2,
    SCRIPT_TOKEN_BREAK = 3,
    SCRIPT_TOKEN_CONTINUE = 4,
    SCRIPT_TOKEN_DO = 5,
    SCRIPT_TOKEN_ELSE = 6,
    SCRIPT_TOKEN_GOTO = 7,
    SCRIPT_TOKEN_RETURN = 8,
    SCRIPT_TOKEN_STATIC = 9,
    SCRIPT_TOKEN_PUBLIC = 10,
    SCRIPT_TOKEN_UNSIGNED = 11,
    SCRIPT_TOKEN_SIGNED = 12,
    SCRIPT_TOKEN_FIRST_TYPE = 13,  /**< `char`; the types follow in the order of enum symtable_type. */
    SCRIPT_TOKEN_LAST_TYPE = 26,   /**< `pint` */
    SCRIPT_TOKEN_PROC = 27,        /**< `#proc` */
    SCRIPT_TOKEN_BLOCK_BEGIN = 28, /**< `{` */
    SCRIPT_TOKEN_BLOCK_END = 29,   /**< `}` */
    SCRIPT_TOKEN_UNKNOWN_1E = 30,  /**< Not read by the lexer; not implemented. */
    SCRIPT_TOKEN_EXPRESSION = 31,  /**< Anything else: an expression. */
    SCRIPT_TOKEN_CLOSE = 33,       /**< `)` */
    SCRIPT_TOKEN_JUMP = 34,        /**< A jump in compiled code was taken. */
};

/**
 * @brief The operators of an expression, as script_ParseOperator_51BC84 reads them.
 *
 * The values are the indexes of script_OpPrecedence_633AD0 and script_OpRightAssoc_633A90.
 */
enum script_operator
{
    SCRIPT_OP_NOT = 1,            /**< `!` */
    SCRIPT_OP_COMPLEMENT = 2,     /**< `~` */
    SCRIPT_OP_NEGATE = 3,         /**< `-` before an operand */
    SCRIPT_OP_ADDRESS = 4,        /**< `&` before an operand */
    SCRIPT_OP_MULTIPLY = 5,       /**< `*` */
    SCRIPT_OP_DIVIDE = 6,         /**< `/` */
    SCRIPT_OP_REMAINDER = 7,      /**< `%` */
    SCRIPT_OP_ADD = 8,            /**< `+` */
    SCRIPT_OP_SUBTRACT = 9,       /**< `-` */
    SCRIPT_OP_SHIFT_LEFT = 10,    /**< `<<` */
    SCRIPT_OP_SHIFT_RIGHT = 11,   /**< `>>` */
    SCRIPT_OP_LESS = 12,          /**< `<` */
    SCRIPT_OP_LESS_EQUAL = 13,    /**< `<=` */
    SCRIPT_OP_GREATER = 14,       /**< `>` */
    SCRIPT_OP_GREATER_EQUAL = 15, /**< `>=` */
    SCRIPT_OP_EQUAL = 16,         /**< `==` */
    SCRIPT_OP_NOT_EQUAL = 17,     /**< `!=` */
    SCRIPT_OP_BIT_AND = 18,       /**< `&` */
    SCRIPT_OP_BIT_XOR = 19,       /**< `^` */
    SCRIPT_OP_BIT_OR = 20,        /**< `|` */
    SCRIPT_OP_AND = 21,           /**< `&&` */
    SCRIPT_OP_OR = 22,            /**< `||` */
    SCRIPT_OP_COLON = 23,         /**< `:` of `? :` */
    SCRIPT_OP_QUESTION = 24,      /**< `?` */
    SCRIPT_OP_ASSIGN = 25,        /**< `=` */
    SCRIPT_OP_CLOSE = 26,         /**< `)` */
    SCRIPT_OP_INCREMENT = 27,     /**< `++` */
    SCRIPT_OP_DECREMENT = 28,     /**< `--` */
    SCRIPT_OP_END = 29,           /**< The end of the expression: every waiting operator applies. */

    /** Added to an operator for its compound assignment: `+=` is SCRIPT_OP_ADD + SCRIPT_OP_COMPOUND. */
    SCRIPT_OP_COMPOUND = 30
};

/**
 * @brief What stands where an operand is expected (script_EvalExpression_51ADF5).
 */
enum script_operand_kind
{
    SCRIPT_OPERAND_PAREN = 1,         /**< `(` */
    SCRIPT_OPERAND_PROCEDURE = 2,     /**< The name of a procedure in front of `(`. */
    SCRIPT_OPERAND_FUNCTION = 3,      /**< The number of a builtin function. */
    SCRIPT_OPERAND_VALUE = 4,         /**< A number, a character or a builtin constant. */
    SCRIPT_OPERAND_NAME = 5,          /**< A variable. */
    SCRIPT_OPERAND_ELEMENT = 6,       /**< A variable in front of `[`. */
    SCRIPT_OPERAND_TEXT = 7,          /**< A string literal in source text. */
    SCRIPT_OPERAND_COMPILED_TEXT = 8, /**< A string literal in compiled code. */
    SCRIPT_OPERAND_NOT = 9,           /**< `!` */
    SCRIPT_OPERAND_COMPLEMENT = 10,   /**< `~` */
    SCRIPT_OPERAND_NEGATE = 11,       /**< `-` */
    SCRIPT_OPERAND_ADDRESS = 12,      /**< `&` */
    SCRIPT_OPERAND_DECREMENT = 13,    /**< `--` */
    SCRIPT_OPERAND_INCREMENT = 14,    /**< `++` */
};

/**
 * @brief The character behind a name (script_ParseIdentifier_51A841).
 */
enum script_name_end
{
    SCRIPT_NAME_END_SEMICOLON = 1,   /**< `;` */
    SCRIPT_NAME_END_ASSIGN = 2,      /**< `=` */
    SCRIPT_NAME_END_INDEX = 3,       /**< `[` */
    SCRIPT_NAME_END_CALL = 4,        /**< `(` */
    SCRIPT_NAME_END_COMMA = 5,       /**< `,` */
    SCRIPT_NAME_END_CLOSE = 6,       /**< `)` */
    SCRIPT_NAME_END_INDEX_CLOSE = 7, /**< `]` */
    SCRIPT_NAME_END_OTHER = 8,       /**< Another character, which is not consumed, or the end of the code. */
};

/**
 * @brief What follows the name or size of a declared variable (script_ParseDeclDelim_51ABFE).
 */
enum script_declaration_end
{
    SCRIPT_DECLARATION_SEMICOLON = 1, /**< `;` */
    SCRIPT_DECLARATION_COMMA = 2,     /**< `,` */
    SCRIPT_DECLARATION_LIST = 3,      /**< `= {` */
    SCRIPT_DECLARATION_TEXT = 4,      /**< `=` in front of a string literal. */
    SCRIPT_DECLARATION_OTHER = 5,     /**< Another character, which is not consumed. */
};

/**
 * @brief What follows an operand or a value of a list (script_ParseCallDelim_51C12C).
 */
enum script_delimiter
{
    SCRIPT_DELIMITER_NONE = 0,           /**< Another character, or a `)` inside parentheses; not consumed. */
    SCRIPT_DELIMITER_CLOSE = 1,          /**< `)` */
    SCRIPT_DELIMITER_COMMA = 2,          /**< `,` */
    SCRIPT_DELIMITER_SEMICOLON = 3,      /**< `;` */
    SCRIPT_DELIMITER_INDEX_CLOSE = 4,    /**< `]` */
    SCRIPT_DELIMITER_LIST_SEMICOLON = 6, /**< `};` */
    SCRIPT_DELIMITER_LIST_COMMA = 7,     /**< `},` */
};

/**
 * @brief The states of the interpreter that script_CompileStatement_51380B starts. The handlers use further ones.
 */
enum script_state
{
    SCRIPT_STATE_STATEMENT = 5,  /**< Read a statement. */
    SCRIPT_STATE_EXPRESSION = 8, /**< Read an expression. */
    SCRIPT_STATE_IF = 17,        /**< The condition of `if` was read. */
    SCRIPT_STATE_WHILE = 22,     /**< The condition of `while` was read. */
    SCRIPT_STATE_FOR = 25,       /**< An expression of the first part of `for` was read. */
    SCRIPT_STATE_DO = 35,        /**< The body of `do` was read. */
    SCRIPT_STATE_RETURN = 39,    /**< The value of `return` was read. */
    SCRIPT_STATE_BLOCK = 40,     /**< A statement of a block was read. */
};

/** Bit of script_code_entry.flags: the script is freed when no thread runs it. */
#define SCRIPT_ENTRY_RELEASE_UNUSED 1

/**
 * @brief Flags of a frame while an expression is read.
 */
enum script_frame_flag
{
    SCRIPT_FRAME_INCREMENT = 8,  /**< A `++` waits for its variable. */
    SCRIPT_FRAME_DECREMENT = 16, /**< A `--` waits for its variable. */
};

/**
 * @brief Why a script ends; script_LogError_519AEA has the messages.
 */
enum script_error
{
    SCRIPT_ENDED = -1,            /**< No error: the script is at its end. */
    SCRIPT_ERROR_NOT_STORED = -2, /**< The symbol table did not take the value; it has logged the reason. */
    SCRIPT_ERROR_NO_MEMORY = -200,
    SCRIPT_ERROR_SYNTAX = -201,
    SCRIPT_ERROR_END_OF_CODE = -202,
    SCRIPT_ERROR_TOO_MANY_STATES = -203,
    SCRIPT_ERROR_BAD_OPERAND = -205,
    SCRIPT_ERROR_TOO_MANY_OPERANDS = -206,
    SCRIPT_ERROR_BAD_OPERATOR = -207,
    SCRIPT_ERROR_TOO_MANY_OPERATORS = -208,
    SCRIPT_ERROR_UNEXPECTED_CLOSE = -209,
    SCRIPT_ERROR_UNEXPECTED_BLOCK_END = -210,
    SCRIPT_ERROR_UNEXPECTED_ELSE = -211,
    SCRIPT_ERROR_QUOTE_MISSING = -215,
    SCRIPT_ERROR_NOT_STATIC = -216,
    SCRIPT_ERROR_UNKNOWN_FUNCTION = -217,
    SCRIPT_ERROR_UNKNOWN_VARIABLE = -218,
    SCRIPT_ERROR_WHILE_EXPECTED = -220,
    SCRIPT_ERROR_OPEN_EXPECTED = -221,
    SCRIPT_ERROR_CLOSE_EXPECTED = -222,
    SCRIPT_ERROR_BLOCK_END_EXPECTED = -223,
    SCRIPT_ERROR_INDEX_CLOSE_EXPECTED = -224,
    SCRIPT_ERROR_TYPE_EXPECTED = -226,
    SCRIPT_ERROR_NAME_EXPECTED = -227,
    SCRIPT_ERROR_SEMICOLON_EXPECTED = -228,
    SCRIPT_ERROR_ARGUMENT_COUNT = -229,
    SCRIPT_ERROR_NOT_ASSIGNABLE = -230,
    SCRIPT_ERROR_DIVISION_BY_ZERO = -232,
    SCRIPT_ERROR_NO_ADDRESS = -233,
    SCRIPT_ERROR_INDEX_RANGE = -235,
    SCRIPT_ERROR_BAD_CONDITIONAL = -236,
    SCRIPT_ERROR_POINTER_EXPECTED = -237,
    SCRIPT_ERROR_NO_CODE_SPACE = -238,
};
