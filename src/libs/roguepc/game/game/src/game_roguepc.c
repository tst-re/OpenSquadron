/**
 * @file game_roguepc.c
 * @brief The RoguePC game object file 0x4EA9F0..0x4EC782: Fett module
 *        bring-up, the forced editor frame, the root-panel / close-button /
 *        editor menu callbacks, the mouse / joystick / keyboard / view-history
 *        / time / disk FCode builtins, the controller detection, the screen
 *        clear and the post-init data-path registration.
 *
 * The swe_* functions of this object file (swe_ShutdownView_4EAC5E,
 * swe_RenderFrame_4EAC82, swe_DispatchMessage_4EB181,
 * swe_ProcessMessages_4EB20C) are in the swe lib; swe_KeyboardRead_4EC10E is
 * in game_swe.c.
 *
 * The view history is a 10-slot ring: game_FileQueueHead_60DB18 is the
 * current entry, game_FileQueueNewest_60DB1C the newest entry still reachable
 * forward, game_FileQueueHighest_60DB20 the highest entry ever queued and
 * game_FileQueueFloor_65964C the lowest entry ViewBackward may return to.
 * Paths live in game_State_658DF0.fileQueuePaths[i % 10] (200 bytes), names
 * in game_FileQueueNames_658A50[i % 10] (64 bytes). All three ring indices
 * start at -1, so the first push uses slot 0.
 *
 * Builtin table flag 1 rows receive &thread->tickContext (script_thread +
 * 0x5480) as a leading argument: threadState[2] is script_thread.yieldFlag
 * (+0x5488).
 *
 * Original source file: unknown (RoguePC game object file, no assert string).
 */

#include <stdint.h>
#include <stdio.h>       /* sprintf */
#include <stdlib.h>      /* _byteswap_ulong, _splitpath */
#include <string.h>      /* strcpy, strcat */

#include "game/roguepc.h"           /* this file's prototypes and globals */
#include "game/state.h"             /* game_State_658DF0, view-history ring, game_PrevInputState_659650 */
#include "game/menu_app.h"          /* swe_SetupDisplay, swe_InitViewSystem, swe_SetCursorFrame, Gui.c editor entries */
#include "game/script_builtins.h"   /* game_SetDiskSwapMessage_50376F */
#include "internal/game_helper_decls.h" /* rogueMouse_HasMoved_4EA013, rogueKeyboard_GetKeyState_4E8D94 */

#include "swe/loop.h"               /* swe_FirstFrame_708600, swe_ShowMenuBar, swe_ToggleScriptsPanel, swe_tick_context */
#include "swe/sobj.h"               /* sobj_* editor commands, sobj_EditorInput, sobj_EvaluateAll */
#include "swe/swe_editor.h"         /* swe_*Dialog_*, swe_LoadSweSet, swe_CursorLoad, swe_FontLoad */
#include "swe/view.h"               /* swe_ClearCurrentView_506421 */
#include "dirtyrect/dirtyrect.h"    /* dirtyrect_* */
#include "database/database.h"      /* database_Init / CloseAll / SortDatabase / FilterDatabase / IndexCreate */
#include "sdbg/sdbg.h"              /* sdbg_ToggleWindow_4F28E8 */
#include "lecshare/log.h"           /* lec_LogMessage_550950 */
#include "insane/services.h"        /* insane_* service slots */
#include "insane/stdfile.h"         /* insane_File_708644 */
#include "insane/bitmap.h"          /* bitmap_Fill_52EDE0, struct insane_bitmap */
#include "insane/bundle.h"          /* bundle_SetConfig_51E765 */
#include "insane/timer.h"          /* struct timer_vtable */
#include "script/service.h"         /* struct insane_script_vtable */
#include "symtable/service.h"       /* struct insane_symtable_vtable (Reset_511AB8) */
#include "polyglot/polyglot.h"      /* struct polyglot_vtable (Load_550E4D) */

/* swe_ResetSoundSlots_503320 (game_swe.c) is declared in game/m12_5c_state.h,
 * which cannot be included next to the headers above (struct app_instance
 * clash), hence the declaration here. */
int __cdecl swe_ResetSoundSlots_503320(void);

/* ------------------------------------------------------------------ */
/*  Object-file data.                                                  */
/* ------------------------------------------------------------------ */

/** @brief CD-ROM check switch (0x60DB0C, .data 1). game_PostInit_4EC466 stores 0
 *  into it inside its if-condition, so the CD-ROM verification never runs. */
unsigned char game_CdCheckEnabled_60DB0C = 1;

/** @brief First-run flag (0x60DB10, .data 1); cleared by game_InitFettModules_4EA9F0. */
int game_FirstRun_60DB10 = 1;

/** @brief lastRenderedFrame of the last editor input pass made by
 *  game_MainWndProc_4EB2D4 (0x60DB14, .data -1). */
int game_LastEditorInputFrame_60DB14 = -1;

/** @brief Empty base directory of "swe.set" (0x659660, .bss). */
static char game_SweSetDir_659660[4];
/** @brief Empty base directory of "startup.s" (0x659664, .bss). */
static char game_StartupScriptDir_659664[4];
/** @brief Empty base directory of the Clone export (0x659668, .bss). */
/** @brief Empty base directory of the Clone import (0x65966C, .bss). */

/** @brief Directory part of the command-line view file (0x658CD8, .bss). */
static char game_CmdFileDir_658CD8[204];
/** @brief File name + extension of the command-line view file (0x658DA8, .bss). */
static char game_CmdFileName_658DA8[72];

static char LANGUAGE_TAB_PATH_60DB28[] = ".\\language.tab";
static char SWE_SET_60DB38[]           = "swe.set";
static char STARTUP_S_60DB40[]         = "startup.s";
static char EC100_NOT_ENOUGH_MEMORY_FOR_DISPLAY_BITMAP_60DB4C[] =
    "EC100: Not Enough memory for display bitmap.";


static char RB_60DD0C[]                  = "rb";
static char PRE_DISK_SWAP_60DD10[]       = "$PRE_DISK_SWAP$";
static char RB_60DD20[]                  = "rb";
static char CACHE_PRE_DISK_SWAP_60DD24[] = "$CACHE_PRE_DISK_SWAP$";
static char RB_60DD48[]                  = "rb";
static char TXT_REINSERT_CD_ERROR_PLEASE_REINSERT_CD_ROM_INTO_DRIVE_THEN_PRESS_ANY_KEY_TO_CONTINUE_60DD4C[] =
    "/TXT_REINSERT_CD/Error:  Please reinsert CD-ROM into drive then press any key to continue.";
static char SOURCE_DIR_60E044[]      = "Source Dir";
static char ROGUE_DATA_PATH_60E050[] = "Rogue\\Data\\";

/* ------------------------------------------------------------------ */
/*  game_InitFettModules_4EA9F0                                         */
/* ------------------------------------------------------------------ */

void __cdecl game_InitFettModules_4EA9F0(int argc, char **argv)
{
    char  drive[64];
    char  extension[64];
    int   screenHeight;
    char *cmdLineFile;
    int   unusedZero;
    int   screenWidth;

    cmdLineFile = 0;
    unusedZero = 0;                     /* dead store: never read */
    (void)unusedZero;
    if (argc > 1 && *argv[1] != '/')
        cmdLineFile = argv[1];
    insane_Polyglot_708648->Load_550E4D(0, LANGUAGE_TAB_PATH_60DB28);
    insane_Video_70861C->GetBounds_4E7B79(&screenWidth, &screenHeight);
    game_State_658DF0.screenRect.width  = 0;
    game_State_658DF0.pendingFilePath   = 0;
    game_State_658DF0.pendingFileName   = 0;
    game_State_658DF0.pendingFileFlags  = 0;
    game_State_658DF0.editorMode        = 0;
    game_State_658DF0.quitRequested     = 0;
    game_State_658DF0.guiInputMode      = 0;
    game_State_658DF0.fullRepaintCount  = 0;
    game_State_658DF0.deselectEnabled   = 1;
    game_State_658DF0.lastRenderedFrame = 0;
    game_State_658DF0.elapsedTimeMs     = 0;
    game_State_658DF0.timingRemainder   = 0;
    game_State_658DF0.startTicks        = insane_Timer_708608->GetTicks_552D58();
    game_State_658DF0.showMenuBar       = 0;
    game_State_658DF0.lastBundleIndex   = 0;
    game_State_658DF0.lastBundleIndex   = game_FindLastBundle_4EC147();   /* waits 1 s with the busy cursor */
    if (game_State_658DF0.lastBundleIndex < 0)
        game_State_658DF0.lastBundleIndex = 0;
    if (insane_Bitmap_70860C->Create_50D2C7(&game_State_658DF0.screenBitmap, screenWidth, screenHeight, -1)) {
        lec_LogMessage_550950(EC100_NOT_ENOUGH_MEMORY_FOR_DISPLAY_BITMAP_60DB4C);
    } else {
        bitmap_Fill_52EDE0(game_State_658DF0.screenBitmap, 0);
        swe_SetupDisplay_5081D0(game_State_658DF0.screenBitmap, game_State_658DF0.editorMode);
        database_Init_503F00();
        swe_ResetSoundSlots_503320();
        swe_InitViewSystem_505FA0();
        swe_LoadSweSet_506282(game_SweSetDir_659660, SWE_SET_60DB38);
        swe_RunStartupScript_5061BD(game_StartupScriptDir_659664, STARTUP_S_60DB40);
        if (game_FirstRun_60DB10)
            game_FirstRun_60DB10 = 0;
        insane_Mouse_708634->Hide_4E9D62();
        game_PostInit_4EC466();
        if (cmdLineFile) {
            _splitpath(cmdLineFile, drive, game_CmdFileDir_658CD8, game_CmdFileName_658DA8, extension);
            strcat(game_CmdFileName_658DA8, extension);   /* name = fname + ext */
            game_QueueFileOpen_4EBDCA(game_CmdFileDir_658CD8, game_CmdFileName_658DA8, 0);
        }
        dirtyrect_FlushAndDump_502F94();
    }
    swe_FirstFrame_708600 = 1;
}

/* ------------------------------------------------------------------ */
/*  Forced frame, repaint request, raw blit.                           */
/* ------------------------------------------------------------------ */

int __cdecl game_ForceFrameUpdate_4EAF35(void)
{
    struct rect_xywh        *rect;
    int                      index;
    int                      count;
    int                      nowTicks;
    struct swe_tick_context  tickContext;

    nowTicks = insane_Timer_708608->GetTicks_552D58();
    if (game_State_658DF0.lastRenderedFrame > 1) {
        game_State_658DF0.elapsedTimeMs += (game_State_658DF0.timingRemainder
                                            + 1000 * (nowTicks - game_State_658DF0.startTicks))
                                         / 1193180;
        game_State_658DF0.timingRemainder = (game_State_658DF0.timingRemainder
                                             + 1000 * (nowTicks - game_State_658DF0.startTicks))
                                          % 1193180;
    }
    game_State_658DF0.startTicks = nowTicks;
    sobj_EvaluateAll_4EED39(
        game_State_658DF0.screenBitmap,
        0,
        game_State_658DF0.elapsedTimeMs,
        game_State_658DF0.showMenuBar);
    sdbg_ToggleWindow_4F28E8();
    if (game_State_658DF0.quitRequested)
        insane_Script_70865C->StopThread_510913(-1);
    tickContext.screenBitmap = game_State_658DF0.screenBitmap;
    tickContext.reserved     = 0;
    tickContext.frameNumber  = ++game_State_658DF0.lastRenderedFrame;
    tickContext.active       = 1;
    tickContext.mouseX       = game_State_658DF0.mouseX;
    tickContext.mouseY       = game_State_658DF0.mouseY;
    tickContext.mouseButtons = game_State_658DF0.mouseButtons;
    insane_Script_70865C->Tick_510C8E(&tickContext, 0);
    if (game_State_658DF0.fullRepaintCount) {
        insane_Gui_708640->RepaintRect_567119(0, 0, 0);
        --game_State_658DF0.fullRepaintCount;
    } else {
        count = dirtyrect_GetCount_50327E();
        for (index = 0; index < count; ++index) {
            rect = dirtyrect_GetRect_503288(index);
            insane_Gui_708640->RepaintRect_567119(0, rect, 0);
        }
    }
    dirtyrect_FlushAndDump_502F94();
    return game_State_658DF0.quitRequested;
}

void __cdecl game_RequestFullRepaint_4EB153(void)
{
    game_State_658DF0.fullRepaintCount = 1;
}

int __cdecl game_BlitRawScreen_4EB162(void)
{
    insane_Video_70861C->Blit_4E7BA9(game_State_658DF0.screenBitmap, 0, 0, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  GUI callbacks.                                                     */
/* ------------------------------------------------------------------ */

int __cdecl game_MainWndProc_4EB2D4(struct gui_window *window, int msg)
{
    (void)window;
    if (msg > 0
        && (msg <= 3 || msg == 15)
        && (game_State_658DF0.showMenuBar || !game_State_658DF0.guiInputMode)
        && game_State_658DF0.lastRenderedFrame != game_LastEditorInputFrame_60DB14) {
        sobj_EditorInput_4EDE73(
            game_State_658DF0.screenBitmap,
            0,
            game_State_658DF0.mouseX,
            game_State_658DF0.mouseY,
            game_State_658DF0.mouseButtons,
            game_State_658DF0.prevMouseButtons,
            game_State_658DF0.elapsedTimeMs,
            game_State_658DF0.showMenuBar,
            &game_State_658DF0.deselectEnabled);
        game_LastEditorInputFrame_60DB14 = game_State_658DF0.lastRenderedFrame;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Graphics, mouse and joystick builtins.                             */
/* ------------------------------------------------------------------ */

int __cdecl game_RefreshRect_4EBC0B(int x, int y, int width, int height)
{
    game_State_658DF0.screenRect.x      = x;
    game_State_658DF0.screenRect.y      = y;
    game_State_658DF0.screenRect.width  = width;
    game_State_658DF0.screenRect.height = height;
    return 0;
}

int __cdecl game_MouseSet_4EBC34(int mode)
{
    game_State_658DF0.guiInputMode = mode == 0;
    return mode == 0;
}

int __cdecl game_MouseGetX_4EBC4C(void)
{
    return game_State_658DF0.mouseX;
}

int __cdecl game_MouseGetY_4EBC56(void)
{
    return game_State_658DF0.mouseY;
}

int __cdecl game_MouseGetZ_4EBC60(void)
{
    return game_State_658DF0.inputZ;
}

int __cdecl game_MouseGetB_4EBC6A(void)
{
    return game_State_658DF0.mouseButtons;
}

int __cdecl game_MouseSetXY_4EBC74(int x, int y)
{
    insane_Mouse_708634->SetPosition_4E9993(x, y, -1);
    return 0;
}

int __cdecl game_MouseDeselectOn_4EBC90(void)
{
    game_State_658DF0.deselectEnabled = 1;
    return 0;
}

int __cdecl game_MouseDeselectOff_4EBCA1(void)
{
    game_State_658DF0.deselectEnabled = 0;
    return 0;
}

int __cdecl game_MouseShow_4EBCB2(void)
{
    insane_Mouse_708634->Show_4E9D03();
    return 0;
}

int __cdecl game_MouseHide_4EBCC1(void)
{
    insane_Mouse_708634->Hide_4E9D62();
    return 0;
}

int __cdecl game_MouseRestore_4EBCD0(void)
{
    insane_Mouse_708634->RestoreVisible_4E9DC1();
    return 0;
}

int __cdecl game_JoystickGetX_4EBCDF(void)
{
    return game_State_658DF0.joystick.x;
}

int __cdecl game_JoystickGetY_4EBCE9(void)
{
    return game_State_658DF0.joystick.y;
}

int __cdecl game_JoystickGetZ_4EBCF3(void)
{
    return game_State_658DF0.joystick.z;
}

int __cdecl game_JoystickGetXRot_4EBCFD(void)
{
    return game_State_658DF0.joystick.xRot;
}

int __cdecl game_JoystickGetYRot_4EBD07(void)
{
    return game_State_658DF0.joystick.yRot;
}

int __cdecl game_JoystickGetZRot_4EBD11(void)
{
    return game_State_658DF0.joystick.zRot;
}

int __cdecl game_JoystickGetPOV_4EBD1B(void)
{
    return game_State_658DF0.joystick.pov;
}

int __cdecl game_JoystickGetB_4EBD25(void)
{
    return game_State_658DF0.joystick.buttons;
}

int __cdecl game_JoystickRead_4EBD2F(void)
{
    int joyBits;

    joyBits = 0;
    if (game_State_658DF0.joystick.x <= 50) {
        if (game_State_658DF0.joystick.x < -50)
            joyBits = 8;
    } else {
        joyBits = 2;
    }
    if (game_State_658DF0.joystick.y <= 50) {
        if (game_State_658DF0.joystick.y < -50)
            joyBits |= 1;               /* byte or on the low byte: the whole operation */
    } else {
        joyBits |= 4;
    }
    if ((game_State_658DF0.joystick.buttons & 1) != 0)
        joyBits |= 0x10;
    if ((game_State_658DF0.joystick.buttons & 2) != 0)
        return joyBits | 0x20;
    return joyBits;
}

/* ------------------------------------------------------------------ */
/*  Exit, view history.                                                */
/* ------------------------------------------------------------------ */

int __cdecl game_ScriptExit_4EBDB6(void)
{
    game_State_658DF0.quitRequested = 1;
    return 1;
}

int __cdecl game_QueueFileOpen_4EBDCA(char *basePath, char *fileName, int flags)
{
    game_FileLoadBusy_658DA4 = 0;
    if ((flags & 2) == 0) {
        game_FileQueueHighest_60DB20 = ++game_FileQueueHead_60DB18;
        game_FileQueueNewest_60DB1C = game_FileQueueHead_60DB18;
    }
    /* head starts at -1, so the first push uses slot 0 */
    strcpy(game_State_658DF0.fileQueuePaths[game_FileQueueHead_60DB18 % 10], basePath);
    strcpy(game_FileQueueNames_658A50[game_FileQueueHead_60DB18 % 10], fileName);
    game_State_658DF0.pendingFilePath  = game_State_658DF0.fileQueuePaths[game_FileQueueHead_60DB18 % 10];
    game_State_658DF0.pendingFileName  = game_FileQueueNames_658A50[game_FileQueueHead_60DB18 % 10];
    game_State_658DF0.pendingFileFlags = flags;
    return 0;
}

int __cdecl game_ViewGoto_4EBE97(int *threadState, char *basePath, char *fileName, int flags)
{
    game_QueueFileOpen_4EBDCA(basePath, fileName, flags);
    threadState[2] = 1;
    return 0;
}

int __cdecl game_ViewForward_4EBEBC(int *threadState, int mode)
{
    if (game_FileQueueNewest_60DB1C <= game_FileQueueHead_60DB18)
        return -1;
    if (mode != -1) {
        ++game_FileQueueHead_60DB18;
        if (mode == 1)
            game_FileQueueFloor_65964C = game_FileQueueHead_60DB18;
        game_State_658DF0.pendingFilePath  = game_State_658DF0.fileQueuePaths[game_FileQueueHead_60DB18 % 10];
        game_State_658DF0.pendingFileName  = game_FileQueueNames_658A50[game_FileQueueHead_60DB18 % 10];
        game_State_658DF0.pendingFileFlags = 1;
        threadState[2] = 1;
    }
    return 0;
}

int __cdecl game_ViewBackward_4EBF4B(int *threadState, int mode)
{
    if (game_FileQueueHead_60DB18 - 1 < game_FileQueueFloor_65964C
        || game_FileQueueHead_60DB18 - 1 <= game_FileQueueNewest_60DB1C - 10) {
        return -1;
    }
    if (mode != -1) {
        --game_FileQueueHead_60DB18;
        if (mode == 1)
            game_FileQueueNewest_60DB1C = game_FileQueueHead_60DB18;
        game_State_658DF0.pendingFilePath  = game_State_658DF0.fileQueuePaths[game_FileQueueHead_60DB18 % 10];
        game_State_658DF0.pendingFileName  = game_FileQueueNames_658A50[game_FileQueueHead_60DB18 % 10];
        game_State_658DF0.pendingFileFlags = 1;
        threadState[2] = 1;
    }
    return 0;
}

int __cdecl game_ViewGetPrev_4EBFF5(char *outBasePath, char *outFileName)
{
    if (game_FileQueueHead_60DB18 - 1 < game_FileQueueFloor_65964C
        || game_FileQueueHead_60DB18 - 1 <= game_FileQueueNewest_60DB1C - 10) {
        return -1;
    }
    if (outBasePath)
        strcpy(outBasePath, game_State_658DF0.fileQueuePaths[(game_FileQueueHead_60DB18 - 1) % 10]);
    if (outFileName)
        strcpy(outFileName, game_FileQueueNames_658A50[(game_FileQueueHead_60DB18 - 1) % 10]);
    return 0;
}

int __cdecl game_ViewGetNext_4EC082(char *outBasePath, char *outFileName, int flags)
{
    if (game_FileQueueNewest_60DB1C <= game_FileQueueHead_60DB18
        && ((flags & 1) == 0 || game_FileQueueHighest_60DB20 <= game_FileQueueHead_60DB18)) {
        return -1;
    }
    if (outBasePath)
        strcpy(outBasePath, game_State_658DF0.fileQueuePaths[(game_FileQueueHead_60DB18 + 1) % 10]);
    if (outFileName)
        strcpy(outFileName, game_FileQueueNames_658A50[(game_FileQueueHead_60DB18 + 1) % 10]);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Keyboard, time and disk builtins.                                  */
/* ------------------------------------------------------------------ */

int __cdecl game_KeyboardReadScanCode_4EC118(void)
{
    return game_State_658DF0.modifierKeys;
}

int __cdecl game_KeyboardGetKeyState_4EC122(int index)
{
    return rogueKeyboard_GetKeyState_4E8D94(index);
}

int __cdecl game_GetTime_4EC133(void)
{
    return game_State_658DF0.elapsedTimeMs;
}

int __cdecl game_GetStartupDisk_4EC13D(void)
{
    return game_State_658DF0.lastBundleIndex;
}

int __cdecl game_FindLastBundle_4EC147(void)
{
    int                       savedCursorFrame;
    void                     *fileHandle;
    struct bundle_disk_header diskHeader;
    int                       i;
    int                       lastBundle;

    lastBundle = -1;
    insane_File_708644->Open_51D360(PRE_DISK_SWAP_60DD10, RB_60DD0C);
    insane_File_708644->Open_51D360(CACHE_PRE_DISK_SWAP_60DD24, RB_60DD20);
    database_CloseAll_50404F();
    for (i = 0; i < 10; ++i) {
        sprintf((char *)&diskHeader, "BUNDLE.%03d", i);   /* diskHeader doubles as the file-name buffer */
        fileHandle = insane_Filio_70863C->Open((char *)&diskHeader, RB_60DD48);
        if (fileHandle) {
            insane_Filio_70863C->Read(fileHandle, &diskHeader, 16);
            insane_Filio_70863C->Seek(fileHandle, 0, 2);      /* Seek(handle, 0, end): result unused */
            if (_byteswap_ulong(diskHeader.totalSize) > _byteswap_ulong(diskHeader.dataSize) + 100)
                lastBundle = i;
            insane_Filio_70863C->Close(fileHandle);
        }
    }
    savedCursorFrame = swe_SetCursorFrame_507178(2);
    insane_Timer_708608->WaitTicks_552D28(1193180);     /* 1 s */
    swe_SetCursorFrame_507178(savedCursorFrame);
    return lastBundle;
}

/* ------------------------------------------------------------------ */
/*  Editor input pass, controller detection, screen clear, post-init.  */
/* ------------------------------------------------------------------ */

void __cdecl game_RunEditorInputPass_4EC2B4(void)
{
    sobj_EditorInput_4EDE73(
        game_State_658DF0.screenBitmap,
        0,
        game_State_658DF0.mouseX,
        game_State_658DF0.mouseY,
        game_State_658DF0.mouseButtons,
        game_State_658DF0.prevMouseButtons,
        game_State_658DF0.elapsedTimeMs,
        game_State_658DF0.showMenuBar,
        &game_State_658DF0.deselectEnabled);
}

int __cdecl game_WhichController_4EC2F6(void)
{
    int joyDirBits;
    int controller;

    controller = -1;
    if (rogueMouse_HasMoved_4EA013()) {
        game_KeyboardActive_60DB24 = 1;
        controller = 1;
    } else if (game_State_658DF0.joystick.x == game_PrevInputState_659650.joystickX
               && game_State_658DF0.joystick.y == game_PrevInputState_659650.joystickY) {
        if (game_State_658DF0.keyCode == 331
            || game_State_658DF0.keyCode == 333
            || game_State_658DF0.keyCode == 328
            || game_State_658DF0.keyCode == 336
            || game_State_658DF0.keyCode == 9
            || game_State_658DF0.keyCode == 13) {
            game_KeyboardActive_60DB24 = 1;
            controller = 2;
        } else if (!game_KeyboardActive_60DB24) {
            joyDirBits = game_JoystickRead_4EBD2F() & ~0x30;   /* button bits removed */
            if (!joyDirBits)
                controller = 0;
        }
    } else {
        game_KeyboardActive_60DB24 = 0;
        controller = 0;
    }
    game_PrevInputState_659650.mouseX    = game_State_658DF0.mouseX;
    game_PrevInputState_659650.mouseY    = game_State_658DF0.mouseY;
    game_PrevInputState_659650.joystickX = game_State_658DF0.joystick.x;
    game_PrevInputState_659650.joystickY = game_State_658DF0.joystick.y;
    return controller;
}

void __cdecl game_ClearScreen_4EC40C(void)
{
    struct rect_xywh blitRect;

    blitRect.x      = 0;
    blitRect.y      = 0;
    blitRect.width  = game_State_658DF0.screenBitmap->width;
    blitRect.height = game_State_658DF0.screenBitmap->height;
    bitmap_Fill_52EDE0(game_State_658DF0.screenBitmap, 0);
    insane_Video_70861C->Blit_4E7BA9(game_State_658DF0.screenBitmap, 0, 0, &blitRect);
}

int __cdecl game_PostInit_4EC466(void)
{
    char rootPath[80];

    game_SetDiskSwapMessage_50376F(
        TXT_REINSERT_CD_ERROR_PLEASE_REINSERT_CD_ROM_INTO_DRIVE_THEN_PRESS_ANY_KEY_TO_CONTINUE_60DD4C);
    game_CdCheckEnabled_60DB0C = 0;     /* the CD-ROM check block is unreachable */
    if (!insane_Registry_708628->GetValue2_552720(SOURCE_DIR_60E044, (unsigned char *)rootPath, 80)) {
        strcat(rootPath, ROGUE_DATA_PATH_60E050);
        bundle_SetConfig_51E765(6, rootPath, 0);
    }
    return 0;
}
