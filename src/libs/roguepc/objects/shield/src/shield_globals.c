/**
 * @file shield_globals.c
 * @brief shield.lib-owned data: hit falloff threshold, default / ion tint
 *        colors, the loaded-palette cache pointer, the "shield" HOB asset name,
 *        and the assertion source-file + condition-message constants.
 *
 * Faithful 1:1 port of Shield.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Shield.c). Values recovered from the
 * shipped EXE .rdata; assertion source-file / condition texts that are empty in
 * the pseudocode export are reconstructed from the symbol names.
 *
 * NOTE: only the SHIELD_H_600E60 / SHIELD_600E6C model-name strings are owned by
 * worldObjects.lib and are NOT defined here. shield_LoadPalette_4A79E2 belongs
 * to Shield.c (assert line 856) and is defined in shield.c.
 */

#include "internal/shield_internal.h"

/* ================================================================== */
/*  Tunables + tint colors + palette cache                            */
/* ================================================================== */

/** @brief Hit-reaction slot falloff threshold. Original: shield_HitFalloffThreshold_5FEBF4. */
float shield_HitFalloffThreshold_5FEBF4 = 60000.0f;

/** @brief Default shield tint (RGBA). Original: shield_TintDefault_5FEBF8. */
explosions_RGBA shield_TintDefault_5FEBF8 = { 239u, 81u, 82u, 255u };

/** @brief Ion-hit shield tint (RGBA). Original: shield_TintIon_5FEBFC. */
explosions_RGBA shield_TintIon_5FEBFC = { 132u, 231u, 24u, 255u };

/** @brief Loaded color-pair palette cache. Original: shield_Palette_64C3F4. */
struct shield_palette_entry *shield_Palette_64C3F4 = NULL;

/* ================================================================== */
/*  HOB asset name + assertion source-file / condition constants      */
/* ================================================================== */

char SHIELD_5FEC40[] = "shield";

char SHIELD_C_5FEC00[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
char SHIELD_C_5FEC48[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
char SHIELD_C_5FEC90[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
char SHIELD_C_5FECD0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
char SHIELD_C_5FED10[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
char SHIELD_C_5FED64[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";

/** @brief Colour-pair palette resource name. Original: SHIELD_PAL_5FED58. */
char SHIELD_PAL_5FED58[] = "shield_PAL";

char SHIELD_NEQ_NULL_5FEC30[]      = "shield != NULL";
char SHIELD_INST_NEQ_NULL_5FEC78[] = "shield->inst != NULL";
char ILIST_NEQ_NULL_5FECC0[]       = "ilist != NULL";
char SHIELD_NEQ_NULL_5FED00[]      = "shield != NULL";
char SHIELD_INST_NEQ_NULL_5FED40[] = "shield->inst != NULL";
char SHIELD_COL_NEQ_NULL_5FED94[]  = "shield_col != NULL";
