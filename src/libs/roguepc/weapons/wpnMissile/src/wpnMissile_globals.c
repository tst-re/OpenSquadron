/**
 * @file wpnMissile_globals.c
 * @brief wpnMissile.lib-owned data: the camera fly-by sound-channel pool
 *        (four 3D sources + a free-list stack), the missile LOD depth table,
 *        the cluster-child scale, and the module's assertion / source-path
 *        string constants.
 *
 * Data declarations of wpn_missile.c
 * (D:\Scoundrel\Code\RoguePC\src\weapons\wpn_missile.c). The channel pool is
 * zero-initialised BSS state, reset each level by wpnMissile_InitChannelPool.
 * Assertion / source-path strings keep their exact byte size.
 */

#include <stdint.h>
#include "internal/wpnMissile_internal.h"

/* ================================================================== */
/*  Camera fly-by sound-channel pool                                  */
/* ================================================================== */

/** @brief Free-list stack top index (0..4). Original: wpnMissile_ChannelStackTop_64C600. */
uint8_t wpnMissile_ChannelStackTop_64C600;

/** @brief Four shared 3D fly-by loop sources (sound 51). Original: wpnMissile_Sources_64C608. */
struct snd_3dSource wpnMissile_Sources_64C608[4];

/** @brief Free-list stack of channel indices. Original: wpnMissile_ChannelStack_64C718. */
uint8_t wpnMissile_ChannelStack_64C718[4];

/* ================================================================== */
/*  wpnMissile rodata at 0x601FB0..0x601FB8                            */
/* ================================================================== */

/** @brief LOD switch-depth table of the missile render instance (2.0, 0.0).
 *  The handler stores its address into renderInstance->header.lodDepths.
 *  Original: wpnMissile_LodDepths_601FB0. */
float wpnMissile_LodDepths_601FB0[2] = { 2.0f, 0.0f };

/** @brief Cluster-missile child model scale (0.5, 0.5, 0.5). Original: wpnMissile_ClusterChildScale_601FB8. */
math_vec3 wpnMissile_ClusterChildScale_601FB8 = { 0.5f, 0.5f, 0.5f };

/* ================================================================== */
/*  Assertion source-file + condition-message constants (blank-sized) */
/* ================================================================== */

char WPN_MISSILE_C_601FC4[52] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\wpn_missile.c";
char SIZEOF_MISSILE_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_601FF8[44] = "sizeof(MISSILE_VARS) <= OBJ_UMEM_SMALL_SIZE";
char WPN_MISSILE_C_602024[52] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\wpn_missile.c";
char MV_INST_NEQ_NULL_602058[17] = "mv->inst != NULL";
char WPN_MISSILE_C_60206C[52] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\wpn_missile.c";
char OBJ_POOL_NEQ_NULL_6020A0[20] = "obj->common != NULL";
char WPN_MISSILE_C_6020B4[52] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\wpn_missile.c";
char MC_MAXACTIVETIME_GTEQ_ZERO_6020E8[26] = "mc->MaxActiveTime >= 0.0f";
