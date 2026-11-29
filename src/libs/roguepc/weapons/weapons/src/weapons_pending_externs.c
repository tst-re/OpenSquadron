/**
 * @file weapons_pending_externs.c
 * @brief String constants of weapons.c (assert texts and resource names).
 *
 * weapons.lib defines no stand-ins for other modules: every callee and
 * foreign global declared in weapons_internal.h (camera, world, tileLight,
 * explosions, sfxJens, snd, halHelper, wpnMissile, nop, game, mission,
 * message, object, data, gsys) resolves against its owning lib at the
 * final EXE link.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

/* ================================================================== */
/*  String constants owned by weapons.c                                */
/* ================================================================== */

/* Assertion and resource-name strings (texts read from the decompiler data; the
 * uppercase names are kept verbatim). The numeric .data tables of
 * weapons.c live in weapons_module.c. */
char WEAPONS_C_601DC8[]                                = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";
char TMP_ID_NEQ_NODE_NIL_601DF8[]                      = "tmp_id != NODE_NIL";
char WEAPONS_C_601E0C[]                                = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";
char OBJ_DATA_NEQ_NULL_601E3C[]                        = "obj->data != NULL";
char WEAPONS_C_601E50[]                                = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";
char SIZEOF_LASER_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_601E80[] = "sizeof(LASER_VARS) <= OBJ_UMEM_SMALL_SIZE";
char WEAPONS_C_601EAC[]                                = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";
char WV_NEQ_NULL_601EDC[]                              = "wv != NULL";
char WEAPON_SPR_TIE_BOMB_601EE8[]                      = "weapon_spr/tie_bomb";
char WEAPONS_601EFC[]                                  = "weapons";
char WEAPONS_C_601F04[]                                = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";
char WPN_EXPLO_COLORS_NEQ_NULL_601F34[]               = "wpn_explo_colors != NULL";
char LIGHTS_PAL_601F50[11]                             = "lights_PAL";
char WEAPON_INFO_601F5C[12]                            = "weapon_info";
char WEAPONS_C_601F68[48]                              = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";
char WEAPONPOWERTAB_NEQ_NULL_601F98[23]               = "WeaponPowerTab != NULL";
