/**
 * @file hal_debug_font.c
 * @brief Built-in 8x7 debug font and the pending-text queue
 *        (hal.c @ 0x56F2D0..0x56F650).
 *
 *   - hal_InitDebugFont_56F650   -- loads resource dbg_data/dbg_font and
 *                                   creates the font material.
 *   - hal_AppendDebugChar_56F570 / hal_DrawDebugString_56F5C0 -- queue glyphs.
 *   - hal_FlushDebugText_56F2D0  -- emits the queued glyphs as textured
 *                                   overlay quads (opcode 0x40).
 *
 * Font texture layout: 21 glyphs per row, 8x7 pixels per glyph; the map is
 * hal_DebugFontCharMap_63B198.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/resource.h"

#include "hal/command.h"
#include "hal/debug_font.h"
#include "hal/material.h"
#include "hal/types.h"

#include "internal/hal_command_internal.h"
#include "internal/hal_debug_font_internal.h"

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

struct hal_debug_glyph hal_DebugGlyphs_73A7A0[HAL_DEBUG_TEXT_CAPACITY];
int16_t  hal_DebugTextCount_73D7A0;
uint16_t hal_DebugFontMaterial_73D7A2;
char     hal_DebugFontReady_73D7A4;
uint16_t hal_DebugFontTexWidth_73D7AA;
uint16_t hal_DebugFontTexHeight_73D7AC;

/* 21-char-per-row glyph table at 0x63B198, searched with strchr. */
const char hal_DebugFontCharMap_63B198[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-=()!\"$%&/:.,#\\_;<>";

/* Resource names. */
static const char DBG_DATA_63B1FC[]    = "dbg_data";
static const char DBG_FONT_63B1F0[]    = "dbg_font";
static const char DBG_FONTTEX_63B1E4[] = "dbg_fonttex";

/* Command-buffer internals used by FlushDebugText (hal_command_alloc.c,
 * hal_command_emit.c, hal_command_buckets.c). */
extern uintptr_t                hal_CommandBlockEnd_7ACE80;
extern struct hal_command_block *hal_AllocCommandBlock_569E70(void);
extern float                    hal_ObjectDepthNorm_743164;

/* ------------------------------------------------------------------ */
/*  hal_FlushDebugText_56F2D0                                          */
/* ------------------------------------------------------------------ */

void *__fastcall hal_FlushDebugText_56F2D0(void *cmdPtr) {
    float                    *quad;
    uint8_t                  *batchCmd;
    void                     *afterTexture;
    uint8_t                  *backfaceCmd;
    struct hal_command_block *block;
    uint8_t                  *zbufferCmd;
    struct hal_command_block *block2;
    int                       glyphIdx;
    int                       recordWords;
    char                      ch;
    const char               *mapHit;
    struct hal_command_block *block3;
    int                       y1;
    uint16_t                  texH;
    float                     u0;
    float                     v0;
    int                       glyphIdxSaved;

    quad = (float *)cmdPtr;
    if (hal_DebugTextCount_73D7A0) {
        hal_ObjectDepthNorm_743164 = -1.0f;
        batchCmd = (uint8_t *)hal_EmitRenderMode_56A330(
            (struct hal_cmd_rendermode *)cmdPtr, 0x98000u, 0);
        if ((uintptr_t)(batchCmd + 4) > hal_CommandBlockEnd_7ACE80) {
            *batchCmd = (uint8_t)-1;
            batchCmd  = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(batchCmd + 4095);
        }
        batchCmd[0] = 8;
        batchCmd[1] = 0;
        afterTexture = hal_EmitSetTexture_57C4E0((struct hal_cmd_material *)(batchCmd + 4),
                                                 hal_DebugFontMaterial_73D7A2, 0);
        backfaceCmd = (uint8_t *)hal_EmitRenderSetup_57C590(
            (struct hal_cmd_zbuffer *)afterTexture, 622592, hal_DebugFontMaterial_73D7A2, 0);
        if ((uintptr_t)(backfaceCmd + 4) > hal_CommandBlockEnd_7ACE80) {
            *backfaceCmd = (uint8_t)-1;
            block = hal_AllocCommandBlock_569E70();
            backfaceCmd = (uint8_t *)block->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block->data[4095];
        }
        backfaceCmd[0] = 13;
        backfaceCmd[1] = 0;
        zbufferCmd = backfaceCmd + 4;
        if ((uintptr_t)(zbufferCmd + 4) > hal_CommandBlockEnd_7ACE80) {
            *zbufferCmd = (uint8_t)-1;
            block2 = hal_AllocCommandBlock_569E70();
            zbufferCmd = (uint8_t *)block2->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block2->data[4095];
        }
        zbufferCmd[0] = 9;
        zbufferCmd[1] = 0;
        zbufferCmd[2] = 0;
        glyphIdx = 0;
        quad = (float *)(zbufferCmd + 4);
        for (glyphIdxSaved = 0; (int16_t)glyphIdx < hal_DebugTextCount_73D7A0;
             glyphIdxSaved = glyphIdx) {
            recordWords = (int16_t)glyphIdx;
            ch = hal_DebugGlyphs_73A7A0[recordWords].ch;
            if (ch >= 97 && ch <= 122) {
                ch -= 32;
            }
            mapHit = strchr(hal_DebugFontCharMap_63B198, ch);
            if (mapHit) {
                u0 = (float)((double)(8 * ((int8_t)((uint8_t)(uintptr_t)mapHit
                                                   - (uint8_t)(uintptr_t)hal_DebugFontCharMap_63B198)
                                            % 21))
                           / (double)(hal_DebugFontTexWidth_73D7AA - 1));
                v0 = (float)((double)(7 * ((int8_t)((uint8_t)(uintptr_t)mapHit
                                                   - (uint8_t)(uintptr_t)hal_DebugFontCharMap_63B198)
                                            / 21))
                           / (double)(hal_DebugFontTexHeight_73D7AC - 1));
                if ((uintptr_t)(quad + 10) > hal_CommandBlockEnd_7ACE80) {
                    *(uint8_t *)quad = (uint8_t)-1;
                    block3 = hal_AllocCommandBlock_569E70();
                    quad = (float *)block3->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block3->data[4095];
                }
                *(uint8_t *)quad = 64;
                glyphIdx = glyphIdxSaved;
                quad[1] = (float)hal_DebugGlyphs_73A7A0[recordWords].x;
                quad[2] = (float)hal_DebugGlyphs_73A7A0[recordWords].y;
                quad[3] = (float)(hal_DebugGlyphs_73A7A0[recordWords].x + 8);
                y1 = hal_DebugGlyphs_73A7A0[recordWords].y + 7;
                quad[5] = u0;
                quad[6] = v0;
                quad[4] = (float)y1;
                quad += 10;
                *(quad - 3) = (float)(8.0 / (double)hal_DebugFontTexWidth_73D7AA
                                    + (double)u0);
                texH = hal_DebugFontTexHeight_73D7AC;
                *((uint8_t *)quad - 4) = (uint8_t)-1;
                *((uint8_t *)quad - 3) = (uint8_t)-1;
                *((uint8_t *)quad - 2) = (uint8_t)-1;
                *((uint8_t *)quad - 1) = (uint8_t)-1;
                *(quad - 2) = (float)(7.0 / (double)texH + (double)v0);
            }
            ++glyphIdx;
        }
        hal_DebugTextCount_73D7A0 = 0;
    }
    hal_DebugCursorX_73D7A6 = 16;
    hal_DebugCursorY_73D7A8 = 16;
    return quad;
}

/* ------------------------------------------------------------------ */
/*  hal_AppendDebugChar_56F570                                         */
/* ------------------------------------------------------------------ */

void __fastcall hal_AppendDebugChar_56F570(int16_t x, int16_t y, char ch) {
    int     recordWords;
    int16_t newCount;

    if (hal_DebugTextCount_73D7A0 < 2048) {
        if (hal_DebugFontReady_73D7A4) {
            recordWords = hal_DebugTextCount_73D7A0;
            newCount    = (int16_t)(hal_DebugTextCount_73D7A0 + 1);
            hal_DebugGlyphs_73A7A0[recordWords].x  = x;
            hal_DebugGlyphs_73A7A0[recordWords].y  = y;
            hal_DebugGlyphs_73A7A0[recordWords].ch = ch;
            hal_DebugTextCount_73D7A0 = newCount;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_DrawDebugString_56F5C0                                         */
/* ------------------------------------------------------------------ */

char __fastcall hal_DrawDebugString_56F5C0(const char *str) {
    const char *cursorChar;
    char        ch;
    int         cur;

    cursorChar = str;
    ch = *str;
    if (*str) {
        cur = (uint16_t)hal_DebugCursorX_73D7A6;
        do {
            if (ch == 9) {
                cur = 8 * ((cur >> 3) & 0x1FF8) + 64;
            } else if (ch == 10) {
                hal_DebugCursorY_73D7A8 += 8;
                cur = (cur & ~0xFFFF) | 16;
            } else {
                if (ch != 32) {
                    hal_AppendDebugChar_56F570((int16_t)cur,
                                               hal_DebugCursorY_73D7A8, ch);
                    cur = (cur & ~0xFFFF) | (uint16_t)hal_DebugCursorX_73D7A6;
                }
                cur = (cur & ~0xFFFF) | (uint16_t)(cur + 8);
            }
            ++cursorChar;
            hal_DebugCursorX_73D7A6 = (int16_t)cur;
            ch = *cursorChar;
        } while (*cursorChar);
        hal_DebugCursorY_73D7A8 += 8;
        hal_DebugCursorX_73D7A6 = 16;
    } else {
        hal_DebugCursorY_73D7A8 += 8;
        hal_DebugCursorX_73D7A6 = 16;
    }
    return ch;
}

/* ------------------------------------------------------------------ */
/*  hal_InitDebugFont_56F650                                           */
/* ------------------------------------------------------------------ */

/* The file: format (1 byte), width and height (16 bits each), 16 colors of 3 bytes, pixels of 4 bits. */
#define HAL_DEBUG_FONT_FORMAT_AT 0
#define HAL_DEBUG_FONT_WIDTH_AT 4
#define HAL_DEBUG_FONT_HEIGHT_AT 6
#define HAL_DEBUG_FONT_PALETTE_AT 12
#define HAL_DEBUG_FONT_PIXELS_AT 60

/** Format of a texture with 4 bits per pixel and a palette. */
#define HAL_DEBUG_FONT_FORMAT_4BIT 0

static uint16_t hal_ReadFontWord(const uint8_t *fontBlob, int offset)
{
    return (uint16_t)(fontBlob[offset] | (fontBlob[offset + 1] << 8));
}

/** Tells whether the header is valid and all pixels it promises are in the file. */
static bool hal_IsDebugFontValid(const uint8_t *fontBlob, int fontSize)
{
    int width;
    int height;
    unsigned int pixelCount;

    if (fontSize < HAL_DEBUG_FONT_PIXELS_AT || fontBlob[HAL_DEBUG_FONT_FORMAT_AT] != HAL_DEBUG_FONT_FORMAT_4BIT)
    {
        return false;
    }

    width = hal_ReadFontWord(fontBlob, HAL_DEBUG_FONT_WIDTH_AT);
    height = hal_ReadFontWord(fontBlob, HAL_DEBUG_FONT_HEIGHT_AT);

    /* The texture coordinates are divided by width - 1 and height - 1. */
    if (width < 2 || height < 2)
    {
        return false;
    }

    /* Two pixels in a byte. Two sides of 16 bits do not fit into an int. */
    pixelCount = (unsigned int)width * (unsigned int)height;

    return pixelCount / 2 + pixelCount % 2 <= (unsigned int)(fontSize - HAL_DEBUG_FONT_PIXELS_AT);
}

/** Creates the material of the font from its file. False when there is none. */
static bool hal_CreateDebugFontMaterial(uint8_t *fontBlob)
{
    struct hal_material material;
    struct hal_tex_info texInfo;
    int16_t materialIndex;

    hal_DebugFontTexWidth_73D7AA = hal_ReadFontWord(fontBlob, HAL_DEBUG_FONT_WIDTH_AT);
    hal_DebugFontTexHeight_73D7AC = hal_ReadFontWord(fontBlob, HAL_DEBUG_FONT_HEIGHT_AT);

    texInfo.data = fontBlob + HAL_DEBUG_FONT_PIXELS_AT;
    texInfo.palette_offset = (int)(uintptr_t)(fontBlob + HAL_DEBUG_FONT_PALETTE_AT);
    texInfo.name = (char *)DBG_FONTTEX_63B1E4;
    texInfo.width = (int16_t)hal_DebugFontTexWidth_73D7AA;
    texInfo.height = (int16_t)hal_DebugFontTexHeight_73D7AC;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.formatWord = (int16_t)(0x4000 | fontBlob[HAL_DEBUG_FONT_FORMAT_AT]);
    texInfo.transparentColorR = 0;
    texInfo.transparentColorG = 0;
    texInfo.transparentColorB = 0;
    strcpy(material.name, "dbg_fontmat");

    materialIndex = hal_CreateMaterial_5698B0(&material, &texInfo, 1);
    hal_DebugFontMaterial_73D7A2 = (uint16_t)materialIndex;

    return materialIndex != -1;
}

void __fastcall hal_InitDebugFont_56F650(int threadId)
{
    int registerResult;
    int fontSize;
    void *fontBlob;

    hal_DebugFontReady_73D7A4 = 0;
    hal_DebugTextCount_73D7A0 = 0;
    registerResult = gsys_RegisterResource_586B90(DBG_DATA_63B1FC);

    if (registerResult == -1)
    {
        return;
    }

    /* Port change: one call loads the file. Guard: without a valid file or a material the font is not ready. */
    if (gsys_LoadFile(threadId, registerResult, DBG_FONT_63B1F0, 8, &fontBlob, &fontSize) == GSYS_LOAD_FILE_OK)
    {
        if (!hal_IsDebugFontValid(fontBlob, fontSize))
        {
            gsys_log_588F60("hal_InitDebugFont(): \"%s\" is damaged!\n", DBG_FONT_63B1F0);
        }
        else if (hal_CreateDebugFontMaterial(fontBlob))
        {
            hal_DebugFontReady_73D7A4 = 1;
            hal_DebugCursorX_73D7A6 = 16;
            hal_DebugCursorY_73D7A8 = 16;
        }

        gsys_free_584960(fontBlob);
    }

    gsys_UnregisterResource_586D40((unsigned int)registerResult);
}
