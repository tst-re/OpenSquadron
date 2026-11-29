/**
 * @file soundBoxes_globals.c
 * @brief soundBoxes.lib-owned data: assertion-message + source-path string
 *        constants for SoundBoxes.c and sfxObj.c.
 *
 * All export as blank ("") in the shipped EXE's stripped .rdata; contents
 * below are reconstructed from the sanitized identifier text the decompiler derived
 * from the original string literal (the same recovery technique used by
 * shuttle_globals.c and sibling ports). The source-file directory for
 * SoundBoxes.c ("Objects") is inferred -- it is spawned by the worldObjects
 * l3d dispatcher (WorldObjects.c, src\Objects\) alongside the other
 * l3d-object-category handlers (Shuttle.c, ATAT.c, ATPT.c, ...) that all
 * live in that directory; no surviving assertion string pins it directly.
 * sfxObj.c's directory ("sfx") is confirmed by SFX_OBJ_C_5FB258.
 */

#include "internal/soundBoxes_internal.h"

/* ================================================================== */
/*  SoundBoxes.c assertion-message + source-path constants           */
/* ================================================================== */

char SOUND_BOXES_C_5FF074[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";
char SOUND_BOXES_C_5FF0CC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";
char SOUND_BOXES_C_5FF120[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";
char SOUND_BOXES_C_5FF180[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";
char SOUND_BOXES_C_5FF1E0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";
char SOUND_BOXES_C_5FF254[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";

char PARAM_NUM_LNK_INNERBOXLINKS_EQ_ONE_5FF0A8[] = "param->num_lnk_InnerBoxLinks == 1";
char LNK_CAT_EQ_L3D_CAT_TYPE_BOX_5FF100[]        = "lnk->Cat == L3D_CAT_TYPE_BOX";
char SOUNDBOX_INNERLEFT_GTEQ_PARAM_POSITION_X_5FF154[] =
    "soundBox->innerLeft >= param->position.x";
char SOUNDBOX_INNERBOTTOM_GTEQ_PARAM_POSITION_Z_5FF1B4[] =
    "soundBox->innerBottom >= param->position.z";
char SOUNDBOX_INNERRIGHT_LTEQ_PARAM_POSITION_X_PLUS_PARAM_SCALING_X_5FF214[] =
    "soundBox->innerRight <= param->position.x + param->scaling.x";
char SOUNDBOX_INNERTOP_LTEQ_PARAM_POSITION_Z_PLUS_PARAM_SCALING_Z_5FF288[] =
    "soundBox->innerTop <= param->position.z + param->scaling.z";

/* ================================================================== */
/*  sfxObj.c assertion-message + source-path constants                */
/* ================================================================== */

char SFX_OBJ_C_5FB258[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_obj.c";
char SIZEOF_SFX_DETACH_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FB288[] =
    "sizeof(SFX_DETACH_VARS) <= OBJ_UMEM_SMALL_SIZE";
