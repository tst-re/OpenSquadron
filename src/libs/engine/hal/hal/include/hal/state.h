#pragma once

/**
 * @file state.h
 * @brief HAL render-state setters -- clear colour, dither, fog, clip
 *        region. All write to HAL-owned globals
 *        (@c hal_DisplayState_7907E0, @c hal_RenderState_790818,
 *        @c hal_BorderClearFlag_79082E, ...).
 *
 * Fog uses backend dispatch via @ref hal_backend_vtable ::SetFog.
 * The other setters touch only HAL-local globals.
 *
 * Original source file: hal.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decl (defined in hal/types.h). */
struct hal_clip_region_list;

/* ------------------------------------------------------------------ */
/*  Clear-state setters                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Write @c hal_RenderState_790818.clearColor.
 */
char __fastcall hal_SetClearColor_56EA70(char r, char g, char b);

/**
 * @brief Master enable for the frame-clear pass.
 */
char __fastcall hal_SetClearEnabled_56EA90(uint8_t enabled);

/**
 * @brief Enable the DEPTH (Z-buffer) clear.
 */
char __fastcall hal_SetClearDepthEnabled_56EAA0(char enable);

/**
 * @brief Enable the COLOUR-buffer clear.
 */
char __fastcall hal_SetClearColorEnabled_56EAB0(char enable);

/**
 * @brief Reset the border-clear letterbox flag to 0.
 */
char hal_ResetBorderClear_56E320(void);

/**
 * @brief Store the border-clear rectangle and colour, raise hal_BorderClearFlag_79082E.
 * @param unused ECX, not read.
 * @param left Inclusive right edge of the left bar.
 * @param top Inclusive bottom row of the top bar.
 * @param right First column of the right bar.
 * @param bottom First row of the bottom bar.
 * @param r Clear colour.
 * @param g Clear colour.
 * @param b Clear colour.
 * @return Always 1.
 *
 * Original: hal.c
 */
char __fastcall hal_SetBorderClearGeometry_56E2C0(int unused,
                                                  uint16_t left,
                                                  uint16_t top,
                                                  uint16_t right,
                                                  uint16_t bottom,
                                                  uint8_t r, uint8_t g, uint8_t b);

/* ------------------------------------------------------------------ */
/*  Dither                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Select the dither mode from the static LUT.
 * @details Table: { 0, 0, 1, 2, 3 } indexed by @c mode + 1 (no range check).
 */
char __fastcall hal_SetDitherMode_56E9C0(uint8_t mode);

/* ------------------------------------------------------------------ */
/*  Fog                                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Set default fog: white (255,255,255), start 400.0, density 0.1.
 */
char hal_SetDefaultFog_56EDB0(void);

/**
 * @brief Dispatch fog colour + distance through the active backend.
 *
 * Original: hal.c
 */
char __fastcall hal_SetFog_56E9E0(char r, char g, int b, float fogStart, float fogDensity);

/**
 * @brief Dispatch fog colour (only) through the active backend.
 */
char __fastcall hal_SetFogColor_56EA30(char r, char g, uint8_t b);

/**
 * @brief Master enable for fog in @c hal_RenderState.
 */
char __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled);

/**
 * @brief Set display gamma correction via the active backend.
 */
char __stdcall hal_SetGammaCorrection_56EAD0(float gamma);

/* ------------------------------------------------------------------ */
/*  Clip region list                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Install the active clip-region list pointer (@c hal_ClipRegionList_6D01D8).
 * @details NULL disables clipping.
 */
char __fastcall hal_SetClipRegionList_56DF70(struct hal_clip_region_list *clipList);

#ifdef __cplusplus
}
#endif
