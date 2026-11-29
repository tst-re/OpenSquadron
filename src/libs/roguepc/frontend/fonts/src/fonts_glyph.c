/**
 * @file fonts_glyph.c
 * @brief Animated glyph-layer subsystem -- typewriter reveal,
 *        scroll dismiss, cursor layer creation.
 *
 * Original source file: fonts.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "fonts/fonts.h"
#include "gsys/memory.h"
#include "hal/material.h"
#include "hal/types.h"
#include "layers/layers.h"

/* Placeholder text used by @c CreateGlyphLayer to seed the layer
 * with no glyphs. Original: @c fonts_emptyText_6477E8 -- an 8-byte
 * global past .data's raw size, i.e. ZERO-filled at load (the 0xFF
 * initializer in the data export is an uninitialized-byte export
 * artifact). Must stay all-NUL: @c fonts_LayoutText_434518 stops at
 * the first NUL, giving an empty layout (xTileCount == 0) so
 * @c fonts_SetupLayer_43432A leaves the layer hidden. A non-NUL
 * seed here made LayoutText overrun into the adjacent "ZA_fnt"
 * string and render a stray green "ZA_" on the SELECT LEVEL
 * diorama. */
char fonts_emptyText_6477E8[8];

/* Cursor texture name pattern. Original: @c ZA_FNT_5F0630. */
static char fonts_cursorTexName[] = "ZA_fnt";

/* ================================================================== */
/*  CreateCursorLayer                                                  */
/* ================================================================== */

struct font_cursor_layer *fonts_CreateCursorLayer_435CD2(int16_t xSize, int16_t ySize) {
    struct hal_material        material;
    struct hal_tex_info        texInfo;
    struct font_cursor_layer  *cl;
    int16_t                    matId;

    /* Material descriptor. */
    material.type       = 1;
    material.index      = 0;
    material.ambient = 1.0f;
    material.diffuse  = 1.0f;
    material.specular       = 0;
    material.shininess    = 0;
    material.field_11   = 0;
    material.field_13   = 0;
    strcpy(material.name, "ZA_fnt");
    memset(&material.name[7], 0, 9);

    /* Texture descriptor. */
    memset(&texInfo, 0, 36);
    texInfo.name                   = fonts_cursorTexName;
    texInfo.width                  = 0;
    texInfo.height                 = 0;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.alphaMapScaleExp = 0;
    texInfo.texture_format.formatWord = 5;
    texInfo.transparentColorR     = 0;
    texInfo.transparentColorG     = 0;
    texInfo.transparentColorB     = 0;
    texInfo.transparentColorA               = 0;

    assert(xSize <= 64 && ySize <= 64
           && "fonts_CreateCursorLayer: xSize <= 64 && ySize <= 64");

    cl = (struct font_cursor_layer *)gsys_Malloc_5846F0(
            sizeof(struct font_cursor_layer), 0);
    assert(cl != NULL && "fonts_CreateCursorLayer: cursor alloc failed");
    memset(cl, 0, sizeof(*cl));

    texInfo.width  = xSize;
    texInfo.height = ySize;
    texInfo.data   = (uint8_t *)gsys_Malloc_5846F0((unsigned int)(ySize * xSize), 0);
    assert(texInfo.data != NULL
           && "fonts_CreateCursorLayer: texInfo.data alloc failed");
    memset(texInfo.data, 255, (size_t)(ySize * xSize));

    matId      = hal_CreateMaterial_5698B0(&material, &texInfo, 0);
    cl->matId  = (uint16_t)matId;
    assert(cl->matId != 0xFFFFu
           && "fonts_CreateCursorLayer: hal_CreateMaterial returned HAL_MATERR");

    gsys_free_584960(texInfo.data);

    cl->base.prev       = NULL;
    cl->base.next   = NULL;
    cl->base.yTileCount = 1;
    cl->base.xTileCount = 1;
    cl->base.top        = 0.0f;
    cl->base.left       = 0.0f;
    cl->base.yScale     = 1.0f;
    cl->base.xScale     = 1.0f;
    cl->base.zOffset   = 0.0f;
    cl->base.properties = 3;
    cl->base.layerMap   = &cl->matId;
    cl->base.offsets    = NULL;
    cl->base.color.a    = 0xFF;
    cl->base.color.b    = 0xFF;
    cl->base.color.g    = 0xFF;
    cl->base.color.r    = 0xFF;
    return cl;
}

/* ================================================================== */
/*  CreateGlyphLayer                                                   */
/* ================================================================== */

struct font_glyph_layer *fonts_CreateGlyphLayer_434F0D(uint16_t fontId,
                                                       uint8_t  charsPerSec,
                                                       uint8_t  layerIndex,
                                                       int16_t  x,
                                                       int16_t  y,
                                                       uint8_t  alpha,
                                                       float    scale) {
    struct font_definition  *f;
    struct font_glyph_layer *gl;

    assert(fontId < 12u && "fonts_CreateGlyphLayer: fontId < FONTS_MAX_FONTS");
    f  = fonts_Definitions_5EF920[fontId];

    gl = (struct font_glyph_layer *)gsys_Malloc_5846F0(
            sizeof(struct font_glyph_layer), 0);
    assert(gl != NULL && "fonts_CreateGlyphLayer: glyph-layer alloc failed");
    memset(gl, 0, sizeof(*gl));

    gl->fontId      = (uint8_t)fontId;
    gl->layerIndex  = layerIndex;
    gl->x           = x;
    gl->y           = y;
    gl->alpha       = alpha;
    gl->scale       = scale;
    gl->charsPerSec = charsPerSec;
    gl->layersPool  = f->layersPool;
    gl->cursorLayer = fonts_CreateCursorLayer_435CD2(f->xSize, f->ySize);
    gl->cursorLayer->base.color.a = 0;

    gl->base.xScale     = 1.0f;
    gl->base.yScale     = 1.0f;
    gl->base.properties = 18;
    gl->base.xTileCount = 1;
    gl->base.yTileCount = 1;
    if (!f->hasSolid) {
        gl->base.properties |= 1u;
    }

    if (f->layersPool) {
        layers_Insert_43A665(f->layersPool, &gl->base,               0xAu);
        layers_Insert_43A665(f->layersPool, &gl->cursorLayer->base,  0xAu);
        layers_SetVisible_43A922(f->layersPool, &gl->base,               0);
        layers_SetVisible_43A922(f->layersPool, &gl->cursorLayer->base,  0);
    }
    fonts_SetupLayer_43432A(gl->fontId, fonts_emptyText_6477E8,
                            gl->layerIndex, gl->x, gl->y);
    return gl;
}

/* ================================================================== */
/*  SetGlyphText / IsGlyphIdle / StartGlyphScroll                      */
/* ================================================================== */

void fonts_SetGlyphText_43510B(struct font_glyph_layer *gl,
                               char                    *text,
                               uint8_t                  glowLen) {
    struct layer *l;

    if (!gl->scrolling) {
        gl->timer        = 0.0f;
        gl->glowTimer    = 0.0f;
        gl->glowLen      = glowLen;
        gl->textComplete = 0;
        assert(gl->glowLen <= 256 && "fonts_SetGlyphText: gl->GlowLen <= FONTS_MAX_GLOW_LEN");
        fonts_SetupLayer_43432A(gl->fontId, text, gl->layerIndex,
                                gl->x, gl->y);
        l                = fonts_GetLayer_434254(gl->fontId, gl->layerIndex);
        layers_SetVisible_43A922(gl->layersPool, l, 0);
        gl->totalTiles   = (int16_t)l->xTileCount;
        gl->revealing    = 1;
    }
}

bool fonts_IsGlyphIdle_435C51(struct font_glyph_layer *gl) {
    return !gl->revealing && !gl->scrolling;
}

void fonts_StartGlyphScroll_435CA0(struct font_glyph_layer *gl) {
    if (!gl->scrolling) {
        gl->revealing = 0;
        gl->scrolling = 1;
        gl->timer     = 0.0f;
    }
}

/* ================================================================== */
/*  UpdateGlyph -- the typewriter / scroll-dismiss orchestrator        */
/* ================================================================== */

/* Local helper: clamp `c * factor` to <= 255. */
static uint8_t scale_color_byte(uint8_t c, float factor) {
    float scaled = (float)c * factor;
    if (scaled > 255.0f) {
        scaled = 255.0f;
    }
    return (uint8_t)(int64_t)scaled;
}

char fonts_UpdateGlyph_4351EF(struct font_glyph_layer *gl, float deltaTime) {
    char                      status;
    struct font_definition   *f;
    struct layer             *textLayer;
    struct layer             *textLayer2;
    struct font_cursor_layer *cursor;
    uint16_t                  glowTiles;
    uint16_t                  i;
    uint16_t                  j;
    uint16_t                  minTiles;
    float                     charsPerSec;
    float                     xSize;
    float                     ySize;
    float                     zoomShiftX;
    float                     zoomShiftY;
    uint16_t                 *layerMap;

    status = 0;
    cursor = gl->cursorLayer;

    if (gl->scrolling) {
        if (gl->timer == 0.0f) {
            status = 3;
        }
        gl->timer = gl->timer + deltaTime;
        if (gl->timer <= 0.050000001f) {
            return status;
        }

        gl->timer = 0.0f;
        textLayer = fonts_GetLayer_434254(gl->fontId, gl->layerIndex);
        if (status != 3) {
            status = 4;
        }

        /* Skip tiles on the current line. */
        glowTiles = 0;
        while (textLayer->offsets[glowTiles].y == (uint16_t)textLayer->offsets->y) {
            ++glowTiles;
            if (textLayer->xTileCount == glowTiles) {
                gl->scrolling = 0;
                if (gl->layersPool) {
                    textLayer2 = fonts_GetLayer_434254(gl->fontId, gl->layerIndex);
                    layers_SetVisible_43A922(gl->layersPool, textLayer2, 0);
                    layers_SetVisible_43A922(gl->layersPool, &cursor->base, 0);
                    layers_SetVisible_43A922(gl->layersPool, &gl->base, 0);
                }
                return 5;
            }
        }

        textLayer->layerMap   += glowTiles;
        textLayer->offsets    += glowTiles;
        textLayer->xTileCount  = (uint16_t)(textLayer->xTileCount - glowTiles);

        for (i = 0; textLayer->offsets[i].y == (uint16_t)textLayer->offsets->y; ++i) {
            if (textLayer->xTileCount == i) {
                return status;
            }
        }
        glowTiles = i;
        /* Fall through to common reveal/positioning block. */
    } else {
        if (!gl->revealing) {
            return 0;
        }
        textLayer = fonts_GetLayer_434254(gl->fontId, gl->layerIndex);
        status = (char)(gl->timer == 0.0f);
        gl->timer = gl->timer + deltaTime;
        charsPerSec = (float)gl->charsPerSec;
        gl->currentTiles = (int16_t)(int64_t)(gl->timer * charsPerSec);
        if (!gl->currentTiles) {
            gl->currentTiles = 1;
        }
        if ((uint16_t)gl->currentTiles > (uint16_t)gl->totalTiles) {
            gl->currentTiles = gl->totalTiles;
        }
        textLayer->xTileCount = (uint16_t)gl->currentTiles;

        if (textLayer->xTileCount <= (uint16_t)gl->glowLen) {
            minTiles = textLayer->xTileCount;
        } else {
            minTiles = gl->glowLen;
        }
        glowTiles = minTiles;
    }

    /* Common: position the visible window of tiles + apply scale. */
    f          = fonts_Definitions_5EF920[gl->fontId];
    xSize      = (float)(uint16_t)f->xSize;
    zoomShiftX = (gl->scale - 1.0f) * xSize / (2.0f * gl->scale);
    ySize      = (float)f->ySize;
    zoomShiftY = (gl->scale - 1.0f) * ySize / (2.0f * gl->scale);

    for (j = 0; j < glowTiles; ++j) {
        if (gl->scrolling) {
            float scrollSrcX = (float)textLayer->offsets[j].x;
            gl->tileOffsets[j].x = (int16_t)(int64_t)((scrollSrcX - zoomShiftX) / gl->scale + 0.5f);
            float scrollSrcY = (float)textLayer->offsets[j].y;
            gl->tileOffsets[j].y = (int16_t)(int64_t)((scrollSrcY - zoomShiftY) / gl->scale + 0.5f);
        } else {
            float glowSrcX = (float)textLayer->offsets[j + textLayer->xTileCount - glowTiles].x;
            gl->tileOffsets[j].x = (int16_t)(int64_t)((glowSrcX - zoomShiftX) / gl->scale + 0.5f);
            float glowSrcY = (float)textLayer->offsets[j + textLayer->xTileCount - glowTiles].y;
            gl->tileOffsets[j].y = (int16_t)(int64_t)((glowSrcY - zoomShiftY) / gl->scale + 0.5f);
        }
    }

    gl->base.offsets    = gl->tileOffsets;
    gl->base.xTileCount = glowTiles;
    if (gl->scrolling) {
        layerMap = textLayer->layerMap;
    } else {
        layerMap = &textLayer->layerMap[textLayer->xTileCount - glowTiles];
    }
    gl->base.layerMap = layerMap;
    gl->base.left     = textLayer->left;
    gl->base.top      = textLayer->top;

    /* Brighten reveal-tile colour by 1.2x. */
    gl->base.color.r = scale_color_byte(textLayer->color.r, 1.2f);
    gl->base.color.g = scale_color_byte(textLayer->color.g, 1.2f);
    gl->base.color.b = scale_color_byte(textLayer->color.b, 1.2f);
    gl->base.color.a = gl->alpha;
    gl->base.xScale  = gl->scale;
    gl->base.yScale  = gl->scale;

    /* Cursor pinned to the last revealed tile + brighten 1.8x. */
    cursor->base.left     = textLayer->left + (float)textLayer->offsets[textLayer->xTileCount - 1].x;
    cursor->base.top      = textLayer->top  + (float)textLayer->offsets[textLayer->xTileCount - 1].y;
    cursor->base.color.r  = scale_color_byte(textLayer->color.r, 1.8f);
    cursor->base.color.g  = scale_color_byte(textLayer->color.g, 1.8f);
    cursor->base.color.b  = scale_color_byte(textLayer->color.b, 1.8f);
    cursor->base.color.a  = gl->scrolling ? (uint8_t)0 : (uint8_t)0x80;

    if (gl->layersPool) {
        layers_SetVisible_43A922(gl->layersPool, &cursor->base, cursor->base.color.a != 0);
        layers_SetVisible_43A922(gl->layersPool, &gl->base, gl->base.xTileCount != 0);
        layers_SetVisible_43A922(gl->layersPool, textLayer, gl->currentTiles != 0);
    }

    if (!gl->scrolling
        && (uint16_t)gl->currentTiles == (uint16_t)gl->totalTiles) {
        if (gl->layersPool) {
            layers_SetVisible_43A922(gl->layersPool, &cursor->base, 0);
        }
        if (!gl->textComplete) {
            gl->textComplete = 1;
            status = 2;
        }
        if (gl->glowLen) {
            gl->glowTimer = gl->glowTimer + deltaTime;
            if (gl->glowTimer > 0.033333335f) {
                gl->glowTimer = 0.0f;
                --gl->glowLen;
            }
        } else {
            gl->revealing = 0;
        }
    }
    return status;
}
