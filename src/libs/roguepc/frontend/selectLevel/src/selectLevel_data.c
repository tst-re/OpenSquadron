/**
 * @file selectLevel_data.c
 * @brief Module-owned globals for the mission-select frontend screen.
 *
 * The initialized tables (colors, per-craft scale, craft-icon layout,
 * the live glyph-cue voice id) live in .rdata / .data; every other global
 * is BSS (zero-initialized) in the original binary and is left without an
 * explicit initializer here.
 *
 * Original source: D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c
 */

#include "internal/selectLevel_internal.h"

/* ----- .data / .rdata (real initial values) ----------------------- */

struct hal_color_rgba selectLevel_TitleShadowColor_5F24D0 = { 225u, 175u, 0u, 255u };
struct hal_color_rgba selectLevel_ForegroundColor_5F24D4 = { 215u, 216u, 215u, 255u };
struct hal_color_rgba selectLevel_ColorEnabled_5F24D8   = { 145u, 255u, 145u, 0u };
struct hal_color_rgba selectLevel_ColorDisabled_5F24DC  = { 255u, 110u, 110u, 0u };
unsigned int          selectLevel_GlyphCueVoice_5F24E0  = 4294967295u;

float selectLevel_ShipScaleX_5F24E8[10] =
{
    1.0f, 1.0f, 0.89999998f, 1.1f, 0.89999998f, 1.1f, 0.89999998f, 1.0f, 1.0f, 0.0f
};

float selectLevel_ShipScaleY_5F2510[10] =
{
    1.0f, 1.0f, 0.89999998f, 0.89999998f, 0.89999998f, 1.1f, 0.69999999f, 0.89999998f, 1.0f, 0.0f
};

/* Craft-icon slot offsets: [craftCount - 1][slot] (1..8 craft, 8 slots). */
math_point16 selectLevel_CraftIconLayout_5F2538[8][8] =
{
    { { 0, -16 },   { 0, 0 },     { 0, 0 },     { 0, 0 },
      { 0, 0 },     { 0, 0 },     { 0, 0 },     { 0, 0 } },
    { { 0, -64 },   { 0, 64 },    { 0, 0 },     { 0, 0 },
      { 0, 0 },     { 0, 0 },     { 0, 0 },     { 0, 0 } },
    { { 0, -64 },   { -64, 64 },  { 64, 64 },   { 0, 0 },
      { 0, 0 },     { 0, 0 },     { 0, 0 },     { 0, 0 } },
    { { -64, -64 }, { 64, -64 },  { -64, 64 },  { 64, 64 },
      { 0, 0 },     { 0, 0 },     { 0, 0 },     { 0, 0 } },
    { { -64, -64 }, { 64, -64 },  { -128, 64 }, { 0, 64 },
      { 128, 64 },  { 0, 0 },     { 0, 0 },     { 0, 0 } },
    { { -128, -64 },{ 0, -64 },   { 128, -64 }, { -128, 64 },
      { 0, 64 },    { 128, 64 },  { 0, 0 },     { 0, 0 } },
    { { -128, -64 },{ 0, -64 },   { 128, -64 }, { -192, 64 },
      { -64, 64 },  { 64, 64 },   { 192, 64 },  { 0, 0 } },
    { { -192, -64 },{ -64, -64 }, { 64, -64 },  { 192, -64 },
      { -192, 64 }, { -64, 64 },  { 64, 64 },   { 192, 64 } }
};

/* ----- .rdata string constants (assertion messages, model keys,
 *        craft names, format strings). Real values transcribed from the
 *        binary's raw .rdata bytes -- the pseudocode data export mangles
 *        several of these (path separators shown empty). ------------------ */

char CURR_LEVEL_NEQ_0XFF_5F2670[]        = "curr_level != 0xff";
char SELECT_LEVEL_C_5F2638[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char FRONTEND_BRIDGE_PATH_5F2684[]       = "frontend/bridge";
char BRIDGE_LEVEL_NEQ_NULL_5F26CC[]      = "bridge_level != NULL";
char SELECT_LEVEL_C_5F2694[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char BRIDGE_5F26E4[]                     = "+bridge";
char CONSOLE_5F26EC[]                    = "-console";
char STEPS_5F26F8[]                      = "-steps";
char LIGHTS_5F2700[]                     = "-lights";
char FRONTEND_BRIDGE_BRIDGE_PATH_5F2754[] = "frontend/bridge/bridge";
char LEVEL_OBJS_I_INST_NEQ_NULL_5F27A4[] = "level_objs[i].Inst != NULL";
char SELECT_LEVEL_C_5F276C[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char G_NEQ_NULL_5F27F8[]                 = "g != NULL";
char SELECT_LEVEL_C_5F27C0[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char FALSE_5F284C[]                      = "FALSE";
char SELECT_LEVEL_C_5F2814[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char XWING_5F285C[]                      = "xwing";
char YWING_5F286C[]                      = "ywing";
char AWING_5F287C[]                      = "awing";
char VWING_5F288C[]                      = "vwing";
char SPEEDER_5F289C[]                    = "speeder";
char FALCON_5F28AC[]                     = "falcon";
char INTERCEPTOR_5F28C0[]                = "interceptor";
char T16_5F28D0[]                        = "t16";
char XWING_5F28DC[]                      = "xwing";
char TMP_5F292C[]                        = "tmp";
char SELECT_LEVEL_C_5F28F4[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char SHIPIMAGES_I_NEQ_HAL_MATERR_5F2968[] = "ShipImages[i] != HAL_MATERR";
char SELECT_LEVEL_C_5F2930[]             = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c";
char XX_5F299C[]                         = "XX";
char XX_5F29A0[]                         = "XX";
char asc_5F29A4[]                        = "{";
char asc_5F29A8[]                        = "{";
char asc_5F29AC[]                        = "}";
char asc_5F29B0[]                        = "}";

/* ----- .bss (zero-initialized in the original binary) ------------- */

layers_pool             *selectLevel_LayerPool_6486D8;
float                    selectLevel_DioramaYaw_6486DC;
float                    selectLevel_SelectBlendRate_6486E0;
layer                   *selectLevel_BackdropLayerPtr_6486E4;
hal_light_node           selectLevel_LightList_6486E8[4];
float                    selectLevel_SceneAnimT_648848;
int                      selectLevel_ResultCode_64884C;
uint8_t                  selectLevel_DescShown_648850;
font_instance           *selectLevel_FontInstance_648854;
selectLevel_SceneElement selectLevel_SceneElements_648858[7];
int                      selectLevel_dword_648E94;
layer                   *selectLevel_BackdropLayer_648E98;
layer                    selectLevel_ShipLayers_648EA0[9];
uint8_t                  selectLevel_LevelIndex_649050;
uint8_t                  selectLevel_RepromptFlag_649054;
float                    selectLevel_CamSwayAmp_649058;
struct backdrop         *selectLevel_Backdrop_64905C;
int                      selectLevel_MusicVoice_649060;
uint8_t                  selectLevel_DioramaActive_649064;
uint8_t                  selectLevel_PadId_649068;
float                    selectLevel_DeltaTime_64906C;
float                    selectLevel_PreviewReplayTimer_649070;
uint16_t                 selectLevel_ShipImages_649078[9];
char                     selectLevel_FileName_649090[40];
uint8_t                  selectLevel_byte_6490B8;
uint8_t                  selectLevel_CurrLevel_6490BC;
l3d_LevelData           *selectLevel_BridgeLevel_6490C0;
layer                    selectLevel_BackdropLayerCopy_6490C8;
float                    selectLevel_CamOffsetY_6490F8;
float                    selectLevel_DioramaSlideX_6490FC;
math_point16             selectLevel_CraftIconPos_649100[9];
unsigned int             selectLevel_SongPage_649124;
font_glyph_layer        *selectLevel_PromptGlyph_649128;
hal_scene_view           selectLevel_halSceneView_649130;
float                    selectLevel_CamOffsetZ_64918C;
uint8_t                  selectLevel_BackLatch_649190;
float                    selectLevel_SelectBlend_649194;
float                    selectLevel_FlickerTimer_649198;
font_instance           *selectLevel_TitleInstance_64919C;
uint8_t                  selectLevel_PreviewCueFired_6491A0;
int                      selectLevel_AvailableLevelsMask_6491A4;
uint8_t                  selectLevel_PrevLevel_6491A8;
uint8_t                  selectLevel_SkipBackdropLoad_6491AC;
float                    selectLevel_AnimClock_6491B0;
uint8_t                  selectLevel_Phase_6491B4;
float                    selectLevel_CamPitch_6491B8;
uint8_t                  selectLevel_State_6491BC;
speech_voice_queue      *selectLevel_Queue_6491C0;
float                    selectLevel_TransitionT_6491C4;
uint8_t                  selectLevel_GlyphPollActive_6491C8;
float                    selectLevel_ScrollAccum_6491CC;
float                    selectLevel_BackdropFade_6491D0;
uint8_t                  selectLevel_PendingScroll_6491D4;
uint8_t                  selectLevel_LaunchPending_6491D8;
float                    selectLevel_PhaseTimer_6491DC;
int8_t                   selectLevel_DescAnimPhase_6491E0;
selectLevel_Objects      selectLevel_LevelObjs_6491E8[4];
float                    selectLevel_TextAlpha_649268;
float                    selectLevel_GlyphTimer_64926C;
char                     selectLevel_EmptyStr0_649270[4];
char                     selectLevel_EmptyStr1_649274[4];

/* ----- struct-layout fidelity assertions -------------------------- */

_Static_assert(sizeof(struct hal_color_rgba)        ==   4, "hal_color_rgba must be 4 bytes");
_Static_assert(sizeof(math_point16)                 ==   4, "math_point16 must be 4 bytes");
_Static_assert(sizeof(layer_tile_offset)            ==   4, "layer_tile_offset must be 4 bytes");
_Static_assert(sizeof(layer)                        ==  48, "layer must be 0x30 bytes");
_Static_assert(sizeof(layers_pool)                  ==   8, "layers_pool must be 8 bytes");
_Static_assert(sizeof(hal_scene_node)               ==  76, "hal_scene_node must be 0x4C bytes");
_Static_assert(sizeof(hal_object)                   ==  68, "hal_object must be 0x44 bytes");
_Static_assert(sizeof(hal_scene_view)               ==  92, "hal_scene_view must be 0x5C bytes");
_Static_assert(sizeof(struct hob_face_chain_node)   ==  16, "hob_face_chain_node must be 0x10 bytes");
_Static_assert(sizeof(struct hob_face_header)       ==  12, "hob_face_header must be 0x0C bytes");
_Static_assert(sizeof(l3d_object)                   == 144, "l3d_object must be 0x90 bytes");
_Static_assert(sizeof(selectLevel_CraftIconLayout_5F2538) == 0x100, "CraftIconLayout must be 8x8 math_point16");
_Static_assert(sizeof(hal_light_node)               ==  88, "hal_light_node must be 0x58 bytes");
_Static_assert(sizeof(font_instance)                ==  24, "font_instance must be 0x18 bytes");
_Static_assert(sizeof(font_glyph_layer)             == 0x458, "font_glyph_layer must be 0x458 bytes");
_Static_assert(sizeof(speech_voice_queue)           ==  36, "speech_voice_queue must be 0x24 bytes");
_Static_assert(sizeof(selectLevel_Objects)          ==  32, "selectLevel_Objects must be 0x20 bytes");
_Static_assert(sizeof(selectLevel_SceneElement)     == 0xE4, "selectLevel_SceneElement must be 0xE4 bytes");
_Static_assert(sizeof(selectLevel_IconLayout)       ==  60, "selectLevel_IconLayout must be 0x3C bytes");
_Static_assert(sizeof(l3d_LevelData)                ==  72, "l3d_LevelData must be 0x48 bytes");
