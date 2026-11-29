/**
 * @file tileCache_pending_externs.c
 * @brief Assertion message and source-file strings of tile_cache.c.
 *
 * The other globals tileCache.lib uses are defined elsewhere and resolved
 * at the final executable link:
 *   - world_hmap_703FA0, world_CurrentMapNode_703DCC, world_MapNode_703F8C:
 *     world.lib (world_globals.c);
 *   - tileLight_CNorm* / tileLight_DColBuf* buffers (allocated and freed
 *     here by tileCache_Init_4CF5E0 / tileCache_Shutdown_4CF964):
 *     tileLight.lib (tileLight_globals.c).
 *
 * Original source file: tile_cache.c
 * (D:\Scoundrel\Code\RoguePC\src\world\tile_cache.c)
 */

#include <stdint.h>

#include "tileCache/tileCache.h"
#include "internal/tileCache_internal.h"

/* -------------------------------------------------------------------- */
/*  Assertion message / source-file strings (values from the EXE).       */
/* -------------------------------------------------------------------- */
const char TILE_CACHE_C_602564[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\tile_cache.c";
const char CACHED_TILES_POOL_NEQ_NULL_602598[] = "cached_tiles_pool != NULL";
const char TILE_CACHE_C_6025B4[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\tile_cache.c";
const char CNORM_POOL_NEQ_NULL_6025E8[]       = "cnorm_pool != NULL";
const char TILE_CACHE_C_6025FC[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\tile_cache.c";
const char CNORM_FREE_NEQ_NULL_602630[]       = "cnorm_free != NULL";
const char TILE_CACHE_C_602644[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\tile_cache.c";
const char TILE_DCOL_BUFS_0_NEQ_NULL_602678[] = "tile_dcol_bufs[0] != NULL";
