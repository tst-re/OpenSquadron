/**
 * @file falcon_globals.c
 * @brief falcon.lib-owned data: primary-laser anchor-name table, laser
 *        spawn-scale vec3, HOB turret bone-name literals, model name, and
 *        assertion-message strings.
 *
 * Faithful 1:1 port of falcon.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\falcon.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/falcon_internal.h"

/* ================================================================== */
/*  Turret anchor-name table + laser spawn-scale vec3                  */
/* ================================================================== */

/** @brief Laser anchor names; one twin-shot volley per entry, alternating. Original: falcon_LaserAnchorTable_5E9740. */
const char *falcon_LaserAnchorTable_5E9740[2] = { A_B_5E9754, C_D_5E9758 };

/** @brief Primary-laser projectile model-scale. Original: falcon_LaserSpawnVec_5E9748. */
math_vec3 falcon_LaserSpawnVec_5E9748 = { 2.0f, 2.0f, 4.0f };

/* ================================================================== */
/*  Turret anchor / HOB node-name / model-name literals               */
/* ================================================================== */

char A_B_5E9754[] = "a_b";
char C_D_5E9758[] = "c_d";

char TOP_TRNS_5E975C[] = "top_trns";
char ROHR_T_1_5E97B0[] = "rohr_t_1";
char TOP_TR_2_5E9804[] = "top_tr_2";
char ROHR_T_2_5E9858[] = "rohr_t_2";

char FALCON_5E98E8[] = "falcon";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char FALCON_C_5E9768[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c";
char FALCON_C_5E97BC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c";
char FALCON_C_5E9810[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c";
char FALCON_C_5E9864[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c";
char FALCON_C_5E98AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c";
char FALCON_C_5E98F0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c";

char FV_GUN_T1_TN_NEQ_NULL_5E9798[] = "fv->gun_t1_tn != NULL";
char FV_GUN_T2_TN_NEQ_NULL_5E97EC[] = "fv->gun_t2_tn != NULL";
char FV_GUN_B1_TN_NEQ_NULL_5E9840[] = "fv->gun_b1_tn != NULL";
char FV_GUN_B2_TN_NEQ_NULL_5E9894[] = "fv->gun_b2_tn != NULL";
char FV_NEQ_NULL_5E98DC[] = "fv != NULL";
char CV_INST_NEQ_NULL_5E9920[] = "cv->inst != NULL";

/*
 * 0x646140: trail emitter descriptor passed to trails_BindDescriptor_41E8E7.
 * count 0 / entries NULL: the Falcon binds no engine trail emitters.
 *
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
struct trail_emit_descriptor falcon_TrailDescriptor_646140 = { 0 };
