#pragma once

/**
 * @file shield.h
 * @brief Public API for shield.lib -- the deflector-shield FX entity
 *        (level-spawned and parent-attached variants) with a 4-slot animator
 *        that rasterizes color envelopes into the shield mesh.
 *
 * Original module: Shield.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct message_object;        /* message/message.h */
struct object_simple_instance;/* object/object_types.h */
struct shield_state;          /* defined in shield_internal.h */
struct shield_animator;       /* defined in shield_internal.h */
struct shield_anim_slot;      /* defined in shield_internal.h */
struct shield_palette_entry;  /* defined in shield_internal.h */

/**
 * @brief Message handler for level-placed shields (l3d_object type OBJTYPE_SHIELD).
 * @param self Owning message object; self->vars is the shield_state.
 * @param eventType Message event.
 * @param data Per-event payload.
 * @return Always 1.
 *
 * Original: Shield.c
 */
int __cdecl shield_HandleLevelMessage_4A6020(struct message_object *self, uint16_t eventType, void *data);

/**
 * @brief Build the per-vertex colour-slot list (ilist) of the shield mesh and clear the 4 anim slots.
 * @param animator Animator receiving items (the ilist) and cmesh.
 * @param inst Shield model instance.
 *
 * Original: Shield.c
 */
void __cdecl shield_AllocAndPopulateIlist_4A69E5(struct shield_animator *animator, struct object_simple_instance *inst);

/**
 * @brief Evaluate the 4 anim slots at every mesh vertex and write the packed colour into the vertex
 *        colour slots.
 * @param animator Animator with the ilist (items) and the compiled mesh (cmesh).
 *
 * Original: Shield.c
 */
void __cdecl shield_RasterizeColorsToMesh_4A6B8A(struct shield_animator *animator);

/**
 * @brief Advance the 4 anim slots by dt: phase, expiry, axis rotation, alpha pulse.
 * @param animator Animator owning the slot array.
 * @param dt Tick delta (TICK payload value).
 *
 * Original: Shield.c
 */
void __cdecl shield_AdvanceAnimSlots_4A6FBE(struct shield_animator *animator, float dt);

/**
 * @brief Free the ilist buffer built by shield_AllocAndPopulateIlist_4A69E5.
 * @param animator Animator whose items buffer is released.
 *
 * Original: Shield.c
 */
void __cdecl shield_FreeIlist_4A7181(struct shield_animator *animator);

/**
 * @brief Return the first of the four anim slots whose stateMask is 0.
 * @param animator Animator to scan.
 * @return First free slot, or NULL when all four are active.
 *
 * Original: Shield.c
 */
struct shield_anim_slot *__cdecl shield_FindFreeSlot_4A7191(struct shield_animator *animator);

/**
 * @brief Seed an anim slot from a random entry of a palette sub-table.
 * @param slot Slot to seed.
 * @param paletteBase First entry of the sub-table.
 * @param paletteCount Number of entries to choose from.
 *
 * Original: Shield.c
 */
void __cdecl shield_InitSlotFromPalette_4A71D8(struct shield_anim_slot *slot,
                                               struct shield_palette_entry *paletteBase,
                                               int paletteCount);

/**
 * @brief Message handler of a shield panel attached to a parent object (World Devastator WSHLD panels).
 * @param self Owning message object; self->vars is the shield_state.
 * @param eventType Message event.
 * @param data Per-event payload.
 * @return 1.
 *
 * Original: Shield.c
 */
int __cdecl shield_HandleAttachedMessage_4A7327(struct message_object *self, uint16_t eventType, void *data);

#ifdef __cplusplus
}
#endif
