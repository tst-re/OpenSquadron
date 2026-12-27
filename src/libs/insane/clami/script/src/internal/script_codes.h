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
 * @brief The states of the interpreter (script_frame.state).
 *
 * A state is entered on top of the stack and says what comes next; the state below goes on when it has ended. "Was
 * read" says what the states above it have done when the state runs.
 */
enum script_state
{
    SCRIPT_STATE_BODY = 0, /**< The top level of a script or procedure. */

    /* script_HandleScope_51663C: the parameters of a called procedure. */
    SCRIPT_STATE_PARAMETERS = 1,     /**< Start with the parameters. */
    SCRIPT_STATE_PARAMETERS_END = 2, /**< The delimiter behind `(` was read: `)` without parameters. */
    SCRIPT_STATE_PARAMETER_TYPE = 3, /**< The type of a parameter was read. */
    SCRIPT_STATE_PARAMETER_NAME = 4, /**< The name of a parameter was read. */

    /* script_ExecuteStep_512FD0: read one item. */
    SCRIPT_STATE_STATEMENT = 5,         /**< Read a statement. */
    SCRIPT_STATE_TOKEN = 6,             /**< Read a token for the state below. */
    SCRIPT_STATE_NEXT_TOKEN = 7,        /**< Look at the next token for the state below. */
    SCRIPT_STATE_EXPRESSION = 8,        /**< Read an expression. */
    SCRIPT_STATE_READ_OPERAND = 9,      /**< Read an operand. */
    SCRIPT_STATE_READ_OPERATOR = 10,    /**< Read an operator. */
    SCRIPT_STATE_READ_PREFIX = 11,      /**< Read an operator; `-` and `&` stand before an operand. */
    SCRIPT_STATE_READ_NAME = 12,        /**< Read a name. */
    SCRIPT_STATE_READ_DECLARATION = 13, /**< Read what follows the size of an array. */
    SCRIPT_STATE_READ_DELIMITER = 14,   /**< Read a delimiter. */
    SCRIPT_STATE_READ_PROCEDURE = 15,   /**< Read the parameters and the body of a procedure. */

    /* script_HandleOperator_513F69: statements. */
    SCRIPT_STATE_IF = 17,            /**< The condition of `if` was read. */
    SCRIPT_STATE_IF_BODY = 18,       /**< The statement after `if` was read. */
    SCRIPT_STATE_IF_NEXT = 19,       /**< The token behind it was looked at. */
    SCRIPT_STATE_ELSE = 20,          /**< `else` was read. */
    SCRIPT_STATE_ELSE_BODY = 21,     /**< The statement after `else` was read. */
    SCRIPT_STATE_WHILE = 22,         /**< The condition of `while` was read. */
    SCRIPT_STATE_WHILE_BODY = 23,    /**< The body of `while` was read. */
    SCRIPT_STATE_FOR = 25,           /**< An expression of the first part of `for` was read. */
    SCRIPT_STATE_FOR_CONDITION = 26, /**< An expression of the second part was read. */
    SCRIPT_STATE_FOR_SKIPPED = 27,   /**< The third part was read without computing it. */
    SCRIPT_STATE_FOR_BODY = 28,      /**< The body of `for` was read. */
    SCRIPT_STATE_FOR_STEP = 29,      /**< The third part was computed. */
    SCRIPT_STATE_DO = 35,            /**< The body of `do` was read. */
    SCRIPT_STATE_DO_WHILE = 36,      /**< The `while` behind the body was read. */
    SCRIPT_STATE_DO_CONDITION = 37,  /**< The condition behind the body was read. */
    SCRIPT_STATE_DO_END = 38,        /**< The `;` behind the condition was read. */
    SCRIPT_STATE_RETURN = 39,        /**< The value of `return` was read. */
    SCRIPT_STATE_BLOCK = 40,         /**< A statement of a block was read. */

    /* script_HandleAssignment_5153C3: declarations. */
    SCRIPT_STATE_DECLARATION = 50,          /**< The type was read. */
    SCRIPT_STATE_DECLARATION_NAME = 51,     /**< A name was read. */
    SCRIPT_STATE_DECLARATION_BODY = 52,     /**< The body of a procedure was read. */
    SCRIPT_STATE_DECLARATION_SIZE = 61,     /**< The size of an array was read. */
    SCRIPT_STATE_DECLARATION_SIZE_END = 62, /**< What follows the size was read. */
    SCRIPT_STATE_DECLARATION_VALUE = 63,    /**< The value of a variable was read. */
    SCRIPT_STATE_DECLARATION_LIST = 64,     /**< A value of a list was read. */
    SCRIPT_STATE_DECLARATION_TEXT = 65,     /**< The text of an array was read. */

    /* script_HandleControlFlow_516B91: expressions. */
    SCRIPT_STATE_EXPRESSION_START = 70, /**< The first delimiter was read; the expression is empty when there is one. */
    SCRIPT_STATE_OPERAND = 71,          /**< An operand was read. */
    SCRIPT_STATE_INDEX = 72,            /**< The index of an element was read. */
    SCRIPT_STATE_CALL = 73,             /**< The delimiter behind `(` was read: `)` without arguments. */
    SCRIPT_STATE_ARGUMENT = 74,         /**< An argument was read. */
    SCRIPT_STATE_CALL_END = 75,         /**< The function has returned. */
    SCRIPT_STATE_OPERAND_END = 76,      /**< What follows an operand was read. */
    SCRIPT_STATE_OPERATOR = 77,         /**< An operator was read. */
    SCRIPT_STATE_CALL_AGAIN = 78,       /**< Call the builtin function again: it waits. */

    /** Added to the states behind a condition when it is false: the body is skipped, and the body of `else` runs. */
    SCRIPT_STATE_FALSE = 128,

    SCRIPT_STATE_IF_BODY_FALSE = 146,
    SCRIPT_STATE_IF_NEXT_FALSE = 147,
    SCRIPT_STATE_ELSE_FALSE = 148,
    SCRIPT_STATE_ELSE_BODY_FALSE = 149,
    SCRIPT_STATE_WHILE_BODY_FALSE = 151,
    SCRIPT_STATE_FOR_SKIPPED_FALSE = 155,
    SCRIPT_STATE_FOR_BODY_FALSE = 156,
};

/** Bit of script_code_entry.flags: the script is freed when no thread runs it. */
#define SCRIPT_ENTRY_RELEASE_UNUSED 1

/**
 * @brief Flags of a frame while a declaration is read (script_frame.flags).
 */
enum script_declaration_flag
{
    SCRIPT_DECLARATION_STATIC = 1,   /**< `static` was read. */
    SCRIPT_DECLARATION_PUBLIC = 2,   /**< `public` was read. */
    SCRIPT_DECLARATION_EXISTING = 4, /**< A variable existed: it and those behind it get no value. */
};

/**
 * @brief Flags of a frame while an expression is read (script_frame.flags).
 */
enum script_frame_flag
{
    SCRIPT_FRAME_PREFIX = 1,     /**< A `-` or `&` before an operand was read. */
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
