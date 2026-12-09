/**
 * @file fonts_layer.c
 * @brief @c SetupLayer (per-string layout pass) + @c LayoutText
 *        (string -> tile array) + @c SetLayerAlpha (the swap
 *        mechanism that toggles a layer's tiles between solid + alpha
 *        material IDs).
 *
 * Original source file: fonts.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "fonts/fonts.h"
#include "layers/layers.h"

/* ================================================================== */
/*  SetupLayer                                                         */
/* ================================================================== */

void fonts_SetupLayer_43432A(uint16_t fontId,
                             char    *text,
                             uint16_t layerIndex,
                             int16_t  x,
                             int16_t  y) {
    struct font_definition *f;
    struct layer           *l;

    assert(fontId < 12u && "fonts_SetupLayer: fontId < FONTS_MAX_FONTS");
    f = fonts_Definitions_5EF920[fontId];
    assert(layerIndex <= f->maxLayers - 1
           && "fonts_SetupLayer: layer_num <= f->MaxLayers-1");

    f->activeLayers      |= 1 << layerIndex;
    f->layerIsSolid[layerIndex] = f->hasSolid;

    l = f->layers[layerIndex];
    assert(l != NULL && "fonts_SetupLayer: layer must be allocated");

    l->offsets  = &f->offsetPool[layerIndex * f->poolCapacity];
    l->layerMap = &f->materialPool[layerIndex * f->poolCapacity];

    fonts_LayoutText_434518(fontId, l, f->poolCapacity, text, x, y);

    if (f->layersPool) {
        layers_SetVisible_43A922(f->layersPool, f->layers[layerIndex],
                                 (char)(l->xTileCount != 0));
    }
    if (!f->hasSolid) {
        l->properties |= 1u;
    }
    f->layerPositions[layerIndex].x = x;
    f->layerPositions[layerIndex].y = y;
}

/* ================================================================== */
/*  LayoutText -- the 200-line string walker                           */
/* ================================================================== */

void fonts_LayoutText_434518(uint16_t      fontId,
                             struct layer *layer,
                             unsigned int  maxLen,
                             char         *text,
                             int16_t       x,
                             int16_t       y) {
    (void)maxLen;
    struct font_definition   *f;
    uint16_t                 *layerMap;
    struct layer_tile_offset *offsets;
    uint16_t                  glyphWidth;
    int16_t                   cursorX;
    int16_t                   cursorY;
    uint8_t                   tabIndex;
    unsigned int              tileCount;
    int                       readPos;
    uint8_t                   ch;
    uint8_t                   charIndex;
    uint16_t                  matId;
    int16_t                   lineWidth;
    int16_t                   lineEnd;
    unsigned int              lineStart;
    int16_t                   i;

    assert(fontId < 12u && "fonts_LayoutText: fontId < FONTS_MAX_FONTS");
    f = fonts_Definitions_5EF920[fontId];

    layerMap  = layer->layerMap;
    offsets   = layer->offsets;
    tabIndex  = 0;
    cursorY   = 0;
    tileCount = 0;
    readPos   = 0;
    cursorX   = fonts_GetLineStartX_434AD4(0);

    for (;;) {
        ch = (uint8_t)text[readPos++];
        switch (ch) {
        case 0u:
            assert(tileCount <= maxLen && "fonts_LayoutText: c <= max_len");
            layer->xTileCount = (uint16_t)tileCount;
            layer->left       = (float)x;
            layer->top        = (float)y;
            if ((fonts_layoutFlags_6477BC & 0x12) != 0) {
                /* Per-line alignment pass: a line is a run of tiles whose
                 * x keeps increasing; it is shifted by
                 * (alignWidth - lineWidth), halved when 0x02 (center). */
                for (lineStart = 0; lineStart < tileCount; lineStart = (unsigned int)lineEnd) {
                    lineEnd = (int16_t)lineStart;
                    while ((unsigned int)lineEnd < tileCount) {
                        unsigned int prevEnd = (unsigned int)lineEnd++;
                        if (prevEnd < tileCount - 1
                            && offsets[lineEnd].x <= offsets[lineEnd - 1].x) {
                            break;
                        }
                    }
                    lineWidth = (int16_t)(offsets[lineEnd - 1].x
                              + fonts_GetWidthByMatId_4361C8(fontId,
                                                             layerMap[lineEnd - 1]));
                    for (i = (int16_t)lineStart; i < lineEnd; ++i) {
                        offsets[i].x = (int16_t)(offsets[i].x
                                       + (fonts_alignWidth_6477E4 - lineWidth)
                                       / (((fonts_layoutFlags_6477BC & 2) != 0) + 1));
                    }
                }
            }
            return;

        case 9u:    /* tab */
            if (f->tabStops) {
                cursorX = f->tabStops[tabIndex];
                if (tabIndex < f->tabStopCount - 1) {
                    ++tabIndex;
                }
            }
            continue;

        case 0xAu:  /* newline */
            cursorY  = (int16_t)(cursorY + f->lineSpacing + f->lineHeight);
            cursorX  = fonts_GetLineStartX_434AD4(cursorY);
            tabIndex = 0;
            continue;

        case 0x20u: /* space */
            cursorX = (int16_t)(cursorX + f->spaceAdjust
                                + f->charSpacing + f->xSize);
            continue;

        case 0x7Eu: /* '~' */
            ++cursorY;
            cursorX  = fonts_GetLineStartX_434AD4(cursorY);
            tabIndex = 0;
            continue;

        default:
            if (ch < 0x20u) {
                if (ch > 6u) {
                    cursorX = (int16_t)(cursorX + f->charSpacing + f->xSize);
                    continue;
                }
                /* FX glyph (control chars 1..6). */
                layerMap[tileCount]   = (uint16_t)fonts_fxMatIdsSolid_6477D8[ch - 1];
                offsets[tileCount].x  = (int16_t)(fonts_fxCharOffsets_5EEA60[ch - 1].x + cursorX);
                offsets[tileCount].y  = (int16_t)(fonts_fxCharOffsets_5EEA60[ch - 1].y + cursorY);
                cursorX = (int16_t)(cursorX + f->charSpacing
                                    + fonts_fxCharWidths_5EEA58[ch - 1]);
            } else {
                charIndex = f->mapping->value[ch];
                if (charIndex == 255) {
                    cursorX = (int16_t)(cursorX + f->charSpacing + f->xSize);
                    continue;
                }
                if (f->useSolid) {
                    matId = f->materialIdsSolid[charIndex];
                } else {
                    matId = f->materialIdsAlpha[charIndex];
                }
                layerMap[tileCount]   = matId;
                offsets[tileCount].x  = cursorX;
                offsets[tileCount].y  = cursorY;
                if (f->fixedWidth) {
                    glyphWidth = (uint16_t)f->xSize;
                } else {
                    glyphWidth = f->charWidths[charIndex];
                }
                cursorX = (int16_t)(cursorX + f->charSpacing + glyphWidth);
            }
            ++tileCount;
            if ((fonts_layoutFlags_6477BC & 4) != 0
                && cursorX > fonts_wrapWidth_6477B8) {
                /* Wrap: walk back to the previous space, drop the tiles
                 * of that word and turn the space into a line feed. The
                 * binary writes into the caller's string. */
                do {
                    if (f->mapping->value[(uint8_t)text[--readPos]] != 255) {
                        --tileCount;
                    }
                } while (text[readPos] != 32);
                text[readPos] = 10;
            }
            break;
        }
    }
}

/* ================================================================== */
/*  SetLayerAlpha                                                      */
/* ================================================================== */

void fonts_SetLayerAlpha_433D0E(uint16_t fontId, uint16_t layerIndex, uint8_t alpha) {
    struct font_definition   *f;
    struct layer             *l;
    unsigned int              i;
    unsigned int              j;
    unsigned int              k;
    unsigned int              m;
    unsigned int              n;
    unsigned int              ii;

    assert(fontId < 12u && "fonts_SetLayerAlpha: fontId < FONTS_MAX_FONTS");
    f = fonts_Definitions_5EF920[fontId];

    if (((1 << layerIndex) & f->activeLayers) == 0) {
        return;
    }

    if (alpha == 255 && f->hasAlpha) {
        alpha = (uint8_t)-2;
    }
    if (alpha == 255 && !f->hasSolid) {
        alpha = (uint8_t)-2;
    }

    l = fonts_GetLayer_434254(fontId, layerIndex);
    if (alpha == 255) {
        if (!f->layerIsSolid[layerIndex]) {
            for (i = 0; i < l->xTileCount; ++i) {
                /* Swap alpha->solid in this tile. */
                for (j = 0; j < f->count; ++j) {
                    if (l->layerMap[i] == f->materialIdsAlpha[j]) {
                        l->layerMap[i] = f->materialIdsSolid[j];
                        break;
                    }
                }
                /* FX fallback. */
                for (k = 0; k < 6; ++k) {
                    if (l->layerMap[i] == fonts_fxMatIdsAlpha_6477C8[k]) {
                        l->layerMap[i] = (uint16_t)fonts_fxMatIdsSolid_6477D8[k];
                        break;
                    }
                }
            }
            f->layerIsSolid[layerIndex] = 1;
        }
        l->properties &= ~1u;
    } else {
        if (f->layerIsSolid[layerIndex]) {
            for (m = 0; m < l->xTileCount; ++m) {
                /* Swap solid->alpha. */
                for (n = 0; n < f->count; ++n) {
                    if (l->layerMap[m] == f->materialIdsSolid[n]) {
                        l->layerMap[m] = f->materialIdsAlpha[n];
                        break;
                    }
                }
                for (ii = 0; ii < 6; ++ii) {
                    if (l->layerMap[m] == (uint16_t)fonts_fxMatIdsSolid_6477D8[ii]) {
                        l->layerMap[m] = fonts_fxMatIdsAlpha_6477C8[ii];
                        break;
                    }
                }
            }
            f->layerIsSolid[layerIndex] = 0;
        }
        l->properties |= 1u;
    }

    l->color.a = alpha;
    if (f->layersPool) {
        layers_SetVisible_43A922(f->layersPool, l, (char)(alpha && l->xTileCount));
    }
}
