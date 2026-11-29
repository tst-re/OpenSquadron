/**
 * @file sobj_draw.c
 * @brief Shared screen-object draw core -- background fill + bevelled frame.
 *
 * Every SCROBJECT content driver (TEXT, GRAPHIC, RADIO, MAPNODE, SCROLL)
 * draws these two first and layers its own content on top. The binary's
 * @c __usercall EBX render context becomes the leading @c a1 parameter.
 * Both functions' return values are EAX residues no caller consumes, so
 * they are ported as @c void.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include "swe/sobj.h"

//----- (004F09A7) --------------------------------------------------------
void __cdecl sobj_DrawBackground_4F09A7(struct sobj_instance_base *objInstance,
                                        struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                        int x, int y, int width, int height, int alpha)
{
    unsigned int color = objInstance->backColor;
    int drawn = 0;
    int mode = objInstance->stateFlags & 0xE00;


    if (mode == 0x800) {
        if ((objInstance->stateFlags & SOBJ_STATE_SELECTED) != 0) {
            /* Selected: brighten the alpha channel by 48, blend. */
            color = ((((color >> 24) + 48) & 0xFF) << 24)
                  | (((color >> 16) & 0xFF) << 16)
                  | (color & 0xFFFF);
            bitmap_AlphaFillRect_532030(bitmap, clipRect, x, y, width, height,
                                        (int)color, (color >> 24) & 0xFF);
            drawn = 1;
        }
    } else if (mode == 0x600) {
        if ((objInstance->stateFlags & SOBJ_STATE_PRESSED) != 0) {
            /* Toggle-down: scale RGB to 75%. */
            color = ((color >> 24) << 24)
                  | ((unsigned char)((3 * ((color >> 16) & 0xFF)) >> 2) << 16)
                  | ((unsigned char)((3 * ((color >> 8) & 0xFF)) >> 2) << 8)
                  | (unsigned char)((3 * (color & 0xFF)) >> 2);
        } else if ((objInstance->stateFlags & SOBJ_STATE_SELECTED) != 0) {
            /* Selected: lighten RGB 75% toward white. */
            color = ((color >> 24) << 24)
                  | ((unsigned char)(-1 - 3 * (255 - ((color >> 16) & 0xFF)) / 4) << 16)
                  | ((unsigned char)(-1 - 3 * (255 - ((color >> 8) & 0xFF)) / 4) << 8)
                  | (unsigned char)(-1 - 3 * (255 - (color & 0xFF)) / 4);
        }
    }
    if (!drawn && alpha > 3) {
        if (alpha >= 254)
            bitmap_FillRect_530830(bitmap, clipRect, x, y, width, height, color);
        else
            bitmap_AlphaFillRect_532030(bitmap, clipRect, x, y, width, height, (int)color, alpha);
    }
}

//----- (004F0C44) --------------------------------------------------------
void __cdecl sobj_DrawFrame_4F0C44(struct sobj_instance_base *objInstance,
                                   struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                   int x, int y, int width, int height, int alpha)
{
    int b = objInstance->borderColor & 0xFF;
    int g = (objInstance->borderColor >> 8) & 0xFF;
    int r = (objInstance->borderColor >> 16) & 0xFF;
    int mode = objInstance->stateFlags & 0xE00;

    int colorTL;   /* top/left edges */
    int colorBR;   /* bottom/right edges */
    int i;

    switch (mode) {
        case 0x200:  /* raised: light TL, dark BR */
            colorTL = ((alpha & 0xFF) << 24)
                    | ((unsigned char)(-1 - (255 - r) / 2) << 16)
                    | ((unsigned char)(-1 - (255 - g) / 2) << 8)
                    | (unsigned char)(-1 - (255 - b) / 2);
            colorBR = ((alpha & 0xFF) << 24)
                    | ((unsigned char)(r / 2) << 16)
                    | ((unsigned char)(g / 2) << 8)
                    | (unsigned char)(b / 2);
            break;
        case 0x400:  /* sunken: dark TL, light BR */
            colorTL = ((alpha & 0xFF) << 24)
                    | ((unsigned char)(r / 2) << 16)
                    | ((unsigned char)(g / 2) << 8)
                    | (unsigned char)(b / 2);
            colorBR = ((alpha & 0xFF) << 24)
                    | ((unsigned char)(-1 - (255 - r) / 2) << 16)
                    | ((unsigned char)(-1 - (255 - g) / 2) << 8)
                    | (unsigned char)(-1 - (255 - b) / 2);
            break;
        case 0x600:  /* toggle */
            if ((objInstance->stateFlags & SOBJ_STATE_PRESSED) != 0) {
                colorBR = ((alpha & 0xFF) << 24) | (r << 16) | (g << 8) | b;
                colorTL = ((alpha & 0xFF) << 24)
                        | ((unsigned char)(r / 2) << 16)
                        | ((unsigned char)(g / 2) << 8)
                        | (unsigned char)(b / 2);
            } else {
                colorTL = ((alpha & 0xFF) << 24)
                        | ((unsigned char)(-1 - (255 - r) / 2) << 16)
                        | ((unsigned char)(-1 - (255 - g) / 2) << 8)
                        | (unsigned char)(-1 - (255 - b) / 2);
                colorBR = ((alpha & 0xFF) << 24)
                        | ((unsigned char)(r / 2) << 16)
                        | ((unsigned char)(g / 2) << 8)
                        | (unsigned char)(b / 2);
            }
            break;
        default:     /* flat */
            colorTL = (int)objInstance->borderColor;
            colorBR = (int)objInstance->borderColor;
            break;
    }

    if (alpha >= 254) {
        for (i = objInstance->borderSpacing; i < objInstance->borderSpacing + objInstance->borderThickness; ++i) {
            bitmap_DrawHLine_531BEE(bitmap, clipRect, x - 1 - i, y - 1 - i, i + width + i + 2, colorTL);
            bitmap_DrawVLine_531D2C(bitmap, clipRect, i + width + x, y - 1 - i, i + height + i + 2, colorBR);
            bitmap_DrawHLine_531BEE(bitmap, clipRect, x - 1 - i, i + height + y, i + width + i + 2, colorBR);
            bitmap_DrawVLine_531D2C(bitmap, clipRect, x - 1 - i, y - 1 - i, i + height + i + 2, colorTL);
        }
    } else {
        for (i = objInstance->borderSpacing; i < objInstance->borderSpacing + objInstance->borderThickness; ++i) {
            bitmap_AlphaFillRect_532030(bitmap, clipRect, x - 1 - i, y - 1 - i, i + width + i + 2, 1, colorTL, alpha);
            bitmap_AlphaFillRect_532030(bitmap, clipRect, i + width + x, y - 1 - i, 1, i + height + i + 2, colorBR, alpha);
            bitmap_AlphaFillRect_532030(bitmap, clipRect, x - 1 - i, i + height + y, i + width + i + 2, 1, colorBR, alpha);
            bitmap_AlphaFillRect_532030(bitmap, clipRect, x - 1 - i, y - 1 - i, 1, i + height + i + 2, colorTL, alpha);
        }
    }
}
