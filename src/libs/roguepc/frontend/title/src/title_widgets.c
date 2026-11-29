/**
 * @file title_widgets.c
 * @brief Faithful 2D port of the title-screen menu widgets (C4):
 *        the tile-grid backdrop-swap morph, the volume slider, the
 *        branding header / logo / medal-count fonts layouts, the
 *        language-select scene (gated off in this PC build), and the
 *        save-slot carousel animation.
 *
 * The CRT helpers helpers map to the standard C library (ftol = truncating
 * cast, sin/cos = <math.h>, sprintf/strcpy/strcmp/strlen/memcpy/memset =
 * libc, rand = <stdlib.h>), exactly as title_menu.c (C1). Asserts that
 * only validate caller invariants are rendered as commented-out
 * /* assert(...) *\/ notes (the menu core never trips them).
 *
 * Also holds the save-carousel population (title_PopulateSavePanels_44F0C8,
 * title_RefreshSavePanelLabels_44FAAF) and the title-logo / carousel-logo
 * scene builders (title_BuildLogoSceneNodes_4503E5,
 * title_AnimateRebelLogos_4505F2), which the PC build reaches only through
 * the N64 page families.
 *
 * Original source file: title.c (binary).
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "backdrop/types.h"
#include "layers/layers.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "game/game.h"      /* app_IsN64Platform_43C1C2, game_shadowPool_6493E0 */
#include "game/state.h"     /* game_CheatFlags_704248 */
#include "gsys/memory.h"    /* gsys_Malloc_5846F0 */

/* ------------------------------------------------------------------ */
/*  String-literal / glyph-string constants owned by title.c.          */
/*  Verbatim from the raw PE image (the export blanks these aggregates).*/
/* ------------------------------------------------------------------ */

static const char LOGO_5F3DB8[]    = "logo";
static const char EMPTY_5F3EAC[]   = "empty";

/* Font glyph-id strings for the branding header (slot 8). These are
 * single-glyph C strings holding a non-ASCII glyph index, verbatim from
 * 0x5F3DAC / 0x5F3DB0 / 0x5F3DB4 (each char[4]). */
static const char title_GlyphStr05_5F3DAC[4] = { '\x05', '\0', '\0', '\0' };
static const char title_GlyphStr06_5F3DB0[4] = { '\x06', '\0', '\0', '\0' };
static const char title_GlyphStr05b_5F3DB4[4] = { '\x05', '\0', '\0', '\0' };

/* Medal-icon glyph string (0x5F3F5C, char[12]). First byte is the gold
 * medal glyph index (0x04) followed by newline-spaced silver (0x03) +
 * bronze (0x02) icon glyphs. */
static const char title_MedalGlyphColumn_5F3F5C[12] = {
    '\x04', '\n', '\n', '\n', '\x03', '\n', '\n', '\n', '\x02', '\0', '\0', '\0'
};

/* The head-portrait variant overlaid on the title logo is selected by a
 * progressive `if (flags & bit) headId = N;` chain over
 * game_CheatFlags_704248[0]; the CHEATF_HEAD_* / CHEATF_CREDITS /
 * CHEATF_UNK_14 / CHEATF_AT_ST bits come from enum game_cheat_mask
 * (game/cheats.h, pulled in via game/state.h). */

/* ================================================================== */
/*  Backdrop-swap tile-grid morph                                      */
/* ================================================================== */

/** @brief Allocate the secondary 48-glyph 3D-text scratch mesh.
 *  Original: title.c */
struct title_text_mesh *title_AllocSecondaryMesh_4533A8(void)
{
    struct title_glyph_quad *e;
    unsigned int i;
    struct title_text_mesh *tl;

    tl = gsys_Malloc_5846F0(0x1364u, 0);
    if (!tl)
        /* assert(tl != NULL) -- TL_5F410C / TITLE_C_5F40DC : 4049. */
        return tl;
    memset(tl, 0, 0x1364u);
    math_SetIdentity_568550(&tl->node.localTransform);
    tl->node.renderList = &tl->object;
    tl->object.meshGroupList = tl->_unk_94;
    tl->object.vertexBuffer = tl->vertexPositions;
    tl->object.vertexCount = 192;
    tl->object.flags = 136708097u;
    tl->entryArray = tl->entries;
    tl->entryCount = 48;
    for (i = 0; i < 0x30; ++i) {
        e = &tl->entries[i];
        e->materialId = 158;
        e->packedFlags = 218927109;
        e->packedAttr = 0;
        e->packedAttr = (unsigned int)-65536;
        e->vertIndex[0] = (int16_t)(4 * i);
        e->vertIndex[1] = (int16_t)(4 * i + 1);
        e->vertIndex[2] = (int16_t)(4 * i + 3);
        e->vertIndex[3] = (int16_t)(4 * i + 2);
        e->uv[1][1] = 0;
        e->uv[0][1] = 0;
        e->uv[3][1] = 4096;
        e->uv[2][1] = 4096;
        e->colors[3] = title_Color_5F29C0;
        e->colors[2] = title_Color_5F29C0;
        e->colors[1] = title_Color_5F29C0;
        e->colors[0] = title_Color_5F29C0;
    }
    return tl;
}

/** @brief Allocate the tile-grid swap state.
 *  Original: title.c */
struct title_swap_state *title_AllocSwapState_452FA4(void)
{
    struct title_swap_state *swap;

    swap = gsys_Malloc_5846F0(0x18u, 0);
    if (!swap)
        /* assert(swap != NULL) -- SWAP_5F40D4 / TITLE_C_5F40A4 : 3971. */
        return swap;
    swap->secondary = title_AllocSecondaryMesh_4533A8();
    return swap;
}

/** @brief Initialise a freshly-allocated tile-grid swap state. */
void title_InitSwapState_452FE3(struct title_swap_state *swap, int direction,
                                struct backdrop *meshA, struct backdrop *meshB)
{
    (void)direction;
    swap->direction = rand() & 1;
    swap->t = 0.0f;
    swap->meshA = meshA;
    swap->meshB = meshB;
    swap->cursor = 0xCDCD;
    title_BuildSwapGeometry_453549(swap);
}

/** @brief Per-frame stepper for the tile-grid morph between two backdrops. */
char title_StepSwapState_453027(struct title_swap_state *swap, float deltaTime)
{
    uint8_t direction;
    int v4;
    int v5;
    uint16_t i;
    uint16_t j;
    uint16_t v8;
    uint16_t v9;
    uint16_t v10;
    uint16_t v11;
    int xTileCount;
    char v13;

    v13 = 0;
    xTileCount = swap->meshA->layer->xTileCount;
    title_BuildSwapGeometry_453549(swap);
    swap->t = deltaTime * 10.5f + swap->t;
    direction = swap->direction;
    if (direction) {
        if (direction == 1) {
            v5 = xTileCount - ((int)swap->t - 1);
            if (v5 != swap->cursor && v5 >= 0 && v5 < xTileCount) {
                for (i = 0; i < swap->meshA->layer->yTileCount; ++i) {
                    v10 = swap->meshA->layer->layerMap[v5 + xTileCount * i];
                    swap->meshA->layer->layerMap[v5 + xTileCount * i] =
                        swap->meshB->layer->layerMap[v5 + xTileCount * i];
                    swap->meshB->layer->layerMap[v5 + xTileCount * i] = v10;
                    v11 = swap->meshA->materialIds[v5 + xTileCount * i];
                    swap->meshA->materialIds[v5 + xTileCount * i] =
                        swap->meshB->materialIds[v5 + xTileCount * i];
                    swap->meshB->materialIds[v5 + xTileCount * i] = v11;
                }
                swap->cursor = v5;
            }
            if (v5 < 0)
                return 1;
        }
    } else {
        v4 = (int)swap->t - 2;
        if (v4 != swap->cursor && v4 >= 0 && v4 < xTileCount) {
            for (j = 0; j < swap->meshA->layer->yTileCount; ++j) {
                v8 = swap->meshA->layer->layerMap[v4 + xTileCount * j];
                swap->meshA->layer->layerMap[v4 + xTileCount * j] =
                    swap->meshB->layer->layerMap[v4 + xTileCount * j];
                swap->meshB->layer->layerMap[v4 + xTileCount * j] = v8;
                v9 = swap->meshA->materialIds[v4 + xTileCount * j];
                swap->meshA->materialIds[v4 + xTileCount * j] =
                    swap->meshB->materialIds[v4 + xTileCount * j];
                swap->meshB->materialIds[v4 + xTileCount * j] = v9;
            }
            swap->cursor = v4;
        }
        if (v4 >= swap->meshA->layer->xTileCount)
            return 1;
    }
    return v13;
}

/** @brief Rebuild the swap-state intermediate mesh for the current phase.
 *  Original: title.c */
void title_BuildSwapGeometry_453549(struct title_swap_state *swap)
{
    unsigned int v1;
    unsigned int v2;
    uint8_t direction;
    float v4;
    int v5;
    int16_t v6;
    int16_t v7;
    int v8;
    float v9;
    int j;
    unsigned int i;
    int k;
    int v13;
    struct layer *layerB;
    unsigned int v15;
    struct layer *layerA;
    float v17;
    struct title_text_mesh *secondary;
    float v19;
    uint8_t v20;
    uint8_t v21;
    int v22;
    unsigned int num_tiles;

    v15 = 0;
    v22 = 0;
    num_tiles = 0;
    secondary = swap->secondary;
    layerA = swap->meshA->layer;
    layerB = swap->meshB->layer;
    v9 = 0.0f;
    v19 = 0.0f;
    switch (swap->direction) {
    case 0u:
        v19 = -layerA->xTileCount / 2.0f + swap->t - 1.0f;
        v9 = -layerA->yTileCount / 2.0f;
        v22 = 1;
        num_tiles = 3 * layerA->yTileCount;
        v15 = (int)swap->t - 1;
        break;
    case 1u:
        v19 = layerA->xTileCount / 2.0f - swap->t;
        v9 = -layerA->yTileCount / 2.0f;
        v22 = -1;
        num_tiles = 3 * layerA->yTileCount;
        v15 = layerA->xTileCount - (int)swap->t;
        break;
    case 2u:
    case 3u:
        /* assert(FALSE) -- FALSE_5F4140 / TITLE_C_5F4110 : 4125. */
        break;
    default:
        break;
    }
    if (num_tiles > 0x30) {
        /* assert(num_tiles <= TITLE_MAX_POLYGON_TILES) -- 4129. */
    }
    secondary->quadCount = (int16_t)num_tiles;
    secondary->object.vertexCount = 4 * num_tiles;
    secondary->entryCount = num_tiles;
    v8 = 0;
    for (i = 0; i < num_tiles; ++i) {
        if ((unsigned int)((i % 3 == 1 ? v22 : 0) + v15) < layerA->xTileCount)
            v5 = (i % 3 == 1 ? v22 : 0) + v15;
        else
            v5 = layerA->xTileCount - 1;
        secondary->entries[i].packedAttr =
            (unsigned int)layerB->layerMap[layerA->xTileCount * (i / 3) + v5] << 16;
        for (j = 0; j < 2; ++j) {
            for (k = 0; k < 2; ++k) {
                secondary->vertexPositions[2 * j + k + v8].x = k + v19;
                secondary->vertexPositions[2 * j + k + v8].y = j + v9;
                secondary->vertexPositions[2 * j + k + v8].z = 0.0f;
            }
        }
        if (v19 >= 0.0f)
            v4 = v19 + 1.0f;
        else
            v4 = v19;
        v13 = (int)v4;
        v17 = v19 - v13 + 1.0f;
        direction = swap->direction;
        if (direction) {
            if (direction == 1) {
                v7 = (int16_t)(int)((1.0f - v17) * 4096.0f);
                v21 = (uint8_t)(int)((1.0f - v17) * 255.0f);
                v1 = i % 3;
                if (i % 3) {
                    if (v1 == 1) {
                        secondary->vertexPositions[v8 + 1].x = (float)v13;
                        secondary->vertexPositions[v8 + 3].x = (float)v13;
                        secondary->entries[i].uv[0][0] = (int16_t)(4096 - v7);
                        secondary->entries[i].uv[1][0] = 4096;
                        secondary->entries[i].uv[2][0] = 4096;
                        secondary->entries[i].uv[3][0] = (int16_t)(4096 - v7);
                        secondary->entries[i].colors[0].a = 0;
                        secondary->entries[i].colors[1].a = v21;
                        secondary->entries[i].colors[2].a = v21;
                        secondary->entries[i].colors[3].a = 0;
                    } else if (v1 == 2) {
                        secondary->vertexPositions[v8 + 1].x = (float)(v13 + 1);
                        secondary->vertexPositions[v8 + 3].x = (float)(v13 + 1);
                        secondary->vertexPositions[v8].x = secondary->vertexPositions[v8].x + 1.0f;
                        secondary->vertexPositions[v8 + 2].x = secondary->vertexPositions[v8 + 2].x + 1.0f;
                        secondary->entries[i].uv[0][0] = (int16_t)(4096 - v7);
                        secondary->entries[i].uv[1][0] = 4096;
                        secondary->entries[i].uv[2][0] = 4096;
                        secondary->entries[i].uv[3][0] = (int16_t)(4096 - v7);
                        secondary->entries[i].colors[3].a = (uint8_t)-1;
                        secondary->entries[i].colors[2].a = (uint8_t)-1;
                        secondary->entries[i].colors[1].a = (uint8_t)-1;
                        secondary->entries[i].colors[0].a = (uint8_t)-1;
                    }
                } else {
                    secondary->vertexPositions[v8].x = (float)v13;
                    secondary->vertexPositions[v8 + 2].x = (float)v13;
                    secondary->entries[i].uv[0][0] = 0;
                    secondary->entries[i].uv[1][0] = (int16_t)(4096 - v7);
                    secondary->entries[i].uv[2][0] = (int16_t)(4096 - v7);
                    secondary->entries[i].uv[3][0] = 0;
                    secondary->entries[i].colors[0].a = v21;
                    secondary->entries[i].colors[1].a = (uint8_t)-1;
                    secondary->entries[i].colors[2].a = (uint8_t)-1;
                    secondary->entries[i].colors[3].a = v21;
                }
            }
        } else {
            v6 = (int16_t)(int)(v17 * 4096.0f);
            v20 = (uint8_t)(int)(v17 * 255.0f);
            v2 = i % 3;
            if (i % 3) {
                if (v2 == 1) {
                    secondary->vertexPositions[v8].x = (float)v13;
                    secondary->vertexPositions[v8 + 2].x = (float)v13;
                    secondary->entries[i].uv[0][0] = 0;
                    secondary->entries[i].uv[1][0] = v6;
                    secondary->entries[i].uv[2][0] = v6;
                    secondary->entries[i].uv[3][0] = 0;
                    secondary->entries[i].colors[0].a = v20;
                    secondary->entries[i].colors[1].a = 0;
                    secondary->entries[i].colors[2].a = 0;
                    secondary->entries[i].colors[3].a = v20;
                } else if (v2 == 2) {
                    secondary->vertexPositions[v8].x = (float)(v13 - 1);
                    secondary->vertexPositions[v8 + 2].x = (float)(v13 - 1);
                    secondary->vertexPositions[v8 + 1].x = secondary->vertexPositions[v8 + 1].x - 1.0f;
                    secondary->vertexPositions[v8 + 3].x = secondary->vertexPositions[v8 + 3].x - 1.0f;
                    secondary->entries[i].uv[0][0] = 0;
                    secondary->entries[i].uv[1][0] = v6;
                    secondary->entries[i].uv[2][0] = v6;
                    secondary->entries[i].uv[3][0] = 0;
                    secondary->entries[i].colors[3].a = (uint8_t)-1;
                    secondary->entries[i].colors[2].a = (uint8_t)-1;
                    secondary->entries[i].colors[1].a = (uint8_t)-1;
                    secondary->entries[i].colors[0].a = (uint8_t)-1;
                }
            } else {
                secondary->vertexPositions[v8 + 1].x = (float)v13;
                secondary->vertexPositions[v8 + 3].x = (float)v13;
                secondary->entries[i].uv[0][0] = v6;
                secondary->entries[i].uv[1][0] = 4096;
                secondary->entries[i].uv[2][0] = 4096;
                secondary->entries[i].uv[3][0] = v6;
                secondary->entries[i].colors[0].a = (uint8_t)-1;
                secondary->entries[i].colors[1].a = v20;
                secondary->entries[i].colors[2].a = v20;
                secondary->entries[i].colors[3].a = (uint8_t)-1;
            }
        }
        if (i % 3 == 2) {
            v19 = v19 + 0.0f;
            v9 = v9 + 1.0f;
        }
        v8 += 4;
    }
}

/* ================================================================== */
/*  Volume slider widget                                               */
/* ================================================================== */

/** @brief Allocate a UI slider widget (knob + track layer pair).
 *  Original: title.c */
struct title_slider *title_AllocSlider_456C96(struct backdrop *atlas, int16_t x, int16_t y)
{
    struct layer *layer;
    struct title_slider *slider;

    slider = gsys_Malloc_5846F0(0x78u, 0);
    if (!slider)
        /* assert(slider != NULL) -- SLIDER_5F4494 / TITLE_C_5F4464 : 5299. */
        return slider;
    memset(slider, 0, 0x78u);
    layer = backdrop_GetLayer_42839E(atlas);
    slider->background.left = x;
    slider->foreground.left = slider->background.left;
    slider->background.top = y;
    slider->foreground.top = slider->background.top;
    slider->background.yScale = 1.0f;
    slider->foreground.yScale = 1.0f;
    slider->background.xScale = 1.0f;
    slider->foreground.xScale = 1.0f;
    slider->foreground.properties |= 3u;
    slider->background.properties |= 3u;
    slider->background.layerMap = layer->layerMap;
    slider->foreground.layerMap = slider->background.layerMap;
    slider->background.xTileCount = 2;
    slider->foreground.xTileCount = 2;
    slider->background.yTileCount = 1;
    slider->foreground.yTileCount = 1;
    slider->foreground.color.r = (uint8_t)-1;
    slider->foreground.color.g = (uint8_t)-113;
    slider->foreground.color.b = 32;
    slider->background.color.r = 24;
    slider->background.color.g = 40;
    slider->background.color.b = 72;
    return slider;
}

/** @brief Build the title-screen slider widget into a layer pool. */
void title_SetupSlider_456BF4(struct layers_pool *pool, uint8_t priority)
{
    struct backdrop *b;

    b = backdrop_Create_42844C(128, 16);
    title_Slider_649278 = title_AllocSlider_456C96(b, -64, 80);
    layers_Insert_43A665(pool, &title_Slider_649278->foreground, priority - 1);
    layers_Insert_43A665(pool, &title_Slider_649278->background, priority);
    backdrop_InsertShadowLayers_428EA3(
        pool,
        &title_Slider_649278->shadow,
        &title_Slider_649278->background,
        128,
        16,
        5.0f,   /* push 40A00000h at 0x456C5D */
        priority);
    title_Slider_649278->flag_74 = 0;
}

/** @brief Per-frame visual update for the slider widget. */
void title_UpdateSlider_456DDE(struct layers_pool *pool, float alpha, float yPos, uint8_t value)
{
    char v4;
    struct layer *l2;
    struct title_slider *l1;

    l1 = title_Slider_649278;
    l2 = &title_Slider_649278->background;
    title_Slider_649278->foreground.xScale = value / 127.0f;
    l2->color.a = (uint8_t)(int)(alpha * 255.0f);
    l1->foreground.color.a = l2->color.a;
    l2->top = yPos;
    l1->foreground.top = yPos;
    v4 = alpha != 0.0f && l1->foreground.xScale != 0.0f;
    layers_SetVisible_43A922(pool, &l1->foreground, v4);
    layers_SetVisible_43A922(pool, l2, alpha != 0.0f);
    backdrop_UpdateShadowLayers_42901D(pool, pool, &title_Slider_649278->shadow, 0.0f);
}

/* ================================================================== */
/*  Branding header / logo / medal-count 2D layout                     */
/* ================================================================== */

/** @brief One-shot branding header (STAR WARS + ROGUE SQUADRON) setup. */
void title_SetupBrandingHeader_44EBB1(struct title_menu_state *menuState, float alpha)
{
    uint8_t v2;
    uint8_t v3;
    struct layer *Layer_434254;
    struct layer *layer;
    int n64;

    n64 = app_IsN64Platform_43C1C2();
    if (!menuState->pageFamily) {
        if (n64)
            fonts_SetupLayer_43432A(8u, (char *)title_GlyphStr05_5F3DAC, 1u, (int16_t)(n64 ? -129 : -139),
                                    (int16_t)(n64 ? -190 : -193));
        else
            fonts_SetupLayer_43432A(8u, (char *)title_GlyphStr06_5F3DB0, 1u, (int16_t)65397, (int16_t)65343);
        fonts_SetupLayer_43432A(8u, (char *)title_GlyphStr05b_5F3DB4, 2u, -134, -147);
        layer = fonts_GetLayer_434254(8u, 1u);
        Layer_434254 = fonts_GetLayer_434254(8u, 2u);
        layer->color = title_Color_5F29B8;
        Layer_434254->color = app_CopyrightColor_5F29BC;
        if (n64)
            fonts_SetLayerScale_434073(8u, 1u, 0.75f);
        else
            fonts_SetLayerScale_434073(8u, 1u, 0.60000002f);
        fonts_SetLayerScale_434073(8u, 2u, 0.60000002f);
        layer->yScale = 0.625f;
        Layer_434254->yScale = 0.55000001f;
        v2 = (uint8_t)(int)(alpha * 254.0f);
        fonts_SetLayerAlpha_433D0E(8u, 1u, v2);
        v3 = (uint8_t)(int)(alpha * 254.0f);
        fonts_SetLayerAlpha_433D0E(8u, 2u, v3);
    }
}

/** @brief Build the main-menu logo, drop shadow, and cheat-gated head. */
void title_SetupTitleLogo_44ED23(void)
{
    int16_t v0;
    int properties;
    struct layer *src;
    struct layer *srca;
    uint16_t i;
    uint16_t j;
    uint16_t headId;
    char Buffer[16];

    title_LogoBackdrop_6497F8 = backdrop_CreateFromNative_427CBC(LOGO_5F3DB8, 64, 32, 0);
    src = backdrop_GetLayer_42839E(title_LogoBackdrop_6497F8);
    src->properties |= 3u;
    src->yScale = 1.075f;
    src->xScale = 1.075f;
    src->xScale = src->xScale * 1.25f;
    v0 = (int16_t)(int)(-194.0f * src->xScale);
    backdrop_SetPosition_4283A9(title_LogoBackdrop_6497F8, v0, -197);
    layers_Insert_43A665(game_shadowPool_6493E0, src, 0x23u);
    memcpy(&title_LogoShadowLayer_649808, src, 0x30u);
    title_LogoShadowLayer_649808.left = src->left + 5.0f;
    title_LogoShadowLayer_649808.top = src->top + 5.0f;
    title_LogoShadowLayer_649808.color.r = 0;
    title_LogoShadowLayer_649808.color.g = 0;
    title_LogoShadowLayer_649808.color.b = 0;
    title_LogoShadowLayer_649808.color.a = 0;
    title_LogoShadowLayer_649808.layerMap =
        gsys_Malloc_5846F0(src->yTileCount * 2 * src->xTileCount, 0);
    if (!title_LogoShadowLayer_649808.layerMap) {
        /* assert(layerMap != NULL) -- LOGOSHADOWLAYER_MAP_5F3DF0 : 2557. */
        return;
    }
    memcpy(title_LogoShadowLayer_649808.layerMap, src->layerMap,
           src->yTileCount * 2 * src->xTileCount);
    for (i = 0; i < src->yTileCount - 1; ++i) {
        for (j = 0; j < src->xTileCount - 1; ++j)
            title_LogoShadowLayer_649808.layerMap[j + src->xTileCount * i] = (uint16_t)-1;
    }
    layers_Insert_43A665(game_shadowPool_6493E0, &title_LogoShadowLayer_649808, 0x25u);
    headId = ((signed char)(game_CheatFlags_704248[0])) < 0;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_2) != 0)
        headId = 2;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_3) != 0)
        headId = 3;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_4) != 0)
        headId = 4;
    if ((game_CheatFlags_704248[0] & CHEATF_CREDITS) != 0)
        headId = 5;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_6) != 0)
        headId = 6;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_7) != 0)
        headId = 7;
    if ((game_CheatFlags_704248[0] & CHEATF_UNK_14) != 0)
        headId = 8;
    if ((game_CheatFlags_704248[0] & CHEATF_AT_ST) != 0)
        headId = 9;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_10) != 0)
        headId = 10;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_11) != 0)
        headId = 11;
    if ((game_CheatFlags_704248[0] & CHEATF_HEAD_12) != 0)
        headId = 12;
    sprintf(Buffer, "the_head%d", headId);
    title_HeadBackdrop_64A87C = backdrop_CreateFromNative_427CBC(Buffer, 32, 32, 0);
    if (!title_HeadBackdrop_64A87C) {
        /* assert(backdrop != NULL) -- SKYWALKERHEAD_5F3E40 : 2579. */
        return;
    }
    srca = backdrop_GetLayer_42839E(title_HeadBackdrop_64A87C);
    properties = srca->properties;
    properties = (properties & ~0xFF) | ((properties | 3) & 0xFF);
    srca->properties = properties;
    backdrop_SetPosition_4283A9(title_HeadBackdrop_64A87C, 164, -150);
    layers_Insert_43A665(game_shadowPool_6493E0, srca, 0x22u);
}

/** @brief Set the 3 medal-count fonts layers' alpha (slot 8, layers 1-3). */
void title_SetMedalCountsAlpha_45005A(float alpha)
{
    uint8_t v1;

    v1 = (uint8_t)(int)(alpha * 254.0f);
    fonts_SetLayerAlpha_433D0E(8u, 1u, v1);
    fonts_SetLayerAlpha_433D0E(8u, 2u, v1);
    fonts_SetLayerAlpha_433D0E(8u, 3u, v1);
}

/** @brief Render the gold/silver/bronze count line under a save panel.
 *  Original: title.c */
void title_RenderMedalCounts_44FE79(const uint8_t *medalCounts)
{
    struct layer *l1;
    struct layer *l2;
    struct layer *l3;
    uint8_t i;
    char Buffer[64];
    uint8_t medalHistogram[4];   /* [0] none, [1] bronze, [2] silver, [3] gold (stack -4). */

    medalHistogram[3] = 0;
    medalHistogram[2] = medalHistogram[3];
    medalHistogram[1] = medalHistogram[2];
    medalHistogram[0] = medalHistogram[1];
    if (medalCounts) {
        for (i = 0; i < 0x13u; ++i) {
            if (medalCounts[i] > 3u) {
                /* assert(medal_array[i] <= MEDAL_GOLD) -- title.c:2900. Original
                 * bug: a count above 3 indexes past the 4-byte histogram. */
            }
            ++medalHistogram[medalCounts[i]];
        }
    }
    sprintf(Buffer, "~%d\n\n~~~~~~~~~%d\n\n~~~~~~~~%d",
            medalHistogram[3], medalHistogram[2], medalHistogram[1]);
    fonts_SetupLayer_43432A(8u, (char *)title_MedalGlyphColumn_5F3F5C, 1u, -180, -127);
    fonts_SetupLayer_43432A(8u, Buffer, 2u, -188, -127);
    fonts_SetupLayer_43432A(8u, Buffer, 3u, -187, -125);
    l1 = fonts_GetLayer_434254(8u, 1u);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, l1, 0xFu);
    l2 = fonts_GetLayer_434254(8u, 2u);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, l2, 0xAu);
    l3 = fonts_GetLayer_434254(8u, 3u);
    layers_SetPriority_43A9D7(game_shadowPool_6493E0, l3, 0xCu);
    fonts_SetLayerColor_433C82(8u, 1u, &app_CopyrightColor_5F29BC);
    fonts_SetLayerColor_433C82(8u, 2u, &app_CopyrightColor_5F29BC);
    fonts_SetLayerColor_433C82(8u, 3u, &title_Color_5F29B8);
    fonts_SetLayerScale_434073(8u, 1u, 1.0f);
    fonts_SetLayerScale_434073(8u, 2u, 1.2f);
    fonts_SetLayerScale_434073(8u, 3u, 1.2f);
    title_SetMedalCountsAlpha_45005A(0.0f);
}

/* ================================================================== */
/*  Control-preset scene (gated off in this PC build)                  */
/* ================================================================== */

/** @brief Build the control-preset 3D scene (disabled in this PC build). */
int title_BuildControlPresetScene_453D67(void)
{
    return 0;
}

/** @brief Rebuild the control-preset text labels (disabled in this build). */
int title_RefreshControlPresetText_4542EA(int context, uint8_t presetIndex)
{
    (void)context;
    return presetIndex;
}

/** @brief Per-frame stepper for the control-preset scene (disabled here). */
void title_StepControlPresetScene_454746(void)
{
    ;
}

/* ================================================================== */
/*  Save-slot carousel animation                                       */
/* ================================================================== */

/** @brief Default-initialise the 3-entry save-panel carousel array. */
void title_InitSavePanels_44F317(void)
{
    uint8_t i;

    for (i = 0; i < 3u; ++i) {
        title_SavePanels_64A880[i].backdrop = 0;
        title_SavePanels_64A880[i].screenX = 0;
        title_SavePanels_64A880[i].screenY = 0;
        title_SavePanels_64A880[i].depthScale = 1.0f;
        title_SavePanels_64A880[i].saveData = 0;
        title_SavePanels_64A880[i].rankIndex = 0;
        title_SavePanels_64A880[i].rankIndex = 0;
        title_SavePanels_64A880[i].loadedFlag = 0;
        title_SavePanels_64A880[i].animScale = 0.0f;
        title_SavePanels_64A880[i].loadId = 0;
        title_SavePanels_64A880[i].loadName[0] = 0;
        title_SavePanels_64A880[i].loadState = 3;
        title_SavePanels_64A880[i].fadeAlpha = 1.0f;
        title_SavePanels_64A880[i].isEmptySlot = 1;
        title_SavePanels_64A880[i].logoRotation = 0;
    }
}

/** @brief Request an immediate (zero-fade) reload of a save panel. */
void title_LoadSavePanelInstant_44F472(uint8_t panelIndex, const char *name)
{
    title_StepSavePanels_44F489(panelIndex, name, 0.0f);
}

/** @brief Per-frame tick + load-request dispatch for the save carousel.
 *  Original: title.c */
void title_StepSavePanels_44F489(uint8_t panelIndex, const char *loadName, float dt)
{
    double v3;
    int properties;
    float v5;
    struct layer *layer;
    uint8_t j;
    uint8_t v8;
    uint8_t i;
    uint8_t k;
    uint8_t flagOut[4];
    int v13;

    v8 = 0;
    if (loadName) {
        strcpy(title_SavePanels_64A880[panelIndex].loadName, loadName);
        title_SavePanels_64A880[panelIndex].loadState = 4;
    } else {
        v13 = 0;
        *(uint8_t *)&v13 = 0;
        for (i = 0; i < 3u; ++i) {
            if (!title_SavePanels_64A880[i].loadState) {
                *(uint8_t *)&v13 = backdrop_null_428A94(flagOut);
                break;
            }
        }
        for (j = 0; j < 3u; ++j) {
            uint8_t v10 = (j + title_SelectedSavePanel_64A9CC) % 3;
            switch (title_SavePanels_64A880[v10].loadState) {
            case 0u:
                if ((uint8_t)v13 != 1)
                    continue;
                v8 = 0;
                break;
            case 1u:
                title_SavePanels_64A880[v10].animScale = title_SavePanels_64A880[v10].animScale - dt;
                if (title_SavePanels_64A880[v10].animScale < 0.0f) {
                    title_SavePanels_64A880[v10].animScale = 0.0f;
                    title_SavePanels_64A880[v10].loadState = 3;
                }
                continue;
            case 2u:
                title_SavePanels_64A880[v10].animScale = title_SavePanels_64A880[v10].animScale + dt;
                if (title_SavePanels_64A880[v10].animScale > 1.0f) {
                    title_SavePanels_64A880[v10].animScale = 1.0f;
                    title_SavePanels_64A880[v10].loadState = 3;
                }
                continue;
            case 3u:
                continue;
            case 4u:
                if (title_SavePanels_64A880[v10].animScale > 0.0f)
                    title_SavePanels_64A880[v10].animScale = title_SavePanels_64A880[v10].animScale - dt;
                if (title_SavePanels_64A880[v10].animScale <= 0.0f) {
                    title_SavePanels_64A880[v10].animScale = 0.0f;
                    title_SavePanels_64A880[v10].loadId =
                        backdrop_Load_428A77(title_SavePanels_64A880[v10].backdrop,
                                             title_SavePanels_64A880[v10].loadName);
                    title_SavePanels_64A880[v10].loadedFlag = 0;
                    title_SavePanels_64A880[v10].loadState = 0;
                }
                continue;
            default:
                /* assert(FALSE) -- FALSE_5F3EE4 / TITLE_C_5F3EB4 : 2760. */
                continue;
            }
            while (v8 < 3u) {
                if (title_SavePanels_64A880[v8].loadId == flagOut[0]) {
                    title_SavePanels_64A880[v8].loadedFlag = 1;
                    title_SavePanels_64A880[v8].loadState = 2;
                    title_SavePanels_64A880[v8].isEmptySlot =
                        strcmp(title_SavePanels_64A880[v8].loadName, EMPTY_5F3EAC) == 0;
                    break;
                }
                ++v8;
            }
        }
        for (k = 0; k < 3u; ++k) {
            layer = backdrop_GetLayer_42839E(title_SavePanels_64A880[k].backdrop);
            layer->properties &= 0xFFFFFFFC;
            v3 = title_SavePanels_64A880[k].animScale * title_SavePanels_64A880[k].fadeAlpha;
            v5 = (float)v3;
            if (v3 > 0.0 && v5 < 1.0f) {
                properties = layer->properties;
                properties = (properties & ~0xFF) | ((properties | 3) & 0xFF);
                layer->properties = properties;
            }
            layer->color.a = (uint8_t)(int)(v5 * 255.0f);
            layers_SetVisible_43A922(game_shadowPool_6493E0, layer, layer->color.a != 0);
        }
    }
}

/** @brief Per-frame carousel-rotation animator. */
void title_StepCarouselRotation_44F911(struct title_menu_state *menuState, float dt)
{
    double v2;
    uint8_t v3;
    float t;
    float v5;
    uint8_t i;
    float v7;

    v7 = 1.0f;
    if (title_CarouselVelocity_649800 != 0.0f) {
        v2 = title_CarouselVelocity_649800 * dt / (double)1.2717f + title_CarouselPhase_64A9C8;
        title_CarouselPhase_64A9C8 = (float)v2;
        if (v2 > 0.0) {
            if (title_CarouselPhase_64A9C8 >= 1.0f) {
                title_CarouselVelocity_649800 = 0.0f;
                title_CarouselPhase_64A9C8 = 0.0f;
            }
        } else {
            title_CarouselVelocity_649800 = 0.0f;
            title_CarouselPhase_64A9C8 = 0.0f;
        }
        if (title_CarouselPhase_64A9C8 <= 0.5f)
            v5 = title_CarouselPhase_64A9C8;
        else
            v5 = 1.0f - title_CarouselPhase_64A9C8;
        t = 1.0f - v5 * 2.0f;
        v7 = math_SmoothStep_43D9C4(t);
        for (i = 0; i < 4u; ++i) {
            v3 = (uint8_t)(int)(v7 * 254.0f);
            fonts_SetLayerAlpha_433D0E(5u, i, v3);
        }
        if (((title_CarouselPhase_64A9C8 > 0.5f && title_CarouselVelocity_649800 > 0.0f)
             || (title_CarouselPhase_64A9C8 < 0.5f && title_CarouselVelocity_649800 < 0.0f))
            && !title_CarouselMidGate_64A968) {
            /* The front panel index RefreshSavePanelLabels returns in al
             * becomes the selected save panel (0x44FA87). */
            title_SelectedSavePanel_64A9CC = title_RefreshSavePanelLabels_44FAAF(menuState);
            title_InstallMenuEntries_451EE6(menuState, 15, 0);
            title_CarouselMidGate_64A968 = 1;
        }
    }
    title_CarouselFadeAlpha_649C68 = v7;
}

/** @brief Place the 3 save-panel backdrops on the carousel circle. */
void title_PlaceCarouselPanels_44FB8C(float phase)
{
    double v1;
    double v2;
    struct layer *Layer_42839E;
    unsigned int i;

    if (title_CarouselVelocity_649800 > 0.0f)
        phase = phase - 0.33333334f;
    for (i = 0; i < 3; ++i) {
        Layer_42839E = backdrop_GetLayer_42839E(title_SavePanels_64A880[i].backdrop);
        v1 = sin((phase + 0.5f) * 2.0 * (double)3.1415927f + i * (double)2.0944057f);
        title_SavePanels_64A880[i].screenX = (int16_t)(int)(v1 * 180.0 - 128.0);
        v2 = cos((phase + 0.5f) * 2.0 * (double)3.1415927f + i * (double)2.0944057f);
        title_SavePanels_64A880[i].screenY = (int16_t)(int)(v2 * 140.0 - 20.0);
        title_SavePanels_64A880[i].depthScale =
            (float)(cos(2.0 * phase * (double)3.1415927f + i * (double)2.0944057f) * 0.3700000047683716
                    + 1.0 - 0.3700000047683716);
        Layer_42839E->left = title_SavePanels_64A880[i].screenX
                           + (1.0f - title_SavePanels_64A880[i].depthScale * 640.0f / 640.0f) * 0.5f * 256.0f;
        Layer_42839E->top = title_SavePanels_64A880[i].screenY
                          + (1.0f - title_SavePanels_64A880[i].depthScale) * 0.5f * 160.0f;
        Layer_42839E->xScale = title_SavePanels_64A880[i].depthScale * 640.0f / 640.0f;
        Layer_42839E->yScale = title_SavePanels_64A880[i].depthScale;
    }
}

/** @brief Multi-target alpha-fade for the save-slot carousel page. */
void title_FadeCarouselEntries_44FDA3(float alpha, char applyToPanels, char applyToMenu,
                                      char includeSelected, char excludeOthers)
{
    uint8_t v5;
    uint8_t i;
    uint8_t j;

    if (applyToMenu) {
        for (i = 2; i < 5u; ++i) {
            v5 = (uint8_t)(int)(alpha * 254.0f);
            fonts_SetLayerAlpha_433D0E(5u, i, v5);
        }
    }
    if (applyToPanels) {
        for (j = 0; j < 3u; ++j) {
            if ((j != title_SelectedSavePanel_64A9CC || includeSelected)
                && (j == title_SelectedSavePanel_64A9CC || !excludeOthers)) {
                title_SavePanels_64A880[j].fadeAlpha = alpha;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  title_GetPilotBioCount_43D2E0 (0x43D2E0)                            */
/* ------------------------------------------------------------------ */

/** @brief Count of selectable pilot bios given the unlock level. */
char title_GetPilotBioCount_43D2E0(uint8_t a1)
{
    if (a1 < 5u)
        return 4;
    else
        return 5;
}

/* ------------------------------------------------------------------ */
/*  title_LineStartCallback_4548E0 (0x4548E0)                           */
/* ------------------------------------------------------------------ */

/** @brief Per-line horizontal start offset for the pilot-bio text layout. */
int16_t title_LineStartCallback_4548E0(int16_t lineIndex)
{
    int textXBase;

    if (title_PilotBios_5F29E8[(uint8_t)title_CurrentPilot_649804].maxLineIndex <= lineIndex)
        textXBase = 0;
    else
        textXBase = title_PilotBios_5F29E8[(uint8_t)title_CurrentPilot_649804].textXBase;
    return (int16_t)(640 * textXBase / 512);
}

/* ------------------------------------------------------------------ */
/*  title_RefreshSavePanelLabels_44FAAF (0x44FAAF)                      */
/* ------------------------------------------------------------------ */

/** @brief Refresh the save-slot carousel labels (menu entries 0..3) from the current carousel page
 *  cursor.
 *  Original: title.c */
char title_RefreshSavePanelLabels_44FAAF(struct title_menu_state *menuState)
{
    char frontPanel;
    uint8_t saveData[20];

    frontPanel = (char)((3 - title_CarouselPageCursor_649C6C) % 3);
    menuState->entryLabels[0] = title_SavePanels_64A880[frontPanel].name;
    menuState->entryLabels[1] = text_GetString_48CD2A(title_SavePanels_64A880[frontPanel].rankIndex + 146);
    menuState->entryLabels[2] = title_SavePanels_64A880[(frontPanel + 1) % 3].name;
    menuState->entryLabels[3] = title_SavePanels_64A880[(frontPanel + 2) % 3].name;
    if (title_SavePanels_64A880[frontPanel].saveData)
    {
        loadsave_UnpackMedals_43B2F2(title_SavePanels_64A880[frontPanel].saveData, saveData);
        title_RenderMedalCounts_44FE79(saveData);
    }
    else
    {
        title_RenderMedalCounts_44FE79(0);
    }
    return frontPanel;
}

/* ------------------------------------------------------------------ */
/*  title_PopulateSavePanels_44F0C8 (0x44F0C8)                          */
/* ------------------------------------------------------------------ */

static char LEVEL_D_5F3E94[]  = "level%d";
static char DASH3_5F3E9C[]    = "---";
static char DASH3_5F3EA0[]    = "---";
static char EMPTY_5F3EA4[]    = "empty";

/** @brief Fill the three save-carousel panels from the saved slots.
 *  Original: title.c */
void title_PopulateSavePanels_44F0C8(void)
{
    char    usedMask;
    uint8_t level;
    char    name[32];
    uint8_t saveData[20];
    unsigned int i;

    usedMask = loadsave_GetSlotUsedMask_43B131();
    title_SelectedSavePanel_64A9CC = loadsave_GetLastSlotIndex_43B13B();
    title_CarouselPageCursor_649C6C = (char)((3 - title_SelectedSavePanel_64A9CC) % 3);
    for (i = 0; i < 3; ++i)
    {
        if (((uint8_t)usedMask & (1 << i)) != 0)
        {
            title_SavePanels_64A880[i].saveData = loadsave_GetSaveSlot_43B145((uint8_t)i);
            /* assert(Slot[i].SavedGame) -- title.c:2613. */
            level = title_SavePanels_64A880[i].saveData->level;
            if (level > 15)
                level = 15;
            sprintf(name, LEVEL_D_5F3E94, level);
            strcpy(title_SavePanels_64A880[i].name, title_SavePanels_64A880[i].saveData->name);
            if (strlen(title_SavePanels_64A880[i].name) != 3)
                strcpy(title_SavePanels_64A880[i].name, DASH3_5F3E9C);
            title_SavePanels_64A880[i].rankIndex = title_SavePanels_64A880[i].saveData->rankIndex;
            loadsave_UnpackMedals_43B2F2(title_SavePanels_64A880[i].saveData, saveData);
            title_RenderMedalCounts_44FE79(saveData);
        }
        else
        {
            title_SavePanels_64A880[i].saveData = NULL;
            title_SavePanels_64A880[i].rankIndex = 0;
            strcpy(title_SavePanels_64A880[i].name, DASH3_5F3EA0);
            sprintf(name, EMPTY_5F3EA4);
            title_RenderMedalCounts_44FE79(NULL);
        }
        backdrop_CopyTilesFromSlice_427C52(title_SavePanels_64A880[i].backdrop,
                                           title_NextBackground_64AAC0, (uint16_t)(20 * i));
        title_LoadSavePanelInstant_44F472((uint8_t)i, name);
        title_SavePanels_64A880[i].fadeAlpha = 1.0f;
        title_SavePanels_64A880[i].animScale = 0.0f;
    }
    title_PlaceCarouselPanels_44FB8C((float)title_CarouselPageCursor_649C6C / 3.0f);
}

/* ------------------------------------------------------------------ */
/*  title_BuildLogoSceneNodes_4503E5 (0x4503E5)                         */
/* ------------------------------------------------------------------ */

/** @brief Pose the five "layer_N" parts of the rotating title logo and push them onto a scene-node
 *  list.
 *  Original: title.c */
void title_BuildLogoSceneNodes_4503E5(struct hal_scene_node **headLink, float scale,
                                      float rotPhase, float t)
{
    struct math_matrix4x3 m;
    struct hal_scene_node *tn;
    char  Buffer[12];
    uint8_t i;
    float sx;
    float rotX;
    float rotY;

    if (scale <= 0.050000001f)
        return;
    math_SetScaleMatrix_568670(&m, scale * 0.75f, scale * 0.75f, scale * 0.75f);
    sx = math_SmoothStep_43D9C4(t);
    if (sx > 0.5f)
        sx = 1.0f - sx;
    sx = 1.0f - sx / 1.4f;
    math_ScaleMatrix_5685F0(&m, sx, sx, sx);
    rotX = (float)(sin((double)rotPhase / 29.0) * 3.5 + 90.0);
    math_RotateMatrixX_5686B0(&m, rotX);
    rotY = (float)(sin((double)rotPhase / 37.0) * 3.5);
    math_RotateMatrixY_568790(&m, rotY);
    math_RotateMatrixZ_568870(&m, math_SmoothStep_43D9C4(scale) * 360.0f);
    math_RotateMatrixZ_568870(&m, math_SmoothStep_43D9C4(t) * 360.0f);
    math_TranslateMatrix_568580(&m, 0.0f, 0.5f, 15.0f);
    for (i = 0; i < 5; ++i) {
        sprintf(Buffer, "layer_%d", 4 - i);
        tn = (struct hal_scene_node *)object_FindPartByName_471C50(title_LogoModel_64A5A0, Buffer, NULL);
        /* assert(tn) -- title.c:3194. */
        memcpy(&tn->localTransform, &m, sizeof(m));
        tn->nextSibling = *headLink;
        if (tn->nextSibling)
            tn->nextSibling->prev_scene_node = (struct hal_scene_node **)tn;
        tn->prev_scene_node = NULL;
        *headLink = tn;
    }
}

/* ------------------------------------------------------------------ */
/*  title_AnimateRebelLogos_4505F2 (0x4505F2)                           */
/* ------------------------------------------------------------------ */

/** @brief Spin the rebel logo shown on each occupied save-carousel panel and push it onto
 *  title_LogoSceneRoot_64970C. */
void title_AnimateRebelLogos_4505F2(struct hal_scene_view *unusedView, float t)
{
    struct hal_scene_node *node;
    struct math_matrix4x3 *m;
    uint8_t i;
    float sx;
    float x;
    float dy;
    float degrees;

    (void)unusedView;
    if (t <= 0.050000001f)
        return;
    for (i = 0; i < 3; ++i) {
        if (!title_SavePanels_64A880[i].isEmptySlot)
            continue;
        sx = t * 0.40000001f * title_SavePanels_64A880[i].depthScale
             * title_SavePanels_64A880[i].animScale * title_SavePanels_64A880[i].fadeAlpha;
        if (sx <= 0.0049999999f)
            continue;
        x = ((float)title_SavePanels_64A880[i].screenX + 128.0f) * 0.0352f;
        dy = ((float)title_SavePanels_64A880[i].screenY + 160.0f) * 0.02842f - 2.3f;
        /* The logo instance's part0 at +0x0C is used as a scene node. */
        node = (struct hal_scene_node *)&title_RebelLogo_6493F8[i]->part0;
        m = &node->localTransform;
        math_SetScaleMatrix_568670(m, sx, sx, sx);
        math_RotateMatrixX_5686B0(m, 180.0f);
        title_SavePanels_64A880[i].logoRotation =
            title_SavePanels_64A880[i].depthScale / 2.0f + 2.0f + title_SavePanels_64A880[i].logoRotation;
        degrees = (float)(fmod((double)title_SavePanels_64A880[i].logoRotation, 180.0) - 90.0);
        title_SavePanels_64A880[i].logoRotation =
            math_SmoothStep_43D9C4((float)(fabs((double)degrees) / 90.0)) * 3.5f
            + title_SavePanels_64A880[i].logoRotation;
        math_RotateMatrixY_568790(m, degrees);
        math_RotateMatrixZ_568870(m, 180.0f);
        math_TranslateMatrix_568580(m, x, dy, 15.0f);
        node->nextSibling = title_LogoSceneRoot_64970C;
        if (title_LogoSceneRoot_64970C)
            node->nextSibling->prev_scene_node = (struct hal_scene_node **)node;
        node->prev_scene_node = NULL;
        title_LogoSceneRoot_64970C = node;
    }
}
