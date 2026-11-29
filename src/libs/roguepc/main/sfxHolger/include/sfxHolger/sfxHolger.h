#pragma once

/**
 * @file sfxHolger.h
 * @brief Public API for sfxHolger.lib -- the FX-trail spawner family and the
 *        craft glow-anchor animation system.
 *
 * sfxHolger provides two related effect subsystems:
 *   - Trail streaks: SpawnTrail / DestroyTrail create a message-object driven
 *     tail FX (HandleTrailMsg) that follows a HOB anchor on a parent craft /
 *     weapon and emits a quad-strip render packet each visible frame.
 *   - Craft glows: Bind / Free / Tick / Render glow-anim entries that animate
 *     emissive sprites at hard-coded glow anchors on craft models.
 *
 * It uses math.lib (matrix build / transform / vector helpers) via math's
 * public headers + a ProjectReference. Every other callee -- message, object,
 * particle, view, viewport, gsys, hal -- is declared @c extern and resolves at
 * the final EXE link; sfxHolger carries no ProjectReference toward those
 * (avoids graph cycles).
 *
 * Original source file: sfx_holger.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include <stdint.h>

#include "math/types.h"
#include "message/message.h"   /* struct message_object, enum message_event_type */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module structs consumers pass by pointer. */
struct object_simple_instance;
struct object_instance_hdr;
struct game_mission_render_payload;
struct sfxHolger_glow_anim;
struct trails_rgba;

/* ================================================================== */
/*  Public types                                                      */
/* ================================================================== */

/* struct trails_rgba is owned by trails/trails.h; this header only passes it
 * by pointer (forward declaration above). */

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Message handler of one trail streak: a ribbon of up to 7 textured quads that follows a parent
 *        object's anchor (sfx_holger.c).
 * @param obj trail message object (obj->vars = sfxHolger_trail_vars *).
 * @param eventType message event.
 * @param data per-event payload, see above.
 * @return 1 for every event.
 *
 * Original: sfx_holger.c
 */
int __cdecl sfxHolger_HandleTrailMsg_48003F(struct message_object *obj, enum message_event_type eventType, void *data);
/**
 * @brief Spawn a trail streak on a named anchor of a parent object (sfx_holger.c).
 * @param parentMsgId message id of the object carrying the anchor.
 * @param halfWidth ribbon half-width in world units (vars->halfWidth).
 * @param segmentPeriod ring slots are emitted at 210 / segmentPeriod per second; clamped to >= 1.
 * @param anchorName anchor name on the parent model.
 * @param anchorItemIdx item index inside the anchor entry.
 * @param color uniform rgba colour (dword copied at INIT); NULL = white with alpha 0x80.
 * @param orphan non-zero: do not watch the parent (caller ends the trail with
 *       sfxHolger_DestroyTrail_481352).
 * @return trail message id, or 0xFFFF when the parent, its instance or the anchor is missing.
 * @details Resolves the anchor once by name (object_GetAnchorTransformEx_47213F writes the anchor index
 *          straight into the payload's anchorIdx slot), then creates a sfxHolger_HandleTrailMsg_48003F
 *          object with a 28-byte sfxHolger_init_args payload: trackColor = 0 (single colour),
 *          anchorOffset = NULL, segmentPeriod clamped to >= 1 (signed), priority = parent priority + 1,
 *          flag word MSG_OMEM_SKIP.
 */
uint16_t __cdecl sfxHolger_SpawnTrail_481277(uint16_t parentMsgId, float halfWidth, int16_t segmentPeriod,
                                             const char *anchorName, uint8_t anchorItemIdx,
                                             struct trails_rgba *color, uint8_t orphan);
/**
 * @brief Ask a trail streak to fade out (sfx_holger.c).
 * @param trailMsgId id from sfxHolger_SpawnTrail_481277 or sfxImpact_SpawnImpactTrail_47FFA3; 0xFFFF is
 *       ignored.
 * @details Pings the trail with event 0xC (MSG_EVENT_RESPAWN slot, data NULL); the handler sets
 *          pendingFadeOut = 0x80 and TICK fades the alpha and destroys the object.
 */
void __cdecl sfxHolger_DestroyTrail_481352(uint16_t trailMsgId);
/**
 * @brief Bind one glow-anchor entry (a HAL billboard sprite) to a named anchor of a model instance, or
 *        expand into a multi-head sub-array.
 * @param animSub Entry to fill (root of a craft's glows).
 * @param inst Model instance that owns the anchor table.
 * @param anchorName Anchor name ("glwa", "glwb", "glwc").
 * @param glowType Bits 0..4 index the glow tables, 0x40 = bright facing bias, 0x80 = one sub-entry per
 *       anchor item.
 * @param itemIdx Item index inside the anchor, or -1.
 * @param randomPhase Phase seed (0..0x7FF), stored in phaseFrac.
 * @return 1 when the multi-head path was taken, else 0.
 * @details Leaf path (one item and bit 0x80 clear, or itemIdx >= 0): fills the entry (sprite flags 0x301, angle 45,
 *          size and colour from sfxHolger_GlowTypeSize_5FA900 / sfxHolger_GlowTypeColor_5FA8B0, particle material 18).
 *          If animSub is already a multi-head root the leaf is appended to its sub-array (returns 0 when 12 are used).
 *
 * Original: sfx_holger.c
 */
uint8_t __cdecl sfxHolger_BindGlowAnchor_481377(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst, const char *anchorName,
                                                int glowType, int itemIdx, int randomPhase);
/**
 * @brief Bind every glow a model declares: one random phase seed, then one BindGlowAnchor call per set
 *        bit of the model's glow mask.
 * @param animSub Root glow entry of the object.
 * @param inst Model instance to bind.
 * @return 1 when any bind took the multi-head path, else 0 (callers ignore it).
 * @details The mask is the scene root's word at +0x18 (bits 0..19), filled by sfxHolger_Init_482082
 *          from sfxHolger_ModelGlowBindings_5FA9A0. The root entry is reset to 0xFF first.
 *
 * Original: sfx_holger.c
 */
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst);
/**
 * @brief Release a glow entry: return its anchor-frame cache slot(s) to the free list; a multi-head
 *        root also frees its sub-array and becomes unbound (0xFF).
 * @param animSub Glow entry to release.
 * @details A leaf keeps typeAndFlags and glowCacheIdx (only the slot is pushed back). No-op for an
 *          unbound entry.
 */
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub);
/**
 * @brief Advance the blink cycle of a glow entry (recursing into the sub-array of a multi-head root).
 * @param animSub Glow entry to tick.
 * @param inst Model instance (only passed on to the recursion).
 * @param dt Frame time in seconds.
 * @details phaseFrac += PhaseStep[type][phase] * dt (ftol truncation, signed 16-bit); above 256 it
 *          resets to 0 and phase advances (0 full, 1 fade out, 2 off, 3 fade in, wrapping). A zero step
 *          holds the phase forever.
 *
 * Original: sfx_holger.c
 */
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt);
/**
 * @brief Queue a glow entry as a camera-facing sprite in the render bucket of the current render pass
 *        (recursing into a multi-head sub-array).
 * @param animSub Glow entry to render.
 * @param inst Model instance that owns the anchors.
 * @param renderCtx MSG_EVENT_RENDER payload (camera pose at +0x18, render bucket at +0x48); the
 *       cutscene and title callers pass structures with the same layout.
 *
 * Original: sfx_holger.c
 */
void __cdecl sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                               struct object_instance_hdr *inst,
                                               struct game_mission_render_payload *renderCtx);
/**
 * @brief sfx_holger.c init: load gnrc_stuff/sfx, build the trail prototype
 *        sfxHolger_TrailPrototype_64BA68, mark the glow bits of every loaded model listed in
 *        sfxHolger_ModelGlowBindings_5FA9A0 and allocate the glow anchor-frame cache.
 */
void sfxHolger_Init_482082(void);

#ifdef __cplusplus
}
#endif
