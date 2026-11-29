#pragma once

/**
 * @file selectCraft_strings.h
 * @brief String-literal constants referenced by the selectCraft module.
 *
 * Values read directly from the EXE .rdata via pefile. Uppercase
 * symbol names are preserved verbatim per project convention (log /
 * assertion / asset-path message constants; do not rename).
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

/* Assertion message + source-path constants. */
#define SELECT_CRAFT_C_5F1E2C   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F1E78   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F1EC8   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F213C   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F22A4   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F2300   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F2360   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F23AC   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F23F8   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define SELECT_CRAFT_C_5F2434   "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define AIM_5F1E64                     "aim"
#define HANGAR_LEVEL_NEQ_NULL_5F1EB0   "hangar_level != NULL"
#define HANGAR_OBJS_5F1F00             "hangar_objs"
#define OBJECT_COUNT_5F2174            "object_count == HANGAR_MAX_OBJ"
#define HANGAR_OBJS_I_INST_NEQ_NULL_5F22DC "hangar_objs[i].Inst != NULL"
#define G_NEQ_NULL_5F2338              "g != NULL"
#define LOC_5F23E4                     "loc"
#define LOC_5F2430                     "loc"
#define FALSE_5F246C                   "FALSE"
#define S_5F2398                       "s"   /* decompiler `aS`: camroute assert expression */

/* Asset-path + scene-object key constants. */
#define FRONTEND_HANGAR_PATH_5F1E68        "frontend/hangar"
#define FRONTEND_REF_TM_PATH_5F2194        "frontend/ref_TM"
#define FRONTEND_HANGAR_HANGAR_PATH_5F21A4 "frontend/hangar/hangar"
#define PL_CRAFTS_SNOWSPEEDER_PATH_5F21BC  "pl_crafts/snowspeeder"
#define PL_CRAFTS_FALCON_PATH_5F21D4       "pl_crafts/falcon"
#define PL_CRAFTS_RMOBIL_PATH_5F21E8       "pl_crafts/rmobil"
#define PL_CRAFTS_VWING_PATH_5F21FC        "pl_crafts/vwing"
#define PL_CRAFTS_XWING_PATH_5F220C        "pl_crafts/xwing"
#define PL_CRAFTS_YWING_PATH_5F221C        "pl_crafts/ywing"
#define IMP_STUFF_TIEINTER_PATH_5F222C     "imp_stuff/tieinter"
#define KOELSCH_5F2240                     "koelsch"
#define PL_CRAFTS_AWING_PATH_5F2248        "pl_crafts/awing"
#define REB_STUFF_R_PILOT_PATH_5F2268      "reb_stuff/r_pilot"
#define REB_STUFF_R_PILOT_ANM_PATH_5F227C  "reb_stuff/r_pilot_anm"
#define RP_RUN_5F2294                      "rp_run"
#define XWING_5F229C                       "xwing"
#define PLANET_5F22F8                      "planet"
#define PL_CRAFTS_SHADOWS_TM_PATH_5F24A4   "pl_crafts/shadows_TM"
#define WNGROT_A_5F2474                    "wngrot_a"
#define WNGROT_B_5F2480                    "wngrot_b"
#define WNGROT_A_5F248C                    "wngrot_a"
#define WNGROT_B_5F2498                    "wngrot_b"

/* Hangar scene-object keys (decorated paths). */
#define HANGARPC_5F1F0C     "+hangar_pc"
#define SNOWSPEEDER_2_5F1F18 "+snowspeeder"
#define XWING_2_5F1F28      "+xwing"
#define AWING_3_5F1F30      "+awing"
#define YWING_2_5F1F38      "+ywing"
#define VWING_2_5F1F40      "+vwing"
#define FALCON_2_5F1F48     "+falcon"
#define TIE_INTER_3_5F1F50  "+tie_inter"
#define KOELSCH_4_5F1F5C    "+koelsch"
#define R2D2_1_5F1F68       "-r2d2*1"
#define R2D2_2_5F1F70       "-r2d2*2"
#define GT_RPRUN1_5F1F78    "-gt_rprun*1"
#define GT_RPRUN2_5F1F84    "-gt_rprun*2"
#define GT_RPRUN3_5F1F90    "-gt_rprun*3"
#define GT_RPRUN4_5F1F9C    "-gt_rprun*4"
#define GT_RPRUN5_5F1FA8    "-gt_rprun*5"
#define GT_RPRUN6_5F1FB4    "-gt_rprun*6"
#define GT_RPRUN7_5F1FC0    "-gt_rprun*7"
#define PLATFORM_1_5F1FCC   "-platform#1"
#define PLATFORM_2_5F1FD8   "-platform#2"
#define PLATFORM_3_5F1FE4   "-platform#3"
#define PLATFORM_4_5F1FF0   "-platform#4"
#define PLATFORM_6_5F1FFC   "-platform#6"
#define REDBOX_1_5F2008     "-redbox#1"
#define REDBOX_2_5F2014     "-redbox#2"
#define REDBOX_3_5F2020     "-redbox#3"
#define REDBOX_4_5F202C     "-redbox#4"
#define REDBOX_5_5F2038     "-redbox#5"
#define REDBOX_6_5F2044     "-redbox#6"
#define CONTAINER_1_5F2050  "-container#1"
#define CONTAINER_2_5F2060  "-container#2"
#define CONTAINER_3_5F2070  "-container#3"
#define CONTAINER_4_5F2080  "-container#4"
#define ROOF_5F2090         "-roof"
#define FLOOR_FL_5F2098     "-floor_fl"
#define FLOOR_FR_5F20A4     "-floor_fr"
#define FLOOR_BL_5F20B0     "-floor_bl"
#define FLOOR_BR_5F20BC     "-floor_br"
#define CEILING_5F20C8      "-ceiling"
#define INT_CEILING_5F20D4  "-int_ceiling"
#define INT_FRONT_5F20E4    "-int_front"
#define INT_WEST_5F20F0     "-int_west"
#define INT_EAST_5F20FC     "-int_east"
#define INT_SOUTH_5F2108    "-int_south"
#define TRANSPORT1_5F2114   "-transport*1"
#define TRANSPORT2_5F2124   "-transport*2"
#define STARS_5F2134        "-stars"

/* Front-end text-string ID sentinels used by FormatHangarLabel. */
#define FRONT_STR_NONE          87
#define FRONT_STR_SECONDARY_WPN 73
#define FRONT_STR_ADVANCED      75
