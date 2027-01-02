#pragma once

/**
 * @file glide_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        glide.lib translation units.
 *
 * glide.lib is the 3dfx Glide 2.x rendering backend (the HAL's Voodoo/Glide
 * device path). It owns the TMU texture-memory allocator, the texture/palette
 * catalog + pixel-format conversion dispatcher, the command-buffer interpreter
 * (glide_DispatchCommands), the vertex transform / frustum-clip / rasteriser
 * front-end (triangles, quads, billboards, height-map meshes), the fog + gamma
 * state, and the glide2x.dll loader + device enumeration.
 *
 * It uses math.lib (4x4-by-4x3 matrix multiply) via math's public headers +
 * a ProjectReference. The 3dfx Glide 2.x API (grGlideInit, grSstWinOpen,
 * grDrawTriangle, grTexDownloadMipMap, ...) is CALLED through the resolved
 * function-pointer vtable @c glide_api_6D1330; the SDK <glide.h> supplies the
 * real Fx / Gr* types (FxU32, GrTexInfo, GrLfbInfo_t, GrHwConfiguration, ...).
 * Every other callee -- hal, gsys, app/boot, dd -- is declared @c extern here
 * and resolves at the final EXE link.
 *
 * Original source file: Glide.c (D:\Scoundrel\Code\RoguePC\src\Hal\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include <windows.h>

/* The 3dfx Glide 2.x SDK header. Only Fx/Gr* type definitions are consumed
   here (the API entry points are called through glide_api_6D1330). Wrapped to
   suppress the SDK's non-conforming-at-/W4 constructs. */
/* The SDK's 3dfx.h gates its export macros on __MSC__ (its name for the
   Microsoft compiler); modern MSVC only defines _MSC_VER, so define __MSC__
   to route 3dfx.h into the extern/__stdcall branch and avoid its #warning. */
#ifndef __MSC__
#define __MSC__ 1
#endif
#pragma warning(push)
#pragma warning(disable : 4201) /* nameless struct/union in GrHwConfiguration */
#pragma warning(disable : 4820) /* padding added after struct member         */
#include <glide.h>
#pragma warning(pop)

#include "math/types.h"
#include "math/matrix.h"

#include "glide/glide.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  HAL command / render struct mirrors (byte-faithful; not owned)     */
/* ================================================================== */

/** @brief Command-stream opcode header. Original: hal_cmd_header. */
struct hal_cmd_header
{
    uint8_t id;
};
_Static_assert(sizeof(struct hal_cmd_header) == 1, "hal_cmd_header must be 1 bytes");

/** @brief Chained 4 KiB command block. Original: hal_command_block. */
struct hal_command_block
{
    struct hal_command_block *next;
    struct hal_command_block *prev;
    char data[4096];
};
_Static_assert(sizeof(struct hal_command_block) == 4104, "hal_command_block must be 4104 bytes");

/** @brief RGBA byte quad written per screen vertex. Original: hal_vertex_color. */
struct hal_vertex_color
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_vertex_color) == 4, "hal_vertex_color must be 4 bytes");

/** @brief RGBA byte quad of a one-colour record. Original: hal_color_rgba. */
struct hal_color_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");

/** @brief Active display-mode geometry. Original: hal_display_state. */
struct hal_display_state
{
    int16_t  width;        /* +0x00 */
    int16_t  height;       /* +0x02 */
    int16_t  backHeight;   /* +0x04 */
    int16_t  totalHeight;  /* +0x06 */
    float    aspectRatio;  /* +0x08 */
    int16_t  bpp;          /* +0x0C */
    int16_t  _pad0E;       /* +0x0E */
    int      ditherMode;   /* +0x10 */
};
_Static_assert(sizeof(struct hal_display_state) == 20, "hal_display_state must be 20 bytes");

/** @brief Video-resolution descriptor (6 B). Original: hal_resolution. */
struct hal_resolution
{
    uint16_t x;
    uint16_t y;
    uint8_t  bpp;
    char     field_5;
};
_Static_assert(sizeof(struct hal_resolution) == 6, "hal_resolution must be 6 bytes");

/** @brief HAL device-enumeration record. Original: hal_device_list. */
struct hal_device_list
{
    uint8_t  sst_count;
    uint8_t  device_type[4];
    uint8_t  board_index[4];       /* +0x05: device / board index per slot. */
    uint8_t  resolutions_count[4]; /* +0x09: mode count per slot. */
    uint8_t  _pad0D[3];
    struct hal_resolution *resolutions[4];
    char     driver_name[4][256];
    GUID     device_guid[4];
};
_Static_assert(sizeof(struct hal_device_list) == 1120, "hal_device_list must be 1120 bytes");
_Static_assert(offsetof(struct hal_device_list, board_index) == 0x05, "hal_device_list.board_index must be at +0x05");
_Static_assert(offsetof(struct hal_device_list, resolutions_count) == 0x09, "hal_device_list.resolutions_count must be at +0x09");
_Static_assert(offsetof(struct hal_device_list, resolutions) == 0x10, "hal_device_list.resolutions must be at +0x10");

/** @brief Surface-lock descriptor. Original: hal_lock_info. */
struct hal_lock_info
{
    void    *pixels;
    uint16_t width;
    uint16_t height;
    int      stride;
    int      formatFlags;
    uint8_t  bitsPerPixel;
    uint8_t  rShift;
    uint8_t  rBits;
    uint8_t  gShift;
    uint8_t  gBits;
    uint8_t  bShift;
    uint8_t  bBits;
    uint8_t  aShift;
    uint8_t  aBits;
};
_Static_assert(sizeof(struct hal_lock_info) == 28, "hal_lock_info must be 28 bytes");

/** @brief Material catalog entry (packed, 36 B). Original: hal_material. */
#pragma pack(push, 1)
struct hal_material
{
    int16_t  type;          /* +0x00 */
    uint16_t index;         /* +0x02 texture-catalog slot index */
    float    ambient;       /* +0x04 */
    float    diffuse;       /* +0x08 */
    float    specular;      /* +0x0C */
    uint8_t  shininess;     /* +0x10 */
    int16_t  field_11;      /* +0x11 (unaligned in binary) */
    char     field_13;      /* +0x13 */
    char     name[16];      /* +0x14 */
};
_Static_assert(sizeof(struct hal_material) == 36, "hal_material must be 36 bytes");
#pragma pack(pop)

/** @brief Source-texture descriptor. Original: hal_tex_info. */
struct hal_tex_info
{
    uint8_t *data;
    int      field_4;
    int      field_8;
    int      field_C;
    int      field_10;
    int      field_14;
    int      field_18;
    int      field_1C;
    int      palette_offset;
    char    *name;
    int16_t  width;
    int16_t  height;
    int      texture_format;
    char     transparentColorR;
    char     transparentColorG;
    char     transparentColorB;
    char     transparentColorA;
};
_Static_assert(sizeof(struct hal_tex_info) == 52, "hal_tex_info must be 52 bytes");

/** @brief Triangle draw command (opcodes 0x20 / 0x22). Original: hal_cmd_tri. */
struct hal_cmd_tri
{
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;
    uint16_t vtx0;
    uint16_t vtx1;
    uint16_t vtx2;
    uint16_t normals[3];
};
_Static_assert(sizeof(struct hal_cmd_tri) == 20, "hal_cmd_tri must be 20 bytes");

/** @brief Triangle + per-vertex colour + UV (opcode 0x21). Original: hal_cmd_tri_uv. */
struct hal_cmd_tri_uv
{
    struct hal_cmd_tri base;
    struct hal_vertex_color vertexColors[3];
    float u0;
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
};
_Static_assert(sizeof(struct hal_cmd_tri_uv) == 56, "hal_cmd_tri_uv must be 56 bytes");

/** @brief Triangle + UV, no per-vertex colour (opcode 0x23). Original: hal_cmd_tri_uv_nocolor. */
struct hal_cmd_tri_uv_nocolor
{
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;
    uint16_t vtx0;
    uint16_t vtx1;
    uint16_t vtx2;
    uint16_t normal;
    struct hal_color_rgba color;
    float u0;
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
};
_Static_assert(sizeof(struct hal_cmd_tri_uv_nocolor) == 44, "hal_cmd_tri_uv_nocolor must be 44 bytes");

/** @brief Quad head (opcodes 0x30 / 0x31). Original: hal_cmd_quad. */
struct hal_cmd_quad
{
    struct hal_cmd_header header;
    char     _pad01[3];
    int      flags;
    uint16_t vtx0;
    uint16_t vtx1;
    uint16_t vtx2;
    uint16_t vtx3;
    uint16_t normals[4];
};
_Static_assert(sizeof(struct hal_cmd_quad) == 24, "hal_cmd_quad must be 24 bytes");

/** @brief Quad, one colour (opcode 0x32). Original: hal_cmd_quad_simple. */
struct hal_cmd_quad_simple
{
    struct hal_cmd_header header;
    char     _pad01;
    uint16_t normal;
    int      flags;
    uint16_t vtx0;
    uint16_t vtx1;
    uint16_t vtx2;
    uint16_t vtx3;
    struct hal_color_rgba color;
};
_Static_assert(sizeof(struct hal_cmd_quad_simple) == 20, "hal_cmd_quad_simple must be 20 bytes");

/** @brief Quad + per-vertex colour (opcode 0x30). Original: hal_cmd_quad_ext. */
struct hal_cmd_quad_ext
{
    struct hal_cmd_quad base;
    struct hal_vertex_color vertexColors[4];
};
_Static_assert(sizeof(struct hal_cmd_quad_ext) == 40, "hal_cmd_quad_ext must be 40 bytes");

/** @brief Quad + per-vertex colour + UV (opcode 0x31). Original: hal_cmd_quad_uv. */
struct hal_cmd_quad_uv
{
    struct hal_cmd_quad base;
    struct hal_vertex_color vertexColors[4];
    float u0;
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
    float u3;
    float v3;
};
_Static_assert(sizeof(struct hal_cmd_quad_uv) == 72, "hal_cmd_quad_uv must be 72 bytes");

/** @brief Quad + UV, no per-vertex colour (opcode 0x33). Original: hal_cmd_quad_uv_nocolor. */
struct hal_cmd_quad_uv_nocolor
{
    struct hal_cmd_header header;
    char     _pad01;
    uint16_t normal;
    int      flags;
    uint16_t vtx0;
    uint16_t vtx1;
    uint16_t vtx2;
    uint16_t vtx3;
    struct hal_color_rgba color;
    float u0;
    float v0;
    float u1;
    float v1;
    float u2;
    float v2;
    float u3;
    float v3;
};
_Static_assert(sizeof(struct hal_cmd_quad_uv_nocolor) == 52, "hal_cmd_quad_uv_nocolor must be 52 bytes");

/** @brief Z-sorted triangle-list node (128 slots). Original: hal_tri_sort_entry. */
struct hal_tri_sort_entry
{
    int16_t  next;
    int16_t  prev;
    int      vtx0;
    int      vtx1;
    int      vtx2;
    float    sortKey;
    uint8_t  backface;
    char     _pad15[3];
};
_Static_assert(sizeof(struct hal_tri_sort_entry) == 24, "hal_tri_sort_entry must be 24 bytes");

/** @brief Height-map mesh draw payload (opcode 0x41). Original: hal_cmd_heightmap_data. */
struct hal_cmd_heightmap_data
{
    void    *next;
    char     _pad04[4];
    int16_t  originX;
    int16_t  originY;
    int16_t  originZ;
    char     _pad0E[2];
    uint8_t  lod[5];
    uint8_t  colorLOD;
    uint16_t blendWeights[5];
    uint16_t tileSize;
    int16_t  meshStep;
    const int8_t                *heightmapData;
    const struct hal_color_rgba *colorData;
    uint16_t materialIndex;
    uint8_t  sortFlags;
    char     _pad2F;
};
_Static_assert(sizeof(struct hal_cmd_heightmap_data) == 48, "hal_cmd_heightmap_data must be 48 bytes");

/* ================================================================== */
/*  Glide backend struct mirrors (glide-owned layouts)                 */
/* ================================================================== */

/** @brief Glide display-mode LUT entry. Original: glide_mode_entry. */
struct glide_mode_entry
{
    int16_t width;
    int16_t height;
    int     grResolution;
};
_Static_assert(sizeof(struct glide_mode_entry) == 8, "glide_mode_entry must be 8 bytes");

/** @brief TMU memory-block descriptor (28 B). Original: glide_tmu_block. */
struct glide_tmu_block
{
    struct glide_tmu_block *next;
    struct glide_tmu_block *prev;
    int      tmuAddress;
    int      size;
    int      field_10;
    void    *ownerTable;
    uint8_t  tmuIndex;
};
_Static_assert(sizeof(struct glide_tmu_block) == 28, "glide_tmu_block must be 28 bytes");

/** @brief Glide texture descriptor (124 B). Original: glide_texture. */
struct glide_texture
{
    int16_t   format;
    int16_t   paletteSlot;
    char     *pixelBuffer;
    int       bufferSize;
    struct glide_tmu_block *tmuHandle;
    struct glide_tmu_block *tmuHandleMip;
    uint16_t  srcWidth;
    uint16_t  srcHeight;
    uint16_t  smallLOD;
    uint16_t  largeLOD;
    float     texUScale;
    float     texVScale;
    float     texUHalfPixel;
    float     texVHalfPixel;
    int       palettePtr;
    GrTexInfo baseTexInfo;
    GrTexInfo mipTexInfo;
    char      multiTMU;
    uint8_t   hasMipmaps;
    char      name[34];
};
_Static_assert(sizeof(struct glide_texture) == 124, "glide_texture must be 124 bytes");

/** @brief Palette-catalog slot (8 B). Original: glide_palette_slot. */
struct glide_palette_slot
{
    void *data;
    int   format;
};
_Static_assert(sizeof(struct glide_palette_slot) == 8, "glide_palette_slot must be 8 bytes");

/** @brief Perspective-projected raster vertex (60 B). Original: glide_screen_vertex. */
struct glide_screen_vertex
{
    float x;
    float y;
    float ooz;
    float r;
    float g;
    float b;
    float oow;
    float a;
    float sow0;
    float tow0;
    float oow0;
    float sow1;
    float tow1;
    float oow1;
    float fog;
};
_Static_assert(sizeof(struct glide_screen_vertex) == 60, "glide_screen_vertex must be 60 bytes");

/** @brief Clip-space working vertex (40 B). Original: glide_clip_vertex. */
struct glide_clip_vertex
{
    float x;
    float y;
    float z;
    float w;
    float tu;
    float tv;
    float ndcX;
    float ndcY;
    float invW;
    uint8_t clipFlags;
    char  _pad25[3];
};
_Static_assert(sizeof(struct glide_clip_vertex) == 40, "glide_clip_vertex must be 40 bytes");

/** @brief Resolved glide2x.dll entry-point table. Original: glide_api. */
struct glide_api
{
    void (__stdcall *ConvertAndDownloadRle)(int tmu, unsigned int startAddress, int thisLod, int largeLod, int aspectRatio, int format, unsigned int evenOdd, uint8_t *bm_data, int bm_h, unsigned int u0, unsigned int v0, unsigned int width, unsigned int height, unsigned int dest_width, unsigned int dest_height, uint16_t *tlut);
    void (__stdcall *grAADrawLine)(void *v1, void *v2);
    void (__stdcall *grAADrawPoint)(void *pt);
    void (__stdcall *grAADrawPolygon)(int nverts, int *ilist, void *vlist);
    void (__stdcall *grAADrawPolygonVertexList)(int nverts, void *vlist);
    void (__stdcall *grAADrawTriangle)(void *a, void *b, void *c, int ab_aa, int bc_aa, int ca_aa);
    void (__stdcall *grAlphaBlendFunction)(int rgb_sf, int rgb_df, int alpha_sf, int alpha_df);
    void (__stdcall *grAlphaCombine)(int function, int factor, int local, int other, int invert);
    void (__stdcall *grAlphaControlsITRGBLighting)(int enable);
    void (__stdcall *grAlphaTestFunction)(int function);
    void (__stdcall *grAlphaTestReferenceValue)(int value);
    void (__stdcall *grBufferClear)(unsigned int color, int alpha, uint16_t depth);
    int  (__stdcall *grBufferNumPending)(void);
    void (__stdcall *grBufferSwap)(int swap_interval);
    void (__stdcall *grCheckForRoom)(int n);
    void (__stdcall *grChromakeyMode)(int mode);
    void (__stdcall *grChromakeyValue)(unsigned int value);
    void (__stdcall *grClipWindow)(int minx, int miny, int maxx, int maxy);
    void (__stdcall *grColorCombine)(int function, int factor, int local, int other, int invert);
    void (__stdcall *grColorMask)(int rgb, int a);
    void (__stdcall *grConstantColorValue)(unsigned int value);
    void (__stdcall *grConstantColorValue4)(float a, float r, float g, float b);
    void (__stdcall *grCullMode)(int mode);
    void (__stdcall *grDepthBiasLevel)(int16_t level);
    void (__stdcall *grDepthBufferFunction)(int function);
    void (__stdcall *grDepthBufferMode)(int mode);
    void (__stdcall *grDepthMask)(int mask);
    void (__stdcall *grDisableAllEffects)(void);
    void (__stdcall *grDitherMode)(int mode);
    void (__stdcall *grDrawLine)(void *v1, void *v2);
    void (__stdcall *grDrawPlanarPolygon)(int nverts, int *ilist, void *vlist);
    void (__stdcall *grDrawPlanarPolygonVertexList)(int nverts, void *vlist);
    void (__stdcall *grDrawPoint)(void *pt);
    void (__stdcall *grDrawPolygon)(int nverts, int *ilist, void *vlist);
    void (__stdcall *grDrawPolygonVertexList)(int nverts, void *vlist);
    void (__stdcall *grDrawTriangle)(void *a, void *b, void *c);
    void (__stdcall *grErrorSetCallback)(void *fnc);
    void (__stdcall *grFogColorValue)(unsigned int fogcolor);
    void (__stdcall *grFogMode)(int mode);
    void (__stdcall *grFogTable)(void *ft);
    void (__stdcall *grGammaCorrectionValue)(float value);
    void (__stdcall *grGlideGetState)(void *state);
    void (__stdcall *grGlideGetVersion)(char *version);
    void (__stdcall *grGlideInit)(void);
    void (__stdcall *grGlideSetState)(void *state);
    void (__stdcall *grGlideShamelessPlug)(int on);
    void (__stdcall *grGlideShutdown)(void);
    void (__stdcall *grHints)(int hintType, unsigned int hintMask);
    void (__stdcall *grLfbConstantAlpha)(int alpha);
    void (__stdcall *grLfbConstantDepth)(uint16_t depth);
    int  (__stdcall *grLfbLock)(int type, int buffer, int writeMode, int origin, int pixelPipeline, GrLfbInfo_t *info);
    int  (__stdcall *grLfbReadRegion)(int src_buffer, unsigned int src_x, unsigned int src_y, unsigned int src_width, unsigned int src_height, unsigned int dst_stride, void *dst_data);
    int  (__stdcall *grLfbUnlock)(int type, int buffer);
    void (__stdcall *grLfbWriteColorFormat)(int colorFormat);
    void (__stdcall *grLfbWriteColorSwizzle)(int swizzleBytes, int swapWords);
    int  (__stdcall *grLfbWriteRegion)(int dst_buffer, unsigned int dst_x, unsigned int dst_y, int src_format, unsigned int src_width, unsigned int src_height, int src_stride, void *src_data);
    void (__stdcall *grRenderBuffer)(int buffer);
    void (__stdcall *grResetTriStats)(void);
    void (__stdcall *grSplash)(float x, float y, float width, float height, unsigned int frame);
    int  (__stdcall *grSstControl)(unsigned int code);
    void (__stdcall *grSstIdle)(void);
    int  (__stdcall *grSstIsBusy)(void);
    void (__stdcall *grSstOrigin)(int origin);
    void (__stdcall *grSstPerfStats)(void *pStats);
    int  (__stdcall *grSstQueryBoards)(void *hwconfig);
    int  (__stdcall *grSstQueryHardware)(void *hwconfig);
    void (__stdcall *grSstResetPerfStats)(void);
    int  (__stdcall *grSstScreenHeight)(void);
    int  (__stdcall *grSstScreenWidth)(void);
    void (__stdcall *grSstSelect)(int which_sst);
    unsigned int (__stdcall *grSstStatus)(void);
    int  (__stdcall *grSstVRetraceOn)(void);
    unsigned int (__stdcall *grSstVideoLine)(void);
    void (__stdcall *grSstWinClose)(void);
    int  (__stdcall *grSstWinOpen)(unsigned int hWnd, int screen_resolution, int refresh_rate, int color_format, int origin_location, int nColBuffers, int nAuxBuffers);
    unsigned int (__stdcall *grTexCalcMemRequired)(int lodmin, int lodmax, int aspect, int fmt);
    void (__stdcall *grTexClampMode)(int tmu, int s_clampmode, int t_clampmode);
    void (__stdcall *grTexCombine)(int tmu, int rgb_function, int rgb_factor, int alpha_function, int alpha_factor, int rgb_invert, int alpha_invert);
    void (__stdcall *grTexCombineFunction)(int tmu, int fnc);
    void (__stdcall *grTexDetailControl)(int tmu, int lod_bias, uint8_t detail_scale, float detail_max);
    void (__stdcall *grTexDownloadMipMap)(int tmu, unsigned int startAddress, unsigned int evenOdd, GrTexInfo *info);
    void (__stdcall *grTexDownloadMipMapLevel)(int tmu, unsigned int startAddress, int thisLod, int largeLod, int aspectRatio, int format, unsigned int evenOdd, void *data);
    void (__stdcall *grTexDownloadMipMapLevelPartial)(int tmu, unsigned int startAddress, int thisLod, int largeLod, int aspectRatio, int format, unsigned int evenOdd, void *data, int start, int end);
    void (__stdcall *grTexDownloadTable)(int tmu, int type, void *data);
    void (__stdcall *grTexDownloadTablePartial)(int tmu, int type, void *data, int start, int end);
    void (__stdcall *grTexFilterMode)(int tmu, int minfilter_mode, int magfilter_mode);
    void (__stdcall *grTexLodBiasValue)(int tmu, float bias);
    unsigned int (__stdcall *grTexMaxAddress)(int tmu);
    unsigned int (__stdcall *grTexMinAddress)(int tmu);
    void (__stdcall *grTexMipMapMode)(int tmu, int mode, int lodBlend);
    void (__stdcall *grTexMultibase)(int tmu, int enable);
    void (__stdcall *grTexMultibaseAddress)(int tmu, int range, unsigned int startAddress, unsigned int evenOdd, GrTexInfo *info);
    void (__stdcall *grTexNCCTable)(int tmu, int table);
    void (__stdcall *grTexSource)(int tmu, unsigned int startAddress, unsigned int evenOdd, GrTexInfo *info);
    unsigned int (__stdcall *grTexTextureMemRequired)(unsigned int evenOdd, GrTexInfo *info);
    void (__stdcall *grTriStats)(unsigned int *trisProcessed, unsigned int *trisDrawn);
    int  (__stdcall *gu3dfGetInfo)(char *filename, void *info);
    int  (__stdcall *gu3dfLoad)(char *filename, void *info);
    void (__stdcall *guAADrawTriangleWithClip)(void *a, void *b, void *c);
    void (__stdcall *guAlphaSource)(int mode);
    void (__stdcall *guColorCombineFunction)(int fnc);
    void (__stdcall *guDrawPolygonVertexListWithClip)(int nverts, void *vlist);
    void (__stdcall *guDrawTriangleWithClip)(void *a, void *b, void *c);
    void (__stdcall *guEncodeRLE16)(void *dst, void *src, unsigned int width, unsigned int height);
    void (__stdcall *guEndianSwapBytes)(unsigned int value);
    uint16_t (__stdcall *guEndianSwapWords)(unsigned int value);
    void (__stdcall *guFogGenerateExp)(void *fogtable, float density);
    void (__stdcall *guFogGenerateExp2)(void *fogtable, float density);
    void (__stdcall *guFogGenerateLinear)(void *fogtable, float nearZ, float farZ);
    float (__stdcall *guFogTableIndexToW)(int i);
    int  (__stdcall *guTexAllocateMemory)(int tmu, uint8_t odd_even_mask, int width, int height, int fmt, int mm_mode, int smallest_lod, int largest_lod, int aspect, int s_clamp_mode, int t_clamp_mode, int minfilter_mode, int magfilter_mode, float lod_bias, int trilinear);
    int  (__stdcall *guTexChangeAttributes)(int mmid, int width, int height, int fmt, int mm_mode, int smallest_lod, int largest_lod, int aspect, int s_clamp_mode, int t_clamp_mode, int minFilterMode, int magFilterMode);
    void (__stdcall *guTexCombineFunction)(int tmu, int fnc);
    void *(__stdcall *guTexCreateColorMipMap)(void);
    void (__stdcall *guTexDownloadMipMap)(int mmid, void *src, void *table);
    void (__stdcall *guTexDownloadMipMapLevel)(int mmid, int lod, void **src);
    int  (__stdcall *guTexGetCurrentMipMap)(int tmu);
    void *(__stdcall *guTexGetMipMapInfo)(int mmid);
    unsigned int (__stdcall *guTexMemQueryAvail)(int tmu);
    void (__stdcall *guTexMemReset)(void);
    void (__stdcall *guTexSource)(int id);
};
_Static_assert(sizeof(struct glide_api) == 484, "glide_api must be 484 bytes");

/* ================================================================== */
/*  glide-owned globals (glide_globals.c)                              */
/* ================================================================== */

/* rodata lookup tables + mode table */
extern const GrLOD_t glide_LargeLodLUT_63B208[1];
extern const GrLOD_t glide_SmallLodLUT_63B20C[11];
extern const GrAspectRatio_t glide_AspectLUT_63B238[4];
extern struct glide_mode_entry glide_ModeTable_63B3B8[17];

/* rodata scalar constants (0x63B3A0..0x63B3B0) */
extern const int glide_ClipWConst_63B3A0;             /* 0x3F800000 == 1.0f  */
extern const float glide_FogMaxValue_63B3A4;          /* 255.0f              */
extern const float glide_SnapMagic_63B3A8;            /* 786432.0f           */
extern const float glide_Int16Scale_63B3AC;           /* 0.00390625f (1/256) */
extern const uint8_t glide_ClipPlaneMasks_63B3B0[8];

/* transform / clip / sort state (0x6D06xx) */
extern math_matrix4x4 *glide_ViewProjMatrix_6D0640;   /* reserved, unreferenced */
extern math_matrix4x4 *glide_CurrentVPMatrix_6D0650;  /* decompiler `src`; active VP ptr */
extern int16_t glide_TriSortHead_6D0654;
extern int16_t glide_TriSortCursor_6D0656;            /* decompiler word_6D0656 */
extern int16_t glide_TriSortCount_6D0658;
extern int16_t glide_TriSortTail_6D065A;
extern math_matrix4x4 glide_WorldViewProjMatrix_6D0660;
extern int glide_TriSortFlags_6D06A0;
extern int glide_ClipIdx0_6D06A4;
extern int glide_ClipIdx1_6D06A8;
extern int glide_ClipIdx2_6D06AC;
extern int glide_ClipIdxTail_6D06B0[7];               /* [0] == decompiler dword_6D06B0 */
extern int glide_ClipIdxAlt_6D06CC[11];               /* decompiler unk_6D06CC ping-pong buffer B */
extern struct hal_tri_sort_entry glide_TriSortList_6D06F8[128];

/* device / lock state (0x6D12xx) */
extern char glide_LockedBuffer_6D12F8;
extern struct hal_resolution glide_unk_6D12FA[9];     /* resolution pool */
extern struct glide_api glide_api_6D1330;
extern char glide_Initialized_6D1514;

/* renderer state (0x72DFxx..0x72E0xx) */
extern int glide_FrameCounter_72DFA4;
extern int glide_TMUMinAddress_72DFC4[2];
extern int glide_TMUMaxAddress_72DFCC[2];
extern GrHwConfiguration glide_HwConfig_72DFE0;
extern int glide_RenderFlags_72E074;
extern int16_t glide_BackHeight_72E078;
extern int16_t glide_ExtraHeight_72E07A;
extern int glide_dword_72E07C;
extern uint8_t glide_SelectedBoard_72E080;
extern float glide_WBias_72E084;
extern int glide_NearClip_72E088;
extern int glide_FarClip_72E08C;
extern float glide_ClipScale_72E090;
extern float glide_ClipScaleInv_72E094;
extern float glide_FogStart_72E098;
extern float glide_FogEnd_72E09C;
extern float glide_FogStartConverted_72E0A0;
extern float glide_FogEndConverted_72E0A4;
extern float glide_FogDensityScale_72E0A8;
extern int glide_VertexCount_72E0AC;                  /* decompiler dword_72E0AC */
extern int glide_BillboardX_72E0B0;
extern int glide_BillboardY_72E0B4;
extern float glide_BillboardSnapX_72E0B8;
extern float glide_BillboardSnapY_72E0BC;
extern float glide_BillboardHalfW_72E0C0;
extern float glide_BillboardHalfH_72E0C4;
extern void *glide_ClipVertexBuf_72E0CC;
extern struct glide_screen_vertex *glide_ScreenVertexBuf_72E0D0;
extern struct glide_texture *glide_CurrentTexture_72E0D4;
extern int glide_TexFlags_72E0D8;
extern int glide_CurrentMaterial_72E0DC;
extern char glide_LightingEnabled_72E0E0;
extern char glide_byte_72E0E1;
extern struct glide_tmu_block *glide_AllocListHead_72E4E8[2];
extern struct glide_tmu_block *glide_FreeListHead_72E4F0[2];
extern struct glide_palette_slot glide_PaletteSlots_72E500[2048];
extern struct glide_texture *glide_Textures_732500[2048];
extern int glide_dword_73FFEC;

/* glide2x.dll module handle (glide_globals.c) */
extern HMODULE glide_hModule;

/* ================================================================== */
/*  glide-owned rodata strings (glide_globals.c)                       */
/* ================================================================== */

extern const char GLIDE_DOES_NOT_SUPPORT_SELECTED_RESOLUTION_63B440[];
extern const char COULD_NOT_OPEN_DISPLAY_DRIVER_DOES_NOT_SUPPORT_SELECTED_RESOLUTION_63B470[];
extern const char GLIDE2X_DLL_63B4BC[];
extern const char FX_GLIDE_NO_SPLASH_EQ_ONE_63B540[];
extern const char FX_GLIDE_NO_SPLASH_63B558[];
extern const char FX_GLIDE_NO_SPLASH_EQ_63C1B4[];
extern const char FATAL_COULD_NOT_FIND_GLIDE2X_DLL_63BFF4[];
extern const char FATAL_COULD_NOT_LOAD_GLIDE2X_DLL_OR_FIND_ALL_NECCESSARY_FUNCTIONS_63C018[];
extern const char FATAL_COULD_NOT_DETECT_ANY_GLIDE_COMPATIBLE_GFX_CARDS_63C05C[];
extern const char FATAL_SETUP_CODE_SELECTED_NON_EXISTANT_GLIDE_COMPATIBLE_GFX_CARD_63C094[];
extern const char FATAL_GLIDE_LAYER_CANNOT_ALLOCATE_MEMORY_63C0D8[];
extern const char FATAL_HEIGHTMAP_SUBSYSTEM_COULD_NOT_BE_INITIALIZED__63C104[];
extern const char FATAL_GLIDE_LAYER_COULD_NOT_GET_HARDWARE_INFORMATION_FROM_DRIVER_63C13C[];
extern const char GLIDE_SUBSYSTEM_OK_63C180[];
extern const char GLIDE_LIBRARY_IS_INITIALIZED_63C194[];

/* glide2x.dll export-name strings resolved by glide_LoadLibrary_576BD0 (glide_procnames.inc) */
#define GLIDE_PROCNAME(sym, name) extern const char sym[];
#include "internal/glide_procnames.inc"
#undef GLIDE_PROCNAME

/* ================================================================== */
/*  Cross-module callees (resolved at final EXE link)                  */
/* ================================================================== */

/* gsys allocator */
extern void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
extern void  __stdcall gsys_free_584960(void *ptr);

/* app / boot */
extern void app_LogMessage_587A10(const char *message);
#include <stdlib.h> /* getenv, _putenv */

/* app instance handle (boot). Only .handle is read here. */
struct glide_app_instance { HWND handle; };
extern struct glide_app_instance app_Instance_796620;

/** @brief Untransformed mesh vertex (12 B). Original: hal_vertex_float. */
struct hal_vertex_float { float x; float y; float z; };
_Static_assert(sizeof(struct hal_vertex_float) == 12, "hal_vertex_float must be 12 bytes");

/* hal renderer globals consumed here */
extern uint8_t glide_TextureFlags_72DFC0[4];            /* [0]=TMU count, [1]=restore flag */
extern struct hal_material hal_Materials_79AE80[];
extern struct hal_display_state hal_DisplayState_7907E0;
extern int hal_TriangleCount_73D7B4;
extern unsigned char hal_FormatPreferenceTable_6D022C[];
extern uint16_t hal_MeshGridSize_72B574;
extern void *hal_MeshColorBuf_72B564;
extern struct hal_vertex_float *hal_MeshVertexBuf_72B56C;

/* hal command-buffer + timing helpers */
extern struct hal_command_block *hal_CmdPtrToBlock_569F00(char *cmdPtr);
extern void hal_SnapshotDispatchTSC_569F10(void);
extern void hal_UpdateDispatchTime_569F20(void);

/* hal lighting / shadow / heightmap helpers */
extern void __fastcall hal_SetLightGeometry_581E50(void *verts, int count, char isFloat, void *a4, void *a5, char a6);
extern void __fastcall hal_SetLightMaterial_581EC0(struct hal_material *material);
extern void hal_ResetLightPool_581ED0(void);
extern void hal_AddLight_581F60(uint8_t *data, char kind);
extern void hal_ClearSecondaryLights_581F10(void);
extern void hal_TransformAllLights_581FB0(void);
extern void __fastcall hal_SetLightMatrix_581E90(const math_matrix4x3 *matrix);
extern void __fastcall hal_ComputeLighting_581510(float *outColors, uint16_t *vtxIndices, struct hal_vertex_color *colors, void *normalData, char flags);
extern void __fastcall hal_SetupHeightmap_582110(int heightmapPtr2, int a2, char *edges, float *blendWeights, uint8_t a5, uint16_t heightmapPtr);
extern int  hal_GenerateMeshVerts_5837D0(int a1, float startX, float baseY, float startZ);

/* hal pixel-format converters (texture upload path) */
extern uint8_t *__fastcall hal_ConvPal4bppToIdxAlpha_57D9C0(uint8_t *dst, uint16_t dstWidth, uint16_t dstHeight,
                                                            uint8_t *src, uint16_t srcWidth, uint16_t srcHeight,
                                                            uint8_t *palette, uint8_t *unusedColorKey);
extern uint8_t *__fastcall hal_ConvPal8bppToIdxAlpha_57DB50(uint8_t *dst, uint16_t dstWidth, uint16_t dstHeight,
                                                            uint8_t *src, uint16_t srcWidth, uint16_t srcHeight,
                                                            uint8_t *palette, uint8_t *unusedColorKey);
extern uint8_t *__fastcall hal_ConvRGB24toARGB1555_57F1B0(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight,
                                                          char *src, uint16_t srcWidth, uint16_t srcHeight);
extern uint8_t *__fastcall hal_ConvPal4bppToIdxCkey_57D780(uint8_t *dst, int a2, int a3, char *src, int a5, int a6, int palette, uint8_t *colorKey);
extern int      __fastcall hal_ConvPal8bppToIdxCkey_57DC70(char *dst, int a2, int a3, char *src, int a5, int a6, int palette, uint8_t *colorKey);
extern int      __fastcall hal_ConvARGB1555_16bpp_57E9E0(char *dst, int a2, int a3, char *src, int a5, int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, void *a15, int a16, int a17);
extern int      __fastcall hal_ConvRGBA32_16bpp_57F430(int a1, int dst, int a3, int a4, char *src, int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16);
extern uint8_t *__fastcall hal_ConvRGB24_16bpp_57EFA0(char *dst, int a2, int a3, uint8_t *src, int a5, int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, void *colorKey);
extern uint8_t *__fastcall hal_ConvIA44_LumAlpha4_57DEA0(uint8_t *dst, int a2, int a3, uint8_t *src, int a5, int a6, int a7);
extern uint8_t *__fastcall hal_ConvI4Blend_Lum8_57CE90(uint8_t *dst, int a2, int a3, char *src, int a5, int a6, int a7, int a8);
extern int      __fastcall hal_ConvI4_Lum8_57CAE0(char *dst, int a2, int a3, char *src, int a5, int a6, void *colorKey, int a8);
extern int      __fastcall hal_ConvIA88_Lum8_57E920(uint8_t *dst, int a2, int a3, int16_t *src, int a5, int a6, int a7);
extern uint8_t *__fastcall hal_ConvI8_Lum8_57E200(uint8_t *dst, int a2, int a3, uint8_t *src, int a5, int a6, void *colorKey, int a8);
extern uint8_t *__fastcall hal_ConvI8Blend_Lum8_57E3A0(uint8_t *dst, int a2, int a3, char *src, int a5, int a6, int a7, int a8);

/* dd (DirectDraw / d3d module) heightmap-buffer lifecycle */
extern char hal_AllocHeightmapBuffers_583880(void);
extern void hal_FreeHeightmapBuffers_5838F0(void);

/* ================================================================== */
/*  glide-owned function prototypes (cross-TU)                         */
/* ================================================================== */

char glide_InitTMUMemory_56F780(void);
char __fastcall glide_FreeTMUMemory_56F860(struct glide_tmu_block *block, char coalesce);
char __fastcall glide_AllocTMUMemory_56F930(struct glide_texture *tex);
char __fastcall glide_AllocTMUBlock_56FAD0(struct glide_texture *tex, int tmuIndex, int sizeIndex, struct glide_tmu_block *freeBlock, int requiredSizes);
char __fastcall glide_SplitFreeBlock_56FC70(struct glide_tmu_block *freeBlock, void **resultPtr, int requiredSize, int tmuIndex, int tex, int freeListHead, int allocListHead);
char __fastcall glide_UploadTexture_56FD90(struct glide_texture *tex);
int  __fastcall glide_DownloadMipMap_56FFE0(struct glide_texture *tex);
void __cdecl glide_IncrementFrameCounter_570090(void);
int  __fastcall glide_CalcTexInfo_5700A0(struct glide_texture *tex, GrTexInfo *textInfo, int mipInfo);
int16_t glide_ConvertPixels_570210(uint8_t *dstBuffer, unsigned int a2, char **srcData, int paletteData, uint8_t flags2, uint8_t *colorKey);
void *__fastcall glide_GetPaletteData_5705E0(uint16_t a1);
void __fastcall glide_FreePalette_5705F0(uint16_t paletteIndex);
char __fastcall glide_ConvertPalette_570620(uint8_t *dst, char format, uint8_t *src, uint8_t startIndex, int16_t count, char srcHasAlpha, uint8_t *colorKey);
uint16_t __fastcall glide_AllocPalette_570740(uint16_t existingSlot, uint8_t *paletteData, int16_t format, int embeddedPalette);
char __fastcall glide_RotatePaletteEntries_570800(uint16_t paletteIndex, int startOffset, uint16_t count, char direction);
void __fastcall glide_FreeTexture_5708F0(uint16_t textureIndex);
int16_t __fastcall glide_CreateTexture_570960(uint16_t existingIndex, struct hal_tex_info *texInfo, void *paletteData, float width, float height, int format, int mipLevels, int flags2, void *pixelData, const char *name);
uint16_t __fastcall glide_GetTexSize_570C80(uint16_t texIndex, uint16_t *outWidth, uint16_t *outHeight);
char __fastcall glide_CheckTexFormat_570CC0(uint16_t texIndex, uint16_t format);
int16_t __fastcall glide_GetTextureUploadInfo_570CE0(uint16_t textureIndex, uint16_t *outInfo);
int __fastcall glide_UploadTextureData_570D60(uint16_t *uploadInfo, char *srcData);
int __fastcall glide_IsTextureResident_570E60(int *texture);
uint16_t __fastcall glide_GetTextureFormat_570FB0(uint16_t textureIndex);
char glide_RestoreAllTextures_570FD0(void);
void __fastcall glide_FreeNodeList_571070(int *listHead);
void glide_SwapBuffers_573D50(void);
double __stdcall glide_NormalizeFogDist_573D70(float a1);
char glide_DispatchCommands_573D90(uint8_t *data, float wBias);
void __cdecl glide_TransformVertices_574850(float *a1, int a2, char a3);
void __cdecl glide_ProjectVertex_574A70(int outVertex, int srcVertex);
void glide_DrawBillboard_574BD0(struct hal_vertex_color *color, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, float wBias);
void __fastcall glide_DrawTriangle_574EB0(struct hal_cmd_tri *cmd);
void __fastcall glide_RenderTriangle_574F30(uint16_t idx0, uint16_t idx1, uint16_t idx2, char hasUV, char hasDiffuse);
void __fastcall glide_ClipTriangle_575110(char a1, char a2);
void __fastcall glide_SetVertexColors_5755B0(struct glide_screen_vertex **vertices, struct hal_vertex_color *colors, char flags, uint16_t *vtxIndices, void *normalData);
void __fastcall glide_DrawTriangleUV_5758F0(struct hal_cmd_tri_uv *cmd);
void __fastcall glide_DrawTriangleUVNoColor_5759C0(struct hal_cmd_tri_uv_nocolor *cmd);
void __fastcall glide_SetVertexAttribs_575A40(struct hal_vertex_color *a1, char a2, uint16_t *vtxIndices, void *normalData);
void __fastcall glide_DrawQuad_575AC0(struct hal_cmd_quad_ext *cmd);
void __fastcall glide_RenderQuad_575B60(uint16_t a1, uint16_t a2, uint16_t a3, uint16_t a4, char a5, char a6);
void __fastcall glide_DrawQuadSimple_575DE0(struct hal_cmd_quad *cmd);
void __fastcall glide_DrawQuadUV_575E20(struct hal_cmd_quad_uv *cmd);
void __fastcall glide_DrawQuadUVNoColor_575F00(struct hal_cmd_quad_uv_nocolor *cmd);
void __fastcall glide_DrawHeightmapMesh_575F90(struct hal_cmd_heightmap_data *data, char hasUV);
int16_t __fastcall glide_AddSortedTriangle_5763F0(int idx0, int idx1, int idx2, char backface);
void __fastcall glide_SetFogColor_576630(char r, char g, char b);
void __stdcall glide_SetFogDistance_576660(float fogStart, float fogDensity);
void glide_SetFogState_576680(void);
char __fastcall glide_SetDisplayMode_576710(int16_t width, int16_t height, int colorDepthPacked, int16_t backHeight, int16_t extraHeight, char flags);
char glide_IsAvailable_576850(void);
char __fastcall glide_EnumerateDevices_576880(struct hal_device_list *deviceList);
HMODULE glide_LoadLibrary_576BD0(void);
char __fastcall glide_InitRenderer_5777A0(int16_t width, int16_t height, int colorDepthPacked, int16_t halParam1, int16_t halParam2, char graphicsFlags, uint8_t boardIndex);
int glide_ShutdownRenderer_577950(void);
char __stdcall glide_SetGamma_5779B0(float gamma);
char __fastcall glide_LockSurface_577A00(char bufferSelect, struct hal_lock_info *lockInfo);
char glide_UnlockSurface_577AC0(void);

#ifdef __cplusplus
}
#endif
