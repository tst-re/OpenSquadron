#pragma once

/**
 * @file hob.h
 * @brief HOB (model) records of the per-model mesh files (<base>_HOB) loaded by
 *        @c object_LoadModel_46FA6C: file header, vertex record and face constants.
 *
 * The object, scene node and mesh records are in object/object_types.h. Format:
 * docs/formats/hob.md.
 *
 * Original source file: object.c (RoguePC/src/main/)
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- */
/*  Constants                                                        */
/* ---------------------------------------------------------------- */

/** Object name size in bytes (NUL-padded). */
#define HOB_OBJECT_NAME_SIZE   16

/** Number of LOD levels per @c hob_object (0 = highest detail). */
#define HOB_LOD_COUNT          4

/** @c hob_node.flags / @c hob_meshdef0.flags bit numbers (TRS composition). */
#define HOB_NODE_FLAG_TRANSLATE       0x01  /**< Pre-translate by -translateXYZ. */
#define HOB_NODE_FLAG_SCALE           0x02  /**< Apply scaleXYZ. */
#define HOB_NODE_FLAG_ROTATE_QUAT     0x04  /**< Apply quaternion rotation. */
#define HOB_NODE_FLAG_DOUBLE_TRANSLATE 0x08 /**< Combined with bit 0: post-translate by translate+altTranslate. */

/** @c hob_meshdef0.flags bits that object_FixupMeshChain_4725D4 sets on every mesh it loads. */
#define HOB_MESHDEF0_FLAG_FIXED_UP    0x100008u

/** @c hob_face_header.flags bits. */
#define HOB_FACE_FLAG_TRANSLUCENT 0x02u    /**< Drawn in the depth-sorted translucent pass. */
#define HOB_FACE_FLAG_UV 0x04u             /**< UV pairs, one per corner. */
#define HOB_FACE_FLAG_QUAD 0x08u           /**< Four corners; clear = triangle. */
#define HOB_FACE_FLAG_VERTEX_COLORS 0x10u  /**< One color per corner; clear = one color. */
#define HOB_FACE_FLAG_VERTEX_NORMALS 0x20u /**< One normal per corner; clear = one normal. */
#define HOB_FACE_FLAG_LIT 0x40u            /**< Lit through its normals; clear = colors as stored. */
#define HOB_FACE_FLAG_TWO_SIDED 0x80u      /**< No back-face culling. */
#define HOB_FACE_FLAG_HIDDEN 0x100u        /**< Not drawn; not set in the game files. */
#define HOB_FACE_FLAG_UNKNOWN_200 0x200u   /**< Set in the game files; the renderer does not test it. */
#define HOB_FACE_FLAG_UNKNOWN_400 0x400u   /**< Set in the game files; the renderer does not test it. */

/** @c hob_face_header.layoutWord: block offset of field @p shift, in bytes from the face start. */
#define HOB_FACE_BLOCK(layoutWord, shift) ((((uint32_t)(layoutWord) >> (shift)) & 0x3Fu) * 4u)

/** @c hob_face_header.layoutWord field shifts (each field is 6 bits, in 4-byte units). */
#define HOB_FACE_LAYOUT_UV 0        /**< UV pairs (int16 U, int16 V; 4096 = 1.0). */
#define HOB_FACE_LAYOUT_NORMALS 6   /**< Normal indices (uint16 into the mesh normals). */
#define HOB_FACE_LAYOUT_COLORS 12   /**< Colors (R, G, B, A bytes). */
#define HOB_FACE_LAYOUT_VERTICES 18 /**< Vertex indices (uint16 into the mesh positions). */
#define HOB_FACE_LAYOUT_SIZE 24     /**< Size of the whole face record. */

/* ---------------------------------------------------------------- */
/*  Structs (binary-faithful)                                        */
/* ---------------------------------------------------------------- */

/**
 * @brief HOB file header (8 bytes at file offset 0); the @c hob_object records follow at offset 8.
 */
struct hob_root {
    uint16_t objectCount; /**< +0x00 Number of @c hob_object records that follow. */
    uint16_t reserved_02; /**< +0x02 0 in the game files; the engine reads the count as 16 bits. */
    uint32_t unk_04;      /**< +0x04 Size of the part a reallocating load keeps, minus 4; that load is never used. */
};

/**
 * @brief HOB vertex record (8 bytes): a mesh position or normal.
 *
 * @c hob_meshdef0.positions and @c hob_meshdef0.normals point at arrays of these records.
 */
struct hob_vertex {
    int16_t x;                /**< +0x00 X coordinate. */
    int16_t y;                /**< +0x02 Y coordinate. */
    int16_t z;                /**< +0x04 Z coordinate. */
    int16_t tail;             /**< +0x06 0 in the game files. */
};

/* ---------------------------------------------------------------- */
/*  Layout assertions                                                */
/* ---------------------------------------------------------------- */

_Static_assert(sizeof(struct hob_root)   == 8, "hob_root must be 8 bytes");
_Static_assert(sizeof(struct hob_vertex) == 8, "hob_vertex must be 8 bytes");

#ifdef __cplusplus
}
#endif
