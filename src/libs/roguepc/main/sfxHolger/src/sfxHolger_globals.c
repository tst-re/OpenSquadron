/**
 * @file sfxHolger_globals.c
 * @brief sfxHolger.lib owned globals: the glow-type lookup tables, the
 *        model -> glow-bit binding table, the trail prototype BSS, the glow
 *        cache free-list state, and the module's rodata string constants.
 *
 * Original source file: sfx_holger.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include "internal/sfxHolger_internal.h"

/** @brief Per-glow-type phase-step animation table (4 steps x 19 types). Original: sfxHolger_PhaseStep_5FA818. */
uint16_t sfxHolger_PhaseStep_5FA818[19][4] =
{
    { 0u, 0u, 0u, 0u },
    { 4096u, 3072u, 256u, 3072u },
    { 0u, 0u, 0u, 0u },
    { 4096u, 3072u, 256u, 3072u },
    { 4096u, 3072u, 256u, 3072u },
    { 0u, 0u, 0u, 0u },
    { 4096u, 3072u, 256u, 3072u },
    { 4096u, 3072u, 256u, 3072u },
    { 4096u, 3072u, 256u, 3072u },
    { 2048u, 3072u, 384u, 3072u },
    { 0u, 0u, 0u, 0u },
    { 0u, 0u, 0u, 0u },
    { 4096u, 3072u, 256u, 3072u },
    { 0u, 0u, 0u, 0u },
    { 4096u, 3072u, 256u, 3072u },
    { 0u, 0u, 0u, 0u },
    { 0u, 0u, 0u, 0u },
    { 0u, 0u, 0u, 0u },
    { 0u, 0u, 0u, 0u }
};

/** @brief Per-glow-type sprite colour (alpha = peak glow alpha). Original: sfxHolger_GlowTypeColor_5FA8B0. */
struct hal_color_rgba sfxHolger_GlowTypeColor_5FA8B0[20] =
{
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 60u, 60u, 255u },
    { 255u, 60u, 60u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 60u, 60u, 255u },
    { 190u, 255u, 190u, 255u },
    { 255u, 255u, 0u, 255u },
    { 255u, 60u, 60u, 255u },
    { 255u, 255u, 255u, 255u },
    { 245u, 245u, 255u, 255u },
    { 255u, 255u, 60u, 255u },
    { 245u, 245u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 60u, 60u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 0u, 0u, 0u, 0u }
};

/** @brief Per-glow-type sprite width / height. Original: sfxHolger_GlowTypeSize_5FA900. */
float sfxHolger_GlowTypeSize_5FA900[20] =
{
    0.8f, 0.1875f, 0.1875f, 0.25f, 0.25f,
    0.1875f, 0.5f, 0.25f, 0.25f, 0.5f,
    0.6f, 9.0f, 0.25f, 2.1f, 0.25f,
    0.1875f, 0.9f, 0.03f, 0.3f, 0.0f
};

/** @brief Per-glow-type render offset along view axis. Original: sfxHolger_GlowTypeOffset_5FA950. */
float sfxHolger_GlowTypeOffset_5FA950[20] =
{
    0.3f, 0.1f, 0.0f, 0.1f, 0.3f,
    0.3f, 0.1f, 0.3f, 0.3f, 0.3f,
    0.3f, 1.0f, 0.1f, 1.0f, 0.3f,
    0.3f, 0.4f, 0.1f, 0.3f, 0.0f
};

/** @brief Model-key -> advertised glow-bit mask table (NULL-terminated). Original: sfxHolger_ModelGlowBindings_5FA9A0. */
struct sfxHolger_modelGlowBinding sfxHolger_ModelGlowBindings_5FA9A0[41] =
{
    { "i_ltsrc_hi", 1u },
    { "i_lnd_hi", 1025u },
    { "imp_shuttle", 4u },
    { "b_lrsp", 16u },
    { "b_cr2_hi", 8192u },
    { "b_cr4_hi", 2048u },
    { "b_cr5_hi", 8192u },
    { "b_cr6_hi", 2048u },
    { "b_cr7_hi", 8192u },
    { "b_cr8_hi", 2048u },
    { "b_20sb_hi", 8u },
    { "b_tec_hi", 2u },
    { "b_km1_hi", 32u },
    { "b_km2_hi", 32u },
    { "b_km3_hi", 8u },
    { "b_km4_hi", 32u },
    { "b_km5new_hi", 32u },
    { "b_km6_hi", 32u },
    { "b_km7_hi", 32u },
    { "i_trd2_hi", 8u },
    { "b_gs1_hi", 32u },
    { "b_gs2_hi", 8u },
    { "i_rfc_hi", 8u },
    { "b_me5_hi", 8u },
    { "b_med_hi", 8u },
    { "b_pwrtran_hi", 514u },
    { "waveskimmer", 8u },
    { "v_hls_hi", 4u },
    { "wrld_dvstr", 256u },
    { "reb_transport", 2048u },
    { "raptor", 526336u },
    { "b_trp_hi", 256u },
    { "b_tsp_hi", 256u },
    { "r_blk_hi", 4096u },
    { "b_thcap_hi", 2048u },
    { "r_tr_pillar", 32768u },
    { "v_crs_hi", 65536u },
    { "probe_droid", 131072u },
    { "v_ya2_hi", 262144u },
    { "v_ya4_hi", 262144u },
    { NULL, 0u }
};

/** @brief Trail-instance prototype; zero-inited by sfxHolger_Init. Original: sfxHolger_TrailPrototype_64BA68. */
struct sfxHolger_TrailPrototype sfxHolger_TrailPrototype_64BA68;

/** @brief Glow cache free-list count. Original: sfxHolger_GlowFreeListCount_64BC74. */
uint8_t sfxHolger_GlowFreeListCount_64BC74;

/** @brief Glow cache pool (48 B per slot: position, axis1, axis2 + pad). Original: sfxHolger_GlowCachePool_64BC78. */
math_vec3 (*sfxHolger_GlowCachePool_64BC78)[4];

/** @brief Live trail-instance count. Original: sfxHolger_LiveInstanceCount_64BC7C. */
int sfxHolger_LiveInstanceCount_64BC7C;

/** @brief Glow cache free-list (slot indices). Original: sfxHolger_GlowFreeList_64BC80. */
uint8_t *sfxHolger_GlowFreeList_64BC80;

/* rodata string constants (verified from the shipped EXE). */
char SFX_HOLGER_C_5FAD00[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_holger.c";
char VARS_NEQ_NULL_5FAD30[] = "vars != NULL";
char SFX_HOLGER_C_5FAD40[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_holger.c";
char TRAIL_NEW_MSG_MSG_PARENT_CANT_DIE_OR_VARS_WATCH_GROUP_NEQ_NODE_NIL_5FAD70[] =
    "((TRAIL_NEW_MSG *)msg)->parent_cant_die || vars->watch_group != NODE_NIL";
char SFX_HOLGER_C_5FADBC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_holger.c";
char GV_VARS_MORE_NEQ_NULL_5FADEC[] = "gv->vars.more != NULL";
char GLWA_5FAE04[] = "glwa";
char GLWA_5FAE0C[] = "glwa";
char GLWA_5FAE14[] = "glwa";
char GLWA_5FAE1C[] = "glwa";
char GLWB_5FAE24[] = "glwb";
char GLWB_5FAE2C[] = "glwb";
char GLWA_5FAE34[] = "glwa";
char GLWB_5FAE3C[] = "glwb";
char GLWC_5FAE44[] = "glwc";
char GLWA_5FAE4C[] = "glwa";
char GLWA_5FAE54[] = "glwa";
char GLWA_5FAE5C[] = "glwa";
char GLWB_5FAE64[] = "glwb";
char GLWA_5FAE6C[] = "glwa";
char GLWB_5FAE74[] = "glwb";
char GLWA_5FAE7C[] = "glwa";
char GLWA_5FAE84[] = "glwa";
char GLWA_5FAE8C[] = "glwa";
char GLWA_5FAE94[] = "glwa";
char GLWB_5FAE9C[] = "glwb";
char GLWA_5FAEA4[] = "glwa";
char GLWA_5FAEAC[] = "glwa";
char GLWA_5FAEB4[] = "glwa";
char GLWB_5FAEBC[] = "glwb";
char GNRC_STUFF_SFX_PATH_5FAEC4[] = "gnrc_stuff/sfx";
