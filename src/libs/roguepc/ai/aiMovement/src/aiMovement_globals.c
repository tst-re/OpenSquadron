/**
 * @file aiMovement_globals.c
 * @brief aiMovement.lib-owned data: the ai_movement.c assert strings
 *        (.rdata 0x5E8150..0x5E8720) and the event 9 tag 7 payload staged by
 *        spline node opcode 0x4E.
 *
 * The movement state itself lives in the aiSys_AiVars block of each craft.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\ai\ai_movement.c.
 */

#include "internal/aiMovement_internal.h"

/* --- source file path (file argument of _assert) --- */
char AI_MOVEMENT_C_5E8150[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8194[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E81F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8278[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E82F8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8370[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E83DC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8448[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E84A0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E84E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8550[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8598[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E85E0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8628[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E8670[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E86AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";
char AI_MOVEMENT_C_5E86F0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";

/* --- assert conditions --- */
char MAXVARIANCE_GTEQ_ZERO_5E8180[] = "MaxVariance >= 0.0f";
char TURNLIMIT_GTEQ_ZERO_AND_TURNLIMIT_LTEQ_360_5E81C4[] = "(TurnLimit >= 0.0f) && (TurnLimit <= 360.0f)";
char L3DSP_ENDREACHED_MODCOUNT_GT_ZERO_AND_L3DSP_ENDREACHED_MODCOUNT_LTEQ_MAX_GAME_COUNTERS_5E8224[] =
    "l3dsp->EndReached_ModCount > 0 && l3dsp->EndReached_ModCount <= MAX_GAME_COUNTERS";
char L3DSP_ENDREACHED_SETFLAG_GT_ZERO_AND_L3DSP_ENDREACHED_SETFLAG_LTEQ_MAX_GAME_FLAGS_5E82A8[] =
    "l3dsp->EndReached_SetFlag > 0 && l3dsp->EndReached_SetFlag <= MAX_GAME_FLAGS";
char L3DSP_ENDREACHED_SETFLAG_TO_EQ_ZERO_OR_L3DSP_ENDREACHED_SETFLAG_TO_EQ_ONE_5E8328[] =
    "l3dsp->EndReached_SetFlag_to == 0 || l3dsp->EndReached_SetFlag_to == 1";
char LINK_SP_EVENTIDX_OBJECTCATEGORY_EQ_L3D_CAT_TYPE_SPHERE_5E83A0[] =
    "link[sp->EventIdx].ObjectCategory == L3D_CAT_TYPE_SPHERE";
char CHOICE_OPT1_GTEQ_ZERO_AND_CHOICE_OPT1_LTEQ_LAST_GAME_SYSTEM_FLAG_5E840C[] =
    "choice->opt1 >= 0 && choice->opt1 <= LAST_GAME_SYSTEM_FLAG";
char CHOICE_OPT2_EQ_ZERO_OR_CHOICE_OPT2_EQ_ONE_5E8478[] = "choice->opt2 == 0 || choice->opt2 == 1";
char SPLINE_NEXT_NEQ_NULL_5E84D0[] = "spline->Next != NULL";
char CHOICE_OPT1_GTEQ_ZERO_AND_CHOICE_OPT1_LTEQ_MAX_GAME_COUNTERS_5E8518[] =
    "choice->opt1 >= 0 && choice->opt1 <= MAX_GAME_COUNTERS";
char SPLINE_NEXT_NEQ_NULL_5E8580[] = "spline->Next != NULL";
char SPLINE_NEXT_NEQ_NULL_5E85C8[] = "spline->Next != NULL";
char SPLINE_NEXT_NEQ_NULL_5E8610[] = "spline->Next != NULL";
char SPLINE_NEXT_NEQ_NULL_5E8658[] = "spline->Next != NULL";
char FLAG_GTEQ_ZERO_5E86A0[] = "flag >= 0";
char NUPF_TIME_GT_ZERO_5E86DC[] = "nupf->Time > 0.0f";
char NUPF_TIME_GT_ZERO_5E8720[] = "nupf->Time > 0.0f";

/* 0x645A18: event 9 tag 7 payload; node opcode 0x4E fills it, the spline tick sends it. */
struct aiMovement_spline_allegiance_ping aiMovement_SplineAllegiancePing_645A18 = {0};
