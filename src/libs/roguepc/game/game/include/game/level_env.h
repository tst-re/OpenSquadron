#pragma once

/**
 * @file level_env.h
 * @brief Per-level environment table of main.c: world/sky draw flags, sky
 *        camera parameters, horizon and clear colours, horizon-skirt depth.
 *
 * The table is read through the getters declared in game/game_mission_infra.h
 * (game_GetLevelWorldDrawFlagsA_46C925 .. game_GetLevelSkySkirtDepth_46CA64),
 * indexed by @c game_LevelState_704220.currentLevel.
 *
 * Original source file: main.c (D:\Scoundrel\Code\RoguePC\src\main\main.c).
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"   /* struct hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Per-level environment record (0x30 bytes).
 *
 * Original: game_level_env.
 */
struct game_level_env
{
    int                   field_00;            /**< +0x00. */
    int16_t               field_04;            /**< +0x04. */
    int16_t               field_06;            /**< +0x06. */
    int                   field_08;            /**< +0x08. */
    unsigned int          worldDrawFlags;      /**< +0x0C: hal draw flags of the world draw objects. */
    unsigned int          worldDrawFlagsCopy;  /**< +0x10: same values as worldDrawFlags; not read. */
    unsigned int          skyDomeFlags;        /**< +0x14: hal flags of the 8 sky-dome octant segments. */
    unsigned int          skySkirtFlags;       /**< +0x18: hal flags of the 8 horizon-skirt segments. */
    float                 skyCameraYOffset;    /**< +0x1C. */
    float                 skyCameraYDivisor;   /**< +0x20. */
    struct hal_color_rgba horizonColor;        /**< +0x24: skirt vertex colour. */
    struct hal_color_rgba clearColor;          /**< +0x28: frame clear colour (alpha not copied). */
    int16_t               skySkirtDepth;       /**< +0x2C: added to the lower skirt edge Y. */
    int16_t               field_2E;            /**< +0x2E. */
};
_Static_assert(sizeof(struct game_level_env) == 0x30, "game_level_env must be 48 bytes");
_Static_assert(offsetof(struct game_level_env, worldDrawFlags) == 0x0C, "game_level_env.worldDrawFlags at +0x0C");
_Static_assert(offsetof(struct game_level_env, horizonColor) == 0x24, "game_level_env.horizonColor at +0x24");
_Static_assert(offsetof(struct game_level_env, skySkirtDepth) == 0x2C, "game_level_env.skySkirtDepth at +0x2C");

/** @brief Per-level environment table (game_level_id 0..19). Original: 0x5F8EA8. */
extern struct game_level_env game_LevelEnvTable_5F8EA8[20];

#ifdef __cplusplus
}
#endif
