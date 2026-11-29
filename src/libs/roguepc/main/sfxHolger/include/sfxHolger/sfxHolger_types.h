#pragma once

/**
 * @file sfxHolger_types.h
 * @brief Public record types of sfxHolger.lib shared with its callers.
 *
 * @c sfxHolger_glow_anim is embedded by value in the per-object state of the
 * modules that bind craft glows (cutscene, the SWE object drivers), so its
 * layout is published here.
 *
 * Original source file: sfxHolger.c (binary).
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"        /* struct hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* hal_sprite_node: the same guarded definition as particle/particle.h, so
 * includers of this header need no particle include path. */
#ifndef HAL_SPRITE_NODE_DEFINED
#define HAL_SPRITE_NODE_DEFINED 1
/**
 * @brief HAL billboard sprite record (0x30 bytes), linked into the sprite
 *        list of a HAL object (hal_object.meshGroupList).
 *
 * Original: hal_sprite_node.
 */
struct hal_sprite_node
{
    struct hal_sprite_node *next;        /**< +0x00: next sprite of the list. */
    struct hal_sprite_node *prev;        /**< +0x04: previous sprite (NULL on the head). */
    int16_t                 posX;        /**< +0x08: object-relative position, 8.8 fixed. */
    int16_t                 posY;        /**< +0x0A. */
    int16_t                 posZ;        /**< +0x0C. */
    int16_t                 _pad0E;      /**< +0x0E. */
    uint16_t                flags;       /**< +0x10: hal_sprite_flags. */
    uint16_t                materialIdx; /**< +0x12: HAL material index. */
    int16_t                 axisX;       /**< +0x14. */
    int16_t                 axisY;       /**< +0x16. */
    int16_t                 axisZ;       /**< +0x18. */
    int16_t                 _pad1A;      /**< +0x1A. */
    float                   angle;       /**< +0x1C. */
    float                   width;       /**< +0x20. */
    float                   height;      /**< +0x24. */
    uint16_t                anchorX;     /**< +0x28. */
    uint16_t                anchorY;     /**< +0x2A. */
    struct hal_color_rgba   color;       /**< +0x2C: vertex colour (HAL_SPRITE_VERTEX_COLOR). */
};
_Static_assert(sizeof(struct hal_sprite_node) == 0x30, "hal_sprite_node must be 48 bytes");
_Static_assert(offsetof(struct hal_sprite_node, prev) == 0x04, "hal_sprite_node.prev @ +0x04");
_Static_assert(offsetof(struct hal_sprite_node, posX) == 0x08, "hal_sprite_node.posX @ +0x08");
_Static_assert(offsetof(struct hal_sprite_node, posZ) == 0x0C, "hal_sprite_node.posZ @ +0x0C");
_Static_assert(offsetof(struct hal_sprite_node, flags) == 0x10, "hal_sprite_node.flags @ +0x10");
_Static_assert(offsetof(struct hal_sprite_node, materialIdx) == 0x12, "hal_sprite_node.materialIdx @ +0x12");
_Static_assert(offsetof(struct hal_sprite_node, axisX) == 0x14, "hal_sprite_node.axisX @ +0x14");
_Static_assert(offsetof(struct hal_sprite_node, angle) == 0x1C, "hal_sprite_node.angle @ +0x1C");
_Static_assert(offsetof(struct hal_sprite_node, width) == 0x20, "hal_sprite_node.width @ +0x20");
_Static_assert(offsetof(struct hal_sprite_node, height) == 0x24, "hal_sprite_node.height @ +0x24");
_Static_assert(offsetof(struct hal_sprite_node, anchorX) == 0x28, "hal_sprite_node.anchorX @ +0x28");
_Static_assert(offsetof(struct hal_sprite_node, color) == 0x2C, "hal_sprite_node.color @ +0x2C");
#endif

/**
 * @brief Glow-anchor animation sub-state (56 B).
 *
 * Bound to a model's glow anchors by sfxHolger_BindCraftGlows_4815A1, ticked
 * by sfxHolger_TickGlowAnchor_481C4E and drawn by
 * sfxHolger_RenderGlowAnchor_481D18. Bytes +0x08..+0x37 are the HAL billboard
 * sprite the entry queues for rendering.
 *
 * When @c typeAndFlags has bit 0x80 set the entry is a multi-head root:
 * @c sprite.next then holds a pointer to a 12-element
 * @c sfxHolger_glow_anim array (0x2A0 bytes) and @c anchorIdx counts the
 * used elements.
 *
 * Original: sfxHolger_glow_anim.
 */
struct sfxHolger_glow_anim
{
    uint8_t  typeAndFlags;               /**< +0x00: bits 0..4 glow type, 0x40 bright facing bias, 0x80 multi-head, 0xFF unbound. */
    uint8_t  phase;                      /**< +0x01: blink phase 0..3. */
    int16_t  phaseFrac;                  /**< +0x02: progress within the phase (signed). */
    uint8_t  anchorIdx;                  /**< +0x04: anchor-table index (leaf) or used sub-entry count (multi-head root). */
    uint8_t  itemIdx;                    /**< +0x05: item index inside the anchor. */
    uint8_t  glowCacheIdx;               /**< +0x06: anchor-frame cache slot, 0 = none. */
    uint8_t  pad07;                      /**< +0x07. */
    struct hal_sprite_node sprite;       /**< +0x08: queued billboard sprite; sprite.next doubles as the sub-array pointer of a multi-head root. */
};
_Static_assert(sizeof(struct sfxHolger_glow_anim) == 56, "sfxHolger_glow_anim must be 56 bytes");
_Static_assert(offsetof(struct sfxHolger_glow_anim, phase) == 0x01, "sfxHolger_glow_anim.phase @ +0x01");
_Static_assert(offsetof(struct sfxHolger_glow_anim, phaseFrac) == 0x02, "sfxHolger_glow_anim.phaseFrac @ +0x02");
_Static_assert(offsetof(struct sfxHolger_glow_anim, anchorIdx) == 0x04, "sfxHolger_glow_anim.anchorIdx @ +0x04");
_Static_assert(offsetof(struct sfxHolger_glow_anim, itemIdx) == 0x05, "sfxHolger_glow_anim.itemIdx @ +0x05");
_Static_assert(offsetof(struct sfxHolger_glow_anim, glowCacheIdx) == 0x06, "sfxHolger_glow_anim.glowCacheIdx @ +0x06");
_Static_assert(offsetof(struct sfxHolger_glow_anim, pad07) == 0x07, "sfxHolger_glow_anim.pad07 @ +0x07");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite) == 0x08, "sfxHolger_glow_anim.sprite @ +0x08");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.posX) == 0x10, "sfxHolger_glow_anim.sprite.posX @ +0x10");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.flags) == 0x18, "sfxHolger_glow_anim.sprite.flags @ +0x18");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.materialIdx) == 0x1A, "sfxHolger_glow_anim.sprite.materialIdx @ +0x1A");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.angle) == 0x24, "sfxHolger_glow_anim.sprite.angle @ +0x24");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.width) == 0x28, "sfxHolger_glow_anim.sprite.width @ +0x28");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.height) == 0x2C, "sfxHolger_glow_anim.sprite.height @ +0x2C");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.anchorX) == 0x30, "sfxHolger_glow_anim.sprite.anchorX @ +0x30");
_Static_assert(offsetof(struct sfxHolger_glow_anim, sprite.color) == 0x34, "sfxHolger_glow_anim.sprite.color @ +0x34");

#ifdef __cplusplus
}
#endif
