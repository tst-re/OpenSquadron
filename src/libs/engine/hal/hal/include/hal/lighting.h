#pragma once

/**
 * @file lighting.h
 * @brief HAL light pool and per-vertex lighting.
 *
 * Pool-allocated @ref hal_light_node lists with a per-normal cache
 * (@c hal_LightCache_6D3258). Data flow:
 *
 *   @c hal_AddLight_581F60           -- lights enter the primary or secondary list
 *   @c hal_SetLightMatrix_581E90     -- matrix installed, cache invalidated
 *   @c hal_TransformAllLights_581FB0 -- lights baked into the matrix's space
 *   @c hal_SetLightGeometry_581E50   -- object vertex and normal buffers
 *   @c hal_SetLightMaterial_581EC0   -- active material
 *   @c hal_ComputeLighting_581510    -- per-vertex ambient/diffuse/specular
 *
 * Light types (@ref hal_light_node type byte):
 *   - 0 ambient
 *   - 1 directional (worldDir)
 *   - 2 point       (worldPos + attenuation range)
 *   - 3 spot        (point + direction + cone angle)
 *
 * The matrix is per object and vertices are used in buffer space, so viewPos /
 * viewDir / viewRange are object-local values despite their names.
 *
 * Original source file: hal.c (binary).
 */

#include <stdint.h>

#include "hal/types.h"
#include "math/matrix.h"
#include "math/vec.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Light-pool node -- 88-byte record emitted as command opcode
 *        0x50 (HAL_CMD_LIGHT_NODE) and also kept in the primary and secondary
 *        light lists.
 *
 * @c worldPos / @c worldDir are app-provided; @c viewPos / @c viewDir /
 * @c viewRange / @c cosAngle are filled in by @ref hal_TransformLight_581FF0.
 */
struct hal_light_node {
    struct hal_light_node *next;           /**< +0x00: list forward.         */
    struct hal_light_node *prev;           /**< +0x04: list backward.        */
    uint8_t                type;           /**< +0x08: 0..3 (see header).    */
    char                   _pad09[3];      /**< +0x09: alignment padding.    */
    struct math_vec3       worldPos;       /**< +0x0C: world-space origin.   */
    struct math_vec3       worldDir;       /**< +0x18: world-space direction.*/
    float                  colorR;         /**< +0x24. */
    float                  colorG;         /**< +0x28. */
    float                  colorB;         /**< +0x2C. */
    float                  attenRange;     /**< +0x30: 0 disables range fall-off. */
    float                  coneAngleDeg;   /**< +0x34: spot full cone angle. */
    struct math_vec3       viewPos;        /**< +0x38: filled by Transform.  */
    struct math_vec3       viewDir;        /**< +0x44: filled by Transform.  */
    float                  viewRange;      /**< +0x50: transformed attenRange. */
    float                  cosAngle;       /**< +0x54: cos(coneAngleDeg / 2). */
};

enum {
    HAL_LIGHT_TYPE_AMBIENT     = 0,
    HAL_LIGHT_TYPE_DIRECTIONAL = 1,
    HAL_LIGHT_TYPE_POINT       = 2,
    HAL_LIGHT_TYPE_SPOT        = 3
};

/**
 * @brief Take a node from the 32-entry pool, copy a light into it and push it on a list.
 * @param lightData 88-byte light payload to memcpy into the node.
 * @param lightList Non-zero -> primary (@c hal_LightActiveList_6D2750, scene lights), zero -> secondary
 *       (@c hal_LightSecondaryList_6DE2E0, object lights).
 * @return Allocated node, or NULL on pool exhaustion (the light is dropped).
 */
struct hal_light_node *__fastcall hal_AddLight_581F60(
    const void *lightData, char lightList);

/**
 * @brief Bake one light into the space of @p viewMatrix.
 * @param light Light to update.
 * @param viewMatrix Transform (@c hal_LightViewMatrix_6D2720).
 *
 * Original: hal.c
 */
void __fastcall hal_TransformLight_581FF0(
    struct hal_light_node *light, struct math_matrix4x3 *viewMatrix);

/**
 * @brief Transform the primary list, then the secondary list, with the current @c
 *        hal_LightViewMatrix_6D2720.
 * @details Opcode 0x52.
 */
void hal_TransformAllLights_581FB0(void);

/**
 * @brief Rebuild the free list over all 32 nodes and empty both light lists.
 * @details Opcode 0x11.
 */
void hal_ResetLightPool_581ED0(void);

/**
 * @brief Move the whole secondary list to the head of the free list.
 * @details Opcode 0x51.
 */
void hal_ClearSecondaryLights_581F10(void);

/**
 * @brief Install the matrix applied to lights and invalidate the lighting cache.
 * @param matrix Transform into the space of the vertex and normal buffers.
 * @details Copies 48 B into @c hal_LightViewMatrix_6D2720 and zeroes all 32 words of @c
 *          hal_LightCacheBitmask_6DE258. Opcode 0x53.
 */
void __fastcall hal_SetLightMatrix_581E90(const struct math_matrix4x3 *matrix);

/**
 * @brief Select the material used by @ref hal_ComputeLighting_581510.
 * @param material Material; lighting reads +4 ambient, +8 diffuse, +0xC specular and +0x10 shininess.
 */
void __fastcall hal_SetLightMaterial_581EC0(struct hal_material *material);

/**
 * @brief Publish the vertex and normal buffers of the current object for lighting.
 * @param vertices Vertex buffer, read in its own space.
 * @param vertexCount Vertex count (stored, no reader).
 * @param verticesAreFloat Non-zero: float[3] stride 12; zero: int16[3] 8.8 stride 8.
 * @param normals Normal buffer.
 * @param normalCount Normal count (stored, no reader).
 * @param normalsAreFloat Non-zero: float[3] stride 12; zero: int16[3] 8.8 stride 8.
 * @details Opcode 0x0B, only with lighting on and a non-zero normal count.
 */
void __fastcall hal_SetLightGeometry_581E50(void *vertices,
                                            int vertexCount,
                                            char verticesAreFloat,
                                            void *normals,
                                            int normalCount,
                                            char normalsAreFloat);

/**
 * @brief Light one vertex or a triangle / quad.
 * @param outColors Receives 4 floats per vertex.
 * @param vtxIndices Position index of each vertex (point and spot lights).
 * @param baseColors Vertex colours.
 * @param normalIndices Normal index of each vertex.
 * @param flags Output count: flags & 0x30 == 0 gives 1, otherwise 3, or 4 with bit 3. Bit 4: per-vertex
 *       base colour. Bit 5: per-vertex normal index.
 * @details Accumulates ambient, diffuse and specular from both light lists, caches them per normal
 *          index, then modulates the base colour by the active material and writes one RGBA @c float[4]
 *          (0..255) per vertex into @p outColors.
 */
void __fastcall hal_ComputeLighting_581510(float *outColors,
                                           const uint16_t *vtxIndices,
                                           const struct hal_vertex_color *baseColors,
                                           const uint16_t *normalIndices,
                                           char flags);

#ifdef __cplusplus
}
#endif
