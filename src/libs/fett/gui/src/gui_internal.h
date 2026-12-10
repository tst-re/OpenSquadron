/**
 * @file gui_internal.h
 * @brief Internal declarations for the gui module: module-private
 *        globals, acquired-service slots, the widget data layouts and
 *        the per-function prototypes shared between the gui_*.c files.
 *
 * Every widget data struct mirrors the binary layout (sizeof and every
 * field offset asserted).
 */
#pragma once

#include "gui/gui.h"

#include "list/list.h" /* list_Init / list_Insert / list_Unlink */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Module-private state (Window.c statics, originally a contiguous    */
/*  .data block memset by gui_Init).                                   */
/* ------------------------------------------------------------------ */

extern void *gui_Config_6CFC6C;
extern int gui_RefCount_6CFC70;
extern int gui_LastButtons_6CFC74;
extern int gui_LastMouseY_6CFC78;
extern int gui_LastMouseX_6CFC7C;
extern int gui_DestroyPending_6D01CC;
extern int gui_LastKey_6D00F8;
extern struct gui_window *gui_FocusHistory_6D0100[50];
extern int gui_FocusHistoryIdx_6D01C8;

extern int gui_Font_72B520;
extern int gui_CharWidth_72B524;
extern int gui_CharHeight_72B528;
extern struct gui_window *gui_RootWindow_72B52C;
extern struct gui_window *gui_FocusWindow_72B530;
extern struct gui_window *gui_InputWindow_72B534;
extern char *gui_TempBuffer_72B538;
extern int gui_TempBufSize_72B53C;

extern struct insane_bitmap_vtable *gui_BitmapSvc_72B540;
extern struct directory_vtable *gui_DirectorySvc_72B544;
extern struct rogueKeyboard_vtable *gui_KeyboardSvc_72B548;
extern struct memory_buffers_vtable *gui_MemorySvc_72B54C;
extern struct rogueMouse_vtable *gui_MouseSvc_72B550;
extern struct text_vtable *gui_TextSvc_72B554;
extern struct timer_vtable *gui_TimerSvc_72B558;
extern struct rogueVideo_vtable *gui_VideoSvc_72B55C;
extern struct lec_share *gui_Share_72B560;

/** Default 256-entry GUI palette (binary .data gap at 0x63AAC0, 1024 B). */
extern uint8_t gui_DefaultPalette_63AAC0[1024];
/** Default colour schemes (5 variants). */
extern struct gui_color_scheme gui_DefaultColors_63A4B0[5];

/* ------------------------------------------------------------------ */
/*  Window core (gui_window.c).                                        */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateWindow_566880(struct gui_window **outWindow, struct gui_window *parent, int x, int y,
                                    int width, int height, gui_wndproc callback, int userData, int flags,
                                    struct insane_bitmap *bitmapHandle, int extraSize);
int __cdecl gui_DestroyWindow_566ABD(struct gui_window **windowPtr);
void __cdecl gui_FlushDestroy_566B25(void);
int __cdecl gui_FlushDestroyOne_566B5A(struct gui_window *window);
void __cdecl gui_DestroyWindowRecursive_566BD1(struct gui_window **windowPtr);
int __cdecl gui_AdjustCoords_566CF2(int *pX, int *pY, int *pWidth, int *pHeight, struct gui_window *parent,
                                    int flags);
void __cdecl gui_SetMargins_566E9B(struct gui_window *window, int top, int bottom, int left, int right);
void __cdecl gui_InvalidateRect_566EE7(struct gui_window *window, struct rect_xywh *rect, int paintFlags);
void __cdecl gui_PaintWindow_566F70(struct gui_window *window, struct rect_xywh *dirtyRect, int paintFlags);
void __cdecl gui_RepaintRect_567119(struct gui_window *window, struct rect_xywh *rect, int paintFlags);
void __cdecl gui_CompositeDirtyRects_5671EE(struct gui_window *window, struct gui_window *target,
                                            struct rect_xywh *dirtyRects, int *rectCount, int paintFlags);
struct gui_window *__cdecl gui_GetFocus_5675F3(void);
void __cdecl gui_MoveWindow_567827(struct gui_window *window, int x, int y, char mode);
void __cdecl gui_ResizeWindow_5678FB(struct gui_window *window, int width, int height);
void __cdecl gui_RecalcLayout_56797F(struct gui_window *window, int resizeBitmap);
void __cdecl gui_RecalcLayoutChildren_567BE3(struct gui_window *parent, int resize);
int __cdecl gui_CalcButtonHeight_567F40(int minHeight, char *label);
int __cdecl gui_CalcButtonWidth_567F78(int minWidth, char *label);
int __cdecl gui_DialogButtonCallback_567FEC(struct gui_window *window, int msg, int submsg, int *exitFlag);
int __cdecl gui_DialogPanelCallback_568002(struct gui_window *window, int msg, int submsg, int *exitFlag);

/* ------------------------------------------------------------------ */
/*  Lifecycle helpers (gui_module.c).                                  */
/* ------------------------------------------------------------------ */

void __cdecl gui_Nop_556C01(void);
int __cdecl gui_Stub_556C06(void);

/* ------------------------------------------------------------------ */
/*  Primitive-widget data blobs (the gui_window.extraData payloads).   */
/* ------------------------------------------------------------------ */

/** Container payload (binary struct, 16 B). */
struct gui_container_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
};
_Static_assert(sizeof(struct gui_container_data) == 16, "gui_container_data must be 16 bytes");
_Static_assert(offsetof(struct gui_container_data, priority) == 0x00, "gui_container_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_container_data, _pad0) == 0x01, "gui_container_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_container_data, callback) == 0x04, "gui_container_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_container_data, widgetFlags) == 0x08, "gui_container_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_container_data, callbackData) == 0x0C, "gui_container_data.callbackData @ 0x0C");

/** Shape payload (binary struct, 36 B). */
struct gui_shape_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    int reserved14; /* never written or read */
    int highlightIdx;
    int fillIdx;
    int shadowIdx;
};
_Static_assert(sizeof(struct gui_shape_data) == 36, "gui_shape_data must be 36 bytes");
_Static_assert(offsetof(struct gui_shape_data, priority) == 0x00, "gui_shape_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_shape_data, _pad0) == 0x01, "gui_shape_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_shape_data, callback) == 0x04, "gui_shape_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_shape_data, widgetFlags) == 0x08, "gui_shape_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_shape_data, callbackData) == 0x0C, "gui_shape_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_shape_data, colors) == 0x10, "gui_shape_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_shape_data, reserved14) == 0x14, "gui_shape_data.reserved14 @ 0x14");
_Static_assert(offsetof(struct gui_shape_data, highlightIdx) == 0x18, "gui_shape_data.highlightIdx @ 0x18");
_Static_assert(offsetof(struct gui_shape_data, fillIdx) == 0x1C, "gui_shape_data.fillIdx @ 0x1C");
_Static_assert(offsetof(struct gui_shape_data, shadowIdx) == 0x20, "gui_shape_data.shadowIdx @ 0x20");

/** Label payload (binary struct, 44 B). The [6]/[7]/[8] fields are the
 *  text colour index / bg colour index / alignment flags -- CreateLabel's
 *  textFlags/alignment/wordWrap params map onto them by offset. */
struct gui_label_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    char *text;
    int textColorIdx;
    int bgColorIdx;
    int alignment;
    int origX;
    int origY;
};
_Static_assert(sizeof(struct gui_label_data) == 44, "gui_label_data must be 44 bytes");
_Static_assert(offsetof(struct gui_label_data, priority) == 0x00, "gui_label_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_label_data, _pad0) == 0x01, "gui_label_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_label_data, callback) == 0x04, "gui_label_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_label_data, widgetFlags) == 0x08, "gui_label_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_label_data, callbackData) == 0x0C, "gui_label_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_label_data, colors) == 0x10, "gui_label_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_label_data, text) == 0x14, "gui_label_data.text @ 0x14");
_Static_assert(offsetof(struct gui_label_data, textColorIdx) == 0x18, "gui_label_data.textColorIdx @ 0x18");
_Static_assert(offsetof(struct gui_label_data, bgColorIdx) == 0x1C, "gui_label_data.bgColorIdx @ 0x1C");
_Static_assert(offsetof(struct gui_label_data, alignment) == 0x20, "gui_label_data.alignment @ 0x20");
_Static_assert(offsetof(struct gui_label_data, origX) == 0x24, "gui_label_data.origX @ 0x24");
_Static_assert(offsetof(struct gui_label_data, origY) == 0x28, "gui_label_data.origY @ 0x28");

/* ------------------------------------------------------------------ */
/*  Primitive widgets (gui_widgets.c).                                */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateContainer_565AD0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                       int y, int width, int height, gui_wndproc callback, int callbackData,
                                       int flags);
int __cdecl gui_ContainerWndProc_565C1D(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                        int param5, int param6, int param7);
int __cdecl gui_CreateShape_5645C0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                   int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                   struct gui_color_scheme *colors, int highlightIdx, int fillIdx, int shadowIdx);
int __cdecl gui_ShapeWndProc_564739(struct gui_window *window, int msg, int submsg, int userData,
                                    struct rect_xywh *clipRect);
int __cdecl gui_CreateLabel_5648D0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                   int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                   struct gui_color_scheme *colors, char *text, int textColorIdx, int bgColorIdx,
                                   int alignFlags);
int __cdecl gui_LabelWndProc_564A99(struct gui_window *window, int msg, int submsg, int userData,
                                    struct rect_xywh *clipRect, int param5, struct gui_window *parent);

/** Button payload (binary struct, 40 B). */
struct gui_button_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    char *label;
    int hotkey;
    int underlineX;
    int underlineY;
    int underlineW;
};
_Static_assert(sizeof(struct gui_button_data) == 40, "gui_button_data must be 40 bytes");
_Static_assert(offsetof(struct gui_button_data, priority) == 0x00, "gui_button_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_button_data, _pad0) == 0x01, "gui_button_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_button_data, callback) == 0x04, "gui_button_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_button_data, widgetFlags) == 0x08, "gui_button_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_button_data, callbackData) == 0x0C, "gui_button_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_button_data, colors) == 0x10, "gui_button_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_button_data, label) == 0x14, "gui_button_data.label @ 0x14");
_Static_assert(offsetof(struct gui_button_data, hotkey) == 0x18, "gui_button_data.hotkey @ 0x18");
_Static_assert(offsetof(struct gui_button_data, underlineX) == 0x1C, "gui_button_data.underlineX @ 0x1C");
_Static_assert(offsetof(struct gui_button_data, underlineY) == 0x20, "gui_button_data.underlineY @ 0x20");
_Static_assert(offsetof(struct gui_button_data, underlineW) == 0x24, "gui_button_data.underlineW @ 0x24");

/* ------------------------------------------------------------------ */
/*  Button widget (gui_button.c).                                     */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateButton_564CA0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                    int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                    struct gui_color_scheme *colors, char *label, int hotkey);
int __cdecl gui_ButtonWndProc_564E23(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                     int param5, int param6, int param7);
void __cdecl gui_DrawButtonFlat_565105(struct gui_window *window, struct gui_button_data *btnData,
                                       struct rect_xywh *clipRect, char paintFlags);
void __cdecl gui_DrawButton3D_565345(struct gui_window *window, struct gui_button_data *btnData,
                                     struct rect_xywh *clipRect, char paintFlags);
void __cdecl gui_ButtonPress3D_565729(struct gui_window *window, struct gui_button_data *btnData, int mouseX,
                                      int mouseY, int buttons);
void __cdecl gui_ButtonPressFlat_5657D8(struct gui_window *window, struct gui_button_data *btnData);
void __cdecl gui_ButtonSetLabel_565849(struct gui_window *window, struct gui_button_data *btnData, char *label,
                                       int hotkey);

/** Panel payload (binary struct, 48 B). */
struct gui_panel_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    char *title;
    int titleTextHeight;
    int titleBarHeight;
    int bottomPadding;
    int leftPadding;
    int rightPadding;
    struct gui_window *closeButton;
};
_Static_assert(sizeof(struct gui_panel_data) == 48, "gui_panel_data must be 48 bytes");
_Static_assert(offsetof(struct gui_panel_data, priority) == 0x00, "gui_panel_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_panel_data, _pad0) == 0x01, "gui_panel_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_panel_data, callback) == 0x04, "gui_panel_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_panel_data, widgetFlags) == 0x08, "gui_panel_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_panel_data, callbackData) == 0x0C, "gui_panel_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_panel_data, colors) == 0x10, "gui_panel_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_panel_data, title) == 0x14, "gui_panel_data.title @ 0x14");
_Static_assert(offsetof(struct gui_panel_data, titleTextHeight) == 0x18, "gui_panel_data.titleTextHeight @ 0x18");
_Static_assert(offsetof(struct gui_panel_data, titleBarHeight) == 0x1C, "gui_panel_data.titleBarHeight @ 0x1C");
_Static_assert(offsetof(struct gui_panel_data, bottomPadding) == 0x20, "gui_panel_data.bottomPadding @ 0x20");
_Static_assert(offsetof(struct gui_panel_data, leftPadding) == 0x24, "gui_panel_data.leftPadding @ 0x24");
_Static_assert(offsetof(struct gui_panel_data, rightPadding) == 0x28, "gui_panel_data.rightPadding @ 0x28");
_Static_assert(offsetof(struct gui_panel_data, closeButton) == 0x2C, "gui_panel_data.closeButton @ 0x2C");

/* ------------------------------------------------------------------ */
/*  Panel widget (gui_panel.c).                                       */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreatePanel_565C70(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                   int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                   struct gui_color_scheme *colors, struct insane_bitmap *bitmapHandle, char *title);
int __cdecl gui_PanelWndProc_565F4F(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                    int param5, int param6, int param7);
int __cdecl gui_CloseButtonCallback_566112(struct gui_window *window, int msg, int submsg, struct gui_window *panel);
void __cdecl gui_DrawPanelFrame_5662C3(struct insane_bitmap *bitmap, struct rect_xywh *clipRect, int x, int y,
                                       int width, int height, char paintFlags, struct gui_panel_data *panelData);
void __cdecl gui_DragPanel_566665(struct gui_window *window, struct gui_panel_data *panelData, int mouseX,
                                  int mouseY);
void __cdecl gui_ResizePanel_566721(struct gui_window *window, struct gui_panel_data *panelData, int mouseX,
                                    int mouseY);

/** Scrollbar payload (binary struct, 116 B). */
struct gui_scrollbar_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    struct gui_color_scheme *colors;
    int callbackData;
    int value;
    int maxValue;
    int step;
    int pageSize;
    int stepIncrement;
    struct rect_xywh thumbRect;
    struct rect_xywh trackRect;
    struct rect_xywh btnDecRect;
    struct rect_xywh btnIncRect;
    int thumbPressed;
    int btnIncPressed;
    int btnDecPressed;
};
_Static_assert(sizeof(struct gui_scrollbar_data) == 116, "gui_scrollbar_data must be 116 bytes");
_Static_assert(offsetof(struct gui_scrollbar_data, priority) == 0x00, "gui_scrollbar_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_scrollbar_data, _pad0) == 0x01, "gui_scrollbar_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_scrollbar_data, callback) == 0x04, "gui_scrollbar_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_scrollbar_data, widgetFlags) == 0x08, "gui_scrollbar_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_scrollbar_data, colors) == 0x0C, "gui_scrollbar_data.colors @ 0x0C");
_Static_assert(offsetof(struct gui_scrollbar_data, callbackData) == 0x10, "gui_scrollbar_data.callbackData @ 0x10");
_Static_assert(offsetof(struct gui_scrollbar_data, value) == 0x14, "gui_scrollbar_data.value @ 0x14");
_Static_assert(offsetof(struct gui_scrollbar_data, maxValue) == 0x18, "gui_scrollbar_data.maxValue @ 0x18");
_Static_assert(offsetof(struct gui_scrollbar_data, step) == 0x1C, "gui_scrollbar_data.step @ 0x1C");
_Static_assert(offsetof(struct gui_scrollbar_data, pageSize) == 0x20, "gui_scrollbar_data.pageSize @ 0x20");
_Static_assert(offsetof(struct gui_scrollbar_data, stepIncrement) == 0x24, "gui_scrollbar_data.stepIncrement @ 0x24");
_Static_assert(offsetof(struct gui_scrollbar_data, thumbRect) == 0x28, "gui_scrollbar_data.thumbRect @ 0x28");
_Static_assert(offsetof(struct gui_scrollbar_data, trackRect) == 0x38, "gui_scrollbar_data.trackRect @ 0x38");
_Static_assert(offsetof(struct gui_scrollbar_data, btnDecRect) == 0x48, "gui_scrollbar_data.btnDecRect @ 0x48");
_Static_assert(offsetof(struct gui_scrollbar_data, btnIncRect) == 0x58, "gui_scrollbar_data.btnIncRect @ 0x58");
_Static_assert(offsetof(struct gui_scrollbar_data, thumbPressed) == 0x68, "gui_scrollbar_data.thumbPressed @ 0x68");
_Static_assert(offsetof(struct gui_scrollbar_data, btnIncPressed) == 0x6C, "gui_scrollbar_data.btnIncPressed @ 0x6C");
_Static_assert(offsetof(struct gui_scrollbar_data, btnDecPressed) == 0x70, "gui_scrollbar_data.btnDecPressed @ 0x70");

/* ------------------------------------------------------------------ */
/*  Scrollbar widget (gui_scrollbar.c).                               */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateScrollbar_55DA60(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                       int y, int width, int height, gui_wndproc callback, int callbackData,
                                       int flags, struct gui_color_scheme *colors, int value, int maxValue, int step,
                                       int pageSize, int stepIncrement);
int __cdecl gui_ScrollbarWndProc_55DC3A(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                        int param5, int param6, int param7);
void __cdecl gui_DrawScrollbar_55DDD0(struct gui_window *window, struct gui_scrollbar_data *scrollData,
                                      struct rect_xywh *clipRect);
void __cdecl gui_ScrollbarClick_55E41F(struct gui_window *window, struct gui_scrollbar_data *scrollData, int mouseX,
                                       int mouseY, int buttons);

/** Text-input payload (binary struct, 36 B header; the editable text buffer
 *  @c text is appended at +36, sized maxLength+4). */
#pragma warning(push)
#pragma warning(disable : 4200) /* C11 flexible array member (MSVC extension warning) */
struct gui_textinput_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    int maxLength;
    int cursorPos;
    int drawX;
    int hasFocus;
    char text[];
};
_Static_assert(sizeof(struct gui_textinput_data) == 36, "gui_textinput_data must be 36 bytes");
_Static_assert(offsetof(struct gui_textinput_data, text) == 0x24, "gui_textinput_data.text must be at +0x24");
_Static_assert(offsetof(struct gui_textinput_data, priority) == 0x00, "gui_textinput_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_textinput_data, _pad0) == 0x01, "gui_textinput_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_textinput_data, callback) == 0x04, "gui_textinput_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_textinput_data, widgetFlags) == 0x08, "gui_textinput_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_textinput_data, callbackData) == 0x0C, "gui_textinput_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_textinput_data, colors) == 0x10, "gui_textinput_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_textinput_data, maxLength) == 0x14, "gui_textinput_data.maxLength @ 0x14");
_Static_assert(offsetof(struct gui_textinput_data, cursorPos) == 0x18, "gui_textinput_data.cursorPos @ 0x18");
_Static_assert(offsetof(struct gui_textinput_data, drawX) == 0x1C, "gui_textinput_data.drawX @ 0x1C");
_Static_assert(offsetof(struct gui_textinput_data, hasFocus) == 0x20, "gui_textinput_data.hasFocus @ 0x20");
#pragma warning(pop)

/* ------------------------------------------------------------------ */
/*  Text-input widget (gui_textinput.c).                              */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateTextInput_5614D0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                       int y, int width, int height, gui_wndproc callback, int callbackData,
                                       int flags, struct gui_color_scheme *colors, char *initialText, int maxLength);
int __cdecl gui_TextInputWndProc_5616B6(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                        int param5, int param6, int param7);
void __cdecl gui_DrawTextInput_561912(struct gui_window *window, struct gui_textinput_data *inputData,
                                      struct rect_xywh *clipRect, char paintFlags);
int __cdecl gui_TextInputKeyHandler_561C0D(struct gui_window *window, struct gui_textinput_data *inputData, int key);
void __cdecl gui_TextInputClick_56206A(struct gui_window *window, struct gui_textinput_data *inputData, int mouseX,
                                       int mouseY, int buttons);

/** List-box payload (binary struct, 88 B). */
struct gui_listbox_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    struct gui_color_scheme *colors;
    int callbackData;
    char *headerText;
    char **itemStrings;
    int selectedIndex;
    int itemCount;
    int columns;
    int headerHotkey;
    int headerHeight;
    int listTop;
    int listAreaX;
    int listAreaY;
    int listAreaW;
    int listAreaH;
    int itemX;
    int itemY;
    int itemW;
    int itemH;
    int itemStride;
};
_Static_assert(sizeof(struct gui_listbox_data) == 88, "gui_listbox_data must be 88 bytes");
_Static_assert(offsetof(struct gui_listbox_data, priority) == 0x00, "gui_listbox_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_listbox_data, _pad0) == 0x01, "gui_listbox_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_listbox_data, callback) == 0x04, "gui_listbox_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_listbox_data, widgetFlags) == 0x08, "gui_listbox_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_listbox_data, colors) == 0x0C, "gui_listbox_data.colors @ 0x0C");
_Static_assert(offsetof(struct gui_listbox_data, callbackData) == 0x10, "gui_listbox_data.callbackData @ 0x10");
_Static_assert(offsetof(struct gui_listbox_data, headerText) == 0x14, "gui_listbox_data.headerText @ 0x14");
_Static_assert(offsetof(struct gui_listbox_data, itemStrings) == 0x18, "gui_listbox_data.itemStrings @ 0x18");
_Static_assert(offsetof(struct gui_listbox_data, selectedIndex) == 0x1C, "gui_listbox_data.selectedIndex @ 0x1C");
_Static_assert(offsetof(struct gui_listbox_data, itemCount) == 0x20, "gui_listbox_data.itemCount @ 0x20");
_Static_assert(offsetof(struct gui_listbox_data, columns) == 0x24, "gui_listbox_data.columns @ 0x24");
_Static_assert(offsetof(struct gui_listbox_data, headerHotkey) == 0x28, "gui_listbox_data.headerHotkey @ 0x28");
_Static_assert(offsetof(struct gui_listbox_data, headerHeight) == 0x2C, "gui_listbox_data.headerHeight @ 0x2C");
_Static_assert(offsetof(struct gui_listbox_data, listTop) == 0x30, "gui_listbox_data.listTop @ 0x30");
_Static_assert(offsetof(struct gui_listbox_data, listAreaX) == 0x34, "gui_listbox_data.listAreaX @ 0x34");
_Static_assert(offsetof(struct gui_listbox_data, listAreaY) == 0x38, "gui_listbox_data.listAreaY @ 0x38");
_Static_assert(offsetof(struct gui_listbox_data, listAreaW) == 0x3C, "gui_listbox_data.listAreaW @ 0x3C");
_Static_assert(offsetof(struct gui_listbox_data, listAreaH) == 0x40, "gui_listbox_data.listAreaH @ 0x40");
_Static_assert(offsetof(struct gui_listbox_data, itemX) == 0x44, "gui_listbox_data.itemX @ 0x44");
_Static_assert(offsetof(struct gui_listbox_data, itemY) == 0x48, "gui_listbox_data.itemY @ 0x48");
_Static_assert(offsetof(struct gui_listbox_data, itemW) == 0x4C, "gui_listbox_data.itemW @ 0x4C");
_Static_assert(offsetof(struct gui_listbox_data, itemH) == 0x50, "gui_listbox_data.itemH @ 0x50");
_Static_assert(offsetof(struct gui_listbox_data, itemStride) == 0x54, "gui_listbox_data.itemStride @ 0x54");

/* ------------------------------------------------------------------ */
/*  List-box widget (gui_listbox.c).                                  */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateListBox_563C10(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                     int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                     struct gui_color_scheme *colors, char *headerText, int headerHotkey,
                                     char **itemStrings, int itemCount, int columns, int selectedIndex);
int __cdecl gui_ListBoxWndProc_563F3B(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                      int param5, int param6, int param7);
void __cdecl gui_DrawListBox_56416D(struct gui_window *window, struct gui_listbox_data *listData,
                                    struct rect_xywh *clipRect);
void __cdecl gui_ListBoxClick_5644BE(struct gui_window *window, struct gui_listbox_data *listData, int mouseX,
                                     int mouseY);

/** Dropdown / combo-box payload (binary struct, 48 B). */
struct gui_dropdown_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    int menuCount;
    char **menuItems;
    int *submenuHotkeys;
    int itemHeight;
    struct gui_window *childButton;
    int selectedItem;
    int comboWidth;
};
_Static_assert(sizeof(struct gui_dropdown_data) == 48, "gui_dropdown_data must be 48 bytes");
_Static_assert(offsetof(struct gui_dropdown_data, priority) == 0x00, "gui_dropdown_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_dropdown_data, _pad0) == 0x01, "gui_dropdown_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_dropdown_data, callback) == 0x04, "gui_dropdown_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_dropdown_data, widgetFlags) == 0x08, "gui_dropdown_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_dropdown_data, callbackData) == 0x0C, "gui_dropdown_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_dropdown_data, colors) == 0x10, "gui_dropdown_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_dropdown_data, menuCount) == 0x14, "gui_dropdown_data.menuCount @ 0x14");
_Static_assert(offsetof(struct gui_dropdown_data, menuItems) == 0x18, "gui_dropdown_data.menuItems @ 0x18");
_Static_assert(offsetof(struct gui_dropdown_data, submenuHotkeys) == 0x1C, "gui_dropdown_data.submenuHotkeys @ 0x1C");
_Static_assert(offsetof(struct gui_dropdown_data, itemHeight) == 0x20, "gui_dropdown_data.itemHeight @ 0x20");
_Static_assert(offsetof(struct gui_dropdown_data, childButton) == 0x24, "gui_dropdown_data.childButton @ 0x24");
_Static_assert(offsetof(struct gui_dropdown_data, selectedItem) == 0x28, "gui_dropdown_data.selectedItem @ 0x28");
_Static_assert(offsetof(struct gui_dropdown_data, comboWidth) == 0x2C, "gui_dropdown_data.comboWidth @ 0x2C");

/* ------------------------------------------------------------------ */
/*  Dropdown / combo widget (gui_dropdown.c).                         */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateDropdown_562160(struct gui_window **outWindow, int priority, struct gui_window *parent, int x,
                                      int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                      struct gui_color_scheme *colors, char *headerText, int headerHotkey,
                                      char **menuItems, int menuCount, int *submenuHotkeys);
int __cdecl gui_DropdownWndProc_562486(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                       int param5, int param6, int param7);
int __cdecl gui_DropdownButtonCallback_562740(struct gui_window *button, int msg, int submsg,
                                              struct gui_window *dropdown, int param4);
int __cdecl gui_ShowPopupMenu_5629D6(struct gui_window *dropdown, struct gui_dropdown_data *dropData,
                                     struct rect_xywh *anchor, int startIndex, int depth, int mouseDriven,
                                     int buttonState);

/** Color-picker payload (binary struct, 308 B; @c selection is the inline
 *  default selection buffer). */
struct gui_colorpicker_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    unsigned char *selectionBuf;
    unsigned char selection[256];
    int gridOffset;
    int cellCount;
    int maxSelected;
    int gridOriginX;
    int gridOriginY;
    int cellPixelW;
    int cellPixelH;
};
_Static_assert(sizeof(struct gui_colorpicker_data) == 308, "gui_colorpicker_data must be 308 bytes");
_Static_assert(offsetof(struct gui_colorpicker_data, priority) == 0x00, "gui_colorpicker_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_colorpicker_data, _pad0) == 0x01, "gui_colorpicker_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_colorpicker_data, callback) == 0x04, "gui_colorpicker_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_colorpicker_data, widgetFlags) == 0x08, "gui_colorpicker_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_colorpicker_data, callbackData) == 0x0C, "gui_colorpicker_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_colorpicker_data, colors) == 0x10, "gui_colorpicker_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_colorpicker_data, selectionBuf) == 0x14, "gui_colorpicker_data.selectionBuf @ 0x14");
_Static_assert(offsetof(struct gui_colorpicker_data, selection) == 0x18, "gui_colorpicker_data.selection @ 0x18");
_Static_assert(offsetof(struct gui_colorpicker_data, gridOffset) == 0x118, "gui_colorpicker_data.gridOffset @ 0x118");
_Static_assert(offsetof(struct gui_colorpicker_data, cellCount) == 0x11C, "gui_colorpicker_data.cellCount @ 0x11C");
_Static_assert(offsetof(struct gui_colorpicker_data, maxSelected) == 0x120, "gui_colorpicker_data.maxSelected @ 0x120");
_Static_assert(offsetof(struct gui_colorpicker_data, gridOriginX) == 0x124, "gui_colorpicker_data.gridOriginX @ 0x124");
_Static_assert(offsetof(struct gui_colorpicker_data, gridOriginY) == 0x128, "gui_colorpicker_data.gridOriginY @ 0x128");
_Static_assert(offsetof(struct gui_colorpicker_data, cellPixelW) == 0x12C, "gui_colorpicker_data.cellPixelW @ 0x12C");
_Static_assert(offsetof(struct gui_colorpicker_data, cellPixelH) == 0x130, "gui_colorpicker_data.cellPixelH @ 0x130");

/* ------------------------------------------------------------------ */
/*  Color-picker widget (stub, gui_dialog_stubs.c).                   */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateColorPicker_563130(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                         int x, int y, int width, int height, gui_wndproc callback, int callbackData,
                                         int flags, struct gui_color_scheme *colors, int gridOffset, int cellCount,
                                         int maxSelected, unsigned char *selectionBuf);

/* ------------------------------------------------------------------ */
/*  Form dialog (stub, gui_dialog_stubs.c).                           */
/* ------------------------------------------------------------------ */

int __cdecl gui_FormDialog_557610(struct gui_color_scheme *colors, struct gui_form_def *formDef);

/* ------------------------------------------------------------------ */
/*  Common dialogs (stubs, gui_dialog_stubs.c).                       */
/* ------------------------------------------------------------------ */

int __cdecl gui_TextInputDialog_559350(struct gui_color_scheme *colors, char *title, int maxLength,
                                       char *outBuffer, char *initialText);
int __cdecl gui_TextInputDialogLarge_55986D(struct gui_color_scheme *colors, char *title, int maxLength,
                                            char *outBuffer, char *initialText);
int __cdecl gui_MessageBox_5598C0(struct gui_color_scheme *colors, char *title, char *btn1Label, char *btn2Label,
                                  char *btn3Label, int btn1Hotkey, int btn2Hotkey, int btn3Hotkey, char *format, ...);
int __cdecl gui_ChoiceDialog_559EB0(struct gui_color_scheme *colors, char *title, int choiceCount,
                                    char **choiceLabels, int *choiceHotkeys);

/* ------------------------------------------------------------------ */
/*  Progress bar (gui_progressbar.c).                                 */
/* ------------------------------------------------------------------ */

/** Progress-bar handle block (16 B, Alloc'd by CreateProgressBar). The
 *  public handle is @c &panel (a @c gui_window **). */
struct gui_progressbar {
    struct gui_window *panel;         /**< +0x00 panel window */
    struct gui_color_scheme *colors;  /**< +0x04 colour scheme */
    int reserved08;                   /**< +0x08 never written or read */
    int cancelPressed;                /**< +0x0C set by the close / cancel callbacks */
};
_Static_assert(sizeof(struct gui_progressbar) == 16, "gui_progressbar must be 16 bytes");
_Static_assert(offsetof(struct gui_progressbar, panel) == 0x00, "gui_progressbar.panel @ 0x00");
_Static_assert(offsetof(struct gui_progressbar, colors) == 0x04, "gui_progressbar.colors @ 0x04");
_Static_assert(offsetof(struct gui_progressbar, reserved08) == 0x08, "gui_progressbar.reserved08 @ 0x08");
_Static_assert(offsetof(struct gui_progressbar, cancelPressed) == 0x0C, "gui_progressbar.cancelPressed @ 0x0C");

struct gui_window **__cdecl gui_CreateProgressBar_557020(struct gui_color_scheme *colors, char *title,
                                                         char *cancelLabel, int cancelHotkey);
int __cdecl gui_UpdateProgressBar_557263(struct gui_window **barHandle, int current, int total, char *format, ...);
int __cdecl gui_DestroyProgressBar_5575D6(struct gui_window **barHandle);

/* ------------------------------------------------------------------ */
/*  Input pump (gui_input.c).                                         */
/* ------------------------------------------------------------------ */

int __cdecl gui_Poll_556C0D(void);
int __cdecl gui_ProcessInput_556C52(int mouseX, int mouseY, int buttons, int keys);
int __cdecl gui_DispatchInput_556C6F(int mouseX, int mouseY, int buttons, int keys);
int __cdecl gui_HitTest_556D4F(struct gui_window *window, int mouseX, int mouseY, int buttons, int prevX,
                               int prevY, int prevButtons);
int __cdecl gui_DispatchHotkey_556F5D(struct gui_window *window, int keyCode);
int __cdecl gui_SetFocus_5675FD(struct gui_window *window);

/** List-dialog shared state (binary struct #701, 32 B). The binary lays
 *  these out as 8 adjacent stack locals in gui_ListDialog and passes
 *  @c &selectedIndex by address to the container WndProc + scrollbar
 *  callback. @c renderCallback yields the item display text. */
struct gui_listdialog_state {
    int selectedIndex;
    int scrollOffset;
    int visibleItems;
    int itemCount;
    int itemPixelHeight;
    char *(__cdecl *renderCallback)(int index);
    struct gui_color_scheme *colors;
    struct gui_window *listWindow;
};
_Static_assert(sizeof(struct gui_listdialog_state) == 32, "gui_listdialog_state must be 32 bytes");
_Static_assert(offsetof(struct gui_listdialog_state, selectedIndex) == 0x00, "gui_listdialog_state.selectedIndex @ 0x00");
_Static_assert(offsetof(struct gui_listdialog_state, scrollOffset) == 0x04, "gui_listdialog_state.scrollOffset @ 0x04");
_Static_assert(offsetof(struct gui_listdialog_state, visibleItems) == 0x08, "gui_listdialog_state.visibleItems @ 0x08");
_Static_assert(offsetof(struct gui_listdialog_state, itemCount) == 0x0C, "gui_listdialog_state.itemCount @ 0x0C");
_Static_assert(offsetof(struct gui_listdialog_state, itemPixelHeight) == 0x10, "gui_listdialog_state.itemPixelHeight @ 0x10");
_Static_assert(offsetof(struct gui_listdialog_state, renderCallback) == 0x14, "gui_listdialog_state.renderCallback @ 0x14");
_Static_assert(offsetof(struct gui_listdialog_state, colors) == 0x18, "gui_listdialog_state.colors @ 0x18");
_Static_assert(offsetof(struct gui_listdialog_state, listWindow) == 0x1C, "gui_listdialog_state.listWindow @ 0x1C");

/* ------------------------------------------------------------------ */
/*  List-selection dialog (stub, gui_dialog_stubs.c).                 */
/* ------------------------------------------------------------------ */

int __cdecl gui_ListDialog_5585A0(struct gui_color_scheme *colors, char *title, int itemCount, int itemHeight,
                                  int *selectedIndex, char *(__cdecl *renderCallback)(int index));

/** Per-field state for the settings dialog (binary struct #703, 40 B).
 *  The binary keeps these as a 10-int block per field; the dialog passes
 *  @c &fields[i] by address to each field widget's callback. */
struct gui_settings_field {
    char *label;
    int *valuePtr;
    int value;
    int minValue;
    int maxValue;
    struct gui_window *scrollbar;
    struct gui_window *textInput;
    int labelHeight;
    int totalHeight;
    struct gui_window *nextWidget;
};
_Static_assert(sizeof(struct gui_settings_field) == 40, "gui_settings_field must be 40 bytes");
_Static_assert(offsetof(struct gui_settings_field, label) == 0x00, "gui_settings_field.label @ 0x00");
_Static_assert(offsetof(struct gui_settings_field, valuePtr) == 0x04, "gui_settings_field.valuePtr @ 0x04");
_Static_assert(offsetof(struct gui_settings_field, value) == 0x08, "gui_settings_field.value @ 0x08");
_Static_assert(offsetof(struct gui_settings_field, minValue) == 0x0C, "gui_settings_field.minValue @ 0x0C");
_Static_assert(offsetof(struct gui_settings_field, maxValue) == 0x10, "gui_settings_field.maxValue @ 0x10");
_Static_assert(offsetof(struct gui_settings_field, scrollbar) == 0x14, "gui_settings_field.scrollbar @ 0x14");
_Static_assert(offsetof(struct gui_settings_field, textInput) == 0x18, "gui_settings_field.textInput @ 0x18");
_Static_assert(offsetof(struct gui_settings_field, labelHeight) == 0x1C, "gui_settings_field.labelHeight @ 0x1C");
_Static_assert(offsetof(struct gui_settings_field, totalHeight) == 0x20, "gui_settings_field.totalHeight @ 0x20");
_Static_assert(offsetof(struct gui_settings_field, nextWidget) == 0x24, "gui_settings_field.nextWidget @ 0x24");

/** Combo-item scratch row for the settings dialog (binary struct #702,
 *  100 B). */
struct gui_settings_combo_item {
    char text[100];
};
_Static_assert(sizeof(struct gui_settings_combo_item) == 100, "gui_settings_combo_item must be 100 bytes");
_Static_assert(offsetof(struct gui_settings_combo_item, text) == 0x00, "gui_settings_combo_item.text @ 0x00");

/* ------------------------------------------------------------------ */
/*  Settings dialog (stub, gui_dialog_stubs.c).                       */
/* ------------------------------------------------------------------ */

int __cdecl gui_SettingsDialog_55A1F0(struct gui_color_scheme *colors, char *title, int fieldCount, ...);

/** Text-editor widget payload (binary struct #691, 92 B header + the
 *  per-line 256-byte slots appended at @c lineData). The widget is a stub
 *  in gui_dialog_stubs.c; the layout is kept for reference. */
#pragma warning(push)
#pragma warning(disable : 4200) /* C11 flexible array member (MSVC extension warning) */
struct gui_texteditor_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    struct gui_color_scheme *colors;
    int callbackData;
    struct gui_window *scrollbar;
    struct gui_window *menuDropdown;
    int maxLines;
    int lineCount;
    int visibleCols;
    int visibleRows;
    int scrollCol;
    int scrollRow;
    int cursorCol;
    int cursorRow;
    int selStartCol;
    int selStartRow;
    int cursorValid;
    int hasFocus;
    int editAreaX;
    int editAreaY;
    int editAreaW;
    int editAreaH;
    char lineData[];
};
_Static_assert(sizeof(struct gui_texteditor_data) == 92, "gui_texteditor_data must be 92 bytes");
_Static_assert(offsetof(struct gui_texteditor_data, priority) == 0x00, "gui_texteditor_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_texteditor_data, _pad0) == 0x01, "gui_texteditor_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_texteditor_data, callback) == 0x04, "gui_texteditor_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_texteditor_data, widgetFlags) == 0x08, "gui_texteditor_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_texteditor_data, colors) == 0x0C, "gui_texteditor_data.colors @ 0x0C");
_Static_assert(offsetof(struct gui_texteditor_data, callbackData) == 0x10, "gui_texteditor_data.callbackData @ 0x10");
_Static_assert(offsetof(struct gui_texteditor_data, scrollbar) == 0x14, "gui_texteditor_data.scrollbar @ 0x14");
_Static_assert(offsetof(struct gui_texteditor_data, menuDropdown) == 0x18, "gui_texteditor_data.menuDropdown @ 0x18");
_Static_assert(offsetof(struct gui_texteditor_data, maxLines) == 0x1C, "gui_texteditor_data.maxLines @ 0x1C");
_Static_assert(offsetof(struct gui_texteditor_data, lineCount) == 0x20, "gui_texteditor_data.lineCount @ 0x20");
_Static_assert(offsetof(struct gui_texteditor_data, visibleCols) == 0x24, "gui_texteditor_data.visibleCols @ 0x24");
_Static_assert(offsetof(struct gui_texteditor_data, visibleRows) == 0x28, "gui_texteditor_data.visibleRows @ 0x28");
_Static_assert(offsetof(struct gui_texteditor_data, scrollCol) == 0x2C, "gui_texteditor_data.scrollCol @ 0x2C");
_Static_assert(offsetof(struct gui_texteditor_data, scrollRow) == 0x30, "gui_texteditor_data.scrollRow @ 0x30");
_Static_assert(offsetof(struct gui_texteditor_data, cursorCol) == 0x34, "gui_texteditor_data.cursorCol @ 0x34");
_Static_assert(offsetof(struct gui_texteditor_data, cursorRow) == 0x38, "gui_texteditor_data.cursorRow @ 0x38");
_Static_assert(offsetof(struct gui_texteditor_data, selStartCol) == 0x3C, "gui_texteditor_data.selStartCol @ 0x3C");
_Static_assert(offsetof(struct gui_texteditor_data, selStartRow) == 0x40, "gui_texteditor_data.selStartRow @ 0x40");
_Static_assert(offsetof(struct gui_texteditor_data, cursorValid) == 0x44, "gui_texteditor_data.cursorValid @ 0x44");
_Static_assert(offsetof(struct gui_texteditor_data, hasFocus) == 0x48, "gui_texteditor_data.hasFocus @ 0x48");
_Static_assert(offsetof(struct gui_texteditor_data, editAreaX) == 0x4C, "gui_texteditor_data.editAreaX @ 0x4C");
_Static_assert(offsetof(struct gui_texteditor_data, editAreaY) == 0x50, "gui_texteditor_data.editAreaY @ 0x50");
_Static_assert(offsetof(struct gui_texteditor_data, editAreaW) == 0x54, "gui_texteditor_data.editAreaW @ 0x54");
_Static_assert(offsetof(struct gui_texteditor_data, editAreaH) == 0x58, "gui_texteditor_data.editAreaH @ 0x58");
_Static_assert(offsetof(struct gui_texteditor_data, lineData) == 0x5C, "gui_texteditor_data.lineData @ 0x5C");
#pragma warning(pop)

/* ------------------------------------------------------------------ */
/*  Text editor widget (stub, gui_dialog_stubs.c).                    */
/* ------------------------------------------------------------------ */

int __cdecl gui_CreateTextEditor_55EB00(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                        int y, int width, int height, gui_wndproc callback, int callbackData,
                                        int flags, struct gui_color_scheme *colors, char *initialText, int maxLines);

/* ------------------------------------------------------------------ */
/*  Edit dialog (stubs, gui_dialog_stubs.c).                          */
/* ------------------------------------------------------------------ */

int __cdecl gui_EditDialog_558F20(struct gui_color_scheme *colors, char *title, int maxLines, char **textPtr,
                                  char *initialText);

/* TextInputDialogMulti (stub, gui_dialog_stubs.c). */
int __cdecl gui_TextInputDialogMulti_559893(struct gui_color_scheme *colors, char *title, int maxLength,
                                            char *outBuffer, char *initialText);

/** File-browser widget payload (binary struct #693, 33092 B). Holds the
 *  widget header, the three navigation child windows (scrollbar / Drives /
 *  Goto) plus the type-filter dropdown, the enumerated drive table, the
 *  grid geometry, the current directory path and the flattened
 *  parent/dir/file entry list. */
struct gui_filebrowser_data {
    char priority;
    char _pad0[3];
    gui_wndproc callback;
    int widgetFlags;
    int callbackData;
    struct gui_color_scheme *colors;
    struct gui_window *scrollbar;
    struct gui_window *btnDrives;
    struct gui_window *btnGoto;
    struct gui_window *filterDropdown;
    int hasFocus;
    struct gui_file_filter *filterSpec;
    int lastActivatedIndex;
    int lastNavigateTime;
    struct directory_drive_entry driveList[26];
    int driveCount;
    struct rect_xywh gridRect;
    char dirPath[200];
    char fileEntries[500][64];
    int parentRowCount;
    int dirEndIndex;
    int totalEntryCount;
    int scrollOffset;
    int selectedIndex;
    int gridCols;
    int gridRows;
    int charHeight;
    int entryWidth;
    int initialized;
};
_Static_assert(sizeof(struct gui_filebrowser_data) == 33092, "gui_filebrowser_data must be 33092 bytes");
_Static_assert(offsetof(struct gui_filebrowser_data, priority) == 0x00, "gui_filebrowser_data.priority @ 0x00");
_Static_assert(offsetof(struct gui_filebrowser_data, _pad0) == 0x01, "gui_filebrowser_data._pad0 @ 0x01");
_Static_assert(offsetof(struct gui_filebrowser_data, callback) == 0x04, "gui_filebrowser_data.callback @ 0x04");
_Static_assert(offsetof(struct gui_filebrowser_data, widgetFlags) == 0x08, "gui_filebrowser_data.widgetFlags @ 0x08");
_Static_assert(offsetof(struct gui_filebrowser_data, callbackData) == 0x0C, "gui_filebrowser_data.callbackData @ 0x0C");
_Static_assert(offsetof(struct gui_filebrowser_data, colors) == 0x10, "gui_filebrowser_data.colors @ 0x10");
_Static_assert(offsetof(struct gui_filebrowser_data, scrollbar) == 0x14, "gui_filebrowser_data.scrollbar @ 0x14");
_Static_assert(offsetof(struct gui_filebrowser_data, btnDrives) == 0x18, "gui_filebrowser_data.btnDrives @ 0x18");
_Static_assert(offsetof(struct gui_filebrowser_data, btnGoto) == 0x1C, "gui_filebrowser_data.btnGoto @ 0x1C");
_Static_assert(offsetof(struct gui_filebrowser_data, filterDropdown) == 0x20, "gui_filebrowser_data.filterDropdown @ 0x20");
_Static_assert(offsetof(struct gui_filebrowser_data, hasFocus) == 0x24, "gui_filebrowser_data.hasFocus @ 0x24");
_Static_assert(offsetof(struct gui_filebrowser_data, filterSpec) == 0x28, "gui_filebrowser_data.filterSpec @ 0x28");
_Static_assert(offsetof(struct gui_filebrowser_data, lastActivatedIndex) == 0x2C, "gui_filebrowser_data.lastActivatedIndex @ 0x2C");
_Static_assert(offsetof(struct gui_filebrowser_data, lastNavigateTime) == 0x30, "gui_filebrowser_data.lastNavigateTime @ 0x30");
_Static_assert(offsetof(struct gui_filebrowser_data, driveList) == 0x34, "gui_filebrowser_data.driveList @ 0x34");
_Static_assert(offsetof(struct gui_filebrowser_data, driveCount) == 0x340, "gui_filebrowser_data.driveCount @ 0x340");
_Static_assert(offsetof(struct gui_filebrowser_data, gridRect) == 0x344, "gui_filebrowser_data.gridRect @ 0x344");
_Static_assert(offsetof(struct gui_filebrowser_data, dirPath) == 0x354, "gui_filebrowser_data.dirPath @ 0x354");
_Static_assert(offsetof(struct gui_filebrowser_data, fileEntries) == 0x41C, "gui_filebrowser_data.fileEntries @ 0x41C");
_Static_assert(offsetof(struct gui_filebrowser_data, parentRowCount) == 0x811C, "gui_filebrowser_data.parentRowCount @ 0x811C");
_Static_assert(offsetof(struct gui_filebrowser_data, dirEndIndex) == 0x8120, "gui_filebrowser_data.dirEndIndex @ 0x8120");
_Static_assert(offsetof(struct gui_filebrowser_data, totalEntryCount) == 0x8124, "gui_filebrowser_data.totalEntryCount @ 0x8124");
_Static_assert(offsetof(struct gui_filebrowser_data, scrollOffset) == 0x8128, "gui_filebrowser_data.scrollOffset @ 0x8128");
_Static_assert(offsetof(struct gui_filebrowser_data, selectedIndex) == 0x812C, "gui_filebrowser_data.selectedIndex @ 0x812C");
_Static_assert(offsetof(struct gui_filebrowser_data, gridCols) == 0x8130, "gui_filebrowser_data.gridCols @ 0x8130");
_Static_assert(offsetof(struct gui_filebrowser_data, gridRows) == 0x8134, "gui_filebrowser_data.gridRows @ 0x8134");
_Static_assert(offsetof(struct gui_filebrowser_data, charHeight) == 0x8138, "gui_filebrowser_data.charHeight @ 0x8138");
_Static_assert(offsetof(struct gui_filebrowser_data, entryWidth) == 0x813C, "gui_filebrowser_data.entryWidth @ 0x813C");
_Static_assert(offsetof(struct gui_filebrowser_data, initialized) == 0x8140, "gui_filebrowser_data.initialized @ 0x8140");

/** Close-button label (empty string, 0x6D00FC). */
extern char gui_CloseButtonLabel_6D00FC[4];

/* ------------------------------------------------------------------ */
/*  File browser + file dialog (stubs) -- Getedit.c.                   */
/* ------------------------------------------------------------------ */

int __cdecl gui_FileDialog_55AF00(struct gui_color_scheme *colors, char *title, char *outPath, char *outFilename,
                                  struct gui_file_filter *filter, char *initialDir, char *initialFilename);
int __cdecl gui_CreateFileBrowser_55BA90(struct gui_window **outWindow, char priority, struct gui_window *parent,
                                         int x, int y, int width, int height, gui_wndproc callback, int callbackData,
                                         int flags, struct gui_color_scheme *colors,
                                         struct gui_file_filter *filterSpec);

#ifdef __cplusplus
}
#endif
