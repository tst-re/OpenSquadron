#pragma once

/**
 * @file script_internal.h
 * @brief Per-startup state owned by the SCRIPT module.
 *
 * Service handles, default capacities, builtin-table pointers, and the
 * compiler / interpreter scratchpad globals. All private to the lib --
 * public consumers go through the service vtable in @c script/service.h.
 *
 * Original source file: CODE.C
 */

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "insane/services.h"  /* struct virtherc_vtable */
#include "script/types.h"
#include "script/service.h"

/** @brief Most lines a @c CODE block may announce; a larger or negative count loads no code (a guard). */
#define SCRIPT_MAX_CODE_LINES 10000
/** @brief Most @c #include directives expanded in one code entry (a guard against a file including itself). */
#define SCRIPT_MAX_INCLUDES 32

#ifdef __cplusplus
extern "C" {
#endif

/* struct virtherc_vtable (VIRTHERC=debug console) is owned by insane/services.h. */

/**
 * @brief Cached LecShare API pointer. Set by InitClamiScriptModule.
 *
 * Original: script_Share (CODE.C @ 0x6B4830)
 */
extern struct lec_share *script_Share_6B4830;

/**
 * @brief Opaque module param (from Init). Passed to GetService.
 *
 * Original: script_Config (CODE.C @ 0x6B4910)
 */
extern void *script_Config_6B4910;

/**
 * @brief MEMORY=workspace handle acquired in Startup.
 * Original: script_MemoryService (CODE.C @ 0x6B4820)
 */
extern struct memory_buffers_vtable *script_MemoryService_6B4820;

/**
 * @brief FILE=io handle acquired in Startup.
 * Original: script_FileService (CODE.C @ 0x6B4828)
 */
extern struct stdfile_file_vtable *script_FileService_6B4828;

/**
 * @brief SYMTABLE=variables handle acquired in Startup.
 * Original: script_SymtableService (CODE.C @ 0x6B4918)
 */
extern struct insane_symtable_vtable *script_SymtableService_6B4918;

/**
 * @brief Optional VIRTHERC=debug handle.
 * Original: script_VirthercService (CODE.C @ 0x6B4908)
 */
extern struct virtherc_vtable *script_VirthercService_6B4908;

/**
 * @brief ParseConfig key 1 -- string-table capacity (default 40).
 * Original: script_DefaultCapacity1 (CODE.C @ 0x6B490C); separate storage from
 * @c script_StringCapacity_632D44, which AllocState sets.
 */
extern int script_DefaultCapacity1_6B490C;

/**
 * @brief ParseConfig key 2 -- code-block capacity.
 * Original: script_DefaultCapacity2 (CODE.C @ 0x6B4824)
 */
extern int script_DefaultCapacity2_6B4824;

/* ------------------------------------------------------------------ */
/*  Builtin-table state set by InitGlobals.                            */
/* ------------------------------------------------------------------ */

/** @brief Active built-in function table pointer used by GetBuiltinFunc. */
extern struct script_builtin_func *script_BuiltinFuncsActive_6B4834;
extern int                         script_BuiltinFuncCount_6B4904;

/** @brief Active built-in constant table pointer used by GetBuiltinConst. */
extern struct script_builtin_const *script_BuiltinConstsActive_6B482C;
extern int                          script_BuiltinConstCount_6B4914;

/** @brief Symtable vtable cached by InitGlobals. */
extern struct insane_symtable_vtable *script_SymtablePtr_6B4970;

/** @brief Mutable builtin pointers + counts (tunable via InitGlobals/ParseConfig). */
extern struct script_builtin_func  *script_FuncsPtr_6B4958;
extern int                          script_FuncCount_6B4978;
extern struct script_builtin_const *script_ConstsPtr_6B495C;
extern int                          script_ConstCount_6B497C;

/* ------------------------------------------------------------------ */
/*  Compiler scratchpad (consumed by EmitJump / PatchJump / SkipWS).   */
/* ------------------------------------------------------------------ */

/** @brief Compiler output buffer (set by CompileStep). */
extern char *script_CompileOutputBase_6B4960;

/** @brief Compiler output write cursor: byte offset into the buffer (set by CompileStep). */
extern int  *script_CompileOutputPtr_6B4964;

/** @brief Compiler output buffer capacity. */
extern int   script_CompileOutputLimit_6B4968;

/** @brief Set by CompileStep around its inner ExecuteStep call. */
extern int   script_IsCompiling_6B4974;

/** @brief Code-entry pointer table, one slot per 1-based string id
 *  (allocated by AllocState, @c script_StringCapacity_632D44 slots). */
extern struct script_code_entry **script_CodeEntries_6B491C;

/** @brief DEBUG flag word (driven by script_dbg_SetFlags / GetFlags). */
extern int   script_DebugFlags_6B4924;

/** @brief Empty-string slot returned by script_dbg_GetInfo for unknown query. */
extern char  script_dbg_EmptyString_6B4930[4];

/** @brief 200-byte scratch buffer used by script_GetLine. */
extern char  script_LineBuffer_6B4838[200];

/* ------------------------------------------------------------------ */
/*  Code-block pool (allocated by AllocState).                          */
/* ------------------------------------------------------------------ */

/** @brief Pool of script_code_block records (21700 B each). */
extern struct script_code_block *script_CodeBlocks_6B4920;

/** @brief Pool capacity (slots in script_CodeBlocks_6B4920). */
extern int   script_CodeBlockCount_632D48;

/* ------------------------------------------------------------------ */
/*  Runtime scratchpad globals.                                         */
/* ------------------------------------------------------------------ */

/** @brief The state, 5 (SCRIPT_STATE_STATEMENT) or 6, in which the last token of a statement was read. */
extern int script_LastFrameState_6B496C;

/** @brief The last error of a statement; script_ExecuteStep_512FD0 reports and returns it. */
extern int script_ErrorCode_6B4980;

/** @brief Nonzero: a thread takes one step in a tick, and the compiler one step at a time. */
extern int script_CompilerState_6B4928;

/**
 * @brief 4-byte runtime label embedded in @c DebugDisplay output.
 *
 * Original: script_DebugLabel (CODE.C @ 0x6B492C)
 */
extern char script_DebugLabel_6B492C[4];

/* ------------------------------------------------------------------ */
/*  Interpreter cycle (mutually recursive members).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Runs a thread until a step of an expression has ended.
 *
 * @param thread The thread.
 * @param singleStep Nonzero to run one state only.
 * @return 0, SCRIPT_ENDED at the end of the code, or an error (enum script_error), which has been logged except for
 *         some cases of SCRIPT_ERROR_TOO_MANY_STATES.
 */
int  __cdecl script_ExecuteStep_512FD0(struct script_thread *thread, int singleStep);
/**
 * @brief Runs script_ExecuteStep_512FD0 without carrying out the code, and writes it as compiled code.
 *
 * @param thread The thread.
 * @param singleStep Nonzero to run one state only.
 * @param outputBase Buffer for the compiled code.
 * @param outputPtr The number of bytes in it; raised by what is written.
 * @param outputLimit The number of bytes that may be written.
 * @return As script_ExecuteStep_512FD0.
 */
int  __cdecl script_CompileStep_512F57(struct script_thread *thread,
                                        int singleStep,
                                        char *outputBase,
                                        int *outputPtr,
                                        int outputLimit);
/**
 * @brief Compiles a script or procedure; the compiled code is put behind its source text.
 *
 * @param stringId The script.
 * @param compileFlags The first state: SCRIPT_STATE_BODY for a script, SCRIPT_STATE_PARAMETERS for a procedure.
 * @return 0, -1 without memory, or the error that was reported (enum script_error).
 */
int  __cdecl script_Compile_510534(int stringId, int compileFlags);
/**
 * @brief Starts a declaration when the token is a type or a modifier.
 *
 * @return 0, also for other tokens, or an error (enum script_error).
 */
int  __cdecl script_ExecuteStatement_51507E(struct script_thread *thread, int token);
/**
 * @brief Runs a state of a statement (SCRIPT_STATE_IF to SCRIPT_STATE_BLOCK, also with SCRIPT_STATE_FALSE).
 *
 * @param thread The thread.
 * @param token What the states above have read.
 * @param nameAddr Not used.
 * @param nameLen Not used.
 * @return 0, SCRIPT_ENDED for `return`, or an error (enum script_error).
 */
int  __cdecl script_HandleOperator_513F69(struct script_thread *thread, int token,
                                          char *nameAddr, int nameLen);
/**
 * @brief Runs a state of a declaration (SCRIPT_STATE_DECLARATION to SCRIPT_STATE_DECLARATION_TEXT).
 *
 * @param thread The thread.
 * @param token What the states above have read.
 * @param nameAddr The name or the body of the procedure that was read.
 * @param nameLen Its length.
 * @return 0, or an error (enum script_error).
 */
int  __cdecl script_HandleAssignment_5153C3(struct script_thread *thread,
                                             int token, char *nameAddr, int nameLen);
/**
 * @brief Runs a state of the parameters of a procedure (SCRIPT_STATE_PARAMETERS to SCRIPT_STATE_PARAMETER_NAME).
 *
 * @param thread The thread.
 * @param token What the states above have read.
 * @param nameAddr The name that was read.
 * @param nameLen Its length.
 * @return 0, or an error (enum script_error).
 */
int  __cdecl script_HandleScope_51663C(struct script_thread *thread,
                                        int token, char *nameAddr, int nameLen);
/**
 * @brief Runs a state of an expression (SCRIPT_STATE_EXPRESSION and SCRIPT_STATE_EXPRESSION_START to
 *        SCRIPT_STATE_CALL_AGAIN).
 *
 * @return The delimiter behind the expression when it has ended (enum script_delimiter), 0 while it goes on, or an
 *         error (enum script_error).
 */
int  __cdecl script_HandleControlFlow_516B91(struct script_thread *thread);

int  __cdecl script_CallBuiltin_518651(struct script_thread *thread,
                                        int funcIdx, int nameLen, int *outResult);
int  __cdecl script_SpawnUserFunc_510367(int parentScope, int callerIdx,
                                          char *funcName, int nameLen);
int  __cdecl script_CreateThread_510A49(int stringId, int parentThread,
                                         int codeOffset, int codeEndOffset, int param);
int *__cdecl script_CreateProc_51027D(int parentScope, int childScope, int refScope,
                                       char *funcName, int nameLen,
                                       char *codeStart, char *codeEnd);

/**
 * @brief Enters a state. The state inherits whether the code is skipped.
 *
 * @return 0, or SCRIPT_ERROR_TOO_MANY_STATES.
 */
int script_PushState(struct script_thread *thread, int state);

void __cdecl script_ClearCodeBlock_510C44(struct script_code_block *block);
void __cdecl script_CleanupStringRefs_50FF08(int stringId);
void __cdecl script_FreeState_50DF82(void);
void __cdecl script_ReportError_511079(struct script_code_block *block, char *errorPos);

#ifdef __cplusplus
}
#endif
