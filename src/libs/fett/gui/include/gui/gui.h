/**
 * @file gui.h
 * @brief Public surface of the SWE widget toolkit (the in-binary @c gui
 *        module).
 *
 * The @c gui module is the desktop-windowing kit of the SWE (SweetView)
 * layout editor. The playable build uses its windows and panels (root
 * panel, menu bar, splash and debug panels); the modal dialogs are stubs
 * (gui_dialog_stubs.c). It is NOT the runtime menu renderer (menus
 * render through @c sobj + the SCROBJECT type drivers). It publishes
 * three LecShare services: @c LECMODULE=insane_gui (lifecycle),
 * @c GUI=insane (the 42-slot @ref gui_vtable) and @c DIALOG=insane (the
 * 13-slot @ref gui_dialog_vtable).
 *
 * Original module: Window.c / Winobj.c (F:\\btm\\INSANE\\source\\WINDOW).
 *
 * This header declares the canonical @c gui_window layout (the binary's
 * 164-byte struct #680) plus the module entry points and the published
 * vtable globals. The full per-function declarations live in the
 * internal header @c gui_internal.h.
 */
#pragma once

#include <stddef.h> /* offsetof */
#include <stdint.h>

#include "insane/services.h" /* gui_vtable + service vtables + lec_share */
#include "insane/bitmap.h"   /* insane_bitmap, rect_xywh */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

struct gui_window;

/* gui_wndproc (the message procedure type) is defined in insane/services.h next to gui_vtable. */

/**
 * @brief Desktop window object (binary struct #680, 164 bytes).
 *
 * @c node (list_node: prev/next) links the window into its parent's child
 * list; @c children is an embedded @c list_head (bi-sentinel) holding this
 * window's own children (@c children.first = first child, @c children.last =
 * last child).
 *
 * Original: gui_window (Winobj.c).
 */
struct gui_window {
    struct list_node  node;             /**< +0x00 window list node (prev/next) */
    struct insane_bitmap *rootBitmap;   /**< +0x08 owning opaque bitmap (composite target) */
    struct rect_xywh local;           /**< +0x0C local-space rect */
    struct rect_xywh screen;          /**< +0x1C screen-space rect */
    struct rect_xywh clientLocal;     /**< +0x2C client rect (local) */
    struct rect_xywh clientScreen;    /**< +0x3C client rect (screen) */
    void *extraData;                    /**< +0x4C per-widget data blob (== &this[1]) */
    gui_wndproc callback;               /**< +0x50 message procedure */
    struct list_head  children;         /**< +0x54 child list (first child = children.first, last = children.last) */
    struct gui_window *parent;          /**< +0x64 owning parent window */
    struct insane_bitmap *bitmapHandle; /**< +0x68 this window's own bitmap (NULL if transparent) */
    int posX;                           /**< +0x6C resolved position x */
    int posY;                           /**< +0x70 resolved position y */
    int sizeW;                          /**< +0x74 resolved width */
    int sizeH;                          /**< +0x78 resolved height */
    int origX;                          /**< +0x7C as-created x (pre-AdjustCoords) */
    int origY;                          /**< +0x80 as-created y */
    int origW;                          /**< +0x84 as-created width */
    int origH;                          /**< +0x88 as-created height */
    int userData;                       /**< +0x8C callback user data */
    int flags;                          /**< +0x90 window flags */
    int marginTop;                      /**< +0x94 */
    int marginBottom;                   /**< +0x98 */
    int marginLeft;                     /**< +0x9C */
    int marginRight;                    /**< +0xA0 */
};
_Static_assert(sizeof(struct gui_window) == 164, "gui_window must be 164 bytes");
_Static_assert(offsetof(struct gui_window, node) == 0x00, "gui_window.node @ 0x00");
_Static_assert(offsetof(struct gui_window, rootBitmap) == 0x08, "gui_window.rootBitmap @ 0x08");
_Static_assert(offsetof(struct gui_window, local) == 0x0C, "gui_window.local @ 0x0C");
_Static_assert(offsetof(struct gui_window, screen) == 0x1C, "gui_window.screen @ 0x1C");
_Static_assert(offsetof(struct gui_window, clientLocal) == 0x2C, "gui_window.clientLocal @ 0x2C");
_Static_assert(offsetof(struct gui_window, clientScreen) == 0x3C, "gui_window.clientScreen @ 0x3C");
_Static_assert(offsetof(struct gui_window, extraData) == 0x4C, "gui_window.extraData @ 0x4C");
_Static_assert(offsetof(struct gui_window, callback) == 0x50, "gui_window.callback @ 0x50");
_Static_assert(offsetof(struct gui_window, children) == 0x54, "gui_window.children @ 0x54");
_Static_assert(offsetof(struct gui_window, parent) == 0x64, "gui_window.parent @ 0x64");
_Static_assert(offsetof(struct gui_window, bitmapHandle) == 0x68, "gui_window.bitmapHandle @ 0x68");
_Static_assert(offsetof(struct gui_window, posX) == 0x6C, "gui_window.posX @ 0x6C");
_Static_assert(offsetof(struct gui_window, posY) == 0x70, "gui_window.posY @ 0x70");
_Static_assert(offsetof(struct gui_window, sizeW) == 0x74, "gui_window.sizeW @ 0x74");
_Static_assert(offsetof(struct gui_window, sizeH) == 0x78, "gui_window.sizeH @ 0x78");
_Static_assert(offsetof(struct gui_window, origX) == 0x7C, "gui_window.origX @ 0x7C");
_Static_assert(offsetof(struct gui_window, origY) == 0x80, "gui_window.origY @ 0x80");
_Static_assert(offsetof(struct gui_window, origW) == 0x84, "gui_window.origW @ 0x84");
_Static_assert(offsetof(struct gui_window, origH) == 0x88, "gui_window.origH @ 0x88");
_Static_assert(offsetof(struct gui_window, userData) == 0x8C, "gui_window.userData @ 0x8C");
_Static_assert(offsetof(struct gui_window, flags) == 0x90, "gui_window.flags @ 0x90");
_Static_assert(offsetof(struct gui_window, marginTop) == 0x94, "gui_window.marginTop @ 0x94");
_Static_assert(offsetof(struct gui_window, marginBottom) == 0x98, "gui_window.marginBottom @ 0x98");
_Static_assert(offsetof(struct gui_window, marginLeft) == 0x9C, "gui_window.marginLeft @ 0x9C");
_Static_assert(offsetof(struct gui_window, marginRight) == 0xA0, "gui_window.marginRight @ 0xA0");

/**
 * @brief 8-byte palette-index colour scheme (binary struct #681).
 *
 * Original: gui_color_scheme.
 */
struct gui_color_scheme {
    uint8_t highlight;
    uint8_t shadow;
    uint8_t background;
    uint8_t darkFill;
    uint8_t textColor;
    uint8_t textAlt;
    uint8_t focusedText;
    uint8_t focusBg;
};
_Static_assert(sizeof(struct gui_color_scheme) == 8, "gui_color_scheme must be 8 bytes");
_Static_assert(offsetof(struct gui_color_scheme, highlight) == 0x00, "gui_color_scheme.highlight @ 0x00");
_Static_assert(offsetof(struct gui_color_scheme, shadow) == 0x01, "gui_color_scheme.shadow @ 0x01");
_Static_assert(offsetof(struct gui_color_scheme, background) == 0x02, "gui_color_scheme.background @ 0x02");
_Static_assert(offsetof(struct gui_color_scheme, darkFill) == 0x03, "gui_color_scheme.darkFill @ 0x03");
_Static_assert(offsetof(struct gui_color_scheme, textColor) == 0x04, "gui_color_scheme.textColor @ 0x04");
_Static_assert(offsetof(struct gui_color_scheme, textAlt) == 0x05, "gui_color_scheme.textAlt @ 0x05");
_Static_assert(offsetof(struct gui_color_scheme, focusedText) == 0x06, "gui_color_scheme.focusedText @ 0x06");
_Static_assert(offsetof(struct gui_color_scheme, focusBg) == 0x07, "gui_color_scheme.focusBg @ 0x07");

/**
 * @brief 13-slot DIALOG service vtable (binary struct #746).
 *
 * A tail-subset of @ref gui_vtable (the dialog/progress entry points).
 *
 * Original: gui_dialog_vtable.
 */
/* Slot shapes are the cdecl shapes of the gui_* definitions, identical to the matching
 * gui_vtable slots (the binary passes an unused value in EBX for several of these; it
 * has no C counterpart and is not part of the slot). */
struct gui_file_filter;
struct gui_form_def;
struct gui_dialog_vtable {
    int(__cdecl *FileDialog_55AF00)(struct gui_color_scheme *colors, char *title, char *outPath, char *outFilename,
                                     struct gui_file_filter *filter, char *initialDir, char *initialFilename);
    int(__cdecl *SettingsDialog_55A1F0)(struct gui_color_scheme *colors, char *title, int fieldCount, ...);
    int(__cdecl *ChoiceDialog_559EB0)(struct gui_color_scheme *colors, char *title, int choiceCount,
                                       char **choiceLabels, int *choiceHotkeys);
    int(__cdecl *MessageBox_5598C0)(struct gui_color_scheme *colors, char *title, char *btn1Label, char *btn2Label,
                                     char *btn3Label, int btn1Hotkey, int btn2Hotkey, int btn3Hotkey, char *format,
                                     ...);
    int(__cdecl *TextInputDialog_559350)(struct gui_color_scheme *colors, char *title, int maxLength, char *outBuffer,
                                         char *initialText);
    int(__cdecl *TextInputDialogLarge_55986D)(struct gui_color_scheme *colors, char *title, int maxLength,
                                              char *outBuffer, char *initialText);
    int(__cdecl *TextInputDialogMulti_559893)(struct gui_color_scheme *colors, char *title, int maxLength,
                                              char *outBuffer, char *initialText);
    int(__cdecl *EditDialog_558F20)(struct gui_color_scheme *colors, char *title, int maxLines, char **textPtr,
                                     char *initialText);
    int(__cdecl *ListDialog_5585A0)(struct gui_color_scheme *colors, char *title, int itemCount, int itemHeight,
                                     int *selectedIndex, char *(__cdecl *renderCallback)(int index));
    int(__cdecl *FormDialog_557610)(struct gui_color_scheme *colors, struct gui_form_def *formDef);
    struct gui_window **(__cdecl *CreateProgressBar_557020)(struct gui_color_scheme *colors, char *title,
                                                            char *cancelLabel, int cancelHotkey);
    int(__cdecl *UpdateProgressBar_557263)(struct gui_window **barHandle, int current, int total, char *format, ...);
    int(__cdecl *DestroyProgressBar_5575D6)(struct gui_window **barHandle);
};
_Static_assert(sizeof(struct gui_dialog_vtable) == 52, "gui_dialog_vtable must be 52 bytes");
_Static_assert(offsetof(struct gui_dialog_vtable, FileDialog_55AF00) == 0x00, "gui_dialog_vtable.FileDialog_55AF00 @ 0x00");
_Static_assert(offsetof(struct gui_dialog_vtable, SettingsDialog_55A1F0) == 0x04, "gui_dialog_vtable.SettingsDialog_55A1F0 @ 0x04");
_Static_assert(offsetof(struct gui_dialog_vtable, ChoiceDialog_559EB0) == 0x08, "gui_dialog_vtable.ChoiceDialog_559EB0 @ 0x08");
_Static_assert(offsetof(struct gui_dialog_vtable, MessageBox_5598C0) == 0x0C, "gui_dialog_vtable.MessageBox_5598C0 @ 0x0C");
_Static_assert(offsetof(struct gui_dialog_vtable, TextInputDialog_559350) == 0x10, "gui_dialog_vtable.TextInputDialog_559350 @ 0x10");
_Static_assert(offsetof(struct gui_dialog_vtable, TextInputDialogLarge_55986D) == 0x14, "gui_dialog_vtable.TextInputDialogLarge_55986D @ 0x14");
_Static_assert(offsetof(struct gui_dialog_vtable, TextInputDialogMulti_559893) == 0x18, "gui_dialog_vtable.TextInputDialogMulti_559893 @ 0x18");
_Static_assert(offsetof(struct gui_dialog_vtable, EditDialog_558F20) == 0x1C, "gui_dialog_vtable.EditDialog_558F20 @ 0x1C");
_Static_assert(offsetof(struct gui_dialog_vtable, ListDialog_5585A0) == 0x20, "gui_dialog_vtable.ListDialog_5585A0 @ 0x20");
_Static_assert(offsetof(struct gui_dialog_vtable, FormDialog_557610) == 0x24, "gui_dialog_vtable.FormDialog_557610 @ 0x24");
_Static_assert(offsetof(struct gui_dialog_vtable, CreateProgressBar_557020) == 0x28, "gui_dialog_vtable.CreateProgressBar_557020 @ 0x28");
_Static_assert(offsetof(struct gui_dialog_vtable, UpdateProgressBar_557263) == 0x2C, "gui_dialog_vtable.UpdateProgressBar_557263 @ 0x2C");
_Static_assert(offsetof(struct gui_dialog_vtable, DestroyProgressBar_5575D6) == 0x30, "gui_dialog_vtable.DestroyProgressBar_5575D6 @ 0x30");

struct gui_form_def;

/**
 * @brief A FileDialog filter spec: default index + up to 20 "*.ext" filters.
 *
 * Original: gui_file_filter (typelib).
 */
struct gui_file_filter {
    int   defaultIndex;
    int   filterCount;
    char *filters[20];
};
_Static_assert(sizeof(struct gui_file_filter) == 88, "gui_file_filter must be 88 bytes");
_Static_assert(offsetof(struct gui_file_filter, defaultIndex) == 0x00, "gui_file_filter.defaultIndex @ 0x00");
_Static_assert(offsetof(struct gui_file_filter, filterCount) == 0x04, "gui_file_filter.filterCount @ 0x04");
_Static_assert(offsetof(struct gui_file_filter, filters) == 0x08, "gui_file_filter.filters @ 0x08");

/**
 * @brief One control in a @ref gui_form_def (binary struct, 92 bytes).
 *
 * @c type: 0 button, 1 spinner, 2 combo/list, 4 dropdown, 6 label,
 * 7 shape, 8 text input. Original: gui_form_control.
 */
struct gui_form_control {
    int type;
    int *valuePtr;
    char *label;
    int labelX;
    int labelY;
    int x;
    int y;
    int width;
    int height;
    int minValue;
    int maxValue;
    int field_2C;
    int field_30;
    int flags;
    char **items;
    int itemCount;
    int columns;
    int hotkey;
    struct gui_window *widget;
    struct gui_window *auxWidget;
    struct gui_form_def *formDef;
    struct gui_color_scheme *colors;
    int field_58;
};
_Static_assert(sizeof(struct gui_form_control) == 92, "gui_form_control must be 92 bytes");
_Static_assert(offsetof(struct gui_form_control, type) == 0x00, "gui_form_control.type @ 0x00");
_Static_assert(offsetof(struct gui_form_control, valuePtr) == 0x04, "gui_form_control.valuePtr @ 0x04");
_Static_assert(offsetof(struct gui_form_control, label) == 0x08, "gui_form_control.label @ 0x08");
_Static_assert(offsetof(struct gui_form_control, labelX) == 0x0C, "gui_form_control.labelX @ 0x0C");
_Static_assert(offsetof(struct gui_form_control, labelY) == 0x10, "gui_form_control.labelY @ 0x10");
_Static_assert(offsetof(struct gui_form_control, x) == 0x14, "gui_form_control.x @ 0x14");
_Static_assert(offsetof(struct gui_form_control, y) == 0x18, "gui_form_control.y @ 0x18");
_Static_assert(offsetof(struct gui_form_control, width) == 0x1C, "gui_form_control.width @ 0x1C");
_Static_assert(offsetof(struct gui_form_control, height) == 0x20, "gui_form_control.height @ 0x20");
_Static_assert(offsetof(struct gui_form_control, minValue) == 0x24, "gui_form_control.minValue @ 0x24");
_Static_assert(offsetof(struct gui_form_control, maxValue) == 0x28, "gui_form_control.maxValue @ 0x28");
_Static_assert(offsetof(struct gui_form_control, field_2C) == 0x2C, "gui_form_control.field_2C @ 0x2C");
_Static_assert(offsetof(struct gui_form_control, field_30) == 0x30, "gui_form_control.field_30 @ 0x30");
_Static_assert(offsetof(struct gui_form_control, flags) == 0x34, "gui_form_control.flags @ 0x34");
_Static_assert(offsetof(struct gui_form_control, items) == 0x38, "gui_form_control.items @ 0x38");
_Static_assert(offsetof(struct gui_form_control, itemCount) == 0x3C, "gui_form_control.itemCount @ 0x3C");
_Static_assert(offsetof(struct gui_form_control, columns) == 0x40, "gui_form_control.columns @ 0x40");
_Static_assert(offsetof(struct gui_form_control, hotkey) == 0x44, "gui_form_control.hotkey @ 0x44");
_Static_assert(offsetof(struct gui_form_control, widget) == 0x48, "gui_form_control.widget @ 0x48");
_Static_assert(offsetof(struct gui_form_control, auxWidget) == 0x4C, "gui_form_control.auxWidget @ 0x4C");
_Static_assert(offsetof(struct gui_form_control, formDef) == 0x50, "gui_form_control.formDef @ 0x50");
_Static_assert(offsetof(struct gui_form_control, colors) == 0x54, "gui_form_control.colors @ 0x54");
_Static_assert(offsetof(struct gui_form_control, field_58) == 0x58, "gui_form_control.field_58 @ 0x58");

/**
 * @brief A FormDialog definition (binary struct, 48 bytes).
 *
 * Original: gui_form_def.
 */
struct gui_form_def {
    int field_00;
    int field_04;
    int panelX;
    int panelY;
    int panelW;
    int panelH;
    char *title;
    int(__cdecl *userCallback)(struct insane_bitmap *bitmap, struct rect_xywh *widgetRect, int controlIndex);
    int controlCount;
    struct gui_form_control *controls;
    struct gui_window *parentPanel;
    int result;
};
_Static_assert(sizeof(struct gui_form_def) == 48, "gui_form_def must be 48 bytes");
_Static_assert(offsetof(struct gui_form_def, field_00) == 0x00, "gui_form_def.field_00 @ 0x00");
_Static_assert(offsetof(struct gui_form_def, field_04) == 0x04, "gui_form_def.field_04 @ 0x04");
_Static_assert(offsetof(struct gui_form_def, panelX) == 0x08, "gui_form_def.panelX @ 0x08");
_Static_assert(offsetof(struct gui_form_def, panelY) == 0x0C, "gui_form_def.panelY @ 0x0C");
_Static_assert(offsetof(struct gui_form_def, panelW) == 0x10, "gui_form_def.panelW @ 0x10");
_Static_assert(offsetof(struct gui_form_def, panelH) == 0x14, "gui_form_def.panelH @ 0x14");
_Static_assert(offsetof(struct gui_form_def, title) == 0x18, "gui_form_def.title @ 0x18");
_Static_assert(offsetof(struct gui_form_def, userCallback) == 0x1C, "gui_form_def.userCallback @ 0x1C");
_Static_assert(offsetof(struct gui_form_def, controlCount) == 0x20, "gui_form_def.controlCount @ 0x20");
_Static_assert(offsetof(struct gui_form_def, controls) == 0x24, "gui_form_def.controls @ 0x24");
_Static_assert(offsetof(struct gui_form_def, parentPanel) == 0x28, "gui_form_def.parentPanel @ 0x28");
_Static_assert(offsetof(struct gui_form_def, result) == 0x2C, "gui_form_def.result @ 0x2C");

/* ------------------------------------------------------------------ */
/*  Published service vtables (defined in gui_module.c).               */
/* ------------------------------------------------------------------ */

/** LECMODULE=insane_gui lifecycle vtable (Init/Shutdown/Startup/Cleanup). */
extern struct lec_module_vtable gui_ModuleVtable_63A3C0;
/** GUI=insane service (42 slots). */
extern struct gui_vtable gui_GuiVtable_63A3D0;
/** DIALOG=insane service (13 slots). */
extern struct gui_dialog_vtable gui_DialogVtable_63A478;

/* ------------------------------------------------------------------ */
/*  Module lifecycle entry points.                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize the GUI module.
 * @param share LecShare dispatch table.
 * @param param Module config pointer (passed back to GetService).
 * @return 0.
 * @details Zeroes module state, stores the @c lec_share + config pointers, and registers the LECMODULE
 *          / GUI / DIALOG services.
 */
int __cdecl gui_Init_556710(struct lec_share *share, void *param);
/**
 * @brief Shut down the GUI module (deregister DIALOG / GUI / LECMODULE).
 * @return The result of the LECMODULE UnregisterService call.
 */
int __cdecl gui_Shutdown_556777(void);
/**
 * @brief Acquire the 8 dependent services and create the root window.
 * @return 0 on success, -1 on a missing dependency, else the InitRoot error.
 * @details All eight GetService calls run first; then each missing service logs a diagnostic and fails
 *          with -1, in BITMAP .. VIDEO order. The root covers the display bounds with font 0.
 *
 * Quirk: the original pushes a fourth argument (0) to InitRoot (5569AE .. 5569BF add esp,10h), which
 *        InitRoot does not read; the port passes three.
 */
int __cdecl gui_Startup_5567AE(void);
/**
 * @brief Release all acquired services and destroy the root window.
 *
 * Quirk: ReleaseService is called for all eight slots unconditionally, also for services that were
 *        never acquired (NULL).
 */
void __cdecl gui_Cleanup_5569C6(void);
/**
 * @brief Create the root window and initialize font metrics.
 * @param fontId Default font handle.
 * @param screenWidth Root window width.
 * @param screenHeight Root window height.
 * @return 0 on success, or the CreateWindow error code.
 * @details Reference-counted: only the first call builds the root (a nested call returns 0 without
 *          touching it).
 *
 * Quirk: the reference count stays incremented when CreateWindow fails, so a later call returns 0
 *        without a root.
 * Original: Window.c
 */
int __cdecl gui_InitRoot_556A62(int fontId, int screenWidth, int screenHeight);
/**
 * @brief Destroy the root window and free the clipboard buffer.
 * @details Reference-counted (mirror of gui_InitRoot).
 *
 * Original: Window.c
 */
void __cdecl gui_ShutdownRoot_556B39(void);
/**
 * @brief Set the current GUI font and update glyph metrics.
 * @param fontId New font handle.
 * @return Glyph height for the new font.
 */
int __cdecl gui_SetFont_556BAE(int fontId);
/**
 * @brief Get the current GUI font handle.
 * @return gui_Font_72B520.
 */
int __cdecl gui_GetFont_556BF7(void);

#ifdef __cplusplus
}
#endif
