#pragma once

/**
 * @file types.h
 * @brief Public layout of the SCRIPT (CLAMI) module structures.
 *
 * The CLAMI scripting engine is a stack-based bytecode interpreter
 * with a parallel source-text compiler. Its data model centres on
 * three structs:
 *
 *   - @c script_thread        -- per-execution-context state (~21 KB),
 *     embedded inside @c script_code_block. Holds the IP, a 50-deep
 *     frame stack, a 50-deep ctrl-frame stack, the lexer's last token
 *     output, scope chain pointers, and the cooperative yield flag.
 *
 *   - @c script_frame         -- one execution-state frame (24 B).
 *     The @c state field encodes the dispatcher's "opcode" via the
 *     state machine in @c engine/Scripting.md.
 *
 *   - @c script_ctrl_frame    -- per-call control frame (408 B).
 *     Holds the precedence-climbing operand + operator stacks and the
 *     argument buffer for the current call site.
 *
 * Plus the support types (@c script_operand, @c script_builtin_func,
 * @c script_builtin_const, @c script_keyword_entry, @c script_code_block,
 * @c script_code_entry, @c script_gfx_context) that round out the engine's public surface.
 *
 * Sizes (asserted below):
 *   script_builtin_func     0x18    script_builtin_const   0x08
 *   script_keyword_entry    0x08    script_frame           0x18
 *   script_operand          0x14    script_ctrl_frame      0x198
 *   script_thread           0x54B8  script_code_block      0x54C4
 *   script_code_entry       0x10C   script_gfx_context     0x08
 *
 * Namespace prefix: script_
 * Original source file: CODE.C (with sub-files SOURCE.C, COMPILE.C,
 *                               EXECUTE.C, BUILTIN.C)
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct swe_tick_context;  /**< SWE per-tick context (screen bitmap + reserved word) */

/**
 * @brief Built-in function definition entry.
 *
 * Lookup table consumed by @c script_GetBuiltinFunc and the call-site
 * resolver. @c handler is a generic @c void* because the binary stores
 * different signatures (varargs / fixed) without a discriminator -- the
 * dispatcher casts based on @c expectedArgs at call time.
 *
 * Original: script_builtin_func (typelib index 254)
 */
struct script_builtin_func {
    char *name;            /**< +0x00 NUL-terminated builtin name */
    void *handler;         /**< +0x04 dispatch target */
    int   expectedArgs;    /**< +0x08 fixed arg count (-1 = varargs) */
    int   flags;           /**< +0x0C builtin flags */
    int   field_10;        /**< +0x10 reserved */
    int   field_14;        /**< +0x14 reserved */
};
_Static_assert(sizeof(struct script_builtin_func) == 24, "script_builtin_func must be 24 bytes");

/**
 * @brief Built-in compile-time constant entry.
 *
 * Original: script_builtin_const (typelib index 255)
 */
struct script_builtin_const {
    char *name;            /**< NUL-terminated constant name */
    int   value;           /**< signed 32-bit constant value */
};
_Static_assert(sizeof(struct script_builtin_const) == 8, "script_builtin_const must be 8 bytes");

/**
 * @brief Keyword + length pair for the lexer's exact-match table.
 *
 * Original: script_keyword_entry (typelib index 259)
 */
struct script_keyword_entry {
    char *keyword;
    int   length;
};
_Static_assert(sizeof(struct script_keyword_entry) == 8, "script_keyword_entry must be 8 bytes");

/**
 * @brief One execution-state frame (24 B).
 *
 * @c state is the dispatcher's "opcode" -- see
 * @c engine/Scripting.md "ExecuteStep state machine" for the table.
 *
 * Original: script_frame (typelib index 258)
 */
struct script_frame {
    int            result;       /**< +0x00 child-result passed up the stack */
    int            state;        /**< +0x04 state-machine identifier */
    short          varType;      /**< +0x08 cached symtable type */
    short          _pad0A;
    int            nameOffset;   /**< +0x0C identifier offset from codeBase */
    int            nameLength;   /**< +0x10 identifier length */
    short          arrayIndex;   /**< +0x14 array index / patch checkpoint */
    short          flags;        /**< +0x16 frame flags */
};

/**
 * @brief One operand on the precedence-climbing stack (20 B).
 *
 * Original: script_operand (typelib index 260)
 */
struct script_operand {
    int   nameOffset;     /**< +0x00 source-text identifier offset */
    int   nameLength;     /**< +0x04 source-text identifier length */
    int   arrayIndex;     /**< +0x08 [] subscript */
    int   resolvedValue;  /**< +0x0C value resolved from symtable */
    short scopeMarker;    /**< +0x10 nested-scope marker */
    short _pad;
};

/**
 * @brief Per-call control frame (408 B).
 *
 * Holds the 15-deep operand + operator stacks for precedence climbing,
 * the per-call argument buffer (16 dwords), and the nested-scope counter
 * the EvalExpression sub-states track to balance braces.
 *
 * Original: script_ctrl_frame (typelib index 261)
 */
struct script_ctrl_frame {
    struct script_operand operands[15];     /**< +0x000 .. +0x12B */
    short                 operators[15];    /**< +0x12C .. +0x149 */
    short                 operandPtr;       /**< +0x14A operand-stack top */
    short                 operatorPtr;      /**< +0x14C operator-stack top */
    short                 scopeCounter;     /**< +0x14E nested-scope balance */
    short                 _pad150;
    short                 _pad152;
    int                   args[16];         /**< +0x154 per-call arg buffer */
    short                 argCount;         /**< +0x194 args populated */
    short                 argReadIdx;       /**< +0x196 args consumed */
};

/**
 * @brief Per-execution-context state (21 688 B).
 *
 * @c frames + @c ctrl form the two parallel 50-deep stacks the
 * dispatcher walks. @c ip / @c codeBase / @c codeEnd locate the
 * current instruction stream (which is text-shaped -- see
 * @c engine/Scripting.md). Scope chain fields capture the lexically
 * enclosing scopes for variable resolution.
 *
 * Original: script_thread (typelib index 262)
 */
struct script_thread {
    char                    *ip;                  /**< +0x0000 instruction pointer */
    char                    *codeBase;            /**< +0x0004 code start */
    char                    *codeEnd;             /**< +0x0008 code end */
    short                    lastToken;           /**< +0x000C lexer last token id */
    short                    _pad0E;
    int                      tokenData1;          /**< +0x0010 lexer aux data */
    int                      tokenData2;          /**< +0x0014 lexer aux data */
    struct script_frame      frames[50];          /**< +0x0018 .. +0x04C7 */
    int                      topResult;           /**< +0x04C8 stack-bottom result */
    struct script_ctrl_frame ctrl[50];            /**< +0x04CC .. +0x547B */
    short                    frameStackPtr;       /**< +0x547C top of frames stack */
    short                    _pad547E;
    struct swe_tick_context *tickContext;         /**< +0x5480 tick context of the running Tick */
    int                      _pad5484;
    int                      yieldFlag;           /**< +0x5488 cooperative yield */
    short                    tickGroupId;         /**< +0x548C tick scheduler group */
    short                    _pad548E;
    int                      runtimeScope;        /**< +0x5490 active scope */
    int                      entryScopeIndex;     /**< +0x5494 entry scope */
    int                      entryParentScope;    /**< +0x5498 entry parent */
    int                      grandparentScope;    /**< +0x549C grandparent scope */
    int                      useParentScope;      /**< +0x54A0 lookup flag */
    int                      _reserved54A4;
    int                      _reserved54A8;
    int                      selfId;              /**< +0x54AC self-thread id */
    int                      isRoot;              /**< +0x54B0 root-thread flag */
    int                      param;               /**< +0x54B4 caller param */
};

_Static_assert(sizeof(struct script_frame)      == 0x18,  "script_frame size regression");
_Static_assert(offsetof(struct script_frame, result)     == 0x00, "script_frame.result");
_Static_assert(offsetof(struct script_frame, state)      == 0x04, "script_frame.state");
_Static_assert(offsetof(struct script_frame, varType)    == 0x08, "script_frame.varType");
_Static_assert(offsetof(struct script_frame, nameOffset) == 0x0C, "script_frame.nameOffset");
_Static_assert(offsetof(struct script_frame, nameLength) == 0x10, "script_frame.nameLength");
_Static_assert(offsetof(struct script_frame, arrayIndex) == 0x14, "script_frame.arrayIndex");
_Static_assert(offsetof(struct script_frame, flags)      == 0x16, "script_frame.flags");

_Static_assert(sizeof(struct script_operand)    == 0x14,  "script_operand size regression");
_Static_assert(offsetof(struct script_operand, nameOffset)    == 0x00, "script_operand.nameOffset");
_Static_assert(offsetof(struct script_operand, nameLength)    == 0x04, "script_operand.nameLength");
_Static_assert(offsetof(struct script_operand, arrayIndex)    == 0x08, "script_operand.arrayIndex");
_Static_assert(offsetof(struct script_operand, resolvedValue) == 0x0C, "script_operand.resolvedValue");
_Static_assert(offsetof(struct script_operand, scopeMarker)   == 0x10, "script_operand.scopeMarker");

_Static_assert(sizeof(struct script_ctrl_frame) == 0x198, "script_ctrl_frame size regression");
_Static_assert(offsetof(struct script_ctrl_frame, operands)     == 0x000, "script_ctrl_frame.operands");
_Static_assert(offsetof(struct script_ctrl_frame, operators)    == 0x12C, "script_ctrl_frame.operators");
_Static_assert(offsetof(struct script_ctrl_frame, operandPtr)   == 0x14A, "script_ctrl_frame.operandPtr");
_Static_assert(offsetof(struct script_ctrl_frame, operatorPtr)  == 0x14C, "script_ctrl_frame.operatorPtr");
_Static_assert(offsetof(struct script_ctrl_frame, scopeCounter) == 0x14E, "script_ctrl_frame.scopeCounter");
_Static_assert(offsetof(struct script_ctrl_frame, args)         == 0x154, "script_ctrl_frame.args");
_Static_assert(offsetof(struct script_ctrl_frame, argCount)     == 0x194, "script_ctrl_frame.argCount");
_Static_assert(offsetof(struct script_ctrl_frame, argReadIdx)   == 0x196, "script_ctrl_frame.argReadIdx");

_Static_assert(sizeof(struct script_thread)     == 0x54B8, "script_thread size regression");
_Static_assert(offsetof(struct script_thread, ip)               == 0x0000, "script_thread.ip");
_Static_assert(offsetof(struct script_thread, codeBase)         == 0x0004, "script_thread.codeBase");
_Static_assert(offsetof(struct script_thread, codeEnd)          == 0x0008, "script_thread.codeEnd");
_Static_assert(offsetof(struct script_thread, lastToken)        == 0x000C, "script_thread.lastToken");
_Static_assert(offsetof(struct script_thread, tokenData1)       == 0x0010, "script_thread.tokenData1");
_Static_assert(offsetof(struct script_thread, tokenData2)       == 0x0014, "script_thread.tokenData2");
_Static_assert(offsetof(struct script_thread, frames)           == 0x0018, "script_thread.frames");
_Static_assert(offsetof(struct script_thread, topResult)        == 0x04C8, "script_thread.topResult");
_Static_assert(offsetof(struct script_thread, ctrl)             == 0x04CC, "script_thread.ctrl");
_Static_assert(offsetof(struct script_thread, frameStackPtr)    == 0x547C, "script_thread.frameStackPtr");
_Static_assert(offsetof(struct script_thread, tickContext)      == 0x5480, "script_thread.tickContext");
_Static_assert(offsetof(struct script_thread, yieldFlag)        == 0x5488, "script_thread.yieldFlag");
_Static_assert(offsetof(struct script_thread, tickGroupId)      == 0x548C, "script_thread.tickGroupId");
_Static_assert(offsetof(struct script_thread, runtimeScope)     == 0x5490, "script_thread.runtimeScope");
_Static_assert(offsetof(struct script_thread, entryScopeIndex)  == 0x5494, "script_thread.entryScopeIndex");
_Static_assert(offsetof(struct script_thread, entryParentScope) == 0x5498, "script_thread.entryParentScope");
_Static_assert(offsetof(struct script_thread, grandparentScope) == 0x549C, "script_thread.grandparentScope");
_Static_assert(offsetof(struct script_thread, useParentScope)   == 0x54A0, "script_thread.useParentScope");
_Static_assert(offsetof(struct script_thread, selfId)           == 0x54AC, "script_thread.selfId");
_Static_assert(offsetof(struct script_thread, isRoot)           == 0x54B0, "script_thread.isRoot");
_Static_assert(offsetof(struct script_thread, param)            == 0x54B4, "script_thread.param");

/**
 * @brief A single stored bytecode block (header + embedded thread).
 *
 * @c script_CodeBlocks_6B4920 is an array of these (21 700 B each).
 *
 * Original: script_code_block (typelib index 263)
 */
struct script_code_block {
    int                      prevBlock;           /**< +0x00 list link */
    int                      parentThread;        /**< +0x04 spawning thread id */
    int                      stringId;            /**< +0x08 owning string id */
    struct script_thread     thread;              /**< +0x0C inline thread state */
};

_Static_assert(sizeof(struct script_code_block) == 0x54C4, "script_code_block size regression");
_Static_assert(offsetof(struct script_code_block, prevBlock)    == 0x00, "script_code_block.prevBlock");
_Static_assert(offsetof(struct script_code_block, parentThread) == 0x04, "script_code_block.parentThread");
_Static_assert(offsetof(struct script_code_block, stringId)     == 0x08, "script_code_block.stringId");
_Static_assert(offsetof(struct script_code_block, thread)       == 0x0C, "script_code_block.thread");

/**
 * @brief One loaded script source (header + variable-length code bytes).
 *
 * @c script_CodeEntries_6B491C holds one heap pointer per 1-based string
 * id. Each entry is allocated as @c codeCapacity + 268 bytes: the
 * 0x10A-byte header, then the code bytes starting at @c code (the byte
 * right after @c externalPath, 0x10A). @c sizeof is 268 because of the
 * 4-byte alignment, so @c code[0..1] lie inside @c sizeof and every
 * @c codeCapacity + 268 allocation has 2 spare bytes at the end.
 *
 * When the entry is compiled, the bytecode follows the source text:
 * @c compiledStart = source size, @c compiledEnd = source size +
 * bytecode length, both offsets from @c code.
 *
 * Original: script_code_entry (CODE.C)
 */
struct script_code_entry {
    int   scopeIndex;          /**< +0x000 symtable scope of the entry */
    int   parentScope;         /**< +0x004 parent scope index */
    int   compiledStart;       /**< +0x008 bytecode start offset (0 = not compiled) */
    int   compiledEnd;         /**< +0x00C bytecode end offset */
    int   flags;               /**< +0x010 bit 0: release when no thread references it */
    int   codeCapacity;        /**< +0x014 code byte count (source text, then bytecode) */
    short refCount;            /**< +0x018 threads referencing the entry (rebuilt by Tick) */
    char  name[40];            /**< +0x01A entry name */
    char  externalPath[200];   /**< +0x042 XCODE source path ("" = inline code) */
    char  code[2];             /**< +0x10A first code bytes (variable length) */
};
_Static_assert(sizeof(struct script_code_entry) == 0x10C, "script_code_entry size regression");
_Static_assert(offsetof(struct script_code_entry, scopeIndex)    == 0x000, "script_code_entry.scopeIndex");
_Static_assert(offsetof(struct script_code_entry, parentScope)   == 0x004, "script_code_entry.parentScope");
_Static_assert(offsetof(struct script_code_entry, compiledStart) == 0x008, "script_code_entry.compiledStart");
_Static_assert(offsetof(struct script_code_entry, compiledEnd)   == 0x00C, "script_code_entry.compiledEnd");
_Static_assert(offsetof(struct script_code_entry, flags)         == 0x010, "script_code_entry.flags");
_Static_assert(offsetof(struct script_code_entry, codeCapacity)  == 0x014, "script_code_entry.codeCapacity");
_Static_assert(offsetof(struct script_code_entry, refCount)      == 0x018, "script_code_entry.refCount");
_Static_assert(offsetof(struct script_code_entry, name)          == 0x01A, "script_code_entry.name");
_Static_assert(offsetof(struct script_code_entry, externalPath)  == 0x042, "script_code_entry.externalPath");
_Static_assert(offsetof(struct script_code_entry, code)          == 0x10A, "script_code_entry.code");

struct insane_bitmap;     /**< @see insane/bitmap.h */
struct rect_xywh;       /**< @see insane/bitmap.h */

/**
 * @brief 8-byte graphics context header used by @c gra_* builtins.
 *
 * The two pointers are dereferenced by the @c gra_DrawRect /
 * @c gra_DrawBox / @c gra_XYPrintf wrappers -- field names
 * mirror the binary's @c game_state.screenBitmap + @c screenRect
 * usage pattern (the dispatcher hands @c &thread->tickContext to a
 * @c flags=1 builtin and the binary reinterprets it as a
 * @c script_gfx_context** because both layouts collide at the same
 * offset).
 *
 * Original: script_gfx_context (typelib index 7308)
 */
struct script_gfx_context {
    struct insane_bitmap *bitmap;     /**< +0x00 target bitmap */
    struct rect_xywh   *clipRect;   /**< +0x04 clipping rect (NULL = unclipped) */
};
_Static_assert(sizeof(struct script_gfx_context) == 8, "script_gfx_context must be 8 bytes");

/* Forward declarations for service vtables (defined in service.h). */
struct insane_script_vtable;
struct script_debug_vtable;

#ifdef __cplusplus
}
#endif
