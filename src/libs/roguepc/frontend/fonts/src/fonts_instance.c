/**
 * @file fonts_instance.c
 * @brief Two-layer crossfade text driver (font_instance).
 *
 * Original source file: fonts.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>

#include "fonts/fonts.h"
#include "gsys/memory.h"
#include "layers/types.h"

struct font_instance *fonts_CreateInstance_434B2B(uint16_t    fontId,
                                                  char       *text,
                                                  uint8_t     fadeSpeed,
                                                  uint16_t    layerIndex,
                                                  int16_t     x,
                                                  int16_t     y) {
    struct font_definition *f;
    struct font_instance   *fi;

    assert(fontId < 12u && "fonts_CreateInstance: fontId < FONTS_MAX_FONTS");
    f = fonts_Definitions_5EF920[fontId];

    fonts_SetupLayer_43432A(fontId, text, layerIndex, x, y);
    fonts_SetupLayer_43432A(fontId, text, (uint16_t)(layerIndex + 1), x, y);

    fi = (struct font_instance *)gsys_Malloc_5846F0(sizeof(struct font_instance), 0);
    assert(fi != NULL && "fonts_CreateInstance: instance alloc failed");

    fi->activeSlot   = 0;
    fi->fadeDir      = 0;
    fi->currentAlpha = 0.0f;
    fi->fontId       = (uint8_t)fontId;
    fi->layerIndex   = (uint8_t)layerIndex;
    fi->x            = x;
    fi->y            = y;
    fi->fadeSpeed    = fadeSpeed;
    fi->text         = text;
    fi->layersPool   = f->layersPool;

    fonts_UpdateInstance_434DB0(fi, 1.0f, 0.0f);
    return fi;
}

void fonts_SwapInstanceText_434C53(struct font_instance *fi, char *text) {
    char newDir;

    fi->activeSlot = (uint8_t)(1 - fi->activeSlot);
    fonts_SetupLayer_43432A(fi->fontId, text,
                            (uint16_t)(fi->layerIndex + fi->activeSlot),
                            fi->x, fi->y);
    fonts_SetupLayer_43432A(fi->fontId, fi->text,
                            (uint16_t)(fi->layerIndex + 1 - fi->activeSlot),
                            fi->x, fi->y);

    if (fi->fadeDir) {
        fi->currentAlpha = (float)(uint8_t)-(fi->fadeDir != -1);
    }
    if (fi->currentAlpha == 255.0f) {
        newDir = -1;
    } else {
        newDir = 1;
    }
    fi->fadeDir = newDir;
    fi->text    = text;
}

struct layer *fonts_GetInstanceActiveLayer_434D59(struct font_instance *fi) {
    return fonts_GetLayer_434254(fi->fontId, (uint16_t)(fi->layerIndex + fi->activeSlot));
}

struct layer *fonts_GetInstanceInactiveLayer_434D81(struct font_instance *fi) {
    return fonts_GetLayer_434254(fi->fontId, (uint16_t)(fi->layerIndex + 1 - fi->activeSlot));
}

void fonts_UpdateInstance_434DB0(struct font_instance *fi, float alpha, float deltaTime) {
    float fadeStep;

    fonts_GetLayer_434254(fi->fontId, fi->layerIndex);
    fonts_GetLayer_434254(fi->fontId, (uint16_t)(fi->layerIndex + 1));

    if (fi->fadeDir) {
        fadeStep = (float)(fi->fadeSpeed * fi->fadeDir);
        fi->currentAlpha = fadeStep * deltaTime * 30.0f + fi->currentAlpha;
        if (fi->currentAlpha < 0.0f || fi->currentAlpha > 255.0f) {
            fi->fadeDir = 0;
            if (fi->currentAlpha < 0.0f)   fi->currentAlpha = 0.0f;
            if (fi->currentAlpha > 255.0f) fi->currentAlpha = 255.0f;
        }
    }
    fonts_SetLayerAlpha_433D0E(fi->fontId, fi->layerIndex,
                               (uint8_t)(int64_t)((255.0f - fi->currentAlpha) * alpha));
    fonts_SetLayerAlpha_433D0E(fi->fontId, (uint16_t)(fi->layerIndex + 1),
                               (uint8_t)(int64_t)(alpha * fi->currentAlpha));
}

int fonts_IsInstanceFading_434EFB(struct font_instance *fi) {
    return fi->fadeDir != 0;
}
