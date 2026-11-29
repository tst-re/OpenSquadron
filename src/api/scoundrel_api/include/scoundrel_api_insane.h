/**
 * @file scoundrel_api_insane.h
 * @brief scoundrel_api insane group: bitmap drawing primitives. Included by scoundrel_api.h.
 *
 * Bitmaps and clip rectangles are passed as pointers to the engine structs (struct insane_bitmap, struct rect_xywh;
 * layouts in libs/insane/file/insane/include/insane/bitmap.h and libs/engine/core/rect/include/rect/rect.h, mirrored by the
 * managed side). The memory belongs to the caller. Indexed (colorModel 0) bitmaps need no initialisation; alpha blending on
 * RGB/RGBA bitmaps needs scoundrel_insane_InitAlphaLUT first. Single-instance, not thread-safe.
 */
#ifndef SCOUNDREL_API_INSANE_H
#define SCOUNDREL_API_INSANE_H

#ifdef __cplusplus
extern "C" {
#endif

struct insane_bitmap;
struct rect_xywh;

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_InitAlphaLUT(void);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawHLine(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawVLine(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int height, int color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawLine(struct insane_bitmap *bm, struct rect_xywh *clip, int x1, int y1, int x2, int y2, int color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawRect(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, int color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawCircle(struct insane_bitmap *bm, struct rect_xywh *clip, int x1, int y1, int x2, int y2, int color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawRect3D(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, short highlight, short fill, short shadow);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_Fill(struct insane_bitmap *bm, unsigned int color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_FillRect(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, short color);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_AlphaFillRect(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, int color, int alpha);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_XorRect(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, char xorValue);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_XorRectOutline(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, char xorValue);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawPatternLine(struct insane_bitmap *bm, struct rect_xywh *clip, int x1, int y1, int x2, int y2, int patternLen, unsigned char *pattern, char transparentColor);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_DrawPatternLineSolid(struct insane_bitmap *bm, struct rect_xywh *clip, int x1, int y1, int x2, int y2, int patternLen, unsigned char *pattern);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_FillPatternRect(struct insane_bitmap *bm, struct rect_xywh *clip, int x, int y, int width, int height, unsigned char *pattern, int patternW, int patternH);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_CopyRect(struct insane_bitmap *srcBm, struct insane_bitmap *dstBm, int srcX, int srcY, int dstX, int dstY, int width, int height);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_Blit(struct insane_bitmap *dstBm, struct rect_xywh *clip, int dstX, int dstY, struct insane_bitmap *srcBm);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_BlitDefault(struct insane_bitmap *srcBm, struct rect_xywh *srcRect, int srcX, int srcY, struct insane_bitmap *dstBm);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_BlitMasked(struct insane_bitmap *dstBm, struct rect_xywh *clip, int dstX, int dstY, struct insane_bitmap *srcBm, void *palette, unsigned short alpha, unsigned int stencilColor);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_BuildColorRangeLUT(unsigned char *lut, const unsigned int *palette, int offset, int count);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_SetColorRangeLUT(unsigned char *lut);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_ScaleBlitPalette(struct insane_bitmap *dstBitmap, struct insane_bitmap *srcBitmap, int dstX, int dstY, int dstWidth, int dstHeight, int srcX, int srcY, int srcWidth, int srcHeight, const unsigned int *palette, int paletteOffset, int paletteSize);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_Rotate90(struct insane_bitmap *dst, struct rect_xywh *clip, int dstX, int dstY, struct insane_bitmap *src);

SCOUNDREL_API_EXPORT void __cdecl scoundrel_insane_FlipHorizontal(struct insane_bitmap *dst, struct rect_xywh *clip, int dstX, int dstY, struct insane_bitmap *src);

SCOUNDREL_API_EXPORT int __cdecl scoundrel_insane_PointInRect(int rx, int ry, int rw, int rh, int px, int py);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_INSANE_H */
