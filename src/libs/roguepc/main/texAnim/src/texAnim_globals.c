/*
 * texAnim data + assertion-message globals (tex_anim.c).
 *
 * The three tables live in .bss (zero at startup). The assert-message
 * strings are the original .data contents at 0x5FC46C..0x5FC520.
 */

#include "texAnim/texAnim.h"
#include "internal/texAnim_internal.h"

/* tex_anim.c globals. */
int                          texAnim_TAnimCount_64C1A8;
struct texAnim_slot         *texAnim_TAnimTab_64C1AC;
struct texAnim_palette_cycle texAnim_PaletteCycles_64C1B0[8];

/* Assertion message strings (tex_anim.c). */
char TEX_ANIM_C_5FC46C[]     = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c";
char TANIM_TAB_NULL_5FC49C[] = "tanim_tab != NULL";
char TEX_ANIM_C_5FC4B0[]     = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c";
char DATA_NEQ_NULL_5FC4E0[]  = "data != NULL";
char TEX_ANIM_C_5FC4F0[]     = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c";
char TA_BUF_NULL_5FC520[]    = "ta->buf != NULL";
