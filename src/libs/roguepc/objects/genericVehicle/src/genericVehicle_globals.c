/**
 * @file genericVehicle_globals.c
 * @brief genericVehicle.lib-owned data: the per-type attached-shadow parameter
 *        table and the assertion source-file + condition-message constants.
 *
 * Faithful 1:1 port of GenericVehicle.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\GenericVehicle.c). Table floats
 * recovered from the shipped EXE .rdata; assertion source-file strings and
 * condition texts (empty in the pseudocode export) are reconstructed from the
 * symbol names.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/genericVehicle_internal.h"

/* ================================================================== */
/*  Per-type attached-shadow parameter table (28-byte stride)         */
/*  Field order: fadeHeight, lightSlant, dimY, dimX,              */
/*               axialOffset, alphaScale, textureClass, _pad.       */
/* ================================================================== */

/** @brief Per-type shadow spawn parameters. Original: genv_shadow_defs_5FE000. */
struct genv_shadow_def genv_shadow_defs_5FE000[5] = {
    { 1.0f, 0.25f, 1.2000000476837158f, 0.6000000238418579f, 0.019999999552965164f, 0.9200000166893005f, 10, 0 },
    { 0.0f, 0.0f,  0.0f,                0.0f,                0.0f,                   0.0f,                 0,  0 },
    { 0.0f, 0.0f,  0.0f,                0.0f,                0.0f,                   0.0f,                 0,  0 },
    { 1.0f, 0.25f, 1.0f,                0.25f,               0.5f,                   0.9200000166893005f,  10, 0 },
    { 0.0f, 0.0f,  0.0f,                0.0f,                0.0f,                   0.0f,                 0,  0 }
};

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char GENERIC_VEHICLE_C_5FE08C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c";
char GENERIC_VEHICLE_C_5FE0F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c";
char GENERIC_VEHICLE_C_5FE140[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c";
char GENERIC_VEHICLE_C_5FE188[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c";

/* Condition texts reconstructed from symbol names (export bytes empty). */
char SIZEOF_GENV_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FE0C4[] = "sizeof(GENV_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
char GENV_INST_NEQ_NULL_5FE12C[]    = "genv->inst != NULL";
char SPLINE_NEQ_NULL_5FE178[]       = "Spline != NULL";
char GENV_MOVESPEED_GT_ZERO_5FE1C0[] = "genv->MoveSpeed > 0.0f";
