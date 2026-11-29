/**
 * @file explosions_globals.c
 * @brief explosions.lib owned globals: material-id lookup tables, per-level
 *        RGBA palettes, and rodata string constants (assertion messages +
 *        resource names).
 *
 * The material tables are filled at run time by explosions_Init_4C38CA from
 * the explo2 / explo2hi / ionexp / ionex2 / smkexp material lists; the
 * palettes are built from smkexp_PAL for the current level.
 *
 * Original source file: explosions.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 */

#include "explosions/explosions.h"

/* ------------------------------------------------------------------ */
/*  Per-level palettes and material-id tables (address order)          */
/* ------------------------------------------------------------------ */

/*
 * These globals lie at or past the end of the .data section's raw data
 * (0x645C00), so the loader zero-fills them; explosions_Init_4C38CA fills
 * them at run time.
 */
explosions_RGBA explosions_PaletteWater_704080[16] = { 0 };

uint16_t explosions_IonMats_7040C0[16] = { 0 };

explosions_RGBA explosions_PaletteGround_7040E0[16] = { 0 };

uint16_t explosions_Explo2Mats_704120[32] = { 0 };

uint16_t explosions_Explo2HiMats_704160[24] = { 0 };

uint16_t explosions_Ion2Mats_704190[8] = { 0 };

uint16_t explosions_SmokeMats_7041A0[8] = { 0 };

/* ------------------------------------------------------------------ */
/*  rodata string constants (assertion messages + resource names)     */
/* ------------------------------------------------------------------ */

char EXPLOSIONS_C_601A90[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";
char TMP_ID_NEQ_NODE_NIL_601AC4[] = "tmp_id != NODE_NIL";
char EXPLOSIONS_C_601AD8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";
char TMP_ID_NEQ_NODE_NIL_601B0C[] = "tmp_id != NODE_NIL";
char EXPLOSIONS_C_601B20[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";
char TMP_ID_NEQ_NODE_NIL_601B54[] = "tmp_id != NODE_NIL";
char EXPLOSIONS_C_601B68[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";
char TMP_ID_NEQ_NODE_NIL_601B9C[] = "tmp_id != NODE_NIL";
char EXPLOSIONS_C_601BB0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";
char TMP_ID_NEQ_NODE_NIL_601BE4[] = "tmp_id != NODE_NIL";
char EXPLO_TEX_601BF8[] = "explo_tex";
char EXPLO2_IMGS_601C04[] = "explo2_IMGS";
char EXPLH_TEX_601C10[] = "explh_tex";
char EXPLO2HI_IMGS_601C1C[] = "explo2hi_IMGS";
char IEXPLO_TX_601C2C[] = "iexplo_tx";
char IONEXP_IMGS_601C38[] = "ionexp_IMGS";
char IEXPL2_TX_601C44[] = "iexpl2_tx";
char IONEX2_IMGS_601C50[] = "ionex2_IMGS";
char SEXPLO_TX_601C5C[] = "sexplo_tx";
char SMKEXP_IMGS_601C68[] = "smkexp_IMGS";
char SMKEXP_PAL_601C74[] = "smkexp_PAL";
char EXPLOSIONS_C_601C80[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";
char SMKEXPLO_PAL_NEQ_NULL_601CB4[] = "smkexplo_pal != NULL";
