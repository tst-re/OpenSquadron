/**
 * @file gui_dialog_stubs.c
 * @brief Stubs for the modal dialogs and editor widgets of the SWE GUI (file browser, text editor, form,
 *        list, settings, choice and message dialogs, colour picker). Only the layout editor opens them,
 *        and it is not part of the playable build. They stay in the GUI vtables; each returns -1 (cancelled).
 */
#pragma warning(disable : 4100) /* stubs ignore their parameters */
#include "gui_internal.h"

int __cdecl gui_ChoiceDialog_559EB0(struct gui_color_scheme *colors, char *title, int choiceCount, char **choiceLabels, int *choiceHotkeys)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_CreateColorPicker_563130(struct gui_window **outWindow, char priority, struct gui_window *parent, int x, int y, int width, int height, gui_wndproc callback, int callbackData, int flags, struct gui_color_scheme *colors, int gridOffset, int cellCount, int maxSelected, unsigned char *selectionBuf)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_CreateFileBrowser_55BA90(struct gui_window **outWindow, char priority, struct gui_window *parent, int x, int y, int width, int height, gui_wndproc callback, int callbackData, int flags, struct gui_color_scheme *colors, struct gui_file_filter *filterSpec)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_CreateTextEditor_55EB00(struct gui_window **outWindow, char priority, struct gui_window *parent, int x, int y, int width, int height, gui_wndproc callback, int callbackData, int flags, struct gui_color_scheme *colors, char *initialText, int maxLines)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_EditDialog_558F20(struct gui_color_scheme *colors, char *title, int maxLines, char **textPtr, char *initialText)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_FileDialog_55AF00(struct gui_color_scheme *colors, char *title, char *outPath, char *outFilename, struct gui_file_filter *filter, char *initialDir, char *initialFilename)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_FormDialog_557610(struct gui_color_scheme *colors, struct gui_form_def *formDef)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_ListDialog_5585A0(struct gui_color_scheme *colors, char *title, int itemCount, int itemHeight, int *selectedIndex, char *(__cdecl *renderCallback)(int index))
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_MessageBox_5598C0(struct gui_color_scheme *colors, char *title, char *btn1Label, char *btn2Label, char *btn3Label, int btn1Hotkey, int btn2Hotkey, int btn3Hotkey, char *format, ...)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_SettingsDialog_55A1F0(struct gui_color_scheme *colors, char *title, int fieldCount, ...)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_TextInputDialogLarge_55986D(struct gui_color_scheme *colors, char *title, int maxLength, char *outBuffer, char *initialText)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_TextInputDialogMulti_559893(struct gui_color_scheme *colors, char *title, int maxLength, char *outBuffer, char *initialText)
{
    /* STUB */
    return -1;   /* cancelled */
}

int __cdecl gui_TextInputDialog_559350(struct gui_color_scheme *colors, char *title, int maxLength, char *outBuffer, char *initialText)
{
    /* STUB */
    return -1;   /* cancelled */
}
