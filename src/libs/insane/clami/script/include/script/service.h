#pragma once

/**
 * @file service.h
 * @brief 17-slot @c SCRIPT=insane_clami service vtable + 3-slot
 *        @c DEBUG=insane_clami_debug vtable + module lifecycle for
 *        @c script.lib.
 *
 * Slot layout matches the binary's @c script_ScriptVtable_632CF0
 * initialiser.
 *
 * Namespace prefix: script_
 * Original source file: CODE.C
 */

#include <stddef.h>

#include "lecshare/types.h"
#include "script/types.h"
#include "symtable/service.h"   /* insane_symtable_vtable for InitGlobals decl */

#ifdef __cplusplus
extern "C" {
#endif

/* The SWE tick context is only passed through (Tick -> thread ->
 * flag-bit-0 builtins); its layout is owned by the SWE headers. */
struct swe_tick_context;

/**
 * @brief 17-slot SCRIPT service vtable.
 *
 * Slot order matches @c script_ScriptVtable_632CF0 exactly.
 *
 * Original: insane_script_vtable
 */
struct insane_script_vtable {
    int   (__cdecl *Reset_50DFEF)(void);
    int   (__cdecl *LoadCode_50F421)(char *codeData, int parentScope, char *name, int codeSize, int flags);
    int   (__cdecl *ReleaseString_50FE7E)(int stringId);
    int   (__cdecl *Save_50E82E)(void *file);
    int   (__cdecl *Load_50EED9)(void *file);
    int   (__cdecl *LoadFromText_50E0B5)(void *file, int parentScope);
    int   (__cdecl *SaveToText_50E643)(void *file, int stringId, int indentLevel);
    void *(__cdecl *GetSource_51002C)(int stringId);
    int   (__cdecl *IsRunning_510F79)(int stringId);
    int   (__cdecl *Execute_510881)(int stringId, int param);
    int   (__cdecl *StopThread_510913)(int param);
    int   (__cdecl *IsParamRunning_510FDB)(int param);
    void  (__cdecl *Tick_510C8E)(struct swe_tick_context *tickContext, int tickId);
    int   (__cdecl *GetBuiltinFuncCount_511041)(void);
    struct script_builtin_func  *(__cdecl *GetBuiltinFunc_511055)(int index);
    int   (__cdecl *GetBuiltinConstCount_51104B)(void);
    struct script_builtin_const *(__cdecl *GetBuiltinConst_511068)(int index);
};
_Static_assert(sizeof(struct insane_script_vtable) == 68, "insane_script_vtable must be 68 bytes");

/**
 * @brief 3-slot DEBUG=insane_clami_debug service vtable.
 *
 * Original: script_debug_vtable
 */
struct script_debug_vtable {
    char *(__cdecl *GetInfo_511679)(int query);
    int   (__cdecl *SetFlags_5116B5)(int flags);
    int   (__cdecl *GetFlags_5116C2)(void);
};
_Static_assert(sizeof(struct script_debug_vtable) == 12, "script_debug_vtable must be 12 bytes");

/* ------------------------------------------------------------------ */
/*  Global vtables + tables                                            */
/* ------------------------------------------------------------------ */

/** @brief Module lifecycle vtable registered under @c LECMODULE=insane_clami_script. */
extern struct lec_module_vtable    script_ModuleVtable_632CE0;

/** @brief 17-slot SCRIPT service vtable. */
extern struct insane_script_vtable script_ScriptVtable_632CF0;

/** @brief 3-slot DEBUG service vtable. */
extern struct script_debug_vtable  script_DebugVtable_632D38;

/** @brief Default 1-entry built-in function table ("sleep" + sentinel). */
extern struct script_builtin_func  script_BuiltinFuncs_632C90[2];

/** @brief Default 2-entry built-in constant table (TRUE / FALSE + sentinel). */
extern struct script_builtin_const script_BuiltinConsts_632CC0[3];

/** @brief Active built-in function table (mutable; ParseConfig/key=3 sets). */
extern struct script_builtin_func  *script_BuiltinFuncsPtr_632CD8;

/** @brief Active built-in constant table (mutable; ParseConfig/key=4 sets). */
extern struct script_builtin_const *script_BuiltinConstsPtr_632CDC;

/** @brief Initial code-string table capacity (default 100, ParseConfig/key=1 sets). */
extern int script_StringCapacity_632D44;

/** @brief Auto-compile-on-load flag (default 1). */
extern int script_AutoCompile_632D4C;

/** @brief 28-keyword lexer table (consumed by GetNextToken). */
extern struct script_keyword_entry script_KeywordTable_633B20[28];

/* ------------------------------------------------------------------ */
/*  Lifecycle (module slots)                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Initializes INSANE CLAMI script module.
 * @return Always 0.
 * @details Registers LECMODULE (lifecycle), SCRIPT (scripting engine), and DEBUG (diagnostics)
 *          services. Sets default capacities (40) and installs sub-vtable pointers.
 */
int  __cdecl script_InitClamiScriptModule_50DB50(struct lec_share *share, void *param);
/**
 * @brief Parses script module configuration from varargs key-value pairs.
 * @return 0 on success, -1 on unknown key.
 * @details Iterates key-value pairs: key 1 = string capacity, 2 = code-block capacity, 3 = builtin
 *          functions table, 4 = builtin constants table. Key 0 terminates.
 */
int         script_ParseConfig_50DBCE(int key, ...);

/**
 * @brief Script module shutdown -- unregisters DEBUG, SCRIPT, and LECMODULE services.
 * @return Result of the last UnregisterService call.
 */
int  __cdecl script_Shutdown_50DC94(void);
/**
 * @brief Script module startup -- acquires MEMORY, FILE, SYMTABLE, VIRTHERC services then allocates
 *        engine state.
 * @return 0 on success, -1 if a required service is unavailable.
 * @details Required services: MEMORY, FILE, SYMTABLE. Optional service: VIRTHERC (debug console
 *          output).
 */
int  __cdecl script_Startup_50DCCB(void);
/**
 * @brief Module Cleanup -- releases services + frees state.
 */
void __cdecl script_Cleanup_50DDC0(void);

/**
 * @brief Allocates script engine state -- string table + code blocks + primes globals.
 * @param stringCapacity Max strings in string table.
 * @param codeBlockCapacity Max code blocks (21700 B each).
 * @param builtinFuncs Built-in function definition table.
 * @param builtinConsts Built-in constant definition table.
 * @return 0 on success, -1 on allocation failure.
 * @details Counts active built-in functions / constants by walking until the sentinel @c NULL name,
 *          then allocates the @c script_CodeEntries pointer table (4 B per slot) and the @c
 *          script_CodeBlocks array (21700 B per block, == @c sizeof(script_code_block) == 0x54C4). Both
 *          arrays are memset-zeroed before InitGlobals primes the builtin/symtable cache pointers.
 *
 * Original: CODE.C
 */
int  __cdecl script_AllocState_50DE1C(int stringCapacity,
                                       int codeBlockCapacity,
                                       struct script_builtin_func *builtinFuncs,
                                       struct script_builtin_const *builtinConsts);

/**
 * @brief Allocates a code entry by name (strlen wrapper).
 * @param codeCapacity Code data area size.
 * @param parentScope Parent scope index.
 * @param name Script / block name (NUL-terminated).
 * @return 1-based string ID, or 0 on failure.
 */
int  __cdecl script_AllocCodeEntry_50F4A3(int codeCapacity, int parentScope, char *name);

/**
 * @brief Same as AllocCodeEntry with explicit name length.
 * @details The code buffer has two zero bytes after @p codeCapacity (the size of
 *          @c script_code_entry includes @c code[2]). Guard: the name is cut to the 39 characters of
 *          @c name.
 *
 * Original: CODE.C
 */
int  __cdecl script_AllocCodeEntryInternal_50F4C9(int codeCapacity,
                                                   int parentScope,
                                                   char *name,
                                                   size_t nameLen);

/**
 * @brief Preprocessor (#define + #include).
 * @details Guard: an include path longer than 199 bytes, or more than @c SCRIPT_MAX_INCLUDES includes
 *          in one entry, is not opened; a failed reallocation keeps the entry unchanged.
 *
 * Original: CODE.C
 */
int  __cdecl script_FinalizeCode_50F5D2(int stringId);

/**
 * @brief Inverse of FinalizeCode.
 *
 * Quirk: the scan for the end of a //$$INCLUDE: line stops at '\r' (or NUL), so with LF-only line ends
 *        it runs to the end of the text and the include block is not stripped.
 * Original: CODE.C
 */
int  __cdecl script_PrepareSource_50FBAA(int stringId);

/**
 * @brief Copies the @p lineIndex-th source line into the static line buffer @c script_LineBuffer_6B4838
 *        and returns its address.
 * @param stringId 1-based code-entry id.
 * @param lineIndex 0-based line number (negative -> empty string).
 * @return @c script_LineBuffer_6B4838.
 * @details Truncates copies past 199 chars and zeros the last character when it is below 32 (CR/LF).
 *
 * Quirk: the last-character test is a signed @c char compare, so a trailing byte >= 0x80 is stripped as
 *        well.
 */
char *__cdecl script_GetLine_5100CA(int stringId, int lineIndex);

/**
 * @brief Source line count (LF-delimited).
 */
int  __cdecl script_GetLineCount_510206(int stringId);

/* ------------------------------------------------------------------ */
/*  Parser / lexer / expression evaluator                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Resolve variable name to value with optional pre-inc/dec.
 *
 * Original: CODE.C
 */
int  __cdecl script_ResolveVar_518BCB(struct script_thread *thread,
                                       char *name, int nameLen,
                                       int arrayIdx, int isDeref,
                                       int *outValue);

/**
 * @brief Intern a string literal in scope-0 symtable.
 *
 * Quirk: the reuse comparison reads the source bytes as signed @c char, so a literal containing bytes
 *        >= 0x80 never matches its stored copy and is re-allocated under the same @c $STRING_ name.
 * Original: CODE.C
 */
int  __cdecl script_InternString_518207(struct script_thread *thread,
                                         char *strData, int strLen,
                                         int *outPtr);

/**
 * @brief Computes one operator of an expression from two entries of the operand stack.
 *
 * @details Quirk: a compound assignment is computed twice, once for the variable and once for the result.
 *          A division or remainder by 0 returns SCRIPT_ERROR_DIVISION_BY_ZERO, which ends the script (Guard: for `/`
 *          and `%`; the compound forms always did). -2147483648 / -1 is -2147483648 and its remainder 0 (Guard).
 * @param thread The running script.
 * @param lhsIdx Operand left of the operator, or below a prefix operator.
 * @param rhsIdx Operand right of the operator.
 * @param opIdx The operator (enum script_operator).
 * @param outValue Receives the result.
 * @return 0, or a value of enum script_error.
 */
int __cdecl script_EvalOperator_51927D(struct script_thread *thread, int lhsIdx, int rhsIdx, int opIdx, int *outValue);

/**
 * @brief Shunting-yard reduction.
 *
 * Quirk: the scopeMarker gate stops a reduction at a parenthesised group boundary, so a group whose
 *        operators have mixed precedence can leave an operator unreduced.
 * Original: CODE.C
 */
int  __cdecl script_ReduceStack_518E5D(struct script_thread *thread, int token);

/**
 * @brief Lexer entry.
 *
 * Quirk: the @c $ bytecode path consumes a fixed 9-byte record.
 * Original: CODE.C
 */
int  __cdecl script_GetNextToken_51A398(struct script_thread *thread, int peekOnly);

/**
 * @brief Parse identifier + trailing delimiter.
 *
 * Original: CODE.C
 */
int  __cdecl script_ParseIdentifier_51A841(struct script_thread *thread,
                                            int *outOffset,
                                            unsigned int *outLen);

/**
 * @brief Parse declaration delimiter (; , = etc.).
 *
 * Original: CODE.C
 */
int  __cdecl script_ParseDeclDelim_51ABFE(struct script_thread *thread);

/**
 * @brief Parse brace-delimited block (skip).
 *
 * Original: CODE.C
 */
int  __cdecl script_ParseMiscBlock_51A05B(struct script_thread *thread,
                                           int *outOffset, int *outLen);

/**
 * @brief Parse call-arg delimiter.
 *
 * Original: CODE.C
 */
int  __cdecl script_ParseCallDelim_51C12C(struct script_thread *thread, int parenMode);

/**
 * @brief Parse operator / punctuation token.
 *
 * Original: CODE.C
 */
int  __cdecl script_ParseOperator_51BC84(struct script_thread *thread, int isUnary);

/**
 * @brief Parse next expression token (literal / unary / id / builtin).
 *
 * Original: CODE.C
 */
int  __cdecl script_EvalExpression_51ADF5(struct script_thread *thread,
                                           int *outData1,
                                           unsigned int *outData2);

/**
 * @brief Set up frame stack for a control-flow statement keyword.
 */
int  __cdecl script_CompileStatement_51380B(struct script_thread *thread, int token);

/**
 * @brief Render script-engine state to VIRTHERC console.
 *
 * Quirk: the thread numbering continues from the code-block count (the same counter is reused), so the
 *        first thread is printed with the number of loaded code blocks.
 * Original: CODE.C
 */
void __cdecl script_DebugDisplay_511486(void);

/* Operator precedence + right-associativity + per-type sizes. */
extern const char          script_OpRightAssoc_633A90[64];
extern const char          script_OpPrecedence_633AD0[64];
extern const unsigned char script_TypeSizes_633B10[16];

/* ------------------------------------------------------------------ */
/*  Builtin tables, debug slots, helpers                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Returns the number of registered built-in functions.
 */
int  __cdecl script_GetBuiltinFuncCount_511041(void);
/**
 * @brief Returns the number of registered built-in constants.
 */
int  __cdecl script_GetBuiltinConstCount_51104B(void);
/**
 * @brief Returns a built-in function entry by index.
 */
struct script_builtin_func  *__cdecl script_GetBuiltinFunc_511055(int index);
/**
 * @brief Returns a built-in constant entry by index.
 */
struct script_builtin_const *__cdecl script_GetBuiltinConst_511068(int index);

/**
 * @brief Converts a code position to (line, column) numbers.
 * @param stringId 1-based code-entry ID.
 * @param outCol Receives 0-based column (NULL to skip).
 * @param outLine Receives 0-based line (NULL to skip).
 * @param pos Target position in code data.
 * @return 0-based line number.
 * @details Scans from code start to @p pos, counting '\n' for lines. Line and column are 0-based.
 */
int  __cdecl script_PosToLineCol_5113CE(int stringId, int *outCol, int *outLine, char *pos);

/**
 * @brief Returns debug interface info string.
 * @param query 0 = module name, 1 = interface name, 2 = description.
 * @return Info string, or @c script_dbg_EmptyString_6B4930 for unknown queries.
 */
char *__cdecl script_dbg_GetInfo_511679(int query);
/**
 * @brief Sets debug flags for the script module.
 */
int  __cdecl script_dbg_SetFlags_5116B5(int flags);
/**
 * @brief Returns the current debug flags.
 */
int  __cdecl script_dbg_GetFlags_5116C2(void);

/**
 * @brief Strips leading whitespace + trailing CR/LF (twice), then copies the result into @p
 *        Destination.
 * @param dest Output buffer.
 * @param src Text to trim.
 *
 * Quirk: an empty result reads and writes @c Destination[-1].
 */
void __cdecl script_ExtractName_5116CC(char *dest, char *src);
/**
 * @brief Skips @p n whitespace-separated tokens in @p str.
 * @param str Text.
 * @param n Number of tokens to skip.
 * @return Pointer past the n-th token.
 * @details For each token: skip leading spaces / tabs, then advance past the token until next
 *          whitespace or NUL.
 */
char *__cdecl script_GetToken_511798(char *str, int n);

/**
 * @brief Releases the code entry referenced by a type-14 (string) variable's stored string-id when it
 *        goes out of scope.
 * @param stringIdPtr The variable's data area; its first 4 bytes hold the string id (cleared after the
 *       release).
 * @details @c symtable_VarFree calls this on type-14 vars; if the slot is still allocated, calls @c
 *          ReleaseString to drop it.
 */
void __cdecl script_FreeString_510839(int *stringIdPtr);

/**
 * @brief @c sleep builtin -- requests a cooperative yield.
 * @param threadCtx Address of the calling thread's @c tickContext.
 * @return Always 0.
 * @details Registered with flags bit 0, so CallBuiltin passes @c &thread->tickContext (thread + 0x5480)
 *          as the first argument. The builtin writes 1 eight bytes further, into @c thread->yieldFlag
 *          (thread + 0x5488), which makes Tick stop running the thread for this tick.
 */
int  __cdecl script_Sleep_512F00(struct swe_tick_context **threadCtx);
/**
 * @brief Stores script engine global pointers.
 * @return Always 0.
 * @details Caches pointers to built-in function/constant tables, their counts, and the symtable service
 *          vtable.
 */
int  __cdecl script_InitGlobals_512F20(struct script_builtin_func *funcsPtr,
                                       int funcCount,
                                       struct script_builtin_const *constsPtr,
                                       int constCount,
                                       struct insane_symtable_vtable *symtableVtable);
/**
 * @brief Clears script global pointers (no-op in the binary).
 */
void __cdecl script_ClearGlobals_512F52(void);

/**
 * @brief Maps a CLAMI error code (negative) onto its log-message string, then writes it via @c
 *        lec_LogMessage_550950 to LecShare's ring buffer.
 * @return The original @p errorCode (passthrough).
 */
int  __cdecl script_LogError_519AEA(int errorCode);
/**
 * @brief Emits a '$j' bytecode jump placeholder.
 * @return 0 ok, -238 output buffer overflow.
 * @details Writes 9 bytes: '$' (0x24) 'j' (0x6A) type (0) offset (0x00000000) + 2 pad. Saves the output
 *          position in @c frames[fp].arrayIndex for later back-patching by @c script_PatchJump. No-op
 *          when not compiling.
 *
 * Quirk: callers ignore the return value (an output overflow is not propagated).
 */
int  __cdecl script_EmitJump_519DC8(struct script_thread *thread);
/**
 * @brief Back-patches a '$j' jump placeholder previously emitted by @ref script_EmitJump_519DC8.
 * @return 0 ok, -238 output buffer overflow.
 * @details Rewinds outputPtr to @c frames[fp].arrayIndex, writes '$j' with @c lastToken as type and
 *          (currentPos - patchPos) as offset, then restores outputPtr. No-op when not compiling.
 *
 * Quirk: jump offsets are patched as 16-bit values, so a jump over more than 32767 bytes of bytecode
 *        wraps.
 */
int  __cdecl script_PatchJump_519EF7(struct script_thread *thread);
/**
 * @brief Skips whitespace and comments, advancing @c thread->ip.
 * @return 0 = next token ready, -1 = EOF in whitespace, -2 = unterminated block comment, -3 = EOF in
 *         line comment.
 * @details Skips: whitespace (<= 0x20), block comments (slash-star ... star-slash), line comments (//
 *          ... newline). Loops until a non-skip byte is seen.
 */
int  __cdecl script_SkipWhitespace_51A229(struct script_thread *thread);
/**
 * @brief Checks for a bytecode jump '$j' marker at the current IP.
 * @return Jump-type byte, or 0 if no jump.
 * @details If @c ip[0..1] == '$j': in compiled mode reads jump type (ip[2]) and advances IP by the
 *          offset at ip[3..6]. In source mode skips the 9-byte placeholder. @p peekOnly suppresses the
 *          IP advance.
 */
int  __cdecl script_CheckBytecodeJump_51A7B2(struct script_thread *thread, int peekOnly);

/* ------------------------------------------------------------------ */
/*  SCRIPT service slot implementations                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Drops every code entry and cleans up referenced threads.
 * @return Not meaningful (callers ignore it).
 * @details Two passes: 1) For each string-table slot: free the code entry memory + null the pointer. 2)
 *          For each pool block: if active, CleanupStringRefs to drop the thread + its
 *          descendants/ancestors.
 *
 * Quirk: pass 1 has already emptied every slot, so CleanupStringRefs returns early on its NULL-entry
 *        test and active blocks keep their @c stringId (now dangling) and their runtime scopes.
 * Original: CODE.C
 */
int   __cdecl script_Reset_50DFEF(void);
/**
 * @brief Loads source code into a new code entry.
 * @return String ID (1-based), or 0 on failure.
 * @details Allocates the entry, copies @p codeData into the code bytes (offset 0x10A), sets the flags
 *          word, and runs the preprocessor.
 */
int   __cdecl script_LoadCode_50F421(char *codeData, int parentScope, char *name, int codeSize, int flags);
/**
 * @brief Frees the code entry at the given string id.
 * @param stringId 1-based code entry id (0 = no-op).
 * @details Calls CleanupStringRefs first to drop any threads that referenced the entry; then frees the
 *          entry's symtable scope via @c symtable_FreeEntry; then frees the entry memory and clears the
 *          pool slot.
 *
 * Original: CODE.C
 */
int   __cdecl script_ReleaseString_50FE7E(int stringId);
/**
 * @brief Saves script engine state to a binary file.
 * @param file FILE=io handle positioned at the container start.
 * @return 0 on success, -108 if header write fails.
 * @details Container layout: @c "CODExxxxCHDR" prologue + version 0x1001 + @c BLCK section per code
 *          entry (slot index + 268 B header + code data) + @c THRD section per active thread (block
 *          index + relocatable code-base ref + 21700 B block). The container size is patched into the
 *          prologue at the end.
 */
int   __cdecl script_Save_50E82E(void *file);
/**
 * @brief Loads script engine state from a binary container file.
 * @param file File handle (FILE=io service).
 * @return 0 ok, -107 read err, -102 bad header, -103 ext file missing, -1 alloc fail.
 * @details Resets the engine, reads the @c "CODExxxxCHDR" magic header (version 0x1001), then iterates
 *          @c BLCK and @c THRD chunks:
 *
 * Quirk: both chunk loops reuse @c i as the loop counter and as the slot index read from the chunk, so
 *        the chunk count only bounds the loop while the stored indices stay below it.
 * Original: CODE.C
 */
int   __cdecl script_Load_50EED9(void *file);
/**
 * @brief Loads a script from a text configuration file.
 * @return String ID (1-based), or 0 on failure.
 * @details Recognised forms: - @c "XCODE filename [name]" -- raw bytes from an external file. - @c
 *          "CODE linecount [name]" -- next @c linecount lines inline. - @c "FCODE [name]" + @c FCSTART
 *          / lines / @c FCEND -- fenced block. Runs @ref script_FinalizeCode_50F5D2 on the result so
 *          that the @c #define / @c #include preprocessor expands inline before any compile pass
 *          starts. Guard: a @c CODE count below 0 or above @c SCRIPT_MAX_CODE_LINES loads no code, and
 *          a missing line at the end of the file reads as empty. Format: docs/formats/slb.md.
 */
int   __cdecl script_LoadFromText_50E0B5(void *file, int parentScope);
/**
 * @brief Saves a script to text configuration format.
 * @param file FILE=io handle.
 * @param stringId 1-based code-entry id (0 = write "CODE 0").
 * @param indentLevel Number of leading spaces.
 * @return Last Printf / FinalizeCode result.
 * @details Inverse of @ref script_LoadFromText_50E0B5: - @c "XCODE path [name]" for entries with an
 *          external path. - @c "FCODE / FCSTART / FCEND" for >= 5 lines. - @c "CODE N [name]" for < 5
 *          lines. - @c "CODE 0" for empty / NULL entries. Calls @ref script_PrepareSource_50FBAA before
 *          write and @ref script_FinalizeCode_50F5D2 after, so the source-buffer mutation is reversed
 *          by the time the function returns.
 */
int   __cdecl script_SaveToText_50E643(void *file, int stringId, int indentLevel);
/**
 * @brief Returns an allocated copy of the original source-text body.
 * @return Allocated source copy, or NULL.
 * @details Reverses the preprocessor (PrepareSource), allocates @c codeCapacity bytes via the MEMORY
 *          service, copies the source-text body, then re-applies the preprocessor (FinalizeCode) to
 *          leave the entry in its compilable state. Caller owns the returned buffer.
 *
 * Original: CODE.C
 */
void *__cdecl script_GetSource_51002C(int stringId);
/**
 * @brief Checks whether any code block references the given string id.
 * @param stringId 1-based code-entry id, or -1 to ask "any thread active at all".
 * @return 1 if a matching block exists, 0 otherwise.
 *
 * Quirk: @c IsRunning(0) returns 1 whenever any pool slot is free (a free slot has @c stringId 0).
 * Original: CODE.C
 */
int   __cdecl script_IsRunning_510F79(int stringId);
/**
 * @brief Spawns a root thread executing the given code entry.
 * @return 1-based block index, or 0 on failure.
 * @details Auto-compiles if not yet compiled (when @c script_AutoCompile is truthy). Creates a root
 *          thread (parent=0) over the compiled-bytecode range or the source-text range.
 */
int   __cdecl script_Execute_510881(int stringId, int param);
/**
 * @brief Stops threads whose param value matches.
 * @return Not meaningful (callers ignore it).
 * @details For each active block matching @p param (or all if -1): CleanupStringRefs to clear the block
 *          + its descendants/ancestors. For specific @p param, also walks the parent + child chains
 *          cleaning each segment.
 */
int   __cdecl script_StopThread_510913(int param);
/**
 * @brief Checks whether any thread carries the given param value.
 * @param param Param to match, or -1 for "any active thread".
 * @return 1 if a matching thread exists, 0 otherwise.
 *
 * Original: CODE.C
 */
int   __cdecl script_IsParamRunning_510FDB(int param);
/**
 * @brief Per-tick scheduler -- runs ExecuteStep on each root thread of the matching tickGroupId.
 * @param tickContext SWE tick context (handed to flag-bit-0 builtins).
 * @param tickId Tick group to run.
 *
 * Quirk: when a child thread finishes, its @c frames[0].result is copied into the parent's @c
 *        frames[0].result; a thread that runs 50000 steps without yielding is reported ("Thread stuck
 *        in loop") and cleared.
 */
void  __cdecl script_Tick_510C8E(struct swe_tick_context *tickContext, int tickId);

#ifdef __cplusplus
}
#endif
