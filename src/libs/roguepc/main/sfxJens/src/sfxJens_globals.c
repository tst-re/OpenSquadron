/**
 * @file sfxJens_globals.c
 * @brief sfxJens.lib owned mutable state + rodata: the white-tint colour, the
 *        init flag, the glow / splash / unused particle-action blocks, the FX
 *        cooldown timers, and the resource-name +
 *        assertion-message string constants.
 *
 * The mutable globals live in BSS in the original binary (the decompiler renders their
 * pre-Init contents as 0xFF fill); sfxJens_Init_482450 overwrites them at
 * startup. We declare them with C default (zero) initialisers -- Init runs
 * before any spawn helper is reachable, so the pre-Init contents are never
 * observed. sfxJens_Color_5FAED4 and sfxJens_initialized_64BC88 carry the
 * exported non-zero initialisers.
 *
 * Original source file: sfx_jens.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include "internal/sfxJens_internal.h"

/* ---- Mutable module state ---------------------------------------- */

/** @brief Default white RGBA tint handed to the wake spray. Original: sfxJens_Color_5FAED4 (0x5FAED4). */
sfx_rgba sfxJens_Color_5FAED4 = { 255u, 255u, 255u, 255u };

/** @brief One-shot init flag; every spawn helper short-circuits until set. Original: 0x64BC88. */
uint8_t sfxJens_initialized_64BC88 = 0u;

/** @brief Glow-particle action block (bound by SpawnSplashGlowEmitter). Original: 0x64BC90. */
particle_action_block sfxJens_glowAction_64BC90;

/** @brief Calamari ambient-drip burst cooldown timestamp. Original: 0x64BCB4. */
float sfxJens_calamariDripCooldown_64BCB4;

/** @brief Splash-particle action block (bound by splash / wake emitters). Original: 0x64BCB8. */
particle_action_block sfxJens_splashAction_64BCB8;

/** @brief Water-hit FX rate-limit timestamp. Original: 0x64BCDC. */
float sfxJens_waterHitCooldown_64BCDC;

/** @brief Wake-spawn rate-limit timestamp. Original: 0x64BCE0. */
float sfxJens_wakeSpawnCooldown_64BCE0;

/** @brief Third particle-action block, initialised by Init (accel {0, 1.5, 0}) and never bound to an emitter.
 *  Spans 0x64BCE8..0x64BD0B; the 4 bytes at 0x64BCE4 are unused. Original: sfxJens_unusedAction_64BCE8. */
particle_action_block sfxJens_unusedAction_64BCE8;

/* ---- Resource-name lookup strings ------------------------------- */

/* Retail bytes are the gsys resource-KEY form (sanitised '.'->'_',
 * '/' separators), NOT the on-disk filesystem path -- verified against
 * the EXE at 0x5FAED8/0x5FAF4C/0x5FAFB8. The dotted/backslash form the
 * port originally used ("gnrc.stuff\\wtrspray[.anm]") never splits on
 * '/', so gsys_FindResource compares the whole segment against the
 * top-level dir list and misses -> object_LoadModel size==0 -> NULL
 * instance -> hal_FindMaterialByName miss (0xFFFF) -> hal_FreeMaterial
 * OOB crash in sfxJens_Init. */
char GNRC_STUFF_WTRSPRAY_PATH_5FAED8[]     = "gnrc_stuff/wtrspray";
char WTRSPRAY_5FAEEC[]                      = "wtrspray";
char WATERWHITE_1_5FAEF8[]                  = "waterwhite_1";
char GNRC_STUFF_WTRSPRAY_ANM_PATH_5FAF4C[] = "gnrc_stuff/wtrspray_ANM";
char WATERWHITE_1_5FAF64[]                  = "waterwhite_1";
char WATERWHITE_1_5FAFD0[]                  = "waterwhite_1";
char GNRC_STUFF_WTRSPRAY_ANM_PATH_5FAFB8[] = "gnrc_stuff/wtrspray_ANM";
char WTRSPRAY_5FB028[]                      = "wtrspray";
char WTRSPRAY_5FB080[]                      = "wtrspray";
char WAKE_5FB17C[]                          = "wake";
char WAKE_5FB1C8[]                          = "wake";

/* ---- Assertion expression + source-path constants (never renamed) */

char SFX_JENS_C_5FAF08[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FAF74[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FAFE0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FB034[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FB08C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FB0D8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FB11C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FB184[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";

char ID_NEQ_HAL_MATERR_5FAF38[]                             = "id != HAL_MATERR";
char NEWID_NEQ_HAL_MATERR_5FAFA4[]                          = "newid != HAL_MATERR";
char ID_NEQ_TEX_ANIM_ERROR_5FB010[]                         = "id != TEX_ANIM_ERROR";
char WATER_INST_NORMAL_NEQ_NULL_5FB064[]                    = "water->inst.normal != NULL";
char WATER_INST_SIMPLE_NEQ_NULL_5FB0BC[]                    = "water->inst.simple != NULL";
char OBJ_DATA_5FB108[]                                      = "obj->data != NULL";
char SIZEOF_STRUCT_WAKE_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FB14C[] = "sizeof(struct WAKE_VARS) <= OBJ_UMEM_SMALL_SIZE";
char WAKE_INST_NEQ_NULL_5FB1B4[]                            = "wake->inst != NULL";
char WAKE_INST2_NEQ_NULL_5FB200[]                           = "wake->inst2 != NULL";
char PARENT_NEQ_NODE_NIL_5FB244[]                           = "Parent != NODE_NIL";

/* Assertion source-file constants (both cite sfx_jens.c). */
char SFX_JENS_C_5FB1D0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
char SFX_JENS_C_5FB214[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c";
