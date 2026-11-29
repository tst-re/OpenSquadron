/**
 * @file worldObjects_pending_externs.c
 * @brief Data and code worldObjects.lib defines on behalf of the binary:
 *
 *  - The module's own string constants (asset-path prefixes, model names,
 *    texture-anim keys, assertion and file-path text), with the values
 *    stored at the listed addresses of the EXE.
 *  - stormTrooper_animSet_7041B0, the walker texture-animation timer pairs
 *    this module fills (no other lib defines it).
 *
 * Original source file: WorldObjects.c
 * (D:/Scoundrel/Code/RoguePC/src/Objects/WorldObjects.c)
 */

#include <stdarg.h>
#include <stdio.h>


#include "internal/worldObjects_internal.h"

/* ------------------------------------------------------------------ */
/*  Cross-module globals                                              */
/* ------------------------------------------------------------------ */

/* l3d_LevelData_704040 (l3d.lib), game_levelId_704264 (game.lib),
 * mission_ByteRegs_7041C0 / mission_GameSystemFlags_70547F /
 * mission_Counters_70525C (mission.lib) are defined by their owners. */

/**
 * Walker texture-animation timer pairs: trooper, rebel pilot, civilian,
 * blackguard. The address lies past the raw data of .data, so the loader
 * zero-fills it; worldObjects_LoadLevelModels_4C0100 sets every id to 0xFFFF
 * before loading.
 */
struct stormTrooper_animSet stormTrooper_animSet_7041B0[4] = { 0 };

/* ------------------------------------------------------------------ */
/*  Module rdata string constants (owned by WorldObjects.c).          */
/* ------------------------------------------------------------------ */

/* Asset-path prefixes. */
char IMP_STUFF_PATH_600CCC[] = "imp_stuff/";
char IMP_STUFF_PATH_600CE4[] = "imp_stuff/";
char IMP_STUFF_PATH_600CFC[] = "imp_stuff/";
char IMP_STUFF_PATH_600D14[] = "imp_stuff/";
char IMP_STUFF_PATH_600D28[] = "imp_stuff/";
char IMP_STUFF_PATH_600D4C[] = "imp_stuff/";
char IMP_STUFF_PATH_600D64[] = "imp_stuff/";
char IMP_STUFF_PATH_600DB8[] = "imp_stuff/";
char IMP_STUFF_PATH_600DCC[] = "imp_stuff/";
char IMP_STUFF_PATH_600DFC[] = "imp_stuff/";
char IMP_STUFF_PATH_600E10[] = "imp_stuff/";
char IMP_STUFF_PATH_600E24[] = "imp_stuff/";
char IMP_STUFF_PATH_600E88[] = "imp_stuff/";
char IMP_STUFF_PATH_600EA0[] = "imp_stuff/";
char IMP_STUFF_PATH_600EB4[] = "imp_stuff/";
char IMP_STUFF_PATH_600F10[] = "imp_stuff/";
char IMP_STUFF_PATH_600F6C[] = "imp_stuff/";
char IMP_STUFF_PATH_600F94[] = "imp_stuff/";
char IMP_STUFF_PATH_600FA8[] = "imp_stuff/";
char IMP_STUFF_PATH_600FBC[] = "imp_stuff/";
char IMP_STUFF_PATH_600FD0[] = "imp_stuff/";
char IMP_STUFF_PATH_60100C[] = "imp_stuff/";
char IMP_STUFF_PATH_6010C0[] = "imp_stuff/";
char IMP_STUFF_PATH_6010F0[] = "imp_stuff/";
char IMP_STUFF_PATH_601140[] = "imp_stuff/";
char IMP_STUFF_PATH_6011E8[] = "imp_stuff/";
char IMP_STUFF_PATH_6012DC[] = "imp_stuff/";
char GNRC_STUFF_PATH_600D88[] = "gnrc_stuff/";
char GNRC_STUFF_PATH_600DA0[] = "gnrc_stuff/";
char GNRC_STUFF_PATH_600E54[] = "gnrc_stuff/";
char GNRC_STUFF_PATH_600EE0[] = "gnrc_stuff/";
char GNRC_STUFF_PATH_600F28[] = "gnrc_stuff/";
char GNRC_STUFF_PATH_600F80[] = "gnrc_stuff/";
char GNRC_STUFF_PATH_601290[] = "gnrc_stuff/";
char REB_STUFF_PATH_600DE4[] = "reb_stuff/";
char REB_STUFF_PATH_600E3C[] = "reb_stuff/";
char REB_STUFF_PATH_600ECC[] = "reb_stuff/";
char REB_STUFF_PATH_600EF8[] = "reb_stuff/";
char REB_STUFF_PATH_601068[] = "reb_stuff/";
char REB_STUFF_PATH_601158[] = "reb_stuff/";
char REB_STUFF_PATH_60116C[] = "reb_stuff/";
char REB_STUFF_PATH_601248[] = "reb_stuff/";

/* Walk / anim asset paths. */
char IMP_STUFF_ATAT_WALK_PATH_600FE4[]  = "imp_stuff/atat_walk";
char IMP_STUFF_ATAT_DIE_PATH_600FF8[]   = "imp_stuff/atat_die";
char IMP_STUFF_ATST_WALK_PATH_601028[]  = "imp_stuff/atst_walk";
char IMP_STUFF_ATST_START_PATH_60103C[] = "imp_stuff/atst_start";
char IMP_STUFF_ATST_STOP_PATH_601054[]  = "imp_stuff/atst_stop";
char REB_STUFF_ATPT_WALK_PATH_601080[]  = "reb_stuff/atpt_walk";
char REB_STUFF_ATPT_START_PATH_601094[] = "reb_stuff/atpt_start";
char REB_STUFF_ATPT_STOP_PATH_6010AC[]  = "reb_stuff/atpt_stop";
char IMP_STUFF_WRLD_DVFX_PATH_600E74[]  = "imp_stuff/wrld_dvfx";
char IMP_STUFF_LPLATFORMLO_PATH_600F40[] = "imp_stuff/lplatformlo";
char IMP_STUFF_LPLATFORM_PATH_600F58[]  = "imp_stuff/lplatform";
char GNRC_STUFF_LAMPS_PATH_6011D4[]     = "gnrc_stuff/lamps";

/* Model names. */
char TIEFIGHTER_600CD8[11] = "tiefighter";
char TIEINTER_600CF0[]   = "tieinter";
char TIEBOMBER_600D08[]  = "tiebomber";
char TIE_D_600D20[]      = "tie_d";
char GUN_TURRETL_600D34[] = "gun_turretl";
char GUN_TURRET_600D40[]  = "gun_turret";
char PRBDROID_600D58[]   = "prbdroid";
char MIS_TURRET_600D70[]  = "mis_turret";
char MIS_TURRETL_600D7C[] = "mis_turretl";
char DESTBUILD_600D94[]  = "destbuild";
char RADARDISH_600DAC[]  = "radardish";
char SHUTTLE_600DC4[8]   = "shuttle";
char TANKDROID_600DD8[]  = "tankdroid";
char R_TRANSP_600DF0[]   = "r_transp";
char CARGO01_600E08[]    = "cargo01";
char ASSBOAT_600E1C[]    = "assboat";
char WSKIMMER_600E30[]   = "wskimmer";
char R_COMBAT_600E48[]   = "r_combat";
char SHIELD_H_600E60[]   = "shield_h";
char SHIELD_600E6C[]     = "shield";
char WRLD_DVSTR_600E94[] = "wrld_dvstr";
char TROOPER_600EAC[]    = "trooper";
char BSOLDIER_600EC0[]   = "bsoldier";
char R_PILOT_600ED8[]    = "r_pilot";
char CIVILIAN_600EEC[]   = "civilian";
char R_TURRET_600F04[]   = "r_turret";
char TAL_TURRET_600F1C[] = "tal_turret";
char CLOUDCAR_600F34[]   = "cloudcar";
char PWRGEN_600F78[]     = "pwrgen";
char POWERUP_600F8C[]    = "powerup";
char RAPTOR_600FA0[]     = "raptor";
char HVYSHUT_600FB4[]    = "hvyshut";
char BOSSHUT_600FC8[]    = "bosshut";
char ATAT_600FDC[]       = "atat";
char ATST_HI_601018[]    = "atst_hi";
char ATST_601020[]       = "atst";
char ATPT_I_HI_601074[]  = "atpt_i_hi";
char MEGATURRET_6010E4[] = "megaturret";
char G5TURRET_6010CC[]   = "g5turret";
char DSTURRET_6010D8[]   = "dsturret";
char TRAIN_6010FC[]      = "train";
char TRAIN_PIL_60114C[]  = "train_pil";
char R_TRAIN_601164[]    = "r_train";
char R_TR_PIL_601178[]   = "r_tr_pil";
char WMXWNG_601184[]     = "wmxwng";
char WMYWNG_60118C[]     = "wmywng";
char WMAWNG_601194[]     = "wmawng";
char WMVWNG_60119C[]     = "wmvwng";
char WMSPDR_6011A4[]     = "wmspdr";
char WMFALC_6011AC[]     = "wmfalc";
char TIE_6011B4[4]       = "tie";
char T16_6011B8[4]       = "t16";

/* Texture-anim key names. */
char ST_RUN_60120C[]  = "st_run";
char ST_SHT_601224[]  = "st_sht";
char RP_RUN_60126C[]  = "rp_run";
char CIV_RUN_6012B8[] = "civ_run";
char IBU_RUN_601300[] = "ibu_run";

/* Assertion message + file-path constants. */
char ZERO_60113C[2] = "0";
char WORLD_OBJECTS_C_601104[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60135C[] = "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS";
char WORLD_OBJECTS_C_601324[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6013D0[] = "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS";
char WORLD_OBJECTS_C_601398[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60144C[] = "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS";
char WORLD_OBJECTS_C_601414[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6014C0[] = "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS";
char WORLD_OBJECTS_C_601488[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60153C[] = "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS";
char WORLD_OBJECTS_C_601504[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6015B0[] = "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS";
char WORLD_OBJECTS_C_601578[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char FLAG_GT_ZERO_AND_FLAG_LTEQ_MAX_GAME_FLAGS_60162C[] = "(Flag > 0) && (Flag <= MAX_GAME_FLAGS)";
char WORLD_OBJECTS_C_6015F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char STATE_EQ_0_OR_STATE_EQ_1_60168C[] = "(State == 0) || (State == 1)";
char WORLD_OBJECTS_C_601654[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char COUNTER_GT_ZERO_AND_COUNTER_LTEQ_MAX_GAME_COUNTERS_6016E4[] = "(Counter > 0) && (Counter <= MAX_GAME_COUNTERS)";
char WORLD_OBJECTS_C_6016AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char COUNTER2_GT_ZERO_AND_COUNTER2_LTEQ_MAX_GAME_COUNTERS_60174C[] = "(Counter2 > 0) && (Counter2 <= MAX_GAME_COUNTERS)";
char WORLD_OBJECTS_C_601714[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_6017B8[] = "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS";
char WORLD_OBJECTS_C_601780[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_60182C[] = "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS";
char WORLD_OBJECTS_C_6017F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char PARAM_MODCOUNT_GT_0_AND_PARAM_MODCOUNT_LTEQ_MAX_GAME_COUNTERS_6018A8[] = "(param->ModCount > 0) && (param->ModCount <= MAX_GAME_COUNTERS)";
char WORLD_OBJECTS_C_601870[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char PARAM_SETFLAG_GT_0_AND_PARAM_SETFLAG_LTEQ_MAX_GAME_FLAGS_601920[] = "(param->SetFlag > 0) && (param->SetFlag <= MAX_GAME_FLAGS)";
char WORLD_OBJECTS_C_6018E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
char PARAM_SETFLAG_TO_EQ_0_OR_PARAM_SETFLAG_TO_EQ_1_601994[] = "(param->SetFlag_to == 0) || (param->SetFlag_to == 1)";
char WORLD_OBJECTS_C_60195C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";

/* shield_LoadPalette_4A79E2 (shield.lib), texAnim_LoadAnimation_48C617 /
 * texAnim_SetAnimParams_48C451 (texAnim.lib) and every per-type message
 * handler called by worldObjects_spawn.c are defined by their owning libs. */
