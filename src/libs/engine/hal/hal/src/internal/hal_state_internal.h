#pragma once

/**
 * @file hal_state_internal.h
 * @brief Layout guards + state-global externs for lifecycle +
 *        render-state + clear + dither + clip + fog.
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/state.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Layout guards ---------------------------------------------------- */

_Static_assert(sizeof(struct hal_display_state) == 0x14,
               "hal_display_state size changed -- binary regression.");
_Static_assert(offsetof(struct hal_display_state, width)        == 0x00, "width");
_Static_assert(offsetof(struct hal_display_state, height)       == 0x02, "height");
_Static_assert(offsetof(struct hal_display_state, backHeight)   == 0x04, "backHeight");
_Static_assert(offsetof(struct hal_display_state, totalHeight)  == 0x06, "totalHeight");
_Static_assert(offsetof(struct hal_display_state, aspectRatio)  == 0x08, "aspectRatio");
_Static_assert(offsetof(struct hal_display_state, bpp)          == 0x0C, "bpp");
_Static_assert(offsetof(struct hal_display_state, ditherMode)   == 0x10, "ditherMode");

_Static_assert(sizeof(struct hal_render_state) == 0x09,
               "hal_render_state size changed -- binary regression.");
_Static_assert(offsetof(struct hal_render_state, bufferIndex)        == 0x00, "bufferIndex");
_Static_assert(offsetof(struct hal_render_state, fogEnabled)         == 0x01, "fogEnabled");
_Static_assert(offsetof(struct hal_render_state, alphaTestSupported) == 0x02, "alphaTestSupported");
_Static_assert(offsetof(struct hal_render_state, clearEnabled)       == 0x03, "clearEnabled");
_Static_assert(offsetof(struct hal_render_state, clearDepthEnabled)        == 0x04, "clearDepthEnabled");
_Static_assert(offsetof(struct hal_render_state, clearColorEnabled)       == 0x05, "clearColorEnabled");
_Static_assert(offsetof(struct hal_render_state, clearColor)         == 0x06, "clearColor");

_Static_assert(sizeof(struct hal_dd_state) == 0x02,
               "hal_dd_state size changed -- binary regression.");

/* -- Storage externs ------------------------------------------------- */

/** @brief 6D0220 -- flag consumed by @c hal_EmitBorderClearCommands
 *  to request a letterbox fill on next frame. */
extern uint8_t hal_NeedsBorderClear_6D0220;

/** @brief 79082E -- master border-clear enable. Latched into
 *  @c hal_NeedsBorderClear at @c BeginFrame. */
extern uint8_t hal_BorderClearFlag_79082E;

/** @brief 7907E0 -- primary display configuration (defined in
 *  hal_lifecycle.c but consumed by the dither/clear setters here). */
extern struct hal_display_state hal_DisplayState_7907E0;

/** @brief 790818 -- render flag block (defined in hal_lifecycle.c). */
extern struct hal_render_state hal_RenderState_790818;

/** @brief 6D01D8 -- active clip-region list pointer. */
extern struct hal_clip_region_list *hal_ClipRegionList_6D01D8;

/** @brief 63AFF4 -- dither lookup table. hal_SetDitherMode_56E9C0 indexes it
 *  with mode + 1; the object emitter with a 3-bit field (entries 5..7 are
 *  -1, 0, 0x3F800000). */
extern const int hal_DitherModeTable_63AFF4[8];

#ifdef __cplusplus
}
#endif
