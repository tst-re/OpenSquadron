/**
 * @file radar_data.c
 * @brief radar.lib module-owned globals + read-only string / table
 *        literals.
 *
 * Original source file: radar.c (D:\Scoundrel\Code\RoguePC\src\main\radar.c)
 */

#include <stdint.h>

#include "radar/radar.h"
#include "internal/radar_internal.h"

/* ================================================================== */
/*  Module state globals                                               */
/* ================================================================== */

/** @brief Radius of the near-object count in radar_PaintMessageDots_476A58 (0.25; songMgr sets 0.7225). */
float radar_TrackedMessageRadius_5F9A30 = 0.25f;

/**
 * @brief Message groups painted on the radar: (message group index,
 *        marker palette index) pairs, ended by group 0xFF. 18 bytes.
 */
struct radar_message_group radar_MessageGroups_5F9A38[9] =
{
    { 25u, 12u },
    { 23u, 12u },
    { 18u, 13u },
    { 19u, 12u },
    { 20u, 13u },
    { 22u, 13u },
    { 24u, 13u },
    { 21u, 14u },
    { 255u, 0u }
};

/**
 * @brief Radar texture palette -- 16 RGB entries, selected when
 *        l3d_VisibilityFlags_704D24 & 0x200 is clear.
 *
 * The 64x64 tile bitmap is 4 bpp: entries 0..11 are the dark-to-light
 * height ramp, 12..15 the marker colours (red, green, blue, white).
 */
uint8_t radar_Palette_5F9A50[16][3] =
{
    { 0x00, 0x00, 0x00 }, { 0x16, 0x16, 0x16 }, { 0x2A, 0x2A, 0x2A }, { 0x3F, 0x3F, 0x3F },
    { 0x55, 0x55, 0x55 }, { 0x6A, 0x6A, 0x6A }, { 0x7F, 0x7F, 0x7F }, { 0x94, 0x94, 0x94 },
    { 0xAA, 0xAA, 0xAA }, { 0xBF, 0xBF, 0xBF }, { 0xD4, 0xD4, 0xD4 }, { 0xE9, 0xE9, 0xE9 },
    { 0xFF, 0x00, 0x00 }, { 0x00, 0xFF, 0x00 }, { 0x00, 0x00, 0xFF }, { 0xFF, 0xFF, 0xFF }
};

/**
 * @brief Radar texture palette with the grey ramp inverted, selected when
 *        l3d_VisibilityFlags_704D24 & 0x200 is set. Same marker colours.
 */
uint8_t radar_PaletteInverted_5F9A80[16][3] =
{
    { 0xE9, 0xE9, 0xE9 }, { 0xD4, 0xD4, 0xD4 }, { 0xBF, 0xBF, 0xBF }, { 0xAA, 0xAA, 0xAA },
    { 0x94, 0x94, 0x94 }, { 0x7F, 0x7F, 0x7F }, { 0x6A, 0x6A, 0x6A }, { 0x55, 0x55, 0x55 },
    { 0x3F, 0x3F, 0x3F }, { 0x2A, 0x2A, 0x2A }, { 0x16, 0x16, 0x16 }, { 0x00, 0x00, 0x00 },
    { 0xFF, 0x00, 0x00 }, { 0x00, 0xFF, 0x00 }, { 0x00, 0x00, 0xFF }, { 0xFF, 0xFF, 0xFF }
};

/** @brief Registered radar-region count (0..32). */
int16_t radar_BoxRegistryCount_64B9C0;

/** @brief Per message-group near-object counts written by radar_PaintMessageDots_476A58. */
int16_t radar_CategoryDotCounts_64B9C8[8];

/** @brief The radar-state singleton set by radar_Init_475533. */
struct radar_state *radar_State_64B9D8;

/** @brief Per-level table of registered radar regions. */
struct radar_region *radar_BoxRegistry_64B9E0[32];

/* ================================================================== */
/*  Read-only string literals                                          */
/* ================================================================== */

char RADAR_DISP_5F9AB0[]  = "radar_disp";
char OV_OV_RDIR_PATH_5F9ABC[] = "ov/ov_rdir";
char CKP_RA_5F9AC8[]      = "ckp_ra";
char RADAR_C_5F9AD0[]     = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\radar.c";
char SNODE_FN_VERTEX_NUM_EQ_9_5F9AFC[] = "snode->fn->vertex_num==9";
