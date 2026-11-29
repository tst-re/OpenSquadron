#pragma once

/**
 * @file hal_command_internal.h
 * @brief Internal declarations shared across the command-buffer TUs
 *        (alloc / buckets / emit / build).
 *
 * Contains the private struct layouts, the little-endian byte/word/dword
 * accessors, the layout guards on the bucket-sort globals and the assert
 * macro. _assert reports and returns, so the code after it is behaviour.
 */

#include <stdint.h>

#include "hal/command.h"
#include "gsys/log.h"       /* gsys_ReportAssert */
#include "hal/lighting.h"   /* hal_light_node */
#include "hal/view.h"       /* hal_scene_view */
#include "hal/types.h"
#include "math/matrix.h"
#include "math/types.h"
#include "math/vec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Byte / word / dword accessors                                      */
/* ------------------------------------------------------------------ */

/* Little-endian offset accessors, usable as rvalues and lvalues. */

#define HAL_LOBYTE(v)  (*((uint8_t  *)&(v) + 0))
#define HAL_BYTE1(v)   (*((uint8_t  *)&(v) + 1))
#define HAL_BYTE2(v)   (*((uint8_t  *)&(v) + 2))
#define HAL_HIBYTE(v)  (*((uint8_t  *)&(v) + 3))
#define HAL_LOWORD(v)  (*((uint16_t *)&(v) + 0))
#define HAL_HIWORD(v)  (*((uint16_t *)&(v) + 1))
#define HAL_LODWORD(v) (*((uint32_t *)&(v) + 0))
#define HAL_HIDWORD(v) (*((uint32_t *)&(v) + 1))

/* ------------------------------------------------------------------ */
/*  Private struct layouts                                             */
/* ------------------------------------------------------------------ */

/** @brief Object descriptor -- 0x44 B (68 B). */
struct hal_object {
    struct hal_object *next;           /**< +0x00. */
    struct hal_object *prev;           /**< +0x04. */
    struct hal_object *indirectObject; /**< +0x08: LOD-redirect target. */
    uint32_t          flags;           /**< +0x0C. */
    struct hal_light_node *lightList;  /**< +0x10: object light list (hal_EmitObjectLights). */
    int               vertexCount;     /**< +0x14. */
    int               normalCount;     /**< +0x18. */
    float             distance;        /**< +0x1C. */
    void             *meshGroupList;   /**< +0x20: node chain, next at +0. hal_sprite_node
                                                (flag 0x40000000), hal_cmd_heightmap_data
                                                (flag 0x80000000), else hob_face_chain_node. */
    void             *vertexBuffer;    /**< +0x24. */
    void             *normalBuffer;    /**< +0x28. */
    uint32_t          cacheFlags;      /**< +0x2C. */
    int               frameId;         /**< +0x30. */
    void             *solidCmdList;    /**< +0x34. */
    void             *transCmdList;    /**< +0x38. */
    void             *cachedBlocks;    /**< +0x3C. */
    void             *cachedDrawList;  /**< +0x40. */
};

_Static_assert(sizeof(struct hal_object) == 0x44,
               "hal_object must be 68 bytes");

/** @brief Transform pair -- world + local 4x3 matrices. */
struct hal_transform_pair {
    struct math_matrix4x3 world;       /**< +0x00, 48 B. */
    struct math_matrix4x3 local;       /**< +0x30, 48 B. */
};

_Static_assert(sizeof(struct hal_transform_pair) == 96,
               "hal_transform_pair must be 96 bytes");

/** @brief Scene graph node -- single entry in the traversal tree. */
struct hal_scene_node {
    struct hal_scene_node *nextSibling;     /**< +0x00. */
    int                    field_04;        /**< +0x04. */
    int                    field_08;        /**< +0x08. */
    struct hal_scene_node *firstChild;      /**< +0x0C. */
    void                  *renderList;      /**< +0x10. */
    int                    field_14;        /**< +0x14. */
    int                    field_18;        /**< +0x18. */
    struct math_matrix4x3  localTransform;  /**< +0x1C, 48 B. */
};
_Static_assert(sizeof(struct hal_scene_node) == 76, "hal_scene_node must be 76 bytes");

/** @brief Geometry face header; records are variable-size, stride in the layout
 *  word. Layout owned by object/object_types.h, which hal may not include. */
struct hob_face_header {
    unsigned int flags;         /**< +0x00. */
    unsigned int layoutWord;    /**< +0x04: dword offsets, bits 18..23 vertex
                                     indices, bits 24..29 face size. */
    uint16_t     reserved08;    /**< +0x08. */
    uint16_t     materialIdx;   /**< +0x0A. */
};
_Static_assert(sizeof(struct hob_face_header) == 12, "hob_face_header must be 12 bytes");
_Static_assert(offsetof(struct hob_face_header, materialIdx) == 0x0A, "hob_face_header.materialIdx at +0x0A");

/** @brief Face chain node of a standard object. Layout owned by
 *  object/object_types.h. */
struct hob_face_chain_node {
    struct hob_face_chain_node *next;      /**< +0x00. */
    struct hob_face_chain_node *prev;      /**< +0x04. */
    struct hob_face_header     *faceData;  /**< +0x08. */
    unsigned int                faceCount; /**< +0x0C. */
};
_Static_assert(sizeof(struct hob_face_chain_node) == 16, "hob_face_chain_node must be 16 bytes");
_Static_assert(offsetof(struct hob_face_chain_node, faceCount) == 0x0C, "hob_face_chain_node.faceCount at +0x0C");

#ifndef HAL_SPRITE_NODE_DEFINED
#define HAL_SPRITE_NODE_DEFINED 1
/** @brief Billboard sprite (0x30 B). Same layout and guard as the definitions in
 *  particle/particle.h and sfxHolger/sfxHolger_types.h, which hal may not include. */
struct hal_sprite_node {
    struct hal_sprite_node *next;        /**< +0x00. */
    struct hal_sprite_node *prev;        /**< +0x04. */
    int16_t                 posX;        /**< +0x08: 8.8 fixed. */
    int16_t                 posY;        /**< +0x0A. */
    int16_t                 posZ;        /**< +0x0C. */
    int16_t                 _pad0E;      /**< +0x0E. */
    uint16_t                flags;       /**< +0x10: 0x100 translucent. */
    uint16_t                materialIdx; /**< +0x12. */
    int16_t                 axisX;       /**< +0x14. */
    int16_t                 axisY;       /**< +0x16. */
    int16_t                 axisZ;       /**< +0x18. */
    int16_t                 _pad1A;      /**< +0x1A. */
    float                   angle;       /**< +0x1C. */
    float                   width;       /**< +0x20. */
    float                   height;      /**< +0x24. */
    uint16_t                anchorX;     /**< +0x28. */
    uint16_t                anchorY;     /**< +0x2A. */
    struct hal_color_rgba   color;       /**< +0x2C. */
};
_Static_assert(sizeof(struct hal_sprite_node) == 0x30, "hal_sprite_node must be 48 bytes");
_Static_assert(offsetof(struct hal_sprite_node, flags) == 0x10, "hal_sprite_node.flags at +0x10");
_Static_assert(offsetof(struct hal_sprite_node, materialIdx) == 0x12, "hal_sprite_node.materialIdx at +0x12");
_Static_assert(offsetof(struct hal_sprite_node, color) == 0x2C, "hal_sprite_node.color at +0x2C");
#endif

/**
 * @brief Link of one face or sprite in a bucket chain.
 *
 * @c payload is a hob_face_header * in the standard builder and a
 * hal_sprite_node * in the special one.
 */
struct hal_bucket_entry {
    struct hal_bucket_entry *next;     /**< +0x00. */
    void                    *payload;  /**< +0x04. */
};
_Static_assert(sizeof(struct hal_bucket_entry) == 8, "hal_bucket_entry must be 8 bytes");
_Static_assert(offsetof(struct hal_bucket_entry, payload) == 0x04, "hal_bucket_entry.payload at +0x04");

/** @brief Entry pool of the bucket chains (24000 B). */
extern struct hal_bucket_entry hal_BucketEntryPool_790840[3000];
_Static_assert(sizeof(hal_BucketEntryPool_790840) == 24000, "hal_BucketEntryPool_790840 must be 24000 bytes");

/** @brief Per-viewport bucket-range record. */
struct hal_viewport_info {
    int     solidListStart;      /**< +0x00. */
    int     solidListEnd;        /**< +0x04. */
    int16_t overlayPass1Start;   /**< +0x08. */
    int16_t overlayPass1End;     /**< +0x0A. */
    int16_t overlayPass0Start;   /**< +0x0C. */
    int16_t overlayPass0End;     /**< +0x0E. */
};

_Static_assert(sizeof(struct hal_viewport_info) == 16,
               "hal_viewport_info must be 16 bytes");

/** @brief Tile-offset for proportional-spacing fonts. */
struct layer_tile_offset {
    int16_t x;
    int16_t y;
};
_Static_assert(sizeof(struct layer_tile_offset) == 4, "layer_tile_offset must be 4 bytes");

/** @brief 2D overlay layer (HUD / font tile grid).
 *
 *  +0x00 is the forward render-list link and +0x04 the backward link. */
struct layer {
    struct layer             *next; /**< +0x00: next layer of the render list. */
    struct layer             *prev;      /**< +0x04: previous layer of the render list. */
    uint16_t                  xTileCount;/**< +0x08. */
    uint16_t                  yTileCount;/**< +0x0A. */
    uint16_t                 *layerMap;  /**< +0x0C. */
    struct layer_tile_offset *offsets;   /**< +0x10. */
    int                       properties;/**< +0x14. */
    float                     left;      /**< +0x18. */
    float                     top;       /**< +0x1C. */
    float                     zOffset;   /**< +0x20: depth value. */
    float                     xScale;    /**< +0x24. */
    float                     yScale;    /**< +0x28. */
    struct hal_color_rgba     color;     /**< +0x2C, 4 B. */
};
_Static_assert(sizeof(struct layer) == 48, "layer must be 48 bytes");


/** @brief Entry of the overlay trans pool, 8 B. The object trans pool at
 *  0x797E80 is a separate pool with 24-byte entries. */
struct hal_overlay_trans_entry {
    struct hal_overlay_trans_entry *next;         /**< +0x00. */
    int                             commandList;  /**< +0x04. */
};
_Static_assert(sizeof(struct hal_overlay_trans_entry) == 8, "hal_overlay_trans_entry must be 8 bytes");

/** @brief 0x7905E0..0x7907E0. Entry 64 would overwrite hal_DisplayState_7907E0
 *  in the original image; nothing bounds the index. */
extern struct hal_overlay_trans_entry hal_OverlayTransPool_7905E0[64];

/** @brief Default billboard quad colour, opaque white (constant at 0x63B008). */
extern int hal_DefaultSpriteColor_63B008;

/** @brief Double-buffered vertex pool consumed by @c EmitBillboardQuad.
 *  Defined in hal_lifecycle.c. */
extern void *hal_VertexBufferPair_7905D0[2];

/* ------------------------------------------------------------------ */
/*  Layout guards -- command-buffer primitives                        */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct hal_command_block) == 0x1008,
               "hal_command_block must be 4104 bytes (8 B header + 4096 B data)");
_Static_assert(sizeof(struct hal_command_group) == 16,
               "hal_command_group must be 16 bytes");
_Static_assert(sizeof(struct hal_trans_entry) == 24,
               "hal_trans_entry must be 24 bytes");

/* ------------------------------------------------------------------ */
/*  Extra globals -- storage in hal_command_buckets.c / alloc.c       */
/* ------------------------------------------------------------------ */

extern struct hal_viewport_info hal_ViewportInfos_73DC00[16];
extern void                    *hal_DrawListTail_73DBE0;
extern struct math_matrix4x3    hal_IdentityMatrix_63B010;
extern uint8_t                  hal_NeedsBorderClear_6D0220;
extern uint8_t                  hal_BorderClearFlag_79082E;
extern struct hal_transform_pair *hal_TransformCursor_73D7C4;
extern const int                hal_DitherModeTable_63AFF4[8];

/* Scissor edges, storage in hal_command_emit.c. Written by
 * BuildViewportCommands, read by EmitClearCommands and EmitOverlayObject. */
extern int16_t                  hal_ClipLeft_743170;
extern int16_t                  hal_ClipTop_74317A;
extern int16_t                  hal_ClipRight_743178;
extern int16_t                  hal_ClipBottom_74818C;

/* ------------------------------------------------------------------ */
/*  Functions shared inside hal                                        */
/* ------------------------------------------------------------------ */

/** @brief Link the per-viewport command lists of one pass into the root chain.
 * */
void __cdecl hal_EmitPassCommands_56E340(void);

/** @brief Copy an object's light list into opcode 0x50 records.
 * */
char *__fastcall hal_EmitObjectLights_56E720(char *cmdCursor, struct hal_object *object);

/** @brief Queue an object's cached command chain onto @ref hal_OldBlockLists_73D7E0 for deferred free,
 *  clear cache bits 0x08/0x10 in object->flags. */
char __fastcall hal_UncacheObject_56E970(struct hal_object *object);

/** @brief Recursive scene-graph walker. */
char __fastcall hal_TraverseSceneGraph_56D020(struct hal_scene_node *node,
                                              struct math_matrix4x3 *parentMatrix,
                                              struct math_matrix4x3 *parentInverse,
                                              struct hal_scene_view *view);

/** @brief Emit clear-rectangle records (opcode 0x04 + 0x03) for the
 *  letterbox border around the active viewport.
 * */
void *__fastcall hal_EmitBorderClearCommands_56DF80(void *cmdPtr);

/** @brief Reset the HAL render-state accumulators + TSC sentinels.
 * */
void hal_ResetRenderState_56A080(void);

/** @brief Point @c hal_LastBlockCellPtr_743160 + @c hal_FirstBlockCellPtr_741D40 back at the shared
 *  per-frame cells (after a per-object build may have pointed them at object-owned cells). */
void __stdcall hal_SetActiveBuffers_56A2C0(void);

/** @brief Begin a new render frame: free previous frame's blocks,
 *  reset per-frame counters, SetActiveBuffers, ClearFrameState.
 * */
char hal_BeginFrame_56A210(void);

/** @brief Present the built frame via the backend vtable's @c ExecuteCommandList + @c PresentFrame
 *  slots; manages render semaphore + quit-event polling + double-buffer index toggle. */
char hal_PresentFrame_56E7E0(void);

/** @brief Debug cursor position (pixels). */
extern int16_t hal_DebugCursorX_73D7A6;
extern int16_t hal_DebugCursorY_73D7A8;

/* ------------------------------------------------------------------ */
/*  gsys forward decls                                                 */
/* ------------------------------------------------------------------ */

extern void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
extern void  __stdcall gsys_free_584960(void *ptr);

#ifdef __cplusplus
}
#endif
