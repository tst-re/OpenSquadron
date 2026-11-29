#pragma once

/**
 * @file heightmap.h
 * @brief HAL terrain heightmap with edge-LOD geomorphing.
 *
 * The binary's terrain pipeline stages:
 *   1. @ref hal_SetupHeightmap_582110  -- decode 8-bit elevation into a
 *      float grid, decode RGBA colours, geomorph the 4 edges against the
 *      neighbour tiles' LOD and the interior towards the next LOD.
 *   2. @ref hal_GenerateMeshVerts_5837D0 -- combine the elevation grid
 *      with (x, baseY, z) origin + tile step into world-space vertex
 *      positions fed to the scene-graph.
 *
 * The heightmap buffer, colour buffer, vertex buffer, LOD, and grid
 * size are all single globals (one terrain tile at a time).
 *
 * Original source file: hal.c (binary).
 */

#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  One-tile heightmap state (owned by hal_heightmap.c)                */
/* ------------------------------------------------------------------ */

/** @brief One colour cell of the mesh colour grid, channels 0..255 -- 16 B. */
struct hal_mesh_color {
    float r;
    float g;
    float b;
    float a;
};
_Static_assert(sizeof(struct hal_mesh_color) == 16, "hal_mesh_color must be 16 bytes");

extern float                    *hal_HeightmapBuf_72B570;
extern struct hal_mesh_color    *hal_MeshColorBuf_72B564;
extern struct hal_vertex_float  *hal_MeshVertexBuf_72B56C;
extern uint8_t                   hal_HeightmapLOD_72B568;
extern uint16_t                  hal_MeshGridSize_72B574;

/**
 * @brief Build one tile's height and colour grids and geomorph them.
 * @param heightmapData Signed 8-bit samples, @p tileSize per row.
 * @param colorData Colour grid, ((tileSize - 1) >> colorLOD) + 1 per row.
 * @param edgeLOD 5 bytes: [0] tile LOD, [1] -X, [2] +X, [3] -Z, [4] +Z edge LOD.
 * @param blendWeights 5 floats: [0] interior, [1] -X, [2] +X, [3] -Z, [4] +Z morph (0 = skip).
 * @param colorLOD Colour grid LOD; used only when <= edgeLOD[0].
 * @param tileSize Samples per tile side at LOD 0.
 * @details Result grid dimension is stored in @c hal_MeshGridSize_72B574. The buffers must come from
 *          @ref hal_AllocHeightmapBuffers_583880.
 */
void __fastcall hal_SetupHeightmap_582110(const int8_t *heightmapData,
                                          const struct hal_color_rgba *colorData,
                                          const uint8_t *edgeLOD,
                                          const float *blendWeights,
                                          uint8_t colorLOD,
                                          uint16_t tileSize);

/**
 * @brief Emit @c gridSize*gridSize @ref hal_vertex_float entries into @c hal_MeshVertexBuf_72B56C.
 * @param meshStep Grid spacing at LOD 0, 8.8 fixed point.
 * @param startX Grid origin X.
 * @param baseY Base elevation offset added to every sample.
 * @param startZ Grid origin Z.
 * @return Total vertex count emitted (gridSize^2).
 * @details Per-cell position = (startX + col*step, baseY + buf[row][col], startZ + row*step) where step
 *          = (unsigned)(meshStep << LOD) / 256.
 */
int __cdecl hal_GenerateMeshVerts_5837D0(int16_t meshStep,
                                         float   startX,
                                         float   baseY,
                                         float   startZ);

/**
 * @brief Allocate the three heightmap mesh work buffers (hal_HeightmapBuf_72B570,
 *        hal_MeshColorBuf_72B564, hal_MeshVertexBuf_72B56C).
 * @return 1 on success, 0 if an allocation failed.
 */
char hal_AllocHeightmapBuffers_583880(void);

/**
 * @brief Free the three heightmap mesh work buffers.
 */
void hal_FreeHeightmapBuffers_5838F0(void);

#ifdef __cplusplus
}
#endif
