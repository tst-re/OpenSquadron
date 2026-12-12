#pragma once

/**
 * @file title/title_splash.h
 * @brief Public surface of the copyright splash screen, the medal-material
 *        specular light installer and the two-part craft TRS builder.
 *
 * Namespace prefix: title_
 * Original source file: title.c (binary).
 */

#include <stdint.h>

struct hal_object;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Per-platform 10-line copyright string set.
 *
 * 40 B per entry (10 char *). Index [0] = PC, index [1] = N64.
 * Differences:
 *   - line 0:  '%' (PC trademark glyph) vs '^' (N64).
 *   - line 4:  "registered trademark" (PC) vs "trademark" (N64).
 *
 * Control codes ('%', '^', '$', '&') in strings map via
 * @c fonts_fxMatIdsSolid_6477D6[1..6] to FX glyphs (yellow_bnt /
 * m_bronze / m_silver / m_gold / tm / r).
 */
struct app_copyright_block
{
    const char *lines[10];
};

/**
 * @brief The copyright lines shown by title_SetupCopyrightScreen_45B6F9 ([0] PC, [1] N64).
 *
 * Not stored in the repository: the application fills the line pointers at start from the player's game
 * executable, or with placeholder text (exedata library), before the title screens run.
 */
extern struct app_copyright_block app_CopyrightStrings_5F2ED0[2];

/**
 * @brief Head of the end-credits markup script read by the credits scroller.
 *
 * Not stored in the repository: the application points it at the script in the player's game executable, or at
 * placeholder text (exedata library), before the title screens run.
 */
extern const char *CREDITS_5EB3DC;

/**
 * @brief Configure the copyright overlay (font slot 9, 10 text layers).
 */
void title_SetupCopyrightScreen_45B6F9(void);

/**
 * @brief Initialise the splash scene (640x480 / 45 deg view, black clear, 16-layer overlay pool, font
 *        slot 9).
 */
void title_InitSplashScene_45B612(void);

/**
 * @brief Copyright splash screen loop: fade in, hold, fade out, drain audio.
 * @param unused Pushed by game_RunFrontend_43C230, never read.
 *
 * Quirk: remainingPages (start 6) is decremented on every fade-out frame whose alpha goes below 0
 *        (alpha is reset to 0 the same frame), so after the single fade-out the loop runs 6 more frames
 *        at alpha 0 and exits: the screen fades in, holds and fades out once.
 */
void title_ShowIntroSplash_45B1F2(int unused);

struct object_part;
struct hob_node;
struct math_matrix4x3;

/**
 * @brief Install a medal material's per-vertex specular light.
 * @param medalLayer HAL object of this medal layer (title_MedalLayerObjects_649840).
 * @param xform Medal's local-to-world matrix.
 * @param lightPos Source light position (untransformed).
 * @param intensity Intensity multiplier for this light.
 * @details Walks the medal mesh's face list (the layer's meshGroupList block), transforming +
 *          normalizing each referenced face normal (cached in a 64-entry scratch table keyed by vertex
 *          index) and each referenced vertex position, computing a reflection vector against @p
 *          lightPos, and writing the resulting specular intensity (fixed-point, scale 4096) into the
 *          face's vertex-light slots.
 *
 * Original: title.c
 */
void title_InstallMedalLight_45AF08(struct hal_object *medalLayer, struct math_matrix4x3 *xform,
                                    float *lightPos, float intensity);

/**
 * @brief Build the left/right TRS matrices for a two-part craft model (e.g. a fly-by ship's body +
 *        canopy) from their HOB scene nodes, mirroring the Z rotation for the second part.
 * @param partA Output: part A's world matrix (object_part.matrix).
 * @param partB Output: part B's world matrix (object_part.matrix).
 * @param srcNodeA Source HOB node for part A.
 * @param srcNodeB Source HOB node for part B.
 * @param zRotationDegrees Z rotation applied to part A (negated for part B).
 * @details For each part: identity, optional pre-translate (-translate), optional scale, optional
 *          quaternion rotation, a Z rotation (negated for part B), then either the combined
 *          post-translate (translate + altTranslate), the plain translate, or the plain altTranslate,
 *          depending on the node's TRANSLATE / DOUBLE_TRANSLATE flag combination.
 *
 * Original: title.c
 */
void title_BuildCraftTransforms_447483(struct object_part *partA, struct object_part *partB,
                                       struct hob_node *srcNodeA, struct hob_node *srcNodeB,
                                       float zRotationDegrees);

#ifdef __cplusplus
}
#endif
