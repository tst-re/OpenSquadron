#pragma once

/**
 * @file d3d_state_internal.h
 * @brief Private externs + prototypes of the D3D render-state setters
 *        (Z-buffer, alpha blend, fog) of the render object file
 *        (@c d3d_render.c).
 *
 * They are called by @c d3d_DispatchCommands_578C60 and by the HAL
 * @c SetFog / @c SetFogColor vtable adapters in @c d3d_backend.c.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  State globals                                                      */
/* ------------------------------------------------------------------ */

/** @brief Far clip distance of the last opcode 0x04 (clip rect). */
extern float d3d_FarClip_73A730;

/** @brief Near clip distance of the last opcode 0x04 (clip rect). */
extern float d3d_NearClip_73A734;

/** @brief Fog distances: start / end as set, and both normalised to
 *  the near..far range for the vertex-fog path; density scale
 *  255 / (end - start) in normalised units. */
extern float d3d_FogStart_73A740;
extern float d3d_FogEnd_73A744;
extern float d3d_FogStartConverted_73A748;
extern float d3d_FogEndConverted_73A74C;
extern float d3d_FogDensityScale_73A750;

/** @brief 1 = the device lacks SRCALPHA / INVSRCALPHA blending:
 *  @c d3d_EnableAlphaBlend / @c d3d_DisableAlphaBlend are skipped. */
extern uint8_t d3d_UseFakeBlend_73A785;

/** @brief 1 = fog is computed per vertex (specular alpha) instead of
 *  the device table fog. */
extern uint8_t d3d_UseVertexFog_73A787;

/* ------------------------------------------------------------------ */
/*  State prototypes (address order)                                   */
/* ------------------------------------------------------------------ */

void __fastcall d3d_SetZBufferState_57B6D0(char enableZTest,
                                           char enableZWrite);

void __cdecl d3d_DisableAlphaBlend_57B720(void);

void __cdecl d3d_EnableAlphaBlend_57B730(void);

void __fastcall d3d_SetFogColor_57B770(uint8_t r, uint8_t g, uint8_t b);

void __stdcall d3d_SetFogDistance_57B7B0(float fogStart, float fogDensity);

void __cdecl d3d_SetFogState_57B7D0(void);

float __stdcall d3d_NormalizeFogDistance_57B860(float distance);

int __cdecl d3d_GetRendererQuirkClass_57B880(void);

#ifdef __cplusplus
}
#endif
