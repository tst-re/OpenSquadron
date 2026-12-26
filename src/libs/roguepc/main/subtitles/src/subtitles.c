/**
 * @file subtitles.c
 * @brief subtitles.lib translation unit -- the in-game voice-line subtitle
 *        overlay: subsystem init/teardown, position/wrap-width setup,
 *        show/hide of the current line, and per-camera overlay-slot install.
 *
 * Faithful 1:1 port of subtitles.c (D:\Scoundrel\Code\RoguePC\src\).
 */

#include "internal/subtitles_internal.h"

#include "app/reference_screen.h"

void __cdecl subtitles_Init_48BB70(void)
{
    struct layer *layer;
    struct hal_color_rgba rgb;

    rgb.r = (uint8_t)-31;
    rgb.g = (uint8_t)-81;
    rgb.b = 0;
    rgb.a = (uint8_t)-1;
    text_LoadSayResource_48CD17(VOICE_TXT_5FC420);
    subtitles_State_7041C8 = (struct subtitles_state *)gsys_Malloc_5846F0(0x20u, 0);
    if (!subtitles_State_7041C8)
        _assert(SUB_NEQ_NULL_5FC45C, SUBTITLES_C_5FC42C, 53);
    subtitles_State_7041C8->currentStringId = (uint16_t)-1;
    subtitles_SetPosition_48BC6E(0, 0);
    subtitles_FontSlotId_7041CC = 11;
    fonts_LoadDefinition_432E5A(0, 0xBu, 1u, 0x12Cu);
    fonts_SetLayoutFlags_434B08(1, 0, 0);
    fonts_SetLayerColor_433C82(subtitles_FontSlotId_7041CC, 0, &rgb);
    fonts_SetupLayer_43432A(subtitles_FontSlotId_7041CC, AA_5FC468, 0, -100, 10);
    layer = fonts_GetLayer_434254(subtitles_FontSlotId_7041CC, 0);
    layer->properties |= 0x20;
    subtitles_State_7041C8->lineHeight = (uint8_t)layer->offsets[1].y;
}

void __cdecl subtitles_SetPosition_48BC6E(int16_t xOffset, int16_t y)
{
    subtitles_State_7041C8->xScreenPos =
        (int16_t)((xOffset + 24) * app_GetXResolution_46CA7A() / REFERENCE_SCREEN_WIDTH);
    subtitles_State_7041C8->yScreenPos = (int16_t)(y * app_GetYResolution_46CA85() / REFERENCE_SCREEN_HEIGHT);
    subtitles_State_7041C8->wrapWidth =
        (int16_t)(296 * app_GetXResolution_46CA7A() / REFERENCE_SCREEN_WIDTH - subtitles_State_7041C8->xScreenPos);
}

void __cdecl subtitles_Show_48BD0C(uint16_t stringId, void *voiceStream)
{
    subtitles_State_7041C8->currentStringId = stringId;
    text_DecodeSayEntry_48CD69(stringId);
    subtitles_State_7041C8->voiceStream = voiceStream;
    subtitles_State_7041C8->playbackBegun = 0;
    subtitles_State_7041C8->layoutCached = 0;
}

void __cdecl subtitles_Hide_48BD4D(void)
{
    subtitles_State_7041C8->currentStringId = (uint16_t)-1;
}

void __cdecl subtitles_PrepareForRender_48BD5C(struct hal_scene_view *camera)
{
    struct layer *layer;

    if (subtitles_State_7041C8->currentStringId != 0xFFFF && subtitles_State_7041C8->playbackBegun)
    {
        layer = fonts_GetLayer_434254(subtitles_FontSlotId_7041CC, 0);
        layer->next = camera->overlayPass1;
        if (layer->next)
            layer->next->prev = layer;
        layer->prev = 0;
        camera->overlayPass1 = layer;
        layer->left = (float)(subtitles_State_7041C8->xScreenPos + -camera->viewportWidth / 2);
        layer->top = (float)(subtitles_State_7041C8->top + subtitles_State_7041C8->yScreenPos
                              + camera->viewportHeight / 2);
        if (subtitles_State_7041C8->currentStringId == 546 || subtitles_State_7041C8->currentStringId == 547)
        {
            layer->left = (float)(camera->viewportWidth / 2 - layer->offsets[layer->xTileCount - 1].x
                                   - 5 * layer->offsets[1].x);
        }
    }
}

void __cdecl subtitles_Shutdown_48BCEC(void)
{
    fonts_ResetDefinition_433C1B(subtitles_FontSlotId_7041CC);
    gsys_free_584960(subtitles_State_7041C8);
}

void __cdecl subtitles_Tick_48BE89(float deltaTime)
{
    uint16_t xRes;
    double position;
    struct layer_tile_offset *offsets;
    struct layer *layer;
    int j;
    int lastSpace;
    int pageRows;
    int16_t shift;
    int i;
    int rowIndex;
    int y;
    char *text;
    float outDurationMs[2];
    struct font_mapping *mapping;
    int wrapWidth;
    int glyphIndex;

    wrapWidth = subtitles_State_7041C8->wrapWidth;
    if (subtitles_State_7041C8->currentStringId != 0xFFFF)
    {
        text = text_FindCurrentSayEntry_48CE1A();
        if (text)
        {
            if (!subtitles_State_7041C8->layoutCached)
            {
                xRes = app_GetXResolution_46CA7A();
                fonts_SetupLayer_43432A(subtitles_FontSlotId_7041CC, text, 0,
                                        (int16_t)(-100 * xRes / REFERENCE_SCREEN_WIDTH), 10);
                layer = fonts_GetLayer_434254(subtitles_FontSlotId_7041CC, 0);
                if (!layer->xTileCount)
                {
                    subtitles_State_7041C8->currentStringId = (uint16_t)-1;
                    return;
                }
                subtitles_State_7041C8->layoutCached = 1;
                subtitles_State_7041C8->lineCursor = 0;
                offsets = layer->offsets;
                outDurationMs[1] = 0.0f;
                shift = 0;
                y = 0;
                lastSpace = 0;
                glyphIndex = 0;
                for (i = 0; text[i]; ++i)
                {
                    if (text[i] == 32)
                        lastSpace = glyphIndex;
                    mapping = fonts_GetMapping_432E3A((uint8_t)subtitles_FontSlotId_7041CC);
                    if (mapping->value[(uint8_t)text[i]] != 255)
                    {
                        offsets[glyphIndex].x = (int16_t)(offsets[glyphIndex].x - shift);
                        if (offsets[glyphIndex].x > wrapWidth)
                        {
                            y += subtitles_State_7041C8->lineHeight;
                            shift = (int16_t)(shift + offsets[lastSpace].x);
                            for (j = glyphIndex; j >= lastSpace; --j)
                            {
                                offsets[j].x = (int16_t)(offsets[j].x - offsets[lastSpace].x);
                                offsets[j].y = (int16_t)y;
                            }
                        }
                        offsets[glyphIndex++].y = (int16_t)y;
                    }
                }
                subtitles_State_7041C8->totalLines = (uint8_t)(y / subtitles_State_7041C8->lineHeight + 1);
                subtitles_State_7041C8->totalTileCount = layer->xTileCount;
                subtitles_State_7041C8->playbackBegun = 0;
            }
            if (!subtitles_State_7041C8->playbackBegun)
            {
                if (subtitles_State_7041C8->currentStringId == 546 || subtitles_State_7041C8->currentStringId == 547)
                {
                    subtitles_State_7041C8->playbackTimer = 0.0f;
                    subtitles_State_7041C8->currentLineDurationMs = 2000000.0f;
                    subtitles_State_7041C8->playbackBegun = 1;
                }
                else
                {
                    position = snd_StreamGetPosition_59D9A3(subtitles_State_7041C8->voiceStream, outDurationMs);
                    if (position > 0.0)
                    {
                        subtitles_State_7041C8->playbackTimer = 0.0f;
                        /* snd_StreamGetPosition_59D9A3 reports the length in seconds; the
                         * field holds that value unchanged (the paging timer and deltaTime
                         * are in seconds too). */
                        subtitles_State_7041C8->currentLineDurationMs = outDurationMs[0];
                        subtitles_State_7041C8->playbackBegun = 1;
                    }
                }
            }
            if (subtitles_State_7041C8->playbackBegun)
            {
                subtitles_State_7041C8->playbackTimer = subtitles_State_7041C8->playbackTimer - deltaTime;
                if (subtitles_State_7041C8->playbackTimer <= 0.0)
                {
                    layer = fonts_GetLayer_434254(subtitles_FontSlotId_7041CC, 0);
                    if (subtitles_State_7041C8->lineCursor < (int)subtitles_State_7041C8->totalTileCount)
                    {
                        if (subtitles_State_7041C8->playbackBegun > 1u)
                        {
                            layer->layerMap += layer->xTileCount;
                            layer->offsets += layer->xTileCount;
                        }
                        y = layer->offsets->y;
                        rowIndex = 1;
                        pageRows = 1;
                        while (subtitles_State_7041C8->lineCursor + rowIndex < subtitles_State_7041C8->totalTileCount)
                        {
                            if (layer->offsets[rowIndex].y > y)
                            {
                                if (pageRows >= 3)
                                    break;
                                y = layer->offsets[rowIndex].y;
                                ++pageRows;
                            }
                            ++rowIndex;
                        }
                        subtitles_State_7041C8->lineCursor = (uint16_t)(subtitles_State_7041C8->lineCursor + rowIndex);
                        layer->xTileCount = (uint16_t)rowIndex;
                        subtitles_State_7041C8->top = (int16_t)-(y + subtitles_State_7041C8->lineHeight);
                        if (subtitles_State_7041C8->lineCursor < (int)subtitles_State_7041C8->totalTileCount)
                            ++subtitles_State_7041C8->playbackBegun;
                        else    /* dead store: overwritten just below */
                            subtitles_State_7041C8->playbackTimer = subtitles_State_7041C8->playbackTimer + 0.5f;
                        subtitles_State_7041C8->playbackTimer = (float)((double)pageRows
                                                                          * subtitles_State_7041C8->currentLineDurationMs
                                                                          / (double)subtitles_State_7041C8->totalLines);
                    }
                    else
                    {
                        subtitles_State_7041C8->currentStringId = (uint16_t)-1;
                        fonts_GetLayer_434254(subtitles_FontSlotId_7041CC, 0);
                    }
                }
            }
        }
    }
}
