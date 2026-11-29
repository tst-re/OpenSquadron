/**
 * @file worldObjects.h
 * @brief Public API of the worldObjects module: per-level model preload,
 *        type-dispatched creation of level and generator objects,
 *        spatial-grid classification, mission-state spawn gating, and
 *        game-event / spline-node effect application.
 *
 * Original source file: D:/Scoundrel/Code/RoguePC/src/Objects/WorldObjects.c
 */

#pragma once

#include <stdint.h>

#include "worldObjects/worldObjects_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Tell whether the alternate model of a world-object class is used.
 * @param modelClassId Model-class index 0..7 (1 = AT-ST, 3 = landing platform, 4 = turrets).
 * @return 1 for classes 1, 2 and 5; 0 for every other value.
 */
int __cdecl worldObjects_GetModelVariantFlag_46CA90(enum worldObjects_model_class modelClassId);

/**
 * @brief Preload every world-object model, walker animation, shadow material and texture animation the
 *        loaded level needs.
 * @return Always 1.
 */
char worldObjects_LoadLevelModels_4C0100(void);

/**
 * @brief Module shutdown hook.
 * @return Always 1.
 * @details Frees nothing.
 */
char worldObjects_Shutdown_4C0CAF(void);

/**
 * @brief Create the message object for a level placement record and give it its first 1/30 s tick.
 * @param initData Level placement record; the handler receives it as its MSG_EVENT_INIT payload. Its
 *       objectId receives the new id.
 * @return Message object id of the new object (message_NewObject asserts on failure; 0xFFFF only if it
 *         returns NODE_NIL).
 */
uint16_t __cdecl worldObjects_SpawnObject_4C0CB6(struct l3d_object *initData);

/**
 * @brief Create the message object for one generator clone and give it its first 1/30 s tick.
 * @param spawnArgs Spawn arguments built by the generator; the clone template's type selects the
 *       handler and its objectId receives the new id.
 * @return Message object id, or 0xFFFF when the template type has no generator handler.
 */
uint16_t __cdecl worldObjects_SpawnGeneratedObject_4C1145(struct objGenerator_spawn *spawnArgs);

/**
 * @brief Decide where a level object is placed: spatial grid, non-grid list, or nowhere.
 * @param objectPtr Level object (or spline-list record with the same leading layout).
 * @return WOPLACE_NONE, WOPLACE_GRID or WOPLACE_NON_GRID.
 */
enum worldObjects_grid_placement __cdecl worldObjects_ClassifyObjectGridPlacement_4C12C3(struct l3d_object *objectPtr);

/**
 * @brief Evaluate the mission flag / counter gate of a placement record.
 * @param objectPtr Level placement record about to be brought in by the cull.
 * @return 1 to spawn now, 0 while the gate is not satisfied.
 */
int __cdecl worldObjects_ShouldSpawnObject_4C1435(struct l3d_object *objectPtr);

/**
 * @brief Set one game flag and add deltas to up to two mission counters.
 * @param flagId Flag slot 1..128, 0 = no flag.
 * @param flagValue New flag value, 0 or 1 (low byte stored).
 * @param counterAId First counter 1..128, 0 = skip.
 * @param counterADelta Signed amount added to counter A.
 * @param counterBId Second counter 1..128, 0 = skip.
 * @param counterBDelta Signed amount added to counter B.
 */
void __cdecl worldObjects_ApplyGameEvent_4C1717(
        int flagId,
        unsigned int flagValue,
        int counterAId,
        int counterADelta,
        int counterBId,
        int counterBDelta);

/**
 * @brief Run the mission-state effect of a trigger / generator spline node when the player enters or
 *        leaves its radius.
 * @param splineNode Spline-list record.
 * @param useFirstBlock 1 selects the enter block, any other value the leave block.
 */
void __cdecl worldObjects_ApplySplineNodeEvent_4C17FD(struct l3d_spline_node *splineNode, uint8_t useFirstBlock);

#ifdef __cplusplus
}
#endif
