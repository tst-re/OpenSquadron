/**
 * @file aiSys_internal.h
 * @brief Internal declarations of aiSys.lib: the _assert mapping, the
 *        assertion string constants, the module globals and the callees in
 *        other modules.
 *
 * Original files: the unnamed level-dispatch object file and
 * D:\Scoundrel\Code\RoguePC\src\ai\ai_sys.c.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "aiSys/aiSys.h"
#include "aiSys/aiSys_types.h"
#include "gsys/log.h"     /* gsys_ReportFatalAssert */
#include "gsys/memory.h"  /* gsys_Malloc_5846F0, gsys_free_584960 */

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ===================================================================== */
/*  Assertion strings (defined in aiSys_pool.c; one file name per site)  */
/* ===================================================================== */

extern const char AI_SYS_C_5E8878[];
extern const char AI_VARS_NEQ_NULL_5E88A4[];
extern const char AI_SYS_C_5E88B4[];
extern const char AI_VARS_COMMON_TARGET_GROUP_NEQ_NODE_NIL_5E88E0[];
extern const char AI_SYS_C_5E8908[];
extern const char FREELIST_NEQ_NULL_5E8934[];
extern const char AI_SYS_C_5E8948[];
extern const char NODE_NEQ_NULL_5E8974[];

/* ===================================================================== */
/*  Module globals                                                       */
/* ===================================================================== */

/* Defined in aiSys_level.c. */
extern aiSys_LevelFunctions aiSys_LevelFunctions_5E8738[20];

/* Defined in aiSys_pool.c. */
extern aiSys_AiVarsSlab *aiSys_PartialSlabsHead_645A34;
extern aiSys_AiVarsSlab *aiSys_FullSlabsHead_645A38;

/* ===================================================================== */
/*  Callees in other modules                                             */
/* ===================================================================== */

/* game.lib: current level id (a dword in the original). */
extern int game_levelId_704264;

/* ai.lib (ai.c). */
void __cdecl ai_TargetingClearLockState_40262E(struct aiSys_AiVars *aiVars);

/* Entity modules, called from aiSys_ResetSubsystems_40AB80 (original layering). */
void __cdecl convoy_ResetTauntCooldown_498820(void);
void __cdecl atpt_ResetModuleState_4906C0(void);
void __cdecl worldDevastator_ResetLoadOnceLatch_4B8B60(void);

#ifdef __cplusplus
}
#endif
