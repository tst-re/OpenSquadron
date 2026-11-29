/**
 * @file powerGenerator_globals.c
 * @brief powerGenerator.lib-owned data: HOB asset / part / anchor name literals
 *        and the assertion source-file + condition-message constants.
 *
 * Faithful 1:1 port of PowerGenerator.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\PowerGenerator.c). String contents
 * recovered from the shipped EXE .rdata; those empty in the pseudocode export
 * are reconstructed from the symbol names + their use sites.
 */

#include "internal/powerGenerator_internal.h"

/* ================================================================== */
/*  HOB asset / part / anchor name literals                           */
/* ================================================================== */

char ENGYBEAM_5FE8E0[] = "engybeam";
char BASE_5FE938[]     = "base";
char MAINTRNS_5FE940[] = "maintrns";
char TOP_TOP_5FE94C[]  = "top_top";
char CB_TRNS1_5FE954[] = "cb_trns1";
char CB1_5FE960[]      = "cb1";
char _03_5FE964[]      = "03";
char _03_5FE974[]      = "03";
const char MAINTRNS_5FE978[] = "maintrns";
const char BASE_5FE984[]     = "base";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char POWER_GENERATOR_C_5FE894[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\PowerGenerator.c";
char POWER_GENERATOR_C_5FE8EC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\PowerGenerator.c";
char PGEN_INST_NEQ_NULL_5FE8CC[]  = "pgen->inst != NULL";
char PGEN_BINST_NEQ_NULL_5FE924[] = "pgen->binst != NULL";
