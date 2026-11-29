#pragma once

/**
 * @file lod_distances.h
 * @brief The app-owned LOD distance row type (@c app_lod_distances).
 *
 * Split out of app/app.h so that modules which only need this type (world.lib
 * installs one row as its active LOD table) can see it without pulling in
 * <windows.h> and the rest of the app.lib surface. app/app.h includes this
 * header, so both spellings name the one definition.
 *
 * Original source file: app.c.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief One row of squared LOD-switch distances (6 tiers).
 *
 * Each entry is a squared world-space distance; terrain LOD selection compares
 * the camera distance against these. Original: app_lod_distances (typelib 318).
 * Original global: app_LODDistanceTable_5F9940 (app.c @ 0x5F9940, 6 rows).
 */
typedef struct app_lod_distances {
    float dist0_sq;   /* +0x00 */
    float dist1_sq;   /* +0x04 */
    float dist2_sq;   /* +0x08 */
    float dist3_sq;   /* +0x0C */
    float dist4_sq;   /* +0x10 */
    float dist5_sq;   /* +0x14 */
} app_lod_distances;
_Static_assert(sizeof(app_lod_distances) == 24, "app_lod_distances must be 24 bytes");
_Static_assert(offsetof(app_lod_distances, dist5_sq) == 0x14, "app_lod_distances.dist5_sq must be at +0x14");

#ifdef __cplusplus
}
#endif
