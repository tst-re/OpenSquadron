#pragma once

/**
 * @file towCable.h
 * @brief Public API for towCable.lib -- the Snowspeeder (T-47 airspeeder)
 *        tow-cable mechanic: fire / pay out / wrap / release against AT-AT legs.
 *
 * towCable is MUTUALLY coupled with speeder.lib and craft.lib -- speeder calls
 * the towCable_* lifecycle entry points every tick, craft / weapons2 / world
 * query the idle-or-released state, and towCable calls back into camera /
 * object / world / viewport (link-resolved). To avoid a dependency cycle
 * towCable carries a ProjectReference ONLY toward math.lib.
 *
 * Original source file: towcable.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module structs consumers pass by pointer. */
struct atat_leg_anchor_set;
struct view_render_context;
struct tow_cable_state_record;
struct tow_cable_instance;

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Allocate the 60-slot cable segment pool and bind every slot to an instance of the "cable"
 *        mesh.
 *
 * Original: towcable.c
 */
void towCable_InitFleet_41D560(void);
/**
 * @brief Put the cable state machine into the idle state (state = 0).
 * @details Nothing else is cleared.
 */
void towCable_ResetState_41D61F(void);
/**
 * @brief Fire the tow cable: record the launch pose, set state 1 (fired), reset the segment ring and
 *        the caller's wrap tracker, and bump the fire serial.
 * @param xform launch pose: the speeder's "scnd" anchor transform.
 * @param targetPos optional target position (may be NULL).
 * @param wrapState caller-owned 2-byte wrap tracker of towCable_TrackLegWrap_41E377; zeroed here.
 * @details targetPos != NULL -> copied into state.targetPos and hasTargetPos = 1; otherwise
 *          hasTargetPos = 0. xform (48 B) is copied into state.xform;
 *          activeSlot, segmentCount, wrapState[0] (direction) and wrapState[1] (last leg index) are
 *          zeroed and the dword fire serial at state + 0x50 is incremented.
 */
void __cdecl towCable_FireCable_41D634(const math_pose *xform, math_vec3 *targetPos,
                                       uint8_t *wrapState);
/**
 * @brief Return the fire serial, incremented by every towCable_FireCable_41D634.
 * @return current fire serial.
 * @details speeder_TickSecondary_41BA07 sends it to the AT-AT in the tag-14 MSG_EVENT_ALLEGIANCE_CHANGE
 *          ping (slots[1]); the AT-AT stores it and echoes it back when it starts to topple, and
 *          towCable_OnTargetToppled_41E319 compares the echo with the current serial so that a stale
 *          echo from an earlier shot is ignored.
 */
unsigned int towCable_GetFireSerial_41D6B6(void);
/**
 * @brief Per-tick tow-cable driver: advances the cable state machine and rebuilds the segment matrices
 *        of the 60-slot link ring.
 * @param cableHead speeder end of the cable: position of the speeder's "scnd" hardpoint anchor
 *       transform.
 * @param anchors 4 AT-AT leg anchor transforms of 48 B each; only anchors[j].anchors[0] (the position)
 *       is read. May be NULL.
 * @param dt frame time step.
 */
void __cdecl towCable_TickFrame_41D6C0(math_vec3 *cableHead, struct atat_leg_anchor_set *anchors, float dt);
/**
 * @brief Build the world matrix of one cable link: origin + orthonormal basis whose Z axis is
 *        forwardDir, scaled to the link size.
 * @param st cable state record; not read.
 * @param segment fleet slot whose segment matrix is written.
 * @param forwardDir link direction (normalized by the caller, or the zero vector when an active link
 *       has zero length).
 * @param segLength link length (Z scale).
 * @param origin link start point (matrix translation).
 *
 * Original: towcable.c
 */
void __cdecl towCable_BuildSegmentBasis_41DF87(struct tow_cable_state_record *st,
                                               struct tow_cable_instance *segment,
                                               math_vec3 *forwardDir, float segLength,
                                               math_vec3 *origin);
/**
 * @brief Recompute st->leadAnchor from the head segment (instances[st->activeSlot]).
 * @param st cable state record (always &towCable_State_708100).
 * @details Active head segment: leadAnchor = position + (basis m[2], m[5], m[8]) -- the third column of
 *          the segment matrix, i.e. the segment's direction scaled by its length. Inactive head:
 *          leadAnchor = (0, 0, 0).
 *
 * Original: towcable.c
 */
void __cdecl towCable_SyncLeadAnchor_41E03B(struct tow_cable_state_record *st);
/**
 * @brief Empty target-tracking hook: returns 0.
 * @param fromPos ignored.
 * @param targetPos ignored (towCable_State_708100.targetPos).
 * @param dt ignored.
 * @return always 0.
 * @details The three arguments are ignored. towCable_TickFrame_41D6C0 calls it in states 1 and 2 while
 *          hasTargetPos is set and stores the result, so hasTargetPos is cleared on the first tick.
 *          State 1 passes (&st.xform.position, &st.targetPos, dt); state 2 passes
 *          (&instances[0].position -- the fleet base, not the active slot --, &st.targetPos, dt).
 *
 * Original: towcable.c
 */
uint8_t __cdecl towCable_AlwaysReturnZero_41E127(math_vec3 *fromPos, math_vec3 *targetPos, float dt);
/**
 * @brief Queue every active cable segment for rendering, thickening segments with their distance from
 *        the active camera.
 * @param renderCtx MSG_EVENT_RENDER payload; only ->camera is used.
 */
void __cdecl towCable_RenderSegments_41E12E(struct view_render_context *renderCtx);
/**
 * @brief Release the cable: state 4, refresh the lead anchor and zero its fall speed.
 * @details In state 4 towCable_TickFrame_41D6C0 drops every segment and the lead anchor under gravity
 *          onto the terrain and returns to state 0 once all segments are grounded.
 */
void towCable_ReleaseCable_41E2C3(void);
/**
 * @brief Mark the cable as caught (state 3: wrapped around the AT-AT legs), refresh the lead anchor and
 *        zero its fall speed.
 * @details In state 3 towCable_TickFrame_41D6C0 pulls the segments toward the nearest leg anchor; the
 *          state ends when the AT-AT echoes the fire serial (towCable_OnTargetToppled_41E319 -> state
 *          4).
 */
void towCable_MarkCaught_41E2EE(void);
/**
 * @brief Release a caught cable when its AT-AT starts to topple: state 3 -> 4 if fireSerial equals the
 *        current fire serial.
 * @param fireSerial serial echoed by the AT-AT (payload slots[1]).
 * @details No lead-anchor refresh, no fall-speed reset (unlike towCable_ReleaseCable_41E2C3).
 */
void __cdecl towCable_OnTargetToppled_41E319(unsigned int fireSerial);
/* Boolean result (the original returns it in al only); declared int to match
 * the declarations in craft / speeder / weapons2 / world. */
/**
 * @brief True when the cable is idle (state 0) or released (state 4), i.e. not fired, paying out or
 *        caught.
 * @return 1 for state 0 or 4, else 0 (a bool; the original returns it in al only, int is kept to match
 *         the callers' declarations).
 */
int  towCable_IsIdleOrReleased_41E33C(void);
/* Boolean result in al; declared int to match speeder's declaration. */
/**
 * @brief Track the speeder circling the AT-AT legs: find the nearest of the 4 leg anchors and advance
 *        the wrap direction and lap counter.
 * @param position speeder craft position.
 * @param wrapState 2-byte tracker {direction, current leg}, zeroed by towCable_FireCable_41D634.
 * @param legAnchors 4 consecutive 48-byte leg anchor transforms (position first).
 * @param maxRange max distance to the nearest leg.
 * @param lapCount lap counter, incremented on every full lap.
 * @return 1 while the wrap is intact, else 0 (a bool; the original returns it in al only, int is kept
 *         to match the caller's declaration).
 */
int  __cdecl towCable_TrackLegWrap_41E377(math_vec3 *position, uint8_t *wrapState,
                                          struct atat_leg_anchor_set *legAnchors, float maxRange,
                                          uint8_t *lapCount);
/**
 * @brief Dispose the 60 segment instances (object_DisposeInstance on &instances[slot].inst.header, slot
 *        + 0x40) and free the pool with gsys_free.
 * @details The pool pointer is not cleared.
 */
void towCable_Shutdown_41E5F0(void);

#ifdef __cplusplus
}
#endif
