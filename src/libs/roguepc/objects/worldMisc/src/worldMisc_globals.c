/**
 * @file worldMisc_globals.c
 * @brief worldMisc.lib-owned data: HOB model/anchor-name literals and
 *        assertion-message strings for the objGenerator and technologyItem
 *        handlers.
 *
 * Faithful 1:1 port of the ObjGenerator.c / TechnologyItem.c data
 * declarations (D:\Scoundrel\Code\RoguePC\src\Objects\). The exported
 * manifest strips string contents to "" for these addresses; the HOB
 * model/anchor names and the two "item->..." assert texts are recovered
 * with high confidence (the two NM_* assert texts are confirmed verbatim).
 * The two GEN_L3DPARAM_* assert texts and
 * TARGETS_NEQ_ZERO have no corroborating source yet -- they are a
 * best-effort reconstruction from the identifier tokens + call-site context
 * (local var name `nm`, field names `gameFlagGate`/`counterGate` in
 * objGenerator_def) and are flagged accordingly; they gate an @c _assert
 * call only, never control flow.
 */

#include "internal/worldMisc_internal.h"

/* ================================================================== */
/*  technologyItem HOB model-name / anchor-name literals               */
/* ================================================================== */

char R_POW_5FF6EC[] = "r_pow";
char ROT_A_5FF740[] = "rot_a";

/* ================================================================== */
/*  Assertion source-file + condition-message constants                */
/* ================================================================== */

char OBJ_GENERATOR_C_5FE5E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";
char OBJ_GENERATOR_C_5FE674[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";
char OBJ_GENERATOR_C_5FE708[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";
char OBJ_GENERATOR_C_5FE750[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";
char OBJ_GENERATOR_C_5FE7F0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";
char OBJ_GENERATOR_C_5FE7A0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";
char OBJ_GENERATOR_C_5FE840[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";

char TECHNOLOGY_ITEM_C_5FF6F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TechnologyItem.c";
char TECHNOLOGY_ITEM_C_5FF748[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TechnologyItem.c";

/* Best-effort reconstruction (no corroborating source): field names
 * come from objGenerator_def (gameFlagGate/counterGate), "gen" is inferred
 * as the local descriptor-pointer name (mirrors "nm" below being the actual
 * local var name in the original body), MAX_GAME_FLAGS/MAX_GAME_COUNTERS
 * from the range check (<= 128) alongside mission_GameSystemFlags_70547F /
 * mission_Counters_70525C's [129] sizing. */
char GEN_L3DPARAM_VALIDATEFLAG_GT_ZERO_AND_GEN_L3DPARAM_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_5FE620[] =
    "gen->l3dParam.validateFlag > 0 && gen->l3dParam.validateFlag <= MAX_GAME_FLAGS";
char GEN_L3DPARAM_VALIDATECOUNTER_GT_ZERO_AND_GEN_L3DPARAM_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_5FE6AC[] =
    "gen->l3dParam.validateCounter > 0 && gen->l3dParam.validateCounter <= MAX_GAME_COUNTERS";
/* Best-effort: guards `if (!*strBase) _assert(...)` on the inline pipe-delimited
 * name-list string; "targets" as the source variable name is inferred. */
char TARGETS_NEQ_ZERO_5FE740[] = "*targets != 0";

/* Verbatim per Cross-Module Follow-ups.md #88 ("Field-name evidence comes
 * from objGenerator_HandleMessage_4A0BC0-side assert anchors
 * "nm.appearObj != NULL" + "nm.l3dCloneParam != NULL""). */
char NM_APPEAROBJ_NEQ_NULL_5FE788[]      = "nm.AppearObj != NULL";
char NM_APPEAROBJ_NEQ_NULL_5FE828[]      = "nm.AppearObj != NULL";
char NM_APPEAROBJ_NEQ_NULL_5FE7D8[]      = "nm.AppearObj != NULL";
char NM_L3DCLONEPARAM_NEQ_NULL_5FE878[]  = "nm.l3dCloneParam != NULL";

/* Verbatim assert text. */
char ITEM_INST_NEQ_NULL_5FF72C[]         = "item->inst != NULL";
char ITEM_TNODE_KRYPTON_NEQ_NULL_5FF780[] = "item->tnode_Krypton != NULL";
