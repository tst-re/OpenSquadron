/**
 * @file title_credits.c
 * @brief Faithful 1:1 port of the title module's end-credits scrolling
 *        screen + compiled-script playback (C5).
 *
 * Covers:
 *   - title_RunCreditsScreen_459483   (per-frame credits-roll loop)
 *   - title_InitCreditsScene_4598D2   (scene-context + pool setup)
 *   - title_StartCreditsMusic_45998C  (credits music + EQ profile)
 *   - title_AllocCredits_459A29       (alloc scroller widget)
 *   - title_StepCreditsScroller_459B05 (5-state scroller stepper)
 *   - title_ParseCreditsScript_459DA0 (parse one credits page)
 *   - title_LoadCreditsBuffers_45A78F (per-line scratch buffers)
 *   - title_LayoutCreditsPage_45A869  (continuous-scroll layout)
 *   - title_FreeCreditsBuffers_45AEB4 (release scratch buffers)
 *
 * Faithful 2D (fonts + layers + backdrop). The audio half (song load /
 * instrument set / mixer cues) and the resource-thread loaders are
 * real-named stubs (title_stubs.c) until their owning libs land.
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
#include "layers/layers.h"
#include "math/matrix.h"   /* math_SetIdentity_568550 */
#include "math/misc.h"     /* math_SmoothStep_43D9C4 */
#include "hal/view.h"
#include "hal/command.h"
#include "hal/backend.h"
#include "hal/scene.h"
#include "hal/surface.h"
#include "hal/state.h"
#include "game/game.h"
#include "gsys/memory.h"
#include "input/device.h"
#include "snd/snd.h"
#include "snd/snd_songpage.h"

/* String literals decoded from the PE (export blanks them); ASCII only. */
static char       CREDITS_5F476C[]  = "credits";
static const char MEDAL_SH_5F4774[] = "medal_sh";

/* Compiled credits script (the 6440-byte markup stream) lives in the
 * game's read-only data; provided by the game/text slice. Declared here
 * as the binary's CREDITS_5EB3DC head pointer. */
extern const char *const CREDITS_5EB3DC;

/** @brief Per-screen-entry scene-context + layer-pool setup for credits.
 *  Original: title.c */
void title_InitCreditsScene_4598D2(void)
{
    title_SceneContext_64A5A8.lightList = 0;
    title_SceneContext_64A5A8.overlayPass1 = 0;
    title_SceneContext_64A5A8.overlayPass0 = 0;
    title_SceneContext_64A5A8.viewportWidth  = 640;       /* +0x10 */
    title_SceneContext_64A5A8.viewportHeight = 300;       /* +0x14 */
    title_SceneContext_64A5A8.centerX = 320;
    title_SceneContext_64A5A8.centerY = 150;
    title_SceneContext_64A5A8.fov = 45.0f;
    title_SceneContext_64A5A8.nearClip = 0.1171875f;
    title_SceneContext_64A5A8.farClip = 93.75f;
    hal_SetClearEnabled_56EA90(0);
    hal_SetDitherMode_56E9C0(0);
    glide_sub_573D40();
    math_SetIdentity_568550(&title_SceneContext_64A5A8.matrix);
    game_shadowPool_6493E0 = layers_CreatePool_43A5B0(0x40);
    layerPool_6493F0 = layers_CreatePool_43A5B0(8);
    render_FrameCounter_704FE4 = 0;
    backdrop_null_428A6D();
}

/** @brief Begin the end-credits music + initialise its DSP / EQ profile.
 *  Original: title.c */
void title_StartCreditsMusic_45998C(void)
{
    title_CreditsEqParams_64A480.hardGain0 = 160;
    title_CreditsEqParams_64A480.hardEnable = 1;
    title_CreditsEqParams_64A480.hardGain1 = 160;
    title_CreditsEqParams_64A480.freqHigh = 120;
    title_CreditsEqParams_64A480.hardCutoff = 50;
    title_CreditsEqParams_64A480.softEnable = 1;
    title_CreditsEqParams_64A480.softGain0 = 1310;
    title_CreditsEqParams_64A480.softGain1 = 3932;
    title_CreditsEqParams_64A480.softGain2 = 6553;
    title_CreditsEqParams_64A480.softGain3 = 2048;
    snd_Cleanup_593B8D(&title_CreditsEqParams_64A480);
    audio_SetInstrument_45D488(0x20);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 94);
    snd_SendCommand_5933DA(0x7F, 0x32, 0xFE);
    snd_SendCommand_5933DA(0x78, 0x32, 0xFD);
}

/** @brief Allocate the credits scroller widget.
 *  Original: title.c */
struct title_credits *title_AllocCredits_459A29(void)
{
    uint8_t i;
    struct title_credits *c;

    c = gsys_Malloc_5846F0(0x64, 0);
    /* assert(c != NULL) -- C_5F47B0 / TITLE_C_5F4780 : 6280. */
    memset(c, 0, 0x64);
    fonts_LoadDefinition_432E5A(game_shadowPool_6493E0, 9, 0x12, 0x1000);
    fonts_InsertLayers_43429A(9, 0x14);
    for (i = 0; i < 0x12; ++i) {
        fonts_GetLayer_434254(9, i);
        fonts_SetLayerColor_433C82(9, i, &title_FrontColor0_5F29CC);
    }
    c->baseScript = CREDITS_5EB3DC;
    c->cursor = c->baseScript;
    c->scrollMode = 0;
    c->state = 0;
    c->endAfterHold = 0;
    return c;
}

/** @brief Per-frame stepper for the compiled-script credits scroller.
 *  Original: title.c */
void title_StepCreditsScroller_459B05(struct title_credits *credits, float masterAlpha, float deltaTime)
{
    struct layer *Layer_434254;
    int     v4;
    uint8_t i;
    uint8_t j;
    uint8_t v7;

    switch (credits->state) {
    case 0:
        credits->visibilityMask = title_ParseCreditsScript_459DA0(credits);
        if (credits->visibilityMask) {
            for (i = 0; i < 0x10; ++i) {
                if (((1 << i) & credits->visibilityMask) == 0) {
                    Layer_434254 = fonts_GetLayer_434254(9, i);
                    layers_SetVisible_43A922(game_shadowPool_6493E0, Layer_434254, 0);
                }
            }
            credits->fade = 0.0f;
            credits->state = 1;
            goto LABEL_11;
        }
        if (credits->scrollMode != 1)
            goto LABEL_11;
        title_LoadCreditsBuffers_45A78F(credits);
        credits->fade = 0.0f;
        credits->state = 4;
        break;
    case 1:
LABEL_11:
        credits->fade = deltaTime * 3.0f + credits->fade;
        if (credits->fade > 1.0f) {
            credits->holdTimer = 6.0f;   /* 1086324736 = 6.0f */
            credits->fade = 1.0f;   /* 1065353216 = 1.0f */
            credits->state = 2;
        }
        break;
    case 2:
        credits->holdTimer = credits->holdTimer - deltaTime;
        if (credits->holdTimer < 0.0f) {
            if (credits->endAfterHold)
                title_CreditsEndFlag_64984C = 1;
            else
                credits->state = 3;
        }
        break;
    case 3:
        credits->fade = credits->fade - deltaTime * 3.0f;
        if (credits->fade < 0.0f) {
            credits->fade = 0.0f;
            credits->state = 0;
        }
        break;
    case 4:
        credits->fade = deltaTime / 3.0f + credits->fade;
        if (credits->fade > 1.0f)
            credits->fade = 1.0f;   /* 1065353216 = 1.0f */
        if (title_LayoutCreditsPage_45A869(credits, deltaTime)) {
            do
                v4 = *credits->cursor++;
            while (v4 != 126);
            credits->fade = 0.0f;
            credits->state = 0;
        }
        break;
    default:
        break;
    }
    v7 = (uint8_t)(int)(credits->fade * masterAlpha * 254.0f);
    for (j = 0; j < 0x10; ++j) {
        if (((1 << j) & credits->visibilityMask) != 0)
            fonts_SetLayerAlpha_433D0E(9, j, v7);
    }
}

/** @brief Parse one credits-page worth of compiled script + emit layers.
 *  Original: title.c */
int title_ParseCreditsScript_459DA0(struct title_credits *credits)
{
    int16_t v1;
    int     y;
    int     v4;
    float   v6;
    float   top;
    int     v8;
    float   v9;
    float   v10;
    float   v11;
    unsigned int curr_layer;
    int16_t gap;
    int     v14;
    int     v15;
    struct layer *Layer_434254;
    struct layer *v18;
    struct layer *v19;
    int16_t curr_groupsize;
    float   scale[16];
    float   v22;
    char    chr;
    uint16_t v24[2];
    float   v25;
    int     text[32];
    int     v29;
    int     i;
    int16_t grp;
    int     v26;
    int     v32;

    v14 = 0;
    scale[0] = 0.75f;
    scale[1] = 0.5f;
    scale[2] = 0.40000001f;
    memset(&scale[3], 0, 0x34);
    v25 = 0.0f;
    v22 = 0.0f;
    v26 = 0;
    curr_layer = (unsigned int)-1;
    v15 = -1;
    curr_groupsize = -1;
    grp = 0;
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    while (!(v26 & 0xFF)) {
        chr = *credits->cursor++;
        if (!chr) {
            credits->cursor = credits->baseScript;
            credits->holdTimer = 5.0f;   /* 1084227584 = 5.0f */
            break;
        }
        if (chr == 35) {
            chr = *credits->cursor++;
            switch (chr) {
            case '#':
                chr = *credits->cursor++;
                /* assert(chr == ':') -- CHR_EQ_COLON_5F4A4C : 6512. */
                for (i = 0;; i = (chr - 48) + 10 * i) {
                    chr = *credits->cursor++;
                    if (chr < 48 || chr > 57)
                        break;
                }
                --credits->cursor;
                credits->holdTimer = (float)i;
                v26 = (v26 & ~0xFF) | 1;
                v29 = v14;
                goto LABEL_10;
            case 'c':
                fonts_SetLayoutFlags_434B08(2, 640, 0);
                grp = 0;
                continue;
            case 'e':
                chr = *credits->cursor++;
                /* assert(chr == ':') -- CHR_EQ_COLON_5F4980 : 6474. */
                grp = (int16_t)(*credits->cursor++ - 48);
                /* assert(1 <= grp <= curr_groupsize) -- : 6476. */
                v22 = v25;
                continue;
            case 'g':
                chr = *credits->cursor++;
                /* assert(chr == ':') -- CHR_EQ_COLON_5F48E8 : 6466. */
                curr_groupsize = (int16_t)(*credits->cursor++ - 48);
                /* assert(1 <= curr_groupsize <= 3) -- : 6468. */
                v25 = v22;
                continue;
            case 'l':
                fonts_SetLayoutFlags_434B08(1, 640, 0);
                grp = 0;
                continue;
            case 'm':
                chr = *credits->cursor++;
                /* assert(chr == ':') -- CHR_EQ_COLON_5F4A10 : 6501. */
                credits->scrollMode = (char)(*credits->cursor++ - 48);
                if (credits->scrollMode != 1)
                    continue;
                return 0;
            case 'p':
                chr = *credits->cursor++;
                /* assert(chr == ':') -- CHR_EQ_COLON_5F4870 : 6458. */
                gap = (int16_t)(*credits->cursor++ - 48);
                /* assert(gap <= 9) -- GAP_LTEQ_9_5F48AC : 6460. */
                v22 = (fonts_GetHeight_436182(9) * gap) / 2.0f + v22;
                continue;
            case 'q':
                credits->endAfterHold = 1;
                continue;
            case 'r':
                fonts_SetLayoutFlags_434B08(16, 640, 0);
                grp = 0;
                continue;
            case 's':
                v29 = v14;
                chr = *credits->cursor++;
                /* assert(chr == ':') -- CHR_EQ_COLON_5F47E4 : 6427. */
                v14 = *credits->cursor++ - 48;
LABEL_10:
                if (curr_layer != (unsigned int)-1) {
                    v11 = -320.0f;
                    if (curr_groupsize == 2 && grp == 1)
                        v11 = -320.0f - 128.0f;
                    if (curr_groupsize == 2 && grp == 2)
                        v11 = v11 + 128.0f;
                    if (curr_groupsize == 3 && grp == 1)
                        v11 = v11 - 213.0f;
                    if (curr_groupsize == 3 && grp == 3)
                        v11 = v11 + 213.0f;
                    int16_t v5 = (int16_t)(int)v22;
                    v1 = (int16_t)(int)v11;
                    fonts_SetupLayer_43432A(9, (char *)text, (uint16_t)curr_layer, v1, v5);
                    v10 = (float)fonts_SetLayerScale_434073(9, (uint16_t)curr_layer, scale[v29]);
                    Layer_434254 = fonts_GetLayer_434254(9, (uint16_t)curr_layer);
                    Layer_434254->top = Layer_434254->top - v10;
                    y = Layer_434254->offsets[Layer_434254->xTileCount - 1].y;
                    v22 = (fonts_GetHeight_436182(9) + y) * Layer_434254->yScale + Layer_434254->top + 5.0f;
                }
                ++curr_layer;
                v15 = 0;
                /* assert(curr_layer < 16) -- : 6453. */
                continue;
            default:
                /* assert(0) -- FALSE_5F4A88 : 6531. */
                break;
            }
        }
        *((char *)text + v15++) = chr;
        *((char *)text + v15) = 0;
    }
    if (!curr_layer || curr_layer == (unsigned int)-1)
        v8 = 0;
    else
        v8 = (1 << curr_layer) - 1;
    v32 = v8;
    v6 = 2000.0f;       /* v16 -- min top */
    {
        float v16 = 2000.0f;
        float v27 = 0.0f;
        for (v24[0] = 0; v24[0] < 0x10; ++v24[0]) {
            if (((1 << (int16_t)v24[0]) & v32) != 0) {
                v18 = fonts_GetLayer_434254(9, v24[0]);
                if (v16 >= v18->top)
                    top = v18->top;
                else
                    top = v16;
                v16 = top;
                v4 = v18->offsets[v18->xTileCount - 1].y;
                v9 = (fonts_GetHeight_436182(9) + v4) * v18->yScale + v18->top;
                if (v27 <= v9)
                    v6 = v9;
                else
                    v6 = v27;
                v27 = v6;
            }
        }
        for (v24[0] = 0; v24[0] < 0x10; ++v24[0]) {
            if (((1 << (int16_t)v24[0]) & v32) != 0) {
                v19 = fonts_GetLayer_434254(9, v24[0]);
                v19->top = v19->top - (v27 - v16) / 2.0f;
            }
        }
    }
    return v32;
}

/** @brief Populate the credits scroller's scratch + per-line buffers.
 *  Original: title.c */
void title_LoadCreditsBuffers_45A78F(struct title_credits *c)
{
    uint8_t i;

    for (i = 0; i < 0x10; ++i) {
        if (i >= 2) {
            c->buffers[i] = gsys_Malloc_5846F0(0x80, 0);
            /* assert(cell != NULL) -- C_MIN_I_MINUS_2_5F4AC0 : 6584. */
        }
    }
    c->buffers[0] = gsys_Malloc_5846F0(0x1000, 0);
    c->buffers[1] = gsys_Malloc_5846F0(0x1000, 0);
    /* assert(c->buffers[0] && c->buffers[1]) -- C_LEFT_AND_C_RIGHT_5F4AFC : 6590. */
    c->scrollOffset = 0.0f;
    c->scrollSpeed = 18.5f;
}

/** @brief Continuous-scroll variant of credits layout.
 *  Original: title.c */
char title_LayoutCreditsPage_45A869(struct title_credits *credits, float deltaTime)
{
    struct layer *layer;
    double v4;
    int16_t v5;
    int16_t v6;
    int16_t v7;
    uint8_t v8;
    char    v9;
    uint8_t curr_mid_layer;
    uint16_t v11[16];
    struct layer *Layer_434254;
    float   v13;
    char    v14;
    int     v15;
    float   v16[16];
    void   *v17[16];
    int     v18;
    int     v19;
    int     v20;
    const char *cursor;
    float   v22;

    v22 = 0.0f;
    v17[0] = credits->buffers[0];
    v17[1] = credits->buffers[1];
    v15 = 2;
    while ((unsigned)v15 < 0x10) {
        v17[v15] = credits->buffers[v15];
        v15 = (uint8_t)(v15 + 1);
    }
    v15 = 0;
    while ((unsigned)v15 < 0x10) {
        layer = fonts_GetLayer_434254(9, (uint16_t)v15);
        layers_SetVisible_43A922(game_shadowPool_6493E0, layer, 0);
        *(char *)v17[v15] = 0;
        v11[v15] = 0;
        v15 = (uint8_t)(v15 + 1);
    }
    v8 = 0;
    v18 = 2;
    curr_mid_layer = 2;
    cursor = credits->cursor;
    v13 = -credits->scrollOffset - 170.0f;
    v9 = 0;
    v20 = 0;
    v19 = 0;
    while (!(v19 & 0xFF)) {
        v14 = *cursor++;
        if (!v14)
            break;
        switch (v14) {
        case 126:
            credits->scrollMode = 0;
            title_FreeCreditsBuffers_45AEB4(credits);
            return 1;
        case 9:
            v8 = 1;
            break;
        case 35:
            /* assert(curr_mid_layer < 16) -- : 6648. */
            v8 = curr_mid_layer;
            if (v9 == 1)
                v18 = (uint8_t)(++curr_mid_layer);
            v16[v8] = v13;
            break;
        case 10:
            if (v9 == 1) {
                v15 = 0;
                while ((unsigned)v15 < 2) {
                    *((char *)v17[v15] + v11[v15]++) = 10;
                    *((char *)v17[v15] + v11[v15]) = 0;
                    v15 = (uint8_t)(v15 + 1);
                }
            }
            v8 = 0;
            v4 = fonts_GetLineAdvance_43646E(9) * 0.5 + v13;
            v13 = (float)v4;
            if (v4 < -170.0 || v13 > 170.0f) {
                v9 = 0;
                if (v13 > 170.0f)
                    v19 = (v19 & ~0xFF) | 1;
            } else {
                if (!v20) {
                    v22 = v13;
                    v20 = (v20 & ~0xFF) | 1;
                }
                v9 = 1;
            }
            break;
        default:
            if (v9 == 1) {
                *((char *)v17[v8] + v11[v8]++) = v14;
                *((char *)v17[v8] + v11[v8]) = 0;
            }
            break;
        }
    }
    fonts_SetLayoutFlags_434B08(16, 0, 0);
    v7 = (int16_t)(int)v22;
    fonts_SetupLayer_43432A(9, credits->buffers[0], 0, -7, v7);
    /* assert(strlen(c->buffers[0]) < 0x4000) -- : 6689. */
    (void)strlen(credits->buffers[0]);
    Layer_434254 = fonts_GetLayer_434254(9, 0);
    Layer_434254->yScale = 0.5f;
    Layer_434254->xScale = 0.5f;
    fonts_SetLayoutFlags_434B08(1, 0, 0);
    v5 = (int16_t)(int)v22;
    fonts_SetupLayer_43432A(9, credits->buffers[1], 1, 7, v5);
    /* assert(strlen(c->buffers[1]) < 0x4000) -- : 6696. */
    (void)strlen(credits->buffers[1]);
    Layer_434254 = fonts_GetLayer_434254(9, 1);
    Layer_434254->yScale = 0.5f;
    Layer_434254->xScale = 0.5f;
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    v15 = 2;
    while ((unsigned)v15 < curr_mid_layer) {
        v6 = (int16_t)(int)v16[v15];
        fonts_SetupLayer_43432A(9, credits->buffers[v15], (uint16_t)v15, -320, v6);
        /* assert(strlen(cell) < 128) -- : 6705. */
        (void)strlen(credits->buffers[v15]);
        fonts_SetLayerScale_434073(9, (uint16_t)v15, 0.60000002f);
        v15 = (uint8_t)(v15 + 1);
    }
    credits->visibilityMask = (1 << v18) - 1;
    /* The offset is a float accumulator: sub-unit steps add up frame by
     * frame (fld/fmul/fmul/fadd/fstp at 0x45AE96..0x45AEAB). */
    credits->scrollOffset = deltaTime * credits->scrollSpeed * 1.00781298f + credits->scrollOffset;
    return 0;
}

/** @brief Free the 16 per-line scratch buffers attached to the widget.
 *  Original: title.c */
void title_FreeCreditsBuffers_45AEB4(struct title_credits *credits)
{
    uint8_t i;

    gsys_free_584960(credits->buffers[0]);
    gsys_free_584960(credits->buffers[1]);
    for (i = 2; i < 0x10; ++i)
        gsys_free_584960(credits->buffers[i]);
}

void title_RunCreditsScreen_459483(uint8_t controllerIndex)
{
    struct layer *Layer_42839E;
    struct layer *v2;
    struct backdrop *v3;
    double v4;
    void *SongData_45D6C0;
    double v6;
    double v7;
    float v8;
    int v9;
    float t;
    char v11;
    float a2;
    struct title_credits *credits;
    float deltaTime;
    char v15;

    title_InitCreditsScene_4598D2();
    title_Background_64A474 = backdrop_LoadFromJPEG_427070(CREDITS_5F476C, 2, 64, 30, 0, game_ThreadIndex_704FF0);
    title_StartCreditsMusic_45998C();
    Layer_42839E = backdrop_GetLayer_42839E(title_Background_64A474);
    layers_Insert_43A665(game_shadowPool_6493E0, Layer_42839E, 0xA);
    v2 = backdrop_GetLayer_42839E(title_Background_64A474);
    layers_SetVisible_43A922(game_shadowPool_6493E0, v2, 1);
    backdrop_SetPosition_4283A9(title_Background_64A474, -320, -150);
    v3 = backdrop_CreateFromNative_427CBC((char *)MEDAL_SH_5F4774, 64, 64, 1);
    title_IrisLayer_6493F4 = backdrop_GetLayer_42839E(v3);
    title_IrisLayer_6493F4->properties |= 0x2400003u;
    title_IrisLayer_6493F4->color.r = 0;
    title_IrisLayer_6493F4->color.g = 0;
    title_IrisLayer_6493F4->color.b = 0;
    title_IrisLayer_6493F4->color.a = (uint8_t)-1;
    layers_Insert_43A665(layerPool_6493F0, title_IrisLayer_6493F4, 0xF);
    credits = title_AllocCredits_459A29();
    title_ScreenElapsed_64A978 = 0.0f;
    a2 = 1.0f;
    v8 = 0.0f;
    v11 = 0;
    v15 = 0;
    v9 = 0;
    title_CreditsEndFlag_64984C = 0;
    t = 1.0f;
    while (1) {
        deltaTime = game_CalcDeltaTime_43D4FB() * 1.1842999f;
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        title_ScreenElapsed_64A978 = deltaTime * 30.0f + title_ScreenElapsed_64A978;
        rand();
        v4 = v8 + deltaTime;
        v8 = (float)v4;
        if (v4 > 0.5 && !v11) {
            SongData_45D6C0 = audio_GetSongData_45D6C0(94);
            title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(0x20, 0x5E, SongData_45D6C0, 0);
            v11 = 1;
        }
        title_SceneContext_64A5A8.sceneRoot = 0;
        if (v9) {
            if (v9 == 1) {
                v7 = a2 - deltaTime;
                a2 = (float)v7;
                if (v7 < 0.0)
                    a2 = 0.0f;
                title_StepCreditsScroller_459B05(credits, 1.0f, deltaTime);
                if (a2 == 0.0f && !backdrop_IsActive_42895A()) {
                    backdrop_Init_428856(layerPool_6493F0, &title_SceneContext_64A5A8, 16.0f);
                    snd_PageSetVolumeLocked_594EE1(0, 0x190, title_MusicVoice_64A47C, 1);
                    v9 = 2;
                }
            } else if (backdrop_FadeIn_42896B(layerPool_6493F0,
                                              &title_SceneContext_64A5A8, deltaTime)) {
                v15 = 1;
            }
        } else {
            v6 = t - deltaTime * 1.5;
            t = (float)v6;
            if (v6 < 0.0)
                t = 0.0f;
            title_StepCreditsScroller_459B05(credits, a2, deltaTime);
            if (title_CreditsEndFlag_64984C
                || (input_GetButtonsPressed_43E4BE(controllerIndex) & 0xD000) != 0)
                v9 = 1;
        }
        if (t > 0.050000001f) {
            title_IrisLayer_6493F4->xScale = math_SmoothStep_43D9C4(t) * 5.0f;
            title_IrisLayer_6493F4->yScale = math_SmoothStep_43D9C4(t) * 5.0f;
            title_IrisLayer_6493F4->left = -128.0f * title_IrisLayer_6493F4->xScale;
            title_IrisLayer_6493F4->top = -128.0f * title_IrisLayer_6493F4->yScale;
        }
        layers_SetVisible_43A922(layerPool_6493F0, title_IrisLayer_6493F4, t > 0.050000001f);
        if (v15 == 1)
            break;
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(game_shadowPool_6493E0);
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_FlushPass_56E330();
        title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(layerPool_6493F0);
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
        game_PollScreenshotKey_475037();
    }
    hal_WaitForIdle_56E7C0();
    backdrop_Shutdown_4289F1(layerPool_6493F0);
    title_CleanupScreen_45032D(0);
    snd_StopAll_592E45();
    while (!snd_PollMixer_593788())
        ;
    snd_LecShareTick_593BAB();
}
