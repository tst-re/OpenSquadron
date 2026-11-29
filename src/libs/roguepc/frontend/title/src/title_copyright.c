/**
 * @file title_copyright.c
 * @brief Copyright splash screen: scene setup, the 10-line copyright text
 *        layers and the per-frame fade driver.
 *
 * Covers title_SetupCopyrightScreen_45B6F9, title_InitSplashScene_45B612 and
 * title_ShowIntroSplash_45B1F2, plus the copyright string table (0x5F2ED0)
 * and text colour (0x5F29BC).
 *
 * Original source file: title.c (RoguePC\src\frontend\title.c).
 */

#include <math.h>      /* sin */
#include <stddef.h>    /* NULL */
#include <stdint.h>

#include <windows.h>   /* BOOL */

#include "fonts/fonts.h"
#include "fonts/types.h"
#include "game/game.h"
#include "title/title_splash.h"
#include "title_internal.h"     /* title_DrawNoControllerWarning_456EE0 */
#include "hal/command.h"
#include "hal/scene.h"
#include "hal/state.h"
#include "hal/surface.h"
#include "hal/types.h"
#include "hal/view.h"
#include "input/device.h"
#include "layers/layers.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "snd/snd.h"

/* ------------------------------------------------------------------ */
/*  Static text data (binary @ 0x5F2ED0 + 0x5F29BC)                    */
/* ------------------------------------------------------------------ */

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
struct app_copyright_block {
    const char *lines[10];
};
_Static_assert(sizeof(struct app_copyright_block) == 40, "app_copyright_block must be 40 bytes");

/* The lines are not stored in the repository: the build reads them from the user's own game executable
 * (pointer table at VA 0x5F2ED0, see src/ExeData.targets) into the generated, git-ignored
 * title_copyright_strings.inc. */
static const struct app_copyright_block app_CopyrightStrings_5F2ED0[2] = {
#include "title_copyright_strings.inc"
};

/* app_CopyrightColor_5F29BC (0x5F29BC, the per-line text colour) is defined in title_globals.c. */

/* ------------------------------------------------------------------ */
/*  title_SetupCopyrightScreen_45B6F9 -- 10-line text setup              */
/* ------------------------------------------------------------------ */

void title_SetupCopyrightScreen_45B6F9(void) {
    int      xOffset;
    BOOL     isN64;
    float    lineScale[10];
    int      lineIndex;
    int16_t  stereoOffset;
    int16_t  lineY[10];

    lineScale[0] = 0.83999997f;
    lineScale[1] = 0.5f;
    lineScale[2] = 0.5f;
    lineScale[3] = 0.5f;
    lineScale[4] = 0.5f;
    lineScale[5] = 0.5f;
    lineScale[6] = 0.5f;
    lineScale[7] = 0.47499999f;
    lineScale[8] = 0.375f;
    lineScale[9] = 0.5f;
    lineY[0] = -32;
    lineY[1] = 25;
    lineY[2] = 42;
    lineY[3] = 59;
    lineY[4] = 89;
    lineY[5] = 106;
    lineY[6] = 123;
    lineY[7] = 155;
    lineY[8] = 151;
    lineY[9] = 292;
    stereoOffset = (int16_t)(game_ExpansionPak_704253 != 0 ? 100 : 20);
    isN64        = app_IsN64Platform_43C1C2();
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    lineIndex    = 0;
    while ((uint8_t)lineIndex < 10u) {
        /* decompiler bit-twiddle for `(lineIndex != 8) ? -64 : -283`:
         *   (lineIndex != 8) ? -1 : 0
         *   (& 0xDB)  -> -1 -> 0xDB ; 0 -> 0
         *   - 283     -> -64 ; -283
         * Lines 0-7+9 land at -64 (centred); line 8 ("FX") at -283. */
        xOffset = -((uint8_t)lineIndex != 8);
        xOffset = (xOffset & 0xFFFFFF00) | ((unsigned)xOffset & 0xDB);
        fonts_SetupLayer_43432A(
            9u,
            (char *)app_CopyrightStrings_5F2ED0[isN64].lines[(uint8_t)lineIndex],
            (uint8_t)lineIndex,
            (int16_t)(xOffset - 283),
            (int16_t)(lineY[(uint8_t)lineIndex] - 20 - stereoOffset));
        fonts_SetLayerColor_433C82(9u, (uint8_t)lineIndex, &app_CopyrightColor_5F29BC);
        fonts_SetLayerScale_434073(9u, (uint8_t)lineIndex, lineScale[(uint8_t)lineIndex]);
        ++lineIndex;
    }
}

/* ------------------------------------------------------------------ */
/*  title_InitSplashScene_45B612 -- HAL scene + font slot 9 init        */
/* ------------------------------------------------------------------ */

void title_InitSplashScene_45B612(void) {
    title_SceneContext_64A5A8.lightList    = NULL;
    title_SceneContext_64A5A8.overlayPass1 = NULL;
    title_SceneContext_64A5A8.overlayPass0 = NULL;
    title_SceneContext_64A5A8.viewportWidth  = 640;
    title_SceneContext_64A5A8.viewportHeight = 480;
    title_SceneContext_64A5A8.centerX    = 320;
    title_SceneContext_64A5A8.centerY   = 240;
    title_SceneContext_64A5A8.fov          = 45.0f;
    title_SceneContext_64A5A8.nearClip     = 0.1171875f;   /* 15/128 */
    title_SceneContext_64A5A8.farClip      = 93.75f;
    hal_SetClearEnabled_56EA90(1u);
    hal_SetClearColorEnabled_56EAB0(1);
    hal_SetClearDepthEnabled_56EAA0(1);
    hal_SetClearColor_56EA70(0, 0, 0);
    hal_SetDitherMode_56E9C0(0);
    glide_sub_573D40();
    math_SetIdentity_568550(&title_SceneContext_64A5A8.matrix);
    title_ScreenElapsed_64A978         = 0.0f;
    render_FrameCounter_704FE4 = 0;
    game_shadowPool_6493E0     = layers_CreatePool_43A5B0(0x10u);
    fonts_LoadDefinition_432E5A(game_shadowPool_6493E0, 9u, 0xBu, 0x80u);
    fonts_InsertLayers_43429A(9u, 0x14u);
}

/* ------------------------------------------------------------------ */
/*  title_GetRankString_45B1DC -- pilot-rank label                      */
/* ------------------------------------------------------------------ */

/** @brief Return the localised pilot-rank label for a rank index. */
char *title_GetRankString_45B1DC(int rankIndex) {
    return text_GetString_48CD2A(rankIndex + 146);
}

/* ------------------------------------------------------------------ */
/*  title_ShowIntroSplash_45B1F2 -- per-frame driver                    */
/* ------------------------------------------------------------------ */

void title_ShowIntroSplash_45B1F2(int unused) {
    double          v0;
    double          v1;
    double          v2;
    struct layer   *layer;
    BOOL            mixerIdle;
    float           smoothParam;
    float           holdDuration;
    float           deltaTime;
    char            animPhase;
    float           holdTimer;
    char            remainingPages;
    uint8_t         j;
    uint8_t         i;
    float           alpha;
    char            exitFlag;

    (void)unused;
    remainingPages = 6;
    title_InitSplashScene_45B612();
    title_SetupCopyrightScreen_45B6F9();
    alpha               = 0.0f;
    holdTimer           = 0.0f;
    exitFlag            = 0;
    title_ScreenElapsed_64A978  = 0.0f;
    animPhase           = 0;
    if (game_ExpansionPak_704253) {
        holdDuration = 3.0f;
    } else {
        holdDuration = 2.0f;
    }
    while (1) {
        deltaTime = (float)game_CalcDeltaTime_43D4FB();
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        title_ScreenElapsed_64A978                    = title_ScreenElapsed_64A978 + deltaTime;
        title_SceneContext_64A5A8.sceneRoot     = NULL;
        if (animPhase) {
            if (animPhase == 1) {
                /* hold */
                v1        = (double)holdTimer + (double)deltaTime;
                holdTimer = (float)v1;
                if (v1 > (double)holdDuration) {
                    holdTimer = holdDuration;
                    animPhase = 2;
                }
            } else {
                v2    = (double)alpha - (double)deltaTime * 2.0;
                alpha = (float)v2;
                if (v2 < 0.0) {
                    alpha = 0.0f;
                    --remainingPages;
                }
                for (i = 0; i < 0xAu; ++i) {
                    fonts_SetLayerAlpha_433D0E(9u, i, (uint8_t)(int64_t)(alpha * 254.0f));
                }
                if (alpha == 0.0f && !remainingPages) {
                    exitFlag = 1;
                }
            }
        } else {
            v0    = (double)deltaTime * 2.0 + (double)alpha;
            alpha = (float)v0;
            if (v0 > 1.0) {
                alpha = 1.0f;
            }
            for (j = 0; j < 0xAu; ++j) {
                fonts_SetLayerAlpha_433D0E(9u, j, (uint8_t)(int64_t)(alpha * 254.0f));
            }
            if (alpha == 1.0f) {
                animPhase = 1;
            }
        }
        title_DrawNoControllerWarning_456EE0(1);
        if (animPhase) {
            if (game_ExpansionPak_704253) {
                /* Expansion Pak path: 3D rotating-pulsing logo.
                 * PC build never enters this branch (M14.0 recon
                 * verified game_ExpansionPak_704253 stays 0). The
                 * binary's logo math is a faithful port-target for
                 * a future N64 build; PC execution-path is
                 * @c game_ExpansionPak_704253 == 0 -> the else
                 * branch below. */
                (void)smoothParam;
            } else {
                layer = fonts_GetLayer_434254(9u, 9u);
                layers_SetVisible_43A922(game_shadowPool_6493E0, layer, 0);
            }
        }
        if (exitFlag == 1) {
            break;
        }
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(game_shadowPool_6493E0);
        title_SceneContext_64A5A8.overlayPass0 = NULL;
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
    }
    hal_WaitForIdle_56E7C0();
    snd_StopAll_592E45();
    do {
        mixerIdle = snd_PollMixer_593788();
    } while (!mixerIdle);
}
