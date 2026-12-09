#pragma once

/**
 * @file virtherc.h
 * @brief VirtHerc: a virtual Hercules-style text console (VIRTHERC=insane).
 *
 * The console is an 8-bit bitmap of (80 + 2) x 25 characters that debug
 * writers print into (dirty-rect dump, script debugger). In the original it is
 * shown by the editor debug panel, which this build omits. The module
 * registers @c LECMODULE=insane_virtherc (lifecycle) and @c VIRTHERC=insane
 * (the 9-slot @c virtherc_vtable from insane/services.h).
 *
 * Namespace prefix: virtherc_
 * Original source: INSANE VirtHerc module (no source path string in the
 * binary; LECMODULE=insane_virtherc).
 */

#include <lecshare/types.h>      /* struct lec_share, lec_module_vtable */

#ifdef __cplusplus
extern "C" {
#endif

struct insane_bitmap;
struct insane_bitmap_vtable;
struct memory_buffers_vtable;
struct virtherc_vtable;

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

/** @brief Lifecycle vtable registered as @c LECMODULE=insane_virtherc (0x6458E8). */
extern struct lec_module_vtable virtherc_ModuleVtable_6458E8;

/** @brief Console service vtable registered as @c VIRTHERC=insane (0x6458F8). */
extern struct virtherc_vtable virtherc_Vtable_6458F8;

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

extern struct memory_buffers_vtable *virtherc_MemoryService_703100; /**< MEMORY.workspace service */
extern struct insane_bitmap_vtable  *virtherc_BitmapService_703104; /**< BITMAP.storage service */
extern struct lec_share             *virtherc_Share_703108;         /**< module share */
extern int                           virtherc_Width_70310C;         /**< console columns (80) */
extern int                           virtherc_Height_703110;        /**< console rows (25) */
extern struct insane_bitmap         *virtherc_Bitmap_703118;        /**< character bitmap */
extern unsigned int                  virtherc_CursorX_70311C;       /**< cursor column */
extern unsigned int                  virtherc_CursorY_703120;       /**< cursor row */
extern char                          virtherc_PrintBuffer_703124[1000]; /**< Printf scratch */
extern void                         *virtherc_Config_70350C;        /**< module config handle */

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module init: registers LECMODULE=insane_virtherc and VIRTHERC=insane, sets the console size to
 *        80 x 25.
 * @param share Module share (service registry).
 * @param param Module config handle, passed back to GetService in Startup.
 * @return Always 0.
 */
int __cdecl virtherc_InitVirthercModule_5B87D0(struct lec_share *share, void *param);

/**
 * @brief Module shutdown: unregisters VIRTHERC=insane and LECMODULE=insane_virtherc.
 * @return Result of the last UnregisterService call.
 */
int __cdecl virtherc_Shutdown_5B8825(void);

/**
 * @brief Module startup: acquires MEMORY.workspace and BITMAP.storage and creates the character bitmap.
 * @return Create result (0 on success), -1 when a service is missing.
 *
 * Quirk: when MEMORY.workspace is missing, the BITMAP.storage service that was already acquired is not
 *        released (Cleanup releases both anyway).
 */
int __cdecl virtherc_Startup_5B884B(void);

/**
 * @brief Module cleanup: frees the character bitmap and releases both services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl virtherc_Cleanup_5B8963(void);

/* ------------------------------------------------------------------ */
/*  VIRTHERC service slots.                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Slot 0: moves the cursor, clamped to (width - 3, height - 3) = (79, 22).
 * @param x Column.
 * @param y Row.
 *
 * Quirk: the upper clamp is an unsigned compare, so a negative @p x / @p y clamps to the maximum (79 /
 *        22) and the following "< 0 -> 0" select can never pick 0. Column 79 is the last column
 *        PrintNoWrap writes; rows 23 and 24 are reachable only through AdvanceCursor.
 */
void __cdecl virtherc_SetCursor_5B89A6(int x, int y);

/**
 * @brief Slot 1: returns the cursor position through the non-NULL OUT pointers.
 * @param outX OUT column (NULL to skip).
 * @param outY OUT row (NULL to skip).
 * @return 0.
 */
int __cdecl virtherc_GetCursor_5B8A24(int *outX, int *outY);

/**
 * @brief Slot 2: stores a character at the cursor and advances it with AdvanceCursor(0, 1) (wrapping
 *        and scrolling).
 * @param ch Character.
 * @return 0.
 */
int __cdecl virtherc_PutChar_5B8A4A(char ch);

/**
 * @brief Slot 3: printf to the console with wrapping and scrolling.
 * @param format printf format.
 * @return Length of the formatted text.
 * @details Formats into virtherc_PrintBuffer_703124, then per character: '\n' -> AdvanceCursor(1, 1)
 *          (start of the next line, scrolling at the bottom); anything else is stored at the cursor
 *          followed by AdvanceCursor(0, 1) (wrap at column 80). No other control character is
 *          interpreted.
 */
int __cdecl virtherc_Printf_5B8A7E(char *format, ...);

/**
 * @brief Slot 4: printf to the console without wrapping.
 * @param format printf format.
 * @return Not meaningful (callers ignore it).
 * @details Formats into virtherc_PrintBuffer_703124, then per character: '\n' -> AdvanceCursor(1, 0)
 *          (start of the next line, scrolling at the bottom); anything else is stored at the cursor,
 *          and when the cursor column is then >= width - 3 (79, unsigned compare) the function returns
 *          at once, else AdvanceCursor(0, 0) moves one column right.
 */
int __cdecl virtherc_PrintNoWrap_5B8B28(char *format, ...);

/**
 * @brief Slot 5: fills a character rectangle: bitmap_FillRect_530830(bm, NULL, x, y, width, height,
 *        fill).
 * @param x Left column.
 * @param y Top row.
 * @param width Columns.
 * @param height Rows.
 * @param fillChar Character, sign-extended to the fill colour.
 * @return bitmap_FillRect_530830 result (not meaningful).
 * @details The fill character is sign-extended to the 32-bit colour argument (a char >= 0x80 becomes
 *          0xFFFFFFxx); for the PAL8 console only its low byte is written. The rectangle is clipped to
 *          the whole 82 x 25 bitmap, so it can overwrite the row NULs at column 80 and the spare column
 *          81.
 */
int __cdecl virtherc_DrawBox_5B8BE8(int x, int y, int width, int height, char fillChar);

/**
 * @brief Slot 6: console height in rows.
 */
int __cdecl virtherc_GetHeight_5B8C13(void);

/**
 * @brief Slot 7: usable console width in columns.
 */
int __cdecl virtherc_GetWidth_5B8C20(void);

/**
 * @brief Slot 8: pointer to the characters of one row (pixels + row * stride, no range check).
 * @param row Row index.
 * @return Row pointer.
 * @details Each row is a NUL-terminated string of 80 characters (see Startup), unless a DrawBox wider
 *          than 80 columns overwrote the NUL.
 */
void *__cdecl virtherc_GetRowPtr_5B8C30(int row);

/* ------------------------------------------------------------------ */
/*  Cursor helper shared by PutChar / Printf / PrintNoWrap.            */
/* ------------------------------------------------------------------ */

/**
 * @brief Moves the cursor one column (newLine == 0) or to the start of the next line, wrapping at
 *        column 80 when @p autoWrap is set and scrolling the console one row up below row 24.
 * @param newLine Non-zero: go to the start of the next line.
 * @param autoWrap Non-zero: wrap to the next line at the right edge.
 */
void __cdecl virtherc_AdvanceCursor_5B8C4B(int newLine, int autoWrap);

#ifdef __cplusplus
}
#endif
