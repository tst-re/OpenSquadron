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
 * @brief ParseConfig key 1 -- string-table capacity (default 100).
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

/**
 * @brief Last-popped frame state, written by the state-7 token-pop
 *        path inside @c ExecuteStep so the dispatcher can resume on
 *        the next iteration. Consumed by the same handler.
 *
 * Original: script_LastFrameState (CODE.C @ 0x6B496C)
 */
extern int script_LastFrameState_6B496C;

/**
 * @brief Top-of-iteration error code latch shared by ExecuteStep and
 *        its sub-handlers. Consumed by @c LogError when non-zero.
 *
 * The original takes the address-of via @c (_DWORD *) cast on this
 * @c int symbol, which the port resolves to a plain integer.
 *
 * Original: script_ErrorCode (CODE.C @ 0x6B4980)
 */
extern int script_ErrorCode_6B4980;

/**
 * @brief Compile-mode flag passed through to ExecuteStep's singleStep
 *        argument by Tick. Set to 0 in normal Tick calls; CompileStep
 *        does not write here -- it sets @c script_IsCompiling instead.
 *
 * Original: script_CompilerState (CODE.C @ 0x6B4928)
 */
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

int  __cdecl script_ExecuteStep_512FD0(struct script_thread *thread, int singleStep);
int  __cdecl script_CompileStep_512F57(struct script_thread *thread,
                                        int singleStep,
                                        char *outputBase,
                                        int *outputPtr,
                                        int outputLimit);
int  __cdecl script_Compile_510534(int stringId, int compileFlags);
int  __cdecl script_ExecuteStatement_51507E(struct script_thread *thread, int token);
int  __cdecl script_HandleOperator_513F69(struct script_thread *thread, int token,
                                          char *nameAddr, int nameLen);
int  __cdecl script_HandleAssignment_5153C3(struct script_thread *thread,
                                             int token, char *nameAddr, int nameLen);
int  __cdecl script_HandleScope_51663C(struct script_thread *thread,
                                        int token, char *nameAddr, int nameLen);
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

void __cdecl script_ClearCodeBlock_510C44(struct script_code_block *block);
void __cdecl script_CleanupStringRefs_50FF08(int stringId);
void __cdecl script_FreeState_50DF82(void);
void __cdecl script_ReportError_511079(struct script_code_block *block, char *errorPos);

#ifdef __cplusplus
}
#endif
