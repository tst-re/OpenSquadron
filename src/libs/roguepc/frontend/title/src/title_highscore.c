/**
 * @file title_highscore.c
 * @brief Faithful 1:1 port of the title module's high-scores screen
 *        ("Rogues Gallery") -- 2D fonts-driven table with slide-in
 *        animation (C5).
 *
 * Covers:
 *   - title_InitHighScoreState_455DC8   (reset the page state)
 *   - title_RenderHighScoresScreen_455DEA (per-frame state machine +
 *     5-row table layout / animation)
 *   - title_FadeHighScoresEntries_459403 (one-shot row alpha set)
 *
 * Pure 2D (fonts + layers + backdrop).
 *
 * Original source file: title.c (binary).
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "layers/layers.h"
#include "math/misc.h"      /* math_SmoothStep_43D9C4 */
#include "game/game.h"      /* game_shadowPool_6493E0, title_ScreenElapsed_64A978 */
#include "input/device.h"

/* Page-change button masks (verbatim from the binary). */
#define HS_BTN_PREV_MASK 0x200800
#define HS_BTN_NEXT_MASK 0x100400

/*
 * The medal-icon column string (0x5F4400). Drawn with font set 8 (layer 1)
 * at (-205,-122). Per table row it emits three FX-glyph medal icons at the
 * three tab stops -- `\t\004` (gold), `\t\003` (silver), `\t\002` (bronze) --
 * these control chars index fonts_fxMatIdsSolid_6477D6[] (loaded from
 * "m_gold"/"m_silver"/"m_bronze" by fonts_LoadFxMaterials, called from
 * title_InitMenuScene). The 14 '~' chars step the cursor down inside the row
 * and "\n\n\n" advances to the next row (68 px pitch, matching the name
 * column). Five rows; the last has no trailing separator. The bytes are
 * spelled out here because the data export strips control characters.
 */
static const char title_MedalIconHeader_5F4400[] =
    "\t\004\t\003\t\002~~~~~~~~~~~~~~\n\n\n"
    "\t\004\t\003\t\002~~~~~~~~~~~~~~\n\n\n"
    "\t\004\t\003\t\002~~~~~~~~~~~~~~\n\n\n"
    "\t\004\t\003\t\002~~~~~~~~~~~~~~\n\n\n"
    "\t\004\t\003\t\002";

/* Format strings (0x5F43C8 .. 0x5F43F8; control characters decoded from
 * the PE image). */
static const char S_S_5F43C8[] = "\t\t%s\t\t\t\n\t\t%s";
static const char Format_5F43D8[] = "\n\n\n";
static const char D_S_5F43DC[] = "%d%s\n\n\n\n";
static const char D_5F43E8[] = "%d\n\n\n\n";
static const char D_5F43F0[] = "%d\n\n\n\n";
static const char D_5F43F8[] = "%d\n\n\n\n";

struct title_highscore_state *title_InitHighScoreState_455DC8(void)
{
    title_HighScoreState_64AA18.stage = 0;
    title_HighScoreState_64AA18.topRow = 0;
    title_HighScoreState_64AA18.timer = 0.0f;
    return &title_HighScoreState_64AA18;
}

void title_RenderHighScoresScreen_455DEA(struct game_high_score *highScoreTable,
                                         struct title_highscore_state *hState,
                                         char controllerIndex, float deltaTime,
                                         float fadeAlpha, char animFlag)
{
    struct layer *layer;
    struct layer *l;
    char *levelName;
    const char *rankLabel;
    const char *placeSuffix;
    uint8_t tier;
    float slide;
    float sign;
    float pulse;
    float pulseInv;
    float alpha254;
    char  Destination[24];
    char  pageStep;
    char  k;
    char  i;
    char  j;
    /* -0x12C: medalTabStops[4] directly followed by tabStops[6] (-0x124). */
    int16_t tabStopBlock[10];
    int16_t *medalTabStops = &tabStopBlock[0];
    int16_t *tabStops = &tabStopBlock[4];
    char  Buffer[128];
    char  columnText[3][48];
    struct hal_color_rgba rgb;

    tabStops[0] = 45;
    tabStops[1] = 90;
    tabStops[2] = 320;
    tabStops[3] = 360;
    tabStops[4] = 400;
    tabStops[5] = 0;
    medalTabStops[0] = 317;
    medalTabStops[1] = 357;
    medalTabStops[2] = 397;
    medalTabStops[3] = 0;
    alpha254 = 0.0f;
    /* assert(hState) -- title.c:4944. */
    switch (hState->stage) {
    case 0:
        fonts_SetTabStops_436316(0xB, tabStops, 5);
        fonts_SetTabStops_436316(5, tabStops, 5);
        fonts_SetLayoutFlags_434B08(1, 0, 0);
        Buffer[0] = 0;
        title_HighScoreText_649C70[0] = Buffer[0];
        columnText[2][0] = 0;
        columnText[1][0] = columnText[2][0];
        columnText[0][0] = columnText[1][0];
        k = 0;
        for (i = hState->topRow; i < hState->topRow + 5; ++i, ++k) {
            /* Tier from the zero-extended packed score; the sum is kept in
             * a byte before the shift. */
            tier = (uint8_t)(((uint16_t)highScoreTable[i].packedMedals & 0x1F)
                             + 2 * (((uint16_t)highScoreTable[i].packedMedals >> 5) & 0x1F)
                             + 4 * (((uint16_t)highScoreTable[i].packedMedals >> 10) & 0x1F));
            tier = (uint8_t)(tier >> 2);
            if (tier >= 0x10)
                tier = 15;
            rankLabel = text_GetString_48CD2A(tier + 146) + 1;
            levelName = text_GetString_48CD2A(highScoreTable[i].level);
            sprintf(&title_HighScoreText_649C70[strlen(title_HighScoreText_649C70)], S_S_5F43C8,
                    levelName, rankLabel);
            /* byte_649C6F[strlen(text)] = 0 (0x456022): the store lands on
             * the last character of text. */
            title_HighScoreText_649C70[strlen(title_HighScoreText_649C70) - 1] = 0;
            sprintf(&title_HighScoreText_649C70[strlen(title_HighScoreText_649C70)], Format_5F43D8);
            if (i == 0)
                placeSuffix = text_GetString_48CD2A(194);
            else if (i == 1)
                placeSuffix = text_GetString_48CD2A(195);
            else if (i == 2)
                placeSuffix = text_GetString_48CD2A(196);
            else
                placeSuffix = text_GetString_48CD2A(197);
            sprintf(&Buffer[strlen(Buffer)], D_S_5F43DC, i + 1, placeSuffix);
            sprintf(&columnText[0][strlen(columnText[0])], D_5F43E8,
                    ((uint16_t)highScoreTable[i].packedMedals >> 10) & 0x1F);
            sprintf(&columnText[1][strlen(columnText[1])], D_5F43F0,
                    ((uint16_t)highScoreTable[i].packedMedals >> 5) & 0x1F);
            sprintf(&columnText[2][strlen(columnText[2])], D_5F43F8,
                    (uint16_t)highScoreTable[i].packedMedals & 0x1F);
            strcpy(Destination, highScoreTable[i].name);
            fonts_SetupLayer_43432A(5, Destination, (uint16_t)(k + 2), -177, (int16_t)(68 * k - 156));
        }
        fonts_SetupLayer_43432A(0xB, title_HighScoreText_649C70, 1, -259, -128);
        fonts_SetupLayer_43432A(0xB, Buffer, 2, -218, -128);
        fonts_SetLayoutFlags_434B08(2, 640, 0);
        for (j = 0; j < 3; ++j)
            fonts_SetupLayer_43432A(0xB, columnText[j], (uint16_t)(j + 3),
                                    (int16_t)((uint16_t)medalTabStops[j] + (j == 2) - 526), -130);
        fonts_SetLayoutFlags_434B08(1, 0, 0);
        for (k = 0; k < 5; ++k) {
            fonts_SetLayerScale_434073(5, (uint16_t)(k + 2), 0.70999998f);
            fonts_SetLayerColor_433C82(5, (uint16_t)(k + 2), &ui_PromptColor_5F29C4);
        }
        for (j = 1; j <= 5; ++j) {
            fonts_SetLayerColor_433C82(0xB, (uint16_t)j, &app_CopyrightColor_5F29BC);
            fonts_SetLayerScale_434073(0xB, (uint16_t)j, 1.0f);
        }
        fonts_SetTabStops_436316(8, medalTabStops, 7);
        fonts_SetupLayer_43432A(8, (char *)title_MedalIconHeader_5F4400, 1, -205, -122);
        layer = fonts_GetLayer_434254(8, 1);
        layers_SetPriority_43A9D7(game_shadowPool_6493E0, layer, 0x19);
        fonts_SetLayerColor_433C82(8, 1, &title_Color_5F29C0);
        fonts_SetLayerScale_434073(8, 1, 1.0f);
        fonts_SetLayoutFlags_434B08(2, 640, 0);
        fonts_ClearTabStops_436370(0xB);
        fonts_ClearTabStops_436370(8);
        fonts_ClearTabStops_436370(5);
        for (j = 0; j < 5; ++j) {
            layer = fonts_GetLayer_434254(0xB, (uint16_t)(j + 1));
            hState->restLeft[j] = layer->left;
            hState->restTop[j] = layer->top;
            layer = fonts_GetLayer_434254(5, (uint16_t)(j + 2));
            hState->restLeft[j + 5] = layer->left;
            hState->restTop[j + 5] = layer->top;
            if (j < 1) {
                layer = fonts_GetLayer_434254(8, (uint16_t)(j + 1));
                hState->restLeft[j + 10] = layer->left;
                hState->restTop[j + 10] = layer->top;
            }
        }
        hState->stage = 1;
        /* fall through */
    case 1:
        hState->timer = deltaTime * 1.2717f + hState->timer;
        if (hState->timer > 1.0f)
            hState->timer = 1.0f;
        alpha254 = hState->timer * 254.0f;
        if (hState->timer == 1.0f) {
            hState->timer = 0.0f;
            hState->stage = 2;
        }
        break;
    case 2:
        pageStep = 1;
        hState->timer = hState->timer + deltaTime;
        alpha254 = 254.0f;
        if (animFlag) {
            if ((input_GetButtonsPressed_43E4BE((uint8_t)controllerIndex) & HS_BTN_PREV_MASK) != 0) {
                hState->timer = 10.0f;
                pageStep = -1;
            }
            if ((input_GetButtonsPressed_43E4BE((uint8_t)controllerIndex) & HS_BTN_NEXT_MASK) != 0)
                hState->timer = 10.0f;
        }
        if (hState->timer >= 10.0f) {
            snd_KeyOnPageLocked_58EE59(123, 60, 0x40);
            hState->pageStep = pageStep;
            hState->timer = 0.0f;
            hState->stage = 3;
        }
        break;
    case 3:
        hState->timer = deltaTime * 1.2717f + hState->timer;
        if (hState->timer > 1.0f)
            hState->timer = 1.0f;
        alpha254 = (1.0f - hState->timer) * 254.0f;
        if (hState->timer == 1.0f) {
            hState->topRow = (char)(hState->topRow + 5 * hState->pageStep);
            if (hState->topRow >= 10)
                hState->topRow = 0;
            if (hState->topRow < 0)
                hState->topRow = 5;
            hState->timer = 0.0f;
            hState->stage = 0;
        }
        break;
    default:
        break;
    }
    for (j = 0; j < 8; ++j) {
        layer = fonts_GetLayer_434254(0xB, (uint16_t)j);
        layers_SetVisible_43A922(title_GlyphLayerPool_649708, layer, 0);
    }
    for (j = 0; j < 5; ++j) {
        slide = math_SmoothStep_43D9C4(1.0f - alpha254 * fadeAlpha / 254.0f) * 350.0f;
        if (hState->stage == 3)
            slide = slide * -1.0f;
        slide = slide * 1.5f;
        fonts_SetLayerAlpha_433D0E(0xB, (uint16_t)(j + 1), 0xFF);
        layer = fonts_GetLayer_434254(0xB, (uint16_t)(j + 1));
        if (j >= 2)
            sign = 1.0f;
        else
            sign = -1.0f;
        layer->top = sign * slide + hState->restTop[j];
        fonts_SetLayerAlpha_433D0E(5, (uint16_t)(j + 2), 0xFE);
        layer = fonts_GetLayer_434254(5, (uint16_t)(j + 2));
        layer->top = hState->restTop[j + 5] + slide;
        if (j < 1) {
            fonts_SetLayerAlpha_433D0E(8, (uint16_t)(j + 1), 0xFE);
            layer = fonts_GetLayer_434254(8, (uint16_t)(j + 1));
            layer->top = hState->restTop[j + 10] + slide;
        }
    }
    for (j = 0; j < 5; ++j) {
        pulse = (float)(sin((double)(title_ScreenElapsed_64A978 / 10.0f)
                            + (double)(4 - j) * (double)3.1415927f / 3.0) * 0.5 + 0.5);
        pulse = math_SmoothStep_43D9C4(pulse);
        pulseInv = 1.0f - pulse;
        rgb.r = (uint8_t)(int)(title_Color_5F29C8.r * pulse + pulseInv * 255.0f);
        rgb.g = (uint8_t)(int)(title_Color_5F29C8.g * pulse + pulseInv * 255.0f);
        rgb.b = (uint8_t)(int)(title_Color_5F29C8.b * pulse + pulseInv * 255.0f);
        fonts_SetLayerColor_433C82(5, (uint16_t)(j + 2), &rgb);
    }
    if (game_PlayerHighScoreRank_704254[0]) {
        l = backdrop_GetLayer_42839E(title_HiliteBackdrop_64A958);
        if (game_PlayerHighScoreRank_704254[0] - 1 < hState->topRow
            || game_PlayerHighScoreRank_704254[0] - 1 >= hState->topRow + 5) {
            layers_SetVisible_43A922(game_shadowPool_6493E0, l, 0);
        } else {
            l->properties |= 3u;
            l->color = title_Color_5F29E0;
            l->xScale = 3.9000001f;
            l->yScale = 3.2f;
            l->left = -64.0f * l->xScale;
            l->top = -16.0f * l->yScale - 93.0f - 27.0f
                     + (game_PlayerHighScoreRank_704254[0] - hState->topRow - 1) * 68.0f;
            l->color.a = (uint8_t)(int)((sin((double)(title_ScreenElapsed_64A978 / 5.5f)) * 15.0 + 75.0)
                                        * alpha254 / 254.0 * fadeAlpha);
            layers_SetVisible_43A922(game_shadowPool_6493E0, l, l->color.a != 0);
        }
    }
}

/** @brief Set the alpha of the high-score rows in one shot.
 *  Original: title.c */
void title_FadeHighScoresEntries_459403(float alpha)
{
    uint8_t i;
    uint8_t j;
    uint8_t v3;

    v3 = (uint8_t)(int)(alpha * 254.0f);
    for (i = 0; i < 4; ++i)
        fonts_SetLayerAlpha_433D0E(5, i, v3);
    for (j = 2; j < 0x10; ++j)
        fonts_SetLayerAlpha_433D0E(8, j, v3);
}
