/**
 * @file cutscene_globals.c
 * @brief cutscene.lib-owned data: the cutscene-type name table, per-difficulty
 *        medal tints, song->program map, craft-type + shadow-param tables, the
 *        per-frame playback state block, the fx-event
 *        ring, wing-rotator pool, render cache, and the reconstructed model /
 *        path / assertion string constants.
 *
 * Faithful 1:1 port of cutscene.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\frontend\cutscene.c). Numeric tables are
 * byte-exact from the shipped EXE .rdata. Runtime-state globals whose EXE
 * virtual addresses fall at or past the .data raw-data end (0x645C00) are
 * zero-filled by the loader; earlier revisions seeded them with
 * 0xFFFFFFFF / -1 / 255 / 65535 / NaN, which were phantom 0xFF bytes invented
 * by the decompiler's data export -- they are corrected to zero-init here. String
 * constants export blank in the EXE and are reconstructed from their symbol
 * names.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/cutscene_internal.h"

#define PTR_FF(T)  ((T)(uintptr_t)0xFFFFFFFFu)

/* ================================================================== */
/*  .rdata tables (byte-exact)                                         */
/* ================================================================== */

char *cutscene_CutseneTypeName_5ECD08[3] = { "intro", "extro", "special" };

unsigned int cutscene_ccValue_5ECD14 = 1000u;

struct cutscene_tint_rgb cutscene_DifficultyTints_5ECD18[3] =
{
    { 1.17000f, 0.70000f, 0.49000f },
    { 1.40000f, 1.40000f, 1.40000f },
    { 1.70000f, 1.19000f, 0.00000f },
};

float cutscene_DifficultyTintsPad_5ECD3C = 0.0f;

struct cutscene_song_program cutscene_SongPrograms_5ECE10[94] =
{
    { 92u,31u },{ 97u,35u },{ 53u,29u },{ 48u,24u },{ 46u,23u },{ 45u,22u },{ 44u,21u },{ 33u,15u },
    { 32u,15u },{ 25u,10u },{ 24u,10u },{ 22u,9u },{ 21u,9u },{ 14u,6u },{ 13u,6u },{ 12u,5u },
    { 11u,5u },{ 7u,4u },{ 6u,4u },{ 5u,3u },{ 4u,3u },{ 3u,3u },{ 2u,2u },{ 0u,0u },
    { 35u,16u },{ 34u,16u },{ 18u,8u },{ 17u,8u },{ 16u,7u },{ 15u,7u },{ 55u,29u },{ 54u,29u },
    { 47u,23u },{ 36u,17u },{ 29u,12u },{ 28u,12u },{ 20u,8u },{ 19u,8u },{ 10u,4u },{ 9u,4u },
    { 8u,4u },{ 76u,30u },{ 67u,30u },{ 66u,30u },{ 64u,30u },{ 63u,30u },{ 62u,30u },{ 90u,30u },
    { 89u,30u },{ 88u,30u },{ 87u,30u },{ 86u,30u },{ 85u,30u },{ 84u,30u },{ 83u,30u },{ 82u,30u },
    { 81u,30u },{ 80u,30u },{ 79u,30u },{ 78u,30u },{ 77u,30u },{ 75u,30u },{ 74u,30u },{ 73u,30u },
    { 72u,30u },{ 71u,30u },{ 70u,30u },{ 69u,30u },{ 68u,30u },{ 65u,30u },{ 61u,30u },{ 91u,30u },
    { 93u,32u },{ 96u,34u },{ 95u,33u },{ 94u,32u },{ 30u,13u },{ 37u,18u },{ 39u,18u },{ 1u,1u },
    { 51u,27u },{ 50u,26u },{ 52u,28u },{ 49u,25u },{ 26u,11u },{ 27u,11u },{ 31u,14u },{ 41u,19u },
    { 43u,20u },{ 56u,29u },{ 57u,29u },{ 58u,29u },{ 59u,29u },{ 60u,29u },
};

struct cutscene_craft_type cutscene_CraftTypes_5ECF88[32] =
{
    { "", "awing", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "", "vwing", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "", "xwing", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "", "ywing", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "", "snowspeeder", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "", "falcon", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "", "koelsch", { 1000.0f, 1000.0f, 1000.0f }, "", 0.0f, 103u, { 0u,0u,0u } },
    { "imp_stuff/tiefighter", "tie_fighter", { 8.0f, 22.0f, 1000.0f }, "", 0.0f, 70u, { 0u,0u,0u } },
    { "imp_stuff/tiebomber", "tie_bomber", { 8.0f, 22.0f, 1000.0f }, "", 0.0f, 70u, { 0u,0u,0u } },
    { "imp_stuff/tieinter", "tie_inter", { 8.0f, 22.0f, 1000.0f }, "", 0.0f, 70u, { 0u,0u,0u } },
    { "imp_stuff/tie_d", "tie_d", { 8.0f, 22.0f, 1000.0f }, "", 0.0f, 70u, { 0u,0u,0u } },
    { "imp_stuff/atat", "atat", { 8.0f, 22.0f, 1000.0f }, "imp_stuff/atat_walk", 0.0f, 68u, { 0u,0u,0u } },
    { "imp_stuff/atst", "atst", { 8.0f, 22.0f, 1000.0f }, "imp_stuff/atst_walk", 432.0f, 68u, { 0u,0u,0u } },
    { "reb_stuff/atpt_i_hi", "atpt_imp", { 8.0f, 22.0f, 1000.0f }, "reb_stuff/atpt_walk", 0.0f, 68u, { 0u,0u,0u } },
    { "imp_stuff/wrld_dvstr", "wrld_dvstr", { 1000.0f, 1000.0f, 1000.0f }, "", 10.0f, 68u, { 0u,0u,0u } },
    { "imp_stuff/shuttle", "imp_shuttle", { 1000.0f, 1000.0f, 1000.0f }, "", 0.80000001f, 70u, { 0u,0u,0u } },
    { "imp_stuff/hvyshut", "v_hls_hi", { 1000.0f, 1000.0f, 1000.0f }, "", 0.0f, 70u, { 0u,0u,0u } },
    { "imp_stuff/raptor", "raptor", { 1000.0f, 1000.0f, 1000.0f }, "", 0.69999999f, 70u, { 0u,0u,0u } },
    { "imp_stuff/train", "tr_engine", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 68u, { 0u,0u,0u } },
    { "imp_stuff/train", "tr_defense", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 68u, { 0u,0u,0u } },
    { "imp_stuff/train", "tr_container", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 68u, { 0u,0u,0u } },
    { "reb_stuff/r_train", "r_tr_engine", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 68u, { 0u,0u,0u } },
    { "reb_stuff/r_train", "r_tr_dst", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 68u, { 0u,0u,0u } },
    { "reb_stuff/r_train", "r_tr_cargo", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 68u, { 0u,0u,0u } },
    { "reb_stuff/r_transp", "reb_transport", { 1000.0f, 1000.0f, 1000.0f }, "", 1.0f, 68u, { 0u,0u,0u } },
    { "", "v_spd_hi", { 3.0f, 8.0f, 1000.0f }, "", 0.20000000f, 68u, { 0u,0u,0u } },
    { "gnrc_stuff/cloudcar", "v_tcc_hi", { 1000.0f, 1000.0f, 1000.0f }, "", 1.0f, 64u, { 0u,0u,0u } },
    { "frontend/end_medal/end_medal", "end_medal", { 1000.0f, 1000.0f, 1000.0f }, "", 1.2000000f, 24u, { 0u,0u,0u } },
    { "", "t16", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 97u, { 0u,0u,0u } },
    { "frontend/factor/factor", "factor", { 1000.0f, 1000.0f, 1000.0f }, "", 1.0f, 8u, { 0u,0u,0u } },
    { "imp_stuff/gun_turret", "i_gtu_hi", { 1000.0f, 1000.0f, 1000.0f }, "", 0.0f, 64u, { 0u,0u,0u } },
    { "", "***", { 3.0f, 8.0f, 1000.0f }, "", 0.0f, 0u, { 0u,0u,0u } },
};

struct cutscene_shadow_params cutscene_ShadowParams_5EDB08[32] =
{
    { 0u,0u, 0.30000001f, 0.34999999f, 0.0f, 0.0f },
    { 1u,0u, 0.30000001f, 0.34999999f, 0.0f, 0.0f },
    { 2u,0u, 0.30000001f, 0.34999999f, 0.0f, 0.0f },
    { 3u,0u, 0.30000001f, 0.34999999f, 0.0f, 0.0f },
    { 4u,0u, 0.18500000f, 0.18500000f, 0.0f, 0.0f },
    { 5u,0u, 0.22499999f, 0.22499999f, 0.0f, 0.0f },
    { 8u,0u, 0.22499999f, 0.22499999f, 0.0f, 0.0f },
    { 9u,0u, 0.34999999f, 0.34999999f, 0.0f, 0.0f },
    { 9u,0u, 0.34999999f, 0.34999999f, 0.0f, 0.0f },
    { 7u,0u, 0.25f, 0.25f, 0.0f, 0.0f },
    { 9u,0u, 0.34999999f, 0.34999999f, 0.0f, 0.0f },
    { 11u,0u, 0.44999999f, 0.80000001f, 0.0f, 0.0f },
    { 11u,0u, 0.5f, 0.85000002f, 0.0f, 0.10000000f },
    { 11u,0u, 0.20000000f, 0.34999999f, 0.0f, 0.0f },
    { 11u,0u, 0.125f, 0.125f, 0.0f, 0.0f },
    { 10u,0u, 1.0f, 0.89999998f, 0.0f, 0.0f },
    { 10u,0u, 0.5f, 0.5f, 0.0f, 0.0f },
    { 11u,0u, 0.30000001f, 0.80000001f, 0.0f, 0.0f },
    { 11u,0u, 0.80000001f, 2.2000000f, 0.0f, 0.0f },
    { 11u,0u, 0.80000001f, 2.2000000f, 0.0f, 0.0f },
    { 11u,0u, 0.80000001f, 2.2000000f, 0.0f, 0.0f },
    { 11u,0u, 0.80000001f, 2.2000000f, 0.0f, 0.0f },
    { 11u,0u, 0.80000001f, 2.2000000f, 0.0f, 0.0f },
    { 11u,0u, 0.80000001f, 2.2000000f, 0.0f, 0.0f },
    { 11u,0u, 0.34999999f, 1.2000000f, 0.0f, 0.0f },
    { 10u,0u, 0.10000000f, 0.30000001f, 0.0f, 0.0f },
    { 11u,0u, 0.25f, 0.25f, 0.0f, 0.0f },
    { 10u,0u, 0.25f, 0.25f, 0.0f, 0.0f },
    { 10u,0u, 0.25f, 0.25f, 0.0f, 0.0f },
    { 10u,0u, 0.25f, 0.25f, 0.0f, 0.0f },
    { 10u,0u, 0.25f, 0.25f, 0.0f, 0.0f },
    { 10u,0u, 0.40000001f, 0.40000001f, 0.0f, 0.0f },
};

/* Muzzle / weapon anchor names (a / b / a_b / c_d). */
const char A_5EE2A8[2]   = "a";
const char B_5EE2B0[2]   = "b";
const char A_B_5EE2B4[4] = "a_b";
const char A_B_5EE2B8[4] = "a_b";
const char C_D_5EE2BC[4] = "c_d";
const char C_D_5EE2C0[4] = "c_d";

/* ================================================================== */
/*  .data runtime state (poison-seeded; overwritten before use)        */
/* ================================================================== */

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
math_vec3 cutscene_ListenerPosScratch_646230 = { 0 };
struct layers_pool *cutscene_TopLayerPool_64623C = NULL;
math_vec3 cutscene_PositionScratch_646240 = { 0 };
uint32_t cutscene_FrameIndex_64624C = 0;
uint16_t cutscene_LetterboxHeight_646250 = 0;
int cutscene_PreloadedSongIds_646258[16] = { 0 };
uint16_t cutscene_LetterboxMargin_646298 = 0;
math_vec3 cutscene_ReflectionNormalCache_6462A0[64];
int cutscene_SongPreloadCount_6465A0 = 0;
struct hal_clip_region_list cutscene_clipList_6465A8 = { 0 };
struct cutscene_wing_rotator cutscene_WingRotators_6465B0[16];
/* FOUR records, not one. The decompiler types 0x6466F0 as a single hal_clip_rect, but
 * the binary reserves 0x6466F0..0x64670F -- 32 bytes -- before the next
 * global (cutscene_Factor5Backdrop_646710). sky_RenderHorizonOverlay_4CEB01
 * writes v38[0..7], i.e. TWO 8-byte records per call, at regions + 8*count,
 * so a single-record declaration overran the array on the very first write
 * even with count == 0. In the reimpl's global layout the bytes immediately
 * after it belong to cutscene_HalObject_647760, whose consumerState[0] is
 * what HAL walks as the render-list "next" pointer -- hence the scattered,
 * layout-dependent access violations all over the object/HAL layer. */
struct hal_clip_rect cutscene_ClipRegions_6466F0[4] = { { 0, 0, 0, 0 } };
struct backdrop *cutscene_Factor5Backdrop_646710 = NULL;
struct backdrop *cutscene_NinPcBackdrop_646714 = NULL;
uint16_t cutscene_ReflectionNormalIndexCache_646718[64];
/* 0x646798..0x6467A4 is ONE contiguous 4-slot scene-list-head cluster in
 * the EXE: cutscene_BeginSceneFrame_42A728 clears all four with a single
 * `for (j < 4)` loop (`&SceneListHeads + j` walk), and the "AuxSceneRoot"
 * (0x64679C = slot [1]) / "AuxScratchA/B" (slots [2]/[3]) names are
 * decompiler neighbour-global artifacts of that cluster. Keeping them as
 * separate C globals left the real aux-list head outside the per-frame
 * clear -> stale garbage node walked by the aux render pass.
 * Contiguity-aliasing class (cf. 777d466d / 6e3c3bd7); aliases are
 * #define'd in cutscene_internal.h. */
struct hal_scene_node *cutscene_SceneListHeads_646798[4];
float cutscene_FadeOutRate_6467A8 = 0.0f;
/* cutscene_CameraPose_6467C8 (+0x18) and cutscene_dword_6467F8 (+0x48) are now sub-fields of the
 * 0x6467B0 render-context region (folded into cutscene_render_cache to keep the
 * `data + N` reads in the RENDER handlers contiguous); they alias the struct
 * fields via macros in cutscene_internal.h. */
struct cutscene_render_cache cutscene_RenderCache_6467B0 = { 0 };
particle_color *cutscene_FireColors_646800[3] = { 0 };
unsigned int cutscene_SongStreamHandles_646810[4] = { 0 };
uint8_t cutscene_DoubleSceneRoot_646820 = 0;
struct object_simple_instance *cutscene_CutYWng_646824 = NULL;
uint8_t cutscene_RemapAltCounter_646828 = 0;
struct backdrop *cutscene_F5Backdrop_64682C = NULL;
uint8_t cutscene_LastSongVolume_646830 = 0;
void *cutscene_AnimDataLod_646838[32] = { 0 };
struct cutscene_fx_event cutscene_FxEventRing_6468B8[64];
uint8_t cutscene_RenderFreezeFrames_6474B8 = 0;
struct particle_action_block cutscene_FireParticleAction_6474C0 = { 0 };
struct app_launch_config cutscene_AppSettingsBackup_6474E8;
struct cutscene_data *cutscene_Data_6475C0 = NULL;
uint16_t cutscene_BaseYResolution_6475C4 = 0;
uint16_t cutscene_RemapHiToDstFlag_6475C8 = 0;
struct backdrop *cutscene_Backdrop_6475CC = NULL;
/* Scene-root sentinel block (0x6475D0..0x64761C): folded into one contiguous
 * struct so &CurrentSceneRoot is a valid hal_scene_node for the scene-graph
 * traversal. The individual global names (CurrentSceneRoot, TransientFrameState1
 * ..4, HalCacheRefAlias, cutscene_OriginMatrix_6475EC) alias its fields via macros in
 * cutscene_internal.h. */
struct cutscene_scene_root_block cutscene_SceneRootBlock_6475D0 = { 0 };
float cutscene_EndMedalScale_64761C = 0.0f;
uint8_t cutscene_DifficultyTier_647620 = 0;
math_vec3 *cutscene_viewPos_647624 = NULL;
uint16_t cutscene_TimeLockFlag_647628 = 0;
uint8_t cutscene_AutoSkipFlag_64762C = 0;
struct cutscene_object *cutscene_Objects_647630 = NULL;
float cutscene_PlaybackTime_647634 = 0.0f;
math_vec3 cutscene_out_647638 = { 0 };
struct layers_pool *cutscene_pool_647644 = NULL;
int cutscene_VoiceHandles_647648[4] = { 0 };
/* The cutscene camera (camera_state, 0xF8 bytes). viewport_States_705000[0]
 * .activeCamera points here, and world_BuildVisibleTileSet / the camera audio
 * read its matrix. cutscene_ResolveCameraSpline_42ABE1 builds .matrix (0x647680)
 * in place (the player passes &.matrix as its out matrix) and stores the
 * camera position in .pos (0x647668). */
camera_state cutscene_CameraState_647658;
uint16_t cutscene_BaseXResolution_647750 = 0;
uint8_t cutscene_YWingOverlayEnabled_647754 = 0;
struct hal_color_rgba cutscene_tintColor_647758 = { 0 };
uint16_t cutscene_EntryCursor_64775C = 0;
/* 68 bytes, not 48 -- see struct cutscene_scene_object in cutscene_internal.h. */
struct cutscene_scene_object cutscene_HalObject_647760 = { { 0 } };
int cutscene_InstrPreloadCount_6477A4 = 0;
uint8_t cutscene_BackdropIdCounter_6477A8 = 0;
struct backdrop *cutscene_Backdrop_6477AC = NULL;
uint8_t cutscene_FadeOutHoldCounter_6477B0 = 0;

/* ================================================================== */
/*  Reconstructed string / rodata constants (blank in the EXE export)  */
/* ================================================================== */

#define CUTSCENE_SRC "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\cutscene.c"

char CUTSCENE_C_5EDFD8[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE028[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE0F8[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE148[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE194[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE1DC[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE22C[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE268[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE2C4[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE308[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE4B4[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE4F8[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE5DC[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE620[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE660[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE6A4[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE6E4[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE738[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE790[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE804[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE860[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE898[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE8DC[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE914[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE950[] = CUTSCENE_SRC;
char CUTSCENE_C_5EE998[] = CUTSCENE_SRC;

/* assertion condition messages */
char CUT_OBJS_5EE00C[]                       = "cut_objs";
char WORLD_NODE_ID_NEQ_NODEL_NIL_5EE05C[]    = "world_node_id != NODE_NIL";
char CUT_OBJS_I_SIMPLEINSTANCE_5EE12C[]      = "cut_objs[i].SimpleInstance";
char CUT_OBJS_I_INSTANCE_5EE17C[]            = "cut_objs[i].Instance";
char CUT_OBJS_I_CRAFTFX_5EE1C8[]             = "cut_objs[i].CraftFX";
char CUT_ANIMDATA_LOD_INDEX_5EE210[]         = "CUT_AnimData[lod_index]";
char PARENT_5EE260[]                         = "parent";
char FALSE_5EE29C[]                          = "FALSE";
char GROUP_NEQ_0XFFFF_5EE2F8[]               = "group != 0xffff";
char I_LT_8_5EE33C[]                         = "i < 8";
char FIRE_COLORS_I_5EE4E8[]                  = "fire_colors[i]";
char CUT_OBJS_ID_INSTANCE_NEQ_NULL_5EE52C[]  = "cut_objs[id].Instance != NULL";
char B_5EE610[2]                             = "b";
char B_IMAGE_5EE654[]                        = "b->Image";
char B_MATERIALIDS_5EE694[]                  = "b->MaterialIDs";
char B_LAYER_5EE6D8[]                        = "b->Layer";
char B_LAYER_MAP_5EE718[]                    = "b->Layer->map";
char TEX_INFO_DATA_0_5EE76C[]                = "tex_info.data[0]";
char B_MATERIALIDS_I_NEQ_HAL_MATERR_5EE7C4[] = "b->MaterialIDs[i] != HAL_MATERR";
char XSIZE_AND_63_EQ_ZERO_AND_YSIZE_AND_15_EQ_ZERO_5EE838[] = "(xsize&63) == ZERO && (ysize&15)==ZERO";
char B_5EE894[]                              = "b";
char B_MATERIALIDS_5EE8CC[]                  = "b->MaterialIDs";
char L_5EE910[]                              = "l";
char L_MAP_5EE948[]                          = "l->map";
char TEX_INFO_DATA_0_5EE984[]                = "tex_info.data[0]";
char B_MATERIALIDS_0_NEQ_HAL_MATERR_5EE9CC[] = "b->MaterialIDs[0] != HAL_MATERR";

/* model / path / token literals */
char PL_CRAFTS_VWING_PATH_5EDFB8[]  = "pl_crafts/vwing";
char PL_CRAFTS_VWING_PATH_5EDFC8[]  = "pl_crafts/vwing";
char PL_CRAFTS_T16_PATH_5EE018[]    = "pl_crafts/t16";
char BIG_COR_5EE078[]               = "big_cor";
char IMP_STUFF_ATST_PATH_5EE080[]   = "imp_stuff/atst";
char IMP_STUFF_ATAT_PATH_5EE090[]   = "imp_stuff/atat";
char IMP_STUFF_WRLD_DVFX_PATH_5EE0A0[] = "imp_stuff/wrld_dvfx";
char NIN_PC_5EE0B4[]                = "nin_pc";
char F5_5EE0BC[]                    = "f5";
char FACTOR_5EE0C0[]                = "factor";
char L_5EE0C8[]                     = "l_";
char ASTERIX_5EE0CC[]               = "***";
char L_5EE0D0[]                     = "l_";
char PL_CRAFTS_VWING_PATH_5EE0D4[]  = "pl_crafts/vwing";
char PL_CRAFTS_RMOBIL_PATH_5EE0E4[] = "pl_crafts/rmobil";
char L_5EE228[]                     = "l_";
char DATA_5EE344[]                  = "data";
char DATA2_5EE34C[]                 = "data2";
char GAME_TXT_5EE354[]              = "game_TXT";
char WNGROT_A_5EE360[]              = "wngrot_a";
char WNGROT_B_5EE36C[]              = "wngrot_b";
char WNGROT_A_5EE378[]              = "wngrot_a";
char WNGROT_B_5EE384[]              = "wngrot_b";
char I_GTU_HI_5EE390[]              = "i_gtu_hi";
char I_GTU_HI_DST_5EE39C[]          = "i_gtu_hi_dst";
char I_MTU_HI_5EE3AC[]              = "i_mtu_hi";
char I_GTU_HI_DST_5EE3B8[]          = "i_gtu_hi_dst";
char MEGATURRET_5EE3C8[]            = "megaturret";
char MEGATURDST_5EE3D4[]            = "megaturdst";
char R_TUR_HI_5EE3E0[]              = "r_tur_hi";
char R_TUR_DST_5EE3EC[]             = "r_tur_dst";
char B_TTU_HI_5EE3F8[]              = "b_ttu_hi";
char B_TTU_DST_5EE404[]             = "b_ttu_dst";
char BLD_A_DST_5EE410[]             = "bld_a_dst";
char BLD_B_DST_5EE41C[]             = "bld_b_dst";
char BLD_C_DST_5EE428[]             = "bld_c_dst";
char FUELTNK_DST_5EE434[]           = "fueltnk_dst";
char FRONTEND_CUT_YWNG_CUT_YWNG_PATH_5EE440[] = "frontend/cut_ywng/cut_ywng";
char CUT_YWNG_5EE45C[]              = "cut_ywng";
char B_FAC_HI_5EE468[]              = "b_fac_hi";
char B_FAC_HI_5EE474[]              = "b_fac_hi";
char B_PWRTRAN_HI_5EE480[]          = "b_pwrtran_hi";
const char CB_TRNS8_5EE490[]        = "cb_trns8";
char B_20SB_HI_5EE49C[]             = "b_20sb_hi";
char I_MISSILE_5EE4A8[]             = "i_missile";
char PL_CRAFTS_XWING_PATH_5EE54C[]      = "pl_crafts/xwing";
char PL_CRAFTS_YWING_PATH_5EE55C[]      = "pl_crafts/ywing";
char PL_CRAFTS_AWING_PATH_5EE56C[]      = "pl_crafts/awing";
char PL_CRAFTS_VWING_PATH_5EE57C[]      = "pl_crafts/vwing";
char PL_CRAFTS_SNOWSPEEDER_PATH_5EE58C[] = "pl_crafts/snowspeeder";
char PL_CRAFTS_FALCON_PATH_5EE5A4[]     = "pl_crafts/falcon";
char TIE_INTER_5EE5B8[]             = "tie_inter";
char PL_CRAFTS_T16_PATH_5EE5C4[]    = "pl_crafts/t16";
char KOELSCH_5EE5D4[]               = "koelsch";
char P____PATTERN_5EE728[]          = "P____";
char Q_FORMAT_5EE730[]              = "Q_____";
/* Material-name and texture-name patterns of cutscene_CreateFadeBackdrop_432753
 * (writable: the texture name gets the backdrop id letter at [1]). */
char P____PATTERN_5EE7EC[6]         = "P____";
char P____PATTERN_5EE7FC[6]         = "P____";

/* --- decompiler-auto data globals owned by the cutscene playback code --- */

/* 3D audio listener block published for cutscene camera audio. */
snd_Listener listener;

/**
 * Cutscene arg0 -> song-page id lookup, indexed by a timeline entry's
 * playVoice.pageIndex in the CUTSCENE_ENTRY_PLAY_VOICE branch. Transcribed from
 * the binary's .data at 0x5ECD40; it is statically initialised there, not
 * built at runtime. Leaving it zero-filled made every cutscene voice
 * key-on target page 0, which silenced the intro's guns, torpedo and
 * X-wing engine (the surviving effects come from the 3D source path,
 * which passes soundId directly and never consults this table).
 */
int16_t cutscene_PageIdTable_5ECD40[104] = {
    45, 44, 43, 42, 41, 40, 39, 38,
    37, 36, 35, 34, 33, 32, 31, 30,
    29, 28, 27, 26, 25, 24, 23, 22,
    21, 20, 19, 18, 17, 16, 15, 14,
    13, 12, 11, 10, 9, 8, 7, 6,
    5, 4, 3, 2, 1, 102, 101, 100,
    99, 98, 97, 96, 95, 94, 93, 92,
    91, 90, 89, 88, 87, 86, 85, 84,
    83, 82, 81, 80, 79, 78, 77, 76,
    75, 74, 73, 72, 71, 70, 69, 68,
    67, 66, 65, 64, 63, 62, 61, 60,
    59, 58, 57, 56, 55, 54, 53, 52,
    51, 50, 49, 48, 47, 46, 0, 0,
};

