/**
 * @file insane_bitmap_draw.c
 * @brief INSANE Bitmap module -- drawing, fill, Xor and pattern
 *        primitives (milestone 4.4b).
 *
 * Ports 17 functions from BITMAP.C:
 *
 *   Drawing (6): DrawHLine, DrawVLine, DrawLine, DrawRect, DrawCircle,
 *                DrawRect3D.
 *   Fill (4):    Fill, FillRect, FillScanline, AlphaFillRect.
 *   Xor / Pattern (7): XorRect, XorRectOutline, XorHLine, XorVLine,
 *                DrawPatternLine, DrawPatternLineSolid, FillPatternRect.
 *
 * Every function is a faithful port of the MSVC 6 output: Bresenham
 * octant-by-octant dispatch, branch nesting, loop forms, variable
 * naming (the @c vNN temporaries), and integer punning are preserved.
 * The original passes an EBX value to most functions in this group
 * (@c __usercall); it is never read, only passed through to the colour
 * converters, which use EBX as a scratch register. The port has no
 * parameter for it.
 *
 * Cross-TU dependencies that land with later sub-milestones
 * (@ref bitmap_ConvertFromARGB32_53000E, @ref bitmap_RemapIndices16_533D46,
 * @ref bitmap_ConvertToARGB32_52F874, @ref bitmap_AlphaLUT_5C27F0) are
 * stubbed at the bottom of this file as placeholders so that
 * @c insane.lib links cleanly before 4.4c/d arrive. Tests in 4.4b
 * only exercise indexed (@c colorModel == 0) bitmap paths that never
 * reach the stubbed conversion branches.
 */

#include <stddef.h>
#include <string.h>

#include "insane/bitmap.h"

#include "internal/insane_bitmap_internal.h"

/* ------------------------------------------------------------------ */
/*  Byte / word aliasing helpers.                                      */
/*                                                                     */
/*  the decompiler's pseudocode uses BYTE1 / BYTE2 / BYTE3 / LOBYTE / LOWORD /    */
/*  HIWORD both as rvalues and as lvalues. The `windows.h` versions    */
/*  are rvalue-only, so the port substitutes little-endian byte        */
/*  aliasing macros -- identical semantics on x86, and the only        */
/*  supported platform. Callers must pass an addressable lvalue.       */
/* ------------------------------------------------------------------ */

#define BM_LOBYTE(v)  (*((unsigned char  *)&(v) + 0))
#define BM_BYTE1(v)   (*((unsigned char  *)&(v) + 1))
#define BM_BYTE2(v)   (*((unsigned char  *)&(v) + 2))
#define BM_BYTE3(v)   (*((unsigned char  *)&(v) + 3))
#define BM_LOWORD(v)  (*((unsigned short *)&(v) + 0))
#define BM_HIWORD(v)  (*((unsigned short *)&(v) + 1))

/* HIBYTE-as-rvalue -- the decompiler pseudocode only ever reads it. */
#define BM_HIBYTE_R(v) ((unsigned char)(((v) >> 8) & 0xFFu))

/* ------------------------------------------------------------------ */
/*  Fill (0x52EDE0)                                                     */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_Fill_52EDE0(struct insane_bitmap *bitmap, unsigned int color) {
    char *result;
    int   pixelBuf[5];
    int   pixelCount;
    char *dst;

    result = (char *)bitmap;
    if (bitmap->stride > 0) {
        if (bitmap->colorModel) {
            dst   = (char *)bitmap->pixels;
            pixelCount = bitmap->height * bitmap->width;
            bitmap_ConvertFromARGB32_53000E(pixelBuf, bitmap, 1u, 0, &color);
            return bitmap_FillScanline_533AE0(dst, bitmap, pixelCount, (char *)pixelBuf);
        } else {
            memset((char *)bitmap->pixels, (unsigned char)color,
                   (size_t)(bitmap->bytesPerPixel * bitmap->height * bitmap->stride));
            return (char *)bitmap->pixels;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawLine (0x5309E0)  --  Bresenham, 8 octants x 4 bpp.              */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_DrawLine_5309E0(struct insane_bitmap *bitmap,
                                   struct rect_xywh *clipRect,
                                   int x1, int y1, int x2, int y2, unsigned int argbColor) {
    int   result;
    int   v9, v10, v11, v12, v13, v14, v15, v16, v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28;
    int   vY, vLen, hX, hLen;
    int  *dst4;
    int   err4_1, err4_2, err4_3, err4_4, err4_5, err4_6, err4_7, err4_8;
    int   cnt4_1, cnt4_2, cnt4_3, cnt4_4, cnt4_5, cnt4_6, cnt4_7, cnt4_8, stride4;
    char *dst3;
    int   err3_1, err3_2, err3_3, err3_4, err3_5, err3_6, err3_7, err3_8;
    int   cnt3_1, cnt3_2, cnt3_3, cnt3_4, cnt3_5, cnt3_6, cnt3_7, cnt3_8;
    int   stride3;
    unsigned short *dst2;
    int   err2_1, err2_2, err2_3, err2_4, err2_5, err2_6, err2_7, err2_8;
    int   cnt2_1, cnt2_2, cnt2_3, cnt2_4, cnt2_5, cnt2_6, cnt2_7, cnt2_8;
    int   stride2;
    unsigned char *dst1;
    int   err1_1, err1_2, err1_3, err1_4, err1_5, err1_6, err1_7, err1_8;
    int   cnt1_1, cnt1_2, cnt1_3, cnt1_4, cnt1_5, cnt1_6, cnt1_7, cnt1_8;
    int   stride1, clipBottom, clipTop, clipRight, clipLeft;
    /* The converter writes more than one int (see bitmap_DrawVLine_531D2C); the original
       reserves 20 bytes for it. */
    int   pixelBuf[5] = { 0 };
    int   dx1, dx2, dx3, dx4;
    int   dy1, dy2, dy3, dy4;

    if (y1 == y2) {
        if (x1 - x2 >= 0) hLen = x1 - x2;
        else              hLen = x2 - x1;
        if (x1 >= x2) hX = x2;
        else          hX = x1;
        return (int)bitmap_DrawHLine_531BEE(bitmap, clipRect, hX, y1, hLen + 1, (int)argbColor);
    } else if (x1 == x2) {
        if (y1 - y2 >= 0) vLen = y1 - y2;
        else              vLen = y2 - y1;
        if (y1 >= y2) vY = y2;
        else          vY = y1;
        return (int)bitmap_DrawVLine_531D2C(bitmap, clipRect, x1, vY, vLen + 1, (int)argbColor);
    } else {
        if (clipRect) {
            clipLeft   = clipRect->x;
            clipTop      = clipRect->y;
            clipRight   = clipRect->x + clipRect->width - 1;
            result = clipTop + clipRect->height - 1;
            clipBottom   = result;
        } else {
            clipLeft   = 0;
            clipTop      = 0;
            clipRight   = bitmap->width - 1;
            result = (int)bitmap;
            clipBottom   = bitmap->height - 1;
        }
        if (x2 != x1) {
            result = x1;
            if (x1 >= clipLeft) {
                if (x1 > clipRight) {
                    if (x2 > clipRight) return result;
                    y1     = (clipRight - x2) * (y1 - y2) / (x1 - x2) + y2;
                    result = clipRight;
                    x1     = clipRight;
                }
            } else {
                if (x2 < clipLeft) return result;
                y1     = (clipLeft - x2) * (y1 - y2) / (x1 - x2) + y2;
                result = clipLeft;
                x1     = clipLeft;
            }
        }
        if (x2 == x1) {
            if (x2 < clipLeft || x2 > clipRight) return result;
        } else if (x2 >= clipLeft) {
            if (x2 > clipRight) {
                y2 = (clipRight - x1) * (y2 - y1) / (x2 - x1) + y1;
                x2 = clipRight;
            }
        } else {
            y2 = (clipLeft - x1) * (y2 - y1) / (x2 - x1) + y1;
            x2 = clipLeft;
        }
        result = y2;
        if (y2 != y1) {
            if (y1 >= clipTop) {
                if (y1 > clipBottom) {
                    if (y2 > clipBottom) return result;
                    x1     = (clipBottom - y2) * (x1 - x2) / (y1 - y2) + x2;
                    result = clipBottom;
                    y1     = clipBottom;
                }
            } else {
                if (y2 < clipTop) return result;
                x1     = (clipTop - y2) * (x1 - x2) / (y1 - y2) + x2;
                result = clipTop;
                y1     = clipTop;
            }
        }
        if (y2 == y1) {
            if (y2 < clipTop || y2 > clipBottom) return result;
        } else if (y2 >= clipTop) {
            if (y2 > clipBottom) {
                x2 = (clipBottom - y1) * (x2 - x1) / (y2 - y1) + x1;
                y2 = clipBottom;
            }
        } else {
            x2 = (clipTop - y1) * (x2 - x1) / (y2 - y1) + x1;
            y2 = clipTop;
        }
        if (bitmap->colorModel) {
            bitmap_ConvertFromARGB32_53000E(pixelBuf, bitmap, 1u, 0, &argbColor);
        } else {
            BM_LOBYTE(pixelBuf[0]) = (unsigned char)argbColor;
        }
        result = bitmap->bytesPerPixel;
        switch (result) {
        case 1:
            stride1 = bitmap->stride;
            dst1    = (unsigned char *)bitmap->pixels + x1 + y1 * stride1;
            dx1    = x2 - x1;
            dy1    = y2 - y1;
            if (dx1 < 0 || dy1 < 0) {
                if (dy1 < 0) {
                    if (dx1 < 0) {
                        if (-dx1 <= -dy1) {
                            cnt1_8 = 1 - dy1;
                            err1_8  = -dy1 >> 1;
                            while (1) {
                                result = cnt1_8--;
                                if (result <= 0) break;
                                *dst1 = (unsigned char)pixelBuf[0];
                                dst1 -= stride1;
                                err1_8 += dx1;
                                if (err1_8 < 0) {
                                    err1_8 -= dy1;
                                    --dst1;
                                }
                            }
                        } else {
                            cnt1_7 = 1 - dx1;
                            err1_7  = -dx1 >> 1;
                            while (1) {
                                result = cnt1_7--;
                                if (result <= 0) break;
                                *dst1-- = (unsigned char)pixelBuf[0];
                                err1_7 += dy1;
                                if (err1_7 < 0) {
                                    err1_7 -= dx1;
                                    dst1 -= stride1;
                                }
                            }
                        }
                    } else if (dx1 <= -dy1) {
                        cnt1_6 = 1 - dy1;
                        err1_6  = -dy1 >> 1;
                        while (1) {
                            v12    = cnt1_6;
                            result = --cnt1_6;
                            if (v12 <= 0) break;
                            *dst1 = (unsigned char)pixelBuf[0];
                            dst1 -= stride1;
                            err1_6 -= dx1;
                            if (err1_6 < 0) {
                                err1_6 -= dy1;
                                ++dst1;
                            }
                        }
                    } else {
                        cnt1_5 = dx1 + 1;
                        err1_5  = dx1 >> 1;
                        while (1) {
                            result = cnt1_5--;
                            if (result <= 0) break;
                            *dst1++ = (unsigned char)pixelBuf[0];
                            err1_5 += dy1;
                            if (err1_5 < 0) {
                                err1_5 += dx1;
                                dst1 -= stride1;
                            }
                        }
                    }
                } else if (-dx1 <= dy1) {
                    cnt1_4 = dy1 + 1;
                    err1_4 = dy1 >> 1;
                    while (1) {
                        result = cnt1_4--;
                        if (result <= 0) break;
                        *dst1 = (unsigned char)pixelBuf[0];
                        dst1 += stride1;
                        err1_4 += dx1;
                        if (err1_4 < 0) {
                            err1_4 += dy1;
                            --dst1;
                        }
                    }
                } else {
                    cnt1_3    = 1 - dx1;
                    result = -dx1 >> 1;
                    err1_3    = result;
                    while (1) {
                        v11 = cnt1_3--;
                        if (v11 <= 0) break;
                        *dst1-- = (unsigned char)pixelBuf[0];
                        result = err1_3 - dy1;
                        err1_3 -= dy1;
                        if (err1_3 < 0) {
                            err1_3 -= dx1;
                            result = (int)&dst1[stride1];
                            dst1 += stride1;
                        }
                    }
                }
            } else if (dx1 <= dy1) {
                cnt1_2 = dy1 + 1;
                err1_2 = dy1 >> 1;
                while (1) {
                    v10    = cnt1_2;
                    result = --cnt1_2;
                    if (v10 <= 0) break;
                    *dst1 = (unsigned char)pixelBuf[0];
                    dst1 += stride1;
                    err1_2 -= dx1;
                    if (err1_2 < 0) {
                        err1_2 += dy1;
                        ++dst1;
                    }
                }
            } else {
                cnt1_1    = dx1 + 1;
                result = dx1 >> 1;
                err1_1    = dx1 >> 1;
                while (1) {
                    v9 = cnt1_1--;
                    if (v9 <= 0) break;
                    *dst1++ = (unsigned char)pixelBuf[0];
                    result = err1_1 - dy1;
                    err1_1 -= dy1;
                    if (err1_1 < 0) {
                        err1_1 += dx1;
                        dst1 += stride1;
                    }
                }
            }
            break;
        case 2:
            stride2 = bitmap->stride;
            dst2 = (unsigned short *)((char *)bitmap->pixels + x1 + x1 + y1 * stride2);
            dx2 = x2 - x1;
            dy2 = y2 - y1;
            if (dx2 < 0 || dy2 < 0) {
                if (dy2 < 0) {
                    if (dx2 < 0) {
                        if (-dx2 <= -dy2) {
                            cnt2_8    = 1 - dy2;
                            result = -dy2 >> 1;
                            err2_8    = result;
                            while (1) {
                                v18 = cnt2_8--;
                                if (v18 <= 0) break;
                                *dst2 = (unsigned short)pixelBuf[0];
                                dst2  = (unsigned short *)((char *)dst2 - stride2);
                                result = -dx2;
                                err2_8 += dx2;
                                if (err2_8 < 0) {
                                    result = err2_8 - dy2;
                                    err2_8 -= dy2;
                                    --dst2;
                                }
                            }
                        } else {
                            cnt2_7    = 1 - dx2;
                            result = -dx2 >> 1;
                            err2_7    = result;
                            while (1) {
                                v17 = cnt2_7--;
                                if (v17 <= 0) break;
                                *dst2-- = (unsigned short)pixelBuf[0];
                                result = -dy2;
                                err2_7 += dy2;
                                if (err2_7 < 0) {
                                    result = err2_7 - dx2;
                                    err2_7 -= dx2;
                                    dst2 = (unsigned short *)((char *)dst2 - stride2);
                                }
                            }
                        }
                    } else if (dx2 <= -dy2) {
                        cnt2_6 = 1 - dy2;
                        err2_6 = -dy2 >> 1;
                        while (1) {
                            result = cnt2_6--;
                            if (result <= 0) break;
                            *dst2 = (unsigned short)pixelBuf[0];
                            dst2  = (unsigned short *)((char *)dst2 - stride2);
                            err2_6 -= dx2;
                            if (err2_6 < 0) {
                                err2_6 -= dy2;
                                ++dst2;
                            }
                        }
                    } else {
                        cnt2_5    = dx2 + 1;
                        result = dx2 >> 1;
                        err2_5    = dx2 >> 1;
                        while (1) {
                            v16 = cnt2_5--;
                            if (v16 <= 0) break;
                            *dst2++ = (unsigned short)pixelBuf[0];
                            result = -dy2;
                            err2_5 += dy2;
                            if (err2_5 < 0) {
                                err2_5 += dx2;
                                result = (int)dst2 - stride2;
                                dst2 = (unsigned short *)((char *)dst2 - stride2);
                            }
                        }
                    }
                } else if (-dx2 <= dy2) {
                    cnt2_4    = dy2 + 1;
                    result = dy2 >> 1;
                    err2_4    = dy2 >> 1;
                    while (1) {
                        v15 = cnt2_4--;
                        if (v15 <= 0) break;
                        *dst2 = (unsigned short)pixelBuf[0];
                        dst2  = (unsigned short *)((char *)dst2 + stride2);
                        result = -dx2;
                        err2_4 += dx2;
                        if (err2_4 < 0) {
                            err2_4 += dy2;
                            result = (int)--dst2;
                        }
                    }
                } else {
                    cnt2_3 = 1 - dx2;
                    err2_3 = -dx2 >> 1;
                    while (1) {
                        v14    = cnt2_3;
                        result = --cnt2_3;
                        if (v14 <= 0) break;
                        *dst2-- = (unsigned short)pixelBuf[0];
                        err2_3 -= dy2;
                        if (err2_3 < 0) {
                            err2_3 -= dx2;
                            dst2 = (unsigned short *)((char *)dst2 + stride2);
                        }
                    }
                }
            } else if (dx2 <= dy2) {
                cnt2_2 = dy2 + 1;
                err2_2 = dy2 >> 1;
                while (1) {
                    result = cnt2_2--;
                    if (result <= 0) break;
                    *dst2 = (unsigned short)pixelBuf[0];
                    dst2  = (unsigned short *)((char *)dst2 + stride2);
                    err2_2 -= dx2;
                    if (err2_2 < 0) {
                        err2_2 += dy2;
                        ++dst2;
                    }
                }
            } else {
                cnt2_1 = dx2 + 1;
                err2_1 = dx2 >> 1;
                while (1) {
                    v13    = cnt2_1;
                    result = --cnt2_1;
                    if (v13 <= 0) break;
                    *dst2++ = (unsigned short)pixelBuf[0];
                    err2_1 -= dy2;
                    if (err2_1 < 0) {
                        err2_1 += dx2;
                        dst2 = (unsigned short *)((char *)dst2 + stride2);
                    }
                }
            }
            break;
        case 3:
            stride3 = bitmap->stride;
            dst3 = (char *)bitmap->pixels + x1 + x1 + x1 + y1 * stride3;
            dx3 = x2 - x1;
            dy3 = y2 - y1;
            if (dx3 < 0 || dy3 < 0) {
                if (dy3 < 0) {
                    if (dx3 < 0) {
                        if (-dx3 <= -dy3) {
                            cnt3_8 = 1 - dy3;
                            err3_8 = -dy3 >> 1;
                            while (1) {
                                result = cnt3_8--;
                                if (result <= 0) break;
                                *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                                dst3[2] = BM_BYTE2(pixelBuf[0]);
                                dst3 -= stride3;
                                err3_8 += dx3;
                                if (err3_8 < 0) {
                                    err3_8 -= dy3;
                                    dst3 -= 3;
                                }
                            }
                        } else {
                            cnt3_7 = 1 - dx3;
                            err3_7 = -dx3 >> 1;
                            while (1) {
                                v22    = cnt3_7;
                                result = --cnt3_7;
                                if (v22 <= 0) break;
                                *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                                dst3[2] = BM_BYTE2(pixelBuf[0]);
                                dst3 -= 3;
                                err3_7 += dy3;
                                if (err3_7 < 0) {
                                    err3_7 -= dx3;
                                    dst3 -= stride3;
                                }
                            }
                        }
                    } else if (dx3 <= -dy3) {
                        cnt3_6 = 1 - dy3;
                        err3_6 = -dy3 >> 1;
                        while (1) {
                            result = cnt3_6--;
                            if (result <= 0) break;
                            *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                            dst3[2] = BM_BYTE2(pixelBuf[0]);
                            dst3 -= stride3;
                            err3_6 -= dx3;
                            if (err3_6 < 0) {
                                err3_6 -= dy3;
                                dst3 += 3;
                            }
                        }
                    } else {
                        cnt3_5 = dx3 + 1;
                        err3_5 = dx3 >> 1;
                        while (1) {
                            result = cnt3_5--;
                            if (result <= 0) break;
                            *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                            dst3[2] = BM_BYTE2(pixelBuf[0]);
                            dst3 += 3;
                            err3_5 += dy3;
                            if (err3_5 < 0) {
                                err3_5 += dx3;
                                dst3 -= stride3;
                            }
                        }
                    }
                } else if (-dx3 <= dy3) {
                    cnt3_4 = dy3 + 1;
                    err3_4 = dy3 >> 1;
                    while (1) {
                        v21    = cnt3_4;
                        result = --cnt3_4;
                        if (v21 <= 0) break;
                        *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                        dst3[2] = BM_BYTE2(pixelBuf[0]);
                        dst3 += stride3;
                        err3_4 += dx3;
                        if (err3_4 < 0) {
                            err3_4 += dy3;
                            dst3 -= 3;
                        }
                    }
                } else {
                    cnt3_3 = 1 - dx3;
                    err3_3 = -dx3 >> 1;
                    while (1) {
                        v20    = cnt3_3;
                        result = --cnt3_3;
                        if (v20 <= 0) break;
                        *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                        dst3[2] = BM_BYTE2(pixelBuf[0]);
                        dst3 -= 3;
                        err3_3 -= dy3;
                        if (err3_3 < 0) {
                            err3_3 -= dx3;
                            dst3 += stride3;
                        }
                    }
                }
            } else if (dx3 <= dy3) {
                cnt3_2 = dy3 + 1;
                err3_2 = dy3 >> 1;
                while (1) {
                    v19    = cnt3_2;
                    result = --cnt3_2;
                    if (v19 <= 0) break;
                    *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                    dst3[2] = BM_BYTE2(pixelBuf[0]);
                    dst3 += stride3;
                    err3_2 -= dx3;
                    if (err3_2 < 0) {
                        err3_2 += dy3;
                        dst3 += 3;
                    }
                }
            } else {
                cnt3_1 = dx3 + 1;
                err3_1 = dx3 >> 1;
                while (1) {
                    result = cnt3_1--;
                    if (result <= 0) break;
                    *(unsigned short *)dst3 = (unsigned short)pixelBuf[0];
                    dst3[2] = BM_BYTE2(pixelBuf[0]);
                    dst3 += 3;
                    err3_1 -= dy3;
                    if (err3_1 < 0) {
                        err3_1 += dx3;
                        dst3 += stride3;
                    }
                }
            }
            break;
        case 4:
            stride4 = bitmap->stride;
            dst4 = (int *)((char *)bitmap->pixels + 4 * x1 + y1 * stride4);
            dx4 = x2 - x1;
            dy4 = y2 - y1;
            if (dx4 < 0 || dy4 < 0) {
                if (dy4 < 0) {
                    if (dx4 < 0) {
                        if (-dx4 <= -dy4) {
                            cnt4_8    = 1 - dy4;
                            result = -dy4 >> 1;
                            err4_8    = result;
                            while (1) {
                                v28 = cnt4_8--;
                                if (v28 <= 0) break;
                                *dst4 = pixelBuf[0];
                                dst4  = (int *)((char *)dst4 - stride4);
                                result = -dx4;
                                err4_8 += dx4;
                                if (err4_8 < 0) {
                                    result = err4_8 - dy4;
                                    err4_8 -= dy4;
                                    --dst4;
                                }
                            }
                        } else {
                            cnt4_7    = 1 - dx4;
                            result = -dx4 >> 1;
                            err4_7    = result;
                            while (1) {
                                v27 = cnt4_7--;
                                if (v27 <= 0) break;
                                *dst4-- = pixelBuf[0];
                                result = -dy4;
                                err4_7 += dy4;
                                if (err4_7 < 0) {
                                    result = err4_7 - dx4;
                                    err4_7 -= dx4;
                                    dst4 = (int *)((char *)dst4 - stride4);
                                }
                            }
                        }
                    } else if (dx4 <= -dy4) {
                        cnt4_6 = 1 - dy4;
                        err4_6 = -dy4 >> 1;
                        while (1) {
                            result = cnt4_6--;
                            if (result <= 0) break;
                            *dst4 = pixelBuf[0];
                            dst4  = (int *)((char *)dst4 - stride4);
                            err4_6 -= dx4;
                            if (err4_6 < 0) {
                                err4_6 -= dy4;
                                ++dst4;
                            }
                        }
                    } else {
                        cnt4_5    = dx4 + 1;
                        result = dx4 >> 1;
                        err4_5    = dx4 >> 1;
                        while (1) {
                            v26 = cnt4_5--;
                            if (v26 <= 0) break;
                            *dst4++ = pixelBuf[0];
                            result = -dy4;
                            err4_5 += dy4;
                            if (err4_5 < 0) {
                                err4_5 += dx4;
                                result = (int)dst4 - stride4;
                                dst4 = (int *)((char *)dst4 - stride4);
                            }
                        }
                    }
                } else if (-dx4 <= dy4) {
                    cnt4_4    = dy4 + 1;
                    result = dy4 >> 1;
                    err4_4    = dy4 >> 1;
                    while (1) {
                        v25 = cnt4_4--;
                        if (v25 <= 0) break;
                        *dst4 = pixelBuf[0];
                        dst4  = (int *)((char *)dst4 + stride4);
                        result = -dx4;
                        err4_4 += dx4;
                        if (err4_4 < 0) {
                            err4_4 += dy4;
                            result = (int)--dst4;
                        }
                    }
                } else {
                    cnt4_3 = 1 - dx4;
                    err4_3 = -dx4 >> 1;
                    while (1) {
                        v24    = cnt4_3;
                        result = --cnt4_3;
                        if (v24 <= 0) break;
                        *dst4-- = pixelBuf[0];
                        err4_3 -= dy4;
                        if (err4_3 < 0) {
                            err4_3 -= dx4;
                            dst4 = (int *)((char *)dst4 + stride4);
                        }
                    }
                }
            } else if (dx4 <= dy4) {
                cnt4_2 = dy4 + 1;
                err4_2 = dy4 >> 1;
                while (1) {
                    result = cnt4_2--;
                    if (result <= 0) break;
                    *dst4 = pixelBuf[0];
                    dst4  = (int *)((char *)dst4 + stride4);
                    err4_2 -= dx4;
                    if (err4_2 < 0) {
                        err4_2 += dy4;
                        ++dst4;
                    }
                }
            } else {
                cnt4_1 = dx4 + 1;
                err4_1 = dx4 >> 1;
                while (1) {
                    v23    = cnt4_1;
                    result = --cnt4_1;
                    if (v23 <= 0) break;
                    *dst4++ = pixelBuf[0];
                    err4_1 -= dy4;
                    if (err4_1 < 0) {
                        err4_1 += dx4;
                        dst4 = (int *)((char *)dst4 + stride4);
                    }
                }
            }
            break;
        default:
            return result;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  FillRect (0x530830)                                                 */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_FillRect_530830(struct insane_bitmap *bitmap,
                                    struct rect_xywh *clipRect,
                                    int x, int y, int width, int height, unsigned int argbColor) {
    int   result;
    char *dst;
    int   i;
    int   pixelBuf[5];

    if (clipRect) {
        if (y < clipRect->y) {
            height += y - clipRect->y;
            y = clipRect->y;
        }
        if (height + y > clipRect->height + clipRect->y) {
            height = clipRect->height + clipRect->y - y;
        }
        if (x < clipRect->x) {
            width += x - clipRect->x;
            x = clipRect->x;
        }
        result = (int)clipRect;
        if (width + x > clipRect->width + clipRect->x) {
            result = (int)clipRect;
            width  = clipRect->width + clipRect->x - x;
        }
    } else {
        if (y < 0) {
            height += y;
            y = 0;
        }
        if (height + y > bitmap->height) {
            height = bitmap->height - y;
        }
        if (x < 0) {
            width += x;
            x = 0;
        }
        result = width + x;
        if (width + x > bitmap->width) {
            result = bitmap->width - x;
            width  = result;
        }
    }
    if (width > 0 && height > 0) {
        if (bitmap->colorModel) {
            bitmap_ConvertFromARGB32_53000E(pixelBuf, bitmap, 1u, 0, &argbColor);
        } else {
            BM_LOBYTE(pixelBuf[0]) = (unsigned char)argbColor;
        }
        dst    = (char *)bitmap->pixels + y * bitmap->stride + bitmap->bytesPerPixel * x;
        result = height;
        for (i = height; i > 0; --i) {
            bitmap_FillScanline_533AE0(dst, bitmap, width, (char *)pixelBuf);
            result = (int)bitmap;
            dst += bitmap->stride;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawHLine (0x531BEE)                                                */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_DrawHLine_531BEE(struct insane_bitmap *bitmap,
                                      struct rect_xywh *clipRect,
                                      int x, int y, int width, int color) {
    char *result;
    int   pixelBuf[5];

    result = NULL;
    if (!clipRect) {
        if (x < 0) {
            result  = (char *)(x + width);
            width  += x;
            x       = 0;
        }
        if (width <= 0) return result;
        if (width + x > bitmap->width) {
            result = (char *)bitmap;
            width  = bitmap->width - x;
        }
        if (y < 0) return result;
        result = (char *)(bitmap->height - 1);
        if (y > (int)result) return result;
    LABEL_19:
        if (width > 0) {
            if (bitmap->colorModel) {
                bitmap_ConvertFromARGB32_53000E(pixelBuf, bitmap, 1u, 0, &color);
            } else {
                BM_LOBYTE(pixelBuf[0]) = (unsigned char)color;
            }
            return bitmap_FillScanline_533AE0(
                (char *)bitmap->pixels + y * bitmap->stride + bitmap->bytesPerPixel * x,
                bitmap, width, (char *)pixelBuf);
        }
        return result;
    }
    if (x < clipRect->x) {
        width += x - clipRect->x;
        result = (char *)clipRect;
        x = clipRect->x;
    }
    if (width > 0) {
        result = (char *)clipRect;
        if (width + x > clipRect->width + clipRect->x) {
            result = (char *)clipRect;
            width  = clipRect->width + clipRect->x - x;
        }
        if (y >= clipRect->y) {
            result = (char *)(ptrdiff_t)clipRect->height;
            if (y <= (int)&result[clipRect->y - 1]) goto LABEL_19;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawVLine (0x531D2C)                                                */
/* ------------------------------------------------------------------ */

int *__cdecl bitmap_DrawVLine_531D2C(struct insane_bitmap *bitmap,
                                     struct rect_xywh *clipRect,
                                     int x, int y, int height, int color) {
    int *result;
    int  v9;
    /* pixelBuf receives the converted destination pixel. For an RGB
       (colorModel != 0) destination it is filled by
       bitmap_ConvertFromARGB32_53000E -> bitmap_ARGB32toRGB565_533EFA, whose
       pixelCount==1 path still runs its 2-pixels-per-iteration do-while body
       once and writes 4 bytes at pixelBuf+2 (a faithful-port quirk preserved
       verbatim from the binary). The original reserved ~0x14 bytes of stack
       slack below this slot (pixelBuf at [ebp-0x1C], next local at [ebp-8]),
       so the overrun landed in dead stack. Declared as a 5-int array here to
       reproduce that slack exactly (mirrors bitmap_DrawHLine_531BEE's
       pixelBuf[5]) -- a single int would let the overrun corrupt adjacent
       locals on a truecolor destination. */
    int            pixelBuf[5] = { 0 };
    unsigned char *row;
    int            stride;

    result = (int *)bitmap;
    stride = bitmap->stride;
    if (!clipRect) {
        if (y < 0) {
            height += y;
            y = 0;
        }
        if (height <= 0) return result;
        result = (int *)(height + y);
        if (height + y > bitmap->height) {
            result = (int *)(bitmap->height - y);
            height = (int)result;
        }
        if (x < 0 || x > bitmap->width - 1) return result;
    LABEL_19:
        if (height > 0) {
            if (bitmap->colorModel) {
                bitmap_ConvertFromARGB32_53000E(pixelBuf, bitmap, 1u, 0, &color);
            } else {
                BM_LOBYTE(pixelBuf[0]) = (unsigned char)color;
            }
            result = (int *)(bitmap->bytesPerPixel - 1);
            switch (bitmap->bytesPerPixel) {
            case 1:
                result = (int *)((char *)bitmap->pixels + y * stride + x);
                for (row = (unsigned char *)result; height--; row += stride) {
                    result = (int *)row;
                    *row = (unsigned char)pixelBuf[0];
                }
                break;
            case 2:
                for (row = (unsigned char *)bitmap->pixels + y * stride + x + x; ; row += stride) {
                    result = (int *)(ptrdiff_t)(height--);
                    if (!result) break;
                    *(unsigned short *)row = (unsigned short)pixelBuf[0];
                }
                break;
            case 3:
                for (row = (unsigned char *)bitmap->pixels + y * stride + x + x + x; ; row += stride) {
                    v9     = height;
                    result = (int *)(ptrdiff_t)(--height);
                    if (!v9) break;
                    *(unsigned short *)row = (unsigned short)pixelBuf[0];
                    row[2] = BM_BYTE2(pixelBuf[0]);
                }
                break;
            case 4:
                result = (int *)((char *)bitmap->pixels + 4 * x + y * stride);
                for (row = (unsigned char *)result; height--; row += stride) {
                    result = (int *)row;
                    *(int *)row = pixelBuf[0];
                }
                break;
            default:
                return result;
            }
        }
        return result;
    }
    result = &clipRect->x;
    if (y < clipRect->y) {
        height += y - clipRect->y;
        result = (int *)(ptrdiff_t)clipRect->y;
        y = (int)result;
    }
    if (height > 0) {
        if (height + y > clipRect->height + clipRect->y) {
            height = clipRect->height + clipRect->y - y;
        }
        result = &clipRect->x;
        if (x >= clipRect->x) {
            result = (int *)(ptrdiff_t)(clipRect->x + clipRect->width - 1);
            if (x <= (int)result) goto LABEL_19;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawRect (0x531F90)                                                 */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_DrawRect_531F90(struct insane_bitmap *bitmap,
                                     struct rect_xywh *clipRect,
                                     int x, int y, int width, int height, int color) {
    bitmap_DrawHLine_531BEE(bitmap, clipRect, x, y, width, color);
    bitmap_DrawVLine_531D2C(bitmap, clipRect, x, y, height, color);
    bitmap_DrawVLine_531D2C(bitmap, clipRect, x + width - 1, y, height, color);
    return bitmap_DrawHLine_531BEE(bitmap, clipRect, x, y + height - 1, width, color);
}

/* ------------------------------------------------------------------ */
/*  AlphaFillRect (0x532030)                                            */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_AlphaFillRect_532030(struct insane_bitmap *bitmap,
                                          struct rect_xywh *clipRect,
                                          int x, int y, int width, int height,
                                          int color, int alpha) {
    char *result;
    int           nativeLayout;
    unsigned char *invAlphaRow;
    unsigned int  *dstARGB;
    unsigned char *alphaRow;
    int           j;
    unsigned char srcG;
    unsigned int *blendPtr;
    unsigned char *blendPtrB;
    unsigned char srcR;
    char          srcB;
    char         *dst;
    int           k;
    int           i;
    int           pixelBuf[5];

    result = NULL;
    if (clipRect) {
        if (y < clipRect->y) {
            height += y - clipRect->y;
            y = clipRect->y;
        }
        if (height + y > clipRect->height + clipRect->y) {
            height = clipRect->height + clipRect->y - y;
        }
        if (x < clipRect->x) {
            width += x - clipRect->x;
            x = clipRect->x;
        }
        result = (char *)clipRect;
        if (width + x > clipRect->width + clipRect->x) {
            result = (char *)clipRect;
            width  = clipRect->width + clipRect->x - x;
        }
    } else {
        if (y < 0) {
            height += y;
            y = 0;
        }
        if ((unsigned int)(height + y) > (unsigned int)bitmap->height) {
            height = bitmap->height - y;
        }
        if (x < 0) {
            width += x;
            x = 0;
        }
        result = (char *)(width + x);
        if ((unsigned int)(width + x) > (unsigned int)bitmap->width) {
            result = (char *)(bitmap->width - x);
            width  = (int)result;
        }
    }
    if (width > 0 && height > 0) {
        if (bitmap->colorModel) {
            bitmap_ConvertFromARGB32_53000E(pixelBuf, bitmap, 1u, 0, &color);
        } else {
            BM_LOBYTE(pixelBuf[0]) = (unsigned char)color;
        }
        dst    = (char *)bitmap->pixels + y * bitmap->stride + bitmap->bytesPerPixel * x;
        result = (char *)bitmap;
        if (bitmap->colorModel) {
            alphaRow     = bitmap_AlphaLUT_5C27F0[alpha];
            invAlphaRow     = bitmap_AlphaLUT_5C27F0[255 - alpha];
            nativeLayout     = bitmap->colorModel == 2
                   && bitmap->bytesPerPixel == 4
                   && !bitmap->rShift
                   && bitmap->gShift == 8
                   && bitmap->bShift == 16;
            dstARGB = bitmap_TempARGB_6BEE98;
            srcR     = alphaRow[(unsigned char)color];
            srcG     = alphaRow[(unsigned char)((color >> 8) & 0xFFu)];
            result  = (char *)&alphaRow[(unsigned char)((color >> 16) & 0xFFu)];
            srcB     = *result;
            for (i = height; i > 0; --i) {
                if (nativeLayout) {
                    dstARGB = (unsigned int *)dst;
                } else {
                    result = (char *)(ptrdiff_t)bitmap_ConvertToARGB32_52F874(dst, bitmap,
                                                                                (unsigned int)width, NULL, dstARGB);
                    if (result) return result;
                }
                blendPtr = dstARGB;
                for (j = width; j > 0; --j) {
                    *(unsigned char *)blendPtr = invAlphaRow[*(unsigned char *)blendPtr] + srcR;
                    blendPtrB = (unsigned char *)blendPtr + 1;
                    *blendPtrB = invAlphaRow[*blendPtrB] + srcG;
                    ++blendPtrB;
                    *blendPtrB = invAlphaRow[*blendPtrB] + srcB;
                    blendPtr = (unsigned int *)(blendPtrB + 2);
                }
                if (!nativeLayout) {
                    result = (char *)(ptrdiff_t)bitmap_ConvertFromARGB32_53000E((int *)dst, bitmap,
                                                                                (unsigned int)width, 0,
                                                                                (unsigned short *)dstARGB);
                    if (result) break;
                }
                dst += bitmap->stride;
                result = (char *)(i - 1);
            }
        } else {
            for (k = height; k > 0; --k) {
                result = bitmap_FillScanline_533AE0(dst, bitmap, width, (char *)pixelBuf);
                dst += bitmap->stride;
            }
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawCircle (0x5323B0)  --  Bresenham ellipse.                       */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_DrawCircle_5323B0(struct insane_bitmap *bitmap,
                                     struct rect_xywh *clipRect,
                                     int x1, int y1, int x2, int y2, int color) {
    int result;
    int absDy, absDx, yTerm, cyHi, rxSq, xTerm, rySq, cyLo, cxLo, cxHi, y, x, twoRxSq, d1, d2, rx, twoRySq;

    cxLo = (x2 + x1) / 2;
    cyLo = (y2 + y1) / 2;
    cxHi = (x1 + x2 + 1) / 2;
    cyHi = (y1 + y2 + 1) / 2;
    if (x1 - x2 >= 0) absDx = x1 - x2;
    else              absDx = x2 - x1;
    rx = absDx / 2;
    if (y1 - y2 >= 0) absDy = y1 - y2;
    else              absDy = y2 - y1;
    x = 0;
    y = absDy / 2;
    rxSq = rx * rx;
    twoRxSq = 2 * rx * rx;
    rySq = absDy / 2 * (absDy / 2);
    twoRySq = 2 * rySq;
    d1 = rx * rx / 4 + rySq - absDy / 2 * rx * rx;
    xTerm = 0;
    yTerm = absDy / 2 * twoRxSq;
    while (xTerm < yTerm) {
        bitmap_DrawVLine_531D2C(bitmap, clipRect, cxLo - x, cyLo - y, y + cyHi - cyLo + y + 1, color);
        bitmap_DrawVLine_531D2C(bitmap, clipRect, x + cxHi, cyLo - y, y + cyHi - cyLo + y + 1, color);
        if (d1 > 0) {
            --y;
            yTerm -= twoRxSq;
            d1 -= yTerm;
        }
        ++x;
        xTerm += twoRySq;
        d1 += xTerm + rySq;
    }
    result = (3 * (rxSq - rySq) / 2 - (yTerm + xTerm)) / 2;
    d2    = result + d1;
    while (y >= 0) {
        bitmap_DrawHLine_531BEE(bitmap, clipRect, cxLo - x, cyLo - y, x + cxHi - cxLo + x + 1, color);
        bitmap_DrawHLine_531BEE(bitmap, clipRect, cxLo - x, y + cyHi, x + cxHi - cxLo + x + 1, color);
        if (d2 < 0) {
            ++x;
            xTerm += twoRySq;
            d2 += xTerm;
        }
        --y;
        yTerm -= twoRxSq;
        result = rxSq - yTerm;
        d2 += rxSq - yTerm;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  FillScanline (0x533AE0)                                             */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_FillScanline_533AE0(char *dst, struct insane_bitmap *bitmap,
                                         int width, char *pixel) {
    char *result;
    char *dstCursor;

    result = (char *)(ptrdiff_t)(bitmap->bytesPerPixel - 1);
    switch (bitmap->bytesPerPixel) {
    case 1:
        memset(dst, (unsigned char)*pixel, (size_t)width);
        result = dst;
        break;
    case 2:
        if ((unsigned char)pixel[0] == (unsigned char)pixel[1]) {
            memset(dst, (unsigned char)*pixel, (size_t)(2 * width));
            result = dst;
        } else {
            while (width--) {
                *(unsigned short *)dst = *(unsigned short *)pixel;
                result = dst + 2;
                dst   += 2;
            }
        }
        break;
    case 3:
        if (pixel[0] == pixel[1] && (unsigned char)pixel[2] == (unsigned char)pixel[1]) {
            memset(dst, (unsigned char)*pixel, (size_t)(3 * width));
            result = dst;
        } else {
            while (width--) {
                *dst = *pixel;
                dstCursor = dst + 1;
                *dstCursor++ = pixel[1];
                result = pixel;
                *dstCursor = pixel[2];
                dst = dstCursor + 1;
            }
        }
        break;
    case 4:
        if ((unsigned char)pixel[0] == (unsigned char)pixel[1]
         && pixel[2] == pixel[1]
         && (unsigned char)pixel[3] == (unsigned char)pixel[1]) {
            memset(dst, (unsigned char)*pixel, (size_t)(4 * width));
            result = dst;
        } else {
            while (width--) {
                *(unsigned int *)dst = *(unsigned int *)pixel;
                result = dst + 4;
                dst   += 4;
            }
        }
        break;
    default:
        return result;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawRect3D (0x5B8D30)                                               */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_DrawRect3D_5B8D30(struct insane_bitmap *bitmap,
                                       struct rect_xywh *clipRect,
                                       int x, int y, int width, int height,
                                       short highlight, short fill, short shadow) {
    bitmap_FillRect_530830(bitmap, clipRect, x, y, width, height, fill);
    bitmap_DrawHLine_531BEE(bitmap, clipRect, x, y, width, highlight);
    bitmap_DrawVLine_531D2C(bitmap, clipRect, x, y, height, highlight);
    bitmap_DrawVLine_531D2C(bitmap, clipRect, x + width - 1, y, height, shadow);
    return bitmap_DrawHLine_531BEE(bitmap, clipRect, x, y + height - 1, width, shadow);
}

/* ------------------------------------------------------------------ */
/*  XorRect (0x5B8DF0)                                                  */
/* ------------------------------------------------------------------ */

int *__cdecl bitmap_XorRect_5B8DF0(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                   int x, int y, int width, int height, char xorValue) {
    int  *result;
    char *dst;
    int   row;
    int   col;
    int   stride;
    int   rowSkip;

    result = NULL;
    stride = bitmap->width;
    if (clipRect) {
        if (y < clipRect->y) {
            height += y - clipRect->y;
            y = clipRect->y;
        }
        if (height + y > clipRect->height + clipRect->y) {
            height = clipRect->height + clipRect->y - y;
        }
        if (x < clipRect->x) {
            width += x - clipRect->x;
            x = clipRect->x;
        }
        result = (int *)(clipRect->width + clipRect->x);
        if (width + x > (int)result) {
            result = &clipRect->x;
            width  = clipRect->width + clipRect->x - x;
        }
    } else {
        if (y < 0) {
            height += y;
            y = 0;
        }
        if ((unsigned int)(height + y) > (unsigned int)bitmap->height) {
            height = bitmap->height - y;
        }
        if (x < 0) {
            width += x;
            x = 0;
        }
        result = (int *)bitmap;
        if ((unsigned int)(width + x) > (unsigned int)bitmap->width) {
            height = bitmap->width - x;   /* defect of the original: stores into height, not width */
        }
    }
    if (width >= 0 && height >= 0) {
        dst     = (char *)bitmap->pixels + x + y * stride;
        rowSkip = stride - width;
        for (row = 0; ; ++row) {
            result = (int *)(ptrdiff_t)row;
            if (row >= height) break;
            for (col = 0; col < width; ++col) {
                *dst++ ^= xorValue;
            }
            dst += rowSkip;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  XorRectOutline (0x5B8F90)                                           */
/* ------------------------------------------------------------------ */

int *__cdecl bitmap_XorRectOutline_5B8F90(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                          int x, int y, int width, int height, char xorValue) {
    int *result;

    result = NULL;
    if (width > 2) {
        bitmap_XorHLine_5BA223(bitmap, clipRect, x + 1, y, width - 2, xorValue);
    }
    result = bitmap_XorVLine_5BA32D(bitmap, clipRect, x, y, height, xorValue);
    if (width > 0) {
        result = bitmap_XorVLine_5BA32D(bitmap, clipRect, x + width - 1, y, height, xorValue);
    }
    if (width > 2) {
        return bitmap_XorHLine_5BA223(bitmap, clipRect, x + 1, y + height - 1, width - 2, xorValue);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  FillPatternRect (0x5B90F6)                                          */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_FillPatternRect_5B90F6(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                          int x, int y, int width, int height,
                                          unsigned char *pattern, int patternW, int patternH) {
    int             result;
    int             rowsLeft;
    unsigned char  *patternStart;

    rowsLeft = patternH;
    patternStart = pattern;
    while (1) {
        result = height--;
        if (!result) break;
        bitmap_DrawPatternLineSolid_5BA440(bitmap, clipRect, x, y, x + width - 1, y, patternW, pattern);
        if (--rowsLeft) {
            pattern += patternW;
        } else {
            pattern = patternStart;
            rowsLeft     = patternH;
        }
        ++y;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawPatternLine (0x5B9190)  --  Bresenham, 8 octants, pattern fill, */
/*                                  with transparent-colour skip.       */
/* ------------------------------------------------------------------ */

char __cdecl bitmap_DrawPatternLine_5B9190(struct insane_bitmap *bitmap,
                                           struct rect_xywh *clipRect,
                                           int x1, int y1, int x2, int y2,
                                           int patternLen, unsigned char *pattern,
                                           char transparentColor) {
    int v9, v10, v11, v12, v13, v14, v15, v16, v17;
    unsigned char *dst;
    int patIdx_1, patIdx_2, patIdx_3, patIdx_4, patIdx_5, patIdx_6, patIdx_7, patIdx_8, patIdx_9, patIdx_10, patIdx_11, patIdx_12;
    int err_1, err_2, err_3, err_4, err_5, err_6, err_7, err_8;
    int cnt_1, cnt_2, cnt_3, cnt_4, cnt_5, cnt_6, cnt_7, cnt_8, cnt_9, cnt_10, cnt_11, cnt_12;
    int rowStride;
    int clipBottom;
    int clipTop;
    int clipRight;
    int clipLeft;
    int dx, dy;

    if (clipRect) {
        clipLeft   = clipRect->x;
        clipTop   = clipRect->y;
        clipRight = clipRect->x + clipRect->width - 1;
        clipBottom = clipTop + clipRect->height - 1;
    } else {
        clipLeft   = 0;
        clipTop   = 0;
        clipRight = bitmap->width - 1;
        clipBottom = bitmap->height - 1;
    }
    v9 = 0;
    BM_LOBYTE(v9) = (unsigned char)x2;
    if (x2 == x1) {
        if (x2 < clipLeft || x2 > clipRight) return (char)v9;
    } else {
        if (x1 >= clipLeft) {
            if (x1 > clipRight) {
                if (x2 > clipRight) return (char)v9;
                y1 = (clipRight - x2) * (y1 - y2) / (x1 - x2) + y2;
                x1 = clipRight;
            }
        } else {
            if (x2 < clipLeft) return (char)v9;
            y1 = (clipLeft - x2) * (y1 - y2) / (x1 - x2) + y2;
            x1 = clipLeft;
        }
        if (x2 >= clipLeft) {
            if (x2 > clipRight) {
                y2 = (clipRight - x1) * (y2 - y1) / (x2 - x1) + y1;
                x2 = clipRight;
            }
        } else {
            y2 = (clipLeft - x1) * (y2 - y1) / (x2 - x1) + y1;
            x2 = clipLeft;
        }
    }
    BM_LOBYTE(v9) = (unsigned char)y2;
    if (y2 == y1) {
        if (y2 < clipTop || y2 > clipBottom) return (char)v9;
    } else {
        if (y1 >= clipTop) {
            if (y1 > clipBottom) {
                if (y2 > clipBottom) return (char)v9;
                x1 = (clipBottom - y2) * (x1 - x2) / (y1 - y2) + x2;
                y1 = clipBottom;
            }
        } else {
            if (y2 < clipTop) return (char)v9;
            x1 = (clipTop - y2) * (x1 - x2) / (y1 - y2) + x2;
            y1 = clipTop;
        }
        if (y2 >= clipTop) {
            if (y2 > clipBottom) {
                x2 = (clipBottom - y1) * (x2 - x1) / (y2 - y1) + x1;
                y2 = clipBottom;
            }
        } else {
            x2 = (clipTop - y1) * (x2 - x1) / (y2 - y1) + x1;
            y2 = clipTop;
        }
    }
    rowStride = bitmap->width;
    dst   = (unsigned char *)bitmap->pixels + x1 + y1 * rowStride;
    dx   = x2 - x1;
    dy   = y2 - y1;
    if (dx) {
        if (dy) {
            if (dx < 0 || dy < 0) {
                if (dy < 0) {
                    if (dx < 0) {
                        if (-dx <= -dy) {
                            cnt_12 = 1 - dy;
                            v9  = -dy >> 1;
                            err_8 = v9;
                            patIdx_12 = 0;
                            while (1) {
                                v17 = cnt_12--;
                                if (v17 <= 0) break;
                                if (pattern[patIdx_12] != (unsigned char)transparentColor) *dst = pattern[patIdx_12];
                                dst -= rowStride;
                                err_8 += dx;
                                if (err_8 < 0) {
                                    err_8 -= dy;
                                    --dst;
                                }
                                BM_LOBYTE(v9) = (unsigned char)(++patIdx_12);
                                if (patIdx_12 == patternLen) patIdx_12 = 0;
                            }
                        } else {
                            cnt_11 = 1 - dx;
                            v9  = -dx >> 1;
                            err_7 = v9;
                            patIdx_11 = 0;
                            while (1) {
                                v16 = cnt_11--;
                                if (v16 <= 0) break;
                                if (pattern[patIdx_11] != (unsigned char)transparentColor) *dst = pattern[patIdx_11];
                                --dst;
                                err_7 += dy;
                                if (err_7 < 0) {
                                    err_7 -= dx;
                                    dst -= rowStride;
                                }
                                BM_LOBYTE(v9) = (unsigned char)(++patIdx_11);
                                if (patIdx_11 == patternLen) patIdx_11 = 0;
                            }
                        }
                    } else if (dx <= -dy) {
                        cnt_10 = 1 - dy;
                        err_6 = -dy >> 1;
                        patIdx_10 = 0;
                        while (1) {
                            v9 = cnt_10--;
                            if (v9 <= 0) break;
                            if (pattern[patIdx_10] != (unsigned char)transparentColor) *dst = pattern[patIdx_10];
                            dst -= rowStride;
                            err_6 -= dx;
                            if (err_6 < 0) {
                                err_6 -= dy;
                                ++dst;
                            }
                            if (++patIdx_10 == patternLen) patIdx_10 = 0;
                        }
                    } else {
                        cnt_9 = dx + 1;
                        v9  = dx >> 1;
                        err_5 = dx >> 1;
                        patIdx_9 = 0;
                        while (1) {
                            v15 = cnt_9--;
                            if (v15 <= 0) break;
                            if (pattern[patIdx_9] != (unsigned char)transparentColor) *dst = pattern[patIdx_9];
                            ++dst;
                            err_5 += dy;
                            if (err_5 < 0) {
                                err_5 += dx;
                                dst -= rowStride;
                            }
                            BM_LOBYTE(v9) = (unsigned char)(++patIdx_9);
                            if (patIdx_9 == patternLen) patIdx_9 = 0;
                        }
                    }
                } else if (-dx <= dy) {
                    cnt_8 = dy + 1;
                    v9  = dy >> 1;
                    err_4 = dy >> 1;
                    patIdx_8 = 0;
                    while (1) {
                        v14 = cnt_8--;
                        if (v14 <= 0) break;
                        if (pattern[patIdx_8] != (unsigned char)transparentColor) *dst = pattern[patIdx_8];
                        dst += rowStride;
                        err_4 += dx;
                        if (err_4 < 0) {
                            err_4 += dy;
                            --dst;
                        }
                        BM_LOBYTE(v9) = (unsigned char)(++patIdx_8);
                        if (patIdx_8 == patternLen) patIdx_8 = 0;
                    }
                } else {
                    cnt_7 = 1 - dx;
                    err_3 = -dx >> 1;
                    patIdx_7 = 0;
                    while (1) {
                        v13 = cnt_7;
                        BM_LOBYTE(v9) = (unsigned char)(--cnt_7);
                        if (v13 <= 0) break;
                        if (pattern[patIdx_7] != (unsigned char)transparentColor) *dst = pattern[patIdx_7];
                        --dst;
                        err_3 -= dy;
                        if (err_3 < 0) {
                            err_3 -= dx;
                            dst += rowStride;
                        }
                        if (++patIdx_7 == patternLen) patIdx_7 = 0;
                    }
                }
            } else if (dx <= dy) {
                cnt_6 = dy + 1;
                err_2 = dy >> 1;
                patIdx_6 = 0;
                while (1) {
                    v9 = cnt_6--;
                    if (v9 <= 0) break;
                    if (pattern[patIdx_6] != (unsigned char)transparentColor) *dst = pattern[patIdx_6];
                    dst += rowStride;
                    err_2 -= dx;
                    if (err_2 < 0) {
                        err_2 += dy;
                        ++dst;
                    }
                    if (++patIdx_6 == patternLen) patIdx_6 = 0;
                }
            } else {
                cnt_5 = dx + 1;
                err_1 = dx >> 1;
                patIdx_5 = 0;
                while (1) {
                    v12 = cnt_5;
                    BM_LOBYTE(v9) = (unsigned char)(--cnt_5);
                    if (v12 <= 0) break;
                    if (pattern[patIdx_5] != (unsigned char)transparentColor) *dst = pattern[patIdx_5];
                    ++dst;
                    err_1 -= dy;
                    if (err_1 < 0) {
                        err_1 += dx;
                        dst += rowStride;
                    }
                    if (++patIdx_5 == patternLen) patIdx_5 = 0;
                }
            }
        } else if (dx <= 0) {
            cnt_4 = 1 - dx;
            patIdx_4 = 0;
            while (1) {
                v9 = cnt_4--;
                if (v9 <= 0) break;
                if (pattern[patIdx_4] != (unsigned char)transparentColor) *dst = pattern[patIdx_4];
                --dst;
                if (++patIdx_4 == patternLen) patIdx_4 = 0;
            }
        } else {
            cnt_3 = dx + 1;
            patIdx_3 = 0;
            while (1) {
                v11 = cnt_3;
                BM_LOBYTE(v9) = (unsigned char)(--cnt_3);
                if (v11 <= 0) break;
                if (pattern[patIdx_3] != (unsigned char)transparentColor) *dst = pattern[patIdx_3];
                ++dst;
                if (++patIdx_3 == patternLen) patIdx_3 = 0;
            }
        }
    } else if (dy) {
        if (dy <= 0) {
            BM_LOBYTE(v9) = (unsigned char)(1 - dy);
            cnt_2 = 1 - dy;
            patIdx_2 = 0;
            while (1) {
                v10 = cnt_2--;
                if (v10 <= 0) break;
                if (pattern[patIdx_2] != (unsigned char)transparentColor) *dst = pattern[patIdx_2];
                BM_LOBYTE(v9) = (unsigned char)((ptrdiff_t)dst - rowStride);
                dst -= rowStride;
                if (++patIdx_2 == patternLen) patIdx_2 = 0;
            }
        } else {
            cnt_1 = dy + 1;
            patIdx_1 = 0;
            while (1) {
                v9 = cnt_1--;
                if (v9 <= 0) break;
                if (pattern[patIdx_1] != (unsigned char)transparentColor) *dst = pattern[patIdx_1];
                dst += rowStride;
                if (++patIdx_1 == patternLen) patIdx_1 = 0;
            }
        }
    } else {
        BM_LOBYTE(v9) = *pattern;
        *dst = *pattern;
    }
    return (char)v9;
}

/* ------------------------------------------------------------------ */
/*  XorHLine (0x5BA223)                                                 */
/* ------------------------------------------------------------------ */

int *__cdecl bitmap_XorHLine_5BA223(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                    int x, int y, int width, char xorValue) {
    int           *result;
    unsigned char *ptr;

    result = NULL;
    if (!clipRect) {
        if (x < 0) {
            result = (int *)(ptrdiff_t)(width + x);
            width += x;
            x      = 0;
        }
        if ((unsigned int)(width + x) > (unsigned int)bitmap->width) {
            result = (int *)bitmap;
            width  = bitmap->width - x;
        }
        if (y < 0) return result;
        result = (int *)(ptrdiff_t)(bitmap->height - 1);
        if ((unsigned int)y > (unsigned int)(ptrdiff_t)result) return result;
    LABEL_17:
        if (width > 0) {
            for (ptr = (unsigned char *)bitmap->pixels + x + y * bitmap->width; ; ++ptr) {
                result = (int *)(ptrdiff_t)width;
                width--;
                if (!result) break;
                *ptr ^= (unsigned char)xorValue;
            }
        }
        return result;
    }
    if (x < clipRect->x) {
        width += x - clipRect->x;
        x      = clipRect->x;
    }
    result = (int *)clipRect;
    if (width + x > clipRect->width + clipRect->x) {
        result = (int *)clipRect;
        width  = clipRect->width + clipRect->x - x;
    }
    if (y >= clipRect->y) {
        result = (int *)(ptrdiff_t)clipRect->height;
        if (y <= (int)(ptrdiff_t)result + clipRect->y - 1) goto LABEL_17;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  XorVLine (0x5BA32D)                                                 */
/* ------------------------------------------------------------------ */

int *__cdecl bitmap_XorVLine_5BA32D(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                    int x, int y, int height, char xorValue) {
    int           *result;
    int            counter;
    unsigned char *ptr;
    int            stride;

    result = NULL;
    stride = bitmap->width;
    if (!clipRect) {
        if (y < 0) {
            height += y;
            y       = 0;
        }
        result = (int *)(ptrdiff_t)(height + y);
        if ((unsigned int)(height + y) > (unsigned int)bitmap->height) {
            result = (int *)(ptrdiff_t)(bitmap->height - y);
            height = (int)(ptrdiff_t)result;
        }
        if (x < 0 || (unsigned int)x > (unsigned int)bitmap->width - 1) return result;
    LABEL_17:
        result = (int *)((char *)bitmap->pixels + x + y * stride);
        for (ptr = (unsigned char *)result; ; ptr += stride) {
            counter = height;
            height--;
            if (!counter) break;
            *ptr ^= (unsigned char)xorValue;
            result = (int *)(ptr + stride);
        }
        return result;
    }
    if (y < clipRect->y) {
        height += y - clipRect->y;
        y       = clipRect->y;
    }
    if (height + y > clipRect->height + clipRect->y) {
        height = clipRect->height + clipRect->y - y;
    }
    result = (int *)clipRect;
    if (x >= clipRect->x) {
        result = (int *)(ptrdiff_t)(clipRect->x + clipRect->width - 1);
        if (x <= (int)(ptrdiff_t)result) goto LABEL_17;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  DrawPatternLineSolid (0x5BA440)  --  same Bresenham as              */
/*                                       DrawPatternLine, without the   */
/*                                       transparent-colour skip.       */
/* ------------------------------------------------------------------ */

char __cdecl bitmap_DrawPatternLineSolid_5BA440(struct insane_bitmap *bitmap,
                                                struct rect_xywh *clipRect,
                                                int x1, int y1, int x2, int y2,
                                                int patternLen, unsigned char *pattern) {
    int v8, v9, v10, v11, v12, v13, v14, v15, v16;
    unsigned char *dst;
    int patIdx_1, patIdx_2, patIdx_3, patIdx_4, patIdx_5, patIdx_6, patIdx_7, patIdx_8, patIdx_9, patIdx_10, patIdx_11, patIdx_12;
    int err_1, err_2, err_3, err_4, err_5, err_6, err_7, err_8;
    int cnt_1, cnt_2, cnt_3, cnt_4, cnt_5, cnt_6, cnt_7, cnt_8, cnt_9, cnt_10, cnt_11, cnt_12;
    int rowStride;
    int clipBottom;
    int clipTop;
    int clipRight;
    int clipLeft;
    int dx, dy;

    if (clipRect) {
        clipLeft   = clipRect->x;
        clipTop   = clipRect->y;
        clipRight = clipRect->x + clipRect->width - 1;
        clipBottom = clipTop + clipRect->height - 1;
    } else {
        clipLeft   = 0;
        clipTop   = 0;
        clipRight = bitmap->width - 1;
        clipBottom = bitmap->height - 1;
    }
    v8 = 0;
    BM_LOBYTE(v8) = (unsigned char)x2;
    if (x2 == x1) {
        if (x2 < clipLeft || x2 > clipRight) return (char)v8;
    } else {
        if (x1 >= clipLeft) {
            if (x1 > clipRight) {
                if (x2 > clipRight) return (char)v8;
                y1 = (clipRight - x2) * (y1 - y2) / (x1 - x2) + y2;
                x1 = clipRight;
            }
        } else {
            if (x2 < clipLeft) return (char)v8;
            y1 = (clipLeft - x2) * (y1 - y2) / (x1 - x2) + y2;
            x1 = clipLeft;
        }
        if (x2 >= clipLeft) {
            if (x2 > clipRight) {
                y2 = (clipRight - x1) * (y2 - y1) / (x2 - x1) + y1;
                x2 = clipRight;
            }
        } else {
            y2 = (clipLeft - x1) * (y2 - y1) / (x2 - x1) + y1;
            x2 = clipLeft;
        }
    }
    BM_LOBYTE(v8) = (unsigned char)y2;
    if (y2 == y1) {
        if (y2 < clipTop || y2 > clipBottom) return (char)v8;
    } else {
        if (y1 >= clipTop) {
            if (y1 > clipBottom) {
                if (y2 > clipBottom) return (char)v8;
                x1 = (clipBottom - y2) * (x1 - x2) / (y1 - y2) + x2;
                y1 = clipBottom;
            }
        } else {
            if (y2 < clipTop) return (char)v8;
            x1 = (clipTop - y2) * (x1 - x2) / (y1 - y2) + x2;
            y1 = clipTop;
        }
        if (y2 >= clipTop) {
            if (y2 > clipBottom) {
                x2 = (clipBottom - y1) * (x2 - x1) / (y2 - y1) + x1;
                y2 = clipBottom;
            }
        } else {
            x2 = (clipTop - y1) * (x2 - x1) / (y2 - y1) + x1;
            y2 = clipTop;
        }
    }
    rowStride = bitmap->width;
    dst   = (unsigned char *)bitmap->pixels + x1 + y1 * rowStride;
    dx   = x2 - x1;
    dy   = y2 - y1;
    if (dx) {
        if (dy) {
            if (dx < 0 || dy < 0) {
                if (dy < 0) {
                    if (dx < 0) {
                        if (-dx <= -dy) {
                            cnt_12 = 1 - dy;
                            v8  = -dy >> 1;
                            err_8 = v8;
                            patIdx_12 = 0;
                            while (1) {
                                v16 = cnt_12--;
                                if (v16 <= 0) break;
                                *dst = pattern[patIdx_12];
                                dst -= rowStride;
                                err_8 += dx;
                                if (err_8 < 0) {
                                    err_8 -= dy;
                                    --dst;
                                }
                                BM_LOBYTE(v8) = (unsigned char)(++patIdx_12);
                                if (patIdx_12 == patternLen) patIdx_12 = 0;
                            }
                        } else {
                            cnt_11 = 1 - dx;
                            v8  = -dx >> 1;
                            err_7 = v8;
                            patIdx_11 = 0;
                            while (1) {
                                v15 = cnt_11--;
                                if (v15 <= 0) break;
                                *dst-- = pattern[patIdx_11];
                                err_7 += dy;
                                if (err_7 < 0) {
                                    err_7 -= dx;
                                    dst -= rowStride;
                                }
                                BM_LOBYTE(v8) = (unsigned char)(++patIdx_11);
                                if (patIdx_11 == patternLen) patIdx_11 = 0;
                            }
                        }
                    } else if (dx <= -dy) {
                        cnt_10 = 1 - dy;
                        err_6 = -dy >> 1;
                        patIdx_10 = 0;
                        while (1) {
                            v8 = cnt_10--;
                            if (v8 <= 0) break;
                            *dst = pattern[patIdx_10];
                            dst -= rowStride;
                            err_6 -= dx;
                            if (err_6 < 0) {
                                err_6 -= dy;
                                ++dst;
                            }
                            if (++patIdx_10 == patternLen) patIdx_10 = 0;
                        }
                    } else {
                        cnt_9 = dx + 1;
                        v8  = dx >> 1;
                        err_5 = dx >> 1;
                        patIdx_9 = 0;
                        while (1) {
                            v14 = cnt_9--;
                            if (v14 <= 0) break;
                            *dst++ = pattern[patIdx_9];
                            err_5 += dy;
                            if (err_5 < 0) {
                                err_5 += dx;
                                dst -= rowStride;
                            }
                            BM_LOBYTE(v8) = (unsigned char)(++patIdx_9);
                            if (patIdx_9 == patternLen) patIdx_9 = 0;
                        }
                    }
                } else if (-dx <= dy) {
                    cnt_8 = dy + 1;
                    v8  = dy >> 1;
                    err_4 = dy >> 1;
                    patIdx_8 = 0;
                    while (1) {
                        v13 = cnt_8--;
                        if (v13 <= 0) break;
                        *dst = pattern[patIdx_8];
                        dst += rowStride;
                        err_4 += dx;
                        if (err_4 < 0) {
                            err_4 += dy;
                            --dst;
                        }
                        BM_LOBYTE(v8) = (unsigned char)(++patIdx_8);
                        if (patIdx_8 == patternLen) patIdx_8 = 0;
                    }
                } else {
                    cnt_7 = 1 - dx;
                    err_3 = -dx >> 1;
                    patIdx_7 = 0;
                    while (1) {
                        v12 = cnt_7;
                        BM_LOBYTE(v8) = (unsigned char)(--cnt_7);
                        if (v12 <= 0) break;
                        *dst-- = pattern[patIdx_7];
                        err_3 -= dy;
                        if (err_3 < 0) {
                            err_3 -= dx;
                            dst += rowStride;
                        }
                        if (++patIdx_7 == patternLen) patIdx_7 = 0;
                    }
                }
            } else if (dx <= dy) {
                cnt_6 = dy + 1;
                err_2 = dy >> 1;
                patIdx_6 = 0;
                while (1) {
                    v8 = cnt_6--;
                    if (v8 <= 0) break;
                    *dst = pattern[patIdx_6];
                    dst += rowStride;
                    err_2 -= dx;
                    if (err_2 < 0) {
                        err_2 += dy;
                        ++dst;
                    }
                    if (++patIdx_6 == patternLen) patIdx_6 = 0;
                }
            } else {
                cnt_5 = dx + 1;
                err_1 = dx >> 1;
                patIdx_5 = 0;
                while (1) {
                    v11 = cnt_5;
                    BM_LOBYTE(v8) = (unsigned char)(--cnt_5);
                    if (v11 <= 0) break;
                    *dst++ = pattern[patIdx_5];
                    err_1 -= dy;
                    if (err_1 < 0) {
                        err_1 += dx;
                        dst += rowStride;
                    }
                    if (++patIdx_5 == patternLen) patIdx_5 = 0;
                }
            }
        } else if (dx <= 0) {
            cnt_4 = 1 - dx;
            patIdx_4 = 0;
            while (1) {
                v8 = cnt_4--;
                if (v8 <= 0) break;
                *dst-- = pattern[patIdx_4];
                if (++patIdx_4 == patternLen) patIdx_4 = 0;
            }
        } else {
            cnt_3 = dx + 1;
            patIdx_3 = 0;
            while (1) {
                v10 = cnt_3;
                BM_LOBYTE(v8) = (unsigned char)(--cnt_3);
                if (v10 <= 0) break;
                *dst++ = pattern[patIdx_3];
                if (++patIdx_3 == patternLen) patIdx_3 = 0;
            }
        }
    } else if (dy) {
        if (dy <= 0) {
            BM_LOBYTE(v8) = (unsigned char)(1 - dy);
            cnt_2 = 1 - dy;
            patIdx_2 = 0;
            while (1) {
                v9 = cnt_2--;
                if (v9 <= 0) break;
                *dst = pattern[patIdx_2];
                BM_LOBYTE(v8) = (unsigned char)((ptrdiff_t)dst - rowStride);
                dst -= rowStride;
                if (++patIdx_2 == patternLen) patIdx_2 = 0;
            }
        } else {
            cnt_1 = dy + 1;
            patIdx_1 = 0;
            while (1) {
                v8 = cnt_1--;
                if (v8 <= 0) break;
                *dst = pattern[patIdx_1];
                dst += rowStride;
                if (++patIdx_1 == patternLen) patIdx_1 = 0;
            }
        }
    } else {
        BM_LOBYTE(v8) = *pattern;
        *dst = *pattern;
    }
    return (char)v8;
}

/* The 4.4b stubs for ConvertFromARGB32 / ConvertToARGB32(+_0) and the
 * placeholder AlphaLUT zero-array have been replaced with real bodies
 * in insane_bitmap_convert.c as part of milestone 4.4d. */
