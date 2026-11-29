/**
 * @file swe_loop.c
 * @brief SWE per-frame loop -- the live-menu gate.
 *
 * Faithful 1:1 ports from @c View.c. Slice 1 landed the loop's leaves (the
 * message dispatch/drain pair, the VIEW_LOOP script runner, the editor
 * menu-bar + "Scripts Disabled" panel toggles); slice 2 adds the frame-loop
 * core (@c swe_ProcessFrame / @c swe_RenderFrame / @c swe_FrameAndLoadPending
 * / @c swe_LoadView), which couples to the @c game_State_658DF0 global
 * (game.lib, ABOVE swe.lib -- resolved at the exe).
 *
 * Reverse / sibling edges (game.lib + the gui editor live ABOVE swe.lib;
 * lecshare below) are declared @c extern and resolve at the consuming exe,
 * mirroring the swe<->slnk circular precedent:
 *   - @c game_FileLoadBusy_658DA4 / @c game_MenuBar_6B0624 (game.lib)
 *   - @c lec_ReadMessage_5509C2 (lecshare.lib)
 *
 * The DEBUG_BOX dispatch (@c swe_DispatchMessage) and the editor scripts
 * panel (@c swe_ToggleScriptsPanel) are dev/editor-only: gated off at runtime
 * (@c swe_DebugEnabled == 0, @c swe_ScriptsDisabledPanel == 0). The gui-service slots
 * in services.h are narrowed placeholders, so the panel calls go through
 * local fn-ptr casts matching the real call shape.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 */

#include <stdint.h>     /* intptr_t */
#include <string.h>     /* strcpy, strcat */
#include <time.h>       /* clock, clock_t */

#include "swe/loop.h"
#include "swe/sobj.h"           /* sobj_FindByName, sobj_EvaluateAll, sobj_CountInstances */
#include "swe/view.h"           /* swe_ScriptLoop, swe_LayerScript*, swe_ParseSLBFile */
#include "dirtyrect/dirtyrect.h"      /* dirtyrect_* */
#include "insane/services.h"    /* insane_Script, insane_Gui, insane_Timer, insane_Mouse... */
#include "insane/timer.h"       /* struct timer_vtable */
#include "script/service.h"     /* struct insane_script_vtable */
#include "lecshare/log.h"       /* lec_ReadMessage_5509C2 */
#include "game/state.h"         /* struct game_state, game_State_658DF0 */
#include "swe/swe_scripts.h"    /* swe_ReleaseAllScripts / swe_DestroyMenuBar */
#include "database/database.h"  /* database_Shutdown */
#include "insane/bitmap.h"      /* insane_bitmap Free service */
#include "game/menu_app.h"      /* game_MenuBar_6B0624 */
#include "rogue/input.h"        /* rogueKeyboard_GetModifierKey_4E8D47 */
#include "sdbg/sdbg.h"          /* sdbg_ToggleWindow_4F28E8 */
#include "boot/log.h"           /* app_LogPrintf_587A50 */

/* ------------------------------------------------------------------ */
/*  Loop-state globals (swe-owned).                                    */
/* ------------------------------------------------------------------ */

int  swe_FirstFrame_708600;
/* swe_ScriptsDisabledPanel_6AE730 is defined in swe_scripts_globals.c. */
int  swe_FileLoadBusy_6AE958;
char swe_DebugEnabled_659648;

/* ------------------------------------------------------------------ */
/*  Reverse / sibling edges (resolved at the exe).                     */
/* ------------------------------------------------------------------ */

/* game_FileLoadBusy_658DA4: game/state.h; game_MenuBar_6B0624: game/menu_app.h;
 * rogueKeyboard_GetModifierKey_4E8D47: rogue/input.h; sdbg_ToggleWindow_4F28E8:
 * sdbg/sdbg.h; app_LogPrintf_587A50: boot/log.h. */

/* ------------------------------------------------------------------ */
/*  String-literal globals (kept verbatim from the binary).            */
/* ------------------------------------------------------------------ */

static char DEBUG_BOX_60DB7C[10]          = "debug_box";
static char asc_60DB88[2]                 = "\n";
static char F02_SCRIPTS_DISABLED_61A124[] = "^f02Scripts Disabled";

//----- (004EB181) --------------------------------------------------------
void __cdecl swe_DispatchMessage_4EB181(const char *message)
{
    struct sobj_instance *instance;

    if (!game_FileLoadBusy_658DA4 && swe_DebugEnabled_659648) {
        game_FileLoadBusy_658DA4 = 1;
        instance = sobj_FindByName_4EF02A(DEBUG_BOX_60DB7C);
        if (instance) {
            sobj_SetProperty_4ECD46(instance, 258, 1, 1, 0, 0);
            sobj_SetProperty_4ECD46(instance, 261, -16777216, 0, 0, 0);
            sobj_SetProperty_4ECD46(instance, 2, (int)(intptr_t)message, 0, 0, 0);
        }
    }
}

//----- (004EB20C) --------------------------------------------------------
void __cdecl swe_ProcessMessages_4EB20C(char *directMsg)
{
    int i;
    char message[800];
    const char *src;
    const char *Sourcea;

    if (directMsg) {
        swe_DispatchMessage_4EB181(directMsg);
    } else {
        src = lec_ReadMessage_5509C2(0);
        if (src) {
            strcpy(message, src);
            for (i = 0; i < 8; ++i) {
                Sourcea = lec_ReadMessage_5509C2(0);
                if (Sourcea) {
                    strcat(message, asc_60DB88);
                    strcat(message, Sourcea);
                }
            }
            swe_DispatchMessage_4EB181(message);
            swe_ToggleScriptsPanel_506940(0);
        }
    }
}

//----- (005068A1) --------------------------------------------------------
int swe_RunLoopScripts_5068A1(void)
{
    int result;
    int i;

    while (swe_FileLoadBusy_6AE958)
        insane_Timer_708608->WaitTicks_552D28(39772);
    result = insane_Script_70865C->IsParamRunning_510FDB(102);
    if (!result && !swe_ScriptsDisabledPanel_6AE730) {
        if (swe_ScriptLoop_6AE6AC)
            result = insane_Script_70865C->Execute_510881(swe_ScriptLoop_6AE6AC, 102);
        for (i = 0; i < swe_LayerCount_6AE6B4; ++i) {
            result = i;
            /* The decompiler export renders the index as the literal [102]
               (reusing the tickId constant); the EXE disassembly at 0x506924
               shows [ecx*4 + 0x6AE6E0] with ecx = i -- so the faithful index
               is [i], and 102 is only the tickId argument. */
            if (swe_LayerScriptLoop_6AE6E0[i])
                result = insane_Script_70865C->Execute_510881(swe_LayerScriptLoop_6AE6E0[i], 102);
        }
    }
    return result;
}

//----- (0050845F) --------------------------------------------------------
void __cdecl swe_ShowMenuBar_50845F(int show)
{
    if (show)
        insane_Gui_708640->MoveWindow_567827(game_MenuBar_6B0624, 0, 0, 0);
    else
        insane_Gui_708640->MoveWindow_567827(game_MenuBar_6B0624, 0, -18, 0);
}

//----- (005069E6) --------------------------------------------------------
int __cdecl swe_ScriptsPanelCallback_5069E6(int window, int msgId, int param)
{
    (void)window;
    if (msgId == 5 && param == 30)
        insane_Gui_708640->DestroyWindow_566ABD(&swe_ScriptsDisabledPanel_6AE730);
    return 0;
}

//----- (00506940) --------------------------------------------------------
void __cdecl swe_ToggleScriptsPanel_506940(int mode)
{
    if (mode == 2)
        mode = swe_ScriptsDisabledPanel_6AE730 == NULL;
    if (mode) {
        if (!swe_ScriptsDisabledPanel_6AE730)
            insane_Gui_708640->CreatePanel_565C70(
                &swe_ScriptsDisabledPanel_6AE730, 1, 0, 20, 20, 150, 20,
                (gui_wndproc)&swe_ScriptsPanelCallback_5069E6, 0, 589824, 0, 0,
                F02_SCRIPTS_DISABLED_61A124);
        insane_Gui_708640->InvalidateRect_566EE7(
            swe_ScriptsDisabledPanel_6AE730, 0, 0);
        insane_Gui_708640->RepaintRect_567119(
            swe_ScriptsDisabledPanel_6AE730, 0, 0);
    } else if (swe_ScriptsDisabledPanel_6AE730) {
        insane_Gui_708640->DestroyWindow_566ABD(
            &swe_ScriptsDisabledPanel_6AE730);
    }
}

/* ================================================================== */
/*  The frame-loop core.                                               */
/* ================================================================== */

//----- (004EAC08) --------------------------------------------------------
int __cdecl swe_ProcessFrame_4EAC08(void)
{
    if (game_State_658DF0.quitRequested)
        return 1;
    swe_RunLoopScripts_5068A1();
    swe_FrameAndLoadPending_4EB0AC(0);
    if (swe_FirstFrame_708600) {
        game_State_658DF0.showMenuBar = sobj_CountInstances_4EDB86() == 0;
        swe_ShowMenuBar_50845F(game_State_658DF0.showMenuBar);
        swe_FirstFrame_708600 = 0;
    }
    return 0;
}

//----- (004EAC82) --------------------------------------------------------
int __cdecl swe_RenderFrame_4EAC82(int inputFlags)
{
    int v3;
    int guiInputMode;
    struct rect_xywh *rect;
    int index;
    int count;
    struct swe_tick_context tickContext;

    if (game_State_658DF0.quitRequested)
        insane_Script_70865C->StopThread_510913(-1);
    tickContext.screenBitmap = game_State_658DF0.screenBitmap;
    tickContext.reserved = 0;
    tickContext.frameNumber = ++game_State_658DF0.lastRenderedFrame;
    tickContext.active = 1;
    tickContext.mouseX = game_State_658DF0.mouseX;
    tickContext.mouseY = game_State_658DF0.mouseY;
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
    if (game_State_658DF0.screenRect.width > 0 && game_State_658DF0.screenRect.height > 0) {
        dirtyrect_AddRectMerge_50309C(&game_State_658DF0.screenRect);
        game_State_658DF0.screenRect.width = 0;
    }
    game_State_658DF0.prevMouseButtons = game_State_658DF0.mouseButtons;
    insane_Mouse_708634->GetState_4E9E6F(
        &game_State_658DF0.mouseX,
        &game_State_658DF0.mouseY,
        &game_State_658DF0.mouseButtons,
        0);
    rogueMouse_GetWheel_4E9F82(&game_State_658DF0.inputZ, 0);
    rogueJoystick_GetAxes_4E8885(
        &game_State_658DF0.joystick.x,
        &game_State_658DF0.joystick.y,
        &game_State_658DF0.joystick.z,
        &game_State_658DF0.joystick.xRot,
        &game_State_658DF0.joystick.yRot,
        &game_State_658DF0.joystick.zRot,
        &game_State_658DF0.joystick.pov,
        &game_State_658DF0.joystick.buttons);
    game_State_658DF0.keyCode = insane_Keyboard_70864C->GetKey_4E8CFA(0);
    game_State_658DF0.modifierKeys = rogueKeyboard_GetModifierKey_4E8D47(1);
    if ((inputFlags & 1) != 0) {
        guiInputMode = game_State_658DF0.guiInputMode;
        game_State_658DF0.guiInputMode = 1;
        game_State_658DF0.keyCode = insane_Gui_708640->ProcessInput_556C52(
                                        game_State_658DF0.mouseX,
                                        game_State_658DF0.mouseY,
                                        game_State_658DF0.mouseButtons,
                                        game_State_658DF0.keyCode);
        game_State_658DF0.guiInputMode = guiInputMode;
    } else {
        game_State_658DF0.keyCode = insane_Gui_708640->ProcessInput_556C52(
                                        game_State_658DF0.mouseX,
                                        game_State_658DF0.mouseY,
                                        game_State_658DF0.mouseButtons,
                                        game_State_658DF0.keyCode);
    }
    swe_ProcessMessages_4EB20C(0);
    v3 = insane_Timer_708608->GetTicks_552D58();
    if (game_State_658DF0.lastRenderedFrame > 1) {
        /* 1193180 == the PIT tick frequency. The remainder is carried so the
           integer ms accumulation stays exact across frames. */
        game_State_658DF0.elapsedTimeMs += (game_State_658DF0.timingRemainder
                                            + 1000 * (v3 - game_State_658DF0.startTicks))
                                         / 1193180;
        game_State_658DF0.timingRemainder = (game_State_658DF0.timingRemainder
                                             + 1000 * (v3 - game_State_658DF0.startTicks))
                                          % 1193180;
    }
    game_State_658DF0.startTicks = v3;
    sobj_EvaluateAll_4EED39(
        game_State_658DF0.screenBitmap,
        0,
        game_State_658DF0.elapsedTimeMs,
        game_State_658DF0.showMenuBar);
    sdbg_ToggleWindow_4F28E8();
    return game_State_658DF0.quitRequested;
}

//----- (004EB0AC) --------------------------------------------------------
int __cdecl swe_FrameAndLoadPending_4EB0AC(int inputFlags)
{
    int result;
    /* The original leaves ArgList/Source uninitialised on the no-pending
       path; init to 0 for /W4 (they are assigned before use when a load
       fires). */
    char *ArgList = 0;
    char *Source = 0;

    result = swe_RenderFrame_4EAC82(inputFlags);
    if (game_State_658DF0.pendingFilePath && game_State_658DF0.pendingFileName) {
        Source = game_State_658DF0.pendingFilePath;
        ArgList = game_State_658DF0.pendingFileName;
        game_State_658DF0.pendingFileName = 0;
        game_State_658DF0.pendingFilePath = 0;
        game_State_658DF0.lastRenderedFrame = 0;
        if ((game_State_658DF0.pendingFileFlags & 1) != 0) {
            game_State_658DF0.elapsedTimeMs = 100000;
        } else {
            game_State_658DF0.elapsedTimeMs = 0;
            game_State_658DF0.timingRemainder = 0;
            /* GetTicks takes no args; the decompiler (ArgList, Source) are
               argument residue -- dropped. */
            game_State_658DF0.startTicks = insane_Timer_708608->GetTicks_552D58();
        }
        return swe_LoadView_506620(Source, ArgList);
    }
    return result;
}

//----- (00506620) --------------------------------------------------------
int __cdecl swe_LoadView_506620(char *basePath, char *fileName)
{
    int v4;
    clock_t v5;
    int v6;
    int j;
    int i;

    if (swe_ScriptsDisabledPanel_6AE730) {
LABEL_15:
        v5 = clock();
        v6 = swe_ParseSLBFile_506B4F(basePath, fileName, 0, 0);
        if (!v6) {
            v4 = (int)(clock() - v5);
            app_LogPrintf_587A50("Time to load %s: %1.3f\n", fileName, v4 / 1000.0);
            insane_Mouse_708634->Show_4E9D03();
            if (!swe_ScriptsDisabledPanel_6AE730) {
                for (i = 0; i < swe_LayerCount_6AE6B4; ++i) {
                    if (swe_LayerScriptEnter_6AE6B8[i])
                        insane_Script_70865C->Execute_510881(swe_LayerScriptEnter_6AE6B8[i], 101);
                }
                if (swe_ScriptEnter_6AE6A8)
                    insane_Script_70865C->Execute_510881(swe_ScriptEnter_6AE6A8, 101);
            }
            swe_RenderFrame_4EAC82(1);
        }
        return v6;
    }
    if (!swe_ScriptExit_6AE6B0) {
LABEL_7:
        for (j = 0; j < swe_LayerCount_6AE6B4; ++j) {
            if (swe_LayerScriptExit_6AE708[j]) {
                insane_Script_70865C->Execute_510881(swe_LayerScriptExit_6AE708[j], 103);
                while (!swe_RenderFrame_4EAC82(1)) {
                    if (!insane_Script_70865C->IsParamRunning_510FDB(103))
                        goto LABEL_14;
                }
                return -1;
            }
LABEL_14:
            ;
        }
        goto LABEL_15;
    }
    insane_Script_70865C->Execute_510881(swe_ScriptExit_6AE6B0, 103);
    while (!swe_RenderFrame_4EAC82(1)) {
        if (!insane_Script_70865C->IsParamRunning_510FDB(103))
            goto LABEL_7;
    }
    return -1;
}

int swe_ShutdownView_4EAC5E(void)
{
    swe_ReleaseAllScripts_506146();
    database_Shutdown_503F46();
    swe_DestroyMenuBar_50841B();
    return insane_Bitmap_70860C->Free_50DAE8(&game_State_658DF0.screenBitmap);
}
