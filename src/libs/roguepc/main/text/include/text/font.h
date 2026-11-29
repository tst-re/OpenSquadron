#pragma once

/**
 * @file font.h
 * @brief TEXT module -- the proportional-font path (ANIMRES-backed), the
 *        TEXT service functions, the module lifecycle and the DBCS font.
 *
 * A font is an ANIMRES "page resource" (a glyph sprite sheet, one frame per
 * character code). Fonts of one family form a circular doubly-linked list;
 * the @c ^fNN markup selects a family member by its @c fontIndex. Every draw
 * and measure function takes the font first: @c (struct text_font *)-1
 * selects the default list @ref text_DefaultFontList_6CFC60, NULL selects the
 * built-in fixed font (@c nofont.h).
 *
 * Namespace prefix: text_
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#include "insane/services.h"  /* struct insane_animres_vtable, struct text_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct rect_xywh */
#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */

#include <stddef.h>  /* offsetof */
#include <stdint.h>
#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

struct insane_resource_vtable;  /**< @see resource/resource.h */

/* ------------------------------------------------------------------ */
/*  Module globals                                                     */
/* ------------------------------------------------------------------ */

/* text_LanguageId_704226: selected localized-text language id (0..N).
 * game_LevelState_704220.languageId (+0x06). */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A loaded font: an ANIMRES handle plus cached metrics, stored as
 *        a node of a circular doubly-linked list (a font "family").
 *
 * Original: text_font (24 bytes, allocated with Alloc(0x18)).
 */
struct text_font {
    struct list_node  node;        /**< +0x00 list node (prev/next; self when alone). */
    void             *animHandle;  /**< +0x08 ANIMRES page-resource handle. */
    int               totalFrames; /**< +0x0C Glyph count (frames in the sheet). */
    int               lineHeight;  /**< +0x10 Cached line height (px). */
    int               fontIndex;   /**< +0x14 Index of this font in its list (^fNN). */
};
_Static_assert(offsetof(struct text_font, node) == 0x00, "text_font.node @ 0x00");
_Static_assert(offsetof(struct text_font, animHandle) == 0x08, "text_font.animHandle @ 0x08");
_Static_assert(offsetof(struct text_font, totalFrames) == 0x0C, "text_font.totalFrames @ 0x0C");
_Static_assert(offsetof(struct text_font, lineHeight) == 0x10, "text_font.lineHeight @ 0x10");
_Static_assert(offsetof(struct text_font, fontIndex) == 0x14, "text_font.fontIndex @ 0x14");
_Static_assert(sizeof(struct text_font) == 24, "text_font must be 24 bytes");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in text_font.c / text_module.c)            */
/* ------------------------------------------------------------------ */

/** @brief MEMORY.workspace service (Alloc/Free), acquired at Startup. */
extern struct memory_buffers_vtable *text_MemoryService_6CF9D8;
/** @brief ANIMRES.renderer service (font glyph resources), acquired at Startup. */
extern struct insane_animres_vtable *text_AnimResService_6CF9DC;
/** @brief The font most recently selected by a draw / measure call. */
extern struct text_font             *text_CurrentFont_6CF9E0;
/** @brief LecShare API singleton (for error Printf). */
extern struct lec_share             *text_Share_6CF9E4;
/** @brief Head of the default font list (used when font == -1). */
extern struct text_font             *text_DefaultFontList_6CFC60;
/** @brief Module parameter cached at Init (fallback config for GetService). */
extern void                         *text_Config_6CFA4C;
/** @brief RESOURCE.foreignfont service (DBCS font loader), acquired at Startup. */
extern struct insane_resource_vtable *text_ResourceService_6CFA50;
/** @brief RESOURCE service cached by @ref text_LoadDBCSFont_555D50 (used to free). */
extern struct insane_resource_vtable *text_ResourceService2_6CFC68;
/** @brief Configured DBCS font path (filled by @ref text_ParseConfig_55334C). */
extern char                          text_FontPath_6CF9E8[100];

/** @brief Module lifecycle vtable (LECMODULE=insane_text). */
extern struct lec_module_vtable      text_ModuleVtable_639BD0;
/** @brief Service vtable (TEXT=insane). */
extern struct text_vtable            text_TextVtable_639BE0;

/* text_CaretIsGlyph_6CFC64 is shared with the NoFont path -- see nofont.h. */

/* DBCS (double-byte) state. DBCS is active only while a DBCS font is loaded
   (@c text_DBCSFontData_6CFC5C != NULL), which needs a font path from
   text_ParseConfig_55334C. */
extern void *text_DBCSFontData_6CFC5C;  /**< Loaded DBCS font data (NULL = none). */
extern int   text_DBCSMode_639BC0;      /**< DBCS code page (-1 = off, 0 SJIS, 1 Korean, 2 Big5). */
extern int   text_DBCSCharWidth_639BC4; /**< DBCS glyph advance in pixels. */
extern int   text_DBCSCharHeight_639BC8;/**< DBCS glyph line height in pixels. */

/** @brief The one-space string " " measured for an empty wrapped line.
 *  Original: text_SpaceStr (0x63A3AC). Defined in text_draw.c. */
extern char text_SpaceStr_63A3AC[2];
/** @brief "%lx", the ^rXXXXXXXX hex-colour sscanf format.
 *  Original: text_FmtHex8 (0x63A3B0). Defined in text_draw.c. */
extern char text_FmtHex8_63A3B0[4];
/** @brief vsprintf target of @ref text_DrawTextf_5551CA (516 bytes, unbounded).
 *  Original: text_FormatBuffer (0x6CFA58). Defined in text_draw.c. */
extern char text_FormatBuffer_6CFA58[516];

/* ------------------------------------------------------------------ */
/*  Font lifecycle                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocates a text_font and opens its glyph sheet through ANIMRES.
 * @param outFont Receives the font (NULL on failure).
 * @param fontPath ANIMRES resource name.
 * @param fontIndex Index stored in the font (matched by the ^fNN markup).
 * @return 0, -1 if the allocation failed, or the Open error.
 * @details The font is a self-linked list node. lineHeight is the height of glyph 121 when the sheet
 *          has more than 121 frames, else glyph 72 when it has more than 72, else glyph 32 when it has
 *          more than 32, else 4.
 *
 * Original: Text.c
 */
int __cdecl text_LoadFont_553682(struct text_font **outFont, char *fontPath, int fontIndex);

/**
 * @brief Closes the font's ANIMRES handle, frees the font, clears *fontPtr.
 * @param fontPtr Font slot; nothing happens when *fontPtr is NULL.
 *
 * Original: Text.c
 */
void __cdecl text_FreeFont_553803(struct text_font **fontPtr);

/* ------------------------------------------------------------------ */
/*  TEXT service (text_vtable slots)                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief TEXT.LoadFontList: loads @p count fonts into one circular font list.
 * @param fontList List head slot, or NULL for the default list.
 * @param count Number of fonts.
 * @param firstFontPath ANIMRES resource name of font 0.
 * @param ... @c char* resource names of fonts 1..count-1.
 * @return 0 on success, else the error of the last LoadFont.
 * @details With @p fontList == NULL the default list is cleared and used. Font 0 is the list head;
 *          fonts 1..count-1 come from the variadic @c char* paths. Only the status of the last LoadFont
 *          decides the rollback.
 */
int __cdecl text_LoadFontList_55351D(struct text_font **fontList, int count, char *firstFontPath, ...);

/**
 * @brief TEXT.ClearFontList: unlinks and frees every font of a list, then the head.
 * @param fontList List head slot, or NULL for the default list.
 *
 * Original: Text.c
 */
void __cdecl text_ClearFontList_553618(struct text_font **fontList);

/**
 * @brief TEXT.MeasureWidthFull: @ref text_MeasureWidth_553878 with maxLen 100000.
 * @param font Font, -1 = default list, NULL = built-in 4 px font.
 * @param str Marked-up string.
 * @return Width of the widest line in pixels.
 */
int __cdecl text_MeasureWidthFull_55385E(struct text_font *font, unsigned char *str);

/**
 * @brief TEXT.MeasureWidth: pixel width of a marked-up string.
 * @param font Font, -1 = default list, NULL = built-in font.
 * @param str Marked-up string.
 * @param maxLen Maximum bytes to read; 0 returns 0.
 * @return Width in pixels, or -105 when @p str is NULL.
 * @details Markup: ^^ literal caret, ^fNN font switch, ^cNNN colour, ^rXXXXXXXX hex colour, ^l (no
 *          width), LF line break, TAB to the next tab stop, CR and 0xFE ignored. Without a font each
 *          glyph is 4 px.
 *
 * Original: Text.c
 */
int __cdecl text_MeasureWidth_553878(struct text_font *font, unsigned char *str, int maxLen);

/**
 * @brief TEXT.MeasureHeightFull: @ref text_MeasureHeight_553F04 with maxLen 100000.
 * @param font Font, -1 = default list, NULL = built-in font.
 * @param str Marked-up string.
 * @return Height in pixels.
 */
int __cdecl text_MeasureHeightFull_553EEA(struct text_font *font, unsigned char *str);

/**
 * @brief TEXT.MeasureHeight: pixel height of a marked-up string.
 * @param font Font, -1 = default list, NULL = built-in font.
 * @param str Marked-up string.
 * @param maxLen Maximum bytes to read; 0 returns 0.
 * @return Height in pixels, or -105 when @p str is NULL.
 * @details Each line contributes the tallest lineHeight of the fonts used on it plus 1. Without a font
 *          every line is 6 px.
 *
 * Original: Text.c
 */
int __cdecl text_MeasureHeight_553F04(struct text_font *font, unsigned char *str, int maxLen);

/**
 * @brief TEXT.DrawText: draws a marked-up string with alignment and word wrap.
 * @param font Font, -1 = default list, NULL = built-in font.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle, NULL = whole bitmap.
 * @param x Anchor x (left, centre or right edge per flags).
 * @param y Top y (centre with 0x40).
 * @param color Initial colour (changed by ^c / ^r).
 * @param blitMode Background colour for flag 0x10 / blit argument.
 * @param flags Layout flags, see above.
 * @param boundsRect Layout rectangle, NULL = whole bitmap.
 * @param str Marked-up string; NULL returns @p y.
 * @return y below the last line.
 * @details flags: 0x01 centre on x, 0x02 right-align on x, 0x04 word wrap to boundsRect->width (at most
 *          1500 lines), 0x40 centre vertically on y, 0x80 '^' is a glyph, 0x10 glyph background box.
 *          Without both 0x100 and 0x04 the wrapped block is clamped into boundsRect.
 */
int __cdecl text_DrawText_554350(struct text_font *font, struct insane_bitmap *dstBitmap,
                                 struct rect_xywh *clipRect, int x, int y, int color,
                                 int blitMode, int flags, struct rect_xywh *boundsRect, char *str);

/**
 * @brief TEXT.DrawTextf: vsprintf into @ref text_FormatBuffer_6CFA58, then DrawText.
 * @param font Font, -1 = default list.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle, NULL = whole bitmap.
 * @param x Anchor x.
 * @param y Top y.
 * @param color Initial colour.
 * @param blitMode Background colour / blit argument.
 * @param flags Layout flags (see @ref text_DrawText_554350).
 * @param boundsRect Layout rectangle, NULL = whole bitmap.
 * @param format printf format; NULL returns @p y.
 * @param ... Format arguments.
 * @return y below the last line.
 */
int __cdecl text_DrawTextf_5551CA(struct text_font *font, struct insane_bitmap *dstBitmap,
                                  struct rect_xywh *clipRect, int x, int y, int color,
                                  int blitMode, int flags, struct rect_xywh *boundsRect,
                                  char *format, ...);

/**
 * @brief TEXT.DrawChar: draws one glyph.
 * @param font Font, -1 = default list, NULL = built-in font.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle, NULL = whole bitmap.
 * @param x Pen x.
 * @param y Pen y.
 * @param color Glyph colour.
 * @param blitMode Background colour (flag 0x10, built-in font background).
 * @param flags See above.
 * @param charCode Character (frame index), signed.
 * @return Low byte of the last call's result; callers do not use it.
 * @details flags 0x01 centres the glyph on x, 0x02 right-aligns it, 0x10 fills the glyph box with @p
 *          blitMode first, 0x80 makes '^' a glyph for the call. Without a font the built-in glyph is
 *          drawn when it fits the clip rectangle.
 */
char __cdecl text_DrawChar_554FFD(struct text_font *font, struct insane_bitmap *dstBitmap,
                                  struct rect_xywh *clipRect, int x, int y, int color,
                                  int blitMode, char flags, char charCode);

/* ------------------------------------------------------------------ */
/*  Line renderer and DBCS                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Draws one line of marked-up text glyph by glyph.
 * @param font Font, NULL = built-in font.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle.
 * @param x Pen x.
 * @param y Pen y.
 * @param flags 0x10 = fill each glyph box with @p blitMode first.
 * @param defaultColor Colour used for ^c values >= 256.
 * @param blitMode Background colour / blit argument.
 * @param currentColor In/out current colour.
 * @param str Line text.
 * @param maxLen Maximum bytes to read.
 * @return Tallest lineHeight on the line + 1, or 6 without a font.
 * @details Each glyph is drawn through ANIMRES Render with a 10th argument, the address of its source
 *          byte, which the swe_link render hook reads. Without a font the line goes to @ref
 *          text_DrawLineNoFont_55587D.
 *
 * Original: Text.c
 */
int __cdecl text_DrawLine_555230(struct text_font *font, struct insane_bitmap *dstBitmap,
                                 struct rect_xywh *clipRect, int x, int y, char flags,
                                 int defaultColor, int blitMode, int *currentColor,
                                 unsigned char *str, int maxLen);

/**
 * @brief Tests whether a byte is a DBCS lead byte for the code page.
 * @param ch Byte to test.
 * @param mode 0 = Shift-JIS (0x80..0x9F, 0xE0..0xFC), 1 = Korean (0xB0..0xD0), 2 = Big5 (>= 0xA0).
 * @return Non-zero for a lead byte.
 */
int __cdecl text_IsLeadByte_556335(unsigned char ch, int mode);

/**
 * @brief Draws one DBCS glyph (16 pixels per row, one 16-bit mask per row).
 * @param fontData DBCS font data.
 * @param dbcsMode Code page for @ref text_LookupDBCSGlyph_5563F5.
 * @param dstBitmap Destination bitmap (8 bpp; width used as stride).
 * @param clipRect Clip rectangle, NULL = whole bitmap.
 * @param x Left x.
 * @param y Top y.
 * @param currentColor Glyph colour (low byte).
 * @param blitMode Background colour for flag 0x10.
 * @param flags 0x10 background, 0x20 shadow.
 * @param leadByte DBCS lead byte.
 * @param trailByte DBCS trail byte.
 * @details The glyph cell plus a 1-pixel margin must fit inside @p clipRect (or the bitmap). flags 0x10
 *          fills the cell with @p blitMode first; flags 0x20 draws a shadow (every set pixel also
 *          writes 0 to its right neighbour).
 *
 * Original: Text.c
 */
void __cdecl text_DrawDBCSChar_555E40(unsigned char *fontData, int dbcsMode,
                                      struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                      int x, int y, int *currentColor, short blitMode, char flags,
                                      unsigned char leadByte, unsigned char trailByte);

/* ------------------------------------------------------------------ */
/*  Module lifecycle                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief LECMODULE Init: caches share/param, registers LECMODULE + TEXT, DBCS off.
 * @param share LecShare service registry.
 * @param param Module parameter (fallback config for GetService).
 * @return Always 0.
 *
 * Original: Text.c
 */
int __cdecl text_InitTextModule_5532F0(struct lec_share *share, void *param);

/**
 * @brief Parses key/value pairs; key 1 = DBCS mode (int) + font path (char*), 0 ends.
 * @param key First key.
 * @param ... Values and further keys.
 * @return 0, or -1 on an unknown key.
 */
int __cdecl text_ParseConfig_55334C(int key, ...);

/**
 * @brief LECMODULE Shutdown: unregisters TEXT and LECMODULE.
 * @return Result of the last UnregisterService call.
 */
int __cdecl text_Shutdown_5533C6(void);

/**
 * @brief LECMODULE Startup: acquires ANIMRES / MEMORY / RESOURCE, loads the DBCS font.
 * @return 0 on success, -1 if a service is unavailable, else the LoadDBCSFont error.
 */
int __cdecl text_Startup_5533EC(void);

/**
 * @brief LECMODULE Cleanup: releases the services and unloads the DBCS font.
 */
void __cdecl text_Cleanup_5534CB(void);

/**
 * @brief Loads the DBCS (double-byte) bitmap font through the RESOURCE service.
 * @param fontPath DBCS font resource name.
 * @param dbcsMode 0 = Shift-JIS, 1 = Korean, 2 = Big5, < 0 = off.
 * @param fontDataPtr In/out font data slot.
 * @param outWidth Receives the cell width.
 * @param outHeight Receives the cell height.
 * @param resourceService RESOURCE service (cached in text_ResourceService2_6CFC68).
 * @return 0 or the Load error.
 * @details Returns 0 at once when @p fontPath is NULL / empty or @p dbcsMode < 0. Otherwise frees a
 *          previous font, loads the new one and sets the cell size: mode 0 16x16, mode 1 width =
 *          data[2] + 1, height = data[3], mode 2 17x15; the size is also copied into
 *          text_DBCSGlyphWidth/Height.
 *
 * Original: Text.c
 */
int __cdecl text_LoadDBCSFont_555D50(char *fontPath, int dbcsMode, void **fontDataPtr,
                                     int *outWidth, int *outHeight,
                                     struct insane_resource_vtable *resourceService);

/**
 * @brief Frees the DBCS font data through text_ResourceService2_6CFC68.
 * @param fontDataPtr Font data slot; nothing happens when *fontDataPtr is NULL.
 *
 * Original: Text.c
 */
void __cdecl text_UnloadDBCSFont_555E23(void **fontDataPtr);

#ifdef __cplusplus
}
#endif
