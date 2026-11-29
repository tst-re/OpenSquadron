#pragma once

/**
 * @file hob.h
 * @brief HOB (Hierarchical OBject) struct definitions for the
 *        per-model mesh files (<base>_HOB) loaded by
 *        @c object_LoadModel_46FA6C.
 *
 * This header commits only the small, verified-clean structs:
 *   - @c hob_root  (8 B file header)
 *   - @c hob_vertex (8 B vertex record)
 *   - face-flag bit constants (HOB_FACE_BIT_*)
 *
 * The larger 132 B structures (@c hob_object, @c hob_node /
 * scene-tree node, @c hob_meshdef0, @c hob_meshdef1) land in this
 * header alongside the parser body in M16.2 -- some of their
 * fields require parser-walk validation across additional fixtures
 * before their layouts can be committed with @c _Static_assert
 * confidence.
 *
 * Layout sources:
 *   - @c lib/rerogue/doc/file_hob_spec.txt (133 lines)
 *   - hex dumps of box.HOB (1 obj / 1380 B), weapons.HOB
 *     (5 obj / 10516 B), dbg/dbg.HOB (4 obj / 5116 B)
 *   - the seed @c object_LoadModel_46FA6C and its 7 helpers
 *     (sub_4725D4..sub_46F9BA)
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

/** @c hob_meshdef0.flags bits set by @c sub_4725D4 ("fixup applied"). */
#define HOB_MESHDEF0_FLAG_FIXED_UP    0x100008u

/** @c hob_face.flags bit numbers (variable per-face layout). */
#define HOB_FACE_BIT_HAS_UV           2  /**< 3 (tri) or 4 (quad) (uint16, uint16) UV pairs follow. */
#define HOB_FACE_BIT_IS_QUAD          3  /**< 4 vertex indices (clear = 3-vert tri, 4th index = 0). */
#define HOB_FACE_BIT_HAS_VERTEX_COLORS 4 /**< Per-vertex RGBA32 (clear = single face color if bit 5 set). */
#define HOB_FACE_BIT_HAS_FACE_COLOR   5  /**< Color block present (color count gated by bit 4). */
#define HOB_FACE_BIT_HAS_EXTRA_8B     6  /**< 8 B prefix before color block. */

/**
 * @brief Extract face byte size from @c hob_face.flags word.
 *
 * Bits 22..27 of the flags hold size-in-DWORDs; multiplying by 4
 * gives the byte size of the entire face record (header + variable
 * trailer). Equivalent to bits 24..29 (face size in DWORDs) of
 * @c hob_face_header.layoutWord at offset 4 of the face header.
 */
#define HOB_FACE_SIZE_FROM_FLAGS(flags)  ((((uint32_t)(flags) >> 22) & 0x3Fu) * 4u)

/* ---------------------------------------------------------------- */
/*  Structs (binary-faithful)                                        */
/* ---------------------------------------------------------------- */

/**
 * @brief HOB file header (8 bytes at file offset 0).
 *
 * Like @c hmt_root, the first 8 bytes overlap the on-disk
 * @c hob_object[0]'s reserved prefix region. The seed indexes
 * objects starting at file offset 8.
 */
struct hob_root {
    uint32_t objectCount;     /**< +0x00 Number of @c hob_object records that follow. */
    uint32_t simpleOffset;    /**< +0x04 File offset of vertex/face section base (rerogue: "doesn't work all the time"; redundant). */
};

/**
 * @brief HOB vertex record (8 bytes; 0x8).
 *
 * Lives in the vertex block referenced by @c hob_meshdef1. Coordinates
 * are signed 16-bit model-space integers; the rendering scale comes
 * from the owning @c hob_node.scaleXYZ.
 */
struct hob_vertex {
    int16_t x;                /**< +0x00 X coordinate. */
    int16_t y;                /**< +0x02 Y coordinate. */
    int16_t z;                /**< +0x04 Z coordinate. */
    int16_t tail;             /**< +0x06 Trailing word (rerogue: "?"; observed 0). */
};

/* ---------------------------------------------------------------- */
/*  Layout assertions                                                */
/* ---------------------------------------------------------------- */

_Static_assert(sizeof(struct hob_root)   == 8, "hob_root must be 8 bytes");
_Static_assert(sizeof(struct hob_vertex) == 8, "hob_vertex must be 8 bytes");

#ifdef __cplusplus
}
#endif
