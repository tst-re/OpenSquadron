/**
 * @file radarDish_globals.c
 * @brief radarDish.lib-owned data: the -Z reference axis, HOB model / sub-node
 *        name literals, and assertion source-file + condition strings.
 *
 * Faithful 1:1 port of radardish.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\radardish.c). String contents
 * recovered from the shipped EXE .rdata at the labelled virtual addresses;
 * the assertion-condition texts (empty in the pseudocode export) are
 * reconstructed from the symbol names -- see per-string notes.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/radarDish_internal.h"

/* ================================================================== */
/*  Reference axis                                                    */
/* ================================================================== */

/** @brief Model-space -Z reference axis for target tracking. Original: radarDish_negZAxis_5FEA28. */
math_vec3 radarDish_negZAxis_5FEA28 = { 0.0f, 0.0f, -1.0f };

/* ================================================================== */
/*  HOB model-name / sub-node-name literals                           */
/* ================================================================== */

char B_LRSP_5FEA9C[]   = "b_lrsp";
char TOP_TRAN_5FEAEC[] = "top_tran";
char DISH_5FEB48[]     = "dish";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char RADAR_DISH_C_5FEA34[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";
char RADAR_DISH_C_5FEAA4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";
char RADAR_DISH_C_5FEAF8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";
char RADAR_DISH_C_5FEB50[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";
char RADAR_DISH_C_5FEBA4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";

/* Condition texts reconstructed from symbol names (export bytes empty). */
char SIZEOF_RDISH_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FEA68[] =
    "sizeof(RDISH_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
char RDISH_INST_NEQ_NULL_5FEAD8[]          = "rdish->inst != NULL";
char RDISH_TNODE_DISH_NEQ_NULL_5FEB2C[]    = "rdish->tnode_Dish != NULL";
char RDISH_TNODE_ANTENNA_NEQ_NULL_5FEB84[] = "rdish->tnode_Antenna != NULL";
char RDISH_TRACKINGSPEED_GT_ZERO_5FEBD8[]  = "rdish->TrackingSpeed > 0.0f";
