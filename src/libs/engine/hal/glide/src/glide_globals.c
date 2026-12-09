/**
 * @file glide_globals.c
 * @brief glide.lib-owned data: LOD / aspect lookup tables, the display-mode
 *        table, the frustum-clip rodata constants, the renderer + TMU-allocator
 *        state, the texture / palette catalogs, and the reconstructed glide2x
 *        export-name / log-message string pool.
 *
 * Faithful 1:1 port of the Glide.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Hal\Glide.c). Scalar rodata constants are
 * decoded from the shipped EXE .rdata by their IEEE-754 bit pattern; the clip
 * plane-mask order and the log / proc-name string contents are reconstructed
 * from the sibling d3d backend and the symbol names (exact bytes noted where
 * the export image rendered them lossily).
 */

#include "internal/glide_internal.h"

/* ================================================================== */
/*  rodata LOD / aspect lookup tables + display-mode table            */
/* ================================================================== */

const GrLOD_t glide_LargeLodLUT_63B208[1] = { 8 };
const GrLOD_t glide_SmallLodLUT_63B20C[11] = { 7, 6, 5, 4, 3, 2, 1, 0, 0, 1, 2 };
const GrAspectRatio_t glide_AspectLUT_63B238[4] = { 3, 4, 5, 6 };

struct glide_mode_entry glide_ModeTable_63B3B8[17] =
{
    { 0, 0, 13107520 },
    { 1, 0, 15728960 },
    { 2, 0, 16777616 },
    { 3, 0, 25166336 },
    { 4, 0, 13107840 },
    { 5, 0, 22938240 },
    { 6, 0, 26215040 },
    { 7, 0, 31457920 },
    { 8, 0, 39322400 },
    { 9, 0, 47186880 },
    { 10, 0, 31458136 },
    { 11, 0, 16777728 },
    { 12, 0, 50332672 },
    { 13, 0, 67110144 },
    { 14, 0, 78644800 },
    { 15, 0, 19661200 },
    { 0, 0, 0 }
};

/* ================================================================== */
/*  rodata scalar constants (0x63B3A0..0x63B3B0)                       */
/* ================================================================== */

/* 0x3F800000 == 1.0f. Compared as int against packed w-bits and also
   reinterpreted as float (perspective-divide numerator). */
const int   glide_ClipWConst_63B3A0 = 0x3F800000;
/* 0x437F0000 == 255.0f. Written as the far-plane fog factor. */
const float glide_FogMaxValue_63B3A4 = 255.0f;
/* 0x49400000 == 786432.0f. The +786432 / -786432 subpixel-snap magic. */
const float glide_SnapMagic_63B3A8 = 786432.0f;
/* 0x3B800000 == 0.00390625f == 1/256. int16-vertex dequant scale. */
const float glide_Int16Scale_63B3AC = 0.00390625f;
/* Plane-mask order: BEHIND, RIGHT, LEFT, TOP, BOTTOM, FAR, 0, 0.
   Reconstructed from ProjectVertex outcode bits + the sibling d3d table. */
const uint8_t glide_ClipPlaneMasks_63B3B0[8] =
{
    0x20, 0x02, 0x04, 0x08, 0x10, 0x01, 0x00, 0x00
};

/* ================================================================== */
/*  transform / clip / sort state (0x6D0640..0x6D06F8)                 */
/* ================================================================== */

/* Reserved view-projection pointer; unreferenced by code (binary image
   0xFFFFFFFF). */
math_matrix4x4 *glide_ViewProjMatrix_6D0640 = NULL;
/* Active view-projection matrix pointer (decompiler `src`); set by command 6,
   consumed by command 5. */
math_matrix4x4 *glide_CurrentVPMatrix_6D0650 = NULL;

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */
int16_t glide_TriSortHead_6D0654   = 0;
int16_t glide_TriSortCursor_6D0656 = 0;
int16_t glide_TriSortCount_6D0658  = 0;
int16_t glide_TriSortTail_6D065A   = 0;

math_matrix4x4 glide_WorldViewProjMatrix_6D0660;

int glide_TriSortFlags_6D06A0 = 0;

/* Clip-index ping-pong buffer A. The decompiler split the head into glide_ClipIdx0/1/2;
   they + glide_ClipIdxTail form one contiguous -1-terminated int list walked
   by ClipTriangle (declared in source order so the layout is guaranteed). */
int glide_ClipIdx0_6D06A4     = 0;
int glide_ClipIdx1_6D06A8     = 0;
int glide_ClipIdx2_6D06AC     = 0;
int glide_ClipIdxTail_6D06B0[7] = { 0 };
int glide_ClipIdxAlt_6D06CC[11] = { 0 };

struct hal_tri_sort_entry glide_TriSortList_6D06F8[128];

/* ================================================================== */
/*  device / lock state (0x6D12F8..0x6D1514)                           */
/* ================================================================== */

char glide_LockedBuffer_6D12F8;
struct hal_resolution glide_unk_6D12FA[9];
struct glide_api glide_api_6D1330;
char glide_Initialized_6D1514;

HMODULE glide_hModule;

/* ================================================================== */
/*  renderer state (0x72DFA4..0x72E0E1)                                */
/* ================================================================== */

int glide_FrameCounter_72DFA4;
/** [0] = TMU count, [1] = textures need a restore (0x72DFC0). */
uint8_t glide_TextureFlags_72DFC0[4];
int glide_TMUMinAddress_72DFC4[2];
int glide_TMUMaxAddress_72DFCC[2];
GrHwConfiguration glide_HwConfig_72DFE0;
int glide_RenderFlags_72E074;
int16_t glide_BackHeight_72E078;
int16_t glide_ExtraHeight_72E07A;
int glide_dword_72E07C;
uint8_t glide_SelectedBoard_72E080;
float glide_WBias_72E084;
int glide_NearClip_72E088;
int glide_FarClip_72E08C;
float glide_ClipScale_72E090;
float glide_ClipScaleInv_72E094;
float glide_FogStart_72E098;
float glide_FogEnd_72E09C;
float glide_FogStartConverted_72E0A0;
float glide_FogEndConverted_72E0A4;
float glide_FogDensityScale_72E0A8;
int glide_VertexCount_72E0AC;
int glide_BillboardX_72E0B0;
int glide_BillboardY_72E0B4;
float glide_BillboardSnapX_72E0B8;
float glide_BillboardSnapY_72E0BC;
float glide_BillboardHalfW_72E0C0;
float glide_BillboardHalfH_72E0C4;
void *glide_ClipVertexBuf_72E0CC;
struct glide_screen_vertex *glide_ScreenVertexBuf_72E0D0;
struct glide_texture *glide_CurrentTexture_72E0D4;
int glide_TexFlags_72E0D8;
int glide_CurrentMaterial_72E0DC;
char glide_LightingEnabled_72E0E0;
char glide_byte_72E0E1;
struct glide_tmu_block *glide_AllocListHead_72E4E8[2];
struct glide_tmu_block *glide_FreeListHead_72E4F0[2];
struct glide_palette_slot glide_PaletteSlots_72E500[2048];
struct glide_texture *glide_Textures_732500[2048];
int glide_dword_73FFEC;

/* ================================================================== */
/*  reconstructed log / status message strings                        */
/* ================================================================== */

const char GLIDE_DOES_NOT_SUPPORT_SELECTED_RESOLUTION_63B440[] =
    "Glide does not support selected resolution!";
const char COULD_NOT_OPEN_DISPLAY_DRIVER_DOES_NOT_SUPPORT_SELECTED_RESOLUTION_63B470[] =
    "Could not open display, driver does not support selected resolution!";
const char GLIDE2X_DLL_63B4BC[] = "glide2x.dll";
const char FX_GLIDE_NO_SPLASH_EQ_ONE_63B540[] = "FX_GLIDE_NO_SPLASH=1";
const char FX_GLIDE_NO_SPLASH_63B558[]        = "FX_GLIDE_NO_SPLASH";
const char FX_GLIDE_NO_SPLASH_EQ_63C1B4[]     = "FX_GLIDE_NO_SPLASH=";
const char FATAL_COULD_NOT_FIND_GLIDE2X_DLL_63BFF4[] =
    "FATAL: Could not find glide2x.dll!";
const char FATAL_COULD_NOT_LOAD_GLIDE2X_DLL_OR_FIND_ALL_NECCESSARY_FUNCTIONS_63C018[] =
    "FATAL: Could not load glide2x.dll or find all neccessary functions!";
const char FATAL_COULD_NOT_DETECT_ANY_GLIDE_COMPATIBLE_GFX_CARDS_63C05C[] =
    "FATAL: Could not detect any Glide compatible gfx cards!";
const char FATAL_SETUP_CODE_SELECTED_NON_EXISTANT_GLIDE_COMPATIBLE_GFX_CARD_63C094[] =
    "FATAL: Setup code selected non existant Glide compatible gfx card!";
const char FATAL_GLIDE_LAYER_CANNOT_ALLOCATE_MEMORY_63C0D8[] =
    "FATAL: Glide layer cannot allocate memory!";
const char FATAL_HEIGHTMAP_SUBSYSTEM_COULD_NOT_BE_INITIALIZED__63C104[] =
    "FATAL: Heightmap subsystem could not be initialized!";
const char FATAL_GLIDE_LAYER_COULD_NOT_GET_HARDWARE_INFORMATION_FROM_DRIVER_63C13C[] =
    "FATAL: Glide layer could not get hardware information from driver!";
const char GLIDE_SUBSYSTEM_OK_63C180[]        = "Glide subsystem ok.";
const char GLIDE_LIBRARY_IS_INITIALIZED_63C194[] = "Glide library is initialized...";

/* ================================================================== */
/*  glide2x.dll export-name strings (stdcall decorated)               */
/* ================================================================== */

#define GLIDE_PROCNAME(sym, name) const char sym[] = name;
#include "internal/glide_procnames.inc"
#undef GLIDE_PROCNAME
