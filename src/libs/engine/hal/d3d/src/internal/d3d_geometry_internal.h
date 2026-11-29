#pragma once

/**
 * @file d3d_geometry_internal.h
 * @brief Private types, globals and prototypes of the D3D software
 *        geometry pipeline (command dispatcher, transform / project /
 *        clip, triangle / quad / billboard / heightmap drawing, clear,
 *        clip rectangle). Bodies live in @c d3d_render.c; the
 *        dispatcher adapter in @c d3d_backend.c also uses them.
 *
 * Types (@c d3d_screen_vertex / @c d3d_clip_vertex / @c hal_tri_sort_entry)
 * are defined here rather than in @c d3d/types.h because they are
 * backend-internal -- no external caller ever touches them.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include "hal/command.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Core vertex / sort types                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Int16-quantised vertex (typelib 760). 8 B.
 *
 * TransformVertices's @c isFloat == 0 path reads this shape and
 * dequantises each component by @c d3d_Int16Scale_63C1D0 before
 * applying the world-view-projection. @c hal_vertex_float (3 floats,
 * 12 B) is the sibling shape for the float path; it lives in
 * @c hal/types.h.
 */
struct hal_vertex_int16 {
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t _pad;
};
_Static_assert(sizeof(struct hal_vertex_int16) == 8, "hal_vertex_int16 must be 8 bytes");

/**
 * @brief Screen-space @c D3DFVF_TLVERTEX -- 8 floats, 32 B.
 *
 * Handed directly to @c IDirect3DDevice3::DrawPrimitive with vertex
 * type 0x1C4 (@c D3DFVF_XYZRHW | @c D3DFVF_DIFFUSE | @c D3DFVF_SPECULAR |
 * @c D3DFVF_TEX1).
 *
 * Original: d3d_screen_vertex (typelib index 757, 0x20 B).
 */
struct d3d_screen_vertex {
    float    sx;       /**< +0x00: screen X. */
    float    sy;       /**< +0x04: screen Y. */
    float    sz;       /**< +0x08: screen Z (or @c WBufferScale if W-buffer on). */
    float    rhw;      /**< +0x0C: 1/w (or @c WBufferBias if W-buffer on). */
    D3DCOLOR diffuse;  /**< +0x10: ARGB (+0x10 B, +0x11 G, +0x12 R, +0x13 A). */
    D3DCOLOR specular; /**< +0x14: ARGB (top byte = fog alpha). */
    float    tu;       /**< +0x18: texture U. */
    float    tv;       /**< +0x1C: texture V. */
};

_Static_assert(sizeof(struct d3d_screen_vertex) == 0x20,
               "d3d_screen_vertex must be 32 B (D3DFVF_TLVERTEX stride)");

/**
 * @brief Clip-space vertex -- 9 floats + clip flags byte, 40 B.
 *
 * Filled by @c d3d_TransformVertices (xyzw in clip space) then
 * @c d3d_ProjectVertex (ndcX / ndcY / invW / clipFlags).
 *
 * Original: d3d_clip_vertex (typelib index 758, 0x28 B).
 */
struct d3d_clip_vertex {
    float   x;         /**< +0x00: clip X (post world-view-proj). */
    float   y;         /**< +0x04: clip Y. */
    float   z;         /**< +0x08: clip Z. */
    float   w;         /**< +0x0C: clip W. */
    float   tu;        /**< +0x10: texture U (copied from cmd stream). */
    float   tv;        /**< +0x14: texture V. */
    float   ndcX;      /**< +0x18: post-project NDC X. */
    float   ndcY;      /**< +0x1C: post-project NDC Y. */
    float   invW;      /**< +0x20: 1 / w. */
    uint8_t clipFlags; /**< +0x24: 6-bit frustum-outcode mask. */
    uint8_t _pad25[3]; /**< +0x25..+0x27: padding to 40 B total. */
};

_Static_assert(sizeof(struct d3d_clip_vertex) == 0x28,
               "d3d_clip_vertex must be 40 B");

/**
 * @brief Depth-sorted triangle entry. 24 B, list in
 *        @c d3d_TriSortList_6D1AE8.
 *
 * Original: hal_tri_sort_entry (typelib index 772).
 */
struct hal_tri_sort_entry {
    int16_t  next;       /**< +0x00: next slot index, -1 = end. */
    int16_t  prev;       /**< +0x02: prev slot index, -1 = head. */
    int      vtx0;       /**< +0x04: vertex index 0. */
    int      vtx1;       /**< +0x08: vertex index 1. */
    int      vtx2;       /**< +0x0C: vertex index 2. */
    float    sortKey;    /**< +0x10: average clip-space Z. */
    uint8_t  noCull;     /**< +0x14: 1 = edge-stitch triangle, drawn with D3DCULL_NONE. */
    char     _pad15[3];  /**< +0x15..+0x17: pad. */
};

_Static_assert(sizeof(struct hal_tri_sort_entry) == 0x18,
               "hal_tri_sort_entry must be 24 B (3 KiB total list)");
_Static_assert(offsetof(struct hal_tri_sort_entry, noCull) == 0x14,
               "hal_tri_sort_entry.noCull must be at +0x14");

/* ------------------------------------------------------------------ */
/*  Scratch rasterizer vertices (0x6D1520..)                           */
/* ------------------------------------------------------------------ */

/** @brief Triangle / quad scratch vertices handed to @c DrawPrimitive
 *  when the primitive is wholly inside the frustum. One contiguous
 *  block: RenderTriangle / RenderQuad pass @c &[0] with a vertex count
 *  of 3 / 4. */
extern struct d3d_screen_vertex d3d_RasterVtx_6D1520[4];
#define d3d_RasterVtx1_6D1540 (d3d_RasterVtx_6D1520[1])
#define d3d_RasterVtx2_6D1560 (d3d_RasterVtx_6D1520[2])
#define d3d_RasterVtx3_6D1580 (d3d_RasterVtx_6D1520[3])

/** @brief 4-vertex billboard fan (@c DrawBillboard). */
extern struct d3d_screen_vertex d3d_BillboardVtx_6D18F8[4];

/** @brief Clip-output buffer -- up to 9 screen vertices produced by
 *  @c d3d_ClipTriangle. */
extern struct d3d_screen_vertex d3d_ClipOutputVerts_6D19C8[9];

/* ------------------------------------------------------------------ */
/*  Clip index ping-pong lists                                         */
/* ------------------------------------------------------------------ */

/** @brief First clip-index list (10 ints, -1 terminated). Slots [0..2]
 *  are seeded by RenderTriangle / RenderQuad, [3] = -1. The address of
 *  element [3] is also the end of the DrawBillboard vertex walk
 *  (= &d3d_BillboardVtx_6D18F8[4].rhw). */
extern int d3d_ClipIdxList_6D1978[10];

/** @brief Second clip-index list (ping-pong partner), 10 ints. */
extern int d3d_ClipIdxAlt_6D19A0[10];

/* ------------------------------------------------------------------ */
/*  Tri-sort list                                                      */
/* ------------------------------------------------------------------ */

/** @brief Sorted triangle list for the heightmap pass. 128 * 24 B. The
 *  insert does not bound the count: a large grid writes past the end
 *  into the following data (d3d_DDState_6D26E8), as in the original. */
extern struct hal_tri_sort_entry d3d_TriSortList_6D1AE8[128];

_Static_assert(sizeof(d3d_TriSortList_6D1AE8) == 3072,
               "TriSortList storage must be exactly 3 KiB");

extern int16_t d3d_TriSortHead_6D18A8;   /**< last inserted slot (search start). */
extern int16_t d3d_TriSortCursor_6D18AA; /**< search cursor. */
extern int16_t d3d_TriSortCount_6D18AC;  /**< allocation counter (unbounded). */
extern int16_t d3d_TriSortTail_6D18AE;   /**< tail-slot index. */

/** @brief Sort-direction toggle (0 / 1). */
extern uint8_t d3d_TriSortFlags_6D18F0;

/* ------------------------------------------------------------------ */
/*  Transform / projection state                                       */
/* ------------------------------------------------------------------ */

/** @brief World-view-projection matrix (opcode 0x05). Storage in hal. */
extern struct math_matrix4x4 d3d_WorldViewProjMatrix_6D18B0;

/** @brief View-projection pointer (opcode 0x06). Storage in hal. */
extern struct math_matrix4x4 *d3d_ViewProjMatrix_6D151C;

/** @brief Vertex count of the last TransformVertices call; ClipTriangle
 *  appends generated vertices from this index on. */
extern int d3d_TransformedCount_73A758;

/* ------------------------------------------------------------------ */
/*  rodata floats + plane-mask table (0x63C1C8..0x63C1DB)              */
/* ------------------------------------------------------------------ */

/** @brief 1.0f: far-plane outcode limit and numerator of invW. */
extern const float d3d_NearClipFloat_63C1C8;

/** @brief 255.0f: vertex-fog byte base. */
extern const float d3d_FogMaxValue_63C1CC;

/** @brief 1.0f / 256.0f: hal_vertex_int16 dequantisation scale. */
extern const float d3d_Int16Scale_63C1D0;

/** @brief Frustum plane-outcode masks in clip order: 0x20 (z >= 0),
 *  0x02 (x <= w), 0x04 (x >= -w), 0x08 (y <= w), 0x10 (y >= -w),
 *  0x01 (z <= 1), then two zero bytes. */
extern const uint8_t d3d_ClipPlaneMasks_63C1D4[8];

/* ------------------------------------------------------------------ */
/*  W-buffer / default-diffuse / billboard / tex-coord globals         */
/* ------------------------------------------------------------------ */

/** @brief W-buffer constant written to @c sz when the W-buffer is on
 *  (opcode 0x07). */
extern float d3d_WBufferScale_73A73C;

/** @brief W-buffer constant written to @c rhw when the W-buffer is on. */
extern float d3d_WBufferBias_73A738;

/** @brief Single diffuse colour written by @c SetVertexAttribs and used
 *  when a primitive has no per-vertex colours. */
extern D3DCOLOR d3d_DefaultDiffuse_73A754;

/** @brief Texture bound by the last opcode 0x0F. */
extern struct d3d_texture *d3d_CurrentTexture_73A760;

/** @brief Material bound by the last opcode 0x0A / 0x0F. */
extern struct hal_material *d3d_CurrentMaterial_73A75C;

/** @brief Texture coordinate transform of the bound texture:
 *  tu = (u + d3d_TexUBias_73A764) * d3d_TexUScale_73A76C, tv likewise.
 *  Selected on opcode 0x0F from the texture's set 0 or set 1 (flag 0x40). */
extern float d3d_TexUBias_73A764;
extern float d3d_TexVBias_73A768;
extern float d3d_TexUScale_73A76C;
extern float d3d_TexVScale_73A770;

/** @brief Viewport origin (opcode 0x0C), added after the NDC scale. */
extern float d3d_BillboardX_73A774;
extern float d3d_BillboardY_73A778;

/** @brief Viewport half extents (opcode 0x0C: w * 0.5f, h * 0.5f). */
extern float d3d_BillboardHalfW_73A77C;
extern float d3d_BillboardHalfH_73A780;

/* ------------------------------------------------------------------ */
/*  Typed @c DrawPrimitive function-pointer cast helper                */
/* ------------------------------------------------------------------ */

/**
 * @brief Signature of @c IDirect3DDevice3::DrawPrimitive (vtbl+0x70).
 */
typedef HRESULT (__stdcall *d3d_draw_primitive_fn)(
        IDirect3DDevice3 *device,
        D3DPRIMITIVETYPE  primitiveType,
        DWORD             vertexType,   /* D3DFVF_TLVERTEX (0x1C4). */
        LPVOID            vertices,
        DWORD             vertexCount,
        DWORD             flags);       /* D3DDP_DONOTLIGHT | DONOTCLIP |
                                         * DONOTUPDATEEXTENTS (0x1C). */

/* ------------------------------------------------------------------ */
/*  Render object file prototypes (d3d_render.c), address order        */
/* ------------------------------------------------------------------ */

/* __thiscall functions of the original are declared __fastcall: the
 * first argument travels in ECX, the remaining ones (floats or
 * pointers) on the stack, callee cleanup -- the same ABI. */

HRESULT __fastcall d3d_SetProjection_5789B0(IDirect3DDevice3 *device,
                                            float nearPlane,
                                            float farNearRatio);

HRESULT __cdecl d3d_FlipSurface_578C10(void);

char __fastcall d3d_DispatchCommandsThunk_578C50(struct hal_cmd_header *cmdPtr);

char __fastcall d3d_DispatchCommands_578C60(struct hal_cmd_header *cmdPtr);

void __cdecl d3d_TransformVertices_5796B0(float *vertices, int count,
                                          char isFloat);

void __cdecl d3d_ProjectVertex_5798D0(struct d3d_screen_vertex *screenVtx,
                                      struct d3d_clip_vertex *clipVtx);

void __fastcall d3d_DrawBillboard_579A30(struct hal_vertex_color *color,
                                         float x0, float y0,
                                         float x1, float y1,
                                         float u0, float v0,
                                         float u1, float v1);

void __fastcall d3d_DrawTriangle_579D10(struct hal_cmd_tri *cmd);

void __fastcall d3d_RenderTriangle_579D80(uint16_t idx0, uint16_t idx1,
                                          uint16_t idx2,
                                          char hasUV, char hasDiffuse);

void __fastcall d3d_ClipTriangle_579F40(char hasUV, char hasDiffuse);

/** @brief Write the diffuse colour of 3 or 4 screen vertices for a coloured triangle / quad command.
 *  Quirk: the original passes the colour block in EDX (__userpurge); the port is __fastcall, vertices and colour
 *  block first, then flags, vtxIndices and normalData on the stack. */
void __fastcall d3d_SetVertexColors_57A4A0(struct d3d_screen_vertex **vertices,
                                           const struct hal_vertex_color *colors,
                                           int flags,
                                           uint16_t *vtxIndices,
                                           void *normalData);

void __fastcall d3d_DrawTriangleUV_57A730(struct hal_cmd_tri_uv *cmd);

void __fastcall d3d_DrawTriangleUVNoColor_57A7E0(struct hal_cmd_tri_uv_nocolor *cmd);

void __fastcall d3d_SetVertexAttribs_57A850(struct hal_vertex_color *color,
                                            int flags,
                                            uint16_t *vtxIndices,
                                            void *normalData);

void __fastcall d3d_DrawQuad_57A920(struct hal_cmd_quad_ext *cmd);

void __fastcall d3d_RenderQuad_57A9B0(uint16_t idx0, uint16_t idx1,
                                      uint16_t idx2, uint16_t idx3,
                                      char hasUV, char hasDiffuse);

void __fastcall d3d_DrawQuadSimple_57AC10(struct hal_cmd_quad *cmd);

void __fastcall d3d_DrawQuadUV_57AC50(struct hal_cmd_quad_uv *cmd);

void __fastcall d3d_DrawQuadUVNoColor_57AD10(struct hal_cmd_quad_uv_nocolor *cmd);

void __fastcall d3d_DrawHeightmapMesh_57AD80(struct hal_cmd_heightmap_data *data,
                                             char hasUV);

void __fastcall d3d_AddSortedTriangle_57B1E0(int idx0, int idx1, int idx2,
                                             uint8_t noCull);

void __fastcall d3d_ExecuteSetClipRect_57B420(struct hal_cmd_clip *cmd);

void __fastcall d3d_ClearRect_57B550(uint16_t left, uint16_t top,
                                     uint16_t right, uint16_t bottom);

void __fastcall d3d_ExecuteClear_57B640(struct hal_cmd_clear *cmd);

#ifdef __cplusplus
}
#endif
