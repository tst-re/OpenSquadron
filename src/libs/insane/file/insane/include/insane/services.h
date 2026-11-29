#pragma once

/**
 * @file services.h
 * @brief M12.5b -- consumer-facing service-slot pointers + the vtable
 *        struct typedefs for the services that publish into the
 *        @c BatchSubscribe global slot bank.
 *
 * The binary's BatchSubscribe walks a manifest of (slot, service-name,
 * key) tuples and writes the resolved service vtable pointer into a
 * fixed BSS slot at lec.c+0x708xxx. M12.5b script builtins read those
 * slots directly and dispatch through them. The OpenSquadron port
 * publishes only a subset of these services so far (Timer, Registry,
 * File, Filio); the remaining slots are declared here as NULL pointers
 * until M12.5c / later milestones bring up the publishers.
 *
 * Naming convention:
 *   - The vtable struct mirrors the binary's typedef name verbatim
 *     (e.g. @c rogueMouse_vtable for the Mouse service even though
 *     the slot is named @c insane_Mouse).
 *   - The slot global is named @c insane_<Capability>_<addr>.
 *
 * Until publishers land, callers MUST gate access on a non-NULL slot.
 * Tests install fake vtables into these slots to record forwarding.
 *
 * Original source files: lec.c (slot BSS at 0x708608..0x708664),
 *                        rogueMouse.c (Mouse vtable), rogueKeyboard.c,
 *                        rogueVideo.c, text.c (font/glyph dispatch),
 *                        insane_animplay.c, game.c (Game vtable).
 */

#include <stddef.h>       /* offsetof */
#include <windows.h>      /* BOOL */

#include "insane/timer.h"     /* struct timer_vtable */
#include "insane/registry.h"  /* struct registry_vtable */
#include "insane/filio.h"     /* struct insane_filio_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/directory.h" /* struct directory_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap_vtable */

#ifdef __cplusplus
extern "C" {
#endif

struct insane_bitmap;        /**< @see insane/bitmap.h */
struct rect_xywh;          /**< @see insane/bitmap.h */
struct animplay_handle;      /**< opaque, defined in animplay/animplay.h */
struct text_font;            /**< opaque, defined in text/font.h */
struct imagebank_handle;     /**< opaque, defined in imagebank/imagebank.h */
struct gui_window;           /**< opaque (full layout in gui/gui.h) */
struct insane_script_vtable; /**< @see script/service.h */

/** @brief 4-byte palette entry (r, g, b, a); defined in hal/types.h. */
typedef struct hal_color_rgba hal_color_rgba;

/* ------------------------------------------------------------------ */
/*  Mouse service (rogueMouse.c publisher).                            */
/* ------------------------------------------------------------------ */

/**
 * @brief 8-slot mouse-service vtable. Slot order is binary-significant.
 *
 * Original: rogueMouse_vtable (typelib).
 */
struct rogueMouse_vtable {
    int  (__cdecl *SetPosition_4E9993)     (int x, int y, int buttons);
    void (__cdecl *SetCursor_4E9A09)       (int cursorType);
    int  (__cdecl *SetCursorBitmap_4E9BCC) (struct insane_bitmap *bitmap, int p, int hx, int hy);
    int  (__cdecl *Show_4E9D03)            (void);
    int  (__cdecl *Hide_4E9D62)            (void);
    int  (__cdecl *RestoreVisible_4E9DC1)  (void);
    int  (__cdecl *GetState_4E9E6F)        (int *outX, int *outY, int *outButtons, int mask);
    int  (__cdecl *WaitButton_4E9E33)      (int waitForPress);
};
_Static_assert(sizeof(struct rogueMouse_vtable) == 32, "rogueMouse_vtable must be 32 bytes");

/* ------------------------------------------------------------------ */
/*  Keyboard service (rogueKeyboard.c publisher).                      */
/* ------------------------------------------------------------------ */

/**
 * @brief 3-slot keyboard-service vtable.
 *
 * Original: rogueKeyboard_vtable (typelib).
 */
struct rogueKeyboard_vtable {
    int (__cdecl *GetKey_4E8CFA)     (int consume);
    int (__cdecl *IsKeyDown_4E8DA6)  (short keyCode);
    int (__cdecl *FlushBuffer_4E8CEB)(void);
};
_Static_assert(sizeof(struct rogueKeyboard_vtable) == 12, "rogueKeyboard_vtable must be 12 bytes");

/* ------------------------------------------------------------------ */
/*  Joystick service (rogueJoystick.c publisher).                      */
/* ------------------------------------------------------------------ */

/**
 * @brief 5-slot joystick-service vtable (3 no-op middle slots).
 *
 * Original: rogueJoystick_vtable (typelib).
 */
struct rogueJoystick_vtable {
    int  (__cdecl *GetState_4E884C)  (int *outX, int *outY, int *outButtons);
    void (__cdecl *Noop1_4E8800)     (void);
    int  (__cdecl *Noop2_4E8805)     (void);
    void (__cdecl *Noop3_4E880F)     (void);
    int  (__cdecl *WaitButton_4E8814)(int waitForPress);
};
_Static_assert(sizeof(struct rogueJoystick_vtable) == 20, "rogueJoystick_vtable must be 20 bytes");

/* ------------------------------------------------------------------ */
/*  Video service (rogueVideo.c publisher).                            */
/* ------------------------------------------------------------------ */

/**
 * @brief 11-slot video-service vtable (VIDEO=rogue, published by rogueVideo).
 *
 * Blit / BlitLookup copy a bitmap to the screen at (dstX, dstY); Grab copies
 * the screen at (screenX, screenY) into a bitmap. clipRect (screen
 * coordinates) may be NULL. Palettes are 256 ARGB ints. GetBounds has no
 * meaningful return value.
 *
 * Original: rogueVideo_vtable (Pcvidi.c, 0x609A50).
 */
struct rogueVideo_vtable {
    int                   (__cdecl *GetBounds_4E7B79)       (int *outWidth, int *outHeight);
    struct insane_bitmap *(__cdecl *GetInfo_4E7B9F)         (void);
    int                   (__cdecl *Blit_4E7BA9)            (struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect);
    int                   (__cdecl *Grab_4E7CFE)            (struct insane_bitmap *dstBitmap, int screenX, int screenY, struct rect_xywh *clipRect);
    int                   (__cdecl *SetPalette_4E7E11)      (int *palette);
    int                   (__cdecl *SetPaletteRange_4E7E29) (int *palette, int startIndex, int count);
    int                   (__cdecl *FillPaletteRange_4E7F12)(int color, int startIndex, int count);
    int                  *(__cdecl *GetPalette_4E7F87)      (void);
    int                   (__cdecl *SetBrightness_4E7F91)   (int level);
    int                   (__cdecl *GetBrightness_4E802F)   (void);
    int                   (__cdecl *BlitLookup_4E7BC8)      (struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect, int *convTable);
};
_Static_assert(sizeof(struct rogueVideo_vtable) == 44, "rogueVideo_vtable must be 44 bytes");
_Static_assert(offsetof(struct rogueVideo_vtable, Grab_4E7CFE) == 0x0C, "Grab @ 0x0C");
_Static_assert(offsetof(struct rogueVideo_vtable, FillPaletteRange_4E7F12) == 0x18, "FillPaletteRange @ 0x18");
_Static_assert(offsetof(struct rogueVideo_vtable, BlitLookup_4E7BC8) == 0x28, "BlitLookup @ 0x28");

/* ------------------------------------------------------------------ */
/*  Text service (text.c publisher).                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief 9-slot font + text-render vtable (TEXT=insane, published by Text.c).
 *
 * Every draw slot takes the font first; a font of -1 (or NULL for the NoFont
 * path) selects the default font list. @c DrawTextf_5551CA is variadic.
 *
 * Original: text_vtable (0x639BE0).
 */
struct text_vtable {
    int  (__cdecl *LoadFontList_55351D)    (struct text_font **fontList, int count, char *firstFontPath, ...);
    void (__cdecl *ClearFontList_553618)   (struct text_font **fontList);
    int  (__cdecl *MeasureWidthFull_55385E)(struct text_font *font, unsigned char *str);
    int  (__cdecl *MeasureHeightFull_553EEA)(struct text_font *font, unsigned char *str);
    int  (__cdecl *MeasureWidth_553878)    (struct text_font *font, unsigned char *str, int maxLen);
    int  (__cdecl *MeasureHeight_553F04)   (struct text_font *font, unsigned char *str, int maxLen);
    int  (__cdecl *DrawText_554350)        (struct text_font *font, struct insane_bitmap *dstBitmap,
                                            struct rect_xywh *clipRect, int x, int y, int color,
                                            int blitMode, int flags, struct rect_xywh *boundsRect, char *str);
    int  (__cdecl *DrawTextf_5551CA)       (struct text_font *font, struct insane_bitmap *dstBitmap,
                                            struct rect_xywh *clipRect, int x, int y, int color,
                                            int blitMode, int flags, struct rect_xywh *boundsRect,
                                            char *format, ...);
    char (__cdecl *DrawChar_554FFD)        (struct text_font *font, struct insane_bitmap *dstBitmap,
                                            struct rect_xywh *clipRect, int x, int y, int color,
                                            int blitMode, char flags, char charCode);
};
_Static_assert(sizeof(struct text_vtable) == 36, "text_vtable must be 36 bytes");
_Static_assert(offsetof(struct text_vtable, DrawText_554350) == 0x18, "DrawText @ 0x18");
_Static_assert(offsetof(struct text_vtable, DrawChar_554FFD) == 0x20, "DrawChar @ 0x20");

/* ------------------------------------------------------------------ */
/*  AnimPlay service (insane_animplay.c publisher).                    */
/* ------------------------------------------------------------------ */

/**
 * @brief 3-slot DEBUG service vtable (DEBUG=<module>_debug).
 *
 * Published by several modules (insane_animplay at 0x62DAE8, swe_link_debug
 * at 0x60E8E8, ...), so the fields have no address suffix.
 *
 * Original: insane_debug_vtable.
 */
struct insane_debug_vtable {
    char *(__cdecl *GetInfo) (int query);
    int   (__cdecl *SetFlags)(int flags);
    int   (__cdecl *GetFlags)(void);
};
_Static_assert(sizeof(struct insane_debug_vtable) == 12, "insane_debug_vtable must be 12 bytes");
_Static_assert(offsetof(struct insane_debug_vtable, GetFlags) == 0x08, "GetFlags @ 0x08");

/**
 * @brief Per-frame callback of @c Play_509F06 (called with 5 arguments).
 */
typedef void (__cdecl *animplay_frame_callback)(struct animplay_handle *handle,
                                                struct insane_bitmap *renderBitmap,
                                                hal_color_rgba *palette, int frameFlags, int paletteFlags);

/**
 * @brief 13-slot anim-play vtable (ANIMPLAY=insane, published by Pcplay.c).
 *
 * Original: insane_animplay_vtable (0x62DAB0).
 */
struct insane_animplay_vtable {
    int  (__cdecl *Play_509F06)        (char *source, int fps, int param, int dstX, int dstY,
                                        int bitmapWidth, int bitmapHeight, int decodeParam1, int decodeParam2,
                                        animplay_frame_callback frameCallback, int loopCount,
                                        int streamerParam1, int streamerParam2);
    int  (__cdecl *Open_50A112)        (struct animplay_handle **outHandle, char *filename, int fps,
                                        int streamerParam1, int streamerParam2, int param);
    int  (__cdecl *GetElapsedMs_50A363)(struct animplay_handle *handle);
    int  (__cdecl *DecodeFrame_50A385) (struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                        struct rect_xywh *clipRect, int dstX, int dstY, hal_color_rgba *palette,
                                        int *outFrameFlags, int *outPaletteFlags, int decodeParam1, int decodeParam2);
    int  (__cdecl *RenderFrame_50A446) (struct animplay_handle *handle, struct insane_bitmap *renderBitmap,
                                        struct rect_xywh *clipRect, int dstX, int dstY, hal_color_rgba *palette,
                                        int frameFlags, int paletteFlags, int controlFlags);
    int  (__cdecl *Close_50A477)       (struct animplay_handle **handlePtr);
    int  (__cdecl *GetHasRange_50D0CC) (struct animplay_handle *handle);
    int  (__cdecl *ResetAndAbort_50D0D7)(struct animplay_handle *handle);
    int  (__cdecl *OpenFile_50D0ED)    (struct animplay_handle *handle, char *filename, int configFlags,
                                        int rangeLength, int skipUntilFrame, int forceEnd);
    int  (__cdecl *SetPauseState_50D169)(struct animplay_handle *handle, int command);
    int  (__cdecl *SetFrameRate_50A51A)(struct animplay_handle *handle, int fps);
    int  (__cdecl *ResetSync_50A578)   (struct animplay_handle *handle);
    BOOL (__cdecl *IsBusy_50A5A8)      (struct animplay_handle *handle);
};
_Static_assert(sizeof(struct insane_animplay_vtable) == 52, "insane_animplay_vtable must be 52 bytes");
_Static_assert(offsetof(struct insane_animplay_vtable, DecodeFrame_50A385) == 0x0C, "DecodeFrame @ 0x0C");
_Static_assert(offsetof(struct insane_animplay_vtable, IsBusy_50A5A8) == 0x30, "IsBusy @ 0x30");

/* ------------------------------------------------------------------ */
/*  GUI service (gui.c publisher).                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Window message procedure (the @c gui_window.callback slot and the
 *        callback argument of every gui factory).
 *
 * The 8-argument dispatch shape shared by every widget WndProc. The 4th
 * argument is the window's userData; the 5th is polymorphic (a
 * @c rect_xywh* clip rect for PAINT, a mouse x or a key code for input,
 * a string for SETTEXT, ...).
 *
 * Original: gui_wndproc (Winobj.c).
 */
typedef int(__cdecl *gui_wndproc)(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                  int param5, int param6, int param7);

/**
 * @brief 42-slot GUI vtable (GUI=insane, published by Window.c). Slot order
 *        is binary-significant.
 *
 * Every slot is the cdecl shape of the gui_* definition it points at. Several
 * gui_* definitions are __usercall in the binary with an EBX value that is
 * passed through untouched; that register has no C counterpart and is not
 * part of the slot.
 *
 * Original: gui_vtable (0x63A3D0).
 */
struct gui_color_scheme;
struct gui_file_filter;
struct gui_form_def;
struct gui_vtable {
    int  (__cdecl *Poll_556C0D)        (void);
    int  (__cdecl *ProcessInput_556C52)(int mouseX, int mouseY, int buttons, int keys);
    int  (__cdecl *SetFont_556BAE)     (int fontId);
    int  (__cdecl *GetFont_556BF7)     (void);
    void (__cdecl *Nop_556C01)         (void);
    int  (__cdecl *Stub_556C06)        (void);
    int  (__cdecl *CreateWindow_566880)(struct gui_window **outWindow, struct gui_window *parent, int x, int y,
                                        int width, int height, gui_wndproc callback, int userData, int flags,
                                        struct insane_bitmap *bitmapHandle, int extraSize);
    int  (__cdecl *DestroyWindow_566ABD)(struct gui_window **windowPtr);
    void (__cdecl *FlushDestroy_566B25)(void);
    int  (__cdecl *AdjustCoords_566CF2)(int *pX, int *pY, int *pWidth, int *pHeight, struct gui_window *parent,
                                        int flags);
    void (__cdecl *SetMargins_566E9B)  (struct gui_window *window, int top, int bottom, int left, int right);
    struct gui_window *(__cdecl *GetFocus_5675F3)(void);
    int  (__cdecl *SetFocus_5675FD)    (struct gui_window *window);
    void (__cdecl *MoveWindow_567827)  (struct gui_window *window, int x, int y, char mode);
    void (__cdecl *ResizeWindow_5678FB)(struct gui_window *window, int width, int height);
    void (__cdecl *InvalidateRect_566EE7)(struct gui_window *window, struct rect_xywh *rect, int paintFlags);
    void (__cdecl *RepaintRect_567119) (struct gui_window *window, struct rect_xywh *rect, int paintFlags);
    int  (__cdecl *CreatePanel_565C70) (struct gui_window **outWindow, char priority, struct gui_window *parent,
                                        int x, int y, int width, int height, gui_wndproc callback, int callbackData,
                                        int flags, struct gui_color_scheme *colors,
                                        struct insane_bitmap *bitmapHandle, char *title);
    int  (__cdecl *CreateContainer_565AD0)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                           int x, int y, int width, int height, gui_wndproc callback,
                                           int callbackData, int flags);
    int  (__cdecl *CreateButton_564CA0)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                        int x, int y, int width, int height, gui_wndproc callback, int callbackData,
                                        int flags, struct gui_color_scheme *colors, char *label, int hotkey);
    int  (__cdecl *CreateLabel_5648D0) (struct gui_window **outWindow, char priority, struct gui_window *parent,
                                        int x, int y, int width, int height, gui_wndproc callback, int callbackData,
                                        int flags, struct gui_color_scheme *colors, char *text, int textColorIdx,
                                        int bgColorIdx, int alignFlags);
    int  (__cdecl *CreateShape_5645C0) (struct gui_window **outWindow, char priority, struct gui_window *parent,
                                        int x, int y, int width, int height, gui_wndproc callback, int callbackData,
                                        int flags, struct gui_color_scheme *colors, int highlightIdx, int fillIdx,
                                        int shadowIdx);
    int  (__cdecl *CreateListBox_563C10)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                         int x, int y, int width, int height, gui_wndproc callback,
                                         int callbackData, int flags, struct gui_color_scheme *colors,
                                         char *headerText, int headerHotkey, char **itemStrings, int itemCount,
                                         int columns, int selectedIndex);
    int  (__cdecl *CreateColorPicker_563130)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                             int x, int y, int width, int height, gui_wndproc callback,
                                             int callbackData, int flags, struct gui_color_scheme *colors,
                                             int gridOffset, int cellCount, int maxSelected,
                                             unsigned char *selectionBuf);
    int  (__cdecl *CreateDropdown_562160)(struct gui_window **outWindow, int priority, struct gui_window *parent,
                                          int x, int y, int width, int height, gui_wndproc callback,
                                          int callbackData, int flags, struct gui_color_scheme *colors,
                                          char *headerText, int headerHotkey, char **menuItems, int menuCount,
                                          int *submenuHotkeys);
    int  (__cdecl *CreateTextInput_5614D0)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                           int x, int y, int width, int height, gui_wndproc callback,
                                           int callbackData, int flags, struct gui_color_scheme *colors,
                                           char *initialText, int maxLength);
    int  (__cdecl *CreateTextEditor_55EB00)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                            int x, int y, int width, int height, gui_wndproc callback,
                                            int callbackData, int flags, struct gui_color_scheme *colors,
                                            char *initialText, int maxLines);
    int  (__cdecl *CreateScrollbar_55DA60)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                           int x, int y, int width, int height, gui_wndproc callback,
                                           int callbackData, int flags, struct gui_color_scheme *colors, int value,
                                           int maxValue, int step, int pageSize, int stepIncrement);
    int  (__cdecl *CreateFileBrowser_55BA90)(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                             int x, int y, int width, int height, gui_wndproc callback,
                                             int callbackData, int flags, struct gui_color_scheme *colors,
                                             struct gui_file_filter *filterSpec);
    int  (__cdecl *FileDialog_55AF00)  (struct gui_color_scheme *colors, char *title, char *outPath,
                                        char *outFilename, struct gui_file_filter *filter, char *initialDir,
                                        char *initialFilename);
    int  (__cdecl *SettingsDialog_55A1F0)(struct gui_color_scheme *colors, char *title, int fieldCount, ...);
    int  (__cdecl *ChoiceDialog_559EB0)(struct gui_color_scheme *colors, char *title, int choiceCount,
                                        char **choiceLabels, int *choiceHotkeys);
    int  (__cdecl *MessageBox_5598C0)  (struct gui_color_scheme *colors, char *title, char *btn1Label,
                                        char *btn2Label, char *btn3Label, int btn1Hotkey, int btn2Hotkey,
                                        int btn3Hotkey, char *format, ...);
    int  (__cdecl *TextInputDialog_559350)(struct gui_color_scheme *colors, char *title, int maxLength,
                                           char *outBuffer, char *initialText);
    int  (__cdecl *TextInputDialogLarge_55986D)(struct gui_color_scheme *colors, char *title, int maxLength,
                                                char *outBuffer, char *initialText);
    int  (__cdecl *TextInputDialogMulti_559893)(struct gui_color_scheme *colors, char *title, int maxLength,
                                                char *outBuffer, char *initialText);
    int  (__cdecl *EditDialog_558F20)  (struct gui_color_scheme *colors, char *title, int maxLines, char **textPtr,
                                        char *initialText);
    int  (__cdecl *ListDialog_5585A0)  (struct gui_color_scheme *colors, char *title, int itemCount,
                                        int itemHeight, int *selectedIndex,
                                        char *(__cdecl *renderCallback)(int index));
    int  (__cdecl *FormDialog_557610)  (struct gui_color_scheme *colors, struct gui_form_def *formDef);
    struct gui_window **(__cdecl *CreateProgressBar_557020)(struct gui_color_scheme *colors, char *title,
                                                            char *cancelLabel, int cancelHotkey);
    int  (__cdecl *UpdateProgressBar_557263)(struct gui_window **barHandle, int current, int total, char *format,
                                             ...);
    int  (__cdecl *DestroyProgressBar_5575D6)(struct gui_window **barHandle);
};
_Static_assert(sizeof(struct gui_vtable) == 168, "gui_vtable must be 168 bytes");
_Static_assert(offsetof(struct gui_vtable, CreateWindow_566880) == 0x18, "CreateWindow @ 0x18");
_Static_assert(offsetof(struct gui_vtable, InvalidateRect_566EE7) == 0x3C, "InvalidateRect @ 0x3C");
_Static_assert(offsetof(struct gui_vtable, CreatePanel_565C70) == 0x44, "CreatePanel @ 0x44");
_Static_assert(offsetof(struct gui_vtable, FileDialog_55AF00) == 0x74, "FileDialog @ 0x74");
_Static_assert(offsetof(struct gui_vtable, FormDialog_557610) == 0x98, "FormDialog @ 0x98");
_Static_assert(offsetof(struct gui_vtable, DestroyProgressBar_5575D6) == 0xA4, "DestroyProgressBar @ 0xA4");

/* ------------------------------------------------------------------ */
/*  AnimRes service (insane_animres.c publisher).                      */
/* ------------------------------------------------------------------ */

/**
 * @brief 8-slot anim-resource vtable (ANIMRES).
 *
 * Two implementations publish it: ANIMRES=insane_page (Pageres.c, 0x632780)
 * and ANIMRES=swe_link_text (Link.c), a copy of the former whose Render and
 * GetFrameWidth slots are replaced by the link hooks. Fields therefore have no
 * address suffix. Every caller of Render pushes 10 arguments; pageres ignores
 * @p bgColor and @p srcCharPtr, the link hook reads @p srcCharPtr.
 *
 * Original: insane_animres_vtable.
 */
struct insane_animres_vtable {
    int  (__cdecl *Open)           (void **outHandle, char *filename);
    void (__cdecl *Close)          (void **handlePtr);
    int  (__cdecl *Render)         (void *handle, struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                    int dstX, int dstY, unsigned int colorKey, int bgColor,
                                    int frameIndex, int blitMode, char *srcCharPtr);
    int  (__cdecl *GetFrameCount)  (void *handle);
    int  (__cdecl *GetCurrentFrame)(void *handle);
    int  (__cdecl *GetFrameWidth)  (void *handle, int frameIndex);
    int  (__cdecl *GetFrameHeight) (void *handle, int frameIndex);
    int  (__cdecl *GetTotalFrames) (void *handle);
};
_Static_assert(sizeof(struct insane_animres_vtable) == 32, "insane_animres_vtable must be 32 bytes");
_Static_assert(offsetof(struct insane_animres_vtable, Render) == 0x08, "Render @ 0x08");
_Static_assert(offsetof(struct insane_animres_vtable, GetFrameWidth) == 0x14, "GetFrameWidth @ 0x14");
_Static_assert(offsetof(struct insane_animres_vtable, GetTotalFrames) == 0x1C, "GetTotalFrames @ 0x1C");

/* ------------------------------------------------------------------ */
/*  Game service (game.c publisher).                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief 11-slot GAME=game service vtable (published by the game module,
 *        game_GameVtable_608DA0).
 *
 * QueryConfig / SetConfig take a game_config_category (game/config.h) as the
 * first argument; it is declared int here because insane sits below game.
 *
 * Original: game_vtable (typelib).
 */
struct game_vtable {
    int  (__cdecl *StartGame_4DCA08)            (void);
    int  (__cdecl *TogglePause_4DCA3A)          (void);
    int  (__cdecl *GetSavedGames_4DCA6C)        (int unused0);
    int  (__cdecl *SetSavedGame_4DCA73)         (int unused0, int unused1, int unused2);
    int  (__cdecl *GetHighScores_4DCA7A)        (int unused0);
    int  (__cdecl *SetHighScore_4DCA81)         (int unused0, int unused1, int unused2, int unused3);
    int  (__cdecl *QueryConfig_4DCA88)          (int category, int index1, int index2, int index3, int *outValue);
    int  (__cdecl *SetConfig_4DCF42)            (int category, int index1, int index2, int index3, void *value);
    void (__cdecl *ApplicationRun_4DD07C)       (int argc, char **argv);
    int  (__cdecl *RequestExit_4DD0C4)          (void);
    int  (__cdecl *UpdateExplanationLine_4DD0D2)(char *objectName);
};
_Static_assert(sizeof(struct game_vtable) == 44, "game_vtable must be 44 bytes");

/* ------------------------------------------------------------------ */
/*  Consumer-facing service-slot globals (BSS, NULL-init).             */
/*  Defined in @c insane_service_slots.c.                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Timer service slot. Bound by @c BatchSubscribe to
 *        @ref timer_TimerVtable_639B00.
 *
 * Original: insane_Timer (lec.c @ 0x708608).
 */
extern struct timer_vtable           *insane_Timer_708608;

/**
 * @brief Registry service slot. Bound by @c BatchSubscribe to
 *        @c registry_RegistryVtable.
 *
 * Original: insane_Registry (lec.c @ 0x708628).
 */
extern struct registry_vtable        *insane_Registry_708628;

/**
 * @brief File-IO (bundle layer) service slot.
 *
 * Original: insane_Filio (lec.c @ 0x70863C).
 */
extern struct insane_filio_vtable    *insane_Filio_70863C;

/**
 * @brief Mouse service slot. Bound by @c BatchSubscribe to the
 *        @c MOUSE=rogue publisher.
 *
 * Original: insane_Mouse (lec.c @ 0x708634).
 */
extern struct rogueMouse_vtable      *insane_Mouse_708634;

/**
 * @brief Keyboard service slot. Bound by @c BatchSubscribe to the
 *        @c KEYBOARD=rogue publisher.
 *
 * Original: insane_Keyboard (lec.c @ 0x70864C).
 */
extern struct rogueKeyboard_vtable   *insane_Keyboard_70864C;

/**
 * @brief Video service slot.
 *
 * Original: insane_Video (lec.c @ 0x70861C).
 */
extern struct rogueVideo_vtable      *insane_Video_70861C;

/**
 * @brief Text + font service slot.
 *
 * Original: insane_Text (lec.c @ 0x70862C).
 */
extern struct text_vtable            *insane_Text_70862C;

/**
 * @brief Anim-play service slot.
 *
 * Original: insane_AnimPlay (lec.c @ 0x708610).
 */
extern struct insane_animplay_vtable *insane_AnimPlay_708610;

/**
 * @brief Game service slot. Bound to @c game_vtable in @c game.c.
 *
 * Original: insane_Game (lec.c @ 0x708638).
 */
extern struct game_vtable            *insane_Game_708638;

/**
 * @brief Bitmap service slot (insane.lib publisher).
 *
 * Original: insane_Bitmap (lec.c @ 0x70860C).
 */
extern struct insane_bitmap_vtable   *insane_Bitmap_70860C;

/**
 * @brief Workspace memory service slot (insane.lib publisher).
 *
 * Original: insane_Memory (lec.c @ 0x708658).
 */
extern struct memory_buffers_vtable  *insane_Memory_708658;

/**
 * @brief Directory service slot (insane.lib publisher).
 *
 * Original: insane_Directory (lec.c @ 0x708604).
 */
extern struct directory_vtable       *insane_Directory_708604;

/**
 * @brief GUI service slot.
 *
 * Original: insane_Gui (lec.c @ 0x708640).
 */
extern struct gui_vtable             *insane_Gui_708640;

/**
 * @brief AnimRes service slot.
 *
 * Original: insane_AnimRes (lec.c @ 0x708664).
 */
extern struct insane_animres_vtable  *insane_AnimRes_708664;

/**
 * @brief Script service slot. Bound by @c BatchSubscribe to
 *        @c script_ScriptVtable_632CF0 (already published).
 *
 * Original: insane_Script (lec.c @ 0x70865C).
 */
extern struct insane_script_vtable   *insane_Script_70865C;

/**
 * @brief SYMTABLE=insane_clami service slot -- the script engine's symbol
 *        table. Bound at runtime via LecShare; NULL until then.
 *
 * Original: insane_SymTable (lec.c @ 0x708630).
 */
struct insane_symtable_vtable;
extern struct insane_symtable_vtable *insane_SymTable_708630;

/**
 * @brief POLYGLOT=insane_polyglot service slot -- the localization string
 *        table consumed by the SWE text SCROBJECT. Bound at runtime via
 *        LecShare; NULL until then.
 *
 * Original: insane_Polyglot (lec.c @ 0x708648).
 */
struct polyglot_vtable;
extern struct polyglot_vtable *insane_Polyglot_708648;

/**
 * @brief IMAGEBANK=insane service vtable -- the cached multi-image bank used
 *        by the GRAPHIC SCROBJECT driver (Image.c).
 *
 * Original: insane_imagebank_vtable (0x639628).
 */
struct insane_imagebank_vtable {
    int   (__cdecl *Open_5516DD)         (struct imagebank_handle **outHandle, int defaultWidth, int defaultHeight,
                                          int imageCount, int cacheSlots, int pixelFormat, int flags);
    void  (__cdecl *Close_55187C)        (struct imagebank_handle **handlePtr);
    int   (__cdecl *InsertImages_551992) (struct imagebank_handle **handlePtr, int insertIndex, int count,
                                          int width, int height);
    int   (__cdecl *RemoveImages_551B84) (struct imagebank_handle **handlePtr, int removeIndex, int count);
    int   (__cdecl *GetWidth_551DD8)     (struct imagebank_handle *handle, int index);
    int   (__cdecl *GetHeight_551DF5)    (struct imagebank_handle *handle, int index);
    int   (__cdecl *GetCount_551E13)     (struct imagebank_handle *handle);
    struct insane_bitmap *(__cdecl *AcquireBitmap_551E27)(struct imagebank_handle *handle, int imageIndex, int flags);
};
_Static_assert(sizeof(struct insane_imagebank_vtable) == 32, "insane_imagebank_vtable must be 32 bytes");
_Static_assert(offsetof(struct insane_imagebank_vtable, AcquireBitmap_551E27) == 0x1C, "AcquireBitmap @ 0x1C");

/**
 * @brief IMAGEBANK=insane service slot.
 *
 * Original: insane_ImageBank (lec.c @ 0x708620).
 */
extern struct insane_imagebank_vtable *insane_ImageBank_708620;

/**
 * @brief Image reader service vtable (@c READANIM), 7 slots, 28 bytes.
 *
 * One shape shared by every publisher: the format readers (ilbm, flic, pcx,
 * gif, bm, tga, jpeg) and the auto-detecting meta-reader (readauto). The
 * @c READANIM=insane_auto service (readauto) is bound into
 * @ref insane_ReadAnim_708624 and @c pageres_ReadAnimService_6B0F74.
 *
 * Slot contract:
 * - @c GetInfo (+0x00): @p query 0 = name, 1 = short description,
 *   2 = long description, 100.. = supported file extensions (one per query,
 *   an empty string ends the list; readauto enumerates 100..119).
 * - @c Open (+0x04): opens @p filename and stores the reader handle in
 *   @p *outHandle. Returns 0 on success, otherwise an error code.
 * - @c Close (+0x08): closes the handle at @p *handlePtr and sets it to NULL.
 * - @c GetFrameInfo (+0x0C): writes the frame width, height, frame duration
 *   (microseconds; 100000 except flic), pixel format (@c bitmap_pixel_format)
 *   and frame count. Callers pass NULL for outputs they do not need.
 *   Returns 0 on success.
 * - @c GetFrame (+0x10): decodes the next frame into @p bitmap and, when
 *   @p palette is not NULL, the 256-entry palette (1024 bytes, r,g,b,a).
 *   Returns 0 on success. The bm / flic / jpeg / tga definitions also take
 *   an EBX register argument; EBX is never read, it only passes through to
 *   the blit kernels.
 * - @c OpenAndGetFrame (+0x14): Open + GetFrame + Close in one call.
 * - @c CanRead (+0x18): @p pass 0 tests the file name extension, pass 1 the
 *   file contents (magic number). Returns non-zero when the reader claims the
 *   file. The jpeg and tga readers read only @p filename; readauto takes no
 *   argument and returns 0.
 *
 * Original: insane_readanim_vtable (Readauto.c and the format readers).
 */
struct insane_readanim_vtable {
    char *(__cdecl *GetInfo)(int query);                                      /**< +0x00 */
    int   (__cdecl *Open)(void **outHandle, char *filename);                  /**< +0x04 */
    void  (__cdecl *Close)(void **handlePtr);                                 /**< +0x08 */
    int   (__cdecl *GetFrameInfo)(void *handle, int *outWidth, int *outHeight,
                                  int *outDuration, int *outFormat,
                                  int *outFrameCount);                        /**< +0x0C */
    int   (__cdecl *GetFrame)(void *handle, struct insane_bitmap *bitmap,
                              hal_color_rgba *palette);                       /**< +0x10 */
    int   (__cdecl *OpenAndGetFrame)(struct insane_bitmap *bitmap, hal_color_rgba *palette,
                                     char *filename);                         /**< +0x14 */
    int   (__cdecl *CanRead)(char *filename, int pass);                       /**< +0x18 */
};
_Static_assert(sizeof(struct insane_readanim_vtable) == 28, "insane_readanim_vtable must be 28 bytes");
_Static_assert(offsetof(struct insane_readanim_vtable, GetInfo)         == 0x00, "GetInfo @ 0x00");
_Static_assert(offsetof(struct insane_readanim_vtable, Open)            == 0x04, "Open @ 0x04");
_Static_assert(offsetof(struct insane_readanim_vtable, Close)           == 0x08, "Close @ 0x08");
_Static_assert(offsetof(struct insane_readanim_vtable, GetFrameInfo)    == 0x0C, "GetFrameInfo @ 0x0C");
_Static_assert(offsetof(struct insane_readanim_vtable, GetFrame)        == 0x10, "GetFrame @ 0x10");
_Static_assert(offsetof(struct insane_readanim_vtable, OpenAndGetFrame) == 0x14, "OpenAndGetFrame @ 0x14");
_Static_assert(offsetof(struct insane_readanim_vtable, CanRead)         == 0x18, "CanRead @ 0x18");

/**
 * @brief READANIM service slot (@c READANIM.app, resolved to
 *        @c READANIM=insane_auto, the readauto meta-reader).
 *
 * Original: insane_ReadAnim (lec.c @ 0x708624).
 */
extern struct insane_readanim_vtable *insane_ReadAnim_708624;

/**
 * @brief Image writer service vtable (@c WRITEANIM), 9 slots, 36 bytes.
 *
 * Published by writetga and the auto-selecting writeauto.
 *
 * Slot contract:
 * - @c GetInfo (+0x00), @c Open (+0x04), @c Close (+0x08): as in
 *   @ref insane_readanim_vtable (Open creates @p filename for writing).
 * - @c sub_0C (+0x0C): handle plus three integers; role unknown.
 * - @c WriteFrame (+0x10): writes @p bitmap with @p palette (256 entries,
 *   r,g,b,a) to the open handle. Returns 0 on success.
 * - @c OpenWriteClose (+0x14): Open + WriteFrame + Close in one call.
 * - @c CanWrite (+0x18): takes only the file name; non-zero when the writer
 *   accepts it.
 * - @c sub_1C (+0x1C), @c sub_20 (+0x20): handle plus five integers; role
 *   unknown (writetga returns -1 from both).
 *
 * Original: insane_writeanim_vtable (Writauto.c, Writtga.c).
 */
struct insane_writeanim_vtable {
    char *(__cdecl *GetInfo)(int query);                                      /**< +0x00 */
    int   (__cdecl *Open)(void **outHandle, char *filename);                  /**< +0x04 */
    void  (__cdecl *Close)(void **handlePtr);                                 /**< +0x08 */
    int   (__cdecl *sub_0C)(void *handle, int a2, int a3, int a4);            /**< +0x0C */
    int   (__cdecl *WriteFrame)(void *handle, struct insane_bitmap *bitmap,
                                hal_color_rgba *palette);                     /**< +0x10 */
    int   (__cdecl *OpenWriteClose)(struct insane_bitmap *bitmap, hal_color_rgba *palette,
                                    char *filename);                          /**< +0x14 */
    int   (__cdecl *CanWrite)(char *filename);                                /**< +0x18 */
    int   (__cdecl *sub_1C)(void *handle, int a2, int a3, int a4, int a5, int a6); /**< +0x1C */
    int   (__cdecl *sub_20)(void *handle, int a2, int a3, int a4, int a5, int a6); /**< +0x20 */
};
_Static_assert(sizeof(struct insane_writeanim_vtable) == 36, "insane_writeanim_vtable must be 36 bytes");
_Static_assert(offsetof(struct insane_writeanim_vtable, GetInfo)        == 0x00, "GetInfo @ 0x00");
_Static_assert(offsetof(struct insane_writeanim_vtable, Open)           == 0x04, "Open @ 0x04");
_Static_assert(offsetof(struct insane_writeanim_vtable, Close)          == 0x08, "Close @ 0x08");
_Static_assert(offsetof(struct insane_writeanim_vtable, sub_0C)         == 0x0C, "sub_0C @ 0x0C");
_Static_assert(offsetof(struct insane_writeanim_vtable, WriteFrame)     == 0x10, "WriteFrame @ 0x10");
_Static_assert(offsetof(struct insane_writeanim_vtable, OpenWriteClose) == 0x14, "OpenWriteClose @ 0x14");
_Static_assert(offsetof(struct insane_writeanim_vtable, CanWrite)       == 0x18, "CanWrite @ 0x18");
_Static_assert(offsetof(struct insane_writeanim_vtable, sub_1C)         == 0x1C, "sub_1C @ 0x1C");
_Static_assert(offsetof(struct insane_writeanim_vtable, sub_20)         == 0x20, "sub_20 @ 0x20");

/**
 * @brief WRITEANIM service slot (@c WRITEANIM.app; no config entry, so it
 *        takes the first registered writer, writeauto).
 *
 * Original: insane_WriteAnim (lec.c @ 0x708650).
 */
extern struct insane_writeanim_vtable *insane_WriteAnim_708650;

/* ------------------------------------------------------------------ */
/*  VirtHerc text-console service (VIRTHERC=insane, Virtherc.c).       */
/* ------------------------------------------------------------------ */

/**
 * @brief 9-slot text-mode console vtable (VIRTHERC=insane, published by
 *        Virtherc.c at 0x6458F8; also acquired as VIRTHERC.debug).
 *
 * Original: virtherc_vtable.
 */
struct virtherc_vtable {
    void  (__cdecl *SetCursor_5B89A6)  (int x, int y);                        /**< +0x00 */
    int   (__cdecl *GetCursor_5B8A24)  (int *outX, int *outY);                /**< +0x04 */
    int   (__cdecl *PutChar_5B8A4A)    (char ch);                             /**< +0x08 */
    int   (__cdecl *Printf_5B8A7E)     (char *format, ...);                   /**< +0x0C */
    int   (__cdecl *PrintNoWrap_5B8B28)(char *format, ...);                   /**< +0x10 */
    int   (__cdecl *DrawBox_5B8BE8)    (int x, int y, int w, int h, char fill); /**< +0x14 */
    int   (__cdecl *GetHeight_5B8C13)  (void);                                /**< +0x18 */
    int   (__cdecl *GetWidth_5B8C20)   (void);                                /**< +0x1C */
    void *(__cdecl *GetRowPtr_5B8C30)  (int row);                             /**< +0x20 */
};
_Static_assert(sizeof(struct virtherc_vtable) == 36, "virtherc_vtable must be 36 bytes");
_Static_assert(offsetof(struct virtherc_vtable, Printf_5B8A7E)    == 0x0C, "Printf @ 0x0C");
_Static_assert(offsetof(struct virtherc_vtable, DrawBox_5B8BE8)   == 0x14, "DrawBox @ 0x14");
_Static_assert(offsetof(struct virtherc_vtable, GetHeight_5B8C13) == 0x18, "GetHeight @ 0x18");
_Static_assert(offsetof(struct virtherc_vtable, GetWidth_5B8C20)  == 0x1C, "GetWidth @ 0x1C");
_Static_assert(offsetof(struct virtherc_vtable, GetRowPtr_5B8C30) == 0x20, "GetRowPtr @ 0x20");

/**
 * @brief VIRTHERC service slot (VIRTHERC.app). Defined in
 *        @c insane_service_slots.c.
 *
 * Original: insane_VirtHerc (lec.c @ 0x708618).
 */
extern struct virtherc_vtable *insane_VirtHerc_708618;

/* ------------------------------------------------------------------ */
/*  Remaining app-table interface slots, declared as void * (the       */
/*  in-engine consumers are out of this slice; BatchSubscribe just     */
/*  needs a writable pointer slot per entry).                          */
/* ------------------------------------------------------------------ */

/** @brief JOYSTICK service slot. Original: insane_Joystick (lec.c @ 0x708654). */
extern void *insane_Joystick_708654;

/** @brief RESOURCE service slot. Original: insane_Resource (lec.c @ 0x708660). */
extern void *insane_Resource_708660;

#ifdef __cplusplus
}
#endif
