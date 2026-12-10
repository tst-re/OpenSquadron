/**
 * @file object_pending_externs.c
 * @brief Cross-module definitions object.lib supplies itself: the
 *        assertion / log message string constants (owned by object.c in
 *        the binary; the real text is kept for parity).
 *
 * @c game_CutsceneActive_7041CF, a game-state flag object reads in the
 * visibility path, is defined by game.lib.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include "internal/object_internal.h"

/* ------------------------------------------------------------------ */
/*  Assertion / log message string constants (object.c rdata)         */
/* ------------------------------------------------------------------ */

char SIMPLE_BLOCKS_NEQ_NULL_5F95AC[] = "simple_blocks != NULL";
char OMAT_NEQ_NULL_5F9610[]          = "omat != NULL";
char MAT_LIST_NEQ_NULL_5F9654[]      = "mat_list != NULL";
char OPKG_NEQ_NULL_5F969C[]          = "opkg != NULL";
char OPKG_NEQ_NULL_5F96D8[]          = "opkg != NULL";
char INST_NEQ_NULL_5F9750[]          = "inst != NULL";
char IN_NEQ_NULL_5F978C[]            = "in != NULL";
char IN_NEQ_NULL_5F97C4[]            = "in != NULL";
char J_NEQ_ODIR_END_5F9714[]         = "j != ODIR_END";
char KOELSCH_5F95D4[]                = "koelsch";
char KOLSCH_5F95DC[]                 = "kolsch";
char KOELSCH_5F9620[]                = "koelsch";
char OBJECT_C_5F9580[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F95E4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F9628[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F9670[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F96AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F96E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F9724[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F9760[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
char OBJECT_C_5F9798[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";

/* game_CutsceneActive_7041CF -- real (uint8_t) in game.lib (game_shared_globals.c). */

/* ------------------------------------------------------------------ */
/*  Downward callees                                                  */
/* ------------------------------------------------------------------ */

/*
 * downscale_HalveRGB24_469130 is defined by downscale.lib
 * (main/downscale/src/downscale.c) and declared in downscale/downscale.h.
 */
