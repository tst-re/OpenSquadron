/**
 * @file d3d_render.c
 * @brief Direct3D renderer of the HAL: error logging, projection, flip,
 *        command-list dispatcher, software transform / project / clip,
 *        triangle / quad / billboard / heightmap drawing, clear and clip
 *        rectangle, render state and fog, device and display-mode
 *        enumeration, display-mode setup and teardown, gamma, surface
 *        lock.
 *
 * One object file of the original executable (0x577AF0..0x57C4D4; its
 * source file name is unknown). Functions are in address order.
 *
 * Additions not in the original (marked where they occur): windowed mode with a clipper and
 * an offscreen back surface, 60 Hz frame cap in the
 * flip, the x87 precision-control call, the 32-bpp display-mode
 * fallback and the LockSurface primary -> back redirect.
 */

#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include "boot/app_state.h"
#include "boot/log.h"
#include "gsys/log.h"
#include "gsys/memory.h"

#include "hal/command.h"
#include "hal/frame.h"
#include "hal/heightmap.h"
#include "hal/lighting.h"
#include "hal/material.h"
#include "hal/surface.h"
#include "hal/types.h"

#include "math/matrix.h"

#include "d3d/init.h"
#include "d3d/types.h"

#include "internal/d3d_internal.h"
#include "internal/d3d_geometry_internal.h"
#include "internal/d3d_state_internal.h"

/* ------------------------------------------------------------------ */
/*  rodata: clip / fog constants (0x63C1C8..0x63C1DB)                  */
/* ------------------------------------------------------------------ */

const float   d3d_NearClipFloat_63C1C8     = 1.0f;
const float   d3d_FogMaxValue_63C1CC       = 255.0f;
const float   d3d_Int16Scale_63C1D0        = 0.00390625f;   /* 1.0f / 256.0f */
const uint8_t d3d_ClipPlaneMasks_63C1D4[8] = { 0x20, 0x02, 0x04, 0x08, 0x10, 0x01, 0x00, 0x00 };

/* ------------------------------------------------------------------ */
/*  rodata: error strings of d3d_SetDisplayMode / d3d_InitRenderer     */
/*  (0x63D510..)                                                       */
/* ------------------------------------------------------------------ */

const char D3D_COULD_NOT_BEINITIALIZED_DUE_TO_AN_ERROR_63D510[] =
    "*** D3D could not beinitialized due to an error.";
const char CHANGING_RESOLUTION_63D544[]                         = "changing resolution";
const char CREATING_SURFACE_63D558[]                            = "creating surface";
const char QUERYING_INTERFACE_63D56C[]                          = "querying interface";
const char GETTING_BACKBUFFER_SURFACE_63D580[]                  = "getting backbuffer surface";
const char CREATING_DEVICE_63D59C[]                             = "creating device";
const char GETTING_FINAL_DEVICE_CAPABILITIES_63D5AC[]           = "getting final device capabilities";
const char CREATING_VIEWPORT_63D5D0[]                           = "creating viewport";
const char ADDING_VIEWPORT_TO_DEVICE_63D5E4[]                   = "adding viewport to device";
const char SETTING_CURRENT_VIEWPORT_63D600[]                    = "setting current viewport";
const char NOTE_DEVICE_SUPPORTS_ZBUFFER_LESS_HIDDEN_SURFACE_REMOVAL_63D61C[] =
    "note: device supports Z-buffer-less hidden-surface removal";
const char ENUMERATING_ZBUFFER_FORMATS_63D658[]                 = "enumerating z-buffer formats";
const char CREATING_ZBUFFER_SURFACE_63D678[]                    = "creating z-buffer surface";
const char ATTACHING_Z_BUFFER_63D694[]                          = "attaching z-buffer";
const char TEMPORARELY_CREATING_D3D_DEVICE_63D6A8[]             = "temporarely creating D3D device";
const char TEMPORARELY_GETTING_DEVICE_CAPABILITIES_63D6C8[]     = "temporarely getting device capabilities";
const char FATAL_COULD_NOT_ALLOCATE_MEMORY_63D6F0[]             = "Fatal: Could not allocate memory.";
const char FATAL_COULD_NOT_INITIALIZE_HEIGHTMAP_SUBSYSTEM_63D714[] =
    "*** fatal: could not initialize heightmap subsystem.";

/* ------------------------------------------------------------------ */
/*  bss (0x6D1518..0x6D26E8)                                           */
/* ------------------------------------------------------------------ */

/*
 * All bss globals below are zero-initialised by the loader (the decompiler data
 * export shows such bytes as 0xFF).
 */
LPDDCAPS                  d3d_HalCaps_6D1518;
/* d3d_ViewProjMatrix_6D151C: storage in hal (hal_command_emit.c). */
struct d3d_screen_vertex  d3d_RasterVtx_6D1520[4];
struct hal_resolution    *d3d_CurrentResolutionSlot_6D15A0;
struct hal_resolution     d3d_ResolutionPool_6D15A8[4][32];
int16_t                   d3d_TriSortHead_6D18A8;
int16_t                   d3d_TriSortCursor_6D18AA;
int16_t                   d3d_TriSortCount_6D18AC;
int16_t                   d3d_TriSortTail_6D18AE;
/* d3d_WorldViewProjMatrix_6D18B0: storage in hal (hal_command_emit.c). */
uint8_t                   d3d_TriSortFlags_6D18F0;
struct d3d_screen_vertex  d3d_BillboardVtx_6D18F8[4];
int                       d3d_ClipIdxList_6D1978[10];
int                       d3d_ClipIdxAlt_6D19A0[10];
struct d3d_screen_vertex  d3d_ClipOutputVerts_6D19C8[9];
struct hal_tri_sort_entry d3d_TriSortList_6D1AE8[128];
/** DirectDraw device count and display-mode latch (0x6D26E8), filled by d3d_EnumerateDevices_57B8C0. */
struct hal_dd_state d3d_DDState_6D26E8;

/* ------------------------------------------------------------------ */
/*  bss (0x72B588, 0x72B5A0)                                           */
/* ------------------------------------------------------------------ */

IDirectDraw4              *d3d_DirectDraw4_72B588;
DDDEVICEIDENTIFIER         d3d_DeviceIdentifier_72B5A0;

/* ------------------------------------------------------------------ */
/*  bss (0x73A500..0x73A78B)                                           */
/* ------------------------------------------------------------------ */

int16_t                   d3d_CurrentWidth_73A500;
int16_t                   d3d_CurrentHeight_73A502;
int16_t                   d3d_TotalHeight_73A504;
uint8_t                   d3d_CurrentBpp_73A506;
unsigned int              d3d_ZBufferBitDepth_73A508;
uint16_t                  d3d_BackHeight_73A50C;
int16_t                   d3d_ExtraHeight_73A50E;
uint8_t                   d3d_NeedsZBuffer_73A510;
uint8_t                   d3d_LightingEnabled_73A511;
IDirectDrawSurface4      *d3d_PrimarySurface_73A514;
IDirectDrawSurface4      *d3d_BackSurface_73A518;
IDirectDrawSurface4      *d3d_ZBufferSurface_73A51C;
IDirect3D3               *d3d_Direct3D_73A520;
IDirect3DDevice3         *d3d_D3DDevice_73A524;
D3DDEVICEDESC             d3d_HalDevCaps_73A528;
D3DDEVICEDESC             d3d_HelDevCaps_73A624;
IDirect3DViewport3       *d3d_Viewport_73A720;
uint32_t                  d3d_RenderFlags_73A724;
struct d3d_clip_vertex   *d3d_ClipVertexBuf_73A728;
struct d3d_screen_vertex *d3d_ScreenVertexBuf_73A72C;
float                     d3d_FarClip_73A730;
float                     d3d_NearClip_73A734;
float                     d3d_WBufferBias_73A738;
float                     d3d_WBufferScale_73A73C;
float                     d3d_FogStart_73A740;
float                     d3d_FogEnd_73A744;
float                     d3d_FogStartConverted_73A748;
float                     d3d_FogEndConverted_73A74C;
float                     d3d_FogDensityScale_73A750;
D3DCOLOR                  d3d_DefaultDiffuse_73A754;
int                       d3d_TransformedCount_73A758;
struct hal_material      *d3d_CurrentMaterial_73A75C;
struct d3d_texture       *d3d_CurrentTexture_73A760;
float                     d3d_TexUBias_73A764;
float                     d3d_TexVBias_73A768;
float                     d3d_TexUScale_73A76C;
float                     d3d_TexVScale_73A770;
float                     d3d_BillboardX_73A774;
float                     d3d_BillboardY_73A778;
float                     d3d_BillboardHalfW_73A77C;
float                     d3d_BillboardHalfH_73A780;
uint8_t                   d3d_InvertAlpha_73A784;
uint8_t                   d3d_UseFakeBlend_73A785;
uint8_t                   d3d_AlphaTestSupported_73A786;
uint8_t                   d3d_UseVertexFog_73A787;
uint8_t                   d3d_DeviceQuirks_73A788;

/* ------------------------------------------------------------------ */
/*  Windowed mode (not in the original)                                */
/* ------------------------------------------------------------------ */

/* Not in the original: 1 = windowed mode (DDSCL_NORMAL, plain primary with a
 * clipper, offscreen back surface Blt'ed to the window on flip); 0 =
 * the original exclusive fullscreen flipping chain (default). Windowed
 * mode is forced with OPENSQUADRON_WINDOWED=1. See d3d/init.h. */
int                 d3d_WindowedMode_dev = 0;

/* Not in the original: clipper of the windowed-mode primary surface. */
IDirectDrawClipper *dd_Clipper_dev;

/* ------------------------------------------------------------------ */
/*  Error-string table (one entry per DDERR / D3DERR code the binary */
/*  knows about).                                                     */
/* ------------------------------------------------------------------ */

/* Names kept verbatim (binary's rodata label + address suffix) so
 * cross-referencing against the decompiler database stays one-to-one. */

static const char D3DERR_COLORKEYATTACHED_63C458[]             = "\"D3DERR_COLORKEYATTACHED\"";
static const char D3DERR_VERTEXBUFFEROPTIMIZED_63C438[]        = "\"D3DERR_VERTEXBUFFEROPTIMIZED\"";
static const char D3DERR_VBUF_CREATE_FAILED_63C41C[]           = "\"D3DERR_VBUF_CREATE_FAILED\"";
static const char D3DERR_VERTEXBUFFERLOCKED_63C400[]           = "\"D3DERR_VERTEXBUFFERLOCKED\"";
static const char D3DERR_ZBUFFER_NOTPRESENT_63C3E4[]           = "\"D3DERR_ZBUFFER_NOTPRESENT\"";
static const char D3DERR_STENCILBUFFER_NOTPRESENT_63C3C0[]     = "\"D3DERR_STENCILBUFFER_NOTPRESENT\"";
static const char D3DERR_WRONGTEXTUREFORMAT_63C3A4[]           = "\"D3DERR_WRONGTEXTUREFORMAT\"";
static const char D3DERR_UNSUPPORTEDCOLOROPERATION_63C380[]    = "\"D3DERR_UNSUPPORTEDCOLOROPERATION\"";
static const char D3DERR_UNSUPPORTEDCOLORARG_63C360[]          = "\"D3DERR_UNSUPPORTEDCOLORARG\"";
static const char D3DERR_UNSUPPORTEDALPHAOPERATION_63C33C[]    = "\"D3DERR_UNSUPPORTEDALPHAOPERATION\"";
static const char D3DERR_UNSUPPORTEDALPHAARG_63C31C[]          = "\"D3DERR_UNSUPPORTEDALPHAARG\"";
static const char D3DERR_TOOMANYOPERATIONS_63C300[]            = "\"D3DERR_TOOMANYOPERATIONS\"";
static const char D3DERR_CONFLICTINGTEXTUREFILTER_63C2DC[]     = "\"D3DERR_CONFLICTINGTEXTUREFILTER\"";
static const char D3DERR_UNSUPPORTEDFACTORVALUE_63C2BC[]       = "\"D3DERR_UNSUPPORTEDFACTORVALUE\"";
static const char D3DERR_CONFLICTINGRENDERSTATE_63C29C[]       = "\"D3DERR_CONFLICTINGRENDERSTATE\"";
static const char D3DERR_UNSUPPORTEDTEXTUREFILTER_63C278[]     = "\"D3DERR_UNSUPPORTEDTEXTUREFILTER\"";
static const char D3DERR_TOOMANYPRIMITIVES_63C25C[]            = "\"D3DERR_TOOMANYPRIMITIVES\"";
static const char D3DERR_INVALIDMATRIX_63C244[]                = "\"D3DERR_INVALIDMATRIX\"";
static const char D3DERR_TOOMANYVERTICES_63C228[]              = "\"D3DERR_TOOMANYVERTICES\"";
static const char D3DERR_CONFLICTINGTEXTUREPALETTE_63C204[]    = "\"D3DERR_CONFLICTINGTEXTUREPALETTE\"";
static const char D3DERR_INVALIDVERTEXFORMAT_63C474[]          = "\"D3DERR_INVALIDVERTEXFORMAT\"";

static const char D3DERR_MATERIAL_DESTROY_FAILED_63C6B4[]      = "\"D3DERR_MATERIAL_DESTROY_FAILED\"";
static const char D3DERR_MATERIAL_SETDATA_FAILED_63C690[]      = "\"D3DERR_MATERIAL_SETDATA_FAILED\"";
static const char D3DERR_MATERIAL_GETDATA_FAILED_63C66C[]      = "\"D3DERR_MATERIAL_GETDATA_FAILED\"";
static const char D3DERR_INVALIDPALETTE_63C654[]               = "\"D3DERR_INVALIDPALETTE\"";
static const char D3DERR_ZBUFF_NEEDS_SYSTEMMEMORY_63C630[]     = "\"D3DERR_ZBUFF_NEEDS_SYSTEMMEMORY\"";
static const char D3DERR_ZBUFF_NEEDS_VIDEOMEMORY_63C60C[]      = "\"D3DERR_ZBUFF_NEEDS_VIDEOMEMORY\"";
static const char D3DERR_SURFACENOTINVIDMEM_63C5F0[]           = "\"D3DERR_SURFACENOTINVIDMEM\"";
static const char D3DERR_LIGHT_SET_FAILED_63C5D4[]             = "\"D3DERR_LIGHT_SET_FAILED\"";
static const char D3DERR_LIGHTHASVIEWPORT_63C5B8[]             = "\"D3DERR_LIGHTHASVIEWPORT\"";
static const char D3DERR_LIGHTNOTINTHISVIEWPORT_63C598[]       = "\"D3DERR_LIGHTNOTINTHISVIEWPORT\"";
static const char D3DERR_SCENE_IN_SCENE_63C580[]               = "\"D3DERR_SCENE_IN_SCENE\"";
static const char D3DERR_SCENE_NOT_IN_SCENE_63C564[]           = "\"D3DERR_SCENE_NOT_IN_SCENE\"";
static const char D3DERR_SCENE_BEGIN_FAILED_63C548[]           = "\"D3DERR_SCENE_BEGIN_FAILED\"";
static const char D3DERR_SCENE_END_FAILED_63C52C[]             = "\"D3DERR_SCENE_END_FAILED\"";
static const char D3DERR_INBEGIN_63C518[]                      = "\"D3DERR_INBEGIN\"";
static const char D3DERR_NOTINBEGIN_63C504[]                   = "\"D3DERR_NOTINBEGIN\"";
static const char D3DERR_NOVIEWPORTS_63C4EC[]                  = "\"D3DERR_NOVIEWPORTS\"";
static const char D3DERR_VIEWPORTDATANOTSET_63C4D0[]           = "\"D3DERR_VIEWPORTDATANOTSET\"";
static const char D3DERR_VIEWPORTHASNODEVICE_63C4B0[]          = "\"D3DERR_VIEWPORTHASNODEVICE\"";
static const char D3DERR_NOCURRENTVIEWPORT_63C494[]            = "\"D3DERR_NOCURRENTVIEWPORT\"";
static const char D3DERR_MATERIAL_CREATE_FAILED_63C6D8[]       = "\"D3DERR_MATERIAL_CREATE_FAILED\"";

static const char DDERR_NONONLOCALVIDMEM_63CB6C[]              = "\"DDERR_NONONLOCALVIDMEM\"";
static const char DDERR_CANTPAGELOCK_63CB54[]                  = "\"DDERR_CANTPAGELOCK\"";
static const char DDERR_CANTPAGEUNLOCK_63CB3C[]                = "\"DDERR_CANTPAGEUNLOCK\"";
static const char DDERR_NOTPAGELOCKED_63CB24[]                 = "\"DDERR_NOTPAGELOCKED\"";
static const char DDERR_MOREDATA_63CB10[]                      = "\"DDERR_MOREDATA\"";
static const char DDERR_EXPIRED_63CB00[]                       = "\"DDERR_EXPIRED\"";
static const char DDERR_VIDEONOTACTIVE_63CAE8[]                = "\"DDERR_VIDEONOTACTIVE\"";
static const char DDERR_DEVICEDOESNTOWNSURFACE_63CAC8[]        = "\"DDERR_DEVICEDOESNTOWNSURFACE\"";
static const char D3DERR_BADMAJORVERSION_63CAAC[]              = "\"D3DERR_BADMAJORVERSION\"";
static const char D3DERR_BADMINORVERSION_63CA90[]              = "\"D3DERR_BADMINORVERSION\"";
static const char D3DERR_INVALID_DEVICE_63CA78[]               = "\"D3DERR_INVALID_DEVICE\"";
static const char D3DERR_INITFAILED_63CA64[]                   = "\"D3DERR_INITFAILED\"";
static const char D3DERR_DEVICEAGGREGATED_63CA48[]             = "\"D3DERR_DEVICEAGGREGATED\"";
static const char D3DERR_EXECUTE_CREATE_FAILED_63CA28[]        = "\"D3DERR_EXECUTE_CREATE_FAILED\"";
static const char D3DERR_EXECUTE_DESTROY_FAILED_63CA08[]       = "\"D3DERR_EXECUTE_DESTROY_FAILED\"";
static const char D3DERR_EXECUTE_LOCK_FAILED_63C9E8[]          = "\"D3DERR_EXECUTE_LOCK_FAILED\"";
static const char D3DERR_EXECUTE_UNLOCK_FAILED_63C9C8[]        = "\"D3DERR_EXECUTE_UNLOCK_FAILED\"";
static const char D3DERR_EXECUTE_LOCKED_63C9B0[]               = "\"D3DERR_EXECUTE_LOCKED\"";
static const char D3DERR_EXECUTE_NOT_LOCKED_63C994[]           = "\"D3DERR_EXECUTE_NOT_LOCKED\"";
static const char D3DERR_EXECUTE_FAILED_63C97C[]               = "\"D3DERR_EXECUTE_FAILED\"";
static const char D3DERR_EXECUTE_CLIPPED_FAILED_63C95C[]       = "\"D3DERR_EXECUTE_CLIPPED_FAILED\"";
static const char D3DERR_TEXTURE_NO_SUPPORT_63C940[]           = "\"D3DERR_TEXTURE_NO_SUPPORT\"";
static const char D3DERR_TEXTURE_CREATE_FAILED_63C920[]        = "\"D3DERR_TEXTURE_CREATE_FAILED\"";
static const char D3DERR_TEXTURE_DESTROY_FAILED_63C900[]       = "\"D3DERR_TEXTURE_DESTROY_FAILED\"";
static const char D3DERR_TEXTURE_LOCK_FAILED_63C8E0[]          = "\"D3DERR_TEXTURE_LOCK_FAILED\"";
static const char D3DERR_TEXTURE_UNLOCK_FAILED_63C8C0[]        = "\"D3DERR_TEXTURE_UNLOCK_FAILED\"";
static const char D3DERR_TEXTURE_LOAD_FAILED_63C8A0[]          = "\"D3DERR_TEXTURE_LOAD_FAILED\"";
static const char D3DERR_TEXTURE_SWAP_FAILED_63C880[]          = "\"D3DERR_TEXTURE_SWAP_FAILED\"";
static const char D3DERR_TEXTURE_LOCKED_63C868[]               = "\"D3DERR_TEXTURE_LOCKED\"";
static const char D3DERR_TEXTURE_NOT_LOCKED_63C84C[]           = "\"D3DERR_TEXTURE_NOT_LOCKED\"";
static const char D3DERR_TEXTURE_GETSURF_FAILED_63C82C[]       = "\"D3DERR_TEXTURE_GETSURF_FAILED\"";
static const char D3DERR_MATRIX_CREATE_FAILED_63C80C[]         = "\"D3DERR_MATRIX_CREATE_FAILED\"";
static const char D3DERR_MATRIX_DESTROY_FAILED_63C7EC[]        = "\"D3DERR_MATRIX_DESTROY_FAILED\"";
static const char D3DERR_MATRIX_SETDATA_FAILED_63C7CC[]        = "\"D3DERR_MATRIX_SETDATA_FAILED\"";
static const char D3DERR_MATRIX_GETDATA_FAILED_63C7AC[]        = "\"D3DERR_MATRIX_GETDATA_FAILED\"";
static const char D3DERR_SETVIEWPORTDATA_FAILED_63C78C[]       = "\"D3DERR_SETVIEWPORTDATA_FAILED\"";
static const char D3DERR_INVALIDCURRENTVIEWPORT_63C76C[]       = "\"D3DERR_INVALIDCURRENTVIEWPORT\"";
static const char D3DERR_INVALIDPRIMITIVETYPE_63C74C[]         = "\"D3DERR_INVALIDPRIMITIVETYPE\"";
static const char D3DERR_INVALIDVERTEXTYPE_63C730[]            = "\"D3DERR_INVALIDVERTEXTYPE\"";
static const char D3DERR_TEXTURE_BADSIZE_63C714[]              = "\"D3DERR_TEXTURE_BADSIZE\"";
static const char D3DERR_INVALIDRAMPTEXTURE_63C6F8[]           = "\"D3DERR_INVALIDRAMPTEXTURE\"";

static const char DDERR_DCALREADYCREATED_63CB88[]              = "\"DDERR_DCALREADYCREATED\"";
static const char DDERR_IMPLICITLYCREATED_63CC48[]             = "\"DDERR_IMPLICITLYCREATED\"";
static const char DDERR_NOTPALETTIZED_63CC30[]                 = "\"DDERR_NOTPALETTIZED\"";
static const char DDERR_UNSUPPORTEDMODE_63CC18[]               = "\"DDERR_UNSUPPORTEDMODE\"";
static const char DDERR_NOMIPMAPHW_63CC04[]                    = "\"DDERR_NOMIPMAPHW\"";
static const char DDERR_INVALIDSURFACETYPE_63CBE8[]            = "\"DDERR_INVALIDSURFACETYPE\"";
static const char DDERR_NOOPTIMIZEHW_63CBD0[]                  = "\"DDERR_NOOPTIMIZEHW\"";
static const char DDERR_NOTLOADED_63CBBC[]                     = "\"DDERR_NOTLOADED\"";
static const char DDERR_NOFOCUSWINDOW_63CBA4[]                 = "\"DDERR_NOFOCUSWINDOW\"";
static const char DDERR_WRONGMODE_63CC64[]                     = "\"DDERR_WRONGMODE\"";

static const char DDERR_OVERLAYCOLORKEYONLYONEACTIVE_63D0B4[]  = "\"DDERR_OVERLAYCOLORKEYONLYONEACTIVE\"";
static const char DDERR_PALETTEBUSY_63D0A0[]                   = "\"DDERR_PALETTEBUSY\"";
static const char DDERR_COLORKEYNOTSET_63D088[]                = "\"DDERR_COLORKEYNOTSET\"";
static const char DDERR_SURFACEALREADYATTACHED_63D068[]        = "\"DDERR_SURFACEALREADYATTACHED\"";
static const char DDERR_SURFACEALREADYDEPENDENT_63D048[]       = "\"DDERR_SURFACEALREADYDEPENDENT\"";
static const char DDERR_SURFACEBUSY_63D034[]                   = "\"DDERR_SURFACEBUSY\"";
static const char DDERR_CANTLOCKSURFACE_63D01C[]               = "\"DDERR_CANTLOCKSURFACE\"";
static const char DDERR_SURFACEISOBSCURED_63D000[]             = "\"DDERR_SURFACEISOBSCURED\"";
static const char DDERR_SURFACELOST_63CFEC[]                   = "\"DDERR_SURFACELOST\"";
static const char DDERR_SURFACENOTATTACHED_63CFD0[]            = "\"DDERR_SURFACENOTATTACHED\"";
static const char DDERR_TOOBIGHEIGHT_63CFB8[]                  = "\"DDERR_TOOBIGHEIGHT\"";
static const char DDERR_TOOBIGSIZE_63CFA4[]                    = "\"DDERR_TOOBIGSIZE\"";
static const char DDERR_TOOBIGWIDTH_63CF90[]                   = "\"DDERR_TOOBIGWIDTH\"";
static const char DDERR_UNSUPPORTEDFORMAT_63CF74[]             = "\"DDERR_UNSUPPORTEDFORMAT\"";
static const char DDERR_UNSUPPORTEDMASK_63CF5C[]               = "\"DDERR_UNSUPPORTEDMASK\"";
static const char DDERR_INVALIDSTREAM_63CF44[]                 = "\"DDERR_INVALIDSTREAM\"";
static const char DDERR_VERTICALBLANKINPROGRESS_63CF24[]       = "\"DDERR_VERTICALBLANKINPROGRESS\"";
static const char DDERR_WASSTILLDRAWING_63CF0C[]               = "\"DDERR_WASSTILLDRAWING\"";
static const char DDERR_XALIGN_63CEFC[]                        = "\"DDERR_XALIGN\"";
static const char DDERR_INVALIDDIRECTDRAWGUID_63CEDC[]         = "\"DDERR_INVALIDDIRECTDRAWGUID\"";
static const char DDERR_DIRECTDRAWALREADYCREATED_63CEB8[]      = "\"DDERR_DIRECTDRAWALREADYCREATED\"";
static const char DDERR_NODIRECTDRAWHW_63CEA0[]                = "\"DDERR_NODIRECTDRAWHW\"";
static const char DDERR_PRIMARYSURFACEALREADYEXISTS_63CE7C[]   = "\"DDERR_PRIMARYSURFACEALREADYEXISTS\"";
static const char DDERR_NOEMULATION_63CE68[]                   = "\"DDERR_NOEMULATION\"";
static const char DDERR_REGIONTOOSMALL_63CE50[]                = "\"DDERR_REGIONTOOSMALL\"";
static const char DDERR_CLIPPERISUSINGHWND_63CE34[]            = "\"DDERR_CLIPPERISUSINGHWND\"";
static const char DDERR_NOCLIPPERATTACHED_63CE18[]             = "\"DDERR_NOCLIPPERATTACHED\"";
static const char DDERR_NOHWND_63CE08[]                        = "\"DDERR_NOHWND\"";
static const char DDERR_HWNDSUBCLASSED_63CDF0[]                = "\"DDERR_HWNDSUBCLASSED\"";
static const char DDERR_HWNDALREADYSET_63CDD8[]                = "\"DDERR_HWNDALREADYSET\"";
static const char DDERR_NOPALETTEATTACHED_63CDBC[]             = "\"DDERR_NOPALETTEATTACHED\"";
static const char DDERR_NOPALETTEHW_63CDA8[]                   = "\"DDERR_NOPALETTEHW\"";
static const char DDERR_BLTFASTCANTCLIP_63CD90[]               = "\"DDERR_BLTFASTCANTCLIP\"";
static const char DDERR_NOBLTHW_63CD80[]                       = "\"DDERR_NOBLTHW\"";
static const char DDERR_NODDROPSHW_63CD6C[]                    = "\"DDERR_NODDROPSHW\"";
static const char DDERR_OVERLAYNOTVISIBLE_63CD50[]             = "\"DDERR_OVERLAYNOTVISIBLE\"";
static const char DDERR_NOOVERLAYDEST_63CD38[]                 = "\"DDERR_NOOVERLAYDEST\"";
static const char DDERR_INVALIDPOSITION_63CD20[]               = "\"DDERR_INVALIDPOSITION\"";
static const char DDERR_NOTAOVERLAYSURFACE_63CD04[]            = "\"DDERR_NOTAOVERLAYSURFACE\"";
static const char DDERR_EXCLUSIVEMODEALREADYSET_63CCE4[]       = "\"DDERR_EXCLUSIVEMODEALREADYSET\"";
static const char DDERR_NOTFLIPPABLE_63CCCC[]                  = "\"DDERR_NOTFLIPPABLE\"";
static const char DDERR_CANTDUPLICATE_63CCB4[]                 = "\"DDERR_CANTDUPLICATE\"";
static const char DDERR_NOTLOCKED_63CCA0[]                     = "\"DDERR_NOTLOCKED\"";
static const char DDERR_CANTCREATEDC_63CC88[]                  = "\"DDERR_CANTCREATEDC\"";
static const char DDERR_NODC_63CC78[]                          = "\"DDERR_NODC\"";
static const char DDERR_OVERLAYCANTCLIP_63D0DC[]               = "\"DDERR_OVERLAYCANTCLIP\"";

static const char DDERR_NOCOLORKEY_63D2D0[]                    = "\"DDERR_NOCOLORKEY\"";
static const char DDERR_NOCOLORKEYHW_63D2B8[]                  = "\"DDERR_NOCOLORKEYHW\"";
static const char DDERR_NODIRECTDRAWSUPPORT_63D29C[]           = "\"DDERR_NODIRECTDRAWSUPPORT\"";
static const char DDERR_NOEXCLUSIVEMODE_63D284[]               = "\"DDERR_NOEXCLUSIVEMODE\"";
static const char DDERR_NOFLIPHW_63D270[]                      = "\"DDERR_NOFLIPHW\"";
static const char DDERR_NOGDI_63D260[]                         = "\"DDERR_NOGDI\"";
static const char DDERR_NOMIRRORHW_63D24C[]                    = "\"DDERR_NOMIRRORHW\"";
static const char DDERR_NOTFOUND_63D238[]                      = "\"DDERR_NOTFOUND\"";
static const char DDERR_NOOVERLAYHW_63D224[]                   = "\"DDERR_NOOVERLAYHW\"";
static const char DDERR_OVERLAPPINGRECTS_63D208[]              = "\"DDERR_OVERLAPPINGRECTS\"";
static const char DDERR_NORASTEROPHW_63D1F0[]                  = "\"DDERR_NORASTEROPHW\"";
static const char DDERR_NOROTATIONHW_63D1D8[]                  = "\"DDERR_NOROTATIONHW\"";
static const char DDERR_NOSTRETCHHW_63D1C4[]                   = "\"DDERR_NOSTRETCHHW\"";
static const char DDERR_NOT4BITCOLOR_63D1AC[]                  = "\"DDERR_NOT4BITCOLOR\"";
static const char DDERR_NOT4BITCOLORINDEX_63D190[]             = "\"DDERR_NOT4BITCOLORINDEX\"";
static const char DDERR_NOT8BITCOLOR_63D178[]                  = "\"DDERR_NOT8BITCOLOR\"";
static const char DDERR_NOTEXTUREHW_63D164[]                   = "\"DDERR_NOTEXTUREHW\"";
static const char DDERR_NOVSYNCHW_63D150[]                     = "\"DDERR_NOVSYNCHW\"";
static const char DDERR_NOZBUFFERHW_63D13C[]                   = "\"DDERR_NOZBUFFERHW\"";
static const char DDERR_NOZOVERLAYHW_63D124[]                  = "\"DDERR_NOZOVERLAYHW\"";
static const char DDERR_OUTOFCAPS_63D110[]                     = "\"DDERR_OUTOFCAPS\"";
static const char DDERR_OUTOFVIDEOMEMORY_63D0F4[]              = "\"DDERR_OUTOFVIDEOMEMORY\"";
static const char DDERR_NOCOOPERATIVELEVELSET_63D2E4[]         = "\"DDERR_NOCOOPERATIVELEVELSET\"";

static const char DDERR_INVALIDCAPS_63D3E0[]                   = "\"DDERR_INVALIDCAPS\"";
static const char DDERR_INVALIDCLIPLIST_63D3C8[]               = "\"DDERR_INVALIDCLIPLIST\"";
static const char DDERR_INVALIDMODE_63D3B4[]                   = "\"DDERR_INVALIDMODE\"";
static const char DDERR_INVALIDOBJECT_63D39C[]                 = "\"DDERR_INVALIDOBJECT\"";
static const char DDERR_INVALIDPIXELFORMAT_63D380[]            = "\"DDERR_INVALIDPIXELFORMAT\"";
static const char DDERR_INVALIDRECT_63D36C[]                   = "\"DDERR_INVALIDRECT\"";
static const char DDERR_LOCKEDSURFACES_63D354[]                = "\"DDERR_LOCKEDSURFACES\"";
static const char DDERR_NO3D_63D344[]                          = "\"DDERR_NO3D\"";
static const char DDERR_NOALPHAHW_63D330[]                     = "\"DDERR_NOALPHAHW\"";
static const char DDERR_NOCLIPLIST_63D31C[]                    = "\"DDERR_NOCLIPLIST\"";
static const char DDERR_NOCOLORCONVHW_63D304[]                 = "\"DDERR_NOCOLORCONVHW\"";
static const char DDERR_INCOMPATIBLEPRIMARY_63D3F4[]           = "\"DDERR_INCOMPATIBLEPRIMARY\"";
static const char DDERR_ALREADYINITIALIZED_63D48C[]            = "\"DDERR_ALREADYINITIALIZED\"";
static const char DDERR_CANNOTATTACHSURFACE_63D470[]           = "\"DDERR_CANNOTATTACHSURFACE\"";
static const char DDERR_CANNOTDETACHSURFACE_63D454[]           = "\"DDERR_CANNOTDETACHSURFACE\"";
static const char DDERR_CURRENTLYNOTAVAIL_63D438[]             = "\"DDERR_CURRENTLYNOTAVAIL\"";
static const char DDERR_EXCEPTION_63D424[]                     = "\"DDERR_EXCEPTION\"";
static const char DDERR_HEIGHTALIGN_63D410[]                   = "\"DDERR_HEIGHTALIGN\"";

static const char DDERR_OUTOFMEMORY_63D4A8[]                   = "\"DDERR_OUTOFMEMORY\"";
static const char DDERR_INVALIDPARAMS_63D4BC[]                 = "\"DDERR_INVALIDPARAMS\"";
static const char DDERR_NOTINITIALIZED_63D4D4[]                = "\"DDERR_NOTINITIALIZED\"";
static const char DDERR_UNSUPPORTED_63D4EC[]                   = "\"DDERR_UNSUPPORTED\"";
static const char DDERR_GENERIC_63D500[]                       = "\"DDERR_GENERIC\"";

/* ------------------------------------------------------------------ */
/*  d3d_LogError_577AF0                                                */
/* ------------------------------------------------------------------ */

/** @brief Logs "Error while <action> : <code name>" for a failed DirectDraw / Direct3D call. */
void __fastcall d3d_LogError_577AF0(const char *actionText, HRESULT error)
{
    const char *errorText;
    char unknownText[40];

    if ( error > -2005532085 )
    {
        if ( error > -2005532052 )
        {
            if ( error > -2005531932 )
            {
                if ( error > -2005530624 )
                {
                    switch ( error )
                    {
                        case -2005530622: errorText = D3DERR_COLORKEYATTACHED_63C458; break;
                        case -2005530612: errorText = D3DERR_VERTEXBUFFEROPTIMIZED_63C438; break;
                        case -2005530611: errorText = D3DERR_VBUF_CREATE_FAILED_63C41C; break;
                        case -2005530610: errorText = D3DERR_VERTEXBUFFERLOCKED_63C400; break;
                        case -2005530602: errorText = D3DERR_ZBUFFER_NOTPRESENT_63C3E4; break;
                        case -2005530601: errorText = D3DERR_STENCILBUFFER_NOTPRESENT_63C3C0; break;
                        case -2005530600: errorText = D3DERR_WRONGTEXTUREFORMAT_63C3A4; break;
                        case -2005530599: errorText = D3DERR_UNSUPPORTEDCOLOROPERATION_63C380; break;
                        case -2005530598: errorText = D3DERR_UNSUPPORTEDCOLORARG_63C360; break;
                        case -2005530597: errorText = D3DERR_UNSUPPORTEDALPHAOPERATION_63C33C; break;
                        case -2005530596: errorText = D3DERR_UNSUPPORTEDALPHAARG_63C31C; break;
                        case -2005530595: errorText = D3DERR_TOOMANYOPERATIONS_63C300; break;
                        case -2005530594: errorText = D3DERR_CONFLICTINGTEXTUREFILTER_63C2DC; break;
                        case -2005530593: errorText = D3DERR_UNSUPPORTEDFACTORVALUE_63C2BC; break;
                        case -2005530591: errorText = D3DERR_CONFLICTINGRENDERSTATE_63C29C; break;
                        case -2005530590: errorText = D3DERR_UNSUPPORTEDTEXTUREFILTER_63C278; break;
                        case -2005530589: errorText = D3DERR_TOOMANYPRIMITIVES_63C25C; break;
                        case -2005530588: errorText = D3DERR_INVALIDMATRIX_63C244; break;
                        case -2005530587: errorText = D3DERR_TOOMANYVERTICES_63C228; break;
                        case -2005530586: errorText = D3DERR_CONFLICTINGTEXTUREPALETTE_63C204; break;
                        default:          goto LABEL_216;
                    }
                }
                else if ( error == -2005530624 )
                {
                    errorText = D3DERR_INVALIDVERTEXFORMAT_63C474;
                }
                else
                {
                    switch ( error )
                    {
                        case -2005531931: errorText = D3DERR_MATERIAL_DESTROY_FAILED_63C6B4; break;
                        case -2005531930: errorText = D3DERR_MATERIAL_SETDATA_FAILED_63C690; break;
                        case -2005531929: errorText = D3DERR_MATERIAL_GETDATA_FAILED_63C66C; break;
                        case -2005531928: errorText = D3DERR_INVALIDPALETTE_63C654; break;
                        case -2005531927: errorText = D3DERR_ZBUFF_NEEDS_SYSTEMMEMORY_63C630; break;
                        case -2005531926: errorText = D3DERR_ZBUFF_NEEDS_VIDEOMEMORY_63C60C; break;
                        case -2005531925: errorText = D3DERR_SURFACENOTINVIDMEM_63C5F0; break;
                        case -2005531922: errorText = D3DERR_LIGHT_SET_FAILED_63C5D4; break;
                        case -2005531921: errorText = D3DERR_LIGHTHASVIEWPORT_63C5B8; break;
                        case -2005531920: errorText = D3DERR_LIGHTNOTINTHISVIEWPORT_63C598; break;
                        case -2005531912: errorText = D3DERR_SCENE_IN_SCENE_63C580; break;
                        case -2005531911: errorText = D3DERR_SCENE_NOT_IN_SCENE_63C564; break;
                        case -2005531910: errorText = D3DERR_SCENE_BEGIN_FAILED_63C548; break;
                        case -2005531909: errorText = D3DERR_SCENE_END_FAILED_63C52C; break;
                        case -2005531902: errorText = D3DERR_INBEGIN_63C518; break;
                        case -2005531901: errorText = D3DERR_NOTINBEGIN_63C504; break;
                        case -2005531900: errorText = D3DERR_NOVIEWPORTS_63C4EC; break;
                        case -2005531899: errorText = D3DERR_VIEWPORTDATANOTSET_63C4D0; break;
                        case -2005531898: errorText = D3DERR_VIEWPORTHASNODEVICE_63C4B0; break;
                        case -2005531897: errorText = D3DERR_NOCURRENTVIEWPORT_63C494; break;
                        default:          goto LABEL_216;
                    }
                }
            }
            else if ( error == -2005531932 )
            {
                errorText = D3DERR_MATERIAL_CREATE_FAILED_63C6D8;
            }
            else
            {
                switch ( error )
                {
                    case -2005532042: errorText = DDERR_NONONLOCALVIDMEM_63CB6C; break;
                    case -2005532032: errorText = DDERR_CANTPAGELOCK_63CB54; break;
                    case -2005532012: errorText = DDERR_CANTPAGEUNLOCK_63CB3C; break;
                    case -2005531992: errorText = DDERR_NOTPAGELOCKED_63CB24; break;
                    case -2005531982: errorText = DDERR_MOREDATA_63CB10; break;
                    case -2005531981: errorText = DDERR_EXPIRED_63CB00; break;
                    case -2005531977: errorText = DDERR_VIDEONOTACTIVE_63CAE8; break;
                    case -2005531973: errorText = DDERR_DEVICEDOESNTOWNSURFACE_63CAC8; break;
                    case -2005531972: errorText = D3DERR_BADMAJORVERSION_63CAAC; break;
                    case -2005531971: errorText = D3DERR_BADMINORVERSION_63CA90; break;
                    case -2005531967: errorText = D3DERR_INVALID_DEVICE_63CA78; break;
                    case -2005531966: errorText = D3DERR_INITFAILED_63CA64; break;
                    case -2005531965: errorText = D3DERR_DEVICEAGGREGATED_63CA48; break;
                    case -2005531962: errorText = D3DERR_EXECUTE_CREATE_FAILED_63CA28; break;
                    case -2005531961: errorText = D3DERR_EXECUTE_DESTROY_FAILED_63CA08; break;
                    case -2005531960: errorText = D3DERR_EXECUTE_LOCK_FAILED_63C9E8; break;
                    case -2005531959: errorText = D3DERR_EXECUTE_UNLOCK_FAILED_63C9C8; break;
                    case -2005531958: errorText = D3DERR_EXECUTE_LOCKED_63C9B0; break;
                    case -2005531957: errorText = D3DERR_EXECUTE_NOT_LOCKED_63C994; break;
                    case -2005531956: errorText = D3DERR_EXECUTE_FAILED_63C97C; break;
                    case -2005531955: errorText = D3DERR_EXECUTE_CLIPPED_FAILED_63C95C; break;
                    case -2005531952: errorText = D3DERR_TEXTURE_NO_SUPPORT_63C940; break;
                    case -2005531951: errorText = D3DERR_TEXTURE_CREATE_FAILED_63C920; break;
                    case -2005531950: errorText = D3DERR_TEXTURE_DESTROY_FAILED_63C900; break;
                    case -2005531949: errorText = D3DERR_TEXTURE_LOCK_FAILED_63C8E0; break;
                    case -2005531948: errorText = D3DERR_TEXTURE_UNLOCK_FAILED_63C8C0; break;
                    case -2005531947: errorText = D3DERR_TEXTURE_LOAD_FAILED_63C8A0; break;
                    case -2005531946: errorText = D3DERR_TEXTURE_SWAP_FAILED_63C880; break;
                    case -2005531945: errorText = D3DERR_TEXTURE_LOCKED_63C868; break;
                    case -2005531944: errorText = D3DERR_TEXTURE_NOT_LOCKED_63C84C; break;
                    case -2005531943: errorText = D3DERR_TEXTURE_GETSURF_FAILED_63C82C; break;
                    case -2005531942: errorText = D3DERR_MATRIX_CREATE_FAILED_63C80C; break;
                    case -2005531941: errorText = D3DERR_MATRIX_DESTROY_FAILED_63C7EC; break;
                    case -2005531940: errorText = D3DERR_MATRIX_SETDATA_FAILED_63C7CC; break;
                    case -2005531939: errorText = D3DERR_MATRIX_GETDATA_FAILED_63C7AC; break;
                    case -2005531938: errorText = D3DERR_SETVIEWPORTDATA_FAILED_63C78C; break;
                    case -2005531937: errorText = D3DERR_INVALIDCURRENTVIEWPORT_63C76C; break;
                    case -2005531936: errorText = D3DERR_INVALIDPRIMITIVETYPE_63C74C; break;
                    case -2005531935: errorText = D3DERR_INVALIDVERTEXTYPE_63C730; break;
                    case -2005531934: errorText = D3DERR_TEXTURE_BADSIZE_63C714; break;
                    case -2005531933: errorText = D3DERR_INVALIDRAMPTEXTURE_63C6F8; break;
                    default:          goto LABEL_216;
                }
            }
        }
        else if ( error == -2005532052 )
        {
            errorText = DDERR_DCALREADYCREATED_63CB88;
        }
        else
        {
            switch ( error )
            {
                case -2005532084: errorText = DDERR_IMPLICITLYCREATED_63CC48; break;
                case -2005532083: errorText = DDERR_NOTPALETTIZED_63CC30; break;
                case -2005532082: errorText = DDERR_UNSUPPORTEDMODE_63CC18; break;
                case -2005532081: errorText = DDERR_NOMIPMAPHW_63CC04; break;
                case -2005532080: errorText = DDERR_INVALIDSURFACETYPE_63CBE8; break;
                case -2005532072: errorText = DDERR_NOOPTIMIZEHW_63CBD0; break;
                case -2005532071: errorText = DDERR_NOTLOADED_63CBBC; break;
                case -2005532070: errorText = DDERR_NOFOCUSWINDOW_63CBA4; break;
                default:          goto LABEL_216;
            }
        }
    }
    else
    {
        if ( error == -2005532085 )
        {
            errorText = DDERR_WRONGMODE_63CC64;
            goto LABEL_217;
        }
        if ( error > -2005532290 )
        {
            switch ( error )
            {
                case -2005532288: errorText = DDERR_OVERLAYCOLORKEYONLYONEACTIVE_63D0B4; break;
                case -2005532285: errorText = DDERR_PALETTEBUSY_63D0A0; break;
                case -2005532272: errorText = DDERR_COLORKEYNOTSET_63D088; break;
                case -2005532262: errorText = DDERR_SURFACEALREADYATTACHED_63D068; break;
                case -2005532252: errorText = DDERR_SURFACEALREADYDEPENDENT_63D048; break;
                case -2005532242: errorText = DDERR_SURFACEBUSY_63D034; break;
                case -2005532237: errorText = DDERR_CANTLOCKSURFACE_63D01C; break;
                case -2005532232: errorText = DDERR_SURFACEISOBSCURED_63D000; break;
                case -2005532222: errorText = DDERR_SURFACELOST_63CFEC; break;
                case -2005532212: errorText = DDERR_SURFACENOTATTACHED_63CFD0; break;
                case -2005532202: errorText = DDERR_TOOBIGHEIGHT_63CFB8; break;
                case -2005532192: errorText = DDERR_TOOBIGSIZE_63CFA4; break;
                case -2005532182: errorText = DDERR_TOOBIGWIDTH_63CF90; break;
                case -2005532162: errorText = DDERR_UNSUPPORTEDFORMAT_63CF74; break;
                case -2005532152: errorText = DDERR_UNSUPPORTEDMASK_63CF5C; break;
                case -2005532151: errorText = DDERR_INVALIDSTREAM_63CF44; break;
                case -2005532135: errorText = DDERR_VERTICALBLANKINPROGRESS_63CF24; break;
                case -2005532132: errorText = DDERR_WASSTILLDRAWING_63CF0C; break;
                case -2005532112: errorText = DDERR_XALIGN_63CEFC; break;
                case -2005532111: errorText = DDERR_INVALIDDIRECTDRAWGUID_63CEDC; break;
                case -2005532110: errorText = DDERR_DIRECTDRAWALREADYCREATED_63CEB8; break;
                case -2005532109: errorText = DDERR_NODIRECTDRAWHW_63CEA0; break;
                case -2005532108: errorText = DDERR_PRIMARYSURFACEALREADYEXISTS_63CE7C; break;
                case -2005532107: errorText = DDERR_NOEMULATION_63CE68; break;
                case -2005532106: errorText = DDERR_REGIONTOOSMALL_63CE50; break;
                case -2005532105: errorText = DDERR_CLIPPERISUSINGHWND_63CE34; break;
                case -2005532104: errorText = DDERR_NOCLIPPERATTACHED_63CE18; break;
                case -2005532103: errorText = DDERR_NOHWND_63CE08; break;
                case -2005532102: errorText = DDERR_HWNDSUBCLASSED_63CDF0; break;
                case -2005532101: errorText = DDERR_HWNDALREADYSET_63CDD8; break;
                case -2005532100: errorText = DDERR_NOPALETTEATTACHED_63CDBC; break;
                case -2005532099: errorText = DDERR_NOPALETTEHW_63CDA8; break;
                case -2005532098: errorText = DDERR_BLTFASTCANTCLIP_63CD90; break;
                case -2005532097: errorText = DDERR_NOBLTHW_63CD80; break;
                case -2005532096: errorText = DDERR_NODDROPSHW_63CD6C; break;
                case -2005532095: errorText = DDERR_OVERLAYNOTVISIBLE_63CD50; break;
                case -2005532094: errorText = DDERR_NOOVERLAYDEST_63CD38; break;
                case -2005532093: errorText = DDERR_INVALIDPOSITION_63CD20; break;
                case -2005532092: errorText = DDERR_NOTAOVERLAYSURFACE_63CD04; break;
                case -2005532091: errorText = DDERR_EXCLUSIVEMODEALREADYSET_63CCE4; break;
                case -2005532090: errorText = DDERR_NOTFLIPPABLE_63CCCC; break;
                case -2005532089: errorText = DDERR_CANTDUPLICATE_63CCB4; break;
                case -2005532088: errorText = DDERR_NOTLOCKED_63CCA0; break;
                case -2005532087: errorText = DDERR_CANTCREATEDC_63CC88; break;
                case -2005532086: errorText = DDERR_NODC_63CC78; break;
                default:          goto LABEL_216;
            }
        }
        else
        {
            if ( error == -2005532290 )
            {
                errorText = DDERR_OVERLAYCANTCLIP_63D0DC;
                goto LABEL_217;
            }
            if ( error > -2005532460 )
            {
                switch ( error )
                {
                    case -2005532457: errorText = DDERR_NOCOLORKEY_63D2D0; break;
                    case -2005532452: errorText = DDERR_NOCOLORKEYHW_63D2B8; break;
                    case -2005532450: errorText = DDERR_NODIRECTDRAWSUPPORT_63D29C; break;
                    case -2005532447: errorText = DDERR_NOEXCLUSIVEMODE_63D284; break;
                    case -2005532442: errorText = DDERR_NOFLIPHW_63D270; break;
                    case -2005532432: errorText = DDERR_NOGDI_63D260; break;
                    case -2005532422: errorText = DDERR_NOMIRRORHW_63D24C; break;
                    case -2005532417: errorText = DDERR_NOTFOUND_63D238; break;
                    case -2005532412: errorText = DDERR_NOOVERLAYHW_63D224; break;
                    case -2005532402: errorText = DDERR_OVERLAPPINGRECTS_63D208; break;
                    case -2005532392: errorText = DDERR_NORASTEROPHW_63D1F0; break;
                    case -2005532382: errorText = DDERR_NOROTATIONHW_63D1D8; break;
                    case -2005532362: errorText = DDERR_NOSTRETCHHW_63D1C4; break;
                    case -2005532356: errorText = DDERR_NOT4BITCOLOR_63D1AC; break;
                    case -2005532355: errorText = DDERR_NOT4BITCOLORINDEX_63D190; break;
                    case -2005532352: errorText = DDERR_NOT8BITCOLOR_63D178; break;
                    case -2005532342: errorText = DDERR_NOTEXTUREHW_63D164; break;
                    case -2005532337: errorText = DDERR_NOVSYNCHW_63D150; break;
                    case -2005532332: errorText = DDERR_NOZBUFFERHW_63D13C; break;
                    case -2005532322: errorText = DDERR_NOZOVERLAYHW_63D124; break;
                    case -2005532312: errorText = DDERR_OUTOFCAPS_63D110; break;
                    case -2005532292: errorText = DDERR_OUTOFVIDEOMEMORY_63D0F4; break;
                    default:          goto LABEL_216;
                }
            }
            else
            {
                if ( error == -2005532460 )
                {
                    errorText = DDERR_NOCOOPERATIVELEVELSET_63D2E4;
                    goto LABEL_217;
                }
                if ( error > -2005532577 )
                {
                    switch ( error )
                    {
                        case -2005532572: errorText = DDERR_INVALIDCAPS_63D3E0; break;
                        case -2005532562: errorText = DDERR_INVALIDCLIPLIST_63D3C8; break;
                        case -2005532552: errorText = DDERR_INVALIDMODE_63D3B4; break;
                        case -2005532542: errorText = DDERR_INVALIDOBJECT_63D39C; break;
                        case -2005532527: errorText = DDERR_INVALIDPIXELFORMAT_63D380; break;
                        case -2005532522: errorText = DDERR_INVALIDRECT_63D36C; break;
                        case -2005532512: errorText = DDERR_LOCKEDSURFACES_63D354; break;
                        case -2005532502: errorText = DDERR_NO3D_63D344; break;
                        case -2005532492: errorText = DDERR_NOALPHAHW_63D330; break;
                        case -2005532467: errorText = DDERR_NOCLIPLIST_63D31C; break;
                        case -2005532462: errorText = DDERR_NOCOLORCONVHW_63D304; break;
                        default:          goto LABEL_216;
                    }
                }
                else
                {
                    if ( error == -2005532577 )
                    {
                        errorText = DDERR_INCOMPATIBLEPRIMARY_63D3F4;
                        goto LABEL_217;
                    }
                    if ( error <= -2005532667 )
                    {
                        if ( error == -2005532667 )
                        {
                            errorText = DDERR_ALREADYINITIALIZED_63D48C;
                            goto LABEL_217;
                        }
                        if ( error > -2147221008 )
                        {
                            if ( error == -2147024882 )
                            {
                                errorText = DDERR_OUTOFMEMORY_63D4A8;
                                goto LABEL_217;
                            }
                            if ( error == -2147024809 )
                            {
                                errorText = DDERR_INVALIDPARAMS_63D4BC;
                                goto LABEL_217;
                            }
                        }
                        else
                        {
                            switch ( error )
                            {
                                case -2147221008:
                                    errorText = DDERR_NOTINITIALIZED_63D4D4;
                                    goto LABEL_217;
                                case -2147467263:
                                    errorText = DDERR_UNSUPPORTED_63D4EC;
                                    goto LABEL_217;
                                case -2147467259:
                                    errorText = DDERR_GENERIC_63D500;
                                    goto LABEL_217;
                            }
                        }
LABEL_216:
                        errorText = unknownText;
                        sprintf(unknownText, "unknown 0x%08x", error);
                        goto LABEL_217;
                    }
                    switch ( error )
                    {
                        case -2005532662: errorText = DDERR_CANNOTATTACHSURFACE_63D470; break;
                        case -2005532652: errorText = DDERR_CANNOTDETACHSURFACE_63D454; break;
                        case -2005532632: errorText = DDERR_CURRENTLYNOTAVAIL_63D438; break;
                        case -2005532617: errorText = DDERR_EXCEPTION_63D424; break;
                        case -2005532582: errorText = DDERR_HEIGHTALIGN_63D410; break;
                        default:          goto LABEL_216;
                    }
                }
            }
        }
    }
LABEL_217:
    app_LogPrintf_587A50("Error while %s : %s\n", actionText, errorText);
}

/* ------------------------------------------------------------------ */
/*  d3d_SetProjection_5789B0                                           */
/* ------------------------------------------------------------------ */

/** @brief Loads identity world / view transforms and the projection matrix into the device. */
HRESULT __fastcall d3d_SetProjection_5789B0(IDirect3DDevice3 *device,
                                            float nearPlane,
                                            float farNearRatio)
{
    HRESULT   hr;
    D3DMATRIX projMatrix;
    D3DMATRIX worldMatrix;
    D3DMATRIX viewMatrix;

    memset(&worldMatrix, 0, sizeof(worldMatrix));
    worldMatrix._44 = 1.0f;
    worldMatrix._33 = 1.0f;
    worldMatrix._22 = 1.0f;
    worldMatrix._11 = 1.0f;
    memset(&viewMatrix, 0, sizeof(viewMatrix));
    viewMatrix._44 = 1.0f;
    viewMatrix._33 = 1.0f;
    viewMatrix._22 = 1.0f;
    viewMatrix._11 = 1.0f;
    memset(&projMatrix, 0, sizeof(projMatrix));
    projMatrix._44 = 1.0f;
    projMatrix._33 = 1.0f;
    projMatrix._22 = 1.0f;
    projMatrix._11 = 1.0f;
    if ( !(farNearRatio > nearPlane) )
        return 1;                       /* fcomp + test ah,41h: NaN returns 1 too */
    hr = device->lpVtbl->SetTransform(device, D3DTRANSFORMSTATE_WORLD, &worldMatrix);
    if ( !hr )
    {
        hr = device->lpVtbl->SetTransform(device, D3DTRANSFORMSTATE_VIEW, &viewMatrix);
        if ( !hr )
        {
            projMatrix._43 = 0.0f;
            projMatrix._34 = 1.0f;
            projMatrix._44 = nearPlane;
            projMatrix._33 = nearPlane / (farNearRatio - nearPlane) + 1.0f;
            return device->lpVtbl->SetTransform(device, D3DTRANSFORMSTATE_PROJECTION, &projMatrix);
        }
    }
    return hr;
}

/*
 * Not in the original: 60 FPS frame cap of the windowed present.
 *
 * The binary's frame limiter is this very function: fullscreen it does
 * Flip(DDFLIP_WAIT), which vsync-locks to the 640x480@60Hz display MODE = 60 FPS.
 * In windowed mode a flipping-chain Flip is impossible, so the
 * windowed branch below does WaitForVerticalBlank + Blt -- but that paces to the
 * DESKTOP refresh (120/144/165 Hz), not 60. The engine's cutscene + gameplay
 * advance PER FRAME (t += dt, dt effectively a fixed step), so on a >60 Hz
 * monitor everything plays proportionally too fast. Pace the windowed present to
 * 60 FPS so per-frame tempo matches the original regardless of monitor refresh.
 *
 * Measured throttle-to-throttle, so the WaitForVerticalBlank + Blt of the frame
 * are absorbed into the 1/60 s budget. Uses the kernel32/winmm timers
 * (timeBeginPeriod declared locally; winmm requested by the pragma below so
 * every executable linking this object file resolves it).
 */
extern unsigned __stdcall timeBeginPeriod(unsigned uPeriod);
#pragma comment(lib, "winmm.lib")
static void d3d_ThrottleTo60Hz_dev(void)
{
    static LARGE_INTEGER freq = { 0 };
    static LARGE_INTEGER last = { 0 };
    static double        target = 1.0 / 60.0;
    LARGE_INTEGER now;
    double elapsed;
    double remaining;

    if ( !freq.QuadPart )
    {
        timeBeginPeriod(1);
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&last);
        return;
    }
    for ( ;; )
    {
        QueryPerformanceCounter(&now);
        elapsed = (double)(now.QuadPart - last.QuadPart) / (double)freq.QuadPart;
        remaining = target - elapsed;
        if ( remaining <= 0.0 )
            break;
        if ( remaining > 0.002 )                 /* sleep the bulk, yield CPU */
            Sleep((DWORD)((remaining - 0.001) * 1000.0));
        /* else busy-spin the final ~1-2 ms for frame-boundary precision */
    }
    QueryPerformanceCounter(&last);
}


/* ------------------------------------------------------------------ */
/*  d3d_FlipSurface_578C10                                             */
/* ------------------------------------------------------------------ */

/** @brief Presents the frame: IDirectDrawSurface4::Flip on d3d_PrimarySurface_73A514. */
HRESULT __cdecl d3d_FlipSurface_578C10(void)
{
    HRESULT hr;

    /* Not in the original: no primary surface (renderer not up) -> DDERR_GENERIC. */
    if ( !d3d_PrimarySurface_73A514 )
        return DDERR_GENERIC;

    /* Not in the original: 60 FPS cap of the windowed present. */
    if ( d3d_WindowedMode_dev )
        d3d_ThrottleTo60Hz_dev();

    /* Not in the original: windowed present -- the plain primary has no flipping
     * chain, so the offscreen back surface (the whole composed frame,
     * d3d_TotalHeight_73A504 lines) is Blt'ed into the window client rect
     * after a vertical-blank wait. */
    if ( d3d_WindowedMode_dev )
    {
        RECT  clientRc, dstRc, srcRc;
        POINT topLeft;

        if ( !app_Instance_796620.handle || !d3d_BackSurface_73A518 )
            return DDERR_GENERIC;


        GetClientRect(app_Instance_796620.handle, &clientRc);
        topLeft.x = 0;
        topLeft.y = 0;
        ClientToScreen(app_Instance_796620.handle, &topLeft);
        dstRc.left   = topLeft.x;
        dstRc.top    = topLeft.y;
        dstRc.right  = topLeft.x + (clientRc.right  - clientRc.left);
        dstRc.bottom = topLeft.y + (clientRc.bottom - clientRc.top);

        srcRc.left   = 0;
        srcRc.top    = 0;
        srcRc.right  = d3d_CurrentWidth_73A500;
        srcRc.bottom = d3d_TotalHeight_73A504;

        if ( d3d_DirectDraw4_72B588 )
        {
            d3d_DirectDraw4_72B588->lpVtbl->WaitForVerticalBlank(
                d3d_DirectDraw4_72B588, DDWAITVB_BLOCKBEGIN, NULL);
        }

        hr = d3d_PrimarySurface_73A514->lpVtbl->Blt(
                d3d_PrimarySurface_73A514, &dstRc,
                d3d_BackSurface_73A518, &srcRc,
                DDBLT_WAIT, NULL);
        if ( hr == DDERR_SURFACELOST )
        {
            d3d_PrimarySurface_73A514->lpVtbl->Restore(d3d_PrimarySurface_73A514);
            d3d_BackSurface_73A518->lpVtbl->Restore(d3d_BackSurface_73A518);
        }
        return hr;
    }

    if ( (d3d_RenderFlags_73A724 & 2) != 0 )
        hr = d3d_PrimarySurface_73A514->lpVtbl->Flip(d3d_PrimarySurface_73A514, NULL, DDFLIP_WAIT);
    else
        hr = d3d_PrimarySurface_73A514->lpVtbl->Flip(d3d_PrimarySurface_73A514, NULL,
                                                     DDFLIP_WAIT | DDFLIP_NOVSYNC);
    if ( hr == DDERR_SURFACELOST )
        return d3d_DirectDraw4_72B588->lpVtbl->RestoreAllSurfaces(d3d_DirectDraw4_72B588);
    return hr;
}

/**
 * @brief Not in the original: per-frame windowed present. See d3d/init.h.
 *
 * No-op in fullscreen (d3d_WindowedMode_dev == 0): the primary is the
 * visible front buffer. Windowed, the composed frame lives on the
 * offscreen back surface and reaches the window only through
 * d3d_FlipSurface_578C10's Blt; this does that flip once per frame under
 * the HAL render semaphore.
 */
void d3d_PresentWindowed_dev(void)
{
    if ( !d3d_WindowedMode_dev )
        return;

    (void)hal_Lock_56E930();
    (void)d3d_FlipSurface_578C10();
    (void)hal_Unlock_56E940();
}

/* ------------------------------------------------------------------ */
/*  d3d_DispatchCommandsThunk_578C50                                   */
/* ------------------------------------------------------------------ */

/** @brief Jump thunk to d3d_DispatchCommands_578C60. */
char __fastcall d3d_DispatchCommandsThunk_578C50(struct hal_cmd_header *cmdPtr)
{
    return d3d_DispatchCommands_578C60(cmdPtr);
}

/* ------------------------------------------------------------------ */
/*  d3d_DispatchCommands_578C60                                        */
/* ------------------------------------------------------------------ */

/** @brief Read a pointer from an unaligned command-stream offset. */
static void *cmd_ptr(const void *ptr)
{
    void *value;
    memcpy(&value, ptr, sizeof(value));
    return value;
}

/** @brief Read a float from an unaligned command-stream offset. */
static float cmd_float(const void *ptr)
{
    float value;
    memcpy(&value, ptr, sizeof(value));
    return value;
}

/** @brief Read a 32-bit integer from an unaligned command-stream offset. */
static int cmd_int(const void *ptr)
{
    int value;
    memcpy(&value, ptr, sizeof(value));
    return value;
}

/** @brief Executes one HAL command list on the Direct3D device between BeginScene and EndScene. */
char __fastcall d3d_DispatchCommands_578C60(struct hal_cmd_header *cmdPtr)
{
    uint8_t                 *bufferPtr;
    uint8_t                  depthBefore;
    int                      popIndex;
    int                      pushIndex;
    struct math_matrix4x4   *viewProj;
    uint32_t                 flagsWBuffer;
    float                    minWBias;
    bool                     linearFilter;
    uint32_t                 flagsFilter;
    uint32_t                 flagsFog;
    uint8_t                  ditherMode;
    uint32_t                 flagsBatch;
    struct hal_material     *material;
    int                      shadowData;
    uint32_t                 flagsCull;
    uint16_t                 texFormat;
    uint16_t                 materialIndex;
    IDirect3DDevice3Vtbl    *deviceVtbl;
    unsigned int             addressU;
    unsigned int             addressV;
    uint32_t                 flagsAlpha;
    uint8_t                  callDepth;
    uintptr_t                callStack[16];

    hal_SnapshotDispatchTSC_569F10();
    if ( d3d_D3DDevice_73A524->lpVtbl->BeginScene(d3d_D3DDevice_73A524) )
    {
        d3d_D3DDevice_73A524->lpVtbl->EndScene(d3d_D3DDevice_73A524);
        return 0;
    }
    /* bufferPtr = command block containing cmdPtr; 0xFF at the end of a
     * block follows block->next. */
    bufferPtr = (uint8_t *)hal_CmdPtrToBlock_569F00((char *)cmdPtr);
    callDepth = 0;
    for ( ;; )
    {
        while ( cmdPtr->id == 0xFF )
        {
            bufferPtr = *(uint8_t **)bufferPtr;       /* next block, records start at +8 */
            cmdPtr    = (struct hal_cmd_header *)(bufferPtr + 8);
        }
        switch ( cmdPtr->id )
        {
            case 0x00u:
                depthBefore = callDepth;
                if ( callDepth )
                {
                    --callDepth;                      /* return from a 0x02 call: pop {cmdPtr, bufferPtr} */
                    popIndex  = 2 * (uint8_t)(depthBefore - 1);
                    bufferPtr = (uint8_t *)callStack[popIndex + 1];
                    cmdPtr    = (struct hal_cmd_header *)callStack[popIndex];
                    continue;
                }
                d3d_D3DDevice_73A524->lpVtbl->EndScene(d3d_D3DDevice_73A524);
                hal_UpdateDispatchTime_569F20();
                return 1;

            case 0x01u:
                goto jump_to_target;

            case 0x02u:
                pushIndex = 2 * callDepth;            /* depth is not range checked (8 frames) */
                callStack[pushIndex + 1] = (uintptr_t)bufferPtr;
                callStack[pushIndex]     = (uintptr_t)(cmdPtr + 8);
                ++callDepth;
jump_to_target:
                cmdPtr    = (struct hal_cmd_header *)cmd_ptr(&cmdPtr[4].id);
                bufferPtr = (uint8_t *)hal_CmdPtrToBlock_569F00((char *)cmdPtr);
                continue;

            case 0x03u:
                d3d_ExecuteClear_57B640((struct hal_cmd_clear *)cmdPtr);
                cmdPtr += 8;
                continue;

            case 0x04u:
                d3d_ExecuteSetClipRect_57B420((struct hal_cmd_clip *)cmdPtr);
                d3d_SetFogState_57B7D0();
                cmdPtr += 20;
                continue;

            case 0x05u:
                math_MultiplyMatrix4x4by4x3_568390(
                    d3d_ViewProjMatrix_6D151C,
                    (struct math_matrix4x3 *)cmd_ptr(&cmdPtr[4].id),
                    &d3d_WorldViewProjMatrix_6D18B0);
                cmdPtr += 8;
                continue;

            case 0x06u:
                viewProj = (struct math_matrix4x4 *)cmd_ptr(&cmdPtr[4].id);
                cmdPtr += 8;
                d3d_ViewProjMatrix_6D151C = viewProj;
                continue;

            case 0x07u:
                if ( (cmdPtr[2].id & 2) != 0 )
                {
                    /* scale >= 0 (fcomp + test ah,1); NaN takes the else
                     * branch (scale 0, bias 1). */
                    if ( cmd_float(&cmdPtr[4].id) >= 0.0f )
                    {
                        d3d_WBufferScale_73A73C = cmd_float(&cmdPtr[4].id);
                        d3d_WBufferBias_73A738  = cmd_float(&cmdPtr[8].id)
                                                / cmd_float(&cmdPtr[12].id)
                                                * d3d_NearClip_73A734;
                        minWBias     = d3d_NearClip_73A734 / d3d_FarClip_73A730;
                        flagsWBuffer = d3d_RenderFlags_73A724;
                        /* bias < near/far, or unordered: clamp */
                        if ( !(d3d_WBufferBias_73A738 >= minWBias) )
                            d3d_WBufferBias_73A738 = minWBias;
                        flagsWBuffer |= 0x01u;
                    }
                    else
                    {
                        flagsWBuffer = d3d_RenderFlags_73A724;
                        d3d_WBufferScale_73A73C = 0.0f;
                        d3d_WBufferBias_73A738  = 1.0f;
                        flagsWBuffer |= 0x01u;
                    }
                }
                else
                {
                    flagsWBuffer = d3d_RenderFlags_73A724 & ~0x01u;
                }
                d3d_RenderFlags_73A724 = flagsWBuffer;
                /* cmd[2] bit 0 clear -> D3DTFG_LINEAR / D3DTFN_LINEAR (2),
                 * set -> POINT (1); flag 0x40 = linear. */
                linearFilter = (cmdPtr[2].id & 1) == 0;
                d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                    d3d_D3DDevice_73A524, 0, D3DTSS_MAGFILTER, (DWORD)linearFilter + 1);
                d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                    d3d_D3DDevice_73A524, 0, D3DTSS_MINFILTER, (DWORD)linearFilter + 1);
                flagsFilter = d3d_RenderFlags_73A724;
                if ( linearFilter )
                    flagsFilter |= 0x40u;
                else
                    flagsFilter &= ~0x40u;
                d3d_RenderFlags_73A724 = flagsFilter;
                flagsFog = d3d_RenderFlags_73A724;
                if ( (cmdPtr[2].id & 4) != 0 )
                {
                    flagsFog |= 0x08u;
                    d3d_RenderFlags_73A724 = flagsFog;
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_FOGENABLE, 1u);
                }
                else
                {
                    flagsFog &= ~0x08u;
                    d3d_RenderFlags_73A724 = flagsFog;
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_FOGENABLE, 0u);
                }
                ditherMode = cmdPtr[1].id;
                if ( ditherMode )
                {
                    if ( ditherMode <= 3u )
                    {
                        /* dither mode 1..3 -> TRUE, 0 -> FALSE, > 3 unchanged */
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_DITHERENABLE, 1u);
                        cmdPtr += 20;
                        continue;
                    }
                }
                else
                {
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_DITHERENABLE, 0u);
                }
                cmdPtr += 20;
                continue;

            case 0x08u:
                flagsBatch = d3d_RenderFlags_73A724;
                if ( cmdPtr[1].id )
                    flagsBatch |= 0x10u;
                else
                    flagsBatch &= ~0x10u;
                cmdPtr += 4;
                d3d_RenderFlags_73A724 = flagsBatch;
                continue;

            case 0x09u:
                d3d_SetZBufferState_57B6D0((char)cmdPtr[2].id, (char)cmdPtr[1].id);
                cmdPtr += 4;
                continue;

            case 0x0Au:
                d3d_D3DDevice_73A524->lpVtbl->SetTexture(d3d_D3DDevice_73A524, 0, NULL);
                if ( d3d_AlphaTestSupported_73A786 )
                {
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_ALPHATESTENABLE, 0u);
                }
                else
                {
                    /* no alpha test: alpha key emulation off (flag 0x20) */
                    d3d_DisableAlphaBlend_57B720();
                    d3d_RenderFlags_73A724 &= ~0x20u;
                }
                goto bind_material;

            case 0x0Bu:
                d3d_TransformVertices_5796B0((float *)cmd_ptr(&cmdPtr[4].id),
                                             cmd_int(&cmdPtr[12].id),
                                             (char)cmdPtr[1].id);
                if ( d3d_LightingEnabled_73A511 )
                {
                    shadowData = cmd_int(&cmdPtr[16].id);
                    if ( shadowData )
                        hal_SetLightGeometry_581E50(cmd_ptr(&cmdPtr[4].id),
                                                   cmd_int(&cmdPtr[12].id),
                                                   (char)cmdPtr[1].id,
                                                   cmd_ptr(&cmdPtr[8].id),
                                                   shadowData,
                                                   (char)cmdPtr[2].id);
                }
                cmdPtr += 20;
                continue;

            case 0x0Cu:
                /* integer copies of x / y; half extents = w * 0.5f, h * 0.5f */
                memcpy(&d3d_BillboardX_73A774, &cmdPtr[4].id, sizeof(d3d_BillboardX_73A774));
                cmdPtr += 20;
                memcpy(&d3d_BillboardY_73A778, &cmdPtr[-12].id, sizeof(d3d_BillboardY_73A778));
                d3d_BillboardHalfW_73A77C = cmd_float(&cmdPtr[-8].id) * 0.5f;
                d3d_BillboardHalfH_73A780 = cmd_float(&cmdPtr[-4].id) * 0.5f;
                continue;

            case 0x0Du:
                if ( cmdPtr[1].id )
                {
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
                    flagsCull = d3d_RenderFlags_73A724 | 0x04u;
                }
                else
                {
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
                    flagsCull = d3d_RenderFlags_73A724 & ~0x04u;
                }
                cmdPtr += 4;
                d3d_RenderFlags_73A724 = flagsCull;
                continue;

            case 0x0Eu:
                if ( cmdPtr[1].id )
                {
                    if ( cmdPtr[1].id == 1 )
                    {
                        d3d_EnableAlphaBlend_57B730();
                        cmdPtr += 4;
                        continue;
                    }
                    if ( cmdPtr[1].id == 2 && !d3d_UseFakeBlend_73A785 )
                    {
                        /* mode 2: additive blend ONE / ONE */
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_ALPHABLENDENABLE, 1u);
                        cmdPtr += 4;
                        continue;
                    }
                }
                else if ( (d3d_RenderFlags_73A724 & 0x20) == 0 )
                {
                    d3d_DisableAlphaBlend_57B720();
                }
                cmdPtr += 4;
                continue;

            case 0x0Fu:
                /* texture = d3d_Textures_72BCC0[hal_Materials_79AE80[idx].index];
                 * a failed SetTexture skips the material bind */
                memcpy(&materialIndex, &cmdPtr[2].id, sizeof(materialIndex));
                d3d_CurrentTexture_73A760 =
                    d3d_Textures_72BCC0[hal_Materials_79AE80[materialIndex].index];
                if ( d3d_D3DDevice_73A524->lpVtbl->SetTexture(
                        d3d_D3DDevice_73A524, 0, d3d_CurrentTexture_73A760->texture) )
                    goto advance_4;
                texFormat  = d3d_CurrentTexture_73A760->format;
                deviceVtbl = d3d_D3DDevice_73A524->lpVtbl;
                if ( (d3d_HalDevCaps_73A528.dpcTriCaps.dwTextureAddressCaps & D3DPTADDRESSCAPS_INDEPENDENTUV) != 0 )
                {
                    /* ADDRESSU = WRAP (1) if format bit 9 else CLAMP (3);
                     * ADDRESSV the same with bit 8 */
                    addressU = (~(unsigned int)texFormat & 0x200u) | 0x100u;
                    deviceVtbl->SetTextureStageState(d3d_D3DDevice_73A524, 0, D3DTSS_ADDRESSU,
                                                     addressU >> 8);
                    addressV = (~(unsigned int)d3d_CurrentTexture_73A760->format & 0x100u) | 0x80u;
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ADDRESSV, addressV >> 7);
                }
                else
                {
                    /* ADDRESS = WRAP (1) if format & 0x300, else CLAMP (3) */
                    deviceVtbl->SetTextureStageState(d3d_D3DDevice_73A524, 0, D3DTSS_ADDRESS,
                                                     (texFormat & 0x300) != 0 ? 1u : 3u);
                }
                if ( (d3d_CurrentTexture_73A760->format & 0x4000) != 0 )
                {
                    /* alpha key: ALPHAFUNC GREATER + ALPHATESTENABLE, or
                     * blending + flag 0x20 */
                    if ( d3d_AlphaTestSupported_73A786 )
                    {
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATER);
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_ALPHATESTENABLE, 1u);
                        goto set_mip_filter;
                    }
                    d3d_EnableAlphaBlend_57B730();
                    flagsAlpha = d3d_RenderFlags_73A724 | 0x20u;
                }
                else
                {
                    if ( d3d_AlphaTestSupported_73A786 )
                    {
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_ALPHAFUNC, D3DCMP_ALWAYS);
                        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                            d3d_D3DDevice_73A524, D3DRENDERSTATE_ALPHATESTENABLE, 0u);
                        goto set_mip_filter;
                    }
                    d3d_DisableAlphaBlend_57B720();
                    flagsAlpha = d3d_RenderFlags_73A724 & ~0x20u;
                }
                d3d_RenderFlags_73A724 = flagsAlpha;
set_mip_filter:
                /* MIPFILTER = D3DTFP_NONE (1) for a single level, else POINT (2) */
                if ( d3d_CurrentTexture_73A760->mipCount == 1 )
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_MIPFILTER, 1u);
                else
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_MIPFILTER, 2u);
                /* flag 0x40 (linear filtering) selects the texture's second
                 * bias / scale set; copied with integer moves */
                if ( (d3d_RenderFlags_73A724 & 0x40) != 0 )
                {
                    memcpy(&d3d_TexUBias_73A764,  &d3d_CurrentTexture_73A760->texUHalfPixel[1], sizeof(float));
                    memcpy(&d3d_TexVBias_73A768,  &d3d_CurrentTexture_73A760->texVHalfPixel[1], sizeof(float));
                    memcpy(&d3d_TexUScale_73A76C, &d3d_CurrentTexture_73A760->texUScale[1],     sizeof(float));
                    memcpy(&d3d_TexVScale_73A770, &d3d_CurrentTexture_73A760->texVScale[1],     sizeof(float));
                }
                else
                {
                    memcpy(&d3d_TexUBias_73A764,  &d3d_CurrentTexture_73A760->texUHalfPixel[0], sizeof(float));
                    memcpy(&d3d_TexVBias_73A768,  &d3d_CurrentTexture_73A760->texVHalfPixel[0], sizeof(float));
                    memcpy(&d3d_TexUScale_73A76C, &d3d_CurrentTexture_73A760->texUScale[0],     sizeof(float));
                    memcpy(&d3d_TexVScale_73A770, &d3d_CurrentTexture_73A760->texVScale[0],     sizeof(float));
                }
bind_material:
                /* shared tail of 0x0A / 0x0F:
                 * d3d_CurrentMaterial_73A75C = &hal_Materials_79AE80[*(u16 *)(cmd+2)] */
                memcpy(&materialIndex, &cmdPtr[2].id, sizeof(materialIndex));
                material = &hal_Materials_79AE80[materialIndex];
                d3d_CurrentMaterial_73A75C = material;
                if ( d3d_LightingEnabled_73A511 )
                    hal_SetLightMaterial_581EC0(material);
                goto advance_4;

            case 0x10u:
                if ( !cmdPtr[1].id )
                {
                    /* mode 0: COLOROP SELECTARG1(TEXTURE) */
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                    if ( (d3d_CurrentTexture_73A760->format & 0x4000) == 0 && !cmdPtr[2].id )
                        goto advance_4;
alpha_select_texture:
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                    cmdPtr += 4;
                    continue;
                }
                if ( cmdPtr[1].id != 1 )
                    goto advance_4;
                /* mode 1: COLOROP MODULATE(TEXTURE, DIFFUSE) */
                d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                    d3d_D3DDevice_73A524, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                    d3d_D3DDevice_73A524, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                    d3d_D3DDevice_73A524, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                if ( (d3d_CurrentTexture_73A760->format & 0x4000) != 0 )
                    goto alpha_select_texture;
                if ( !cmdPtr[2].id )
                    goto advance_4;
                if ( (d3d_CurrentTexture_73A760->format & 0xAC00u) != 0 )
                {
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                }
                else
                {
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
                    d3d_D3DDevice_73A524->lpVtbl->SetTextureStageState(
                        d3d_D3DDevice_73A524, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                }
                cmdPtr += 4;
                continue;

            case 0x11u:
                /* frame start: lighting off, clear the letterbox bands
                 * above / below the 3D area */
                hal_ResetLightPool_581ED0();
                d3d_LightingEnabled_73A511 = 0;
                if ( d3d_BackHeight_73A50C )
                    d3d_ClearRect_57B550(0, 0,
                                         (uint16_t)hal_DisplayState_7907E0.width,
                                         d3d_BackHeight_73A50C);
                if ( d3d_ExtraHeight_73A50E )
                    d3d_ClearRect_57B550(0,
                                         (uint16_t)(hal_DisplayState_7907E0.totalHeight
                                                    - d3d_ExtraHeight_73A50E - 1),
                                         (uint16_t)hal_DisplayState_7907E0.width,
                                         (uint16_t)hal_DisplayState_7907E0.totalHeight);
                if ( d3d_NeedsZBuffer_73A510 )
                    /* ZENABLE = D3DZB_USEW (2) with D3DPRASTERCAPS_WBUFFER, else D3DZB_TRUE (1) */
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                        d3d_D3DDevice_73A524, D3DRENDERSTATE_ZENABLE,
                        (DWORD)((d3d_HalDevCaps_73A528.dpcTriCaps.dwRasterCaps
                                 & D3DPRASTERCAPS_WBUFFER) != 0) + 1);
                d3d_SetZBufferState_57B6D0(1, 1);
                d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                    d3d_D3DDevice_73A524, D3DRENDERSTATE_TEXTUREPERSPECTIVE, 1u);
                d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
                    d3d_D3DDevice_73A524, D3DRENDERSTATE_SHADEMODE, D3DSHADE_GOURAUD);
                cmdPtr += 4;
                continue;

            case 0x20u:
                d3d_DrawTriangle_579D10((struct hal_cmd_tri *)cmdPtr);
                cmdPtr += 32;
                continue;
            case 0x21u:
                d3d_DrawTriangleUV_57A730((struct hal_cmd_tri_uv *)cmdPtr);
                cmdPtr += 56;
                continue;
            case 0x22u:
                d3d_DrawTriangle_579D10((struct hal_cmd_tri *)cmdPtr);
                cmdPtr += 20;
                continue;
            case 0x23u:
                d3d_DrawTriangleUVNoColor_57A7E0((struct hal_cmd_tri_uv_nocolor *)cmdPtr);
                cmdPtr += 44;
                continue;

            case 0x30u:
                d3d_DrawQuad_57A920((struct hal_cmd_quad_ext *)cmdPtr);
                cmdPtr += 40;
                continue;
            case 0x31u:
                d3d_DrawQuadUV_57AC50((struct hal_cmd_quad_uv *)cmdPtr);
                cmdPtr += 72;
                continue;
            case 0x32u:
                d3d_DrawQuadSimple_57AC10((struct hal_cmd_quad *)cmdPtr);
                cmdPtr += 20;
                continue;
            case 0x33u:
                d3d_DrawQuadUVNoColor_57AD10((struct hal_cmd_quad_uv_nocolor *)cmdPtr);
                cmdPtr += 52;
                continue;

            case 0x40u:
                d3d_DrawBillboard_579A30((struct hal_vertex_color *)&cmdPtr[36],
                                         cmd_float(&cmdPtr[4].id),
                                         cmd_float(&cmdPtr[8].id),
                                         cmd_float(&cmdPtr[12].id),
                                         cmd_float(&cmdPtr[16].id),
                                         cmd_float(&cmdPtr[20].id),
                                         cmd_float(&cmdPtr[24].id),
                                         cmd_float(&cmdPtr[28].id),
                                         cmd_float(&cmdPtr[32].id));
                cmdPtr += 40;
                continue;

            case 0x41u:
                d3d_DrawHeightmapMesh_57AD80((struct hal_cmd_heightmap_data *)&cmdPtr[4],
                                             (char)cmdPtr[1].id);
                cmdPtr += 52;
                continue;

            case 0x50u:
                hal_AddLight_581F60(&cmdPtr[4], (char)cmdPtr[1].id);
                cmdPtr += 92;
                continue;

            case 0x51u:
                hal_ClearSecondaryLights_581F10();
                cmdPtr += 4;
                continue;

            case 0x52u:
                d3d_LightingEnabled_73A511 = cmdPtr[1].id;
                if ( !d3d_LightingEnabled_73A511 )
                    goto advance_4;
                hal_TransformAllLights_581FB0();
                cmdPtr += 4;
                continue;

            case 0x53u:
                hal_SetLightMatrix_581E90((const struct math_matrix4x3 *)cmd_ptr(&cmdPtr[4].id));
                cmdPtr += 8;
                continue;

            default:
                /* unknown opcode: re-read the same byte forever (no advance) */
                continue;
        }

advance_4:
        cmdPtr += 4;
    }
}

/* ------------------------------------------------------------------ */
/*  d3d_TransformVertices_5796B0                                       */
/* ------------------------------------------------------------------ */

/** @brief Transforms a vertex array by d3d_WorldViewProjMatrix_6D18B0 and projects every vertex. */
void __cdecl d3d_TransformVertices_5796B0(float *vertices, int count, char isFloat)
{
    const float              *m = d3d_WorldViewProjMatrix_6D18B0.m;
    struct hal_vertex_float  *srcFloat;
    struct d3d_clip_vertex   *clipVtx;
    struct d3d_screen_vertex *screenVtx;
    int                       remaining;
    float                     z;
    float                     y;
    float                     x;
    struct hal_vertex_int16  *srcInt16;
    struct d3d_clip_vertex   *clipVtxI;
    struct d3d_screen_vertex *screenVtxI;
    int                       remainingI;
    float                     scaledZ;
    float                     scaledX;
    float                     scaledY;

    if ( isFloat )
    {
        srcFloat  = (struct hal_vertex_float *)vertices;
        clipVtx   = d3d_ClipVertexBuf_73A728;
        screenVtx = d3d_ScreenVertexBuf_73A72C;
        remaining = count;
        do
        {
            z = srcFloat->z;
            y = srcFloat->y;
            x = srcFloat->x;
            ++srcFloat;
            clipVtx->x = (m[0] * x + m[1] * y) + (m[2]  * z + m[3]);
            clipVtx->y = (m[4] * x + m[5] * y) + (m[6]  * z + m[7]);
            clipVtx->z = (m[8] * x + m[9] * y) + (m[10] * z + m[11]);
            clipVtx->w = (x * m[12] + m[15]) + (z * m[14] + y * m[13]);
            d3d_ProjectVertex_5798D0(screenVtx, clipVtx++);
            ++screenVtx;
        }
        while ( --remaining != 0 );
        d3d_TransformedCount_73A758 = count;
    }
    else
    {
        srcInt16   = (struct hal_vertex_int16 *)vertices;
        clipVtxI   = d3d_ClipVertexBuf_73A728;
        screenVtxI = d3d_ScreenVertexBuf_73A72C;
        remainingI = count;
        do
        {
            /* fild word: x/y/z signed int16 * 1/256, 4th word skipped */
            scaledZ = (float)srcInt16->z * d3d_Int16Scale_63C1D0;
            scaledX = (float)srcInt16->x * d3d_Int16Scale_63C1D0;
            scaledY = (float)srcInt16->y * d3d_Int16Scale_63C1D0;
            ++srcInt16;
            clipVtxI->x = (m[0] * scaledX + m[1] * scaledY) + (m[2]  * scaledZ + m[3]);
            clipVtxI->y = (m[4] * scaledX + m[5] * scaledY) + (m[6]  * scaledZ + m[7]);
            clipVtxI->z = (m[8] * scaledX + m[9] * scaledY) + (m[10] * scaledZ + m[11]);
            clipVtxI->w = (scaledX * m[12] + m[15]) + (scaledZ * m[14] + scaledY * m[13]);
            d3d_ProjectVertex_5798D0(screenVtxI, clipVtxI++);
            ++screenVtxI;
        }
        while ( --remainingI != 0 );
        d3d_TransformedCount_73A758 = count;
    }
}

/* ------------------------------------------------------------------ */
/*  d3d_ProjectVertex_5798D0                                           */
/* ------------------------------------------------------------------ */

/** @brief Computes the clip outcode of one clip-space vertex and, when inside, its screen vertex. */
void __cdecl d3d_ProjectVertex_5798D0(struct d3d_screen_vertex *screenVtx,
                                      struct d3d_clip_vertex *clipVtx)
{
    int32_t  zBits;
    int32_t  wBits;
    int32_t  xBits;
    int32_t  yBits;
    int32_t  nearClipBits;
    uint8_t  flags;
    float    invW;
    float    ndcX;
    float    ndcY;
    char     fogByte;
    int32_t  szBits;
    int32_t  fogStartBits;
    int32_t  fogEndBits;

    memcpy(&zBits, &clipVtx->z, sizeof(zBits));
    memcpy(&wBits, &clipVtx->w, sizeof(wBits));
    memcpy(&nearClipBits, &d3d_NearClipFloat_63C1C8, sizeof(nearClipBits));
    if ( zBits > nearClipBits )
    {
        flags = 0x01u;                  /* z bits > 1.0f bits (signed integer compares throughout) */
    }
    else
    {
        if ( zBits < 0 )
        {
            flags = 0x20u;              /* cmp edi,0 / jl: sign bit of z set (-0.0 included) */
            goto store_flags;
        }
        flags = 0u;
    }
    memcpy(&xBits, &clipVtx->x, sizeof(xBits));
    if ( xBits > wBits )
        flags |= 0x02u;
    else if ( (int32_t)((uint32_t)xBits ^ 0x80000000u) > wBits )
        flags |= 0x04u;
    memcpy(&yBits, &clipVtx->y, sizeof(yBits));
    if ( yBits > wBits )
        flags |= 0x08u;
    else if ( (int32_t)((uint32_t)yBits ^ 0x80000000u) > wBits )
        flags |= 0x10u;

store_flags:
    clipVtx->clipFlags = flags;
    if ( !flags )
    {
        invW = d3d_NearClipFloat_63C1C8 / clipVtx->w;
        ndcX = invW * clipVtx->x;
        ndcY = invW * clipVtx->y;
        clipVtx->ndcX = ndcX;
        clipVtx->ndcY = ndcY;
        screenVtx->sx = ndcX * d3d_BillboardHalfW_73A77C + d3d_BillboardX_73A774;
        screenVtx->sy = ndcY * d3d_BillboardHalfH_73A780 + d3d_BillboardY_73A778;
        if ( (d3d_RenderFlags_73A724 & 1) == 0 )
        {
            memcpy(&screenVtx->sz, &clipVtx->z, sizeof(screenVtx->sz));
            screenVtx->rhw = invW;
        }
        else
        {
            /* W-buffer: integer copies of the opcode 0x07 constants */
            memcpy(&screenVtx->rhw, &d3d_WBufferBias_73A738, sizeof(screenVtx->rhw));
            memcpy(&screenVtx->sz, &d3d_WBufferScale_73A73C, sizeof(screenVtx->sz));
        }
        clipVtx->invW = invW;
        if ( (d3d_RenderFlags_73A724 & 8) != 0 )
        {
            if ( d3d_UseVertexFog_73A787 )
            {
                memcpy(&szBits, &screenVtx->sz, sizeof(szBits));
                memcpy(&fogStartBits, &d3d_FogStartConverted_73A748, sizeof(fogStartBits));
                memcpy(&fogEndBits, &d3d_FogEndConverted_73A74C, sizeof(fogEndBits));
                if ( fogStartBits > szBits )
                {
                    fogByte = (char)-1;
                }
                else if ( fogEndBits < szBits )
                {
                    fogByte = 0;
                }
                else
                {
                    /* fistp: rounds with the current FPU mode (nearest) */
                    fogByte = (char)lrintf(d3d_FogMaxValue_63C1CC
                                           - (screenVtx->sz - d3d_FogStartConverted_73A748)
                                             * d3d_FogDensityScale_73A750);
                }
                ((uint8_t *)&screenVtx->specular)[3] = (uint8_t)fogByte;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  d3d_DrawBillboard_579A30                                           */
/* ------------------------------------------------------------------ */

/** @brief Draws a screen-space textured rectangle (opcode 0x40) as a 4-vertex triangle fan. */
void __fastcall d3d_DrawBillboard_579A30(struct hal_vertex_color *color,
                                         float x0, float y0,
                                         float x1, float y1,
                                         float u0, float v0,
                                         float u1, float v1)
{
    float    leftSpan;
    float    displayWidth;
    float    topSpan;
    float    displayHeight;
    float    bandTop;
    float   *rhwCursor;
    uint8_t  alpha;
    float    tu1;
    float    tv1;
    int      vtx;

    if ( x0 >= 0.0f )
    {
        /* x1 > width (ordered) clips; x0 > width rejects */
        displayWidth = (float)hal_DisplayState_7907E0.width;
        if ( x1 > displayWidth )
        {
            if ( x0 > displayWidth )
                return;
            u1 = (displayWidth - x0) * (u1 - u0) / (x1 - x0) + u0;
            x1 = displayWidth;
        }
    }
    else
    {
        /* x0 < 0 or NaN: reject when x1 < 0 or NaN; the right
         * edge is not tested on this path */
        if ( !(x1 >= 0.0f) )
            return;
        leftSpan = x1 - x0;
        x0 = 0.0f;
        u0 = (1.0f - x1 / leftSpan) * (u1 - u0) + u0;
    }
    if ( y0 >= 0.0f )
    {
        displayHeight = (float)hal_DisplayState_7907E0.height;
        if ( y1 > displayHeight )
        {
            if ( y0 > displayHeight )
                return;
            v1 = (displayHeight - y0) * (v1 - v0) / (y1 - y0) + v0;
            y1 = displayHeight;
        }
    }
    else
    {
        if ( !(y1 >= 0.0f) )
            return;
        topSpan = y1 - y0;
        y0 = 0.0f;
        v0 = (1.0f - y1 / topSpan) * (v1 - v0) + v0;
    }
    bandTop = (float)hal_DisplayState_7907E0.backHeight;
    d3d_BillboardVtx_6D18F8[0].sx = x0;
    d3d_BillboardVtx_6D18F8[1].sx = x1;
    d3d_BillboardVtx_6D18F8[2].sx = x1;
    d3d_BillboardVtx_6D18F8[3].sx = x0;
    d3d_BillboardVtx_6D18F8[0].sy = bandTop + y0;
    d3d_BillboardVtx_6D18F8[1].sy = d3d_BillboardVtx_6D18F8[0].sy;
    d3d_BillboardVtx_6D18F8[2].sy = bandTop + y1;
    d3d_BillboardVtx_6D18F8[3].sy = d3d_BillboardVtx_6D18F8[2].sy;
    d3d_BillboardVtx_6D18F8[0].tu = (d3d_TexUBias_73A764 + u0) * d3d_TexUScale_73A76C;
    d3d_BillboardVtx_6D18F8[0].tv = (d3d_TexVBias_73A768 + v0) * d3d_TexVScale_73A770;
    tu1 = (d3d_TexUBias_73A764 + u1) * d3d_TexUScale_73A76C;   /* x1 argument slot reused as temp */
    d3d_BillboardVtx_6D18F8[1].tu = tu1;
    d3d_BillboardVtx_6D18F8[1].tv = d3d_BillboardVtx_6D18F8[0].tv;
    d3d_BillboardVtx_6D18F8[2].tu = tu1;
    tv1 = (d3d_TexVBias_73A768 + v1) * d3d_TexVScale_73A770;
    d3d_BillboardVtx_6D18F8[2].tv = tv1;
    d3d_BillboardVtx_6D18F8[3].tu = d3d_BillboardVtx_6D18F8[0].tu;
    d3d_BillboardVtx_6D18F8[3].tv = tv1;
    /* 4 vertices: sz = WBufferScale, rhw = WBufferBias (integer moves; the
     * walk ends at &vtx[4].rhw == &d3d_ClipIdxList_6D1978[3]) */
    for ( vtx = 0; vtx < 4; ++vtx )
    {
        rhwCursor = &d3d_BillboardVtx_6D18F8[vtx].rhw;
        memcpy(rhwCursor - 1, &d3d_WBufferScale_73A73C, sizeof(float));
        memcpy(rhwCursor, &d3d_WBufferBias_73A738, sizeof(float));
    }
    for ( vtx = 3; vtx >= 0; --vtx )
        ((uint8_t *)&d3d_BillboardVtx_6D18F8[vtx].diffuse)[2] = color->r;
    for ( vtx = 3; vtx >= 0; --vtx )
        ((uint8_t *)&d3d_BillboardVtx_6D18F8[vtx].diffuse)[1] = color->g;
    for ( vtx = 3; vtx >= 0; --vtx )
        ((uint8_t *)&d3d_BillboardVtx_6D18F8[vtx].diffuse)[0] = color->b;
    if ( d3d_InvertAlpha_73A784 )
        alpha = (uint8_t)(0xFF - color->a);     /* alpha = 255 - a when d3d_InvertAlpha_73A784 */
    else
        alpha = color->a;
    for ( vtx = 3; vtx >= 0; --vtx )
        ((uint8_t *)&d3d_BillboardVtx_6D18F8[vtx].diffuse)[3] = alpha;
    ((d3d_draw_primitive_fn)d3d_D3DDevice_73A524->lpVtbl->DrawPrimitive)(
        d3d_D3DDevice_73A524,
        D3DPT_TRIANGLEFAN,
        D3DFVF_TLVERTEX,
        d3d_BillboardVtx_6D18F8,
        4,
        D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
}

/* ------------------------------------------------------------------ */
/*  Triangles, quads, clipping, heightmap, depth sort                  */
/*  (0x579D10..0x57B41F)                                               */
/* ------------------------------------------------------------------ */

/** @brief Byte @p n of a D3DCOLOR lvalue (0 B, 1 G, 2 R, 3 A): the
 *  original writes the colour channels with single byte stores. */
#define D3D_COLOR_BYTE(color, n) (((uint8_t *)&(color))[n])

/** @brief Draws one coloured triangle command (opcodes 0x20 and 0x22). */
void __fastcall d3d_DrawTriangle_579D10(struct hal_cmd_tri *cmd)
{
    uint16_t                 *vtxIndices;
    struct d3d_screen_vertex *vertex[3];

    vtxIndices = &cmd->vtx0;
    vertex[0]  = &d3d_ScreenVertexBuf_73A72C[cmd->vtx0];
    vertex[1]  = &d3d_ScreenVertexBuf_73A72C[cmd->vtx1];
    vertex[2]  = &d3d_ScreenVertexBuf_73A72C[cmd->vtx2];
    d3d_SetVertexColors_57A4A0(vertex,
                               (const struct hal_vertex_color *)(cmd + 1),
                               cmd->flags,
                               vtxIndices,
                               cmd->normals);
    d3d_RenderTriangle_579D80(*vtxIndices, cmd->vtx1, cmd->vtx2, 0, 1);
}

/** @brief Submits one indexed triangle: trivial accept, clip or trivial reject. */
void __fastcall d3d_RenderTriangle_579D80(uint16_t idx0, uint16_t idx1,
                                          uint16_t idx2,
                                          char hasUV, char hasDiffuse)
{
    int                     index0;
    int                     index2;
    int                     index1;
    uint8_t                 outcode2;
    uint8_t                 outcode0;
    uint8_t                 outcode1;
    struct d3d_clip_vertex *clip0;
    struct d3d_clip_vertex *clip1;
    struct d3d_clip_vertex *clip2;

    ++hal_TriangleCount_73D7B4;
    index0   = idx0;
    index2   = idx2;
    clip0    = &d3d_ClipVertexBuf_73A728[idx0];
    index1   = idx1;
    clip1    = &d3d_ClipVertexBuf_73A728[idx1];
    outcode1 = clip1->clipFlags;
    clip2    = &d3d_ClipVertexBuf_73A728[idx2];
    outcode2 = clip2->clipFlags;
    outcode0 = clip0->clipFlags;
    if ( outcode0 | (uint8_t)(outcode1 | outcode2) )
    {
        if ( ((uint8_t)(outcode1 & outcode2) & outcode0) == 0 )
        {
            /* Partially outside: clip in software. */
            d3d_ClipIdxList_6D1978[0] = index0;
            d3d_ClipIdxList_6D1978[1] = index1;
            d3d_ClipIdxList_6D1978[2] = index2;
            d3d_ClipTriangle_579F40(hasUV, hasDiffuse);
        }
    }
    else
    {
        memcpy(&d3d_RasterVtx_6D1520[0], &d3d_ScreenVertexBuf_73A72C[index0], sizeof(struct d3d_screen_vertex));
        memcpy(&d3d_RasterVtx_6D1520[1], &d3d_ScreenVertexBuf_73A72C[index1], sizeof(struct d3d_screen_vertex));
        memcpy(&d3d_RasterVtx_6D1520[2], &d3d_ScreenVertexBuf_73A72C[index2], sizeof(struct d3d_screen_vertex));
        if ( hasUV )
        {
            d3d_RasterVtx_6D1520[0].tu = (d3d_TexUBias_73A764 + clip0->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[0].tv = (d3d_TexVBias_73A768 + clip0->tv) * d3d_TexVScale_73A770;
            d3d_RasterVtx_6D1520[1].tu = (d3d_TexUBias_73A764 + clip1->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[1].tv = (d3d_TexVBias_73A768 + clip1->tv) * d3d_TexVScale_73A770;
            d3d_RasterVtx_6D1520[2].tu = (d3d_TexUBias_73A764 + clip2->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[2].tv = (d3d_TexVBias_73A768 + clip2->tv) * d3d_TexVScale_73A770;
        }
        if ( !hasDiffuse )
        {
            d3d_RasterVtx_6D1520[0].diffuse = d3d_DefaultDiffuse_73A754;
            d3d_RasterVtx_6D1520[1].diffuse = d3d_DefaultDiffuse_73A754;
            d3d_RasterVtx_6D1520[2].diffuse = d3d_DefaultDiffuse_73A754;
        }
        ((d3d_draw_primitive_fn)d3d_D3DDevice_73A524->lpVtbl->DrawPrimitive)(
            d3d_D3DDevice_73A524, D3DPT_TRIANGLELIST, 0x1C4u,
            d3d_RasterVtx_6D1520, 3u, 0x1Cu);
    }
}

/** @brief Clips the triangle in d3d_ClipIdxList_6D1978[0..2] against the six frustum planes and draws
 *  the result as one triangle fan. */
void __fastcall d3d_ClipTriangle_579F40(char hasUV, char hasDiffuse)
{
    int                       newVtxBase;
    struct d3d_screen_vertex *screenBuf;
    struct d3d_clip_vertex   *clipBuf;
    uint8_t                   planeMask;
    int                       firstIdx;
    struct d3d_clip_vertex   *curClip;
    int                      *inCursor;
    int                      *inNext;
    int                       nextIdx;
    struct d3d_clip_vertex   *nextClip;
    struct d3d_clip_vertex   *nextClipSaved;
    struct d3d_screen_vertex *nextScreen;
    struct d3d_clip_vertex   *newClip;
    struct d3d_screen_vertex *newScreen;
    struct d3d_screen_vertex *insideScreen;
    struct d3d_screen_vertex *curScreen;
    float                     dwRight;
    float                     wRight;
    float                     dwLeft;
    float                     wLeft;
    float                     wBottom;
    float                     ySide;
    uint8_t                   greenNew;
    uint8_t                   alphaNew;
    long                      alphaStep;
    long                      blueStep;
    int                      *outCursor;
    int                      *uvCursor;
    int                       outLeft;
    int                       newScreenIdx;
    int                       plane;
    int                       newClipOfs;
    int                       newVtxIdx;
    int                      *outWrite;
    int                      *inList;
    int                      *outList;
    int                       outCount;
    float                     t = 0.0f;
    const uint8_t            *outsideBytes;
    const uint8_t            *insideBytes;
    uint8_t                  *newBytes;

    newVtxBase = d3d_TransformedCount_73A758;
    screenBuf  = d3d_ScreenVertexBuf_73A72C;
    clipBuf    = d3d_ClipVertexBuf_73A728;
    /* Terminates the 3-entry input polygon seeded by the caller. */
    d3d_ClipIdxList_6D1978[3] = -1;
    /* Generated vertices go after the transformed ones; the global count
     * is not advanced. */
    newVtxIdx = d3d_TransformedCount_73A758;
    for ( plane = 0; ; )
    {
        /* Even planes read list A (0x6D1978) and write B (0x6D19A0), odd
         * planes the reverse. */
        planeMask = d3d_ClipPlaneMasks_63C1D4[plane];
        if ( (plane & 1) != 0 )
        {
            inList  = d3d_ClipIdxAlt_6D19A0;
            outList = d3d_ClipIdxList_6D1978;
        }
        else
        {
            inList  = d3d_ClipIdxList_6D1978;
            outList = d3d_ClipIdxAlt_6D19A0;
        }
        firstIdx = *inList;
        if ( firstIdx == -1 )
            return;
        outCount     = 0;
        curClip      = &clipBuf[firstIdx];
        curScreen    = &screenBuf[firstIdx];
        newScreenIdx = newVtxBase;
        inCursor     = inList;
        newClipOfs   = 40 * newVtxBase;
        outWrite     = outList;
        while ( 1 )
        {
            if ( (planeMask & curClip->clipFlags) == 0 )
            {
                /* Start vertex of the edge is inside this plane: keep it. */
                *outWrite = *inCursor;
                ++outCount;
                ++outWrite;
            }
            inNext  = inCursor + 1;
            nextIdx = inCursor[1];
            if ( nextIdx == -1 )
            {
                nextScreen = &screenBuf[*inList];
                nextClip   = &clipBuf[*inList];
            }
            else
            {
                nextScreen = &screenBuf[nextIdx];
                nextClip   = &clipBuf[nextIdx];
            }
            nextClipSaved = nextClip;
            if ( ((uint8_t)(curClip->clipFlags ^ nextClip->clipFlags) & planeMask) != 0 )
            {
                /* Edge crosses the plane: emit a new vertex. */
                *outWrite++ = newVtxIdx;
                ++outCount;
                newClip   = (struct d3d_clip_vertex *)((char *)clipBuf + newClipOfs);
                newScreen = &screenBuf[newScreenIdx++];
                ++newVtxIdx;
                newClipOfs += 40;
                if ( (curClip->clipFlags & planeMask) != 0 )
                {
                    /* Start vertex outside: curClip / curScreen stay the
                     * outside end, nextClip is the inside end. */
                    insideScreen = nextScreen;
                }
                else
                {
                    /* Start vertex inside: swap so that curClip / curScreen
                     * hold the outside end and nextClip the inside end; t runs
                     * from the inside vertex. */
                    struct d3d_clip_vertex *insideClip = curClip;

                    curClip      = nextClip;
                    insideScreen = curScreen;
                    nextClip     = insideClip;
                    curScreen    = nextScreen;
                }
                switch ( planeMask )
                {
                    case 0x01u:
                        t = (1.0f - nextClip->z) / (curClip->z - nextClip->z);
                        newClip->x = (curClip->x - nextClip->x) * t + nextClip->x;
                        newClip->y = (curClip->y - nextClip->y) * t + nextClip->y;
                        newClip->z = 1.0f;          /* integer store 0x3F800000 */
                        newClip->w = (curClip->w - nextClip->w) * t + nextClip->w;
                        break;
                    case 0x02u:
                        dwRight = curClip->w - nextClip->w;
                        t = (nextClip->w - nextClip->x) / (curClip->x - nextClip->x - dwRight);
                        wRight = dwRight * t + nextClip->w;
                        newClip->w = wRight;
                        newClip->x = wRight;
                        ySide = (curClip->y - nextClip->y) * t + nextClip->y;
                        goto store_y_z;
                    case 0x04u:
                        dwLeft = curClip->w - nextClip->w;
                        t = (nextClip->w + nextClip->x) / (nextClip->x - curClip->x - dwLeft);
                        wLeft = dwLeft * t + nextClip->w;
                        newClip->w = wLeft;
                        newClip->x = -wLeft;
                        ySide = (curClip->y - nextClip->y) * t + nextClip->y;
                        goto store_y_z;
                    case 0x08u:
                        t = (nextClip->w - nextClip->y)
                          / (curClip->y - nextClip->y - (curClip->w - nextClip->w));
                        newClip->x = (curClip->x - nextClip->x) * t + nextClip->x;
                        ySide = (curClip->w - nextClip->w) * t + nextClip->w;
                        newClip->w = ySide;
                        goto store_y_z;
                    case 0x10u:
                        t = (nextClip->w + nextClip->y)
                          / (nextClip->y - curClip->y - (curClip->w - nextClip->w));
                        newClip->x = (curClip->x - nextClip->x) * t + nextClip->x;
                        wBottom = (curClip->w - nextClip->w) * t + nextClip->w;
                        newClip->w = wBottom;
                        ySide = -wBottom;
store_y_z:
                        newClip->y = ySide;
                        newClip->z = (curClip->z - nextClip->z) * t + nextClip->z;
                        break;
                    case 0x20u:
                        t = -nextClip->z / (curClip->z - nextClip->z);
                        newClip->x = (curClip->x - nextClip->x) * t + nextClip->x;
                        newClip->y = (curClip->y - nextClip->y) * t + nextClip->y;
                        newClip->z = 0.0f;          /* integer store 0 */
                        newClip->w = (curClip->w - nextClip->w) * t + nextClip->w;
                        break;
                    default:
                        break;
                }
                if ( hasDiffuse )
                {
                    /* fild (outside byte - inside byte) * t (m32), fistp:
                     * rounded to nearest; stores +0x12 R, +0x11 G, +0x10 B,
                     * +0x13 A. */
                    outsideBytes = (const uint8_t *)&curScreen->diffuse;
                    insideBytes  = (const uint8_t *)&insideScreen->diffuse;
                    newBytes     = (uint8_t *)&newScreen->diffuse;
                    alphaStep = lrintf((float)((int)outsideBytes[3] - (int)insideBytes[3]) * t);
                    blueStep  = lrintf((float)((int)outsideBytes[0] - (int)insideBytes[0]) * t);
                    greenNew  = (uint8_t)(insideBytes[1]
                              + (uint8_t)lrintf((float)((int)outsideBytes[1] - (int)insideBytes[1]) * t));
                    newBytes[2] = (uint8_t)(insideBytes[2]
                                + (uint8_t)lrintf((float)((int)outsideBytes[2] - (int)insideBytes[2]) * t));
                    newBytes[1] = greenNew;
                    alphaNew    = (uint8_t)(insideBytes[3] + (uint8_t)alphaStep);
                    newBytes[0] = (uint8_t)(insideBytes[0] + (uint8_t)blueStep);
                    newBytes[3] = alphaNew;
                }
                if ( hasUV )
                {
                    newClip->tu = (curClip->tu - nextClip->tu) * t + nextClip->tu;
                    newClip->tv = (curClip->tv - nextClip->tv) * t + nextClip->tv;
                }
                /* Project the new clip vertex into its screen vertex. */
                d3d_ProjectVertex_5798D0(newScreen, newClip);
                screenBuf = d3d_ScreenVertexBuf_73A72C;
                clipBuf   = d3d_ClipVertexBuf_73A728;
            }
            curClip   = nextClipSaved;
            curScreen = nextScreen;
            if ( *inNext == -1 )
                break;
            inCursor = inNext;
        }
        /* Terminate the output list of this plane. */
        outList[outCount] = -1;
        if ( ++plane >= 6 )
            break;
        newVtxBase = newVtxIdx;
    }

    if ( !outCount )
        return;
    if ( hasUV )
    {
        /* In-place UV transform of every output vertex (written to the
         * shared screen vertex). */
        uvCursor = outList;
        outLeft  = outCount;
        do
        {
            screenBuf[*uvCursor].tu = (d3d_TexUBias_73A764 + clipBuf[*uvCursor].tu) * d3d_TexUScale_73A76C;
            screenBuf[*uvCursor].tv = (d3d_TexVBias_73A768 + clipBuf[*uvCursor].tv) * d3d_TexVScale_73A770;
            if ( !hasDiffuse )
                d3d_ScreenVertexBuf_73A72C[*uvCursor].diffuse = d3d_DefaultDiffuse_73A754;
            ++uvCursor;
        }
        while ( --outLeft );
    }
    else if ( !hasDiffuse )
    {
        outCursor = outList;
        outLeft   = outCount;
        do
        {
            screenBuf[*outCursor++].diffuse = d3d_DefaultDiffuse_73A754;
        }
        while ( --outLeft );
    }
    outCursor = outList;
    outLeft   = outCount;
    {
        struct d3d_screen_vertex *outVtx = d3d_ClipOutputVerts_6D19C8;

        do
        {
            memcpy(outVtx++, &screenBuf[*outCursor++], sizeof(struct d3d_screen_vertex));
        }
        while ( --outLeft );
    }
    ((d3d_draw_primitive_fn)d3d_D3DDevice_73A524->lpVtbl->DrawPrimitive)(
        d3d_D3DDevice_73A524, D3DPT_TRIANGLEFAN, 0x1C4u,
        d3d_ClipOutputVerts_6D19C8, (DWORD)outCount, 0x1Cu);
}

/** @brief Write the diffuse colour of 3 or 4 screen vertices for a coloured triangle / quad command.
 *  Quirk: the original passes the colour block in EDX (__userpurge); here it is __fastcall, vertices and colour
 *  block first, then flags, vtxIndices and normalData on the stack. */
void __fastcall d3d_SetVertexColors_57A4A0(struct d3d_screen_vertex **vertices,
                                           const struct hal_vertex_color *colors,
                                           int flags,
                                           uint16_t *vtxIndices,
                                           void *normalData)
{
    unsigned int               lastVtx;
    struct d3d_screen_vertex **vtxCursor;
    unsigned int               remaining;
    float                     *litCursor;
    const uint8_t             *colorBytes;
    float                      outColors[16];

    if ( d3d_LightingEnabled_73A511 && (flags & 0x40) != 0 )
    {
        hal_ComputeLighting_581510(outColors, vtxIndices,
                                   (struct hal_vertex_color *)colors,
                                   normalData, (char)flags);
        /* (flags & 8 | 0x10) >> 3 = 3 for a quad, 2 for a triangle; walks
         * the vertices last to first. */
        lastVtx   = ((unsigned int)flags & 8u | 0x10u) >> 3;
        vtxCursor = &vertices[lastVtx];
        remaining = lastVtx + 1;
        litCursor = &outColors[4 * lastVtx + 1];
        if ( d3d_InvertAlpha_73A784 )
        {
            do
            {
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 2) = (uint8_t)(int)litCursor[-1];
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 1) = (uint8_t)(int)litCursor[0];
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 0) = (uint8_t)(int)litCursor[1];
                /* Inverted alpha: 255.0f (m32) - A, truncated. */
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 3) = (uint8_t)(int)(255.0f - litCursor[2]);
                litCursor -= 4;
                --vtxCursor;
                --remaining;
            }
            while ( remaining );
        }
        else
        {
            do
            {
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 2) = (uint8_t)(int)litCursor[-1];
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 1) = (uint8_t)(int)litCursor[0];
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 0) = (uint8_t)(int)litCursor[1];
                D3D_COLOR_BYTE((*vtxCursor)->diffuse, 3) = (uint8_t)(int)litCursor[2];
                litCursor -= 4;
                --vtxCursor;
                --remaining;
            }
            while ( remaining );
        }
        return;
    }

    colorBytes = (const uint8_t *)colors;
    if ( (flags & 8) != 0 )
    {
        if ( (flags & 2) != 0 )
        {
            if ( d3d_InvertAlpha_73A784 )
            {
                D3D_COLOR_BYTE(vertices[0]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[3]);
                D3D_COLOR_BYTE(vertices[1]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[7]);
                D3D_COLOR_BYTE(vertices[2]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[11]);
                D3D_COLOR_BYTE(vertices[3]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[15]);
            }
            else
            {
                D3D_COLOR_BYTE(vertices[0]->diffuse, 3) = colorBytes[3];
                D3D_COLOR_BYTE(vertices[1]->diffuse, 3) = colorBytes[7];
                D3D_COLOR_BYTE(vertices[2]->diffuse, 3) = colorBytes[11];
                D3D_COLOR_BYTE(vertices[3]->diffuse, 3) = colorBytes[15];
            }
        }
        D3D_COLOR_BYTE(vertices[0]->diffuse, 2) = colorBytes[0];
        D3D_COLOR_BYTE(vertices[0]->diffuse, 1) = colorBytes[1];
        D3D_COLOR_BYTE(vertices[0]->diffuse, 0) = colorBytes[2];
        D3D_COLOR_BYTE(vertices[1]->diffuse, 2) = colorBytes[4];
        D3D_COLOR_BYTE(vertices[1]->diffuse, 1) = colorBytes[5];
        D3D_COLOR_BYTE(vertices[1]->diffuse, 0) = colorBytes[6];
        D3D_COLOR_BYTE(vertices[2]->diffuse, 2) = colorBytes[8];
        D3D_COLOR_BYTE(vertices[2]->diffuse, 1) = colorBytes[9];
        D3D_COLOR_BYTE(vertices[2]->diffuse, 0) = colorBytes[10];
        D3D_COLOR_BYTE(vertices[3]->diffuse, 2) = colorBytes[12];
        D3D_COLOR_BYTE(vertices[3]->diffuse, 1) = colorBytes[13];
        D3D_COLOR_BYTE(vertices[3]->diffuse, 0) = colorBytes[14];
    }
    else
    {
        if ( (flags & 2) != 0 )
        {
            if ( d3d_InvertAlpha_73A784 )
            {
                D3D_COLOR_BYTE(vertices[0]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[3]);
                D3D_COLOR_BYTE(vertices[1]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[7]);
                D3D_COLOR_BYTE(vertices[2]->diffuse, 3) = (uint8_t)(0xFF - colorBytes[11]);
            }
            else
            {
                D3D_COLOR_BYTE(vertices[0]->diffuse, 3) = colorBytes[3];
                D3D_COLOR_BYTE(vertices[1]->diffuse, 3) = colorBytes[7];
                D3D_COLOR_BYTE(vertices[2]->diffuse, 3) = colorBytes[11];
            }
        }
        D3D_COLOR_BYTE(vertices[0]->diffuse, 2) = colorBytes[0];
        D3D_COLOR_BYTE(vertices[0]->diffuse, 1) = colorBytes[1];
        D3D_COLOR_BYTE(vertices[0]->diffuse, 0) = colorBytes[2];
        D3D_COLOR_BYTE(vertices[1]->diffuse, 2) = colorBytes[4];
        D3D_COLOR_BYTE(vertices[1]->diffuse, 1) = colorBytes[5];
        D3D_COLOR_BYTE(vertices[1]->diffuse, 0) = colorBytes[6];
        D3D_COLOR_BYTE(vertices[2]->diffuse, 2) = colorBytes[8];
        D3D_COLOR_BYTE(vertices[2]->diffuse, 1) = colorBytes[9];
        D3D_COLOR_BYTE(vertices[2]->diffuse, 0) = colorBytes[10];
    }
}

/** @brief Draws a triangle with per-vertex colour and explicit UVs (opcode 0x21, 56 bytes). */
void __fastcall d3d_DrawTriangleUV_57A730(struct hal_cmd_tri_uv *cmd)
{
    uint16_t                 *vtxIndices;
    const float              *uvCursor;
    uint16_t                 *idxCursor;
    int                       remaining;
    struct d3d_clip_vertex   *clipVtx;
    struct d3d_screen_vertex *vertices[3];

    vtxIndices  = &cmd->base.vtx0;
    vertices[0] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx0];
    vertices[1] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx1];
    vertices[2] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx2];
    d3d_SetVertexColors_57A4A0(vertices, cmd->vertexColors, cmd->base.flags,
                               vtxIndices, cmd->base.normals);
    uvCursor  = &cmd->u0;
    idxCursor = vtxIndices;
    remaining = 3;
    do
    {
        clipVtx = &d3d_ClipVertexBuf_73A728[*idxCursor++];
        memcpy(&clipVtx->tu, &uvCursor[0], sizeof(float));
        memcpy(&clipVtx->tv, &uvCursor[1], sizeof(float));
        uvCursor += 2;
        --remaining;
    }
    while ( remaining );
    d3d_RenderTriangle_579D80(*vtxIndices, cmd->base.vtx1, cmd->base.vtx2, 1, 1);
}

/** @brief Draws a triangle with explicit UVs and one colour (opcode 0x23, 44 bytes). */
void __fastcall d3d_DrawTriangleUVNoColor_57A7E0(struct hal_cmd_tri_uv_nocolor *cmd)
{
    uint16_t               *vtxIndices;
    const float            *uvCursor;
    uint16_t               *idxCursor;
    int                     remaining;
    struct d3d_clip_vertex *clipVtx;

    vtxIndices = &cmd->vtx0;
    d3d_SetVertexAttribs_57A850((struct hal_vertex_color *)&cmd->color, cmd->flags,
                                &cmd->vtx0, &cmd->normal);
    uvCursor  = &cmd->u0;
    idxCursor = vtxIndices;
    remaining = 3;
    do
    {
        clipVtx = &d3d_ClipVertexBuf_73A728[*idxCursor++];
        memcpy(&clipVtx->tu, &uvCursor[0], sizeof(float));
        memcpy(&clipVtx->tv, &uvCursor[1], sizeof(float));
        uvCursor += 2;
        --remaining;
    }
    while ( remaining );
    d3d_RenderTriangle_579D80(*vtxIndices, cmd->vtx1, cmd->vtx2, 1, 0);
}

/** @brief Sets d3d_DefaultDiffuse_73A754 from a single command colour (or its lit value). */
void __fastcall d3d_SetVertexAttribs_57A850(struct hal_vertex_color *color,
                                            int flags,
                                            uint16_t *vtxIndices,
                                            void *normalData)
{
    uint8_t blue;
    float   alpha;
    float   outColors[4];

    if ( d3d_LightingEnabled_73A511 && (flags & 0x40) != 0 )
    {
        /* One lit colour; converted with the truncating __ftol. */
        hal_ComputeLighting_581510(outColors, vtxIndices, color, normalData, (char)flags);
        D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 2) = (uint8_t)(int)outColors[0];
        D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 1) = (uint8_t)(int)outColors[1];
        blue  = (uint8_t)(int)outColors[2];
        alpha = outColors[3];
        D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 0) = blue;
        if ( d3d_InvertAlpha_73A784 )
        {
            D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 3) = (uint8_t)(0xFF - (uint8_t)(int)alpha);
            return;
        }
        goto store_alpha;
    }
    D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 2) = color->r;
    D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 1) = color->g;
    D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 0) = color->b;
    if ( d3d_InvertAlpha_73A784 )
    {
        alpha = 255.0f - (float)color->a;
store_alpha:
        D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 3) = (uint8_t)(int)alpha;
        return;
    }
    D3D_COLOR_BYTE(d3d_DefaultDiffuse_73A754, 3) = color->a;
}

/** @brief Draws a quad with per-vertex colour (opcode 0x30, 40 bytes). */
void __fastcall d3d_DrawQuad_57A920(struct hal_cmd_quad_ext *cmd)
{
    uint16_t                 *vtxIndices;
    struct d3d_screen_vertex *vertices[4];

    vtxIndices  = &cmd->base.vtx0;
    vertices[0] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx0];
    vertices[1] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx1];
    vertices[2] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx2];
    vertices[3] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx3];
    d3d_SetVertexColors_57A4A0(vertices, cmd->vertexColors, cmd->base.flags,
                               vtxIndices, cmd->base.normals);
    d3d_RenderQuad_57A9B0(*vtxIndices, cmd->base.vtx1, cmd->base.vtx2, cmd->base.vtx3, 0, 1);
}

/** @brief Submits one indexed quad: trivial accept, clip as two triangles, or reject. */
void __fastcall d3d_RenderQuad_57A9B0(uint16_t idx0, uint16_t idx1,
                                      uint16_t idx2, uint16_t idx3,
                                      char hasUV, char hasDiffuse)
{
    int                     index0;
    int                     index2;
    int                     index3;
    uint8_t                 outcode1;
    uint8_t                 outcode0;
    uint8_t                 outcode2;
    uint8_t                 outcode3;
    struct d3d_clip_vertex *clip0;
    struct d3d_clip_vertex *clip1;
    struct d3d_clip_vertex *clip2;
    struct d3d_clip_vertex *clip3;

    hal_TriangleCount_73D7B4 += 2;
    index0   = idx0;
    index2   = idx2;
    index3   = idx3;
    clip0    = &d3d_ClipVertexBuf_73A728[idx0];
    outcode0 = clip0->clipFlags;
    clip1    = &d3d_ClipVertexBuf_73A728[idx1];
    outcode1 = clip1->clipFlags;
    clip2    = &d3d_ClipVertexBuf_73A728[idx2];
    outcode2 = clip2->clipFlags;
    clip3    = &d3d_ClipVertexBuf_73A728[idx3];
    outcode3 = clip3->clipFlags;
    if ( outcode0 | (uint8_t)(outcode1 | outcode2 | outcode3) )
    {
        if ( ((uint8_t)(outcode1 & outcode2 & outcode3) & outcode0) == 0 )
        {
            /* Partially outside: clip as triangles (0,1,2) and (0,2,3). */
            d3d_ClipIdxList_6D1978[0] = idx0;
            d3d_ClipIdxList_6D1978[1] = idx1;
            d3d_ClipIdxList_6D1978[2] = index2;
            d3d_ClipTriangle_579F40(hasUV, hasDiffuse);
            d3d_ClipIdxList_6D1978[0] = index0;
            d3d_ClipIdxList_6D1978[1] = index2;
            d3d_ClipIdxList_6D1978[2] = index3;
            d3d_ClipTriangle_579F40(hasUV, hasDiffuse);
        }
    }
    else
    {
        memcpy(&d3d_RasterVtx_6D1520[0], &d3d_ScreenVertexBuf_73A72C[idx0],   sizeof(struct d3d_screen_vertex));
        memcpy(&d3d_RasterVtx_6D1520[1], &d3d_ScreenVertexBuf_73A72C[idx1],   sizeof(struct d3d_screen_vertex));
        memcpy(&d3d_RasterVtx_6D1520[2], &d3d_ScreenVertexBuf_73A72C[index2], sizeof(struct d3d_screen_vertex));
        memcpy(&d3d_RasterVtx_6D1520[3], &d3d_ScreenVertexBuf_73A72C[index3], sizeof(struct d3d_screen_vertex));
        if ( hasUV )
        {
            d3d_RasterVtx_6D1520[0].tu = (d3d_TexUBias_73A764 + clip0->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[0].tv = (d3d_TexVBias_73A768 + clip0->tv) * d3d_TexVScale_73A770;
            d3d_RasterVtx_6D1520[1].tu = (d3d_TexUBias_73A764 + clip1->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[1].tv = (d3d_TexVBias_73A768 + clip1->tv) * d3d_TexVScale_73A770;
            d3d_RasterVtx_6D1520[2].tu = (d3d_TexUBias_73A764 + clip2->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[2].tv = (d3d_TexVBias_73A768 + clip2->tv) * d3d_TexVScale_73A770;
            d3d_RasterVtx_6D1520[3].tu = (d3d_TexUBias_73A764 + clip3->tu) * d3d_TexUScale_73A76C;
            d3d_RasterVtx_6D1520[3].tv = (d3d_TexVBias_73A768 + clip3->tv) * d3d_TexVScale_73A770;
        }
        if ( !hasDiffuse )
        {
            d3d_RasterVtx_6D1520[0].diffuse = d3d_DefaultDiffuse_73A754;
            d3d_RasterVtx_6D1520[1].diffuse = d3d_DefaultDiffuse_73A754;
            d3d_RasterVtx_6D1520[2].diffuse = d3d_DefaultDiffuse_73A754;
            d3d_RasterVtx_6D1520[3].diffuse = d3d_DefaultDiffuse_73A754;
        }
        ((d3d_draw_primitive_fn)d3d_D3DDevice_73A524->lpVtbl->DrawPrimitive)(
            d3d_D3DDevice_73A524, D3DPT_TRIANGLEFAN, 0x1C4u,
            d3d_RasterVtx_6D1520, 4u, 0x1Cu);
    }
}

/** @brief Draws a quad with one colour and no UVs (opcode 0x32, 20 bytes). */
void __fastcall d3d_DrawQuadSimple_57AC10(struct hal_cmd_quad *cmd)
{
    uint16_t *vtxIndices;

    vtxIndices = &cmd->vtx0;
    d3d_SetVertexAttribs_57A850((struct hal_vertex_color *)cmd->normals, cmd->flags,
                                &cmd->vtx0, &((struct hal_cmd_quad_simple *)cmd)->normal);
    d3d_RenderQuad_57A9B0(*vtxIndices, cmd->vtx1, cmd->vtx2, cmd->vtx3, 0, 0);
}

/** @brief Draws a quad with per-vertex colour and explicit UVs (opcode 0x31, 72 bytes). */
void __fastcall d3d_DrawQuadUV_57AC50(struct hal_cmd_quad_uv *cmd)
{
    uint16_t                 *vtxIndices;
    const float              *uvCursor;
    uint16_t                 *idxCursor;
    int                       remaining;
    struct d3d_clip_vertex   *clipVtx;
    struct d3d_screen_vertex *vertices[4];

    vtxIndices  = &cmd->base.vtx0;
    vertices[0] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx0];
    vertices[1] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx1];
    vertices[2] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx2];
    vertices[3] = &d3d_ScreenVertexBuf_73A72C[cmd->base.vtx3];
    d3d_SetVertexColors_57A4A0(vertices, cmd->vertexColors, cmd->base.flags,
                               vtxIndices, cmd->base.normals);
    uvCursor  = &cmd->u0;
    idxCursor = vtxIndices;
    remaining = 4;
    do
    {
        clipVtx = &d3d_ClipVertexBuf_73A728[*idxCursor++];
        memcpy(&clipVtx->tu, &uvCursor[0], sizeof(float));
        memcpy(&clipVtx->tv, &uvCursor[1], sizeof(float));
        uvCursor += 2;
        --remaining;
    }
    while ( remaining );
    d3d_RenderQuad_57A9B0(*vtxIndices, cmd->base.vtx1, cmd->base.vtx2, cmd->base.vtx3, 1, 1);
}

/** @brief Draws a quad with one colour and explicit UVs (opcode 0x33, 52 bytes). */
void __fastcall d3d_DrawQuadUVNoColor_57AD10(struct hal_cmd_quad_uv_nocolor *cmd)
{
    uint16_t               *vtxIndices;
    const float            *uvCursor;
    uint16_t               *idxCursor;
    int                     remaining;
    struct d3d_clip_vertex *clipVtx;

    vtxIndices = &cmd->vtx0;
    d3d_SetVertexAttribs_57A850((struct hal_vertex_color *)&cmd->color, cmd->flags,
                                &cmd->vtx0, &cmd->normal);
    uvCursor  = &cmd->u0;
    idxCursor = vtxIndices;
    remaining = 4;
    do
    {
        clipVtx = &d3d_ClipVertexBuf_73A728[*idxCursor++];
        memcpy(&clipVtx->tu, &uvCursor[0], sizeof(float));
        memcpy(&clipVtx->tv, &uvCursor[1], sizeof(float));
        uvCursor += 2;
        --remaining;
    }
    while ( remaining );
    d3d_RenderQuad_57A9B0(*vtxIndices, cmd->vtx1, cmd->vtx2, cmd->vtx3, 1, 0);
}

/** @brief Draws one heightmap terrain tile (opcode 0x41, 52-byte record; data = record + 4). */
void __fastcall d3d_DrawHeightmapMesh_57AD80(struct hal_cmd_heightmap_data *data,
                                             char hasUV)
{
    struct hal_cmd_heightmap_data *dataReg;
    float                         *weightOut;
    uint16_t                      *weightIn;
    int                            weightLeft;
    uint16_t                       weightRaw;
    int16_t                        originRaw16;
    int                            originZRaw;
    int                            originYRaw;
    int                            vertCount;
    uint16_t                       gridSize;
    int                            gridSizeInt;
    int                            vtxIdx;
    int                            col;
    struct d3d_screen_vertex      *screenVtx;
    const float                   *meshColor;
    struct d3d_clip_vertex        *clipVtx;
    int                            cellRow;
    uint8_t                        sortDir;
    int                            gridN;
    int                            gridCells;
    int                            cellCol;
    int                            cellBase;
    int                            topIdx;
    int                            bottomCount;
    int                            bottomIdx;
    int                            leftStride;
    int                            leftIdx;
    int                            rightCount;
    int                            rightStride;
    int                            rightIdx;
    int16_t                        node;
    char                           cullOn;
    float                          originX;
    float                          originY;
    float                          originZ;
    float                          blendWeights[5];
    long                           alphaInt;
    long                           blueInt;
    long                           greenInt;
    long                           redInt;
    char                           hasUVSaved;
    int                            row;

    dataReg    = data;
    hasUVSaved = hasUV;
    weightOut  = blendWeights;
    weightIn   = dataReg->blendWeights;
    weightLeft = 5;
    do
    {
        /* 0.16 fixed point: * m32 0x37800000 (2^-16). */
        weightRaw    = *weightIn++;
        *weightOut++ = (float)weightRaw * (1.0f / 65536.0f);
        --weightLeft;
    }
    while ( weightLeft );
    hal_SetupHeightmap_582110(dataReg->heightmapData,
                              dataReg->colorData,
                              dataReg->lod,
                              blendWeights,
                              dataReg->colorLOD,
                              dataReg->tileSize);
    memcpy(&originRaw16, &dataReg->originZ, sizeof(originRaw16));
    originZRaw = originRaw16;
    memcpy(&originRaw16, &dataReg->originY, sizeof(originRaw16));
    originYRaw = originRaw16;
    /* 8.8 fixed point: * m32 0x3B800000 (1/256). */
    originZ = (float)originZRaw * 0.00390625f;
    originY = (float)originYRaw * 0.00390625f;
    originX = (float)dataReg->originX * 0.00390625f;
    vertCount = hal_GenerateMeshVerts_5837D0(dataReg->meshStep, originX, originY, originZ);
    d3d_TransformVertices_5796B0(&hal_MeshVertexBuf_72B56C->x, vertCount, 1);
    gridSize    = hal_MeshGridSize_72B574;
    gridSizeInt = hal_MeshGridSize_72B574;
    vtxIdx      = 0;
    for ( row = hal_MeshGridSize_72B574 - 1; row >= 0; --row )
    {
        col = 0;
        if ( gridSizeInt > 0 )
        {
            do
            {
                screenVtx = &d3d_ScreenVertexBuf_73A72C[vtxIdx];
                meshColor = (const float *)hal_MeshColorBuf_72B564 + 4 * vtxIdx;
                /* Four fistp: float RGBA rounded to nearest into the D3DCOLOR
                 * bytes +3 A, +0 B, +1 G, +2 R. */
                alphaInt = lrintf(meshColor[3]);
                blueInt  = lrintf(meshColor[2]);
                greenInt = lrintf(meshColor[1]);
                redInt   = lrintf(meshColor[0]);
                D3D_COLOR_BYTE(screenVtx->diffuse, 3) = (uint8_t)alphaInt;
                D3D_COLOR_BYTE(screenVtx->diffuse, 0) = (uint8_t)blueInt;
                D3D_COLOR_BYTE(screenVtx->diffuse, 1) = (uint8_t)greenInt;
                D3D_COLOR_BYTE(screenVtx->diffuse, 2) = (uint8_t)redInt;
                if ( hasUVSaved )
                {
                    /* fild / fidiv by the int N-1, fadd / fmul m32. */
                    clipVtx = &d3d_ClipVertexBuf_73A728[vtxIdx];
                    clipVtx->tu = ((float)col / (float)(hal_MeshGridSize_72B574 - 1) + d3d_TexUBias_73A764)
                                * d3d_TexUScale_73A76C;
                    clipVtx->tv = ((float)row / (float)(hal_MeshGridSize_72B574 - 1) + d3d_TexVBias_73A768)
                                * d3d_TexVScale_73A770;
                }
                gridSize    = hal_MeshGridSize_72B574;
                ++col;
                gridSizeInt = hal_MeshGridSize_72B574;
                ++vtxIdx;
            }
            while ( col < hal_MeshGridSize_72B574 );
        }
    }
    cellRow = 0;
    /* Bit 0 of data + 0x2E clear -> direction 1 (descending keys along next). */
    sortDir = (dataReg->sortFlags & 1) == 0;
    d3d_TriSortHead_6D18A8  = -1;
    d3d_TriSortFlags_6D18F0 = sortDir;
    gridN = gridSize;
    d3d_TriSortCount_6D18AC = 0;
    gridCells = gridSize - 1;
    if ( gridCells > 0 )
    {
        do
        {
            cellCol = 0;
            if ( gridCells > 0 )
            {
                do
                {
                    cellBase = cellCol + cellRow * gridN;
                    d3d_AddSortedTriangle_57B1E0(cellBase, cellBase + 1, gridN + cellBase + 1, 0);
                    d3d_AddSortedTriangle_57B1E0(cellBase,
                                                 hal_MeshGridSize_72B574 + cellBase + 1,
                                                 hal_MeshGridSize_72B574 + cellBase,
                                                 0);
                    gridSize = hal_MeshGridSize_72B574;
                    gridN    = hal_MeshGridSize_72B574;
                    ++cellCol;
                }
                while ( cellCol < hal_MeshGridSize_72B574 - 1 );
            }
            ++cellRow;
            gridN     = gridSize;
            gridCells = gridSize - 1;
        }
        while ( cellRow < gridCells );
    }
    if ( dataReg->lod[0] != (uint8_t)(*(uint16_t *)&dataReg->lod[2] >> 8) )
    {
        /* Stitch triangles along vertex row 0 (data + 0x13 differs from the
         * tile LOD). */
        topIdx = 1;
        if ( gridSize - 1 > 1 )
        {
            do
            {
                d3d_AddSortedTriangle_57B1E0(topIdx - 1, topIdx + 1, topIdx, 1u);
                gridSize = hal_MeshGridSize_72B574;
                topIdx += 2;
            }
            while ( topIdx < hal_MeshGridSize_72B574 - 1 );
        }
    }
    if ( dataReg->lod[0] != dataReg->lod[4] )
    {
        /* Stitch triangles along the last vertex row (data + 0x14). */
        bottomCount = 1;
        if ( gridSize - 1 > 1 )
        {
            bottomIdx = gridSize * (gridSize - 1) + 1;
            do
            {
                d3d_AddSortedTriangle_57B1E0(bottomIdx, bottomIdx + 1, bottomIdx - 1, 1u);
                gridSize = hal_MeshGridSize_72B574;
                bottomCount += 2;
                bottomIdx   += 2;
            }
            while ( bottomCount < hal_MeshGridSize_72B574 - 1 );
        }
    }
    if ( dataReg->lod[0] != dataReg->lod[1] )
    {
        /* Stitch triangles along vertex column 0 (data + 0x11). */
        row        = 1;
        leftStride = gridSize;
        leftIdx    = gridSize;
        if ( gridSize - 1 > 1 )
        {
            do
            {
                d3d_AddSortedTriangle_57B1E0(leftIdx - leftStride, leftIdx, leftStride + leftIdx, 1u);
                gridSize   = hal_MeshGridSize_72B574;
                leftStride = hal_MeshGridSize_72B574;
                row     += 2;
                leftIdx += 2 * hal_MeshGridSize_72B574;
            }
            while ( row < hal_MeshGridSize_72B574 - 1 );
        }
    }
    if ( dataReg->lod[0] != dataReg->lod[2] )
    {
        /* Stitch triangles along the last vertex column (data + 0x12). */
        rightCount  = 1;
        rightStride = gridSize;
        rightIdx    = 2 * gridSize - 1;
        if ( gridSize - 1 > 1 )
        {
            do
            {
                d3d_AddSortedTriangle_57B1E0(rightIdx, rightStride + rightIdx, rightIdx - rightStride, 1u);
                rightCount += 2;
                rightStride = hal_MeshGridSize_72B574;
                rightIdx   += 2 * hal_MeshGridSize_72B574;
            }
            while ( rightCount < hal_MeshGridSize_72B574 - 1 );
        }
    }
    /* Playback starts at the first node (prev == -1) and follows next. */
    node = d3d_TriSortTail_6D18AE;
    d3d_TriSortHead_6D18A8 = d3d_TriSortTail_6D18AE;
    if ( (d3d_RenderFlags_73A724 & 4) != 0 )
    {
        /* d3d_RenderFlags_73A724 bit 2 = back-face culling enabled (D3DCULL_CW). */
        cullOn = 1;
        while ( 1 )
        {
            if ( d3d_TriSortList_6D1AE8[node].noCull )
            {
                if ( cullOn )
                {
                    /* D3DRENDERSTATE_CULLMODE = D3DCULL_NONE for stitch triangles. */
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                                 D3DRENDERSTATE_CULLMODE, 1u);
                    cullOn = 0;
                    node = d3d_TriSortHead_6D18A8;
                }
            }
            else if ( !cullOn )
            {
                /* D3DRENDERSTATE_CULLMODE = D3DCULL_CW restored. */
                d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                             D3DRENDERSTATE_CULLMODE, 2u);
                cullOn = 1;
                node = d3d_TriSortHead_6D18A8;
            }
            d3d_RenderTriangle_579D80((uint16_t)d3d_TriSortList_6D1AE8[node].vtx0,
                                      (uint16_t)d3d_TriSortList_6D1AE8[node].vtx1,
                                      (uint16_t)d3d_TriSortList_6D1AE8[node].vtx2,
                                      hasUVSaved,
                                      1);
            d3d_TriSortHead_6D18A8 = d3d_TriSortList_6D1AE8[d3d_TriSortHead_6D18A8].next;
            node = d3d_TriSortHead_6D18A8;
            if ( d3d_TriSortHead_6D18A8 == -1 )
            {
                if ( !cullOn )
                    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                                 D3DRENDERSTATE_CULLMODE, 2u);
                return;
            }
        }
    }
    do
    {
        d3d_RenderTriangle_579D80((uint16_t)d3d_TriSortList_6D1AE8[node].vtx0,
                                  (uint16_t)d3d_TriSortList_6D1AE8[node].vtx1,
                                  (uint16_t)d3d_TriSortList_6D1AE8[node].vtx2,
                                  hasUVSaved,
                                  1);
        d3d_TriSortHead_6D18A8 = d3d_TriSortList_6D1AE8[d3d_TriSortHead_6D18A8].next;
        node = d3d_TriSortHead_6D18A8;
    }
    while ( d3d_TriSortHead_6D18A8 != -1 );
}

/** @brief Inserts a triangle into the depth-sorted list d3d_TriSortList_6D1AE8. */
void __fastcall d3d_AddSortedTriangle_57B1E0(int idx0, int idx1, int idx2,
                                             uint8_t noCull)
{
    int16_t walk;
    float   sortKey;
    int     walkSlot;
    int16_t insertBefore;
    int16_t newNode;
    int     newSlot;
    int16_t insertAfter;

    walk = d3d_TriSortHead_6D18A8;
    /* m32 0x3EAAAAAB; the key stays on the FPU stack for every compare. */
    sortKey = (d3d_ClipVertexBuf_73A728[idx0].z
             + d3d_ClipVertexBuf_73A728[idx1].z
             + d3d_ClipVertexBuf_73A728[idx2].z) * 0.33333334f;
    if ( d3d_TriSortHead_6D18A8 == -1 )
    {
        d3d_TriSortList_6D1AE8[0].sortKey = sortKey;
        d3d_TriSortList_6D1AE8[0].next    = -1;
        d3d_TriSortList_6D1AE8[0].prev    = -1;
        d3d_TriSortList_6D1AE8[0].vtx0    = idx0;
        d3d_TriSortHead_6D18A8            = d3d_TriSortCount_6D18AC;
        d3d_TriSortList_6D1AE8[0].vtx2    = idx2;
        d3d_TriSortTail_6D18AE            = 0;
        d3d_TriSortList_6D1AE8[0].vtx1    = idx1;
        d3d_TriSortList_6D1AE8[0].noCull  = noCull;
        ++d3d_TriSortCount_6D18AC;
        return;
    }

    walkSlot = d3d_TriSortHead_6D18A8;
    /* less = fcom + test ah,1: true for key < node key OR unordered (NaN). */
    if ( (int)!(sortKey >= d3d_TriSortList_6D1AE8[walkSlot].sortKey)
         != (int)d3d_TriSortFlags_6D18F0 )
    {
        while ( 1 )
        {
            /* Walk along prev while (less != flag). */
            insertBefore = walk;
            walk = d3d_TriSortList_6D1AE8[walkSlot].prev;
            d3d_TriSortCursor_6D18AA = insertBefore;
            if ( walk == -1 )
                break;
            walkSlot = walk;
            if ( (int)!(sortKey >= d3d_TriSortList_6D1AE8[walkSlot].sortKey)
                 == (int)d3d_TriSortFlags_6D18F0 )
            {
                insertBefore = d3d_TriSortCursor_6D18AA;
                break;
            }
        }
        newNode = d3d_TriSortCount_6D18AC;
        newSlot = d3d_TriSortCount_6D18AC;
        d3d_TriSortList_6D1AE8[newSlot].sortKey = sortKey;
        d3d_TriSortList_6D1AE8[newSlot].vtx0    = idx0;
        d3d_TriSortList_6D1AE8[newSlot].vtx1    = idx1;
        d3d_TriSortList_6D1AE8[newSlot].vtx2    = idx2;
        d3d_TriSortList_6D1AE8[newSlot].noCull  = noCull;
        d3d_TriSortList_6D1AE8[newSlot].next    = insertBefore;
        d3d_TriSortList_6D1AE8[newSlot].prev    = walk;
        if ( walk == -1 )
            d3d_TriSortTail_6D18AE = newNode;
        else
            d3d_TriSortList_6D1AE8[walk].next = newNode;
        d3d_TriSortList_6D1AE8[insertBefore].prev = newNode;
    }
    else
    {
        do
        {
            /* Walk along next while (key >= node key, ordered) != flag. */
            insertAfter = walk;
            walk = d3d_TriSortList_6D1AE8[walkSlot].next;
            d3d_TriSortCursor_6D18AA = insertAfter;
            if ( walk == -1 )
                break;
            walkSlot = walk;
        }
        while ( (int)(sortKey >= d3d_TriSortList_6D1AE8[walkSlot].sortKey)
                != (int)d3d_TriSortFlags_6D18F0 );
        newNode = d3d_TriSortCount_6D18AC;
        newSlot = d3d_TriSortCount_6D18AC;
        d3d_TriSortList_6D1AE8[newSlot].sortKey = sortKey;
        d3d_TriSortList_6D1AE8[newSlot].vtx0    = idx0;
        d3d_TriSortList_6D1AE8[newSlot].vtx1    = idx1;
        d3d_TriSortList_6D1AE8[newSlot].vtx2    = idx2;
        d3d_TriSortList_6D1AE8[newSlot].noCull  = noCull;
        d3d_TriSortList_6D1AE8[newSlot].prev    = insertAfter;
        d3d_TriSortList_6D1AE8[newSlot].next    = walk;
        if ( walk != -1 )
            d3d_TriSortList_6D1AE8[walk].prev = newNode;
        d3d_TriSortList_6D1AE8[insertAfter].next = newNode;
    }
    /* No capacity check against the 128 entries. */
    d3d_TriSortHead_6D18A8  = newNode;
    d3d_TriSortCount_6D18AC = (int16_t)(newNode + 1);
}

/* ------------------------------------------------------------------ */
/*  d3d_ExecuteSetClipRect_57B420                                      */
/* ------------------------------------------------------------------ */

/** @brief Command opcode 0x04 handler: validates the clip rectangle, stores the near/far clip
 *  distances, sets the D3D viewport and rebuilds the projection. */
void __fastcall d3d_ExecuteSetClipRect_57B420(struct hal_cmd_clip *cmd)
{
    uint16_t     left;
    uint16_t     top;
    uint16_t     bottom;
    uint16_t     viewX;
    uint16_t     viewY;
    int          spanX;
    uint16_t     bottomEdge;
    float        farNearRatio;
    D3DVIEWPORT2 viewport;

    left = cmd->left;
    if ( (left & 0x8000u) != 0
      || (top = cmd->top, (top & 0x8000u) != 0)
      || cmd->right >= hal_DisplayState_7907E0.width
      || (bottom = (uint16_t)cmd->bottom, bottom >= hal_DisplayState_7907E0.totalHeight)
      || left > cmd->right
      || top > bottom )
    {
        /* Invalid rect: fall back to the whole screen and write it back. */
        cmd->top    = 0;
        cmd->left   = 0;
        cmd->right  = (uint16_t)(hal_DisplayState_7907E0.width - 1);
        cmd->bottom = (int16_t)(hal_DisplayState_7907E0.totalHeight - 1);
    }
    /* Raw 32-bit copies of the float clip distances. */
    memcpy(&d3d_NearClip_73A734, &cmd->nearClip, sizeof(d3d_NearClip_73A734));
    memcpy(&d3d_FarClip_73A730, &cmd->farClip, sizeof(d3d_FarClip_73A730));
    viewX = cmd->left;
    viewY = cmd->top;
    spanX = cmd->right - viewX;
    viewport.dwX          = viewX;
    viewport.dwY          = viewY;
    viewport.dwSize       = 44;
    viewport.dvClipX      = 0.0f;
    viewport.dwWidth      = (DWORD)(spanX + 1);
    viewport.dvClipY      = 0.0f;
    bottomEdge            = (uint16_t)cmd->bottom;
    viewport.dvMinZ       = 0.0f;
    /* Clip width / height are the pixel sizes as floats (fild), not 2.0. */
    viewport.dvClipWidth  = (float)(spanX + 1);
    viewport.dvMaxZ       = 1.0f;
    viewport.dwHeight     = (DWORD)(bottomEdge - viewY + 1);
    viewport.dvClipHeight = (float)(int)viewport.dwHeight;
    d3d_Viewport_73A720->lpVtbl->SetViewport2(d3d_Viewport_73A720, &viewport);
    farNearRatio = d3d_FarClip_73A730 / d3d_NearClip_73A734;
    d3d_SetProjection_5789B0(d3d_D3DDevice_73A524, 1.0f, farNearRatio);
}

/* ------------------------------------------------------------------ */
/*  d3d_ClearRect_57B550                                               */
/* ------------------------------------------------------------------ */

/** @brief Clears a screen rectangle to black (D3DCLEAR_TARGET only) through a temporary full-screen
 *  viewport. */
void __fastcall d3d_ClearRect_57B550(uint16_t left, uint16_t top,
                                     uint16_t right, uint16_t bottom)
{
    D3DRECT      clearRect;
    D3DVIEWPORT2 tempViewport;
    D3DVIEWPORT2 savedViewport;

    savedViewport.dwSize = 44;
    d3d_Viewport_73A720->lpVtbl->GetViewport2(d3d_Viewport_73A720, &savedViewport);
    /* Full-screen copy of the current viewport so Clear2 is not clipped to
     * the 3D view. */
    memcpy(&tempViewport, &savedViewport, sizeof(tempViewport));
    tempViewport.dvClipWidth  = (float)d3d_CurrentWidth_73A500;
    tempViewport.dwWidth      = (DWORD)d3d_CurrentWidth_73A500;
    tempViewport.dwHeight     = (DWORD)d3d_TotalHeight_73A504;
    tempViewport.dwX          = 0;
    tempViewport.dwY          = 0;
    tempViewport.dvClipHeight = (float)d3d_TotalHeight_73A504;
    d3d_Viewport_73A720->lpVtbl->SetViewport2(d3d_Viewport_73A720, &tempViewport);
    clearRect.x2 = right + 1;
    clearRect.y2 = bottom + 1;
    clearRect.x1 = left;
    clearRect.y1 = top;
    /* D3DCLEAR_TARGET, colour 0 (black), z 1.0f, stencil 0. */
    d3d_Viewport_73A720->lpVtbl->Clear2(d3d_Viewport_73A720, 1, &clearRect, 1, 0, 1.0f, 0);
    d3d_Viewport_73A720->lpVtbl->SetViewport2(d3d_Viewport_73A720, &savedViewport);
}

/* ------------------------------------------------------------------ */
/*  d3d_ExecuteClear_57B640                                            */
/* ------------------------------------------------------------------ */

/** @brief Command opcode 0x03 handler: full-screen Clear2 of the colour and/or Z buffer. */
void __fastcall d3d_ExecuteClear_57B640(struct hal_cmd_clear *cmd)
{
    char         clearTarget;
    unsigned int clearFlags;
    char         clearZBuffer;
    unsigned int colorAR;
    D3DRECT      rect;

    rect.x2      = d3d_CurrentWidth_73A500;
    clearTarget  = cmd->clearTarget;
    rect.y2      = d3d_TotalHeight_73A504;
    clearFlags   = clearTarget != 0;
    clearZBuffer = cmd->clearZBuffer;
    rect.x1      = 0;
    rect.y1      = 0;
    if ( clearZBuffer && d3d_NeedsZBuffer_73A510 )
        clearFlags |= 2u;   /* D3DCLEAR_ZBUFFER only when a Z buffer exists */
    /* mov ah, a / mov al, r: colour = a<<24 | r<<16 | g<<8 | b. */
    colorAR = ((unsigned int)cmd->a << 8) | cmd->r;
    d3d_Viewport_73A720->lpVtbl->Clear2(
        d3d_Viewport_73A720,
        1,
        &rect,
        clearFlags,
        (D3DCOLOR)(cmd->b | ((cmd->g | ((colorAR & 0xFFFFu) << 8)) << 8)),
        1.0f,
        0);
}

/* ------------------------------------------------------------------ */
/*  d3d_SetZBufferState_57B6D0                                         */
/* ------------------------------------------------------------------ */

/** @brief Sets the depth compare function and the depth write mask (opcode 0x09 and the frame-start
 *  opcode 0x11). */
void __fastcall d3d_SetZBufferState_57B6D0(char enableZTest, char enableZWrite)
{
    unsigned int zFuncMinus8;

    if ( d3d_NeedsZBuffer_73A510 )
    {
        if ( (d3d_HalDevCaps_73A528.dpcTriCaps.dwRasterCaps & 8) != 0 )
            zFuncMinus8 = enableZTest != 0 ? 0xFFFFFFFCu : 0;  /* LESSEQUAL (4) / ALWAYS (8) */
        else
            zFuncMinus8 = enableZTest != 0 ? 0xFFFFFFFAu : 0;  /* LESS (2) / ALWAYS (8) */
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_ZFUNC,
                                                     zFuncMinus8 + 8);
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_ZWRITEENABLE,
                                                     enableZWrite != 0);
    }
}

/* ------------------------------------------------------------------ */
/*  d3d_DisableAlphaBlend_57B720                                       */
/* ------------------------------------------------------------------ */

/** @brief SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE = 27, FALSE); HRESULT ignored. */
void __cdecl d3d_DisableAlphaBlend_57B720(void)
{
    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                 D3DRENDERSTATE_ALPHABLENDENABLE, 0);
}

/* ------------------------------------------------------------------ */
/*  d3d_EnableAlphaBlend_57B730                                        */
/* ------------------------------------------------------------------ */

/** @brief Enables alpha blending: SRCBLEND (19) = D3DBLEND_SRCALPHA (5) and DESTBLEND (20) =
 *  D3DBLEND_INVSRCALPHA (6) unless d3d_UseFakeBlend_73A785 is set, then always ALPHABLENDENABLE (27) =
 *  TRUE. */
void __cdecl d3d_EnableAlphaBlend_57B730(void)
{
    if ( !d3d_UseFakeBlend_73A785 )
    {
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_SRCBLEND, 5u);
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_DESTBLEND, 6u);
    }
    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                 D3DRENDERSTATE_ALPHABLENDENABLE, 1u);
}

/* ------------------------------------------------------------------ */
/*  d3d_SetFogColor_57B770                                             */
/* ------------------------------------------------------------------ */

/** @brief SetRenderState(D3DRENDERSTATE_FOGCOLOR = 34, 0xFF000000 | r<<16 | g<<8 | b); HRESULT ignored. */
void __fastcall d3d_SetFogColor_57B770(uint8_t r, uint8_t g, uint8_t b)
{
    d3d_D3DDevice_73A524->lpVtbl->SetRenderState(
        d3d_D3DDevice_73A524,
        D3DRENDERSTATE_FOGCOLOR,
        b | ((g | ((r | 0xFFFFFF00u) << 8)) << 8));
}

/* ------------------------------------------------------------------ */
/*  d3d_SetFogDistance_57B7B0                                          */
/* ------------------------------------------------------------------ */

/** @brief Stores the fog start and derives the fog end: d3d_FogStart_73A740 = fogStart;
 *  d3d_FogEnd_73A744 = 32.0f / fogDensity + fogStart (m32 operands). */
void __stdcall d3d_SetFogDistance_57B7B0(float fogStart, float fogDensity)
{
    d3d_FogStart_73A740 = fogStart;
    d3d_FogEnd_73A744   = 32.0f / fogDensity + fogStart;
}

/* ------------------------------------------------------------------ */
/*  d3d_SetFogState_57B7D0                                             */
/* ------------------------------------------------------------------ */

/** @brief Applies the fog distances: per-vertex fog constants when d3d_UseVertexFog_73A787 is set,
 *  otherwise linear table fog. */
void __cdecl d3d_SetFogState_57B7D0(void)
{
    float fogEndConverted;
    DWORD fogBits;

    if ( d3d_UseVertexFog_73A787 )
    {
        d3d_FogStartConverted_73A748 = d3d_NormalizeFogDistance_57B860(d3d_FogStart_73A740);
        fogEndConverted              = d3d_NormalizeFogDistance_57B860(d3d_FogEnd_73A744);
        d3d_FogEndConverted_73A74C   = fogEndConverted;
        d3d_FogDensityScale_73A750   = 255.0f / (fogEndConverted - d3d_FogStartConverted_73A748);
    }
    else
    {
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_FOGTABLEMODE, 3u);
        memcpy(&fogBits, &d3d_FogStart_73A740, sizeof(fogBits));
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_FOGTABLESTART, fogBits);
        memcpy(&fogBits, &d3d_FogEnd_73A744, sizeof(fogBits));
        d3d_D3DDevice_73A524->lpVtbl->SetRenderState(d3d_D3DDevice_73A524,
                                                     D3DRENDERSTATE_FOGTABLEEND, fogBits);
    }
}

/* ------------------------------------------------------------------ */
/*  d3d_NormalizeFogDistance_57B860                                    */
/* ------------------------------------------------------------------ */

/** @brief Maps a distance onto the clip range: (distance - d3d_NearClip_73A734) / (d3d_FarClip_73A730 -
 *  d3d_NearClip_73A734), m32 operands. */
float __stdcall d3d_NormalizeFogDistance_57B860(float distance)
{
    return (distance - d3d_NearClip_73A734) / (d3d_FarClip_73A730 - d3d_NearClip_73A734);
}

/* ------------------------------------------------------------------ */
/*  d3d_GetRendererQuirkClass_57B880                                   */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of hal_GetRendererQuirkClass_56F040: classifies the display adapter from
 *  d3d_DeviceIdentifier_72B5A0. */
int __cdecl d3d_GetRendererQuirkClass_57B880(void)
{
    if ( d3d_DeviceIdentifier_72B5A0.dwVendorId == 0x104C )
    {
        if ( d3d_DeviceIdentifier_72B5A0.dwDeviceId == 0x3D07 )
            return 1;
    }
    else if ( d3d_DeviceIdentifier_72B5A0.dwVendorId == 0x12D2
           && d3d_DeviceIdentifier_72B5A0.dwDeviceId == 0x18 )
    {
        return 2;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  d3d_EnumerateDevices_57B8C0                                        */
/* ------------------------------------------------------------------ */

HRESULT __fastcall d3d_EnumerateDevices_57B8C0(struct hal_device_list *deviceList)
{
    d3d_DDState_6D26E8.ddDeviceCount = 0;
    return DirectDrawEnumerateExA((LPDDENUMCALLBACKEXA)d3d_EnumDevicesCallback_57B8E0,
                                  deviceList, DDENUM_NONDISPLAYDEVICES);
}

/* ------------------------------------------------------------------ */
/*  d3d_EnumDevicesCallback_57B8E0                                     */
/* ------------------------------------------------------------------ */

/** @brief DirectDrawEnumerateExA callback: probes one DirectDraw device and, if it is 3D-capable and
 *  offers usable display modes, appends it to the list. */
BOOL __stdcall d3d_EnumDevicesCallback_57B8E0(GUID *guid,
                                              LPSTR driverDescription,
                                              LPSTR driverName,
                                              struct hal_device_list *deviceList,
                                              HMONITOR hMonitor)
{
    uint8_t           *resCountSlot;
    int                slot;
    IDirectDraw4      *dd4;
    LPDIRECTDRAW       lpDD;
    DDSURFACEDESC2     modeFilter;
    DDCAPS             driverCaps;
    DDCAPS             helCaps;
    DDDEVICEIDENTIFIER deviceIdentifier;

    (void)driverName;

    if ( hMonitor )
        return 1;
    if ( deviceList->sst_count != 4 && d3d_DDState_6D26E8.ddDeviceCount != 4 )
    {
        /* One 32-entry mode table per DirectDraw device. */
        deviceList->resolutions[deviceList->sst_count] =
            d3d_ResolutionPool_6D15A8[d3d_DDState_6D26E8.ddDeviceCount];
        d3d_CurrentResolutionSlot_6D15A0 = deviceList->resolutions[deviceList->sst_count];
        if ( !DirectDrawCreate(guid, &lpDD, 0) )
        {
            if ( !lpDD->lpVtbl->QueryInterface(lpDD, &IID_IDirectDraw4, (LPVOID *)&dd4) )
            {
                deviceList->resolutions_count[deviceList->sst_count] = 0;
                driverCaps.dwSize = 380;
                helCaps.dwSize    = 380;
                if ( !dd4->lpVtbl->GetCaps(dd4, &driverCaps, &helCaps) )
                {
                    /* Address of this stack local: valid only during the
                     * EnumDisplayModes calls below. */
                    d3d_HalCaps_6D1518 = &driverCaps;
                    if ( (driverCaps.dwCaps & DDCAPS_3D) != 0 )
                    {
                        resCountSlot = &deviceList->resolutions_count[deviceList->sst_count];
                        memset(&modeFilter, 0, sizeof(modeFilter));
                        modeFilter.dwSize                        = 124;
                        modeFilter.dwFlags                       = 0x1021;
                        modeFilter.ddsCaps.dwCaps                = 0x6218;
                        modeFilter.dwBackBufferCount             = 1;
                        modeFilter.ddpfPixelFormat.dwFlags       = 0x2000;
                        modeFilter.ddpfPixelFormat.dwRGBBitCount = 16;
                        if ( !dd4->lpVtbl->EnumDisplayModes(
                                dd4, 0, &modeFilter, resCountSlot,
                                (LPDDENUMMODESCALLBACK2)d3d_EnumDisplayModesCallback_57BB50) )
                        {
                            slot = deviceList->sst_count;
                            /* Second pass (no pixel-format filter) only when
                             * the 16-bit filtered pass found no mode. */
                            if ( deviceList->resolutions_count[slot]
                              || (modeFilter.dwFlags = 0x21,
                                  !dd4->lpVtbl->EnumDisplayModes(
                                      dd4, 0, &modeFilter,
                                      &deviceList->resolutions_count[slot],
                                      (LPDDENUMMODESCALLBACK2)d3d_EnumDisplayModesCallback_57BB50))
                                 && (slot = deviceList->sst_count,
                                     deviceList->resolutions_count[slot]) )
                            {
                                strncpy(deviceList->driver_name[slot], driverDescription, 0xFFu);
                                deviceList->driver_name[deviceList->sst_count][255] = 0;
                                deviceList->device_type[deviceList->sst_count]      = 2;
                                if ( !dd4->lpVtbl->GetDeviceIdentifier(dd4, &deviceIdentifier, 0) )
                                {
                                    /* Slot committed only when GetDeviceIdentifier
                                     * succeeds. */
                                    deviceList->device_guid[deviceList->sst_count] =
                                        deviceIdentifier.guidDeviceIdentifier;
                                    deviceList->board_index[deviceList->sst_count++] =
                                        d3d_DDState_6D26E8.ddDeviceCount++;
                                }
                            }
                        }
                    }
                }
                dd4->lpVtbl->Release(dd4);
            }
            lpDD->lpVtbl->Release(lpDD);
        }
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  d3d_EnumDisplayModesCallback_57BB50                                */
/* ------------------------------------------------------------------ */

/** @brief IDirectDraw4::EnumDisplayModes callback: keeps RGB modes of at least 15 bpp whose front, back
 *  and 16-bit Z buffers fit into video memory. */
HRESULT __stdcall d3d_EnumDisplayModesCallback_57BB50(DDSURFACEDESC2 *surfaceDesc,
                                                      uint8_t *resCount)
{
    DWORD bitCount;
    DWORD pixelCount;

    if ( *resCount == 32 )
        return 0;
    if ( (surfaceDesc->ddpfPixelFormat.dwFlags & DDPF_RGB) != 0 )
    {
        bitCount = surfaceDesc->ddpfPixelFormat.dwRGBBitCount;
        if ( bitCount >= 0xF )
        {
            /* Front + back colour buffers plus a 16-bit Z buffer. */
            pixelCount = surfaceDesc->dwWidth * surfaceDesc->dwHeight;
            if ( ((2 * pixelCount * (((WORD)bitCount + 7) & 0xFFF8)) >> 3) + 2 * pixelCount
                 <= d3d_HalCaps_6D1518->dwVidMemTotal )
            {
                d3d_CurrentResolutionSlot_6D15A0[*resCount].x = (uint16_t)surfaceDesc->dwWidth;
                d3d_CurrentResolutionSlot_6D15A0[*resCount].y = (uint16_t)surfaceDesc->dwHeight;
                d3d_CurrentResolutionSlot_6D15A0[(*resCount)++].bpp =
                    (uint8_t)surfaceDesc->ddpfPixelFormat.dwRGBBitCount;
            }
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  d3d_SetDisplayMode_57BBF0                                          */
/* ------------------------------------------------------------------ */

/* Depth the caller asked for last; the screen may have another one. */
static int16_t d3d_RequestedBpp;

/** @brief Direct3D backend of hal_SetDisplayMode_56EDD0 (and first call from d3d_InitRenderer_57C1A0):
 *  switches the display mode and builds the flipping chain, optional Z buffer, HAL device and viewport. */
char __fastcall d3d_SetDisplayMode_57BBF0(int16_t width, int16_t height,
                                          int16_t bpp,
                                          int16_t backHeight,
                                          int16_t extraHeight,
                                          char flags)
{
    int16_t        extraHeightReload;
    HRESULT        hrSetMode;
    HRESULT        hrPrimary;
    HRESULT        hrQueryD3D;
    HRESULT        hrBackBuffer;
    HRESULT        hrProbeDevice;
    HRESULT        hrProbeCaps;
    HRESULT        hrEnumZ;
    HRESULT        hrZSurface;
    HRESULT        hrAttachZ;
    HRESULT        failHr;
    const char    *failStep;
    HRESULT        hrDevice;
    HRESULT        hrDeviceCaps;
    HRESULT        hrViewport;
    HRESULT        hrAddViewport;
    HRESULT        hrSetViewport;
    DDSCAPS2       backBufferCaps;
    DDSURFACEDESC2 surfaceDesc;

    /* Not in the original: force 24-bit x87 precision on this thread, as the HAL
     * device creation does in the original (the windowed path and the
     * early-out may run without it). */
    _controlfp(_PC_24, _MCW_PC);
    extraHeightReload        = extraHeight;
    d3d_BackHeight_73A50C    = (uint16_t)backHeight;
    d3d_ExtraHeight_73A50E   = extraHeight;
    d3d_CurrentHeight_73A502 = height;
    /* Stored before the early-out: a cached mode still clears bit 0x80. */
    d3d_RenderFlags_73A724   = 2 * (flags & 1);
    if (width == d3d_CurrentWidth_73A500 &&
        (int)height + (int)backHeight + (int)extraHeight == (int)d3d_TotalHeight_73A504 && d3d_RequestedBpp == bpp)
    {
        return 1;
    }
    if ( d3d_CurrentWidth_73A500 != -1 )
    {
        /* -1 marks 'no mode yet' (set by d3d_InitRenderer_57C1A0). */
        d3d_ReleaseDeviceObjects_57C170();
        extraHeightReload = extraHeight;
    }
    d3d_TotalHeight_73A504  = (int16_t)(extraHeightReload + height + backHeight);
    d3d_CurrentBpp_73A506   = (uint8_t)bpp;
    d3d_RequestedBpp = bpp;
    d3d_CurrentWidth_73A500 = width;

    /* Not in the original: windowed mode -- plain desktop primary with a clipper on
     * the window and an offscreen 3D back surface instead of the
     * fullscreen flipping chain; no display-mode change. */
    if ( d3d_WindowedMode_dev )
    {
        HRESULT hr;

        memset(&surfaceDesc, 0, sizeof(surfaceDesc));
        surfaceDesc.dwSize         = sizeof(DDSURFACEDESC2);
        surfaceDesc.dwFlags        = DDSD_CAPS;
        surfaceDesc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
        hr = d3d_DirectDraw4_72B588->lpVtbl->CreateSurface(
                d3d_DirectDraw4_72B588, &surfaceDesc, &d3d_PrimarySurface_73A514, NULL);
        if ( hr )
        {
            d3d_LogError_577AF0(CREATING_SURFACE_63D558, hr);
            goto LABEL_60;
        }
        hr = d3d_DirectDraw4_72B588->lpVtbl->CreateClipper(
                d3d_DirectDraw4_72B588, 0, &dd_Clipper_dev, NULL);
        if ( hr )
        {
            d3d_LogError_577AF0(CREATING_SURFACE_63D558, hr);
            d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
            d3d_PrimarySurface_73A514 = NULL;
            goto LABEL_60;
        }
        hr = dd_Clipper_dev->lpVtbl->SetHWnd(dd_Clipper_dev, 0, app_Instance_796620.handle);
        if ( !hr )
            hr = d3d_PrimarySurface_73A514->lpVtbl->SetClipper(d3d_PrimarySurface_73A514,
                                                              dd_Clipper_dev);
        if ( hr )
        {
            d3d_LogError_577AF0(CREATING_SURFACE_63D558, hr);
            dd_Clipper_dev->lpVtbl->Release(dd_Clipper_dev);
            dd_Clipper_dev = NULL;
            d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
            d3d_PrimarySurface_73A514 = NULL;
            goto LABEL_60;
        }
        /* Offscreen back buffer usable as a 3D render target; plain
         * offscreen if the driver rejects DDSCAPS_3DDEVICE. */
        memset(&surfaceDesc, 0, sizeof(surfaceDesc));
        surfaceDesc.dwSize         = sizeof(DDSURFACEDESC2);
        surfaceDesc.dwFlags        = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
        surfaceDesc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE;
        surfaceDesc.dwWidth        = (DWORD)width;
        /* Whole composed frame (bands included): the fullscreen path sets
         * the display mode to d3d_TotalHeight_73A504 lines and the Z buffer
         * below is created at that height, so the back surface must match
         * or AddAttachedSurface fails with DDERR_CANNOTATTACHSURFACE. */
        surfaceDesc.dwHeight       = (DWORD)(int)d3d_TotalHeight_73A504;
        hr = d3d_DirectDraw4_72B588->lpVtbl->CreateSurface(
                d3d_DirectDraw4_72B588, &surfaceDesc, &d3d_BackSurface_73A518, NULL);
        if ( hr )
        {
            surfaceDesc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
            hr = d3d_DirectDraw4_72B588->lpVtbl->CreateSurface(
                    d3d_DirectDraw4_72B588, &surfaceDesc, &d3d_BackSurface_73A518, NULL);
            if ( hr )
            {
                d3d_LogError_577AF0(CREATING_SURFACE_63D558, hr);
                dd_Clipper_dev->lpVtbl->Release(dd_Clipper_dev);
                dd_Clipper_dev = NULL;
                d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
                d3d_PrimarySurface_73A514 = NULL;
                goto LABEL_60;
            }
        }
        goto windowed_query_d3d;
    }

    /* Port change: 32 bits first, the requested depth (the game asks for 16) only when they are refused. Windows may
     * refuse 16 bits, and it takes seconds for the answer. */
    {
        DWORD bppTry[2];
        int   tryCount = 0;
        int   tryIndex;

        bppTry[tryCount++] = 32;
        if ( (uint8_t)bpp != 32 )
            bppTry[tryCount++] = (uint8_t)bpp;
        hrSetMode = E_NOTIMPL;
        for ( tryIndex = 0; tryIndex < tryCount; ++tryIndex )
        {
            hrSetMode = d3d_DirectDraw4_72B588->lpVtbl->SetDisplayMode(
                            d3d_DirectDraw4_72B588,
                            (DWORD)(int)width,
                            (DWORD)(int)d3d_TotalHeight_73A504,
                            bppTry[tryIndex],
                            0,
                            0);
            if ( !hrSetMode )
            {
                d3d_CurrentBpp_73A506 = (uint8_t)bppTry[tryIndex];
                break;
            }
        }
    }
    if ( hrSetMode )
    {
        d3d_LogError_577AF0(CHANGING_RESOLUTION_63D544, hrSetMode);
        goto LABEL_60;
    }
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize            = 124;
    surfaceDesc.dwFlags           = 0x21;     /* DDSD_CAPS | DDSD_BACKBUFFERCOUNT */
    surfaceDesc.ddsCaps.dwCaps    = 0x6218;   /* COMPLEX | FLIP | PRIMARYSURFACE | 3DDEVICE | VIDEOMEMORY */
    surfaceDesc.dwBackBufferCount = 1;
    hrPrimary = d3d_DirectDraw4_72B588->lpVtbl->CreateSurface(
                    d3d_DirectDraw4_72B588, &surfaceDesc, &d3d_PrimarySurface_73A514, 0);
    if ( hrPrimary )
    {
        d3d_LogError_577AF0(CREATING_SURFACE_63D558, hrPrimary);
        d3d_DirectDraw4_72B588->lpVtbl->RestoreDisplayMode(d3d_DirectDraw4_72B588);
        goto LABEL_60;
    }
windowed_query_d3d:
    hrQueryD3D = d3d_DirectDraw4_72B588->lpVtbl->QueryInterface(
                     d3d_DirectDraw4_72B588, &IID_IDirect3D3, (LPVOID *)&d3d_Direct3D_73A520);
    if ( hrQueryD3D )
    {
        d3d_LogError_577AF0(QUERYING_INTERFACE_63D56C, hrQueryD3D);
        d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
        d3d_DirectDraw4_72B588->lpVtbl->RestoreDisplayMode(d3d_DirectDraw4_72B588);
        goto LABEL_60;
    }
    /* Not in the original: the windowed back surface is standalone, not attached. */
    if ( !d3d_WindowedMode_dev )
    {
        backBufferCaps.dwCaps = 0x2004;   /* DDSCAPS_BACKBUFFER | DDSCAPS_3DDEVICE */
        memset(&backBufferCaps.dwCaps2, 0, 12);
        hrBackBuffer = d3d_PrimarySurface_73A514->lpVtbl->GetAttachedSurface(
                           d3d_PrimarySurface_73A514, &backBufferCaps, &d3d_BackSurface_73A518);
        if ( hrBackBuffer )
        {
            failHr   = hrBackBuffer;
            failStep = GETTING_BACKBUFFER_SURFACE_63D580;
            goto LABEL_55;
        }
    }
    /* Probe: temporary HAL device on the primary surface to read the
     * raster caps. */
    d3d_NeedsZBuffer_73A510 = 1;
    hrProbeDevice = d3d_Direct3D_73A520->lpVtbl->CreateDevice(
                        d3d_Direct3D_73A520, &IID_IDirect3DHALDevice,
                        d3d_PrimarySurface_73A514, &d3d_D3DDevice_73A524, 0);
    if ( hrProbeDevice )
    {
        d3d_LogError_577AF0(TEMPORARELY_CREATING_D3D_DEVICE_63D6A8, hrProbeDevice);
    }
    else
    {
        d3d_HalDevCaps_73A528.dwSize = 252;
        d3d_HelDevCaps_73A624.dwSize = 252;
        hrProbeCaps = d3d_D3DDevice_73A524->lpVtbl->GetCaps(
                          d3d_D3DDevice_73A524, &d3d_HalDevCaps_73A528, &d3d_HelDevCaps_73A624);
        if ( hrProbeCaps )
            d3d_LogError_577AF0(TEMPORARELY_GETTING_DEVICE_CAPABILITIES_63D6C8, hrProbeCaps);
        else
            /* D3DPRASTERCAPS_ZBUFFERLESSHSR (0x8000) -> no Z buffer needed. */
            d3d_NeedsZBuffer_73A510 =
                (d3d_HalDevCaps_73A528.dpcTriCaps.dwRasterCaps & 0x8000) == 0;
        d3d_D3DDevice_73A524->lpVtbl->Release(d3d_D3DDevice_73A524);
    }
    if ( !d3d_NeedsZBuffer_73A510 )
    {
        d3d_ZBufferSurface_73A51C = 0;
        app_LogMessage_587A10(NOTE_DEVICE_SUPPORTS_ZBUFFER_LESS_HIDDEN_SURFACE_REMOVAL_63D61C);
        goto LABEL_31;
    }
    if ( d3d_DeviceIdentifier_72B5A0.dwVendorId == 0x10DE
      && (d3d_DeviceIdentifier_72B5A0.dwDeviceId == 0x20
       || d3d_DeviceIdentifier_72B5A0.dwDeviceId == 0x28
       || d3d_DeviceIdentifier_72B5A0.dwDeviceId == 0x2C) )
    {
        /* NVIDIA TNT / TNT2 / Vanta: the Z depth must equal the colour depth. */
        d3d_RenderFlags_73A724 |= 0x80u;
    }
    /* The callback copies the chosen Z format into surfaceDesc.ddpfPixelFormat. */
    d3d_ZBufferBitDepth_73A508 = 0;
    hrEnumZ = d3d_Direct3D_73A520->lpVtbl->EnumZBufferFormats(
                  d3d_Direct3D_73A520, &IID_IDirect3DHALDevice,
                  (LPD3DENUMPIXELFORMATSCALLBACK)d3d_EnumZBufferCallback_57C120,
                  &surfaceDesc.ddpfPixelFormat);
    if ( hrEnumZ )
    {
        failHr   = hrEnumZ;
        failStep = ENUMERATING_ZBUFFER_FORMATS_63D658;
        goto LABEL_55;
    }
    if ( !d3d_ZBufferBitDepth_73A508 )
    {
LABEL_56:
        d3d_Direct3D_73A520->lpVtbl->Release(d3d_Direct3D_73A520);
        d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
        d3d_DirectDraw4_72B588->lpVtbl->RestoreDisplayMode(d3d_DirectDraw4_72B588);
        goto LABEL_60;
    }
    /* Descriptor not cleared: DDSD_CAPS | HEIGHT | WIDTH | PIXELFORMAT,
     * caps 0x26000 = ZBUFFER | VIDEOMEMORY | 3DDEVICE. */
    surfaceDesc.dwHeight       = (DWORD)(int)d3d_TotalHeight_73A504;
    surfaceDesc.dwWidth        = (DWORD)(int)d3d_CurrentWidth_73A500;
    surfaceDesc.dwSize         = 124;
    surfaceDesc.dwFlags        = 0x1007;
    surfaceDesc.ddsCaps.dwCaps = 0x26000;
    hrZSurface = d3d_DirectDraw4_72B588->lpVtbl->CreateSurface(
                     d3d_DirectDraw4_72B588, &surfaceDesc, &d3d_ZBufferSurface_73A51C, 0);
    if ( hrZSurface )
    {
        failHr   = hrZSurface;
        failStep = CREATING_ZBUFFER_SURFACE_63D678;
LABEL_55:
        d3d_LogError_577AF0(failStep, failHr);
        goto LABEL_56;
    }
    /* AddAttachedSurface through the primary's vtable with This = back surface. */
    hrAttachZ = d3d_PrimarySurface_73A514->lpVtbl->AddAttachedSurface(d3d_BackSurface_73A518,
                                                                     d3d_ZBufferSurface_73A51C);
    if ( hrAttachZ )
    {
        d3d_LogError_577AF0(ATTACHING_Z_BUFFER_63D694, hrAttachZ);
        d3d_ZBufferSurface_73A51C->lpVtbl->Release(d3d_ZBufferSurface_73A51C);
        d3d_Direct3D_73A520->lpVtbl->Release(d3d_Direct3D_73A520);
        d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
        d3d_DirectDraw4_72B588->lpVtbl->RestoreDisplayMode(d3d_DirectDraw4_72B588);
LABEL_60:
        app_LogMessage_587A10(D3D_COULD_NOT_BEINITIALIZED_DUE_TO_AN_ERROR_63D510);
        return 0;
    }
LABEL_31:
    hrDevice = d3d_Direct3D_73A520->lpVtbl->CreateDevice(
                   d3d_Direct3D_73A520, &IID_IDirect3DHALDevice,
                   d3d_BackSurface_73A518, &d3d_D3DDevice_73A524, 0);
    if ( hrDevice )
    {
        failHr   = hrDevice;
        failStep = CREATING_DEVICE_63D59C;
        goto LABEL_55;
    }
    d3d_HalDevCaps_73A528.dwSize = 252;
    d3d_HelDevCaps_73A624.dwSize = 252;
    hrDeviceCaps = d3d_D3DDevice_73A524->lpVtbl->GetCaps(
                       d3d_D3DDevice_73A524, &d3d_HalDevCaps_73A528, &d3d_HelDevCaps_73A624);
    if ( hrDeviceCaps )
    {
        failHr   = hrDeviceCaps;
        failStep = GETTING_FINAL_DEVICE_CAPABILITIES_63D5AC;
        goto LABEL_55;
    }
    hrViewport = d3d_Direct3D_73A520->lpVtbl->CreateViewport(d3d_Direct3D_73A520,
                                                             &d3d_Viewport_73A720, 0);
    if ( hrViewport )
    {
        failHr   = hrViewport;
        failStep = CREATING_VIEWPORT_63D5D0;
        goto LABEL_55;
    }
    hrAddViewport = d3d_D3DDevice_73A524->lpVtbl->AddViewport(d3d_D3DDevice_73A524,
                                                              d3d_Viewport_73A720);
    if ( hrAddViewport )
    {
        failHr   = hrAddViewport;
        failStep = ADDING_VIEWPORT_TO_DEVICE_63D5E4;
        goto LABEL_55;
    }
    hrSetViewport = d3d_D3DDevice_73A524->lpVtbl->SetCurrentViewport(d3d_D3DDevice_73A524,
                                                                     d3d_Viewport_73A720);
    if ( hrSetViewport )
    {
        failHr   = hrSetViewport;
        failStep = SETTING_CURRENT_VIEWPORT_63D600;
        goto LABEL_55;
    }
    d3d_UseFakeBlend_73A785 = 0;
    d3d_InvertAlpha_73A784  = 0;
    if ( (d3d_HalDevCaps_73A528.dpcTriCaps.dwSrcBlendCaps & 0x10) != 0
      && (d3d_HalDevCaps_73A528.dpcTriCaps.dwDestBlendCaps & 0x20) != 0 )
    {
        d3d_InvertAlpha_73A784 = 0;
    }
    else if ( (d3d_HalDevCaps_73A528.dpcTriCaps.dwSrcBlendCaps & 0x20) != 0
           && (d3d_HalDevCaps_73A528.dpcTriCaps.dwDestBlendCaps & 0x10) != 0 )
    {
        d3d_InvertAlpha_73A784 = 1;
    }
    else if ( (d3d_HalDevCaps_73A528.dpcTriCaps.dwSrcBlendCaps & 0x1800) != 0 )
    {
        d3d_InvertAlpha_73A784  = 1;
        d3d_UseFakeBlend_73A785 = 1;
    }
    /* Always set on success: d3d_SetFogState_57B7D0 uses the per-vertex fog. */
    d3d_UseVertexFog_73A787 = 1;
    if ( d3d_HalDevCaps_73A528.dpcTriCaps.dwAlphaCmpCaps == 128
      || d3d_HalDevCaps_73A528.dpcTriCaps.dwAlphaCmpCaps == 1
      || (d3d_AlphaTestSupported_73A786 = 1, !d3d_HalDevCaps_73A528.dpcTriCaps.dwAlphaCmpCaps) )
    {
        d3d_AlphaTestSupported_73A786 = 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  d3d_EnumZBufferCallback_57C120                                     */
/* ------------------------------------------------------------------ */

/** @brief IDirect3D3::EnumZBufferFormats callback: keeps the deepest Z-buffer format (with the NVIDIA
 *  depth-match rule). */
HRESULT __stdcall d3d_EnumZBufferCallback_57C120(DDPIXELFORMAT *pixelFormat,
                                                 DDPIXELFORMAT *bestFormat)
{
    DWORD zDepth;

    if ( (pixelFormat->dwFlags & DDPF_ZBUFFER) != 0 )
    {
        zDepth = pixelFormat->dwZBufferBitDepth;
        if ( d3d_ZBufferBitDepth_73A508 < zDepth
          && ((d3d_RenderFlags_73A724 & 0x80u) == 0 || d3d_CurrentBpp_73A506 == zDepth) )
        {
            d3d_ZBufferBitDepth_73A508 = pixelFormat->dwZBufferBitDepth;
            memcpy(bestFormat, pixelFormat, sizeof(DDPIXELFORMAT));
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  d3d_ReleaseDeviceObjects_57C170                                    */
/* ------------------------------------------------------------------ */

/** @brief Releases the viewport, the D3D device, IDirect3D3 and the primary surface, in that order. */
void __cdecl d3d_ReleaseDeviceObjects_57C170(void)
{
    d3d_Viewport_73A720->lpVtbl->Release(d3d_Viewport_73A720);
    d3d_D3DDevice_73A524->lpVtbl->Release(d3d_D3DDevice_73A524);
    d3d_Direct3D_73A520->lpVtbl->Release(d3d_Direct3D_73A520);
    /* Not in the original: windowed mode -- release the clipper and the standalone
     * offscreen back surface (not part of a flipping chain). */
    if ( dd_Clipper_dev )
    {
        dd_Clipper_dev->lpVtbl->Release(dd_Clipper_dev);
        dd_Clipper_dev = NULL;
    }
    if ( d3d_WindowedMode_dev && d3d_BackSurface_73A518 )
    {
        d3d_BackSurface_73A518->lpVtbl->Release(d3d_BackSurface_73A518);
        d3d_BackSurface_73A518 = NULL;
    }
    d3d_PrimarySurface_73A514->lpVtbl->Release(d3d_PrimarySurface_73A514);
}

/* ------------------------------------------------------------------ */
/*  d3d_InitRenderer_57C1A0                                            */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of hal_InitRenderer_56EB10: allocates the work buffers and sets the first
 *  display mode. */
bool __fastcall d3d_InitRenderer_57C1A0(int16_t width, int16_t height,
                                        int16_t bpp,
                                        int16_t backHeight,
                                        int16_t extraHeight,
                                        char flags,
                                        int boardIndex)
{
    (void)boardIndex;

    d3d_ClipVertexBuf_73A728 = (struct d3d_clip_vertex *)gsys_Malloc_5846F0(0x28000u, 128);
    if ( !d3d_ClipVertexBuf_73A728 )
        goto LABEL_8;
    d3d_ScreenVertexBuf_73A72C = (struct d3d_screen_vertex *)gsys_Malloc_5846F0(0x20000u, 128);
    if ( !d3d_ScreenVertexBuf_73A72C )
    {
        gsys_free_584960(d3d_ClipVertexBuf_73A728);
LABEL_8:
        app_LogMessage_587A10(FATAL_COULD_NOT_ALLOCATE_MEMORY_63D6F0);
        return 0;
    }
    if ( !hal_AllocHeightmapBuffers_583880() )
    {
        app_LogMessage_587A10(FATAL_COULD_NOT_INITIALIZE_HEIGHTMAP_SUBSYSTEM_63D714);
        return 0;
    }
    /* Forces d3d_SetDisplayMode_57BBF0 past its unchanged-mode early-out. */
    d3d_CurrentWidth_73A500 = -1;
    return d3d_SetDisplayMode_57BBF0(width, height, bpp, backHeight, extraHeight, flags) != 0;
}

/* ------------------------------------------------------------------ */
/*  d3d_ShutdownRenderer_57C240                                        */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of the HAL renderer shutdown: releases the D3D object chain, restores the
 *  desktop display mode and frees the renderer work buffers. */
void __cdecl d3d_ShutdownRenderer_57C240(void)
{
    d3d_ReleaseDeviceObjects_57C170();
    d3d_DirectDraw4_72B588->lpVtbl->RestoreDisplayMode(d3d_DirectDraw4_72B588);
    hal_FreeHeightmapBuffers_5838F0();
    gsys_free_584960(d3d_ClipVertexBuf_73A728);
    gsys_free_584960(d3d_ScreenVertexBuf_73A72C);
}

/* ------------------------------------------------------------------ */
/*  d3d_ReleaseDisplayMode_57C270                                      */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of hal_ReleaseDisplayMode_56EF00 (app deactivation):
 *  IDirectDraw4::RestoreDisplayMode, then SetCooperativeLevel(app_Instance_796620.handle, 0xC08 =
 *  DDSCL_NORMAL | DDSCL_MULTITHREADED | DDSCL_FPUSETUP). */
HRESULT __cdecl d3d_ReleaseDisplayMode_57C270(void)
{
    /* Not in the original: windowed mode never changes the display mode -- nothing
     * to release. */
    if ( d3d_WindowedMode_dev )
        return DD_OK;
    d3d_DirectDraw4_72B588->lpVtbl->RestoreDisplayMode(d3d_DirectDraw4_72B588);
    return d3d_DirectDraw4_72B588->lpVtbl->SetCooperativeLevel(
               d3d_DirectDraw4_72B588,
               app_Instance_796620.handle,
               DDSCL_NORMAL | DDSCL_MULTITHREADED | DDSCL_FPUSETUP);
}

/* ------------------------------------------------------------------ */
/*  d3d_RestoreDisplayMode_57C2A0                                      */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of hal_RestoreDisplayMode_56EF20 (app activation):
 *  SetCooperativeLevel(app_Instance_796620.handle, 0xC11 = DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE |
 *  DDSCL_MULTITHREADED | DDSCL_FPUSETUP), then. */
HRESULT __cdecl d3d_RestoreDisplayMode_57C2A0(void)
{
    /* Not in the original: windowed mode keeps the desktop mode -- nothing to restore. */
    if ( d3d_WindowedMode_dev )
        return DD_OK;
    d3d_DirectDraw4_72B588->lpVtbl->SetCooperativeLevel(
        d3d_DirectDraw4_72B588,
        app_Instance_796620.handle,
        DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE | DDSCL_MULTITHREADED | DDSCL_FPUSETUP);
    return d3d_DirectDraw4_72B588->lpVtbl->SetDisplayMode(
               d3d_DirectDraw4_72B588,
               (DWORD)(int)d3d_CurrentWidth_73A500,
               (DWORD)(int)d3d_TotalHeight_73A504,
               d3d_CurrentBpp_73A506,
               0,
               0);
}

/* ------------------------------------------------------------------ */
/*  d3d_SetGamma_57C2E0                                                */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of hal_SetGammaCorrection_56EAD0: builds a gamma ramp and applies it through
 *  IDirectDrawGammaControl. */
char __stdcall d3d_SetGamma_57C2E0(float gamma)
{
    char                     rampApplied;
    WORD                    *rampGreen;
    int                      remaining;
    double                   curve;
    WORD                     rampValue;
    int                      index;
    IDirectDrawGammaControl *gammaControl;
    float                    invGamma;
    DDGAMMARAMP              gammaRamp;

    rampApplied = 0;
    if ( (dd_HalCaps_72B9C8.dwCaps2 & 0x100000) != 0
      && !d3d_DirectDraw4_72B588->lpVtbl->QueryInterface(
              d3d_DirectDraw4_72B588,
              &IID_IDirectDrawGammaControl,
              (LPVOID *)&gammaControl) )
    {
        index     = 0;
        rampGreen = gammaRamp.green;
        remaining = 256;
        invGamma  = 1.0f / gamma;
        do
        {
            /* fild i, fmul m32 1/255, pow; * 255.0 (m64), _ftol truncation. */
            curve     = pow((double)((float)index * 0.0039215689f), (double)invGamma);
            rampValue = (WORD)(int64_t)(curve * 255.0);
            rampGreen[256] = rampValue;   /* blue[i] */
            *rampGreen     = rampValue;   /* green[i] */
            *(rampGreen - 256) = rampValue; /* red[i] */
            ++rampGreen;
            --remaining;
            ++index;
        }
        while ( remaining );
        if ( !gammaControl->lpVtbl->SetGammaRamp(gammaControl, 0, &gammaRamp) )
            rampApplied = 1;
        gammaControl->lpVtbl->Release(gammaControl);
    }
    return rampApplied;
}

/* ------------------------------------------------------------------ */
/*  d3d_LockSurface_57C3B0                                             */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of hal_LockSurface_56EF80: locks the front or back surface and describes it
 *  in a hal_lock_info. */
char __fastcall d3d_LockSurface_57C3B0(uint8_t useBackBuffer,
                                       struct hal_lock_info *lockInfo)
{
    IDirectDrawSurface4 *ddSurface;
    uint8_t              bitsPerPixel;
    DWORD                rMask;
    DDSURFACEDESC2       surfaceDesc;

    ddSurface = d3d_PrimarySurface_73A514;
    if ( useBackBuffer )
        ddSurface = d3d_BackSurface_73A518;
    /* Not in the original: windowed mode -- the visible frame is the offscreen back
     * surface (Blt'ed to the window by the flip), so a primary request is
     * redirected to it; displayMode then unlocks the same surface. */
    if ( d3d_WindowedMode_dev && d3d_BackSurface_73A518 )
    {
        ddSurface     = d3d_BackSurface_73A518;
        useBackBuffer = 1;
    }
    surfaceDesc.dwSize = 124;
    if ( ddSurface->lpVtbl->Lock(ddSurface, 0, &surfaceDesc, DDLOCK_WAIT, 0) )
        return 0;
    bitsPerPixel           = (uint8_t)surfaceDesc.ddpfPixelFormat.dwRGBBitCount;
    lockInfo->width        = (uint16_t)hal_DisplayState_7907E0.width;
    rMask                  = surfaceDesc.ddpfPixelFormat.dwRBitMask;
    lockInfo->height       = (uint16_t)hal_DisplayState_7907E0.height;
    lockInfo->bitsPerPixel = bitsPerPixel;
    lockInfo->formatFlags  = 4;
    d3d_ExtractBitInfo_573010(&lockInfo->rShift, &lockInfo->rBits, rMask);
    d3d_ExtractBitInfo_573010(&lockInfo->gShift, &lockInfo->gBits,
                              surfaceDesc.ddpfPixelFormat.dwGBitMask);
    d3d_ExtractBitInfo_573010(&lockInfo->bShift, &lockInfo->bBits,
                              surfaceDesc.ddpfPixelFormat.dwBBitMask);
    if ( (surfaceDesc.ddpfPixelFormat.dwFlags & DDPF_ALPHAPIXELS) != 0 )
    {
        d3d_ExtractBitInfo_573010(&lockInfo->aShift, &lockInfo->aBits,
                                  surfaceDesc.ddpfPixelFormat.dwRGBAlphaBitMask);
    }
    else
    {
        lockInfo->aBits  = 0;
        lockInfo->aShift = 0;
    }
    /* Any DDSD flag other than CAPS / 0x10 / 0x200 / 0x400 is taken as
     * 'lPitch valid'. */
    if ( (surfaceDesc.dwFlags & 0x1FF9EE) != 0 )
        lockInfo->stride = (int)surfaceDesc.lPitch;
    else
        lockInfo->stride = lockInfo->bitsPerPixel * lockInfo->width / 8;
    lockInfo->pixels = surfaceDesc.lpSurface;
    d3d_DDState_6D26E8.displayMode = useBackBuffer;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  d3d_UnlockSurface_57C4B0                                           */
/* ------------------------------------------------------------------ */

/** @brief Direct3D backend of the HAL surface unlock: unlocks the surface that d3d_LockSurface_57C3B0
 *  locked. */
bool __cdecl d3d_UnlockSurface_57C4B0(void)
{
    IDirectDrawSurface4 *surface;

    surface = d3d_PrimarySurface_73A514;
    if ( d3d_DDState_6D26E8.displayMode )
        surface = d3d_BackSurface_73A518;
    return surface->lpVtbl->Unlock(surface, 0) == 0;
}
