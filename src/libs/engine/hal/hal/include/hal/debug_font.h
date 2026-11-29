#pragma once

/**
 * @file debug_font.h
 * @brief HAL built-in 8x7 debug font + pending text flush.
 *
 * The debug font is loaded from the game's @c dbg_data resource package
 * (@c dbg_font sub-resource) into the material catalog at
 * @c hal_DebugFontMaterial_73D7A2. The overlay pipeline calls
 * @ref hal_FlushDebugText_56F2D0 once per frame to emit textured
 * overlay quads (one per pending char) via the command buffer.
 *
 * Glyph layout: 21 chars per row in a 8x7-per-glyph texture. The
 * character map is at @c hal_DebugFontCharMap_63B198 in the binary
 * (read-only @c .rdata).
 *
 * Original source file: hal.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Load the @c dbg_font resource, upload it as a texture, and allocate the @c dbg_fontmat
 *        material slot.
 * @param threadId Thread id forwarded to @c gsys_LoadResource / @c gsys_GetData / @c
 *       gsys_UnloadResource.
 * @details Pipeline: 1. @c gsys_RegisterResource("dbg_data") 2. @c gsys_GetResourceLength("dbg_font")
 *          3. @c gsys_Malloc(size) + @c gsys_LoadResource + @c gsys_GetData 4. Parse blob header for
 *          format / width / height / palette / pixels 5. @ref hal_CreateMaterial_5698B0 to allocate the
 *          font material 6. @c gsys_free + @c gsys_UnregisterResource
 */
void __fastcall hal_InitDebugFont_56F650(int threadId);

/**
 * @brief Flush the pending debug-text buffer as overlay quads.
 * @param cmdPtr Current command-buffer write cursor.
 * @return New write cursor (advanced past the emitted records).
 * @details For each of @c hal_DebugTextCount_73D7A0 pending chars, looks up the glyph in @c
 *          hal_DebugFontCharMap_63B198 (case-folding lower -> upper) and emits one opcode-0x40 overlay
 *          record carrying the UV rectangle that covers that 8x7 glyph in the font texture. Always
 *          resets the debug cursor to (16, 16) and the pending count to 0 on exit, even when the buffer
 *          is empty.
 */
void *__fastcall hal_FlushDebugText_56F2D0(void *cmdPtr);

/**
 * @brief Append one debug character (position + glyph) to the queue.
 * @param x Pixel x coordinate.
 * @param y Pixel y coordinate.
 * @param ch ASCII character (upper-cased at flush time).
 * @details Capped at 2048 entries. Drops the char if the font is not ready or the queue is full.
 */
void __fastcall hal_AppendDebugChar_56F570(int16_t x, int16_t y, char ch);

/**
 * @brief Queue a debug-text string into the pending overlay buffer.
 * @param str NUL-terminated string to enqueue.
 * @return The terminating NUL of @p str (always 0).
 * @details Appends @p str at the running debug cursor; emitted by @ref hal_FlushDebugText_56F2D0 on the
 *          next frame flush.
 */
char __fastcall hal_DrawDebugString_56F5C0(const char *str);

#ifdef __cplusplus
}
#endif
