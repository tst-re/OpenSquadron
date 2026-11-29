#pragma once

/**
 * @file glide.h
 * @brief Public API for glide.lib -- the 3dfx Glide 2.x (Voodoo) rendering
 *        backend behind the HAL device abstraction.
 *
 * The HAL selects this backend when a Glide-compatible board is present; it
 * drives device init / shutdown, display-mode selection, per-frame command
 * dispatch, buffer swap, surface lock, gamma, and the texture / palette
 * catalog. The full internal surface (rasteriser, TMU allocator, clip) lives
 * in src/internal/glide_internal.h.
 *
 * Original module: Glide.c (D:\Scoundrel\Code\RoguePC\src\Hal\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct hal_device_list;   /* mirrored in glide_internal.h */
struct hal_lock_info;     /* mirrored in glide_internal.h */
struct hal_tex_info;      /* mirrored in glide_internal.h */

/**
 * @brief Report whether glide2x.dll is present on the search path.
 */
char glide_IsAvailable_576850(void);

/**
 * @brief Enumerate 3dfx Glide devices into a HAL device list.
 */
char __fastcall glide_EnumerateDevices_576880(struct hal_device_list *deviceList);

/**
 * @brief Bring up the Glide renderer (library + hardware + display mode).
 */
char __fastcall glide_InitRenderer_5777A0(int16_t width, int16_t height,
                                          int colorDepthPacked, int16_t halParam1,
                                          int16_t halParam2, char graphicsFlags,
                                          uint8_t boardIndex);

/**
 * @brief Tear down the Glide renderer + release work buffers.
 */
int glide_ShutdownRenderer_577950(void);

/**
 * @brief Select a Glide display mode by resolution.
 */
char __fastcall glide_SetDisplayMode_576710(int16_t width, int16_t height,
                                            int colorDepthPacked, int16_t backHeight,
                                            int16_t extraHeight, char flags);

/**
 * @brief Set display gamma via grGammaCorrectionValue.
 */
char __stdcall glide_SetGamma_5779B0(float gamma);

/**
 * @brief Per-frame renderer-ready predicate; always returns 1.
 */
char glide_sub_573D40(void);

/**
 * @brief Swap the Glide front / back buffers.
 */
void glide_SwapBuffers_573D50(void);

/**
 * @brief Interpret one HAL render-command buffer with Glide API calls.
 * @param data First command in the buffer.
 * @param wBias W-buffer bias forwarded to billboard rendering.
 * @return Always 1.
 */
char glide_DispatchCommands_573D90(uint8_t *data, float wBias);

/**
 * @brief Lock the Glide linear framebuffer for CPU access.
 */
char __fastcall glide_LockSurface_577A00(char bufferSelect, struct hal_lock_info *lockInfo);

/**
 * @brief Unlock the Glide linear framebuffer.
 */
char glide_UnlockSurface_577AC0(void);

/**
 * @brief Advance the LRU frame counter used by TMU eviction.
 */
void __cdecl glide_IncrementFrameCounter_570090(void);

/**
 * @brief Create (or replace) a Glide texture and upload it to a TMU.
 */
int16_t __fastcall glide_CreateTexture_570960(uint16_t existingIndex,
                                              struct hal_tex_info *texInfo,
                                              void *paletteData, float width,
                                              float height, int format,
                                              int mipLevels, int flags2,
                                              void *pixelData, const char *name);

/**
 * @brief Free a Glide texture (pixel buffer, TMU memory, palette, descriptor).
 * @param textureIndex Slot index (0..2047).
 */
void __fastcall glide_FreeTexture_5708F0(uint16_t textureIndex);

/**
 * @brief Restore all textures after a TMU-memory reset.
 */
char glide_RestoreAllTextures_570FD0(void);

#ifdef __cplusplus
}
#endif
