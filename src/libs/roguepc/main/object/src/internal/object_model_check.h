#pragma once

/**
 * @file object_model_check.h
 * @brief Checks of HMT and HOB file images before @c object_LoadModel_46FA6C turns their offsets into
 *        pointers.
 *
 * The checks read the images with explicit sizes and byte order, call no other engine module and
 * allocate only a bitmap of the HOB image's size, so they run on any memory buffer. They accept
 * every file of the game; the rules are in docs/formats/hmt.md and docs/formats/hob.md, section
 * "Reading rules".
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** Deepest scene node nesting @c object_CheckHob accepts (the game files go to 9 levels). */
#define OBJECT_MODEL_MAX_NODE_DEPTH 64

/**
 * @brief Checks an HMT image: header, material and texture tables, and the textures that materials use.
 *
 * The texture section lies after the material table, the names, palettes and pixels of the textures that
 * materials use lie after the texture section, and texture names have at most 16 characters.
 *
 * @param image Image of the whole file, as loaded; not changed.
 * @param size Size of @p image in bytes.
 * @return NULL when the loader can use the image, else a static text naming the first problem found.
 */
const char *object_CheckHmt(const void *image, size_t size);

/**
 * @brief Checks a HOB image: objects, their tables, scene trees, meshes, faces and vertex arrays.
 *
 * Every record the loader reads must lie inside the image; no byte that the loader or the renderer
 * rewrites may be rewritten twice or also be read as a count, link, end marker or table; part nodes, LOD 0
 * meshes and mesh directory entries must be records the loader loads; scene nodes may nest at most
 * @c OBJECT_MODEL_MAX_NODE_DEPTH levels; face material, vertex and normal indices must be inside their tables.
 *
 * @param image Image of the whole file, as loaded; not changed.
 * @param size Size of @p image in bytes.
 * @param matCount Number of materials of the model's HMT file; face material indices must be below it.
 * @return NULL when the loader can use the image, else a static text naming the first problem found.
 */
const char *object_CheckHob(const void *data, size_t size, unsigned int matCount);

#ifdef __cplusplus
}
#endif
