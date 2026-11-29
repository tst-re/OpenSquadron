/**
 * @file swe_splash.c
 * @brief SWE centered splash / "loading" message panel.
 *
 * Faithful 1:1 ports of:
 *   - swe_DrawSplashText_50777C  -- the panel paint callback.
 *   - swe_ShowSplashMessage_507878 -- create + show a centered message panel.
 *   - swe_HideSplashMessage_5079EE -- destroy a splash panel + free its bitmap.
 *
 * Used by the bundle disk-swap retry loop (game_ShowDiskSwapPrompt_5036F0):
 * when a bundle volume cannot be opened the game shows "please insert disk"
 * via swe_ShowSplashMessage, waits for a key, then hides it.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\swe.c
 *
 * The insane_Gui CreatePanel / InvalidateRect / RepaintRect / DestroyWindow
 * and insane_Bitmap Create / Free vtable slots in insane/services.h are
 * decompiler narrowings of the real call shapes; they are dispatched through
 * local function-pointer casts to the binary's signatures (same pattern as
 * swe_loop.c's swe_ToggleScriptsPanel).
 */

#include <stdarg.h>
#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* vsprintf */

#include "swe/splash.h"         /* own prototypes */
#include "swe/loop.h"           /* swe_FileLoadBusy_6AE958 */
#include "insane/services.h"    /* insane_Video/Text/Bitmap/Gui_* */
#include "insane/bitmap.h"      /* struct insane_bitmap, bitmap_FillRect/DrawRect */
#include "gui/gui.h"            /* struct gui_window, struct gui_color_scheme */

/* ------------------------------------------------------------------ */
/*  Module-private data (binary .data / .bss).                         */
/* ------------------------------------------------------------------ */

/* Formatted splash message scratch (binary char[200] @ 0x6AE438). */
char swe_SplashTextBuffer_6AE438[200];

/* Empty title string of the splash panel (BSS, 0x6B0508). */
static char swe_SplashPanelTitle_6B0508[4];

/* ------------------------------------------------------------------ */
/*  swe_DrawSplashText_50777C -- panel paint callback.                 */
/* ------------------------------------------------------------------ */

int __cdecl swe_DrawSplashText_50777C(struct gui_window *window, int msg, int submsg,
                                      int callbackData, char *clipRect,
                                      int flags, int param1, int param2)
{
    char *text = (char *)(intptr_t)callbackData;
    int v6;
    struct insane_bitmap *bitmap;
    int v8;

    (void)submsg;
    (void)clipRect;
    (void)flags;
    (void)param1;
    (void)param2;
    if ( !msg )
    {
        bitmap = window->rootBitmap;
        bitmap_FillRect_530830(bitmap,
            &window->local,
            window->local.x,
            window->local.y,
            window->local.width,
            window->local.height,
            0xFF000000u);   /* opaque black (ARGB) */
        bitmap_DrawRect_531F90(bitmap,
            &window->local,
            window->local.x,
            window->local.y,
            window->local.width,
            window->local.height,
            -8355712);
        v6 = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)text);
        v8 = insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1, (unsigned char *)text);
        insane_Text_70862C->DrawText_554350(
            (struct text_font *)-1,
            bitmap,
            0,
            (bitmap->width >> 1) - v8 / 2,
            (bitmap->height >> 1) - v6 / 2,
            -1,
            0,
            0,
            0,
            text);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  swe_ShowSplashMessage_507878 -- create + show.                     */
/* ------------------------------------------------------------------ */

struct gui_window *swe_ShowSplashMessage_507878(char *format, ...)
{
    int v2;
    int v3;
    int v4;
    int v5;
    struct insane_bitmap *v6;
    struct gui_window *v7;
    struct insane_bitmap *v8;
    int v9;
    va_list va;

    va_start(va, format);
    ++swe_FileLoadBusy_6AE958;
    v6 = insane_Video_70861C->GetInfo_4E7B9F();
    vsprintf(swe_SplashTextBuffer_6AE438, format, va);
    va_end(va);
    v4 = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)swe_SplashTextBuffer_6AE438);
    v5 = insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1, (unsigned char *)swe_SplashTextBuffer_6AE438);
    if ( v5 + 50 >= 200 )
        v3 = v5 + 50;
    else
        v3 = 200;
    v9 = v3;
    if ( v4 + 50 >= 75 )
        v2 = v4 + 50;
    else
        v2 = 75;
    if ( !((int(__cdecl *)(struct insane_bitmap **, int, int, int))
               insane_Bitmap_70860C->Create_50D2C7)(&v8, v9, v2, 3) )
    {
        if ( !insane_Gui_708640->CreatePanel_565C70(
                &v7,
                1,
                0,
                (v6->width >> 1) - v9 / 2,
                (v6->height >> 1) - v2 / 2,
                v9,
                v2,
                &swe_DrawSplashText_50777C,
                (int)(intptr_t)swe_SplashTextBuffer_6AE438,
                32,
                0,
                v8,
                swe_SplashPanelTitle_6B0508) )
        {
            insane_Gui_708640->InvalidateRect_566EE7(v7, 0, 0);
            insane_Gui_708640->RepaintRect_567119(v7, 0, 0);
            return v7;
        }
        ((int(__cdecl *)(struct insane_bitmap **))insane_Bitmap_70860C->Free_50DAE8)(&v8);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  swe_HideSplashMessage_5079EE -- destroy + free.                    */
/* ------------------------------------------------------------------ */

int __cdecl swe_HideSplashMessage_5079EE(struct gui_window *panel)
{
    struct insane_bitmap *rootBitmap;

    if ( panel )
    {
        rootBitmap = panel->rootBitmap;
        insane_Gui_708640->DestroyWindow_566ABD(&panel);
        ((int(__cdecl *)(struct insane_bitmap **))
             insane_Bitmap_70860C->Free_50DAE8)(&rootBitmap);
        insane_Gui_708640->RepaintRect_567119(0, 0, 0);
        --swe_FileLoadBusy_6AE958;
    }
    return 0;
}
