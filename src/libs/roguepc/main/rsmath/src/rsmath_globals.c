/**
 * @file rsmath_globals.c
 * @brief rsmath.lib-owned data: AT-ST LOD depths, the AT-ST camera ring
 *        table, the chin-gun anchor names, model / part / animation names
 *        and the assertion strings.
 *
 * Values are those of the shipped EXE .rdata / .data at the addresses in
 * the names. The shared craft_state is not owned here: it is
 * world_CraftSlots_704D40[0].cv.
 *
 * Original source file: rsmath.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include <stdint.h>
#include "internal/rsmath_internal.h"

/** @brief LOD switch depths of the AT-ST instance (cv.inst->header.lodDepths). Original: 0x5F9B18. */
float rsmath_AtstLodDepths_5F9B18[4] = { 8.0f, 22.0f, 0.0f, 0.0f };

/**
 * @brief AT-ST camera ring templates; INIT copies them over
 *        camera_TableCraft0_5F6910 and DESTROY restores the backup.
 *        Original: 0x5F9B40 (16 x 0x3C).
 */
camera_template rsmath_AtstCameraTable_5F9B40[16] = {
    { 3u, 1u, 0u, 0u, 1.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 3u, 0u, 0u, 8.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 10.0f, -15.0f, -30.0f }, { -10.0f, 0.0f, 0.0f } },
    { 1u, 3u, 4u, 0u, 4.5f, { 0.0f, -2.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, -22.0f, -22.0f }, { 0.0f, -8.0f, 11.0f } },
    { 1u, 3u, 6u, 0u, 3.5f, { 0.0f, -2.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, -28.0f, -28.0f }, { 0.0f, -12.0f, 15.0f } },
    { 1u, 3u, 2u, 0u, 1.75f, { 0.0f, -2.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, -30.0f, -45.0f }, { 0.0f, -20.0f, 20.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { 180.0f, 0.0f, 0.0f }, { 0.0f, -2.0f, 32.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { -90.1f, 0.0f, 0.0f }, { 8.0f, -5.25f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, -2.25f, -10.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { 90.1f, 0.0f, 0.0f }, { -8.0f, -5.25f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { 180.0f, 0.0f, 0.0f }, { 0.0f, -2.0f, 7.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { -90.0f, 0.0f, 0.0f }, { 32.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { 90.0f, 0.0f, 0.0f }, { -32.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 2u, 1u, 2048u, 0u, 1.0f, { 0.0f, -1.5f, 0.0f }, { 0.0f, -89.0f, 0.0f }, { 0.0f, -24.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0u, 2u, 64u, 0u, 4.0f, { 2.0f, 2.0f, 5.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0u, 0u, 0u, 0u, 0.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0u, 0u, 0u, 0u, 0.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
};
_Static_assert(sizeof(rsmath_AtstCameraTable_5F9B40) == 0x3C0, "rsmath_AtstCameraTable_5F9B40 must be 0x3C0 bytes");

/** @brief Chin-gun muzzle anchor "a". Original: 0x5FA188. */
const char rsmath_AnchorMuzzleA_5FA188[2] = "a";

/** @brief Chin-gun muzzle anchor "b". Original: 0x5FA18C. */
const char rsmath_AnchorMuzzleB_5FA18C[2] = "b";

/* Model / part / animation names. */
const char ATST_5F9F94[] = "atst";
const char ATST_HED_5F9FDC[] = "atst_hed";
const char ATST_CHN_5FA02C[] = "atst_chn";
const char IMP_STUFF_ATST_WALK_PATH_5FA07C[] = "imp_stuff/atst_walk";
const char ATST_HED_5FA17C[] = "atst_hed";

/* Assertion source-file + condition-message constants. */
const char RSMATH_C_5F9F00[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char SIZEOF_RSFOOVARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5F9F2C[] = "sizeof(rsFoovars) <= OBJ_UMEM_SMALL_SIZE";
const char RSMATH_C_5F9F58[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char FOO_CAM_COPY_5F9F84[] = "foo->CamCopy";
const char RSMATH_C_5F9F9C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char CV_INST_NEQ_NULL_5F9FC8[] = "cv->inst != NULL";
const char RSMATH_C_5F9FE8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char FOO_TNODE_BODY_NEQ_NULL_5FA014[] = "foo->tnode_Body != NULL";
const char RSMATH_C_5FA038[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char FOO_TNODE_GUNS_NEQ_NULL_5FA064[] = "foo->tnode_Guns != NULL";
const char RSMATH_C_5FA090[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char FOO_ANIMATIONDATA_ANIM_TYPE_WALK_NEQ_NULL_5FA0BC[] = "foo->AnimationData[ANIM_TYPE_WALK] != NULL";
const char RSMATH_C_5FA0E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char FOO_ANIMATIONOBJECTHANDLE_NEQ_0_5FA114[] = "foo->AnimationObjectHandle != 0";
const char RSMATH_C_5FA134[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";
const char FOO_ANIMATIONHANDLE_NEQ_0_5FA160[] = "foo->AnimationHandle != 0";
