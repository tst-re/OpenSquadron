#pragma once

/**
 * @file backend.h
 * @brief HAL backend-dispatch vtable -- the interface between the
 *        backend-agnostic HAL command builder and the concrete
 *        renderer backend (D3D).
 *
 * Replaces the original's run-time
 * @code if (app_RendererState_790830.rendererType == 1) d3d_*(); @endcode
 * dispatch with an indirect call through @ref hal_active_backend. Slots
 * left NULL are treated as "not supported" and the dispatchers fall back
 * to their failure value. @ref hal_test_SetMockBackend can install a
 * replacement backend.
 *
 * The original's Glide branches have no backend here: the Glide source in
 * @c hal/glide is not linked (see docs/DEFERRED.md, D1). A Glide backend
 * would be a peer with its own vtable instance.
 *
 * Slots are only ever appended, never reordered.
 *
 * Capability queries (@c hal_NeedsAlphaBlend_56B460,
 * @c hal_GetAlphaTestSupported_56B490, @c hal_GetRendererQuirkClass_56F040)
 * also live in this header and dispatch through the vtable.
 */

#include <stdint.h>

#include "hal/surface.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct hal_command_block;  /* full layout in hal/command.h */

/* ------------------------------------------------------------------ */
/*  Backend dispatch vtable                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Function-pointer table filled in by a concrete backend.
 */
struct hal_backend_vtable {
    /* --- surface lock -------------------------------------------- */
    char     (*LockSurface)(char useBackBuffer, struct hal_lock_info *out);
    char     (*UnlockSurface)(void);
    char     (*SetGammaRamp)(float gamma);

    /* --- render state -------------------------------------------- */
    char     (*SetFog)(uint8_t r, uint8_t g, uint8_t b,
                       float fogStart, float fogDensity);
    uint16_t (*GetTextureFormat)(uint16_t textureIndex);

    /* --- display mode lifecycle ---------------------------------- */
    /** Original: d3d_InitRenderer_57C1A0 (the rendererType 1 branch of
     *  hal_InitRenderer_56EB10). */
    char     (*InitRenderer)(int16_t width, int16_t height,
                             int bpp,
                             int16_t backHeight, int16_t extraHeight,
                             char flags, int boardIndex);
    /** Original: d3d_SetDisplayMode_57BBF0 (the rendererType 1 branch of
     *  hal_SetDisplayMode_56EDD0). */
    char     (*SetDisplayMode)(int16_t width, int16_t height,
                               int bpp,
                               int16_t backHeight, int16_t extraHeight,
                               char flags);
    /** Alt-Tab teardown / restore of the exclusive display mode. The
     *  backend re-applies its own current mode on restore. Original:
     *  d3d_ReleaseDisplayMode_57C270 / d3d_RestoreDisplayMode_57C2A0
     *  (tail jumps of hal_ReleaseDisplayMode_56EF00 /
     *  hal_RestoreDisplayMode_56EF20). Results are ignored by the
     *  original callers. */
    HRESULT  (*ReleaseDisplayMode)(void);
    HRESULT  (*RestoreDisplayMode)(void);

    /* --- texture catalog ----------------------------------------- */
    void     (*InitTextures)(void);
    void     (*FreeAllTextures)(void);
    void     (*FreeTexture)(uint16_t textureIndex);
    /** Original: d3d_GetTexSize_572E40 (no return value). */
    void     (*GetTexSize)(uint16_t texIndex,
                           uint16_t *outWidth, uint16_t *outHeight);
    char     (*CheckTextureFormat)(uint16_t texIndex, uint16_t format);
    void     (*GetTexturePixelFormat)(uint16_t materialIndex,
                                      struct hal_pixel_format_info *out);
    /** Argument list of hal_CreateTexture_569700 (its register parameters
     *  texInfo / existingIndex / unusedEdi come first). Returns the backend
     *  texture index, 0xFFFF on failure. Original: d3d_CreateTexture_5724B0. */
    int16_t  (*CreateTexture)(struct hal_tex_info *texInfo,
                              uint16_t existingIndex,
                              int unusedEdi,
                              char *paletteData,
                              uint16_t width, uint16_t height,
                              uint16_t format,
                              char mipLevels,
                              int alphaMapScaleExp,
                              unsigned int *colorKeySrc,
                              const char *name);
    char     (*RestoreAllTextures)(void);

    /* --- command-buffer execution -------------------------------- */
    /** Execute a command chain from the first record of its head block
     *  (the value of hal_RenderCmdPtr_73D7C8). Returns the dispatcher's
     *  result: 0 when BeginScene failed, else 1. Original:
     *  d3d_DispatchCommandsThunk_578C50 / glide_DispatchCommands_573D90. */
    char     (*ExecuteCommandList)(struct hal_command_block *head);

    /* --- frame-present ------------------------------------------- */
    /** Flip / swap the backbuffer. Called from hal_PresentFrame_56E7E0
     *  before the dispatch; the result is ignored there. Original:
     *  d3d_FlipSurface_578C10 / glide_SwapBuffers_573D50. */
    char     (*PresentFrame)(void);

    /* --- fog / gamma --------------------------------------------- */
    /** Set the backend fog colour only (no distance params).
     *  Original: d3d_SetFogColor_57B770 / glide_SetFogColor_576630. */
    void     (*SetFogColor)(uint8_t r, uint8_t g, uint8_t b);

    /* --- texture streaming upload -------------------------------- */
    /** Prepare a streaming texture update: fill the update-state
     *  descriptor. Original: d3d_PrepareTextureUpload_572EA0. */
    void     (*PrepareTextureUpload)(uint16_t backendTexIndex,
                                     void *updateState);
    /** Convert one frame of pixels into the staging buffer.
     *  Original: d3d_ConvertPixels_571210. Returns non-zero on success. */
    char     (*ConvertTexturePixels)(void *destBuf, uint16_t backendTexIndex,
                                     char **srcData, char *paletteData,
                                     unsigned int one, void *paletteDesc);
    /** Copy a palette range into the staging trailer.
     *  Original: d3d_CopyPaletteRange_572020. */
    void     (*CopyPaletteRange)(void *dst, char *paletteData,
                                 int startIndex, unsigned int count,
                                 char srcHasAlpha, int zero);
    /** Commit an upload opened by PrepareTextureUpload.
     *  Original: d3d_UploadTextureData_572F10. */
    void     (*UploadTextureData)(void *updateState, char *destBuf);
    /** Cycle / rotate a texture's palette range for animation.
     *  Original: d3d_CyclePaletteRange_5722E0. */
    char     (*CyclePaletteRange)(uint16_t backendTexIndex, uint8_t firstEntry,
                                  uint16_t entryCount, int16_t direction);
    /** Return the backend palette-slot id of a texture, or -1.
     *  Original: reads d3d_Textures_72BCC0[idx]->paletteSlot. */
    int16_t  (*GetTexturePaletteSlot)(uint16_t backendTexIndex);

    /* --- shutdown ------------------------------------------------ */
    /** Backend-specific renderer shutdown (free device + surfaces).
     *  Original: d3d_ShutdownRenderer_57C240 / glide_ShutdownRenderer_577950. */
    void     (*ShutdownRenderer)(void);

    /** GPU quirk-class query for renderer-specific workarounds
     *  (0 = none, 1 = TI Permedia 2, 2 = NVIDIA Riva 128). Original:
     *  d3d_GetRendererQuirkClass_57B880, the D3D branch of
     *  hal_GetRendererQuirkClass_56F040. */
    int      (*GetRendererQuirkClass)(void);

    /** Whether the backend's device supports alpha-test (D3DPCMPCAPS).
     *  Original hal_GetAlphaTestSupported_56B490 tail-calls the D3D
     *  backend query (0x573180 -> d3d_AlphaTestSupported_73A786). A NULL
     *  slot falls back to @c hal_alphaTestSupported_stub. */
    char     (*GetAlphaTestSupported)(void);
};

/**
 * @brief Active backend pointer. NULL until a concrete backend is
 *        installed (D3D, or one set by @ref hal_test_SetMockBackend). Backends own their lifecycle;
 *        production code does not assign it directly.
 */
extern const struct hal_backend_vtable *hal_active_backend;

/**
 * @brief Install @p backend as the active HAL backend. Production
 *        entry point used by @c d3d_Init to publish the D3D vtable before
 *        the app issues its first HAL call. NULL clears the slot.
 *
 * The original has no analogue (its dispatch is a switch on
 * @c rendererType). Idempotent; the caller owns the vtable storage.
 */
void hal_install_backend(const struct hal_backend_vtable *backend);

/* ------------------------------------------------------------------ */
/*  Capability queries (bodies in hal_backend.c)                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Returns 1 if the texture at @c textureIndex needs alpha-blend (bit 14 of the backend's
 *        texture-format word).
 * @details Dispatches through the @c GetTextureFormat slot; 0 when no backend is installed.
 */
char __fastcall hal_NeedsAlphaBlend_56B460(uint16_t textureIndex);

/**
 * @brief Returns 1 if the active backend supports alpha testing.
 * @details Dispatches through the @c GetAlphaTestSupported slot; without the slot it returns the value
 *          set by @ref hal_test_SetAlphaTestSupported.
 */
char hal_GetAlphaTestSupported_56B490(void);

/**
 * @brief Return the GPU quirk-class code (0 = none) via the backend.
 */
int __cdecl hal_GetRendererQuirkClass_56F040(void);

/* ------------------------------------------------------------------ */
/*  Test hooks -- not in the original binary, unused by the game      */
/* ------------------------------------------------------------------ */

/**
 * @brief Test-only: install a backend vtable. NULL clears.
 *
 * The mock-surface path (@ref hal_test_SetMockSurface) wins over the mock
 * backend for @ref hal_LockSurface_56EF80.
 */
void hal_test_SetMockBackend(const struct hal_backend_vtable *backend);

/** @brief Test-only alias for @c hal_test_SetMockBackend(NULL). */
void hal_test_ClearMockBackend(void);

/** @brief Test-only override for the value that
 *         @ref hal_GetAlphaTestSupported_56B490 returns when the backend has
 *         no @c GetAlphaTestSupported slot. */
void hal_test_SetAlphaTestSupported(char supported);

#ifdef __cplusplus
}
#endif
