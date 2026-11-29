/**
 * @file aiSys.h
 * @brief Public API of the AI system core: per-level hook dispatch and the
 *        AiVars slab pool.
 *
 * Original files: an unnamed level-dispatch object file (the four
 * *CurrentLevel dispatchers and the level table) and
 * D:\Scoundrel\Code\RoguePC\src\ai\ai_sys.c (slab pool, attach / detach).
 *
 * The module has two jobs:
 *   1. Per-level lifecycle dispatch -- Initialize / Restart / Finalize /
 *      Tick routed through the static aiSys_LevelFunctions_5E8738 table,
 *      indexed by the current level id.
 *   2. AiVars allocation -- a pool of 4-slot slabs that hands out runs of
 *      428-byte aiSys_AiVars blocks, binds them to message objects and takes
 *      them back on detach.
 *
 * This header only forward-declares the AI structures, so libraries that
 * keep their own layout mirror of aiSys_AiVars can include it. The full
 * definitions live in aiSys/aiSys_types.h.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct aiSys_AiVars;
struct message_object;

/**
 * @brief Per-type initialisation callback run by aiSys_AttachToCraft_40AC10.
 *
 * Called as onInit(craft, aiVars->typeState, forcedOverrideArgs) after the
 * common AiVars fields are set.
 */
typedef void (__cdecl *aiSys_attach_init_fn)(struct message_object *craft,
                                             void *typeState,
                                             int *forcedOverrideArgs);

/**
 * @brief Calls the Initialize hook of the current level.
 * @return The hook's return value (the caller ignores it).
 */
int __cdecl aiSys_InitializeCurrentLevel_40AB20(void);

/**
 * @brief Calls the Restart hook of the current level.
 * @return The hook's return value (the caller ignores it).
 */
int __cdecl aiSys_RestartCurrentLevel_40AB33(void);

/**
 * @brief Calls the Finalize hook of the current level.
 * @return The hook's return value (the caller ignores it).
 */
int __cdecl aiSys_FinalizeCurrentLevel_40AB46(void);

/**
 * @brief Calls the Tick hook of the current level.
 * @param dt Step time in seconds, forwarded unchanged to the level hook.
 * @return The hook's return value (the caller ignores it).
 */
int __cdecl aiSys_TickCurrentLevel_40AB59(float dt);

/**
 * @brief Clears the AiVars slab lists and resets three entity-module latches at level start.
 */
void __cdecl aiSys_ResetSubsystems_40AB80(void);

/**
 * @brief Frees every AiVars slab on the partial and the full list.
 */
void __cdecl aiSys_FreeAllSlabs_40ABB2(void);

/**
 * @brief Allocates an AiVars block for a craft, initialises its common fields and runs the type init
 *        callback.
 * @param outSlot Entity field that receives the AiVars pointer.
 * @param extraBytes Size of the per-type state after the 428-byte AiVars.
 * @param craft Message object the AI drives.
 * @param onInit Optional per-type init callback; NULL skips it.
 * @param forcedOverrideArgs Optional event payload with counter pointers at +0x10 / +0x14; NULL = none.
 * @return 1 on success, 0 when the allocation failed. No caller reads it.
 *
 * Original: ai_sys.c
 */
char __cdecl aiSys_AttachToCraft_40AC10(struct aiSys_AiVars **outSlot,
                                        int extraBytes,
                                        struct message_object *craft,
                                        aiSys_attach_init_fn onInit,
                                        int *forcedOverrideArgs);

/**
 * @brief Allocates a run of contiguous 428-byte slots from the AiVars slab pool.
 * @param requestedSize Bytes needed (428 + extraBytes).
 * @return The first slot of the run, or NULL when the first-slab allocation fails.
 *
 * Original: ai_sys.c
 */
struct aiSys_AiVars *__cdecl aiSys_AllocAiVarsSlot_40ADBB(int requestedSize);

/**
 * @brief Releases the AiVars block of an entity.
 * @param slotPtr Entity field that holds the AiVars pointer; it is not cleared.
 */
void __cdecl aiSys_DetachAiVars_40B096(struct aiSys_AiVars **slotPtr);

/**
 * @brief Returns the slot run of an AiVars block to its slab.
 * @param aiVars Block returned by aiSys_AllocAiVarsSlot_40ADBB.
 *
 * Original: ai_sys.c
 */
void __cdecl aiSys_FreeAiVarsSlot_40B0B9(struct aiSys_AiVars *aiVars);

/**
 * @brief Destroys the craft driven by an AiVars block once its spline path has ended.
 * @param aiVars AI state of the craft.
 */
void __cdecl aiSys_DestroyAiCraftAtPathEnd_40B24C(struct aiSys_AiVars *aiVars);

#ifdef __cplusplus
}
#endif
