#pragma once

/**
 * @file d3d_internal.h
 * @brief Private state + forward decls shared across the D3D
 *        backend TUs.
 *
 * Owns the externs for the DirectDraw / D3D COM pointers, the
 * device-caps structs, and the auxiliary work buffers. All
 * addresses match the original binary layout; the globals are
 * named verbatim to preserve cross-referencability with the decompiler output.
 *
 * The DirectDraw pointer is an @c IDirectDraw (v1) that is
 * QueryInterface'd up to @c IDirectDraw4 at device creation.
 * The D3D chain is @c IDirectDraw4 -> @c IDirect3D3 ->
 * @c IDirect3DDevice3 + @c IDirect3DViewport3 -- the binary
 * predates the DX7-era 7.x interfaces.
 */

#include <stdbool.h>
#include <stdint.h>

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include "d3d/types.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct d3d_clip_vertex;
struct d3d_screen_vertex;
struct hal_lock_info;

/* struct hal_resolution and struct hal_device_list are public in
 * hal/types.h (included above). */

/* ------------------------------------------------------------------ */
/*  Render object file globals (d3d_render.c)                          */
/* ------------------------------------------------------------------ */

/** @brief Caps of the device being enumerated by
 *  @c d3d_EnumDevicesCallback_57B8E0; points at a stack local of that
 *  callback, valid only while its EnumDisplayModes runs. */
extern LPDDCAPS d3d_HalCaps_6D1518;

/** @brief Resolution list being filled by the active
 *  @c EnumDisplayModes pass. */
extern struct hal_resolution *d3d_CurrentResolutionSlot_6D15A0;

/** @brief Per-device resolution pool: 4 devices x 32 modes. */
extern struct hal_resolution d3d_ResolutionPool_6D15A8[4][32];

/** @brief Device identifier (vendor / device / driver info), read by
 *  @c dd_Initialize_5812C0. */
extern DDDEVICEIDENTIFIER d3d_DeviceIdentifier_72B5A0;

/** @brief IDirectDraw4 interface pointer (QI'd by
 *  @c dd_Initialize_5812C0). */
extern IDirectDraw4 *d3d_DirectDraw4_72B588;

/** @brief Current display mode geometry (width / renderable height /
 *  total height including back + extra bands). */
extern int16_t d3d_CurrentWidth_73A500;
extern int16_t d3d_CurrentHeight_73A502;
extern int16_t d3d_TotalHeight_73A504;

/** @brief Bit depth of the current display mode. */
extern uint8_t d3d_CurrentBpp_73A506;

/** @brief Z-buffer depth selected by @c d3d_EnumZBufferCallback.
 *  0 = no Z-buffer format found. */
extern unsigned int d3d_ZBufferBitDepth_73A508;

extern uint16_t d3d_BackHeight_73A50C;
extern int16_t d3d_ExtraHeight_73A50E;

/** @brief 1 if the device needs an explicit Z-buffer surface (no
 *  Z-buffer-less hidden-surface removal). */
extern uint8_t d3d_NeedsZBuffer_73A510;

/** @brief 1 if lighting is currently enabled (opcode 0x52). */
extern uint8_t d3d_LightingEnabled_73A511;

/** @brief Flipping chain surfaces -- primary / back / Z. */
extern IDirectDrawSurface4 *d3d_PrimarySurface_73A514;
extern IDirectDrawSurface4 *d3d_BackSurface_73A518;
extern IDirectDrawSurface4 *d3d_ZBufferSurface_73A51C;

/** @brief IDirect3D3 interface (QI'd from @c d3d_DirectDraw4). */
extern IDirect3D3 *d3d_Direct3D_73A520;

/** @brief IDirect3DDevice3 on the back surface. */
extern IDirect3DDevice3 *d3d_D3DDevice_73A524;

/** @brief HAL + HEL @c D3DDEVICEDESC (device capability
 *  descriptors). */
extern D3DDEVICEDESC d3d_HalDevCaps_73A528;
extern D3DDEVICEDESC d3d_HelDevCaps_73A624;

/** @brief Primary viewport -- all draw calls route through it. */
extern IDirect3DViewport3 *d3d_Viewport_73A720;

/** @brief Render flag bitmask: 0x01 W-buffer, 0x02 vsync, 0x04 culling,
 *  0x08 fog, 0x10 opcode-0x08 flag, 0x20 alpha key emulated by blending,
 *  0x40 linear filtering, 0x80 NVIDIA Z-depth must match colour depth. */
extern uint32_t d3d_RenderFlags_73A724;

/** @brief Clip-space vertex scratch (0x28000 B = 4096 vertices). */
extern struct d3d_clip_vertex *d3d_ClipVertexBuf_73A728;

/** @brief Screen-space vertex scratch (0x20000 B = 4096 vertices). */
extern struct d3d_screen_vertex *d3d_ScreenVertexBuf_73A72C;

/** @brief 1 when the device blends only with swapped SRCALPHA /
 *  INVSRCALPHA: written alpha is inverted (also forwarded to
 *  @c hal_SetInvertAlphaOnConv_57C8D0 by the texture converters). */
extern uint8_t d3d_InvertAlpha_73A784;

/** @brief 1 if the device supports alpha testing. */
extern uint8_t d3d_AlphaTestSupported_73A786;

/** @brief Texture-coordinate mode selected by
 *  @c d3d_DetectDeviceQuirks_5739F0 from @c d3d_DeviceQuirkTable_63B248
 *  (0..3), read by @c d3d_CalcTexInfo_5727E0. */
extern uint8_t d3d_DeviceQuirks_73A788;

/** @brief Device-quirk lookup table, terminated by vendorId 0 at [3].
 *  Defined in @c d3d_texture.c. */
extern struct d3d_device_quirk d3d_DeviceQuirkTable_63B248[4];

/** @brief Windowed-mode clipper (not in the original), NULL in fullscreen. Bound
 *  to @c app_Instance_796620.handle by @c d3d_SetDisplayMode_57BBF0
 *  when @c d3d_WindowedMode_dev != 0. */
extern IDirectDrawClipper *dd_Clipper_dev;

/* ------------------------------------------------------------------ */
/*  dd object file globals (d3d_dd.c)                                  */
/* ------------------------------------------------------------------ */

/** @brief Counter of 3D-capable devices skipped by
 *  @c dd_FindDeviceCallback_5813D0 until the board index is reached. */
extern uint8_t dd_EnumCounter_6D2700;

/** @brief IDirectDraw (v1) interface pointer. */
extern LPDIRECTDRAW dd_DirectDraw_72B580;

/** @brief Extra interface pointer that is only zeroed by
 *  @c dd_Initialize_5812C0 and released at shutdown. */
extern IUnknown *dd_UnusedInterface_72B584;

/** @brief Selected device GUID (from @c dd_FindDeviceCallback). */
extern GUID dd_SelectedGUID_72B58C;

/** @brief 1 if @c dd_SelectedGUID is populated. */
extern uint8_t dd_HasGUID_72B59C;

/** @brief HAL / HEL DirectDraw caps (@c IDirectDraw::GetCaps). */
extern DDCAPS dd_HalCaps_72B9C8;
extern DDCAPS dd_HelCaps_72BB44;

/* ------------------------------------------------------------------ */
/*  Error strings of the render object file (d3d_render.c)             */
/* ------------------------------------------------------------------ */

extern const char D3D_COULD_NOT_BEINITIALIZED_DUE_TO_AN_ERROR_63D510[];
extern const char CHANGING_RESOLUTION_63D544[];
extern const char CREATING_SURFACE_63D558[];
extern const char QUERYING_INTERFACE_63D56C[];
extern const char GETTING_BACKBUFFER_SURFACE_63D580[];
extern const char CREATING_DEVICE_63D59C[];
extern const char GETTING_FINAL_DEVICE_CAPABILITIES_63D5AC[];
extern const char CREATING_VIEWPORT_63D5D0[];
extern const char ADDING_VIEWPORT_TO_DEVICE_63D5E4[];
extern const char SETTING_CURRENT_VIEWPORT_63D600[];
extern const char NOTE_DEVICE_SUPPORTS_ZBUFFER_LESS_HIDDEN_SURFACE_REMOVAL_63D61C[];
extern const char ENUMERATING_ZBUFFER_FORMATS_63D658[];
extern const char CREATING_ZBUFFER_SURFACE_63D678[];
extern const char ATTACHING_Z_BUFFER_63D694[];
extern const char TEMPORARELY_CREATING_D3D_DEVICE_63D6A8[];
extern const char TEMPORARELY_GETTING_DEVICE_CAPABILITIES_63D6C8[];
extern const char FATAL_COULD_NOT_ALLOCATE_MEMORY_63D6F0[];
extern const char FATAL_COULD_NOT_INITIALIZE_HEIGHTMAP_SUBSYSTEM_63D714[];

/* ------------------------------------------------------------------ */
/*  Render object file prototypes (d3d_render.c), address order        */
/*  -- geometry / draw ones are in d3d_geometry_internal.h, state      */
/*  setters in d3d_state_internal.h                                    */
/* ------------------------------------------------------------------ */

void __fastcall d3d_LogError_577AF0(const char *actionText, HRESULT error);

HRESULT __fastcall d3d_EnumerateDevices_57B8C0(struct hal_device_list *deviceList);

BOOL __stdcall d3d_EnumDevicesCallback_57B8E0(GUID *guid,
                                              LPSTR driverDescription,
                                              LPSTR driverName,
                                              struct hal_device_list *deviceList,
                                              HMONITOR hMonitor);

HRESULT __stdcall d3d_EnumDisplayModesCallback_57BB50(DDSURFACEDESC2 *surfaceDesc,
                                                      uint8_t *resCount);

char __fastcall d3d_SetDisplayMode_57BBF0(int16_t width, int16_t height,
                                          int16_t bpp,
                                          int16_t backHeight,
                                          int16_t extraHeight,
                                          char flags);

HRESULT __stdcall d3d_EnumZBufferCallback_57C120(DDPIXELFORMAT *pixelFormat,
                                                 DDPIXELFORMAT *bestFormat);

void __cdecl d3d_ReleaseDeviceObjects_57C170(void);

bool __fastcall d3d_InitRenderer_57C1A0(int16_t width, int16_t height,
                                        int16_t bpp,
                                        int16_t backHeight,
                                        int16_t extraHeight,
                                        char flags,
                                        int boardIndex);

void __cdecl d3d_ShutdownRenderer_57C240(void);

HRESULT __cdecl d3d_ReleaseDisplayMode_57C270(void);

HRESULT __cdecl d3d_RestoreDisplayMode_57C2A0(void);

char __stdcall d3d_SetGamma_57C2E0(float gamma);

char __fastcall d3d_LockSurface_57C3B0(uint8_t useBackBuffer,
                                       struct hal_lock_info *lockInfo);

bool __cdecl d3d_UnlockSurface_57C4B0(void);

/* ------------------------------------------------------------------ */
/*  dd object file prototypes (d3d_dd.c)                               */
/* ------------------------------------------------------------------ */

char __fastcall dd_Initialize_5812C0(uint8_t rendererType,
                                     uint8_t ignoredFlag,
                                     uint8_t boardIndex);

BOOL __stdcall dd_FindDeviceCallback_5813D0(GUID *lpGUID,
                                            LPSTR lpDriverDescription,
                                            LPSTR lpDriverName,
                                            uint8_t *boardIndex,
                                            HMONITOR hMonitor);

void dd_ShutdownDirectDraw_5814E0(void);

/* ------------------------------------------------------------------ */
/*  HAL-owned globals consumed from d3d TUs                            */
/* ------------------------------------------------------------------ */

/* d3d_DDState_6D26E8 / hal_DisplayState_7907E0 live in hal_lifecycle.c;
 * the struct types are public in hal/types.h. */
extern struct hal_dd_state d3d_DDState_6D26E8;
extern struct hal_display_state hal_DisplayState_7907E0;

/* ------------------------------------------------------------------ */
/*  Texture / palette globals (d3d_texture.c)                          */
/* ------------------------------------------------------------------ */

/** @brief Texture-catalog slot table (2048 entries). Each slot holds a
 *  pointer to a gsys-allocated @c d3d_texture descriptor, or NULL if
 *  the slot is free. Defined in @c d3d_texture.c. */
extern struct d3d_texture *d3d_Textures_72BCC0[2048];

/** @brief Palette-catalog slot table (2048 entries). Emptiness is
 *  encoded by @c data == NULL. Defined in @c d3d_texture.c. */
extern struct d3d_palette_slot d3d_PaletteSlots_734500[2048];

/** @brief D3D-enumerated texture-format table. Filled by
 *  @c d3d_EnumTextureFormatsCallback_573A40 during
 *  @c d3d_InitTextures_573190. Defined in @c d3d_texture.c. */
extern struct d3d_texture_format d3d_TextureFormats_72DCE0[16];

/** @brief Count of populated slots in @c d3d_TextureFormats_72DCE0.
 *  Reset to 0 by @c d3d_InitTextures_573190 before enumerating. */
extern uint8_t d3d_TextureFormatCount_72DFA0;

/* d3d_InvertAlpha_73A784: declared with the render object file globals. */

/* d3d_AlphaTestSupported_73A786 (returned by
 * d3d_GetAlphaTestSupported_573180): declared with the render object
 * file globals. */

/** @brief HAL-owned format-preference table. The 192..203 slots are
 *  written by @c d3d_InitTextures_573190 and read back by
 *  @c d3d_CalcTexInfo_5727E0 / @c d3d_ConvertPixels_571210. Storage in
 *  @c hal_material.c. */
extern struct hal_format_preference_table hal_FormatPreferenceTable_6D022C;

/* @c IID_IDirect3DTexture2 comes from @c dxguid.lib (DX7 SDK). The
 * binary's symbol was named with a @c _5E4EB8 address suffix; this code
 * uses the SDK name directly. */

/* ------------------------------------------------------------------ */
/*  d3d_texture.c functions (address order)                            */
/* ------------------------------------------------------------------ */

struct hal_tex_info;
struct hal_texture_update_state;

char __fastcall d3d_ConvertPixels_571210(char *dst,
                                         uint16_t texIndex,
                                         char **srcData,
                                         char *paletteData,
                                         uint8_t alphaMapScaleExp,
                                         uint8_t *colorKey);

void *__fastcall d3d_GetPaletteData_571F50(uint16_t slot);

void __fastcall d3d_FreePalette_571F70(uint16_t slot);

void __fastcall d3d_SetPaletteEntries_571FB0(uint16_t slot, uint16_t entryCount);

char __fastcall d3d_CopyPaletteRange_572020(uint8_t *dst,
                                            uint8_t *src,
                                            uint8_t firstEntry,
                                            uint16_t endEntry,
                                            char srcHasAlpha,
                                            uint8_t *colorKey);

uint16_t __fastcall d3d_CreatePalette_572080(uint16_t slot,
                                             uint8_t *rgbPalette,
                                             uint16_t entryCount);

uint16_t __fastcall d3d_AllocPalette_5721E0(uint16_t slot,
                                            uint8_t *rgbPalette,
                                            uint16_t entryCount);

char __fastcall d3d_CyclePaletteRange_5722E0(uint16_t slot,
                                             uint8_t firstEntry,
                                             uint16_t count,
                                             char direction);

int16_t __fastcall d3d_GetTexturePaletteSlot_572440(uint16_t textureIndex);

void __fastcall d3d_FreeTexture_572460(uint16_t textureIndex);

/**
 * @brief Arguments of @ref d3d_CreateTexture_5724B0.
 *
 * The binary function is __userpurge: @c existingIndex in CX,
 * @c texInfo in EDX and eight stack arguments (EDI is declared but is
 * not an input). Here all of them are passed in this struct by pointer;
 * the fields are the binary's arguments in order.
 */
struct d3d_create_texture_args {
    uint16_t             existingIndex;     /**< CX: slot to free first, 0xFFFF = none. */
    struct hal_tex_info *texInfo;           /**< EDX: per-level source pointer array (data at +0). */
    char                *srcPalette;        /**< RGB24 source palette (paletted classes). */
    uint16_t             srcWidth;          /**< Low word of the width stack dword. */
    uint16_t             srcHeight;         /**< Low word of the height stack dword. */
    uint16_t             format;            /**< HAL format word. */
    char                 mipLevels;         /**< Requested level count. */
    int                  alphaMapScaleExp;  /**< Alpha-map upscale exponent (low byte used). */
    uint32_t            *colorKeySrc;       /**< 4 colour-key bytes, read for format bit 0x4000. */
    const char          *name;              /**< Texture name. */
};

/** __userpurge in the binary, port: __fastcall + args struct. */
uint16_t __fastcall d3d_CreateTexture_5724B0(
        const struct d3d_create_texture_args *args);

DDPIXELFORMAT *__fastcall d3d_CalcTexInfo_5727E0(uint16_t *outTexWidth,
                                                 uint16_t *outTexHeight,
                                                 DDPIXELFORMAT *outPixelFormat,
                                                 float *outTexUScale,
                                                 float *outTexVScale,
                                                 float *outTexUHalfPixel,
                                                 float *outTexVHalfPixel,
                                                 int32_t *outBufferSize,
                                                 struct d3d_texture *tex);

IDirectDrawPalette *__fastcall d3d_GetPalette_572E20(uint16_t slot);

void __fastcall d3d_GetTexSize_572E40(uint16_t textureIndex,
                                      uint16_t *outWidth,
                                      uint16_t *outHeight);

bool __fastcall d3d_CheckTexFormat_572E80(uint16_t textureIndex,
                                          uint16_t format);

void __fastcall d3d_PrepareTextureUpload_572EA0(uint16_t textureIndex,
                                                struct hal_texture_update_state *state);

void __fastcall d3d_UploadTextureData_572F10(struct hal_texture_update_state *state,
                                             char *srcData);

void __fastcall d3d_ExtractBitInfo_573010(uint8_t *outShift,
                                          uint8_t *outBits,
                                          unsigned int mask);

void __fastcall d3d_GetTexturePixelFormat_573070(uint16_t textureIndex,
                                                 struct hal_pixel_format_info *formatInfo);

uint16_t __fastcall d3d_GetTextureFormat_573160(uint16_t textureIndex);

char d3d_GetAlphaTestSupported_573180(void);

void d3d_InitTextures_573190(void);

void d3d_DetectDeviceQuirks_5739F0(void);

/** __stdcall (EnumTextureFormats callback ABI). */
HRESULT __stdcall d3d_EnumTextureFormatsCallback_573A40(DDPIXELFORMAT *pixelFormat,
                                                        void *context);

void __fastcall d3d_ScoreFormatMatch_573BF0(uint32_t *bestIndex,
                                            int *bestScore,
                                            int *bestMaxError,
                                            int formatIndex,
                                            uint8_t targetR,
                                            uint8_t targetG,
                                            uint8_t targetB,
                                            uint8_t targetA);

void d3d_FreeAllTextures_573CE0(void);

/* ------------------------------------------------------------------ */
/*  Pixel converters (d3d_convert.c)                                   */
/* ------------------------------------------------------------------ */

uint16_t *__fastcall d3d_ConvI4Blend_16bpp_57CF50(
    uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
    struct hal_blend_source *blendSource);

uint32_t *__fastcall d3d_ConvI4Blend_32bpp_57D150(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
    struct hal_blend_source *blendSource);

uint8_t *__fastcall d3d_ConvI4_Lum4_57D390(
    uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t *colorKey,
    uint8_t alphaFlags);

uint8_t *__fastcall d3d_ConvI8_Lum4_57D5C0(
    uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t *colorKey,
    uint8_t alphaFlags);

uint8_t *__fastcall d3d_ConvCI4_CI4_57D8F0(
    uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t *unusedPalette,
    uint8_t swapNibbles);

uint8_t *__fastcall d3d_ConvIA88_Lum4_57E0B0(
    uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t *unusedColorKey);

uint8_t *__fastcall d3d_ConvIA44_Lum8_57E140(
    uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t *unusedColorKey);

uint8_t *__fastcall d3d_ConvI8Blend_Lum4_57E430(
    uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, int alphaPlaneFormat,
    struct hal_blend_source *blendSource);

uint16_t *__fastcall d3d_ConvI8Blend_16bpp_57E4D0(
    uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
    struct hal_blend_source *blendSource);

uint32_t *__fastcall d3d_ConvI8Blend_32bpp_57E6F0(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
    struct hal_blend_source *blendSource);

uint32_t *__fastcall d3d_ConvARGB1555_32bpp_57ECA0(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint16_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int alphaPlaneFormat,
    struct hal_blend_source *blendSource);

uint32_t *__fastcall d3d_ConvRGB24_32bpp_57F260(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

uint32_t *__fastcall d3d_ConvRGBA32_32bpp_57F5A0(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *unusedColorKey);

uint16_t *__fastcall d3d_ConvI4_16bpp_57F740(
    uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

uint16_t *__fastcall d3d_ConvI8_16bpp_57F960(
    uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

uint32_t *__fastcall d3d_ConvI4_32bpp_57FB70(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

uint32_t *__fastcall d3d_ConvI8_32bpp_57FDB0(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

uint16_t *__fastcall d3d_ConvIA44_16bpp_57FFD0(
    uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

uint16_t *__fastcall d3d_ConvIA88_16bpp_580220(
    uint16_t *dst, int dstStride, uint32_t ebxScratch, uint16_t dstHeight,
    uint8_t *src, uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift,
    uint8_t rBits, uint8_t gShift, uint8_t gBits, uint8_t bShift,
    uint8_t bBits, uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

uint32_t *__fastcall d3d_ConvIA44_32bpp_580430(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

uint32_t *__fastcall d3d_ConvIA88_32bpp_580680(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

uint16_t *__fastcall d3d_ConvCI4_16bpp_5808A0(
    uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *palette, uint8_t *colorKey,
    uint8_t paletteHasAlpha);

uint32_t *__fastcall d3d_ConvCI4_32bpp_580B20(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *palette, uint8_t *colorKey,
    uint8_t paletteHasAlpha);

uint16_t *__fastcall d3d_ConvCI8_16bpp_580DE0(
    uint16_t dstStride, uint16_t *dst, int ebxScratch, uint16_t dstHeight,
    uint8_t *src, uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift,
    uint8_t rBits, uint8_t gShift, uint8_t gBits, uint8_t bShift,
    uint8_t bBits, uint8_t aShift, uint8_t aBits, uint8_t *palette,
    uint8_t *colorKey, uint8_t paletteHasAlpha);

uint32_t *__fastcall d3d_ConvCI8_32bpp_581030(
    uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
    uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
    uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
    uint8_t aShift, uint8_t aBits, uint8_t *palette, uint8_t *colorKey,
    uint8_t paletteHasAlpha);

/* ------------------------------------------------------------------ */
/*  Port-only HAL vtable helpers (d3d_backend.c)                       */
/* ------------------------------------------------------------------ */

/** @brief HAL RestoreAllTextures slot: the D3D backend has no
 *  device-lost texture restore; returns 1. No binary counterpart. */
char d3d_RestoreAllTextures_thunk(void);

struct hal_command_block;

/** @brief HAL ExecuteCommandList slot: runs one frame's command list
 *  through d3d_DispatchCommandsThunk_578C50. */
char d3d_ExecuteCommandList_thunk(struct hal_command_block *head);

/** @brief HAL PresentFrame slot: d3d_FlipSurface_578C10, 1 on success. */
char d3d_PresentFrame_thunk(void);

#ifdef __cplusplus
}
#endif
