/**
 * @file animSystem_globals.c
 * @brief animSystem.lib owned globals: the named-animation cache and the
 *        assertion string constants.
 *
 * Original source file: AnimSystem.c
 * (D:\Scoundrel\Code\RoguePC\src\main\AnimSystem.c).
 */

#include "animSystem/animSystem.h"
#include "internal/animSystem_internal.h"

/* Named-animation cache (.bss, zero at load). */
struct animSystem_anim_cache_entry animSystem_AnimCache_64AB18[ANIMSYSTEM_CACHE_SLOTS];

/* ------------------------------------------------------------------ */
/*  rodata string constants (address order)                            */
/* ------------------------------------------------------------------ */

const char ANIM_SYSTEM_C_5F4D80[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\AnimSystem.c";
const char STRLEN_NAME_LT_32_5F4DB0[] = "strlen(Name) < 32";
const char ANIM_SYSTEM_C_5F4DC4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\AnimSystem.c";
const char J_NEQ_MINUS_ONE_5F4DF4[] = "j != -1";
const char ANIM_SYSTEM_C_5F4DFC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\AnimSystem.c";
const char ANIM_HANDLES_J_ASYS_HANDLE_NEQ_NULL_5F4E2C[] = "anim_Handles[j].asys_Handle != NULL";
