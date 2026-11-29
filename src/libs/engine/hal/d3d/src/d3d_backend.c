/**
 * @file d3d_backend.c
 * @brief HAL backend-vtable definition for the D3D backend + the
 *        top-level @ref d3d_Init entry point.
 *
 * Port-only: the original selects the renderer with a run-time switch on
 * @c rendererType inside each hal_* function; the port dispatches through
 * @c hal_backend_vtable. Slots point at the D3D functions directly where
 * the signature matches; the remaining static functions here are pure
 * signature adapters (parameter / return types, calling convention) or
 * compose several D3D calls into one HAL slot (@c SetFog).
 *
 * @ref d3d_Init installs the vtable (called once from WinMain before any
 * HAL call). The device + surface + viewport bring-up lives in
 * @c d3d_InitRenderer_57C1A0 / @c d3d_SetDisplayMode_57BBF0 and is
 * reached through the vtable from @c hal_InitRenderer_56EB10.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <windows.h>
#include <ddraw.h>

#include "d3d/backend.h"

#include "hal/backend.h"
#include "hal/surface.h"
#include "hal/texture.h"

#include "boot/app_state.h"
#include "d3d/init.h"
#include "internal/d3d_internal.h"
#include "internal/d3d_geometry_internal.h"
#include "internal/d3d_state_internal.h"

/* ------------------------------------------------------------------ */
/*  ABI-bridging thunks                                                */
/* ------------------------------------------------------------------ */

/*
 * Each thunk is a plain C (cdecl) function whose signature matches
 * the HAL vtable slot exactly. The thunk forwards into the binary's
 * __fastcall / __stdcall / int-returning native fn.
 */

static char d3d_LockSurface_thunk(char useBackBuffer, struct hal_lock_info *out)
{
    return d3d_LockSurface_57C3B0((uint8_t)useBackBuffer, out);
}

static char d3d_UnlockSurface_thunk(void)
{
    return (char)d3d_UnlockSurface_57C4B0();
}

static char d3d_SetGammaRamp_thunk(float gamma)
{
    return d3d_SetGamma_57C2E0(gamma);
}

static char d3d_InitRenderer_thunk(int16_t width, int16_t height,
                                   int bpp,
                                   int16_t backHeight, int16_t extraHeight,
                                   char flags, int boardIndex)
{
    return (char)d3d_InitRenderer_57C1A0(width, height,
                                         (int16_t)bpp,
                                         backHeight, extraHeight,
                                         flags, boardIndex);
}

static char d3d_SetDisplayMode_thunk(int16_t width, int16_t height,
                                     int bpp,
                                     int16_t backHeight, int16_t extraHeight,
                                     char flags)
{
    return d3d_SetDisplayMode_57BBF0(width, height, (int16_t)bpp,
                                     backHeight, extraHeight, flags);
}

/* ------------------------------------------------------------------ */
/*  Fog                                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Adapt the HAL @c SetFog vtable slot (r, g, b, start, density)
 *        to the two D3D setters that hal_SetFog_56E9E0 calls.
 *
 * hal_SetFog_56E9E0 calls d3d_SetFogColor_57B770 and then
 * d3d_SetFogDistance_57B7B0. The render states are applied later by
 * d3d_SetFogState_57B7D0 from command opcode 0x04 on the render thread.
 */
static char d3d_SetFog_thunk(uint8_t r, uint8_t g, uint8_t b,
                             float fogStart, float fogDensity)
{
    d3d_SetFogColor_57B770(r, g, b);
    d3d_SetFogDistance_57B7B0(fogStart, fogDensity);
    return 1;
}

/**
 * @brief Adapt the HAL @c SetFogColor vtable slot (cdecl) to
 *        d3d_SetFogColor_57B770 (__fastcall), the target of the
 *        tail jump in hal_SetFogColor_56EA30.
 */
static void d3d_SetFogColor_thunk(uint8_t r, uint8_t g, uint8_t b)
{
    d3d_SetFogColor_57B770(r, g, b);
}

/* Cdecl thunks for the __fastcall texture-catalog fns. The HAL vtable
 * slot types are cdecl (MSVC default); the binary fns are __fastcall.
 * MSVC treats the two as distinct pointer types even when the ABI is
 * equivalent for small arg counts -- wrap to satisfy type-checking.
 * The cdecl void(void) / char(void) functions are installed directly. */

static uint16_t d3d_GetTextureFormat_thunk(uint16_t textureIndex)
{
    return d3d_GetTextureFormat_573160(textureIndex);
}

static void d3d_FreeTexture_thunk(uint16_t textureIndex)
{
    d3d_FreeTexture_572460(textureIndex);
}

static void d3d_GetTexSize_thunk(uint16_t texIndex,
                                 uint16_t *outWidth,
                                 uint16_t *outHeight)
{
    d3d_GetTexSize_572E40(texIndex, outWidth, outHeight);
}

static char d3d_CheckTextureFormat_thunk(uint16_t texIndex, uint16_t format)
{
    return (char)d3d_CheckTexFormat_572E80(texIndex, format);
}

/* The HAL slot parameter is the backend texture index:
 * hal_GetTexturePixelFormat_569E30 passes hal_Materials_79AE80[mat].index. */
static void d3d_GetTexturePixelFormat_thunk(uint16_t textureIndex,
                                            struct hal_pixel_format_info *out)
{
    d3d_GetTexturePixelFormat_573070(textureIndex, out);
}

/**
 * @brief Adapt the HAL @c CreateTexture slot (the argument list of
 *        hal_CreateTexture_569700) to @c d3d_create_texture_args, the
 *        argument block of d3d_CreateTexture_5724B0.
 *
 * The colour key is the pointer hal_InitMaterial_569900 passes
 * (&texInfo->transparentColorR) and is handed on unchanged.
 */
static int16_t d3d_CreateTexture_hal_thunk(struct hal_tex_info *texInfo,
                                           uint16_t existingIndex,
                                           int unusedEdi,
                                           char *paletteData,
                                           uint16_t width, uint16_t height,
                                           uint16_t format,
                                           char mipLevels,
                                           int alphaMapScaleExp,
                                           unsigned int *colorKeySrc,
                                           const char *name)
{
    struct d3d_create_texture_args d3dArgs;

    (void)unusedEdi;
    d3dArgs.existingIndex    = existingIndex;
    d3dArgs.texInfo          = texInfo;
    d3dArgs.srcPalette       = paletteData;
    d3dArgs.srcWidth         = width;
    d3dArgs.srcHeight        = height;
    d3dArgs.format           = format;
    d3dArgs.mipLevels        = mipLevels;
    d3dArgs.alphaMapScaleExp = alphaMapScaleExp;
    d3dArgs.colorKeySrc      = (uint32_t *)colorKeySrc;
    d3dArgs.name             = name;

    return (int16_t)d3d_CreateTexture_5724B0(&d3dArgs);
}

/* --- texture streaming upload (texAnim / hal-pass) ------------------ */

static void d3d_PrepareTextureUpload_thunk(uint16_t backendTexIndex,
                                           void *updateState)
{
    d3d_PrepareTextureUpload_572EA0(backendTexIndex,
                                    (struct hal_texture_update_state *)updateState);
}

static char d3d_ConvertTexturePixels_thunk(void *destBuf,
                                           uint16_t backendTexIndex,
                                           char **srcData,
                                           char *paletteData,
                                           unsigned int one,
                                           void *paletteDesc)
{
    return d3d_ConvertPixels_571210((char *)destBuf, backendTexIndex,
                                    srcData, paletteData,
                                    (uint8_t)one, (uint8_t *)paletteDesc);
}

/* The last HAL argument (always 0) is d3d_CopyPaletteRange_572020's
 * colour-key pointer. */
static void d3d_CopyPaletteRange_thunk(void *dst, char *paletteData,
                                       int startIndex, unsigned int count,
                                       char srcHasAlpha, int zero)
{
    d3d_CopyPaletteRange_572020((uint8_t *)dst, (uint8_t *)paletteData,
                                (uint8_t)startIndex, (uint16_t)count,
                                srcHasAlpha, (uint8_t *)(intptr_t)zero);
}

static void d3d_UploadTextureData_thunk(void *updateState, char *destBuf)
{
    d3d_UploadTextureData_572F10((struct hal_texture_update_state *)updateState,
                                 destBuf);
}

/* D3D branch of hal_CyclePaletteRange_569B50: forwards the two stack
   dwords unchanged to d3d_CyclePaletteRange_5722E0 (count is used as
   16 bits, direction as its low byte: -1 = rotate down). */
static char d3d_CyclePaletteRange_thunk(uint16_t paletteSlot, uint8_t firstEntry,
                                        uint16_t entryCount, int16_t direction)
{
    return d3d_CyclePaletteRange_5722E0(paletteSlot, firstEntry, entryCount,
                                        (char)direction);
}

/* D3D branch of hal_GetTexturePaletteSlot_569DE0. */
static int16_t d3d_GetTexturePaletteSlot_thunk(uint16_t backendTexIndex)
{
    return d3d_GetTexturePaletteSlot_572440(backendTexIndex);
}

/**
 * @brief HAL RestoreAllTextures slot. The D3D backend uses managed
 *        textures (DDSCAPS2_TEXTUREMANAGE) and has no restore path;
 *        returns 1. No binary counterpart.
 */
char d3d_RestoreAllTextures_thunk(void)
{
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Command execution / present                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief HAL @c ExecuteCommandList slot.
 *
 * Port seam: vtable adapter for the D3D branch of hal_PresentFrame_56E7E0,
 * which calls d3d_DispatchCommandsThunk_578C50 with ECX =
 * hal_RenderCmdPtr_73D7C8. That value is already the first command record
 * (block data, past the next/prev prefix), so @p head is handed on as the
 * command pointer; the dispatcher's result (0 when BeginScene failed, else 1)
 * is returned. A NULL head is not dispatched and returns 0.
 */
char d3d_ExecuteCommandList_thunk(struct hal_command_block *head)
{
    if ( !head )
        return 0;
    return d3d_DispatchCommandsThunk_578C50((struct hal_cmd_header *)head);
}

/**
 * @brief HAL @c PresentFrame slot.
 *
 * Port seam: vtable adapter around d3d_FlipSurface_578C10. Returns 1 when
 * the flip HRESULT succeeded, 0 otherwise (hal_PresentFrame_56E7E0 of the
 * original ignores the flip result).
 */
char d3d_PresentFrame_thunk(void)
{
    return (char)(SUCCEEDED(d3d_FlipSurface_578C10()) ? 1 : 0);
}

/* ------------------------------------------------------------------ */
/*  Backend vtable                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Backend vtable. HAL dispatchers null-check every slot before
 *        calling; unset slots are not supported by this backend.
 */
const struct hal_backend_vtable d3d_backend_vtable_g = {
    /* --- surface lock --- */
    .LockSurface         = d3d_LockSurface_thunk,
    .UnlockSurface       = d3d_UnlockSurface_thunk,
    .SetGammaRamp        = d3d_SetGammaRamp_thunk,

    /* --- render state --- */
    .SetFog              = d3d_SetFog_thunk,
    .SetFogColor         = d3d_SetFogColor_thunk,
    .GetTextureFormat    = d3d_GetTextureFormat_thunk,
    .GetAlphaTestSupported = d3d_GetAlphaTestSupported_573180,

    /* --- display-mode lifecycle --- */
    .InitRenderer        = d3d_InitRenderer_thunk,
    .SetDisplayMode      = d3d_SetDisplayMode_thunk,
    .ReleaseDisplayMode  = d3d_ReleaseDisplayMode_57C270,
    .RestoreDisplayMode  = d3d_RestoreDisplayMode_57C2A0,
    .ShutdownRenderer    = d3d_ShutdownRenderer_57C240,

    /* --- texture catalog --- */
    .InitTextures           = d3d_InitTextures_573190,
    .FreeAllTextures        = d3d_FreeAllTextures_573CE0,
    .FreeTexture            = d3d_FreeTexture_thunk,
    .GetTexSize             = d3d_GetTexSize_thunk,
    .CheckTextureFormat     = d3d_CheckTextureFormat_thunk,
    .GetTexturePixelFormat  = d3d_GetTexturePixelFormat_thunk,
    .CreateTexture          = d3d_CreateTexture_hal_thunk,
    .RestoreAllTextures     = d3d_RestoreAllTextures_thunk,

    /* --- texture streaming upload (texAnim) --- */
    .PrepareTextureUpload   = d3d_PrepareTextureUpload_thunk,
    .ConvertTexturePixels   = d3d_ConvertTexturePixels_thunk,
    .CopyPaletteRange       = d3d_CopyPaletteRange_thunk,
    .UploadTextureData      = d3d_UploadTextureData_thunk,

    /* --- palette cycling (texAnim palette cycles) --- */
    .CyclePaletteRange      = d3d_CyclePaletteRange_thunk,
    .GetTexturePaletteSlot  = d3d_GetTexturePaletteSlot_thunk,

    /* --- command execution --- */
    .ExecuteCommandList  = d3d_ExecuteCommandList_thunk,

    /* --- frame present --- */
    .PresentFrame        = d3d_PresentFrame_thunk,

    /* --- renderer quirks --- */
    .GetRendererQuirkClass = d3d_GetRendererQuirkClass_57B880,
};

/* ------------------------------------------------------------------ */
/*  d3d_Init -- top-level entry point                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Install @ref d3d_backend_vtable_g as the active HAL
 *        backend.
 *
 * Called once from the app layer (@c main.c WinMain) before any
 * HAL call. Subsequent @c hal_InitRenderer_56EB10 /
 * @c hal_SetDisplayMode_56EDD0 / @c hal_PresentFrame_56E7E0 calls
 * dispatch through the vtable into @c d3d_InitRenderer_57C1A0 /
 * @c d3d_SetDisplayMode_57BBF0 / @c d3d_FlipSurface_578C10. The
 * device + surface + viewport bring-up therefore does not live
 * here; it runs when the app issues the first display-mode
 * request.
 *
 * Idempotent: safe to call more than once (the same pointer is
 * simply re-assigned).
 *
 * @return 1 (always succeeds; the install is a single pointer
 *         assignment).
 */
char d3d_Init(void)
{
    hal_install_backend(&d3d_backend_vtable_g);
    return 1;
}
