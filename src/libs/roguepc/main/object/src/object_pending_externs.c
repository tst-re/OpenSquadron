/**
 * @file object_pending_externs.c
 * @brief Placeholder definitions object.lib must supply so it links in
 *        isolation while the modules that will own these symbols are
 *        still unported.
 *
 *  - Assertion / log message string constants (owned by object.c in the
 *    binary; the real text is kept for parity).
 *  - @c game_CutsceneActive_7041CF: a game-state flag object reads in
 *    the visibility path. Owned by the game module in the binary; the
 *    game slice that defines it has not landed, so object.lib provides
 *    the storage for now (initial value 255, matching the binary).
 *
 * Remove each stub / placeholder as its owning module lands.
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
/*  Unported downward callees                                         */
/* ------------------------------------------------------------------ */

/*
 * downscale_HalveRGB24_469130 -- landed. The no-op stub that used to sit
 * here was removed when the downscale module was ported; the real
 * implementation lives in src/libs/downscale/src/downscale.c and is
 * declared in downscale/downscale.h. object.lib now links against
 * downscale.lib via <ProjectReference>.
 */
