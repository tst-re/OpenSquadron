#pragma once

/**
 * @file halHelper.h
 * @brief Public API for the halHelper module -- texture-resource ->
 *        HAL material loaders.
 *
 * Four helpers over the gsys resource manager + hal material catalog:
 *   - halHelper_FixupTexInfoPointers_46C2D0  relocate a tex_info's
 *     ten pointer fields in place.
 *   - halHelper_LoadAsMaterial_46C343        single-chunk resource ->
 *     one hal material handle.
 *   - halHelper_LoadMaterialList_46C416      multi-chunk resource ->
 *     0xFFFF-terminated material handle array.
 *   - halHelper_LoadStripAsMaterials_46C68D  single strip resource
 *     sliced into a row of equal-height material handles.
 *
 * Original source file: hal_helper.c (RoguePC\src\main).
 */

#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Relocate the ten pointer fields of a hal_tex_info in place.
 * @param texInfo Block to fix up in place.
 * @param relocBase Value added to each non-zero pointer field; conventionally the address of @p texInfo
 *       itself.
 * @details Walks the eight mip/data pointer slots at +0x00..+0x1C plus the two trailing pointer fields
 *          at +0x20 (palette_offset) and +0x24 (name); for each non-zero entry adds @p relocBase to
 *          convert a file-relative byte offset into an absolute pointer into the loaded resource
 *          buffer. Zero entries are left as-is.
 */
void __cdecl halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo,
                                                   struct hal_tex_info *relocBase);

/**
 * @brief Loads a file of textures and checks every chunk of it.
 * @param resourceName Resource to load.
 * @param neededCount Number of chunks the caller uses, at least 1.
 * @param [out] chunkCount Number of chunks, at least @p neededCount. May be NULL.
 * @return The file: chunks of { uint32 chunkSize; hal_tex_info texInfo; pixels, palette, name }, each padded to 4 bytes.
 *         The caller frees it with gsys_free_584960. Never NULL.
 * @details Not in the original. A file that is missing or cannot be read, that has fewer chunks than @p neededCount or
 *          a chunk with a wrong size, or a texture that halHelper_CheckTexture refuses, ends the program and is named in
 *          the log. The last chunk may end without padding. A name has at most HALHELPER_MAX_TEXTURE_NAME characters.
 */
void *halHelper_LoadTexChunks(const char *resourceName, int neededCount, int *chunkCount);

/**
 * @brief Gives the texture of a chunk.
 * @param chunks File of halHelper_LoadTexChunks.
 * @param index Number of the chunk, from 0 and below the count of that call.
 * @return The texture info inside the file. Its offsets are pointers only after halHelper_FixupTexInfoPointers_46C2D0.
 */
struct hal_tex_info *halHelper_GetTexInfo(void *chunks, int index);

/**
 * @brief Load a single-texture resource and create one HAL material.
 * @param resourceName Resource to load.
 * @param materialName Optional literal name (NULL = use embedded name).
 * @param texFlagsOR Bits OR'd into the tex_info format word.
 * @return HAL material handle (16-bit).
 * @details The resource is one chunk laid out as { uint32 chunkSize; hal_tex_info texInfo; pixelData }.
 *          After fixing up the in-block pointers and ORing @p texFlagsOR into the tex_info format word,
 *          hal_CreateMaterial is called once. The temporary load buffer is freed before return; only
 *          the HAL material handle persists. A bad file ends the program (halHelper_LoadTexChunks).
 *
 * Original: hal_helper.c
 */
int16_t __cdecl halHelper_LoadAsMaterial_46C343(const char *resourceName,
                                                char       *materialName,
                                                int16_t     texFlagsOR);

/**
 * @brief Load a resource as a sentinel-terminated array of HAL material handles.
 * @param resourceName Resource to load.
 * @param materialNamePrefix Optional name prefix (NULL = embedded name).
 * @param outMaterials Optional caller buffer; NULL -> malloc'd and 0xFFFF-terminated.
 * @param texFlagsOR Bits OR'd into each created chunk's format word.
 * @param groupSize Modular sharing group size; 0 = no sharing.
 * @param neededCount Number of textures the caller uses, at least 1. A file with fewer ends the program.
 * @param maxCount Number of handles @p outMaterials has room for. More textures are left out, which is logged. Not used
 *        when @p outMaterials is NULL.
 * @return Pointer to the materials array.
 * @details A bad file ends the program (halHelper_LoadTexChunks). The original has neither @p neededCount nor
 *          @p maxCount and writes as many handles as the file has chunks.
 *
 * Original: hal_helper.c
 */
uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName, const char *materialNamePrefix,
                                                    uint16_t *outMaterials, int16_t texFlagsOR, int groupSize,
                                                    int neededCount, int maxCount);

/**
 * @brief Load a single-strip texture resource and slice it into a row of equal-height HAL materials.
 * @param resourceName Resource to load.
 * @param materialNamePrefix Name prefix; names use a '_' separator.
 * @param sliceHeight Pixels-per-slice along the vertical axis.
 * @param outMaterials Caller-supplied output buffer (no sentinel).
 * @param maxSlices Upper bound on slice count.
 * @param texFlagsOR Bits OR'd once into the format word.
 * @param neededSlices Number of slices the caller uses. A texture with fewer ends the program.
 * @details A bad file ends the program (halHelper_LoadTexChunks), and so does a texture with an alpha map. The original
 *          does not have @p neededSlices.
 *
 * Original: hal_helper.c
 */
void __cdecl halHelper_LoadStripAsMaterials_46C68D(const char *resourceName, const char *materialNamePrefix,
                                                   uint16_t sliceHeight, int16_t *outMaterials, int maxSlices,
                                                   int16_t texFlagsOR, int neededSlices);

#ifdef __cplusplus
}
#endif
