/**
 * @file shadows_types.h
 * @brief Struct catalog for the shadows module (terrain-projected blob shadows).
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 *
 * A blob shadow is a heap-allocated @ref shadows_state (0x1CC bytes). It
 * embeds everything the renderer needs: a scene node (+0x20) whose render
 * list is the embedded HAL object (+0x6C); the HAL object's mesh-group list
 * is a face-chain header (+0xB0) over four quad records (+0xC0) that index a
 * 3x3 grid of vertex offsets (+0x160) sampled from the terrain.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"            /* struct hal_vertex_color, struct hal_tex_info */
#include "math/types.h"           /* math_matrix4x3, math_vec3, math_pose */
#include "object/object_types.h"  /* struct hal_object, struct hob_face_header */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  hal_scene_node (76 B)                                              */
/*                                                                     */
/*  hal.lib keeps its scene node in a private header; this is a layout */
/*  mirror of the binary's hal_scene_node with the binary's field      */
/*  names. HAL_SCENE_NODE_DEFINED guards against a second definition.  */
/* ------------------------------------------------------------------ */

#ifndef HAL_SCENE_NODE_DEFINED
#define HAL_SCENE_NODE_DEFINED 1
/**
 * @brief Scene-graph node: sibling links, child list, render list and
 *        local transform. 0x4C bytes.
 *
 * Original: hal_scene_node.
 */
struct hal_scene_node {
    struct hal_scene_node  *nextSibling;     /**< +0x00: next node in the list. */
    struct hal_scene_node **prev_scene_node; /**< +0x04: address of the link that points at this
                                                  node (the previous node's nextSibling); the
                                                  shadows list insert leaves it NULL on the head entry. */
    int                     field_08;        /**< +0x08. */
    struct hal_scene_node  *firstChild;      /**< +0x0C: child list. */
    struct hal_object      *renderList;      /**< +0x10: HAL objects drawn with this node. */
    int                     field_14;        /**< +0x14. */
    int                     field_18;        /**< +0x18. */
    math_matrix4x3          localTransform;  /**< +0x1C: node transform; m[9..11] = translation. */
};
_Static_assert(sizeof(struct hal_scene_node) == 0x4C, "hal_scene_node must be 76 bytes");
_Static_assert(offsetof(struct hal_scene_node, prev_scene_node) == 0x04, "hal_scene_node.prev_scene_node at +0x04");
_Static_assert(offsetof(struct hal_scene_node, renderList) == 0x10, "hal_scene_node.renderList at +0x10");
_Static_assert(offsetof(struct hal_scene_node, localTransform) == 0x1C, "hal_scene_node.localTransform at +0x1C");
#endif

/**
 * @brief One quad face record of a shadow (face header, grid indices,
 *        texture coordinates, colour). 0x28 bytes.
 *
 * Original: shadows_RampElem.
 */
struct shadows_RampElem {
    struct hob_face_header  hdr;              /**< +0x00: face header; materialIdx (+0x0A) = HAL material. */
    int16_t                 vertexIndices[4]; /**< +0x0C: indices into the 3x3 grid. */
    int16_t                 uv[4][2];         /**< +0x14: (u, v) per corner, 4096 = 1.0. */
    struct hal_vertex_color color;            /**< +0x24: face colour; a (+0x27) = shadow alpha. */
};
_Static_assert(sizeof(struct shadows_RampElem) == 0x28, "shadows_RampElem must be 40 bytes");
_Static_assert(offsetof(struct shadows_RampElem, vertexIndices) == 0x0C, "shadows_RampElem.vertexIndices at +0x0C");
_Static_assert(offsetof(struct shadows_RampElem, uv) == 0x14, "shadows_RampElem.uv at +0x14");
_Static_assert(offsetof(struct shadows_RampElem, color) == 0x24, "shadows_RampElem.color at +0x24");

/**
 * @brief Face-chain header over the quad records of a shadow. 0x10 bytes.
 *
 * Original: shadows_RampHdr.
 */
struct shadows_RampHdr {
    struct shadows_RampHdr  *next;  /**< +0x00: next face chain (NULL). */
    struct shadows_RampHdr  *prev;  /**< +0x04: previous face chain (NULL). */
    struct shadows_RampElem *base;  /**< +0x08: first quad record. */
    int                      count; /**< +0x0C: number of quad records. */
};
_Static_assert(sizeof(struct shadows_RampHdr) == 0x10, "shadows_RampHdr must be 16 bytes");
_Static_assert(offsetof(struct shadows_RampHdr, base) == 0x08, "shadows_RampHdr.base at +0x08");

/**
 * @brief Blob-shadow instance. 0x1CC bytes, allocated by shadows_AllocState_48785B.
 *
 * Original: shadows_state.
 */
struct shadows_state {
    float                   lateralOffset;   /**< +0x00: centre offset along the pose side axis cross(axisY, axisX). */
    float                   axialOffset;     /**< +0x04: centre offset along pose axisX. */
    float                   dimX;            /**< +0x08: half-extent along the side axis. */
    float                   dimY;            /**< +0x0C: half-extent along pose axisX. */
    float                   lightSlant;      /**< +0x10: centre shift along the first light per unit of height. */
    float                   fadeHeight;      /**< +0x14: height at which the shadow has faded out. */
    float                   alphaScale;      /**< +0x18: alpha multiplier. */
    int16_t                 cooldownTicks;   /**< +0x1C: ticks until the next occlusion ray. */
    int16_t                 alphaRamp;       /**< +0x1E: signed visibility ramp, 255 = fully visible, < 0 = fading out. */
    struct hal_scene_node   node;            /**< +0x20: scene node pushed on the view's list. */
    struct hal_object       halObject;       /**< +0x6C: HAL object of the shadow mesh. */
    struct shadows_RampHdr  ramp;            /**< +0xB0: face chain over rampRecords. */
    struct shadows_RampElem rampRecords[4];  /**< +0xC0: the four quads. */
    math_vec3               gridVertices[9]; /**< +0x160: 3x3 vertex offsets from the landing point. */
};
_Static_assert(sizeof(struct shadows_state) == 0x1CC, "shadows_state must be 460 bytes");
_Static_assert(offsetof(struct shadows_state, lightSlant) == 0x10, "shadows_state.lightSlant at +0x10");
_Static_assert(offsetof(struct shadows_state, cooldownTicks) == 0x1C, "shadows_state.cooldownTicks at +0x1C");
_Static_assert(offsetof(struct shadows_state, alphaRamp) == 0x1E, "shadows_state.alphaRamp at +0x1E");
_Static_assert(offsetof(struct shadows_state, node) == 0x20, "shadows_state.node at +0x20");
_Static_assert(offsetof(struct shadows_state, halObject) == 0x6C, "shadows_state.halObject at +0x6C");
_Static_assert(offsetof(struct shadows_state, ramp) == 0xB0, "shadows_state.ramp at +0xB0");
_Static_assert(offsetof(struct shadows_state, rampRecords) == 0xC0, "shadows_state.rampRecords at +0xC0");
_Static_assert(offsetof(struct shadows_state, gridVertices) == 0x160, "shadows_state.gridVertices at +0x160");

/**
 * @brief INIT payload of the static decal object. 0x10 bytes.
 *
 * Original: shadows_SpawnArgsA.
 */
struct shadows_SpawnArgsA {
    math_pose *xform;        /**< +0x00: pose the decal is projected at (read during INIT only). */
    float      dimX;         /**< +0x04. */
    float      dimY;         /**< +0x08. */
    uint16_t   textureClass; /**< +0x0C. */
    char       pad0E[2];     /**< +0x0E. */
};
_Static_assert(sizeof(struct shadows_SpawnArgsA) == 0x10, "shadows_SpawnArgsA must be 16 bytes");
_Static_assert(offsetof(struct shadows_SpawnArgsA, textureClass) == 0x0C, "shadows_SpawnArgsA.textureClass at +0x0C");

/**
 * @brief INIT payload of the ground-anchored scorch object. 0x14 bytes.
 *
 * Original: shadows_SpawnArgsB.
 */
struct shadows_SpawnArgsB {
    float    originX;      /**< +0x00: world X. */
    float    originZ;      /**< +0x04: world Z. */
    float    dimX;         /**< +0x08. */
    float    dimY;         /**< +0x0C. */
    uint16_t textureClass; /**< +0x10. */
    char     pad12[2];     /**< +0x12. */
};
_Static_assert(sizeof(struct shadows_SpawnArgsB) == 0x14, "shadows_SpawnArgsB must be 20 bytes");
_Static_assert(offsetof(struct shadows_SpawnArgsB, textureClass) == 0x10, "shadows_SpawnArgsB.textureClass at +0x10");

/**
 * @brief message_object vars of the static decal object.
 *
 * Original: shadows_MsgVarsA.
 */
struct shadows_MsgVarsA {
    math_vec3             cachedWorldPos; /**< +0x00: projected landing point. */
    struct shadows_state *state;          /**< +0x0C. */
};
_Static_assert(sizeof(struct shadows_MsgVarsA) == 0x10, "shadows_MsgVarsA must be 16 bytes");

/**
 * @brief message_object vars of the ground-anchored scorch object.
 *
 * Original: shadows_MsgVarsB.
 */
struct shadows_MsgVarsB {
    math_vec3             cachedWorldPos; /**< +0x00: projected landing point. */
    struct shadows_state *state;          /**< +0x0C. */
    float                 fadeProgress;   /**< +0x10: 1.0 -> 0.0 over two seconds. */
};
_Static_assert(sizeof(struct shadows_MsgVarsB) == 0x14, "shadows_MsgVarsB must be 20 bytes");

/**
 * @brief Chunk header inside the pl_crafts/shadows_TM texture blob.
 *
 * Original: shadows_TextureChunkHeader.
 */
struct shadows_TextureChunkHeader {
    uint32_t            nextChunkOffset; /**< +0x00: byte distance to the next chunk (before alignment). */
    struct hal_tex_info texInfo;         /**< +0x04. */
};
_Static_assert(sizeof(struct shadows_TextureChunkHeader) == 56, "shadows_TextureChunkHeader must be 56 bytes");

#ifdef __cplusplus
}
#endif
