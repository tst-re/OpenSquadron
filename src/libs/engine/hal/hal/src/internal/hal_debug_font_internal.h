#pragma once

/**
 * @file hal_debug_font_internal.h
 * @brief Private debug-text queue and font-texture state.
 *
 * The queue is hal_DebugGlyphs_73A7A0: 2048 records of 6 bytes
 * { int16 x, int16 y, char ch, pad }, 0x3000 B, ending at
 * hal_DebugTextCount_73D7A0.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief One queued debug character (6 B). Original: hal_debug_glyph. */
struct hal_debug_glyph {
    int16_t x;       /**< +0x00: screen x. */
    int16_t y;       /**< +0x02: screen y. */
    char    ch;      /**< +0x04: character as queued. */
    char    _pad05;  /**< +0x05. */
};
_Static_assert(sizeof(struct hal_debug_glyph) == 6, "hal_debug_glyph must be 6 bytes");
_Static_assert(offsetof(struct hal_debug_glyph, x) == 0x00, "hal_debug_glyph.x");
_Static_assert(offsetof(struct hal_debug_glyph, y) == 0x02, "hal_debug_glyph.y");
_Static_assert(offsetof(struct hal_debug_glyph, ch) == 0x04, "hal_debug_glyph.ch");

/** @brief Queue capacity in records. */
enum { HAL_DEBUG_TEXT_CAPACITY = 2048 };

extern struct hal_debug_glyph hal_DebugGlyphs_73A7A0[HAL_DEBUG_TEXT_CAPACITY];

/* ------------------------------------------------------------------ */
/*  Debug font state (owned by hal_debug_font.c)                       */
/* ------------------------------------------------------------------ */

extern int16_t  hal_DebugTextCount_73D7A0;
extern uint16_t hal_DebugFontMaterial_73D7A2;
extern char     hal_DebugFontReady_73D7A4;
extern uint16_t hal_DebugFontTexWidth_73D7AA;
extern uint16_t hal_DebugFontTexHeight_73D7AC;

/* hal_DebugCursorX/Y live in hal_command_buckets.c. */
extern int16_t  hal_DebugCursorX_73D7A6;
extern int16_t  hal_DebugCursorY_73D7A8;

/** Read-only 21-chars-per-row glyph string (0x63B198). */
extern const char hal_DebugFontCharMap_63B198[];

#ifdef __cplusplus
}
#endif
