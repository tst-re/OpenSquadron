/**
 * @file towCable_globals.c
 * @brief towCable.lib owned globals: the link pool pointer, the singleton
 *        cable state-machine record (including the fire serial), the tuning
 *        constants, the world Y axis and the module's rodata string constants.
 *
 * Original source file: towcable.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <math.h>

#include "internal/towCable_internal.h"

/** @brief Link pool (60 slots); allocated by InitFleet. Original: towCable_FleetPtr_7080F8. */
struct tow_cable_fleet *towCable_FleetPtr_7080F8 = NULL;

/**
 * @brief Singleton cable state record (84 B, 0x708100..0x708153; the fire
 *        serial at 0x708150 is its last field). Original: towCable_State_708100.
 */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
struct tow_cable_state_record towCable_State_708100 = { 0 };

/* Tuning constants (0x5BF764..0x5BF788). */
float towCable_ZeroLength_5BF764        = 0.0f;   /* 0x00000000 */
float towCable_LinkLength_5BF768        = 0.33f;  /* 0x3EA8F5C3 */
float towCable_WrapPullSpeed_5BF76C     = 0.42f;  /* 0x3ED70A3D */
float towCable_WrapMinAnchorDist_5BF770 = 0.17f;  /* 0x3E2E147B */
float towCable_FallGravity_5BF774       = 0.22f;  /* 0x3E6147AE */

/* Render tuning constants (segment mesh scale ramp). */
float towCable_RenderDistBase_5BF778 = 1.2000000476837158f; /* 0x3F99999A */
float towCable_RenderScaleMul_5BF77C = 6.199999809265137f;  /* 0x40C66666 */
float towCable_RenderMinScale_5BF780 = 1.0f;
float towCable_RenderMaxScale_5BF784 = 15.0f;
float towCable_RenderBoundsOffset_5BF788 = 0.165f;          /* 0x3E28F5C3 */

/** @brief World Y axis (0,1,0) crossed with the link direction to build each
 *         segment's X axis. Original: towCable_WorldAxisY_5E9ED0. */
math_vec3 towCable_WorldAxisY_5E9ED0 = { 0.0f, 1.0f, 0.0f };

/* rodata string constants. */
char TOWCABLE_C_5E9EDC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\towcable.c";
char TOWCABLE_C_5E9F3C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\towcable.c";
char TC_INFO_NEQ_NULL_5E9F0C[] = "tc_info!=NULL";
char GNRC_STUFF_TOW_CABLE_PATH_5E9F1C[] = "gnrc_stuff/tow_cable";
char CABLE_5E9F34[] = "cable";
char OPNEQNULL_5E9F6C[] = "op!=NULL";
