#pragma once

/**
 * @file world_level_check.h
 * @brief Checks of the three files of a level before @c world_LoadHeightMap_4D7DD9 uses them.
 *
 * The checks read the files with explicit sizes and byte order, change nothing, allocate nothing and call no other
 * engine module, so they run on any memory buffer. They accept every level of the game.
 *
 * Besides offsets and counts they check what other modules rely on without looking:
 *  - the grid has at least 3 x 3 positions, because the light of the water is read at the positions 1 and 2, and at
 *    most 65536, because a map node keeps the number of its position in 16 bits;
 *  - the map starts at (0, 0), because the terrain queries fold a point outside the map only for that origin;
 *  - there is a directional light (type 0), because sky and shadows use the first one.
 *
 * The frames of animated textures, which may follow the texture table, are not checked: the game reads none.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** Size of one texture in the file of textures: 64 x 64 pixels of 4 bits and 16 colors of 3 bytes. */
#define WORLD_LEVEL_TEXTURE_SIZE 2096

/** Number of textures a level can use; the table of their materials has this size. */
#define WORLD_LEVEL_MAX_TEXTURES 300

/** Number of map nodes a level can use: bit 15 of a node index is a marker, and 0xFFFF means no node. */
#define WORLD_LEVEL_MAX_MAP_NODES 0x7FFF

/**
 * @brief Checks the map of a level (@c <level>/hmp).
 *
 * Header, grid, light table and cell table lie inside the file and do not overlap. Every grid position names a cell,
 * and every cell an entry of the texture table or 0xFFFF for no texture. The limits of the file description apply.
 *
 * @param image Image of the whole file, as loaded; not changed.
 * @param size Size of @p image in bytes.
 * @return NULL when the loader can use the image, else a static text naming the first problem found.
 */
const char *world_CheckHeightMap(const void *image, size_t size);

/**
 * @brief Checks the texture table of a level (@c <level>_TEX).
 *
 * The table has @p textureCount entries of 4 bytes; what follows them is not used. The number of a texture is below
 * @c WORLD_LEVEL_MAX_TEXTURES, and an entry that stands for another one (bit 15) names one of the table.
 *
 * @param image Image of the whole file, as loaded; not changed.
 * @param size Size of @p image in bytes.
 * @param textureCount Number of entries the map asks for.
 * @return NULL when the loader can use the image, else a static text naming the first problem found.
 */
const char *world_CheckTextureTable(const void *image, size_t size, unsigned int textureCount);

/**
 * @brief Checks that the file of textures (@c <level>_TEXT) has every texture the table names.
 * @param table Texture table that @c world_CheckTextureTable accepted. The materials in it are not read.
 * @param textureCount Number of its entries.
 * @param size Size of the file of textures in bytes.
 * @return NULL when the loader can use the file, else a static text naming the problem.
 */
const char *world_CheckTextures(const void *table, unsigned int textureCount, size_t size);

#ifdef __cplusplus
}
#endif
