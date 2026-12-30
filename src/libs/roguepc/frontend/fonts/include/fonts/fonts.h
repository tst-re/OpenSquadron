/**
 * @file fonts/fonts.h
 * @brief Public API for the bitmap-font subsystem.
 *
 * 36 functions across 5 TUs:
 *   - core (`fonts_core.c`): init / accessors / pool state.
 *   - layer (`fonts_layer.c`): SetupLayer + LayoutText + SetLayerAlpha
 *     -- the per-string layout pass + the alpha-swap mechanism.
 *   - instance (`fonts_instance.c`): two-layer crossfade text.
 *   - glyph (`fonts_glyph.c`): animated text + cursor layer.
 *   - resource (`fonts_resource.c`): @c LoadDefinition + @c LoadFxMaterials
 *     -- font textures, per-glyph materials, layers and pools.
 *
 * The 12 @c font_definition slots (font_*_5EE...5EF...) live as
 * statics in `fonts_core.c`, seeded with the binary's static initial
 * values (count / xSize / ySize / letters / name / lineHeight /
 * charSpacing / lineSpacing / charWidths[]). @c LoadDefinition fills in
 * the runtime fields.
 *
 * Original source file: fonts.c (binary, frontend tree).
 */

#pragma once

#include <stdint.h>

#include <stdbool.h>
#include "fonts/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Init / definitions / mapping                                       */
/* ================================================================== */

/**
 * @brief Zero the 12 font slots.
 */
void fonts_InitDefinitions_432D40(void);

/**
 * @brief Return @c font.mapping.
 */
struct font_mapping *fonts_GetMapping_432E3A(uint8_t fontIndex);

/**
 * @brief Build the 256-entry ASCII -> glyph-index lookup.
 */
void fonts_BuildMapping_4338D7(uint8_t fontId);

/**
 * @brief Clear material + mapping pointers.
 */
void fonts_ResetDefinition_433C1B(uint16_t fontId);

/**
 * @brief Load font textures + create solid+alpha materials per char, allocate layers and pools.
 * @details A file "fonts/<name>" that is missing, cannot be read or is too short for the glyphs of the font ends the
 *          program. A smaller size "fonts/<name>_mm<n>" may be missing: the font then has only the sizes before it.
 */
void fonts_LoadDefinition_432E5A(struct layers_pool *layersPool,
                                 uint16_t            fontId,
                                 uint16_t            numLayers,
                                 uint16_t            poolSize);

/**
 * @brief Create the 6 FX-glyph materials.
 */
void fonts_LoadFxMaterials_4339A3(char alphaOnly);

/* ================================================================== */
/*  Layer state                                                        */
/* ================================================================== */

/**
 * @brief Set RGB on a font layer.
 */
void fonts_SetLayerColor_433C82(uint16_t                  fontId,
                                uint16_t                  layerIndex,
                                struct hal_color_rgba    *rgb);

/**
 * @brief Swap layerMap between solid and alpha mat IDs.
 */
void fonts_SetLayerAlpha_433D0E(uint16_t fontId, uint16_t layerIndex, uint8_t alpha);

/**
 * @brief Scale a layer + recenter around layerPositions[idx].
 * @details Returns the vertical shift.
 */
float fonts_SetLayerScale_434073(uint16_t fontId, uint16_t layerIndex, float scale);

/**
 * @brief Return @c font.layers[idx].
 */
struct layer *fonts_GetLayer_434254(uint16_t fontId, uint16_t layerIndex);

/**
 * @brief Insert every layer of a font into its layers pool with the given sort key.
 */
void fonts_InsertLayers_43429A(uint16_t fontId, uint8_t priority);

/**
 * @brief Bind layer to pool slices + lay out text + store base position.
 */
void fonts_SetupLayer_43432A(uint16_t fontId,
                             char    *text,
                             uint16_t layerIndex,
                             int16_t  x,
                             int16_t  y);

/**
 * @brief Walk text + populate layerMap + offsets. Word wrap overwrites spaces in @p text.
 *
 * Original: fonts.c
 */
void fonts_LayoutText_434518(uint16_t      fontId,
                             struct layer *layer,
                             unsigned int  maxLen,
                             char         *text,
                             int16_t       x,
                             int16_t       y);

/* ================================================================== */
/*  Layout state setters                                               */
/* ================================================================== */

/**
 * @brief Line-start callback or 0.
 */
int16_t fonts_GetLineStartX_434AD4(int16_t cursorY);

/**
 * @brief Set global @c fonts_layoutFlags / alignWidth / wrapWidth.
 */
void fonts_SetLayoutFlags_434B08(char flags, int16_t alignWidth, int16_t wrapWidth);

/**
 * @brief Set the line-start callback function.
 */
void fonts_SetLineStartCallback_436309(fonts_line_start_cb callback);

/**
 * @brief Set tab-stop array on a font.
 */
void fonts_SetTabStops_436316(uint16_t fontId, int16_t *tabStops, uint8_t tabStopCount);

/**
 * @brief Clear tab-stop array.
 */
void fonts_ClearTabStops_436370(uint16_t fontId);

/**
 * @brief Total per-line advance = lineHeight + lineSpacing.
 */
int fonts_GetLineAdvance_43646E(uint16_t fontId);

/**
 * @brief Return @c font.ySize.
 */
uint16_t fonts_GetHeight_436182(uint16_t fontId);

/**
 * @brief Per-character pixel width from charWidths.
 */
int16_t fonts_GetCharWidth_4360DC(uint16_t fontId, uint8_t letter);

/* ================================================================== */
/*  Material lookups                                                   */
/* ================================================================== */

/**
 * @brief Reverse-lookup solid mat ID by char.
 */
uint16_t fonts_GetSolidMatId_435F43(uint16_t fontId, uint8_t letter);

/**
 * @brief Reverse-lookup alpha mat ID (with FX fallback for control 1..6).
 */
uint16_t fonts_GetAlphaMatId_435FE9(uint16_t fontId, uint8_t letter);

/**
 * @brief Reverse-lookup width by mat ID.
 *
 * Original: fonts.c
 */
int16_t fonts_GetWidthByMatId_4361C8(uint16_t fontId, uint16_t matId);

/* ================================================================== */
/*  Crossfade text instance (font_instance)                            */
/* ================================================================== */

struct font_instance *fonts_CreateInstance_434B2B(uint16_t fontId,
                                                  char    *text,
                                                  uint8_t  fadeSpeed,
                                                  uint16_t layerIndex,
                                                  int16_t  x,
                                                  int16_t  y);

void fonts_SwapInstanceText_434C53(struct font_instance *fi, char *text);

struct layer *fonts_GetInstanceActiveLayer_434D59(struct font_instance *fi);

struct layer *fonts_GetInstanceInactiveLayer_434D81(struct font_instance *fi);

void fonts_UpdateInstance_434DB0(struct font_instance *fi, float alpha, float deltaTime);

int fonts_IsInstanceFading_434EFB(struct font_instance *fi);

/* ================================================================== */
/*  Animated glyph layer + cursor                                      */
/* ================================================================== */

struct font_glyph_layer *fonts_CreateGlyphLayer_434F0D(uint16_t fontId,
                                                       uint8_t  charsPerSec,
                                                       uint8_t  layerIndex,
                                                       int16_t  x,
                                                       int16_t  y,
                                                       uint8_t  alpha,
                                                       float    scale);

void fonts_SetGlyphText_43510B(struct font_glyph_layer *gl,
                               char                    *text,
                               uint8_t                  glowLen);

char fonts_UpdateGlyph_4351EF(struct font_glyph_layer *gl, float deltaTime);

bool fonts_IsGlyphIdle_435C51(struct font_glyph_layer *gl);

void fonts_StartGlyphScroll_435CA0(struct font_glyph_layer *gl);

struct font_cursor_layer *fonts_CreateCursorLayer_435CD2(int16_t xSize, int16_t ySize);

/* ================================================================== */
/*  Storage globals (bodies in fonts_core.c / fonts_glyph.c)           */
/* ================================================================== */

/** @brief 12 font slots ('A'..'L'). Original: 0x5EF920. */
extern struct font_definition *fonts_Definitions_5EF920[12];

/** @brief Layout flag masks: 0x02 = center, 0x04 = word wrap, 0x08 =
 *  line-start callback, 0x10 = right-align. Original: 0x6477BC. */
extern char fonts_layoutFlags_6477BC;

/** @brief Center/right alignment width. Original: 0x6477E4. */
extern int16_t fonts_alignWidth_6477E4;

/** @brief Word-wrap column. Original: 0x6477B8. */
extern int16_t fonts_wrapWidth_6477B8;

/** @brief Optional line-start X callback (NULL = use 0). Original: 0x6477C0. */
extern fonts_line_start_cb fonts_lineStartCallback_6477C0;

/** @brief FX-glyph (control chars 1..6, index = char - 1) material ids,
 *  advance widths and offsets. Originals: 0x6477C8 / 0x6477D8 / 0x5EEA58 /
 *  0x5EEA60. */
extern uint16_t                fonts_fxMatIdsAlpha_6477C8[6];
extern uint16_t                fonts_fxMatIdsSolid_6477D8[6];
extern char                    fonts_fxCharWidths_5EEA58[6];
extern struct font_char_offset fonts_fxCharOffsets_5EEA60[6];

/** @brief Placeholder text (all NUL) for new glyph layers. Original: 0x6477E8. */
extern char fonts_emptyText_6477E8[8];

#ifdef __cplusplus
}
#endif
