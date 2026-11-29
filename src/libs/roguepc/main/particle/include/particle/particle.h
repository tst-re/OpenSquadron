#pragma once

/**
 * @file particle.h
 * @brief Public API of the particle subsystem (particle.c, RoguePC\\src\\main).
 *
 * A 128-slot global particle pool driven by message-system emitter objects.
 * Each emitter is a message_object whose callback is
 * @ref particle_HandleEmitterMessage_473545; its live particles form a doubly
 * linked list of pool slots (16-bit indices, 0xFFFF = none) that is advanced
 * once per MSG_EVENT_RENDER and drawn as HAL billboard sprites through the
 * emitter's embedded scene node / HAL object.
 *
 * The simulation runs at quarter scale: particle offsets are emitter-relative
 * and the packed sprite position is pos * 256 * 4, so HAL (which reads
 * posX / 256) draws them at four times the simulated value.
 */

#include <stddef.h>
#include <stdint.h>

#include "math/types.h"
#include "hal/types.h"        /* struct hal_color_rgba */
#include "message/message.h"  /* struct message_object, enum message_event_type */

#ifdef __cplusplus
extern "C" {
#endif

struct game_mission_render_payload;

/* ------------------------------------------------------------------ */
/*  HAL layout mirrors                                                 */
/*                                                                     */
/*  hal.lib keeps these records in its private headers. The mirrors    */
/*  below carry the binary's layout and field names; the guards match  */
/*  the other module mirrors (shadows: hal_scene_node, object:         */
/*  hal_object) so a translation unit sees one definition only.        */
/* ------------------------------------------------------------------ */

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

#ifndef OBJECT_HAL_OBJECT_DEFINED
#define OBJECT_HAL_OBJECT_DEFINED 1
/**
 * @brief HAL render object (0x44 bytes) hung off a scene node's render list.
 *
 * Original: hal_object.
 */
struct hal_object
{
    struct hal_object *next;           /**< +0x00. */
    struct hal_object *prev;           /**< +0x04: chain back-link. */
    struct hal_object *indirectObject; /**< +0x08. */
    unsigned int       flags;          /**< +0x0C. */
    struct hal_light_node *lightList;  /**< +0x10. */
    int                vertexCount;    /**< +0x14. */
    int                normalCount;    /**< +0x18. */
    float              distance;       /**< +0x1C. */
    void              *meshGroupList;  /**< +0x20: mesh groups, or the sprite list of a sprite object. */
    void              *vertexBuffer;   /**< +0x24. */
    void              *normalBuffer;   /**< +0x28. */
    unsigned int       cacheFlags;     /**< +0x2C. */
    int                frameId;        /**< +0x30. */
    void              *solidCmdList;   /**< +0x34. */
    void              *transCmdList;   /**< +0x38. */
    void              *cachedBlocks;   /**< +0x3C. */
    void              *cachedDrawList; /**< +0x40. */
};
_Static_assert(sizeof(struct hal_object) == 68, "hal_object must be 68 bytes");
#endif

#ifndef HAL_SCENE_NODE_DEFINED
#define HAL_SCENE_NODE_DEFINED 1
/**
 * @brief Scene-graph node: sibling links, child list, render list and
 *        local transform. 0x4C bytes.
 *
 * Original: hal_scene_node.
 */
struct hal_scene_node
{
    struct hal_scene_node  *nextSibling;     /**< +0x00: next node in the list. */
    struct hal_scene_node **prev_scene_node; /**< +0x04: address of the link that points at this node. */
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

_Static_assert(offsetof(struct hal_object, meshGroupList) == 0x20, "hal_object.meshGroupList @ +0x20");

/* ------------------------------------------------------------------ */
/*  Particle records (layout-faithful with the binary)                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Emitter / particle behaviour flags (16 bit).
 *
 * Original: particle_emitter_flags. Bit 0x4 is copied into every particle
 * but never read.
 */
typedef uint16_t particle_emitter_flags;

enum particle_emitter_flag_bits
{
    PARTICLE_FLAG_TRANSLUCENT       = 0x1,  /**< Sprite gets HAL_SPRITE_TRANSLUCENT. */
    PARTICLE_FLAG_TRACK_TARGET_AXES = 0x2,  /**< Re-aim axisX/axisSide to the bound target pose. */
    PARTICLE_FLAG_RANDOM_UV_FLIP    = 0x8,  /**< Random HAL UV rotate/flip bits (rand() & 0x1C00). */
    PARTICLE_FLAG_HOLD_LAST_FRAME   = 0x10, /**< Sprite animation clamps on the last frame. */
    PARTICLE_FLAG_FIXED_FRAME_RATE  = 0x20, /**< With 0x10: use init.spriteFrameRate. */
    PARTICLE_FLAG_CHILD_OBJECTS     = 0x40, /**< Each particle is a message object running init.childHandler. */
    PARTICLE_FLAG_CHILD_FLAGWORD_2  = 0x80  /**< Child objects use flag word 2 instead of 1. */
};

/**
 * @brief Colour-palette entry (part_pal), 4 bytes, copied as a dword into
 *        hal_sprite_node.color.
 *
 * Original: particle_color.
 */
typedef struct particle_color
{
    uint8_t r; /**< +0x0. */
    uint8_t g; /**< +0x1. */
    uint8_t b; /**< +0x2. */
    uint8_t a; /**< +0x3. */
} particle_color;
_Static_assert(sizeof(particle_color) == 4, "particle_color must be 4 bytes");
_Static_assert(offsetof(particle_color, r) == 0, "particle_color.r @ +0x0");
_Static_assert(offsetof(particle_color, g) == 1, "particle_color.g @ +0x1");
_Static_assert(offsetof(particle_color, b) == 2, "particle_color.b @ +0x2");
_Static_assert(offsetof(particle_color, a) == 3, "particle_color.a @ +0x3");

/**
 * @brief Force applied to an emitter's particles (0x24 bytes).
 *
 * isLocal == 0: uniform acceleration (accel * dt). isLocal != 0: local
 * attractor; inside radiusSq the particle gets
 * falloff = (1 - d^2 / radiusSq) * dt,
 * dv += (center - p) * pullStrength * falloff / d and dv += accel * falloff.
 *
 * Original: particle_action_block.
 */
typedef struct particle_action_block
{
    math_vec3 center;       /**< +0x00: attractor centre (world). */
    math_vec3 accel;        /**< +0x0C: acceleration. */
    float     radiusSq;     /**< +0x18: squared radius of a local block. */
    float     pullStrength; /**< +0x1C: pull toward the centre. */
    uint8_t   isLocal;      /**< +0x20: 0 = uniform, else local attractor. */
    uint8_t   _pad21[3];    /**< +0x21. */
} particle_action_block;
_Static_assert(sizeof(particle_action_block) == 0x24, "particle_action_block must be 0x24 bytes");
_Static_assert(offsetof(particle_action_block, center) == 0x00, "particle_action_block.center @ +0x00");
_Static_assert(offsetof(particle_action_block, accel) == 0x0C, "particle_action_block.accel @ +0x0C");
_Static_assert(offsetof(particle_action_block, radiusSq) == 0x18, "particle_action_block.radiusSq @ +0x18");
_Static_assert(offsetof(particle_action_block, pullStrength) == 0x1C, "particle_action_block.pullStrength @ +0x1C");
_Static_assert(offsetof(particle_action_block, isLocal) == 0x20, "particle_action_block.isLocal @ +0x20");
_Static_assert(offsetof(particle_action_block, _pad21) == 0x21, "particle_action_block._pad21 @ +0x21");

/**
 * @brief Pool slot of one particle (0x6C bytes).
 *
 * In child mode (PARTICLE_FLAG_CHILD_OBJECTS) spriteFrameEnd holds the child
 * message id, spriteFramePos the subscription handle, and the float lifetime
 * is written over +0x28..+0x2B (never read back); the sprite part is unused.
 *
 * Original: particle_slot.
 */
typedef struct particle_slot
{
    uint16_t               linkPrev;          /**< +0x00: previous slot index (0xFFFF = none). */
    uint16_t               linkNext;          /**< +0x02: next slot index (0xFFFF = none). */
    math_vec3              pos;               /**< +0x04: emitter-relative position, quarter scale. */
    math_vec3              vel;               /**< +0x10: velocity, quarter scale. */
    float                  lifetime;          /**< +0x1C: seconds left. */
    particle_emitter_flags flags;             /**< +0x20: copy of init.flags. */
    int16_t                _pad22;            /**< +0x22. */
    uint16_t               spriteFrameEnd;    /**< +0x24: frame count << 8 (child mode: child message id). */
    uint16_t               spriteFramePos;    /**< +0x26: 8.8 cursor (child mode: subscription handle). */
    uint16_t               spriteFrameRate;   /**< +0x28: 8.8 frames per second. */
    uint16_t               colorFrameEnd;     /**< +0x2A: colour frame count << 8. */
    uint16_t               colorFramePos;     /**< +0x2C: 8.8 cursor. */
    uint16_t               colorFrameRate;    /**< +0x2E: 8.8 frames per second. */
    int16_t                sizeRate;          /**< +0x30: size change, 1/256 units per second. */
    int16_t                _pad32;            /**< +0x32. */
    struct hal_sprite_node sprite;            /**< +0x34: HAL sprite record. */
    uint16_t              *spriteFrameArray;  /**< +0x64: material index per sprite frame. */
    particle_color        *colorPaletteArray; /**< +0x68: colour per colour frame. */
} particle_slot;
_Static_assert(sizeof(particle_slot) == 0x6C, "particle_slot must be 0x6C bytes (0x3600 / 128)");
_Static_assert(offsetof(particle_slot, linkNext) == 0x02, "particle_slot.linkNext @ +0x02");
_Static_assert(offsetof(particle_slot, pos) == 0x04, "particle_slot.pos @ +0x04");
_Static_assert(offsetof(particle_slot, vel) == 0x10, "particle_slot.vel @ +0x10");
_Static_assert(offsetof(particle_slot, lifetime) == 0x1C, "particle_slot.lifetime @ +0x1C");
_Static_assert(offsetof(particle_slot, flags) == 0x20, "particle_slot.flags @ +0x20");
_Static_assert(offsetof(particle_slot, _pad22) == 0x22, "particle_slot._pad22 @ +0x22");
_Static_assert(offsetof(particle_slot, spriteFrameEnd) == 0x24, "particle_slot.spriteFrameEnd @ +0x24");
_Static_assert(offsetof(particle_slot, spriteFramePos) == 0x26, "particle_slot.spriteFramePos @ +0x26");
_Static_assert(offsetof(particle_slot, spriteFrameRate) == 0x28, "particle_slot.spriteFrameRate @ +0x28");
_Static_assert(offsetof(particle_slot, colorFrameEnd) == 0x2A, "particle_slot.colorFrameEnd @ +0x2A");
_Static_assert(offsetof(particle_slot, colorFramePos) == 0x2C, "particle_slot.colorFramePos @ +0x2C");
_Static_assert(offsetof(particle_slot, colorFrameRate) == 0x2E, "particle_slot.colorFrameRate @ +0x2E");
_Static_assert(offsetof(particle_slot, sizeRate) == 0x30, "particle_slot.sizeRate @ +0x30");
_Static_assert(offsetof(particle_slot, _pad32) == 0x32, "particle_slot._pad32 @ +0x32");
_Static_assert(offsetof(particle_slot, sprite) == 0x34, "particle_slot.sprite @ +0x34");
_Static_assert(offsetof(particle_slot, spriteFrameArray) == 0x64, "particle_slot.spriteFrameArray @ +0x64");
_Static_assert(offsetof(particle_slot, colorPaletteArray) == 0x68, "particle_slot.colorPaletteArray @ +0x68");

/**
 * @brief Emitter configuration (0x80 bytes).
 *
 * Default-filled by @ref particle_SetupForSpawn_474B52, customised by the
 * caller and copied verbatim into the emitter's vars by MSG_EVENT_INIT.
 *
 * Original: particle_emitter_init.
 */
typedef struct particle_emitter_init
{
    float                  visRadius;            /**< +0x00: frustum-test radius. */
    math_vec3              pos;                  /**< +0x04: emitter position (world). */
    math_vec3              baseVel;              /**< +0x10: particle velocity before spread. */
    float                  velRandomness;        /**< +0x1C: speed scale 1 +- velRandomness/2. */
    math_vec3              axisX;                /**< +0x20: forward axis. */
    math_vec3              axisSide;             /**< +0x2C: cross(forward, up). */
    float                  spawnDiscRadius;      /**< +0x38: radial spawn scatter. */
    int16_t                axisXSpreadDeg;       /**< +0x3C: spread about axisX (degrees). */
    int16_t                axisSideSpreadDeg;    /**< +0x3E: spread about axisSide (degrees). */
    float                  spawnRate;            /**< +0x40: particles per second. */
    float                  spawnRateRandom;      /**< +0x44: extra rate, up to this value. */
    float                  spawnRateDecay;       /**< +0x48: rate decrease per second. */
    float                  particleLifetime;     /**< +0x4C: seconds. */
    float                  particleLifetimeRand; /**< +0x50: extra lifetime, up to this value. */
    float                  drag;                 /**< +0x54: fraction removed from each frame's displacement. */
    float                  reserved58;           /**< +0x58: written, never read. */
    float                  reserved5C;           /**< +0x5C: written, never read. */
    int (__cdecl *childHandler)(struct message_object *self,
                                enum message_event_type eventType,
                                void *data);     /**< +0x60: child-object handler. */
    uint16_t              *spriteFrameArray;     /**< +0x64: material index per sprite frame. */
    particle_color        *colorPaletteArray;    /**< +0x68: colour animation palette. */
    uint8_t                spriteFrameCount;     /**< +0x6C. */
    uint8_t                colorAnimFrameCount;  /**< +0x6D. */
    uint16_t               spriteFrameRate;      /**< +0x6E: 8.8 frames per second (fixed rate). */
    uint16_t               baseSize;             /**< +0x70: 8.8 start size. */
    uint16_t               endSize;              /**< +0x72: 8.8 end size (0 = constant). */
    uint16_t               particleCountdown;    /**< +0x74: particles left before burn-out (0 = unlimited). */
    int16_t                _pad76;               /**< +0x76. */
    unsigned int           halObjectFlags;       /**< +0x78: HAL object flags (| 0x40000000). */
    particle_emitter_flags flags;                /**< +0x7C. */
    int16_t                _pad7E;               /**< +0x7E. */
} particle_emitter_init;
_Static_assert(sizeof(particle_emitter_init) == 0x80, "particle_emitter_init must be 0x80 bytes");
_Static_assert(offsetof(particle_emitter_init, pos) == 0x04, "particle_emitter_init.pos @ +0x04");
_Static_assert(offsetof(particle_emitter_init, baseVel) == 0x10, "particle_emitter_init.baseVel @ +0x10");
_Static_assert(offsetof(particle_emitter_init, velRandomness) == 0x1C, "particle_emitter_init.velRandomness @ +0x1C");
_Static_assert(offsetof(particle_emitter_init, axisX) == 0x20, "particle_emitter_init.axisX @ +0x20");
_Static_assert(offsetof(particle_emitter_init, axisSide) == 0x2C, "particle_emitter_init.axisSide @ +0x2C");
_Static_assert(offsetof(particle_emitter_init, spawnDiscRadius) == 0x38, "particle_emitter_init.spawnDiscRadius @ +0x38");
_Static_assert(offsetof(particle_emitter_init, axisXSpreadDeg) == 0x3C, "particle_emitter_init.axisXSpreadDeg @ +0x3C");
_Static_assert(offsetof(particle_emitter_init, axisSideSpreadDeg) == 0x3E, "particle_emitter_init.axisSideSpreadDeg @ +0x3E");
_Static_assert(offsetof(particle_emitter_init, spawnRate) == 0x40, "particle_emitter_init.spawnRate @ +0x40");
_Static_assert(offsetof(particle_emitter_init, spawnRateDecay) == 0x48, "particle_emitter_init.spawnRateDecay @ +0x48");
_Static_assert(offsetof(particle_emitter_init, particleLifetime) == 0x4C, "particle_emitter_init.particleLifetime @ +0x4C");
_Static_assert(offsetof(particle_emitter_init, particleLifetimeRand) == 0x50, "particle_emitter_init.particleLifetimeRand @ +0x50");
_Static_assert(offsetof(particle_emitter_init, drag) == 0x54, "particle_emitter_init.drag @ +0x54");
_Static_assert(offsetof(particle_emitter_init, reserved58) == 0x58, "particle_emitter_init.reserved58 @ +0x58");
_Static_assert(offsetof(particle_emitter_init, reserved5C) == 0x5C, "particle_emitter_init.reserved5C @ +0x5C");
_Static_assert(offsetof(particle_emitter_init, childHandler) == 0x60, "particle_emitter_init.childHandler @ +0x60");
_Static_assert(offsetof(particle_emitter_init, spriteFrameArray) == 0x64, "particle_emitter_init.spriteFrameArray @ +0x64");
_Static_assert(offsetof(particle_emitter_init, colorPaletteArray) == 0x68, "particle_emitter_init.colorPaletteArray @ +0x68");
_Static_assert(offsetof(particle_emitter_init, spriteFrameCount) == 0x6C, "particle_emitter_init.spriteFrameCount @ +0x6C");
_Static_assert(offsetof(particle_emitter_init, colorAnimFrameCount) == 0x6D, "particle_emitter_init.colorAnimFrameCount @ +0x6D");
_Static_assert(offsetof(particle_emitter_init, spriteFrameRate) == 0x6E, "particle_emitter_init.spriteFrameRate @ +0x6E");
_Static_assert(offsetof(particle_emitter_init, baseSize) == 0x70, "particle_emitter_init.baseSize @ +0x70");
_Static_assert(offsetof(particle_emitter_init, endSize) == 0x72, "particle_emitter_init.endSize @ +0x72");
_Static_assert(offsetof(particle_emitter_init, particleCountdown) == 0x74, "particle_emitter_init.particleCountdown @ +0x74");
_Static_assert(offsetof(particle_emitter_init, _pad76) == 0x76, "particle_emitter_init._pad76 @ +0x76");
_Static_assert(offsetof(particle_emitter_init, halObjectFlags) == 0x78, "particle_emitter_init.halObjectFlags @ +0x78");
_Static_assert(offsetof(particle_emitter_init, flags) == 0x7C, "particle_emitter_init.flags @ +0x7C");
_Static_assert(offsetof(particle_emitter_init, _pad7E) == 0x7E, "particle_emitter_init._pad7E @ +0x7E");

/**
 * @brief Per-emitter runtime state (message_object::vars), 0x14C bytes.
 *
 * Original: particle_emitter_vars.
 */
typedef struct particle_emitter_vars
{
    particle_emitter_init        init;               /**< +0x000: copy of the spawn configuration. */
    struct hal_scene_node        sceneNode;          /**< +0x080: node linked into the camera's visibility list. */
    struct hal_object            halObject;          /**< +0x0CC: render list of sceneNode; meshGroupList = sprite list. */
    float                        spawnAccum;         /**< +0x110: particles due (fractional). */
    float                        elapsedTime;        /**< +0x114: seconds since the last render. */
    uint16_t                     particleListHead;   /**< +0x118: first live slot (0xFFFF = none). */
    int16_t                      _pad11A;            /**< +0x11A. */
    particle_action_block       *actionList[3];      /**< +0x11C: two action blocks + NULL terminator. */
    uint16_t                     targetSubId;        /**< +0x128: target subscription (0xFFFF = none). */
    int16_t                      _pad12A;            /**< +0x12A. */
    math_vec3                    targetOffset;       /**< +0x12C: offset in the target's frame. */
    math_vec3                    velocityFromTarget; /**< +0x138: target velocity * velocityScale. */
    float                        velocityScale;      /**< +0x144. */
    uint8_t                      burnoutFlag;        /**< +0x148: no more spawning; destroy when empty. */
    uint8_t                      _pad149[3];         /**< +0x149. */
} particle_emitter_vars;
_Static_assert(sizeof(particle_emitter_vars) == 0x14C, "particle_emitter_vars must be 0x14C bytes");
_Static_assert(offsetof(particle_emitter_vars, sceneNode) == 0x80, "particle_emitter_vars.sceneNode @ +0x80");
_Static_assert(offsetof(particle_emitter_vars, sceneNode.localTransform) == 0x9C, "particle_emitter_vars.sceneNode.localTransform @ +0x9C");
_Static_assert(offsetof(particle_emitter_vars, halObject) == 0xCC, "particle_emitter_vars.halObject @ +0xCC");
_Static_assert(offsetof(particle_emitter_vars, halObject.flags) == 0xD8, "particle_emitter_vars.halObject.flags @ +0xD8");
_Static_assert(offsetof(particle_emitter_vars, halObject.meshGroupList) == 0xEC, "particle_emitter_vars.halObject.meshGroupList @ +0xEC");
_Static_assert(offsetof(particle_emitter_vars, spawnAccum) == 0x110, "particle_emitter_vars.spawnAccum @ +0x110");
_Static_assert(offsetof(particle_emitter_vars, elapsedTime) == 0x114, "particle_emitter_vars.elapsedTime @ +0x114");
_Static_assert(offsetof(particle_emitter_vars, particleListHead) == 0x118, "particle_emitter_vars.particleListHead @ +0x118");
_Static_assert(offsetof(particle_emitter_vars, _pad11A) == 0x11A, "particle_emitter_vars._pad11A @ +0x11A");
_Static_assert(offsetof(particle_emitter_vars, actionList) == 0x11C, "particle_emitter_vars.actionList @ +0x11C");
_Static_assert(offsetof(particle_emitter_vars, targetSubId) == 0x128, "particle_emitter_vars.targetSubId @ +0x128");
_Static_assert(offsetof(particle_emitter_vars, _pad12A) == 0x12A, "particle_emitter_vars._pad12A @ +0x12A");
_Static_assert(offsetof(particle_emitter_vars, targetOffset) == 0x12C, "particle_emitter_vars.targetOffset @ +0x12C");
_Static_assert(offsetof(particle_emitter_vars, velocityFromTarget) == 0x138, "particle_emitter_vars.velocityFromTarget @ +0x138");
_Static_assert(offsetof(particle_emitter_vars, velocityScale) == 0x144, "particle_emitter_vars.velocityScale @ +0x144");
_Static_assert(offsetof(particle_emitter_vars, burnoutFlag) == 0x148, "particle_emitter_vars.burnoutFlag @ +0x148");
_Static_assert(offsetof(particle_emitter_vars, _pad149) == 0x149, "particle_emitter_vars._pad149 @ +0x149");

/**
 * @brief Payload a child object receives: MSG_EVENT_INIT (dt 0,
 *        renderPayload NULL) and MSG_EVENT_RENDER (every tick). 0x10 bytes.
 *
 * Original: particle_child_payload.
 */
typedef struct particle_child_payload
{
    particle_emitter_vars              *emitter;       /**< +0x0: owning emitter. */
    particle_slot                      *slot;          /**< +0x4: the particle. */
    float                               dt;            /**< +0x8: tick time in seconds. */
    struct game_mission_render_payload *renderPayload; /**< +0xC: emitter's MSG_EVENT_RENDER payload. */
} particle_child_payload;
_Static_assert(sizeof(particle_child_payload) == 0x10, "particle_child_payload must be 0x10 bytes");
_Static_assert(offsetof(particle_child_payload, slot) == 0x4, "particle_child_payload.slot @ +0x4");
_Static_assert(offsetof(particle_child_payload, dt) == 0x8, "particle_child_payload.dt @ +0x8");
_Static_assert(offsetof(particle_child_payload, renderPayload) == 0xC, "particle_child_payload.renderPayload @ +0xC");

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

extern uint16_t              particle_FreeListHead_64B770;   /**< Free-list head slot index. */
extern particle_action_block particle_TestAttractor_64B778;  /**< Filled by SpawnTestEmitter, never bound. */
extern particle_slot        *particle_Pool_64B79C;           /**< 128-slot pool. */
extern uint16_t             *particle_MaterialList_704CC4;   /**< part_spr materials, 0xFFFF terminated. */
extern particle_color       *particle_ColorPalette_704CC8;   /**< part_pal, 256 entries. */

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate the particle slot pool and load the sprite materials and colour palette.
 * @details Allocates 128 particle_slot records (0x6C bytes each, 0x3600 total) and threads them into a
 *          doubly linked free list by 16-bit slot index (slot 0 has linkPrev 0xFFFF, slot 127 has
 *          linkNext 0xFFFF), head = slot 0. Loads "part_spr" as a 0xFFFF-terminated list of HAL
 *          materials (result not checked) and "part_pal" as raw data: 256 particle_color entries. The
 *          alpha of entries 0..127 is then taken from the red byte of entries 128..255. The pool memory
 *          is not cleared.
 *          Asserts "particle_pool != NULL" (line 72) and "particle_colors != NULL" (line 88).
 *
 * Original: particle.c
 */
void __cdecl particle_Init_4731E0(void);
/**
 * @brief Release the particle pool, the material list and the colour palette.
 * @details Frees exactly the three blocks allocated by particle_Init_4731E0. The globals keep their
 *          (now dangling) values, live emitters and particles are not touched, and the HAL materials
 *          created for the sprite list are not destroyed.
 */
void __cdecl particle_Cleanup_47331C(void);
/**
 * @brief Create a particle emitter as a message object.
 * @param initData Emitter configuration (0x80 bytes).
 * @return Message object id of the emitter.
 * @details Calls message_NewObject with particle_HandleEmitterMessage_473545 as handler, flag word
 *          MSG_OMEM_SKIP and priority 0xF. initData is the MSG_EVENT_INIT payload; its 0x80 bytes are
 *          copied into a freshly allocated particle_emitter_vars and the caller's block is not
 *          retained.
 */
uint16_t __cdecl particle_SpawnEmitter_473344(particle_emitter_init *initData);
/**
 * @brief Destroy an emitter by message object id.
 * @param emitterId Message object id returned by particle_SpawnEmitter_473344.
 * @details Forwards to message_DestroyObject; the handler's MSG_EVENT_DESTROY releases the target
 *          subscription and returns the emitter's particles to the pool.
 */
void __cdecl particle_KillEmitter_473369(uint16_t emitterId);
/**
 * @brief Append an action block to the emitter's action list.
 * @param emitterId Emitter message object id.
 * @param action Action block to append; stored by pointer, not copied.
 * @details Fetches the emitter's vars with MSG_EVENT_PRIVATE and stores the block in the first empty
 *          entry of actionList[0..1]; the entry after it is zeroed (for entry 1 this is actionList[2],
 *          the NULL terminator). With both entries used the call does nothing. Does nothing for
 *          emitterId 0xFFFF or when the id does not resolve to an object.
 */
void __cdecl particle_BindAction_47337B(uint16_t emitterId, particle_action_block *action);
/**
 * @brief Make an emitter follow a message object.
 * @param emitterId Emitter message object id.
 * @param targetId Message object id to follow.
 * @param targetOffset Offset in the target's frame, or NULL to keep the current one.
 * @param velocityScale Scale of the target velocity added to new particles.
 * @details Fetches the emitter's vars with MSG_EVENT_PRIVATE. Subscribes the emitter to targetId unless
 *          a subscription already exists (targetSubId != 0xFFFF), copies targetOffset into
 *          vars->targetOffset when non-NULL and stores velocityScale (multiplier of the target-derived
 *          particle velocity). Does nothing if either id is 0xFFFF or the emitter does not resolve to
 *          an object.
 */
void __cdecl particle_BindTarget_473404(uint16_t emitterId, uint16_t targetId,
                                        math_vec3 *targetOffset, float velocityScale);
/**
 * @brief Set the emitter's position.
 * @param emitterId Emitter message object id.
 * @param worldPos New position.
 * @details Fetches the emitter's vars with MSG_EVENT_PRIVATE and copies worldPos into vars->init.pos.
 *          Does nothing for emitterId 0xFFFF or when the id does not resolve to an object. worldPos
 *          must be non-NULL.
 */
void __cdecl particle_SetEmitterPos_4734B1(uint16_t emitterId, math_vec3 *worldPos);
/**
 * @brief Return the vars block of an emitter, or NULL.
 * @param emitterId Emitter message object id.
 * @return Emitter vars, or NULL.
 */
particle_emitter_vars *__cdecl particle_GetEmitterVars_473504(uint16_t emitterId);
/**
 * @brief Message handler of a particle emitter object.
 * @param self Emitter message object.
 * @param eventType Event id (compared as 16 bit).
 * @param data Per-event payload, see above.
 * @return 1 for every event.
 *
 * Original: particle.c
 */
int __cdecl particle_HandleEmitterMessage_473545(struct message_object *self,
                                                 enum message_event_type eventType,
                                                 void *data);
/**
 * @brief Take one slot from the global particle pool, randomise it and link it into an emitter's
 *        particle list.
 * @param emitterVars Emitter state; init holds the spawn parameters.
 * @param baseVel Velocity added to every particle. Only the x add is guarded by a NULL test; y and z
 *       are read unconditionally.
 * @param liveListHead Head index of the emitter's particle list (NULL = do not link).
 * @param spawnPos Spawn position, emitter-relative.
 * @return Pool index of the new slot, or 0xFFFF when the pool is exhausted or (child mode) fewer than 4
 *         message objects are free.
 *
 * Original: particle.c
 */
uint16_t __cdecl particle_SpawnSlot_473CA7(particle_emitter_vars *emitterVars, math_vec3 *baseVel,
                                           uint16_t *liveListHead, math_vec3 *spawnPos);
/**
 * @brief Advance every particle of an emitter by dt and build its sprite render list.
 * @param emitterVars Emitter state (particle list, action blocks, init.drag).
 * @param dt Elapsed time in seconds (10000 flushes every particle).
 * @param worldDelta Displacement added to every surviving particle.
 * @param renderListHead Head of the per-frame sprite list (NULL = do not link).
 * @param renderPayload MSG_EVENT_RENDER payload of the emitter, forwarded to child objects.
 *
 * Original: particle.c
 */
void __cdecl particle_TickList_4742CB(particle_emitter_vars *emitterVars, float dt,
                                      math_vec3 *worldDelta,
                                      struct hal_sprite_node **renderListHead,
                                      struct game_mission_render_payload *renderPayload);
/**
 * @brief Fill a particle_emitter_init with default values before a spawn.
 * @param blob Init block to fill.
 * @param baseXform Source pose, or NULL for the default axes.
 * @param reserved Not read; every caller passes 0.
 * @details With a pose: pos = pose position, axisX = pose axisX (forward), axisSide = cross(pose axisX,
 *          pose axisY). Without a pose: axisX = (0,0,1), axisSide = (1,0,0) and pos is left as it was.
 *          Defaults: visRadius 5, no base velocity, no randomness or spread, spawnRate 10/s, lifetime 2
 *          s, drag 0, reserved58 1.0, reserved5C 0.7, sprite frames = particle_MaterialList_704CC4 (0
 *          frames), no colour palette, baseSize 12 (8.8), endSize 0, no particle countdown, flags
 *          PARTICLE_FLAG_TRANSLUCENT, HAL object flags 0. childHandler and spriteFrameRate are not
 *          written.
 */
void __cdecl particle_SetupForSpawn_474B52(particle_emitter_init *blob, math_pose *baseXform,
                                           int reserved);
/**
 * @brief Spawn a test particle emitter at an object and bind it to the player craft.
 * @param objectId Message object whose pose is the spawn point; nothing happens if it has no pose.
 */
void __cdecl particle_SpawnTestEmitter_474CD7(uint16_t objectId);

#ifdef __cplusplus
}
#endif
