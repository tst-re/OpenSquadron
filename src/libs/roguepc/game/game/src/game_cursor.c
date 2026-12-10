/**
 * @file game_cursor.c
 * @brief SWE cursor frame: swe_SetCursorFrame_507178.
 *
 * Called from swe.lib (swe_editor_input.c / swe_view.c / swe_set.c), slnk.lib
 * (slnk_indexfile.c) and game.lib (game_roguepc.c), so it lives in its own translation unit,
 * separate from game_menu_app.c: a consumer that needs swe_SetCursorFrame
 * links only this object.
 *
 * Original source file: Fett\source\Gui.c.
 */

#include <stdint.h>     /* intptr_t, uint32_t */

#include "game/menu_app.h"      /* own prototype */
#include "game/m12_5c_state.h"  /* cursor-anim globals */
#include "insane/services.h"
#include "insane/bitmap.h"      /* bitmap_Fill_52EDE0, struct rect_xywh */

/* ================================================================== */
/*  swe_SetCursorFrame_507178                                           */
/* ================================================================== */

int swe_SetCursorFrame_507178(int frameIndex)
{
    struct rect_xywh cursorRect;
    int              previousFrame;
    uint32_t         fillColor;

    previousFrame = game_CursorFrame_6AE698;
    if (!game_AnimResHandle_6AE694)
        return 0;
    if (!game_CursorBitmap_6AE690)
        return 0;
    if (frameIndex != game_CursorFrame_6AE698) {
        if (frameIndex >= 0)
            game_CursorFrame_6AE698 = frameIndex;
        fillColor = game_CursorBitmap_6AE690->colorModel != 0 ? 0xFFFFFFFFu : 0u;
        fillColor = (fillColor & 0xFFFFFF00u) | (fillColor & 0x01u);
        fillColor += 0xFFu;
        bitmap_Fill_52EDE0(game_CursorBitmap_6AE690, fillColor);
        cursorRect.y = 0;
        cursorRect.x = cursorRect.y;
        cursorRect.width  = insane_AnimRes_708664->GetFrameWidth(
                                (void *)(intptr_t)game_AnimResHandle_6AE694, game_CursorFrame_6AE698);
        cursorRect.height = insane_AnimRes_708664->GetFrameHeight(
                                (void *)(intptr_t)game_AnimResHandle_6AE694, game_CursorFrame_6AE698);
        if ((unsigned int)cursorRect.width > (unsigned int)game_CursorBitmap_6AE690->width)
            cursorRect.width = game_CursorBitmap_6AE690->width;
        if ((unsigned int)cursorRect.height > (unsigned int)game_CursorBitmap_6AE690->height)
            cursorRect.height = game_CursorBitmap_6AE690->height;
        /* 10 arguments; the trailing srcCharPtr is 0 (read only by the swe_link hook). */
        insane_AnimRes_708664->Render(
            (void *)(intptr_t)game_AnimResHandle_6AE694,
            game_CursorBitmap_6AE690,
            0,
            0,
            0,
            (unsigned int)-1,
            0,
            game_CursorFrame_6AE698,
            1,
            0);
        /* The mouse slot is typed int for its rect parameter (rogueMouse_vtable in
           insane/services.h); the original passes &cursorRect. */
        insane_Mouse_708634->SetCursorBitmap_4E9BCC(
            game_CursorBitmap_6AE690, (int)(intptr_t)&cursorRect,
            cursorRect.width / 2, cursorRect.height / 2);
    }
    return previousFrame;
}
