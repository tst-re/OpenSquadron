#pragma once

/**
 * @file texture.h
 * @brief HAL texture catalog API -- the backend-agnostic front end for
 *        texture allocation, query, and release.
 *
 * The catalog stores per-texture metadata
 * (dimensions, format) in HAL-owned tables; the actual pixel data and
 * GPU-side handles live in the active backend (M8 D3D). Every function
 * that needs to talk to the GPU dispatches through
 * @ref hal_backend_vtable -- @c InitTextures / @c FreeTexture /
 * @c FreeAllTextures / @c GetTexSize / @c CheckTextureFormat /
 * @c GetTexturePixelFormat / @c CreateTexture / @c RestoreAllTextures.
 * Without an installed backend, the dispatchers return a safe failure.
 *
 * The catalog is the only path through which the HAL command builder
 * references textures -- material slots hold a 16-bit
 * texture index that indexes into the backend's texture table.
 *
 * Original source files: hal.c, hal_helper.c (binary).
 */

#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the backend's texture catalog.
 */
void hal_InitTextures_5696A0(void);

/**
 * @brief Release every allocated texture + palette slot.
 * @details Dispatches through @c hal_backend_vtable::FreeAllTextures.
 */
void hal_FreeAllTextures_5696C0(void);

/**
 * @brief Release a single texture slot.
 * @param textureIndex Texture-catalog slot index.
 * @details Dispatches through @c hal_backend_vtable::FreeTexture.
 */
void __fastcall hal_FreeTexture_5696E0(uint16_t textureIndex);

/**
 * @brief Query the backend-reported dimensions of a texture.
 * @param texIndex Texture-catalog slot index.
 * @param outWidth Receives texture width (pixels).
 * @param outHeight Receives texture height (pixels).
 * @details Dispatches through @c hal_backend_vtable::GetTexSize. With no backend the out-params are
 *          left untouched.
 */
void __fastcall hal_GetTexSize_569780(uint16_t texIndex,
                                      uint16_t *outWidth,
                                      uint16_t *outHeight);

/**
 * @brief Check whether a texture's current format matches the requested format code.
 */
char __fastcall hal_CheckTextureFormat_5697B0(uint16_t texIndex,
                                              uint16_t format);

/**
 * @brief Return the texture width / height of a material's bound texture.
 * @param materialId Material slot index.
 * @param outWidth Receives texture width.
 * @param outHeight Receives texture height.
 * @return 1 on success, 0 if material has no texture.
 * @details Returns 0 (and leaves outputs untouched) if the material has no bound texture (type bit 0
 *          clear). @p materialId is not range-checked.
 */
char __fastcall hal_GetTextureDimensions_569880(uint16_t materialId,
                                                uint16_t *outWidth,
                                                uint16_t *outHeight);

/**
 * @brief Fill @p formatInfo with the backend-reported pixel format of a material's bound texture.
 * @param materialIndex Material slot index.
 * @param formatInfo Out-param; caller-owned storage.
 * @details Dispatches through @c hal_backend_vtable::GetTexturePixelFormat. When no backend is
 *          installed the @p formatInfo is left untouched (binary behaviour: the Glide-default branch
 *          fell through to no-op on unknown @c rendererType).
 */
void __fastcall hal_GetTexturePixelFormat_569E30(
        uint16_t materialIndex,
        struct hal_pixel_format_info *formatInfo);

/**
 * @brief Create or replace a backend texture from a @c hal_tex_info.
 * @param texInfo Texture description.
 * @param existingIndex Backend texture to replace, 0xFFFF for a new one.
 * @param unusedEdi EDI residue, forwarded and never read.
 * @param paletteData Palette (hal_tex_info.palette_offset).
 * @param width Texture width.
 * @param height Texture height.
 * @param format Format word.
 * @param mipLevels Mip level count.
 * @param alphaMapScaleExp Alpha-map scale exponent (low byte used).
 * @param colorKeySrc Colour key, &texInfo->transparentColorR.
 * @param name Texture name.
 * @return Backend texture index, 0xFFFF on failure or without a backend.
 */
int16_t hal_CreateTexture_569700(struct hal_tex_info *texInfo,
                                 uint16_t existingIndex,
                                 int unusedEdi,
                                 char *paletteData,
                                 uint16_t width,
                                 uint16_t height,
                                 uint16_t format,
                                 char mipLevels,
                                 int alphaMapScaleExp,
                                 unsigned int *colorKeySrc,
                                 const char *name);

/* ------------------------------------------------------------------ */
/*  Streaming texture upload                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Descriptor for a streaming texture-update operation.
 *
 * Opened by @ref hal_BeginTextureUpload_569B90, consumed by
 * @ref hal_ConvertAndUploadTexture_569BE0, closed by
 * @ref hal_UploadTextureData_569D80. 20 bytes.
 *
 * Original: hal_texture_update_state (typelib index 1305).
 */
struct hal_texture_update_state {
    uint16_t matIdx;               /**< +0x00: material slot index.   */
    uint8_t  flagsByte;            /**< +0x02: 1 = hal owns destBuf.   */
    uint8_t  pad_03;               /**< +0x03. */
    uint16_t formatFlags;          /**< +0x04: palette/alpha format.   */
    uint8_t  paletteDescriptor[6]; /**< +0x06: backend palette info.   */
    int      byteSize;             /**< +0x0C: staging buffer size.    */
    unsigned int reserved;         /**< +0x10. */
};
_Static_assert(sizeof(struct hal_texture_update_state) == 20, "hal_texture_update_state must be 20 bytes");

/**
 * @brief Look up a material slot by its 16-char name.
 * @param name NUL-terminated (max 16 chars) material name.
 * @return Slot index in @c hal_Materials_79AE80, or 0xFFFF if none.
 */
uint16_t __fastcall hal_FindMaterialByName_569B00(const char *name);

/**
 * @brief Rotate a run of palette entries of a texture's palette by one step.
 * @param paletteSlot Backend palette-slot id (@ref hal_GetTexturePaletteSlot_569DE0).
 * @param firstEntry First palette entry of the run.
 * @param entryCount Number of entries in the run.
 * @param direction Negative = shift down, otherwise shift up.
 * @return The backend's result (1 if rotated, 0 if skipped); 0 when no backend handles the call.
 * @details Rotates the entries [firstEntry, firstEntry + entryCount) of the palette addressed by @p
 *          paletteSlot. A negative @p direction shifts the run down and wraps the first entry to the
 *          end; otherwise it shifts the run up and wraps the last entry to the front. Both backends
 *          write the wrapped entry to palette entry 0 rather than to @p firstEntry (retail behaviour).
 */
char __fastcall hal_CyclePaletteRange_569B50(uint16_t paletteSlot, uint8_t firstEntry,
                                             uint16_t entryCount, int16_t direction);

/**
 * @brief Open a streaming texture-update for a material's texture.
 * @return 1 if opened, 0 if the material is not textured / no backend.
 */
char __fastcall hal_BeginTextureUpload_569B90(uint16_t materialIndex,
                                              struct hal_texture_update_state *state);

/**
 * @brief Convert + upload a frame of texture pixel + palette data.
 * @return 1 on success, 0 if allocation failed.
 */
char __fastcall hal_ConvertAndUploadTexture_569BE0(
        struct hal_texture_update_state *state,
        char **destBuf,
        char **srcData,
        char *paletteData);

/**
 * @brief Upload one prepared frame into the material's live texture.
 * @return 1 on success, 0 if the material is no longer textured.
 * @details Hands @p destBuf to the backend for the material opened by Begin, then frees @p destBuf only
 *          when the update state owns it (@c state->flagsByte & 1).
 */
char __fastcall hal_UploadTextureData_569D80(struct hal_texture_update_state *state,
                                             char *destBuf);

/**
 * @brief Return the backend palette-slot id of a material's texture.
 * @return Palette slot id, or -1 if not textured / no backend.
 */
int16_t __fastcall hal_GetTexturePaletteSlot_569DE0(uint16_t materialIndex);

#ifdef __cplusplus
}
#endif
