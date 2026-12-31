/**
 * @file game_script_builtins.c
 * @brief FCode builtins of the game.c object file 0x5036F0..0x503E73: the
 *        bundle disk-swap prompt, script Sleep / Delay / GetTicks / Priority,
 *        animation playback with its frame and blocky16 blit callbacks,
 *        keyboard query, registry access, rectangle / box / line drawing and
 *        formatted text.
 *
 * Table flags 1 rows receive &thread->tickContext (script_thread + 0x5480)
 * as a leading argument: the timing builtins index it as int words
 * ([2] yieldFlag +0x5488, [3] low half tickGroupId +0x548C, [7]
 * delayStartTicks +0x549C, [8] repeatCall +0x54A0), the drawing builtins
 * read it as a script_gfx_context ** (target bitmap, clip rectangle).
 *
 * Timer counts run at 1193180 per second; 11931 counts = 1/100 s.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\game.c
 */

#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* sprintf */
#include <stdlib.h>     /* exit */
#include <string.h>     /* strlen, strcpy */

#include "game/script_builtins.h"
#include "game/module_table.h"      /* game_ShowDiskSwapPrompt_5036F0 */
#include "game/state.h"             /* game_DiskSwapMessage_619860, game_AnimPosX/Y */
#include "insane/bitmap.h"
#include "insane/services.h"
#include "polyglot/polyglot.h"      /* struct polyglot_vtable */
#include "swe/splash.h"             /* swe_ShowSplashMessage_507878, swe_HideSplashMessage_5079EE */
#include "input/device.h"           /* input_PollAll_586180 */
#include "rogue/input.h"            /* rogueKeyboard_Update_4E89C5 */

#include "internal/game_disk_prompt.h"
#include "internal/game_helper_decls.h"

extern void d3d_PresentWindowed_dev(void); /* d3d/init.h */

int __cdecl game_ShowDiskSwapPrompt_5036F0(int diskIndex, int attempt)
{
    char *promptText;
    int key;
    struct gui_window *panel;
    char text[sizeof(swe_SplashTextBuffer_6AE438)];

    (void)attempt;
    while (insane_Keyboard_70864C->GetKey_4E8CFA(1))
        ;
    promptText = (char *)insane_Polyglot_708648->GetString_5511FD(NULL, game_DiskSwapMessage_619860);

    /* Guard: the prompt text, which a mod can replace, is not used as a format, and it is cut to the buffer of the
     * panel. */
    game_FormatDiskPrompt(text, sizeof(text), promptText, diskIndex + 1);
    panel = swe_ShowSplashMessage_507878("%s", text);

    do {
        /* Port change: in a window the panel is on the back surface until it is presented. Does nothing in full
         * screen. */
        d3d_PresentWindowed_dev();
        input_PollAll_586180();
        rogueKeyboard_Update_4E89C5();
        key = insane_Keyboard_70864C->GetKey_4E8CFA(1);
    } while (!key);
    swe_HideSplashMessage_5079EE(panel);
    if (key == 27)
        exit(0);                                                     /* key 27 = ESC */
    return 0;
}

int __cdecl game_SetDiskSwapMessage_50376F(char *message)
{
    if (message && strlen(message) < 0xC8)
        strcpy(game_DiskSwapMessage_619860, message);
    return 0;
}

int __cdecl game_ScriptSleep_5037A0(int *threadTail)
{
    threadTail[2] = 1;      /* script_thread.yieldFlag (+0x5488): end this thread's step after the call */
    return 0;
}

int __cdecl game_ScriptDelay_5037B1(int *threadTail, int delayHundredths)
{
    int savedCursorFrame;
    int nowTicks;

    nowTicks = insane_Timer_708608->GetTicks_552D58();
    if (delayHundredths >= 0) {
        if (threadTail[7]) {
            if (nowTicks < threadTail[7] || nowTicks >= 11931 * delayHundredths + threadTail[7]) {
                threadTail[7] = 0;      /* outside [start, start + 11931 * delay): done, the script continues */
            } else {
                threadTail[2] = 1;
                threadTail[8] = 1;
            }
        } else {
            threadTail[7] = nowTicks;   /* delayStartTicks (+0x549C; 0 = not started) */
            threadTail[2] = 1;
            threadTail[8] = 1;          /* repeatCall (+0x54A0): the interpreter runs Delay again on the next step */
        }
    } else {
        savedCursorFrame = swe_SetCursorFrame_507178(2);            /* cursor animation frame 2 = busy cursor */
        insane_Timer_708608->WaitTicks_552D28(-11931 * delayHundredths);
        swe_SetCursorFrame_507178(savedCursorFrame);
    }
    return 0;
}

int __cdecl game_ScriptGetTicks_50386A(void)
{
    return insane_Timer_708608->GetTicks_552D58() / 11931;
}

int __cdecl game_ScriptPriority_503888(int *threadTail, short tickGroup)
{
    *((short *)threadTail + 6) = tickGroup;     /* script_thread.tickGroupId (+0x548C) */
    return 0;
}

int __cdecl game_AnimPlay_50389A(const char *basePath, const char *fileName, int fps,
                                 int x, int y, int width, int height, int loopCount)
{
    int playLoops;
    struct insane_bitmap *screenInfo;
    char path[200];
    int playResult;

    sprintf(path, "%s%s", basePath, fileName);
    insane_Mouse_708634->Hide_4E9D62();
    game_AnimPosX_6A6AC0 = x;
    game_AnimPosY_6A6AC4 = y;
    blocky16_Configure_52C5E1(1, &game_AnimBlockyCallback_503A34, 0);
    if (loopCount >= 0)
        playLoops = loopCount;
    else
        playLoops = -loopCount;
    /* The callback returns int (0); Play calls it through the void-returning
       animplay_frame_callback type and discards the result. */
    playResult = insane_AnimPlay_708610->Play_509F06(
                     path, fps, 16397, x, y, width, height, -1, 0,
                     (animplay_frame_callback)&game_AnimFrameCallback_5039A9,
                     playLoops, 1000000, 1000000);
    blocky16_Configure_52C5E1(1, NULL, 0);      /* remove the blit callback */
    insane_Mouse_708634->RestoreVisible_4E9DC1();
    if (loopCount >= 0) {
        screenInfo = insane_Video_70861C->GetInfo_4E7B9F();
        if (screenInfo)
            dirtyrect_AddRect_50306E(0, 0, screenInfo->width, screenInfo->height);
    }
    return playResult;
}

/** @brief AnimPlay per-frame callback used by game_AnimPlay_50389A: ESC aborts the animation, SPACE
 *  pauses it until the next key. */
int __cdecl game_AnimFrameCallback_5039A9(struct animplay_handle *animHandle,
                                          struct insane_bitmap *renderBitmap,
                                          hal_color_rgba *palette, int frameFlags, int paletteFlags)
{
    int key;

    (void)renderBitmap;
    (void)palette;
    (void)frameFlags;
    (void)paletteFlags;
    key = insane_Keyboard_70864C->GetKey_4E8CFA(1);
    if (key == 27)
        insane_AnimPlay_708610->ResetAndAbort_50D0D7(animHandle);  /* ESC: Play stops after this callback */
    if (key == 32) {
        while (insane_Keyboard_70864C->GetKey_4E8CFA(1))
            insane_Timer_708608->WaitTicks_552D28(39772);
        while (!insane_Keyboard_70864C->GetKey_4E8CFA(1))
            insane_Timer_708608->WaitTicks_552D28(39772);
        insane_AnimPlay_708610->ResetSync_50A578(animHandle);      /* pause ended: timing restarts from now */
    }
    return 0;
}

/** @brief blocky16 blit callback used by game_AnimPlay_50389A: blits the decoded frame to the screen at
 *  the stored animation position. */
int __cdecl game_AnimBlockyCallback_503A34(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                           int x, int y, struct insane_bitmap *frameBitmap,
                                           unsigned short *palette, int *convTable)
{
    (void)dstBitmap;
    (void)x;
    (void)y;
    (void)palette;
    (void)convTable;
    /* position from game_AnimPlay_50389A, not the decoder x/y */
    insane_Video_70861C->Blit_4E7BA9(frameBitmap, game_AnimPosX_6A6AC0, game_AnimPosY_6A6AC4, clipRect);
    return 0;
}

int __cdecl game_AnimSetRate_503A5D(void)
{
    return 0;
}

int __cdecl game_KeyboardQuery_503A64(int scanCode)
{
    return insane_Keyboard_70864C->IsKeyDown_4E8DA6((short)scanCode);
}

int __cdecl game_RegistrySetEntry_503A79(char *software, char *company, char *product, char *version)
{
    return (int)(intptr_t)insane_Registry_708628->Open_552581(software, company, product, version);
}

int __cdecl game_RegistryWriteValue_503A99(const char *name, int value)
{
    return insane_Registry_708628->SetInt_552873(name, value);
}

int __cdecl game_RegistryReadValue_503AB2(const char *name)
{
    return insane_Registry_708628->GetInt_552895(name);
}

int __cdecl game_RegistryWriteData_503AC7(const char *name, unsigned char *data, unsigned long size)
{
    return insane_Registry_708628->SetValue_5525CA(name, data, size);
}

int __cdecl game_RegistryReadData_503AE3(const char *name, unsigned char *buffer, int maxSize)
{
    return insane_Registry_708628->GetValue_552720(name, buffer, maxSize);
}

int __cdecl game_RegistryWriteString_503AFF(const char *name, char *value)
{
    return insane_Registry_708628->SetString_55284E(name, value);
}

int __cdecl game_DrawRect_503B18(struct script_gfx_context **scriptCtx,
                                 int x, int y, int width, int height, int color)
{
    dirtyrect_AddRect_50306E(x, y, width, height);
    bitmap_DrawRect_531F90((*scriptCtx)->bitmap, (*scriptCtx)->clipRect, x, y, width, height, color);
    return 0;
}

int __cdecl game_DrawRectAlpha_503B64(struct script_gfx_context **scriptCtx,
                                      int x, int y, int width, int height, int color, int alpha)
{
    dirtyrect_AddRect_50306E(x, y, width, height);
    bitmap_AlphaFillRect_532030((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                                x, y, width, 1, color, alpha);
    bitmap_AlphaFillRect_532030((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                                x, y + height - 1, width, 1, color, alpha);
    bitmap_AlphaFillRect_532030((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                                x, y + 1, 1, height - 2, color, alpha);
    bitmap_AlphaFillRect_532030((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                                x + width - 1, y + 1, 1, height - 2, color, alpha);
    /* opaque outline over the alpha-blended edges (same pixels) */
    bitmap_DrawRect_531F90((*scriptCtx)->bitmap, (*scriptCtx)->clipRect, x, y, width, height, color);
    return 0;
}

int __cdecl game_DrawBox_503C86(struct script_gfx_context **scriptCtx,
                                int x, int y, int width, int height, int color)
{
    dirtyrect_AddRect_50306E(x, y, width, height);
    bitmap_FillRect_530830((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                           x, y, width, height, (unsigned int)color);
    return 0;
}

int __cdecl game_DrawBoxAlpha_503CD2(struct script_gfx_context **scriptCtx,
                                     int x, int y, int width, int height, int color, int alpha)
{
    dirtyrect_AddRect_50306E(x, y, width, height);
    bitmap_AlphaFillRect_532030((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                                x, y, width, height, color, alpha);
    return 0;
}

int __cdecl game_DrawLine_503D22(struct script_gfx_context **scriptCtx,
                                 int x1, int y1, int x2, int y2, int color)
{
    int yMin;
    int dx;
    int dy;

    if (y1 - y2 >= 0)
        dy = y1 - y2;
    else
        dy = y2 - y1;
    if (x1 - x2 >= 0)
        dx = x1 - x2;
    else
        dx = x2 - x1;
    if (y1 >= y2)
        yMin = y2;
    else
        yMin = y1;
    if (x1 >= x2)
        dirtyrect_AddRect_50306E(x2, yMin, dx + 1, dy + 1);
    else
        dirtyrect_AddRect_50306E(x1, yMin, dx + 1, dy + 1);
    bitmap_DrawLine_5309E0((*scriptCtx)->bitmap, (*scriptCtx)->clipRect,
                           x1, y1, x2, y2, (unsigned int)color);
    return 0;
}

int __cdecl game_XYPrintTres_503DE5(void)
{
    return -1;
}

int __cdecl game_XYPrintf_503DED(struct script_gfx_context **scriptCtx, int x, int y,
                                 int color, int blitMode, int flags, char *format,
                                 int arg1, int arg2, int arg3, int arg4, int arg5, int arg6)
{
    int textHeight;

    textHeight = insane_Text_70862C->DrawTextf_5551CA(
                     (struct text_font *)-1,
                     (*scriptCtx)->bitmap,
                     (*scriptCtx)->clipRect,
                     x, y, color, blitMode, flags,
                     (*scriptCtx)->clipRect,
                     format,
                     arg1, arg2, arg3, arg4, arg5, arg6)
                 - y
                 + 1;
    /* full bitmap width, rows y .. returned y; not clipped */
    dirtyrect_AddRect_50306E(0, y, (*scriptCtx)->bitmap->width, textHeight);
    return 0;
}
