#pragma once

/**
 * @file command.h
 * @brief HAL command buffer -- block allocator + record-type catalogue
 *        + Build/Emit prototypes.
 *
 * ## Overview
 *
 * The command buffer is a doubly-linked list of 4104-byte blocks
 * (@c hal_command_block 0x1008 B = 8 B next/prev + 4096 B data). Game
 * code never calls D3D / Glide directly; instead each frame the scene-
 * graph traversal emits opaque byte records into the current block, a
 * new block is chained on when the current one fills, and at present
 * time the backend's @c ExecuteCommandList vtable slot receives the
 * chain head and walks it.
 *
 * Frame lifecycle (simplified):
 *   BeginFrame   -> free-old-list defer / swap buffers / reset cursors
 *   BuildViewport* / BuildStandard* / Build{Object,Overlay,Special,Deferred}Commands
 *                -> each Build calls Alloc + emit primitives, appending
 *                   records. Overflow writes opcode 0xFF and allocs a new
 *                   block (block-chain continuation marker).
 *   EndCommandList -> writes terminating opcode 0x00
 *   PresentFrame -> dispatches through @c hal_active_backend ->
 *                   ExecuteCommandList
 *
 * Block-boundary byte math: @ref hal_CommandBlockEnd_7ACE80 holds the
 * INCLUSIVE address of the last valid write position in the current
 * block (i.e. @c &block->data[4095]). Before each emit the caller
 * checks @c "(uintptr_t)(cursor + recordSize) > hal_CommandBlockEnd";
 * on overflow it writes @c 0xFF (block-chain marker), allocates a new
 * block, and resumes writing at the new @c block->data.
 *
 * Original source files: hal.c (binary, 0x569E70 .. 0x57C650 scatter).
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/lighting.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Referenced as pointers only, so incomplete types are fine here. */
struct math_matrix4x3;
struct hal_scene_view;
struct hal_object;
struct layer;
struct hal_transform_pair;
struct hal_bucket_entry;
struct hal_sprite_node;

/* ------------------------------------------------------------------ */
/*  Command-group + trans-entry layouts                                */
/* ------------------------------------------------------------------ */

/**
 * @brief One entry in the solid-pass @ref hal_CommandGroups_73DD20
 *        table -- a pointer to the object's first rendermode record
 *        plus the world/local transforms the renderer needs to push
 *        before executing it.
 *
 * 16 bytes total. Original: hal_command_group (typelib index 777).
 */
struct hal_command_group {
    int                        commandList;  /**< +0x00: record-chain head (as int). */
    struct hal_transform_pair *world;        /**< +0x04. */
    struct math_matrix4x3     *local;        /**< +0x08. */
    struct hal_object         *object;       /**< +0x0C. */
};

/**
 * @brief Per-object entry in @ref hal_TransEntryPool_797E80. Linked via
 *        @c next into per-depth-bin buckets (@c hal_TransBuckets_796660).
 *
 * 24 bytes total. Original: hal_trans_entry (typelib index 778).
 */
struct hal_trans_entry {
    struct hal_trans_entry    *next;         /**< +0x00. */
    int                        commandList;  /**< +0x04. */
    struct hal_transform_pair *world;        /**< +0x08. */
    struct math_matrix4x3     *local;        /**< +0x0C. */
    struct hal_object         *object;       /**< +0x10. */
    uint8_t                    noSolidPass;  /**< +0x14. */
    char                       _pad15[3];    /**< +0x15..+0x17.     */
};

/* ------------------------------------------------------------------ */
/*  hal_command_block -- 4104-byte linked-list node                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Single node in the command buffer chain.
 *
 * Allocated by @ref hal_AllocCommandBlock_569E70 via @c gsys_Malloc
 * (size @c 0x1008, no special alignment). The @c data[] area is the
 * write target for all Emit* primitives.
 *
 * Original: hal_command_block (typelib index 333, size 0x1008).
 */
struct hal_command_block {
    struct hal_command_block *next;    /**< +0x000. NULL at tail.     */
    struct hal_command_block *prev;    /**< +0x004. NULL at head.     */
    char                      data[4096]; /**< +0x008 .. +0x1007.     */
};
_Static_assert(sizeof(struct hal_command_block) == 4104, "hal_command_block must be 4104 bytes");

/* ------------------------------------------------------------------ */
/*  Record opcodes                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief First byte of every command record. Values match
 *        @c d3d_DispatchCommands_578C60 (@c src/libs/d3d/src/d3d_render.c),
 *        which is the authoritative consumer. Sizes are taken from the
 *        dispatcher's @c cmdPtr advance amounts.
 *
 * Records are variable-length. Not every label is actively referenced
 * from emit-side code, so the enum's primary value is as a consumer-side
 * decode reference.
 */
enum hal_cmd_opcode {
    /* Chain control + sub-list calls */
    HAL_CMD_END_OF_LIST         = 0x00,  /**< 1 B. Chain terminator. With callDepth > 0 pops the call-frame and resumes the parent list. */
    HAL_CMD_JMP                 = 0x01,  /**< 8 B. Unconditional jump to a sub-list. */
    HAL_CMD_CALL                = 0x02,  /**< 8 B. Sub-list call; pushes the return frame onto callStack[16]. */

    /* Frame / buffer control */
    HAL_CMD_CLEAR               = 0x03,  /**< 8 B. Fullscreen color + Z clear (hal_cmd_clear). */
    HAL_CMD_CLIP_RECT           = 0x04,  /**< 20 B. hal_cmd_clip; also refreshes SetFogState after the viewport change. */
    HAL_CMD_MATRIX_MUL          = 0x05,  /**< 8 B. WorldViewProj = ViewProj * worldLocal (matrix pointer follows the header). */
    HAL_CMD_SET_MATRIX          = 0x06,  /**< 8 B. Cache ViewProjMatrix pointer for the next MATRIX_MUL. */

    /* Render state */
    HAL_CMD_RENDER_MODE         = 0x07,  /**< 20 B. hal_cmd_rendermode (W-buf / fog / tex-addr / backface). */
    HAL_CMD_MATERIAL_BATCH      = 0x08,  /**< 4 B. Batch-enable bit 0x10 of d3d_RenderFlags. */
    HAL_CMD_ZBUFFER             = 0x09,  /**< 4 B. z-write / z-test toggle. */
    HAL_CMD_CLEAR_TEXTURE       = 0x0A,  /**< 4 B. Drop the current bound texture. */
    HAL_CMD_VERTEX_BUFFERS      = 0x0B,  /**< 20 B. VB / NB pointers + counts; drives TransformVertices + SetShadowParams. */
    HAL_CMD_BILLBOARD_PARAMS    = 0x0C,  /**< 20 B. 3D billboard centre + half-dimensions. */
    HAL_CMD_BACKFACE            = 0x0D,  /**< 4 B. Backface-cull toggle. */
    HAL_CMD_BLEND_MODE          = 0x0E,  /**< 4 B. Alpha-blend enable / disable. */
    HAL_CMD_SET_TEXTURE         = 0x0F,  /**< 4 B. Bind texture by material index. */
    HAL_CMD_TEX_ENV             = 0x10,  /**< 4 B. Texture-stage colour / alpha op. */
    HAL_CMD_FRAME_INIT          = 0x11,  /**< 4 B. Reset light pool + border clear + z-state. */

    /* Triangle draw variants (3 vertices) */
    HAL_CMD_TRIANGLE_NOUV       = 0x20,  /**< 32 B. 3v, no UV, per-vertex colour. */
    HAL_CMD_TRIANGLE_UV         = 0x21,  /**< 56 B. 3v, +UV, per-vertex colour. */
    HAL_CMD_TRI_NOUV_1COLOR     = 0x22,  /**< 20 B. 3v, no UV, shared colour. */
    HAL_CMD_TRI_UV_1COLOR       = 0x23,  /**< 44 B. 3v, +UV, shared colour. */

    /* Quad draw variants (4 vertices) */
    HAL_CMD_QUAD_NOUV_4COLOR    = 0x30,  /**< 40 B. 4v, no UV, per-vertex colour. */
    HAL_CMD_QUAD_UV_4COLOR      = 0x31,  /**< 72 B. 4v, +UV, per-vertex colour. */
    HAL_CMD_QUAD_NOUV_1COLOR    = 0x32,  /**< 20 B. 4v, no UV, shared colour. */
    HAL_CMD_QUAD_UV_1COLOR      = 0x33,  /**< 52 B. 4v, +UV, shared colour. */

    /* Special draws */
    HAL_CMD_OVERLAY_QUAD        = 0x40,  /**< 40 B. Axis-aligned 2D quad (HUD / debug font); handled by DrawBillboard. */
    HAL_CMD_HEIGHTMAP           = 0x41,  /**< 52 B. NxN terrain mesh + LOD edge stitching; depth-sorted playback. */

    /* Lighting */
    HAL_CMD_LIGHT_NODE               = 0x50,  /**< 92 B. Per-light packet -> hal_AddLight. */
    HAL_CMD_CLEAR_SECONDARY_LIGHTS   = 0x51,  /**< 4 B. Clear the secondary light pool (HAL pass deferred; d3d_dispatch stubs this as no-op). */
    HAL_CMD_LIGHTING_ENABLE          = 0x52,  /**< 4 B. Lighting toggle + hal_TransformAllLights. */
    HAL_CMD_SET_LIGHT_MATRIX         = 0x53,  /**< 8 B. Push the active light matrix -> hal_SetLightMatrix. */

    /* Chain linkage */
    HAL_CMD_BLOCK_CHAIN         = 0xFF   /**< 1 B. Top-of-loop marker; follow block->next. */
};

/* ------------------------------------------------------------------ */
/*  Record layouts                                                     */
/* ------------------------------------------------------------------ */

/*
 * The block data area is a byte stream of these records, one after the
 * other, each starting with its opcode byte. All layouts below are
 * naturally aligned, so no #pragma pack is needed; the _Static_asserts
 * after the definitions pin sizes and offsets.
 *
 * Record sizes are the dispatcher's advance amounts (see
 * @ref hal_cmd_opcode), which is why a type shorter than its opcode's
 * advance can appear: opcode 0x22 is handed to the same draw function as
 * 0x20 through @ref hal_cmd_tri, and that function reads the 12 colour
 * bytes past the 20-byte record.
 */

/** @brief Opcode byte alone. Original: hal_cmd_header (typelib 334). */
struct hal_cmd_header {
    uint8_t id;
};

/** @brief Chain terminator (0x00). Original: hal_cmd_end (typelib 335). */
struct hal_cmd_end {
    uint8_t id;
};

/** @brief Block-chain marker (0xFF). Original: hal_cmd_chain (typelib 342). */
struct hal_cmd_chain {
    char id;
};

/** @brief Sub-list jump / call (0x01, 0x02). Original: hal_cmd_call (typelib 1689). */
struct hal_cmd_call {
    struct hal_cmd_header header;
    char    _pad01[3];
    void   *target;              /**< +0x04: list to enter. */
};

/** @brief Clear (0x03). Original: hal_cmd_clear (typelib 336). */
struct hal_cmd_clear {
    struct hal_cmd_header header;
    char    clearTarget;         /**< +0x01. */
    char    clearZBuffer;        /**< +0x02. */
    char    _pad;
    uint8_t r;                   /**< +0x04. */
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

/** @brief Clip rectangle (0x04). Original: hal_cmd_clip (typelib 337). */
struct hal_cmd_clip {
    struct hal_cmd_header header;
    char     _pad01[3];
    uint16_t left;               /**< +0x04. */
    uint16_t top;                /**< +0x06. */
    uint16_t right;              /**< +0x08. */
    int16_t  bottom;             /**< +0x0A. */
    float    nearClip;           /**< +0x0C. */
    float    farClip;            /**< +0x10. */
};

/** @brief Matrix pointer (0x05, 0x06). Original: hal_cmd_transform (typelib 338). */
struct hal_cmd_transform {
    struct hal_cmd_header header;
    char  _pad01[3];
    void *matrix;                /**< +0x04. */
};

/**
 * @brief Render mode (0x07). Original: hal_cmd_rendermode (typelib 779).
 */
struct hal_cmd_rendermode {
    struct hal_cmd_header header;
    uint8_t  ditherMode;         /**< +0x01. */
    uint16_t flags;              /**< +0x02. */
    float    depthNorm;          /**< +0x04. */
    float    nearRatio;          /**< +0x08. */
    float    nearClip;           /**< +0x0C. */
    float    farClip;            /**< +0x10. */
};

/** @brief One-value state record. Original: hal_cmd_flag (typelib 781). */
struct hal_cmd_flag {
    struct hal_cmd_header header;
    uint8_t value;               /**< +0x01. */
    uint8_t param2;              /**< +0x02. */
    char    _pad03;
};

/** @brief Z-buffer state (0x09). Original: hal_cmd_zbuffer (typelib 780). */
struct hal_cmd_zbuffer {
    struct hal_cmd_header header;
    uint8_t zWrite;              /**< +0x01. */
    uint8_t zTest;               /**< +0x02. */
    char    _pad03;
};

/** @brief Material bind. Original: hal_cmd_material (typelib 782). */
struct hal_cmd_material {
    struct hal_cmd_header header;
    uint8_t  param;              /**< +0x01. */
    uint16_t materialIndex;      /**< +0x02. */
};

/** @brief Vertex + normal buffers (0x0B). Original: hal_cmd_vertex_set (typelib 1309). */
struct hal_cmd_vertex_set {
    struct hal_cmd_header header;
    uint8_t isFloat;             /**< +0x01. */
    uint8_t hasNormals;          /**< +0x02. */
    char    _pad03;
    void   *vertexBuffer;        /**< +0x04. */
    void   *normalBuffer;        /**< +0x08. */
    int     vertexCount;         /**< +0x0C. */
    int     normalCount;         /**< +0x10. */
};

/** @brief Viewport centre + extents (0x0C). Original: hal_cmd_viewport (typelib 339). */
struct hal_cmd_viewport {
    char  id;
    char  _pad01[3];
    float centerX;               /**< +0x04. */
    float centerY;               /**< +0x08. */
    float width;                 /**< +0x0C. */
    float height;                /**< +0x10. */
};

/** @brief Original: hal_cmd_begin_group (typelib 340). */
struct hal_cmd_begin_group {
    char id;
    char _pad01[3];
};

/**
 * @brief Triangle head (0x20, 0x21). Original: hal_cmd_tri (typelib 762).
 *
 * The draw functions of the backends read opcode 0x22 through this type
 * too; its bytes +0x0E..+0x13 are laid out by @ref hal_cmd_tri_simple.
 */
struct hal_cmd_tri {
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;              /**< +0x04. */
    uint16_t vtx0;               /**< +0x08. */
    uint16_t vtx1;               /**< +0x0A. */
    uint16_t vtx2;               /**< +0x0C. */
    uint16_t normals[3];         /**< +0x0E. */
};

/** @brief Triangle, one colour (0x22). Original: hal_cmd_tri_simple (typelib 1688). */
struct hal_cmd_tri_simple {
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;              /**< +0x04. */
    uint16_t vtx0;               /**< +0x08. */
    uint16_t vtx1;               /**< +0x0A. */
    uint16_t vtx2;               /**< +0x0C. */
    uint16_t normal;             /**< +0x0E. */
    struct hal_color_rgba color; /**< +0x10. */
};

/** @brief Triangle + vertex colours (0x20). Original: hal_cmd_tri_ext (typelib 763). */
struct hal_cmd_tri_ext {
    struct hal_cmd_tri      base;
    struct hal_vertex_color vertexColors[3]; /**< +0x14. */
};

/** @brief Triangle + vertex colours + UV (0x21). Original: hal_cmd_tri_uv (typelib 766). */
struct hal_cmd_tri_uv {
    struct hal_cmd_tri      base;
    struct hal_vertex_color vertexColors[3]; /**< +0x14. */
    float u0;                    /**< +0x20. */
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
};

/** @brief Triangle, one colour, UV (0x23). Original: hal_cmd_tri_uv_nocolor (typelib 767). */
struct hal_cmd_tri_uv_nocolor {
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;              /**< +0x04. */
    uint16_t vtx0;               /**< +0x08. */
    uint16_t vtx1;               /**< +0x0A. */
    uint16_t vtx2;               /**< +0x0C. */
    uint16_t normal;             /**< +0x0E. */
    struct hal_color_rgba color; /**< +0x10. */
    float u0;                    /**< +0x14. */
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
};

/** @brief Quad head (0x30, 0x31). Original: hal_cmd_quad (typelib 768). */
struct hal_cmd_quad {
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;              /**< +0x04. */
    uint16_t vtx0;               /**< +0x08. */
    uint16_t vtx1;               /**< +0x0A. */
    uint16_t vtx2;               /**< +0x0C. */
    uint16_t vtx3;               /**< +0x0E. */
    uint16_t normals[4];         /**< +0x10. */
};

/** @brief Quad, one colour (0x32). Original: hal_cmd_quad_simple (typelib 1679). */
struct hal_cmd_quad_simple {
    struct hal_cmd_header header;
    char     _pad01;
    uint16_t normal;             /**< +0x02. */
    int      flags;              /**< +0x04. */
    uint16_t vtx0;               /**< +0x08. */
    uint16_t vtx1;               /**< +0x0A. */
    uint16_t vtx2;               /**< +0x0C. */
    uint16_t vtx3;               /**< +0x0E. */
    struct hal_color_rgba color; /**< +0x10. */
};

/** @brief Quad + vertex colours (0x30). Original: hal_cmd_quad_ext (typelib 769). */
struct hal_cmd_quad_ext {
    struct hal_cmd_quad     base;
    struct hal_vertex_color vertexColors[4]; /**< +0x18. */
};

/** @brief Quad + vertex colours + UV (0x31). Original: hal_cmd_quad_uv (typelib 770). */
struct hal_cmd_quad_uv {
    struct hal_cmd_quad     base;
    struct hal_vertex_color vertexColors[4]; /**< +0x18. */
    float u0;                    /**< +0x28. */
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
    float u3;
    float v3;
};

/** @brief Quad, one colour, UV (0x33). Original: hal_cmd_quad_uv_nocolor (typelib 771). */
struct hal_cmd_quad_uv_nocolor {
    struct hal_cmd_header header;
    char     _pad01;
    uint16_t normal;             /**< +0x02. */
    int      flags;              /**< +0x04. */
    uint16_t vtx0;               /**< +0x08. */
    uint16_t vtx1;               /**< +0x0A. */
    uint16_t vtx2;               /**< +0x0C. */
    uint16_t vtx3;               /**< +0x0E. */
    struct hal_color_rgba color; /**< +0x10. */
    float u0;                    /**< +0x14. */
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
    float u3;
    float v3;
};

/** @brief Axis-aligned 2D quad (0x40). Original: hal_cmd_overlay_quad (typelib 1690). */
struct hal_cmd_overlay_quad {
    struct hal_cmd_header header;
    char  _pad01[3];
    float x0;                    /**< +0x04. */
    float y0;
    float x1;
    float y1;
    float u0;                    /**< +0x14. */
    float v0;
    float u1;
    float v1;
    struct hal_color_rgba color; /**< +0x24. */
};

/**
 * @brief Heightmap tile payload. Original: hal_cmd_heightmap_data
 *        (typelib 773).
 *
 * Copied whole from the source mesh-group node, so @c next is the link of
 * that node.
 */
struct hal_cmd_heightmap_data {
    void    *next;               /**< +0x00. */
    char     _pad04[4];
    int16_t  originX;            /**< +0x08: 8.8 fixed. */
    int16_t  originY;            /**< +0x0A: 8.8 fixed. */
    int16_t  originZ;            /**< +0x0C: 8.8 fixed. */
    char     _pad0E[2];
    uint8_t  lod[5];             /**< +0x10: self, left, right, top, bottom. */
    uint8_t  colorLOD;           /**< +0x15. */
    uint16_t blendWeights[5];    /**< +0x16: 0.16 fixed. */
    uint16_t tileSize;           /**< +0x20. */
    int16_t  meshStep;           /**< +0x22. */
    const int8_t                *heightmapData; /**< +0x24. */
    const struct hal_color_rgba *colorData;     /**< +0x28. */
    uint16_t materialIndex;      /**< +0x2C. */
    uint8_t  sortFlags;          /**< +0x2E: bit 0 selects the sort direction. */
    char     _pad2F;
};

/** @brief Heightmap tile record (0x41). Original: hal_cmd_heightmap (typelib 774). */
struct hal_cmd_heightmap {
    struct hal_cmd_header header;
    uint8_t hasUV;               /**< +0x01. */
    char    _pad02[2];
    struct hal_cmd_heightmap_data data; /**< +0x04. */
};

/** @brief Light (0x50). Original: hal_cmd_light (typelib 341). */
struct hal_cmd_light {
    struct hal_cmd_header header;
    uint8_t lightList;           /**< +0x01. */
    char    _pad02[2];
    struct hal_light_node data;  /**< +0x04. */
};

/** @brief Light matrix (0x53). Original: hal_cmd_lightmatrix (typelib 783). */
struct hal_cmd_lightmatrix {
    struct hal_cmd_header header;
    char _pad01[3];
    struct math_matrix4x3 *matrix; /**< +0x04. */
};

_Static_assert(sizeof(struct hal_cmd_header) == 1, "hal_cmd_header must be 1 byte");
_Static_assert(sizeof(struct hal_cmd_end) == 1, "hal_cmd_end must be 1 byte");
_Static_assert(sizeof(struct hal_cmd_chain) == 1, "hal_cmd_chain must be 1 byte");
_Static_assert(sizeof(struct hal_cmd_call) == 8, "hal_cmd_call must be 8 bytes");
_Static_assert(sizeof(struct hal_cmd_clear) == 8, "hal_cmd_clear must be 8 bytes");
_Static_assert(sizeof(struct hal_cmd_clip) == 20, "hal_cmd_clip must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_transform) == 8, "hal_cmd_transform must be 8 bytes");
_Static_assert(sizeof(struct hal_cmd_rendermode) == 20, "hal_cmd_rendermode must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_flag) == 4, "hal_cmd_flag must be 4 bytes");
_Static_assert(sizeof(struct hal_cmd_zbuffer) == 4, "hal_cmd_zbuffer must be 4 bytes");
_Static_assert(sizeof(struct hal_cmd_material) == 4, "hal_cmd_material must be 4 bytes");
_Static_assert(sizeof(struct hal_cmd_vertex_set) == 20, "hal_cmd_vertex_set must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_viewport) == 20, "hal_cmd_viewport must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_begin_group) == 4, "hal_cmd_begin_group must be 4 bytes");
_Static_assert(sizeof(struct hal_cmd_tri) == 20, "hal_cmd_tri must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_tri_simple) == 20, "hal_cmd_tri_simple must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_tri_ext) == 32, "hal_cmd_tri_ext must be 32 bytes");
_Static_assert(sizeof(struct hal_cmd_tri_uv) == 56, "hal_cmd_tri_uv must be 56 bytes");
_Static_assert(sizeof(struct hal_cmd_tri_uv_nocolor) == 44, "hal_cmd_tri_uv_nocolor must be 44 bytes");
_Static_assert(sizeof(struct hal_cmd_quad) == 24, "hal_cmd_quad must be 24 bytes");
_Static_assert(sizeof(struct hal_cmd_quad_simple) == 20, "hal_cmd_quad_simple must be 20 bytes");
_Static_assert(sizeof(struct hal_cmd_quad_ext) == 40, "hal_cmd_quad_ext must be 40 bytes");
_Static_assert(sizeof(struct hal_cmd_quad_uv) == 72, "hal_cmd_quad_uv must be 72 bytes");
_Static_assert(sizeof(struct hal_cmd_quad_uv_nocolor) == 52, "hal_cmd_quad_uv_nocolor must be 52 bytes");
_Static_assert(sizeof(struct hal_cmd_overlay_quad) == 40, "hal_cmd_overlay_quad must be 40 bytes");
_Static_assert(sizeof(struct hal_cmd_heightmap_data) == 48, "hal_cmd_heightmap_data must be 48 bytes");
_Static_assert(sizeof(struct hal_cmd_heightmap) == 52, "hal_cmd_heightmap must be 52 bytes");
_Static_assert(sizeof(struct hal_cmd_light) == 92, "hal_cmd_light must be 92 bytes");
_Static_assert(sizeof(struct hal_cmd_lightmatrix) == 8, "hal_cmd_lightmatrix must be 8 bytes");

_Static_assert(offsetof(struct hal_cmd_clear, r) == 0x04, "hal_cmd_clear.r must be at +0x04");
_Static_assert(offsetof(struct hal_cmd_clip, nearClip) == 0x0C, "hal_cmd_clip.nearClip must be at +0x0C");
_Static_assert(offsetof(struct hal_cmd_rendermode, flags) == 0x02, "hal_cmd_rendermode.flags must be at +0x02");
_Static_assert(offsetof(struct hal_cmd_rendermode, farClip) == 0x10, "hal_cmd_rendermode.farClip must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_vertex_set, normalCount) == 0x10, "hal_cmd_vertex_set.normalCount must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_tri, normals) == 0x0E, "hal_cmd_tri.normals must be at +0x0E");
_Static_assert(offsetof(struct hal_cmd_tri_simple, color) == 0x10, "hal_cmd_tri_simple.color must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_tri_ext, vertexColors) == 0x14, "hal_cmd_tri_ext.vertexColors must be at +0x14");
_Static_assert(offsetof(struct hal_cmd_tri_uv, u0) == 0x20, "hal_cmd_tri_uv.u0 must be at +0x20");
_Static_assert(offsetof(struct hal_cmd_tri_uv_nocolor, normal) == 0x0E, "hal_cmd_tri_uv_nocolor.normal must be at +0x0E");
_Static_assert(offsetof(struct hal_cmd_tri_uv_nocolor, color) == 0x10, "hal_cmd_tri_uv_nocolor.color must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_tri_uv_nocolor, u0) == 0x14, "hal_cmd_tri_uv_nocolor.u0 must be at +0x14");
_Static_assert(offsetof(struct hal_cmd_quad, normals) == 0x10, "hal_cmd_quad.normals must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_quad_simple, normal) == 0x02, "hal_cmd_quad_simple.normal must be at +0x02");
_Static_assert(offsetof(struct hal_cmd_quad_simple, color) == 0x10, "hal_cmd_quad_simple.color must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_quad_ext, vertexColors) == 0x18, "hal_cmd_quad_ext.vertexColors must be at +0x18");
_Static_assert(offsetof(struct hal_cmd_quad_uv, u0) == 0x28, "hal_cmd_quad_uv.u0 must be at +0x28");
_Static_assert(offsetof(struct hal_cmd_quad_uv_nocolor, normal) == 0x02, "hal_cmd_quad_uv_nocolor.normal must be at +0x02");
_Static_assert(offsetof(struct hal_cmd_quad_uv_nocolor, color) == 0x10, "hal_cmd_quad_uv_nocolor.color must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_quad_uv_nocolor, u0) == 0x14, "hal_cmd_quad_uv_nocolor.u0 must be at +0x14");
_Static_assert(offsetof(struct hal_cmd_overlay_quad, color) == 0x24, "hal_cmd_overlay_quad.color must be at +0x24");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, originX) == 0x08, "hal_cmd_heightmap_data.originX must be at +0x08");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, lod) == 0x10, "hal_cmd_heightmap_data.lod must be at +0x10");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, colorLOD) == 0x15, "hal_cmd_heightmap_data.colorLOD must be at +0x15");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, blendWeights) == 0x16, "hal_cmd_heightmap_data.blendWeights must be at +0x16");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, tileSize) == 0x20, "hal_cmd_heightmap_data.tileSize must be at +0x20");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, meshStep) == 0x22, "hal_cmd_heightmap_data.meshStep must be at +0x22");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, heightmapData) == 0x24, "hal_cmd_heightmap_data.heightmapData must be at +0x24");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, colorData) == 0x28, "hal_cmd_heightmap_data.colorData must be at +0x28");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, materialIndex) == 0x2C, "hal_cmd_heightmap_data.materialIndex must be at +0x2C");
_Static_assert(offsetof(struct hal_cmd_heightmap_data, sortFlags) == 0x2E, "hal_cmd_heightmap_data.sortFlags must be at +0x2E");
_Static_assert(offsetof(struct hal_cmd_heightmap, data) == 0x04, "hal_cmd_heightmap.data must be at +0x04");
_Static_assert(offsetof(struct hal_cmd_light, data) == 0x04, "hal_cmd_light.data must be at +0x04");

/* ------------------------------------------------------------------ */
/*  Block allocator + lifecycle primitives                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate a fresh command block (0x1008 B) and chain it to the current draw-list tail.
 * @return Pointer to the new block. @c block->data is the write area.
 *
 * Original: hal.c
 */
struct hal_command_block *hal_AllocCommandBlock_569E70(void);

/**
 * @brief Walk a singly-linked chain (via @c next pointer at offset 0) and @c gsys_free each node.
 * @param head First node, or NULL.
 * @details Accepts NULL.
 */
void __fastcall hal_FreeLinkedList_569EE0(void *head);

/**
 * @brief Recover the block header from a pointer that lives inside @c block->data[0] (or at @c
 *        &block->data[0] exactly).
 * @param cmdPtr Write pointer that was returned by the most recent @c
 *       hal_AllocCommandBlock_569E70()->data.
 * @return Owning @c hal_command_block.
 */
struct hal_command_block *__fastcall hal_CmdPtrToBlock_569F00(char *cmdPtr);

/**
 * @brief Reset the cache-state word (+0x2C) of an object to 0.
 * @param self HAL object or hal_cache_ref view of its head (ECX).
 * @return Always 1 (ignored by callers).
 * @details Flags and command blocks are untouched.
 */
char __fastcall hal_ClearCacheRef_56E960(struct hal_object *self);

/**
 * @brief Finalize the current command list by writing the @c 0x00 end-of-list terminator.
 * @return Always 1.
 * @details Calls @ref hal_EmitPassCommands_56E340 and the debug-text flusher first. Handles the
 *          block-boundary check: if the terminator byte would overflow the current block, writes @c
 *          0xFF (block-chain marker), allocates a fresh block, then writes @c 0x00 at its @c data[0].
 */
char hal_EndCommandList_56E780(void);

/**
 * @brief Commit one render pass: emit accumulated per-viewport command groups then reset per-frame
 *        state for the next pass.
 * @return Always 1.
 * @details Two-step: @ref hal_EmitPassCommands_56E340 + @ref hal_ClearFrameState_56A1C0. Used between
 *          each of the render passes to flush accumulated state.
 */
char hal_FlushPass_56E330(void);

/**
 * @brief Free every deferred block chain from the previous frame.
 * @details Walks @c hal_OldBlockLists_73D7E0[0 .. hal_OldBlockListCount_73D7C0) calling @ref
 *          hal_FreeLinkedList_569EE0 on each. Does NOT reset the count; @ref hal_BeginFrame_56A210
 *          does.
 */
void __cdecl hal_FreeOldCommandBlocks_56E900(void);

/* ------------------------------------------------------------------ */
/*  Bucket-sort helpers (storage lives in hal_command_buckets.c)       */
/* ------------------------------------------------------------------ */

/**
 * @brief Zero the solid-material cache + transparent-bucket tags, reset the frame tag to 1, and clear
 *        both bucket cursors.
 * @details Touches @c hal_SolidMaterialCache_747188, @c hal_TransBucketTags_742D60, @c
 *          hal_CurrentFrameTag_797E60, @c hal_SolidBucketCursor_797E64, @c
 *          hal_TransBucketCursor_796600.
 */
void __stdcall hal_ResetBucketTables_56A2F0(void);

/**
 * @brief Reset the per-pass counters and clear @c hal_TransBuckets_796660.
 */
void hal_ClearFrameState_56A1C0(void);

/* ------------------------------------------------------------------ */
/*  Object bookkeeping helpers                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Stamp the current frame id onto an object descriptor (@c object->frameId), returning the
 *        stamped value.
 * @param object Object to stamp.
 * @return @c hal_CurrentFrameId_790814.
 */
int __fastcall hal_StampFrameId_56BFE0(struct hal_object *object);

/**
 * @brief Initialize per-object vertex-buffer / draw-list pointers.
 * @param object Object to initialize.
 * @details Stamps @c object->frameId, and if @c object->flags has bit 0x08 (cacheable) set, aims @c
 *          hal_FirstBlockCellPtr_741D40 / @c hal_LastBlockCellPtr_743160 at the object's own @c
 *          cachedBlocks / @c cachedDrawList fields, clears them and sets bit 0x10.
 */
void __fastcall hal_InitObjectBuffers_56BFA0(struct hal_object *object);

/**
 * @brief Compute per-object depth normalisation values into the two HAL globals consumed by @ref
 *        hal_EmitRenderMode_56A330.
 * @param view Scene view (near/far clip source).
 * @param distance Object's distance from camera.
 */
void __fastcall hal_SetObjectDistance_56BFF0(struct hal_scene_view *view,
                                             float distance);

/**
 * @brief Reset per-object bucket state + return a fresh bucket-entry pool pointer.
 * @return Pointer into the bucket-entry pool.
 * @details Increments @c hal_CurrentFrameTag (wrapping 0 -> 1), then clears 32 slots each of the solid
 *          material cache and transparent bucket tags (both circular buffers; cursors wrap at 4098 /
 *          1024). Returns @c &hal_BucketEntryPool_790840 -- the caller's write cursor for the
 *          per-object solid/transparent bucket-entry pairs.
 */
void *hal_ResetBucketState_56BE90(void);

/* ------------------------------------------------------------------ */
/*  Emit* primitives -- record writers                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Emit a @ref HAL_CMD_SET_TEXTURE (and possibly @ref HAL_CMD_TEX_ENV) record -- bind a
 *        material's texture.
 * @param cmdPtr Current write cursor.
 * @param materialIndex Slot in @c hal_Materials_79AE80.
 * @param emitFlags Bit 0 = force-blend flavour.
 * @return New write cursor.
 * @details Writes a 4 B SetTexture record carrying @c materialIndex, then (if @c emitFlags bit 0 is
 *          clear) a 4 B TexEnv record whose bytes encode the alpha-test / blend mode derived from the
 *          material. Handles block-boundary spills.
 */
void *__fastcall hal_EmitSetTexture_57C4E0(struct hal_cmd_material *cmdPtr,
                                           uint16_t materialIndex,
                                           char emitFlags);

/**
 * @brief Emit render-state records (blend mode + z-buffer + optional clear-texture) for the solid pass.
 * @param cmdPtr Current write cursor.
 * @param objectFlags Source object's flag word (z-write / z-test bits live here).
 * @param materialIndex Material slot (unused by solid path but kept for signature parity with trans
 *       variant).
 * @param emitFlags Bit 2 = omit texture binding.
 * @return New write cursor.
 */
void *__fastcall hal_EmitRenderSetup_57C590(struct hal_cmd_zbuffer *cmdPtr,
                                            int objectFlags,
                                            uint16_t materialIndex,
                                            char emitFlags);

/**
 * @brief Transparent-pass variant of @ref hal_EmitRenderSetup_57C590.
 * @return New write cursor.
 * @details Same records but with forced blend-enable; @c emitFlags bit 0 routes blend mode selection.
 */
void *__fastcall hal_EmitTransRenderSetup_57C650(struct hal_cmd_zbuffer *cmdPtr,
                                                 int objectFlags,
                                                 uint16_t materialIndex,
                                                 char emitFlags);

/**
 * @brief High-level solid-material dispatch: emit SetTexture (+TexEnv) when the material is textured,
 *        else emit a ClearTexture, then tail into @ref hal_EmitRenderSetup_57C590.
 * @param cmdPtr Current write cursor.
 * @param materialIndex Slot in @c hal_Materials_79AE80.
 * @param objectFlags Host object's flag word.
 * @param emitFlags Bit 2 = force untextured render-setup.
 * @return New write cursor.
 */
void *__fastcall hal_EmitMaterialCmd_56BEF0(void *cmdPtr,
                                            uint16_t materialIndex,
                                            int objectFlags,
                                            char emitFlags);

/**
 * @brief Transparent-pass variant of @ref hal_EmitMaterialCmd_56BEF0.
 * @return New write cursor.
 * @details Forces blend bits on @c emitFlags and tails into @ref hal_EmitTransRenderSetup_57C650
 *          instead of the solid variant.
 */
void *__fastcall hal_EmitTransMaterial_56BF40(void *cmdPtr,
                                              uint16_t materialIndex,
                                              int objectFlags,
                                              int emitFlags);

/**
 * @brief Emit per-region clear records: @ref HAL_CMD_CLIP_RECT (20 B, @c hal_cmd_clip layout) followed
 *        by @ref HAL_CMD_CLEAR (8 B, overlay over the same struct).
 * @param cmdPtr Current write cursor.
 * @param clearColorEnabled Non-zero = clear the colour buffer.
 * @param clearDepthEnabled Non-zero = clear the Z buffer.
 * @return New write cursor.
 * @details Walks @c hal_ClipRegionList_6D01D8 when non-NULL, otherwise synthesises a single region from
 *          the global @c hal_ClipLeft/Top/Right/Bottom scissor edges. Each emitted clear carries the
 *          active @c hal_RenderState.clearColor plus a sentinel @c 0xFF byte that the backend treats as
 *          "all planes".
 */
void *__fastcall hal_EmitClearCommands_56DDA0(void *cmdPtr,
                                              char clearColorEnabled,
                                              char clearDepthEnabled);

/**
 * @brief Emit a 20-byte @ref HAL_CMD_RENDER_MODE record (opcode 0x07) carrying the current render-mode
 *        flags + dither + near/far clip plane clamps.
 * @param cmdPtr Current write cursor.
 * @param objectFlags Source object flag word.
 * @param view Scene view (NULL -> fallback 0.2 / 1.0 clip).
 * @return New write cursor.
 */
void *__fastcall hal_EmitRenderMode_56A330(struct hal_cmd_rendermode *cmdPtr,
                                           unsigned int objectFlags,
                                           struct hal_scene_view *view);

/**
 * @brief Emit a single geometry record (triangle / quad, with or without UV, various flavours).
 * @param cmdPtrRef Caller's write-pos cell (mutated on return).
 * @param submesh Face record (hob_face_header layout).
 * @param object Owning object.
 * @param prevFlags Previous submesh flags (for backface toggle).
 * @param view Scene view.
 * @return Current submesh flags (for caller's next-iter comparison).
 * @details Big switch on @c submesh->flags & 0x38 selects opcode 0x20..0x33.
 */
unsigned int __fastcall hal_EmitGeometry_56A430(void **cmdPtrRef,
                                                unsigned int *submesh,
                                                struct hal_object *object,
                                                char prevFlags,
                                                struct hal_scene_view *view);

/**
 * @brief Emit the command records for one object (may route to the cached-commands fast path if the
 *        object has already been processed this frame).
 * @param worldMatrix Current world matrix.
 * @param localMatrix Scene-to-object matrix (stored by the traversal, EDX).
 * @param object Object to emit.
 * @param view Scene view parameters.
 * @return 1 on success.
 * @details Dispatches to @ref hal_BuildObjectCommands_56C280 when a fresh build is needed; otherwise
 *          appends the cached record list into @c hal_CommandGroups (solid) + @c hal_TransBuckets
 *          (transparent) without re-emitting.
 *
 * Original: hal.c
 */
char __fastcall hal_EmitObjectCommands_56C020(struct math_matrix4x3 *worldMatrix,
                                              struct math_matrix4x3 *localMatrix,
                                              struct hal_object *object,
                                              struct hal_scene_view *view);

/**
 * @brief Emit a 4-vertex billboard quad from a sprite descriptor + world transform.
 * @param cmdPtr Current write cursor.
 * @param spriteDesc Sprite state descriptor.
 * @param worldMatrix Current world matrix.
 * @return New write cursor.
 * @details Handles rotation / scale / UV.
 *
 * Original: hal.c
 */
void **__fastcall hal_EmitBillboardQuad_56C7E0(struct hal_cmd_vertex_set *cmdPtr,
                                               struct hal_sprite_node *spriteDesc,
                                               struct math_matrix4x3 *worldMatrix);

/**
 * @brief Emit commands for one 2D overlay layer (HUD / font tiles).
 * @param overlayLayer Source layer.
 * @param view Scene view (viewport centre is the origin).
 * @details Walks the layer's tile grid, emitting @ref HAL_CMD_OVERLAY_QUAD records (40 B each).
 *          Transparent tiles route to the depth-sorted trans bucket; opaque tiles append to the main
 *          overlay list.
 */
void __fastcall hal_EmitOverlayObject_56D580(struct layer *overlayLayer,
                                             struct hal_scene_view *view);

/* ------------------------------------------------------------------ */
/*  Build* dispatchers                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Select the command builder from the top flag bits of the object.
 * @param worldMatrix Object-to-camera matrix.
 * @param localMatrix Forwarded to the standard builder only.
 * @param object Object to build.
 * @param view Scene view.
 * @return Builder result (1).
 * @details Flag 0x80000 first records the distance. 0x40000000 selects the special builder (wins when
 *          both top flags are set), 0x80000000 the deferred one, neither the standard one.
 */
char __fastcall hal_BuildObjectCommands_56C280(struct math_matrix4x3 *worldMatrix,
                                               struct math_matrix4x3 *localMatrix,
                                               struct hal_object *object,
                                               struct hal_scene_view *view);

/**
 * @brief Compile a standard object into persistent command lists.
 * @param object Object descriptor.
 * @param worldMatrix Optional world transform (NULL -> identity path).
 * @param view Scene view (required when object bit 0x80000 set).
 * @return 1 when built, 0 for a sprite or heightmap object.
 *
 * Original: hal.c
 */
char __fastcall hal_CacheObject_56B4B0(struct hal_object *object,
                                        struct math_matrix4x3 *worldMatrix,
                                        struct hal_scene_view *view);

/**
 * @brief Build the solid and translucent command lists of a standard object.
 * @param worldMatrix Object-to-camera matrix.
 * @param localMatrix Passed in EDX, never read.
 * @param object Standard object (no top flag).
 * @param view Scene view, or NULL for a cached build.
 * @param addToSolidList Nonzero: link the lists into the current frame.
 * @return Always 1.
 *
 * Original: hal.c
 */
char __fastcall hal_BuildStandardCommands_56B560(struct math_matrix4x3 *worldMatrix,
                                                 struct math_matrix4x3 *localMatrix,
                                                 struct hal_object *object,
                                                 struct hal_scene_view *view,
                                                 char addToSolidList);

/**
 * @brief Build the solid and translucent command lists of a billboard object (object flag 0x40000000).
 * @param worldMatrix Object transform.
 * @param object Billboard object.
 * @param view Scene view, passed on to hal_EmitRenderMode_56A330.
 * @return Always 1.
 * @details object->meshGroupList is a hal_sprite_node chain. Translucent sprites (sprite flag 0x100) go
 *          by depth trunc(z * 256 / 64), clamped to 0..511, into hal_TransBucketEntries_741D60; the
 *          emit loop walks slots 1023..0 and every chain to its end. Solid sprites go by key 2 *
 *          texture index + 2; the emit loop takes minKey..maxKey and emits ONLY the chain head of each
 *          key, so other solid sprites sharing the key are dropped. minDepth and maxDepth are computed
 *          and never used.
 *
 * Original: hal.c
 */
char __fastcall hal_BuildSpecialCommands_56C2F0(struct math_matrix4x3 *worldMatrix,
                                                struct hal_object *object,
                                                struct hal_scene_view *view);

/**
 * @brief Build the solid list of a heightmap object.
 * @param worldMatrix Not read.
 * @param object Object with flag 0x80000000.
 * @param view Scene view.
 * @return Always 1.
 *
 * Original: hal.c
 */
char __fastcall hal_BuildDeferredCommands_56CE40(struct math_matrix4x3 *worldMatrix,
                                                 struct hal_object *object,
                                                 struct hal_scene_view *view);

/**
 * @brief Build all command lists of one viewport.
 * @param view Scene view.
 * @return hal_TraverseSceneGraph_56D020 result, 1 when sceneRoot is NULL.
 * @details Clip rect = view centre (centerX / centerY, +0x18 / +0x1C) -/+ viewport size / 2, y shifted
 *          by backHeight. Opens a root list in hal_CommandGroups_73DD20 (object is not written, count
 *          not asserted) and emits: 0x11 begin group; 0x0C viewport (centreX, centreY + backHeight,
 *          width, height); 0x06 with a 64-byte projection built at hal_TransformCursor_73D7C4; clears
 *          when enabled; one-shot border clear; 0x04 clip (clamped to the display, plus near/far); 0x50
 *          per light; 0x00 end.
 */
char __fastcall hal_BuildViewportCommands_56D110(struct hal_scene_view *view);

/**
 * @brief Emit one overlay list and record its range in hal_ViewportInfos_73DC00.
 * @param overlayList First layer, may be NULL.
 * @param view Scene view.
 * @param pass 0 = overlayPass0, nonzero = overlayPass1.
 * @details Follows the chain through layer +0x00, the forward render-list link. Start and End hold
 *          hal_OverlayCommandCount_73DD00 truncated to 16 bits around the walk, so they count only
 *          opaque layers. NULL list: both 0.
 */
void __fastcall hal_BuildOverlayCommands_56D4B0(struct layer *overlayList,
                                                struct hal_scene_view *view,
                                                char pass);

/* ------------------------------------------------------------------ */
/*  Globals -- storage lives in hal_command_buckets.c                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Inclusive last-valid-byte address of the current command
 *        block (i.e. @c (uintptr_t)&block->data[4095]).
 *
 * Checked before every emit.
 *
 * Original address: 0x7ACE80.
 */
extern uintptr_t hal_CommandBlockEnd_7ACE80;

/**
 * @brief Double-buffered heads of the current frame's command chains
 *        (index by @c hal_RenderState.bufferIndex).
 *
 * Original address: 0x743168.
 */
extern struct hal_command_block *hal_VertexBuffers_743168[2];

/**
 * @brief Cell holding the current tail of the draw list (reset each
 *        frame by @c hal_BeginFrame + @c hal_SetActiveBuffers).
 *
 * Original address: 0x73D7D8.
 */
extern struct hal_command_block *hal_LastBlockCell_73D7D8;

/**
 * @brief Indirection through which emit-site code reads / writes the
 *        current tail -- points at @ref hal_LastBlockCell_73D7D8 for
 *        shared frame chains, or at @c object->cachedDrawList for
 *        per-object caches (see @ref hal_InitObjectBuffers_56BFA0).
 *
 * Original address: 0x743160.
 */
extern struct hal_command_block **hal_LastBlockCellPtr_743160;

/**
 * @brief Indirection to the cell holding the current chain's head
 *        -- points at @c &hal_VertexBuffers_743168[bufferIndex] for
 *        shared chains, or at @c object->cachedBlocks for per-object
 *        caches.
 *
 * Original address: 0x741D40.
 */
extern struct hal_command_block **hal_FirstBlockCellPtr_741D40;

/**
 * @brief Deferred-free chain heads -- each frame's retired chain gets
 *        appended here by the traversal code and freed by
 *        @ref hal_FreeOldCommandBlocks_56E900 at the start of the next
 *        present.
 *
 * Original address: 0x73D7E0.
 */
extern void *hal_OldBlockLists_73D7E0[256];

/**
 * @brief Count of entries in @ref hal_OldBlockLists_73D7E0.
 *
 * Original address: 0x73D7C0.
 */
extern int hal_OldBlockListCount_73D7C0;

/**
 * @brief Per-frame render command pointer -- the chain head handed to
 *        the backend's @c ExecuteCommandList slot at
 *        @c hal_PresentFrame_56E7E0 time.
 *
 * Original address: 0x73D7C8.
 */
extern void *hal_RenderCmdPtr_73D7C8;

/**
 * @brief Frame id stamped on each object processed this frame (used
 *        by the cached-command fast path in
 *        @ref hal_EmitObjectCommands_56C020).
 *
 * Original address: 0x790814.
 */
extern int hal_CurrentFrameId_790814;

/**
 * @brief Rolling frame tag (1..255, skipping 0) used by the bucket
 *        cache invalidation.
 *
 * Original address: 0x797E60.
 */
extern uint8_t hal_CurrentFrameTag_797E60;

/**
 * @brief Solid-bucket frame tags, one byte per bucket. Compared against
 *        @ref hal_CurrentFrameTag_797E60 to decide whether the slot's
 *        bucket head is live.
 *
 * Original address: 0x747188.
 */
extern uint8_t hal_SolidMaterialCache_747188[4098];

/**
 * @brief Cursor into @ref hal_SolidMaterialCache_747188 -- circular,
 *        wraps at 4098.
 *
 * Original address: 0x797E64.
 */
extern int hal_SolidBucketCursor_797E64;

/**
 * @brief Solid bucket chain heads, index 0/1 untextured, else
 *        2 * texture index + 2, bit 0 set for faces that carry colours.
 *
 * Original address: 0x743180.
 */
extern struct hal_bucket_entry *hal_SolidBuckets_743180[4098];

/**
 * @brief CommandGroups -- solid-pass group table (append-only per
 *        frame). Entry type: @c hal_command_group (16 B).
 *
 * Original address: 0x73DD20.
 */
extern struct hal_command_group hal_CommandGroups_73DD20[1024];

/**
 * @brief Write cursor into @ref hal_CommandGroups_73DD20 (reset each
 *        frame by @ref hal_ClearFrameState_56A1C0).
 *
 * Original address: 0x743174.
 */
extern int hal_SolidListCount_743174;

/**
 * @brief Per-depth-bin transparent-bucket entries (depth-sorted back-
 *        to-front for correct alpha blending).
 *
 * Depth-bin index range is 0..1023 (clamp(depth, 0..511) | optional
 * 0x200 flag bit), so the table holds 1024 entries -- it spans
 * 0x741D60..0x742D5F in the binary.
 *
 * Original address: 0x741D60.
 */
extern int hal_TransBucketEntries_741D60[1024];

/**
 * @brief Per-depth frame-tag cache for trans buckets.
 *
 * Original address: 0x742D60.
 */
extern uint8_t hal_TransBucketTags_742D60[1024];

/**
 * @brief Cursor into @ref hal_TransBucketTags_742D60 -- circular, wraps
 *        at 1024.
 *
 * Original address: 0x796600.
 */
extern int hal_TransBucketCursor_796600;

/**
 * @brief Active trans-entry count -- index into
 *        @ref hal_TransEntryPool_797E80.
 *
 * Original address: 0x796654.
 */
extern int hal_TransListCount_796654;

/**
 * @brief Per-frame trans-entry allocator pool (up to 512 entries).
 *
 * Original address: 0x797E80.
 */
extern struct hal_trans_entry hal_TransEntryPool_797E80[512];

/**
 * @brief Per-viewport bucket pool heads (96 slots per viewport).
 *
 * Original address: 0x796660. Size 96 * num-viewports.
 */
extern struct hal_trans_entry *hal_TransBuckets_796660[1536];

/**
 * @brief Overlay-specific command count + entry table. Populated by
 *        @ref hal_BuildOverlayCommands_56D4B0 via
 *        @ref hal_EmitOverlayObject_56D580; consumed by
 *        @c hal_EmitPassCommands_56E340. Nothing bounds the count.
 *
 * Original addresses: 0x73DD00 / 0x7481A0 (0x7481A0..0x7482A0).
 */
extern int hal_OverlayCommandCount_73DD00;
extern int hal_OverlayCommands_7481A0[64];

/**
 * @brief Count of transparent-pass objects registered this frame --
 *        not quite the same as @ref hal_TransCount_7905D8 (that one is
 *        the individual-submesh counter).
 *
 * Original address: 0x7905D8.
 */
extern int hal_TransCount_7905D8;

/**
 * @brief Viewport count -- index into @ref hal_TransBuckets_796660's
 *        per-viewport slab.
 *
 * Original address: 0x73D7BC.
 */
extern int hal_ViewportCount_73D7BC;

/**
 * @brief Object-render-count stats -- incremented by
 *        @ref hal_EmitObjectCommands_56C020 per frame.
 *
 * Original address: 0x73D7B0.
 */
extern int hal_ObjectCount_73D7B0;

/**
 * @brief Triangle, heightmap tile and vertex count stats.
 */
extern int hal_TriangleCount_73D7B4;     /**< 0x73D7B4. */
extern int hal_HeightmapTileCount_73D7B8;    /**< 0x73D7B8. */
extern int hal_VertexCount_797E68;       /**< 0x797E68. */

/**
 * @brief Normalised depth + near-clip ratio that
 *        @ref hal_EmitRenderMode_56A330 reads when writing
 *        @ref HAL_CMD_RENDER_MODE. Both are seeded by
 *        @ref hal_SetObjectDistance_56BFF0.
 */
extern float hal_ObjectDepthNorm_743164;  /**< 0x743164. */
extern float hal_ObjectNearRatio_7482A0;  /**< 0x7482A0. */

/* ------------------------------------------------------------------ */
/*  Test-only API                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Test-only: reset every command-buffer global to its power-up
 *        state (head/tail pointers NULL, cursors 0, old-block list
 *        empty, @c CommandBlockEnd = 0).
 *
 * Drives the test harness -- cmocka cases can start from a clean slate
 * without running the full @c hal_InitState orchestration. Not called
 * by production code.
 */
void hal_test_ResetCommandBuffer(void);

#ifdef __cplusplus
}
#endif
