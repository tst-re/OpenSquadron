/**
 * @file tileLight_globals.c
 * @brief Definitions of the globals owned by tileLight.lib: the CNorm
 *        normal-pool free stack, pool, top and capacity, the two dynamic
 *        vertex-colour buffers, and the module's assertion strings.
 *
 * The CNorm / colour-buffer globals lie past the raw-data end of the EXE
 * .data section (0x645C00), so the loader zero-fills them; they are
 * zero-initialised here to match the shipped load image.
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include "internal/tileLight_internal.h"

/** @brief CNorm free stack: u16 indices of free 5-vector blocks in the CNorm pool. */
uint16_t *tileLight_CNormFreeStack_70400C = NULL;

/** @brief Number of 25-vertex dynamic colour buffers per frame half. */
int tileLight_DColBufCount_704010 = 0;

/** @brief Dynamic vertex-colour buffers, one per frame parity. */
struct hal_color_rgba *tileLight_DColBufs_704018[2] = { 0 };

/** @brief Number of slots the CNorm free stack can hold. */
int tileLight_CNormFreeCapacity_704020 = 0;

/** @brief Backing math_vec3 array of the cached tile vertex normals. */
struct math_vec3 *tileLight_CNormPool_704024 = NULL;

/** @brief Top-of-stack cursor (count of free blocks) of the CNorm free stack. */
uint16_t tileLight_CNormFreeTop_70402C = 0;

/* tileLight_DColBufFree_704028 / tileLight_DColBufCurrent_704030 have their
 * single storage in world.lib (world_globals.c). */

/** @brief Source file name of the module assertions. */
char TILE_LIGHT_C_602694[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\tile_light.c";

/** @brief Assertion text of tileLight_HandleMessage_4D40E1 (MSG_EVENT_INIT). */
char SIZEOF_DLIGHT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_6026C8[] = "sizeof(DLIGHT_VARS) <= OBJ_UMEM_SMALL_SIZE";
