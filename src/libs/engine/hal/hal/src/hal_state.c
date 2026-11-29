/**
 * @file hal_state.c
 * @brief HAL render-state setters -- clear colour, dither, fog, clip
 *        region (hal.c @ 0x56DF70, 0x56E320, 0x56E9C0..0x56EAD0, 0x56EDB0).
 *
 * Every setter returns 1. Fog and gamma go through the backend vtable.
 */

#include "hal/backend.h"
#include "hal/state.h"
#include "hal/types.h"
#include "internal/hal_state_internal.h"

/* ------------------------------------------------------------------ */
/*  Static data + shared globals                                       */
/* ------------------------------------------------------------------ */

/** Original: hal_DitherModeTable (hal.c rodata @ 0x63AFF4).
 *
 *  hal_SetDitherMode_56E9C0 reads entries 1..4. The object emitter indexes it
 *  with a 3-bit field (0..7); entries 5..7 are the dwords at 0x63B008
 *  (hal_DefaultSpriteColor, -1), 0x63B00C (0) and 0x63B010 (first dword of
 *  hal_IdentityMatrix, 0x3F800000). */
const int hal_DitherModeTable_63AFF4[8] = { 0, 0, 1, 2, 3, -1, 0, 0x3F800000 };

/* hal_NeedsBorderClear_6D0220 / hal_BorderClearFlag_79082E live in
 * hal_command_buckets.c. */

struct hal_clip_region_list *hal_ClipRegionList_6D01D8;

/* ------------------------------------------------------------------ */
/*  Clear setters                                                      */
/* ------------------------------------------------------------------ */

char __fastcall hal_SetClearColor_56EA70(char r, char g, char b) {
    hal_RenderState_790818.clearColor.r = (uint8_t)r;
    hal_RenderState_790818.clearColor.b = (uint8_t)b;
    hal_RenderState_790818.clearColor.g = (uint8_t)g;
    return 1;
}

char __fastcall hal_SetClearEnabled_56EA90(uint8_t enabled) {
    hal_RenderState_790818.clearEnabled = enabled;
    return 1;
}

char __fastcall hal_SetClearDepthEnabled_56EAA0(char enable) {
    hal_RenderState_790818.clearDepthEnabled = (uint8_t)enable;
    return 1;
}

char __fastcall hal_SetClearColorEnabled_56EAB0(char enable) {
    hal_RenderState_790818.clearColorEnabled = (uint8_t)enable;
    return 1;
}

char hal_ResetBorderClear_56E320(void) {
    hal_BorderClearFlag_79082E = 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Dither                                                             */
/* ------------------------------------------------------------------ */

char __fastcall hal_SetDitherMode_56E9C0(uint8_t mode) {
    hal_DisplayState_7907E0.ditherMode = hal_DitherModeTable_63AFF4[mode + 1];
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Fog                                                                */
/* ------------------------------------------------------------------ */

char hal_SetDefaultFog_56EDB0(void) {
    return hal_SetFog_56E9E0((char)-1, (char)-1, 255, 400.0f, 0.1f);
}

char __fastcall hal_SetFog_56E9E0(char r, char g, int b, float fogStart, float fogDensity) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->SetFog) {
        (void)backend->SetFog((uint8_t)r, (uint8_t)g, (uint8_t)b, fogStart, fogDensity);
    }
    return 1;
}

char __fastcall hal_SetFogColor_56EA30(char r, char g, uint8_t b) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->SetFogColor) {
        backend->SetFogColor((uint8_t)r, (uint8_t)g, b);
    }
    return 1;
}

char __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled) {
    hal_RenderState_790818.fogEnabled = enabled;
    return 1;
}

char __stdcall hal_SetGammaCorrection_56EAD0(float gamma) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->SetGammaRamp) {
        return backend->SetGammaRamp(gamma);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Clip-region list                                                   */
/* ------------------------------------------------------------------ */

char __fastcall hal_SetClipRegionList_56DF70(struct hal_clip_region_list *clipList) {
    hal_ClipRegionList_6D01D8 = clipList;
    return 1;
}
