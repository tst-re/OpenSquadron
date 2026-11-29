/**
 * @file FettMain.c
 * @brief The FettMain object file: Fett front-end engine bring-up
 *        (FettMain_Initialize) and shutdown (ShutdownFett), the screen-2 SWE
 *        menu frame loop (FruteLoop) and the per-flag menu subsystem init /
 *        cleanup around it, plus the FCode IsGameInProgress builtin.
 *
 * FruteLoop brings up the menu subsystems (FettMain_MenuInit), picks the menu SLB by
 * game_PauseState (title / config / main-login), starts the menu music (song
 * page 92), queues the SLB for the SWE file-queue loader, then runs the per-
 * frame loop (input poll -> swe_ProcessFrame -> blit) until the engine requests
 * a transition, and finally stops the music and tears the menu down.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\FettMain.c (0x4DBF00..0x4DC5EF).
 */

#include <stdint.h>
#include <string.h>
#include <windows.h>   /* PostMessageA / WM_CLOSE ([WINDOWED-DEV] menu-Quit shutdown) */

#include <math.h>      /* ceil */

#include "game/menu.h"        /* this file's prototypes */
#include "game/frontend.h"
#include "game/init_app.h"    /* game_InitLecShare / game_InitApplication / game_Shutdown_4EA707 */
#include "game/roguepc.h"     /* game_QueueFileOpen_4EBDCA / game_BlitRawScreen_4EB162 */
#include "game/state.h"       /* game_PauseState / game_NextState / MenuLeaveRequested / PauseMenuActive / QuitRequested */
#include "game/display.h"     /* game_DisplayConfig_703544 / game_InitDisplay / game_FreeMaterialTable */
#include "game/module_table.h" /* game_ModuleFlags_658830 */
#include "game/config.h"      /* game_RegisterScriptConstants_4DAA83 */
#include "boot/log.h"         /* app_LogPrintf_587A50 */
#include "controller/controller.h" /* controller_UpdateJoystickAxisMask / SelectPreferredJoystick */
#include "gsys/resource.h"    /* gsys_RegisterResource_586B90 / gsys_UnregisterResource_586D40 */
#include "swe/loop.h"         /* swe_ShutdownView_4EAC5E */
#include "game/settings.h"    /* game_Options_704240 */
#include "snd/snd.h"          /* snd_SendCommand_5933DA */
#include "snd/snd_songpage.h" /* snd_StartSongPageLocked / PageSetVolumeLocked / IsPageHandleValid */
#include "speech/speech.h"    /* speech_TickHook_48B717 */
#include "insane/services.h"  /* insane_Game_708638 vtable (TogglePause) */
#include "insane/timer.h"     /* insane_Timer_708608 vtable (Suspend/Resume) */
#include "boot/app_state.h"   /* app_CmdLineConfig_5F8870 */

/* ------------------------------------------------------------------ */
/*  Cross-namespace edges (resolved at the final exe link).            */
/* ------------------------------------------------------------------ */

/* audio.lib (game.lib has no audio include path -- declare locally, resolved at
 * the final exe link, the game_frontend.c pattern). */
extern int   audio_SetInstrument_45D488(uint16_t program);
extern int   audio_LoadSong_45D4B4(int threadId, int songId);
extern void  audio_FreeSongs_45D624(int songId);
extern void *audio_GetSongData_45D6C0(int songId);

extern void rogueMemory_LogMemoryUsage_4EA1E6(const char *label);
extern void game_PollScreenshotKey_475037(void);   /* sub_475037 */

#include "input/device.h"   /* input_PollAll_586180 / input_DetectDevices_5861B0 */
extern struct input_device_info input_DeviceInfo_704280;   /* input lib (0x704280) */

/* audio.lib (exe link). */
extern void __cdecl audio_Init_45D2B0(void);
extern void __cdecl audio_WaitAndFree_45D440(void);

extern int game_DataResourceId_7051F0;
extern struct app_launch_config app_settings_5F8898;
extern int  rogueMouse_Poll_4E95BE(void);
extern void rogueKeyboard_Update_4E89C5(void);
extern int rogueJoystick_Update_4E83D2(void);
#include "rogue/video.h"   /* rogueVideo_UseBuffer / SpriteTimerCallback / ClearAllSprites / DevSuppressHalSprites */
#include "game/level_state.h"   /* game_SessionState_704940 + field aliases */
/* [CURSOR-DEV] Faithful HAL sprite (cursor) composite wiring (rogue.lib, exe link).
 * DevSuppressHalSprites: 1 = suppress the HAL sprite composite; 0 = run it (enabled for
 * the steady menu loop). DevAbsolutePos: 1 = windowed OS-pointer tracking; 0 = faithful
 * relative DI-delta tracking (fullscreen). */
extern int  rogueMouse_DevAbsolutePos;

extern char hal_ConsumeDirtyFlag_56EAC0(void);
extern void hal_PostQuitAndWait_56EEF0(void);
/* boot.lib lifecycle (boot_lifecycle.c) -- app-close quit event / done signal.
 * Used only for the windowed-mode clean-exit concession in the frame loop. */
extern int  boot_CheckQuitEvent_587FF0(void);
extern void boot_SignalDone_588010(void);
extern void pcCifr_LoadEffectSet_4DE0E0(int slot);
extern int  d3d_WindowedMode_dev;            /* d3d/init.h -- 1=windowed dev, 0=faithful fullscreen */
extern void d3d_PresentWindowed_dev(void);   /* d3d/init.h -- [WINDOWED-DEV] per-frame windowing present (fullscreen no-op) */

/* snd_IsPageHandleValid_59471A -- real in snd.lib (snd_songpage.c), __fastcall
 * (declared in snd/snd_songpage.h, already included). */

extern int game_ThreadIndex_704FF0;

/* insane_Game_708638 (game_vtable) + insane_Timer_708608 (timer_vtable) come
 * from insane/services.h + insane/timer.h. */

/* game_MenuEntryState lives in game_frontend.c (0x704944). */

/* ------------------------------------------------------------------ */
/*  Globals owned here (FettMain.c .data / .bss).                      */
/* ------------------------------------------------------------------ */

/** @brief Mission pause flag consulted on menu entry. Original: mission_PauseFlag (0x704D28).
 *  Storage lives in mission.lib (mission_globals.c) and the canonical type is
 *  a 4-byte int; this TU previously defined a competing 1-byte object, so the
 *  menu-entry tests below saw only the low octet of the shared dword. */
extern int mission_PauseFlag_704D28;
/** @brief Sprite-timer-active flag (1 in the binary's .data); drives the synchronous
 *  per-frame sprite composite in the frame loop. Nothing writes it.
 *  Original: FettMain_RunSpriteTimer_609A10. */
unsigned char FettMain_RunSpriteTimer_609A10 = 1;

/** @brief First-run latch (0x605468, .data 1); cleared by FettMain_Initialize_4DBF00. */
char game_FirstRun_605468 = 1;
/** @brief Restart-pending latch (0x653008, .bss); set by FettMain_MenuShutdown_4DC052,
 *  cleared by FettMain_Initialize_4DBF00. */
char game_RestartPending_653008;

/* Menu SLB names. The decompiler export blanked these .rdata strings; reconstructed to
 * match the FILIO/bundle layout (verified: dev loads "rogue\config\general_P.slb").
 * ROGUE_PATH is the base; the *_P.slb views live directly under ROGUE\ except the
 * config menu which is under ROGUE\CONFIG\. */
static char ROGUE_PATH_605604[]              = "rogue\\";
static char ROGUELOGIN_P_SLB_605574[]        = "rogueLogin_P.slb";
static char ROGUELOGIN_P_SLB_605588[]        = "rogueLogin_P.slb";
static char ROGUELOGIN_P_SLB_6055B0[]        = "rogueLogin_P.slb";
static char ROGUELOGIN_P_SLB_6055F0[]        = "rogueLogin_P.slb";
static char ROGUETITLE2_P_SLB_60559C[]       = "rogueTitle2_P.slb";
static char ROGUETITLE2_P_SLB_6055C4[]       = "rogueTitle2_P.slb";
static char CONFIG_GENERAL_P_SLB_PATH_6055D8[] = "config\\general_P.slb";

/* ShutdownFett log labels (rogueMemory_LogMemoryUsage_4EA1E6). */
static const char FETTMAIN_SHUTDOWNFETT_BEFORE_FETT_MODULE_TERMINATE_6054D8[] = "FettMain ShutdownFett: before Fett module terminate";
static const char FETTMAIN_SHUTDOWNFETT_AFTER_FETT_MODULE_TERMINATE_60550C[]  = "FettMain ShutdownFett: after Fett module terminate";
static const char FETTMAIN_SHUTDOWNFETT_AFTER_FETT_LECSHARE_CLEANUP_605540[]  = "FettMain ShutdownFett: after Fett LecShare cleanup";

/* DATA / DATA2 archive package names (the gsys archive uses '_' for '.';
 * these have no extension). */
static char DATA_6056D0[]  = "data";
static char DATA2_6056D8[] = "data2";

/* ------------------------------------------------------------------ */
/*  FettMain_Initialize_4DBF00                                         */
/* ------------------------------------------------------------------ */

void __cdecl FettMain_Initialize_4DBF00(void)
{
    double colorBytesCeil;
    char *argv[10];
    int argc;

    argc = 1;
    memset(argv, 0, sizeof(argv));
    if (game_FirstRun_605468) {
        game_FirstRun_605468 = 0;
        game_DisplayConfig_703544.screenWidth = app_settings_5F8898.display.xResolution;
        game_DisplayConfig_703544.screenHeight = app_settings_5F8898.display.yResolution;
        game_DisplayConfig_703544.tilesX = 20;
        game_DisplayConfig_703544.tilesY = 20;
        colorBytesCeil = ceil((double)(app_settings_5F8898.display.colorDepth / 8));   /* integer division first */
        game_DisplayConfig_703544.bytesPerPixel = (int)colorBytesCeil;
        /* Byte stores: only the low byte of each int field is written. */
        *(uint8_t *)&game_ModuleFlags_658830.useNativeVideo = 1;
        *(uint8_t *)&game_ModuleFlags_658830.useNativeMemory = 1;
        *(uint8_t *)&game_ModuleFlags_658830.useNativeMouse = 1;
        *(uint8_t *)&game_ModuleFlags_658830.useNativeKeyboard = 1;
        *(uint8_t *)&game_ModuleFlags_658830.useNativeJoystick = 1;
        app_LogPrintf_587A50(
            "===================================================\n"
            "SCOUNDREL PC ---> Version %.3f, (US_Build %d) <---\n\n",
            1.0, 59);
        input_DetectDevices_5861B0(&input_DeviceInfo_704280);
        controller_UpdateJoystickAxisMask_468E90();
        controller_SelectPreferredJoystick_468F07();
        game_RegisterScriptConstants_4DAA83();
        game_InitLecShare_4EA42C(argc, argv);
    } else if (game_RestartPending_653008) {
        game_InitApplication_4EA726(argc, argv, 0);
    }
    game_RestartPending_653008 = 0;
}

/* ------------------------------------------------------------------ */
/*  FettMain_MenuShutdown_4DC052                                       */
/* ------------------------------------------------------------------ */

void __cdecl FettMain_MenuShutdown_4DC052(void)
{
    if (!game_RestartPending_653008) {
        rogueMemory_LogMemoryUsage_4EA1E6(FETTMAIN_SHUTDOWNFETT_BEFORE_FETT_MODULE_TERMINATE_6054D8);
        swe_ShutdownView_4EAC5E();
        rogueMemory_LogMemoryUsage_4EA1E6(FETTMAIN_SHUTDOWNFETT_AFTER_FETT_MODULE_TERMINATE_60550C);
        game_Shutdown_4EA707();
        rogueMemory_LogMemoryUsage_4EA1E6(FETTMAIN_SHUTDOWNFETT_AFTER_FETT_LECSHARE_CLEANUP_605540);
        game_RestartPending_653008 = 1;
    }
}

/* ------------------------------------------------------------------ */
/*  FettMain_FruteLoop_4DC09A                                          */
/* ------------------------------------------------------------------ */

uint16_t FettMain_FruteLoop_4DC09A(unsigned int a1, char initFlags, char a3)
{
    void *songData;
    char  v4;
    unsigned int pageHandle;
    char  buffer[64];
    float deltaTime;

    pageHandle = 0xFFFFFFFFu;
    deltaTime = 0.033333335f;
    v4 = 1;
    /* [CURSOR-DEV] Windowed keeps OS-pointer cursor tracking; fullscreen uses faithful
     * relative DI-delta tracking. */
    rogueMouse_DevAbsolutePos = d3d_WindowedMode_dev ? 1 : 0;
    FettMain_MenuInit_4DC54E(initFlags);
    game_MenuLeaveRequested_703529 = 0;
    game_PauseMenuActive_70352A = 0;
    game_NextState_605464 = 1;
    switch (game_MenuEntryState_704944) {
        case 0:
        case 1:
            goto LABEL_7;
        case 2:
            if (game_ProfileLoaded_704961)
                goto LABEL_38;
LABEL_7:
            if (mission_PauseFlag_704D28 == 5) {
                insane_Game_708638->TogglePause_4DCA3A();
            } else if (game_ProfileLoaded_704961 && mission_PauseFlag_704D28 == 6) {
                game_PauseState_653004 = 3;
            } else if (!game_ProfileLoaded_704961) {
                game_MenuLeaveRequested_703529 = 0;
            }
            if (game_PauseState_653004 == 1)
                strcpy(buffer, ROGUETITLE2_P_SLB_6055C4);
            else if (game_PauseState_653004 == 3)
                strcpy(buffer, CONFIG_GENERAL_P_SLB_PATH_6055D8);
            else
                strcpy(buffer, ROGUELOGIN_P_SLB_6055F0);
            game_PauseState_653004 = 0;
LABEL_20:
            if (!game_FirstBootPass_704960 || !app_CmdLineConfig_5F8870.showFrontend) {
                audio_SetInstrument_45D488(0x1Fu);
                audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 92);
                snd_SendCommand_5933DA(0x7Fu, 0x32u, 0xFEu);
            }
            songData = audio_GetSongData_45D6C0(92);
            pageHandle = snd_StartSongPageLocked_597258(0x1Fu, 0x5Cu, songData, 0);
            snd_SendCommand_5933DA(0x78u, 0xC8u, 0xFDu);
            insane_Timer_708608->Resume_552BE7();
            game_QueueFileOpen_4EBDCA(ROGUE_PATH_605604, buffer, 0);
            rogueMemory_LogMemoryUsage_4EA1E6("FettMain_FruteLoop, before the main loop");
            break;
        case 3:
            strcpy(buffer, ROGUELOGIN_P_SLB_605574);
            goto LABEL_20;
        case 4:
            game_MenuEntryState_704944 = 0;
            FettMain_Initialize_4DBF00();
            strcpy(buffer, ROGUETITLE2_P_SLB_60559C);
            goto LABEL_20;
        case 5:
            game_MenuEntryState_704944 = 0;
            FettMain_Initialize_4DBF00();
            strcpy(buffer, ROGUELOGIN_P_SLB_6055B0);
            goto LABEL_20;
        case 6:
            game_MenuEntryState_704944 = 0;
            FettMain_Initialize_4DBF00();
            strcpy(buffer, ROGUELOGIN_P_SLB_605588);
            goto LABEL_20;
        default:
            goto LABEL_38;
    }
    /* [CURSOR-DEV] Enable the faithful HAL sprite (cursor) composite for the steady
     * frame loop. Deferred to here (past FettMain_MenuInit + the initial screen setup) so
     * the composite does not run against half-initialized sprites during bring-up. It
     * then runs on this (game) thread via the synchronous sprite timer callback
     * (FettMain_RunSpriteTimer_609A10, below) and the BlitLookup save-under path; in windowed the composite
     * lands on the persistent back buffer before the d3d_FlipSurface present, and runs
     * to completion (releasing rogueVideo_Lock) before the present's hal_Lock, so there
     * is no lock nesting. */
    rogueVideo_DevSuppressHalSprites = 0;
    do {
        while (1) {
            /* [WINDOWED-DEV] App-close concession (not a faithful-code path):
             * the shipped menu is fullscreen with no window close box, so the
             * original FettMain frame loop never checked the app quit event --
             * you leave only via a menu action (game_QuitRequested). Windowed
             * mode adds a closeable window: WM_DESTROY -> PostQuitMessage ->
             * boot_Shutdown signals boot_QuitEvent and blocks on boot_DoneEvent.
             * The faithful quit check lives in hal_PresentFrame, but both the
             * windowed (d3d_FlipSurface) and fullscreen (game_BlitRawScreen)
             * present branches below bypass it, so nothing consumed the event
             * and the loop spun forever -- audio kept playing and the process
             * hung. Signal done and leave so the main thread's snd_Shutdown /
             * hal_Shutdown teardown runs (which stops the mixer + kills the DS
             * mix timer) and the process exits. */
            if (boot_CheckQuitEvent_587FF0()) {
                boot_SignalDone_588010();
                /* Not reached -- boot_SignalDone parks this thread until the
                 * process exits. Return value matches the normal contract. */
                return (uint16_t)game_NextState_605464;
            }
            if (game_QuitRequested_703564) {
                snd_PageSetVolumeLocked_594EE1(0, 0x384u, pageHandle, 1);
                while (snd_IsPageHandleValid_59471A(pageHandle))
                    ;
                rogueMemory_LogMemoryUsage_4EA1E6("FettMain_FruteLoop, before final close stuff");
                FettMain_MenuCleanup_4DC4D8(16);
                FettMain_MenuShutdown_4DC052();
                pcCifr_LoadEffectSet_4DE0E0(-1);
                hal_PostQuitAndWait_56EEF0();
                /* [WINDOWED-DEV] hal_PostQuitAndWait is a no-op stub in this
                 * build, so the menu Quit button used to leave the game thread
                 * returning here while the main thread kept pumping a now-dead,
                 * non-rendering window -- the GUI froze and the only way out was
                 * the window X. Drive the same clean shutdown the window-close
                 * path uses: post WM_CLOSE so the main thread leaves its message
                 * loop and runs boot_Shutdown, then signal the boot done-event
                 * (which also parks this thread until ExitProcess reaps it). */
                if (app_Instance_796620.handle)
                    PostMessageA(app_Instance_796620.handle, WM_CLOSE, 0, 0);
                boot_SignalDone_588010();
                /* Binary quit path: returns hal_PostQuitAndWait's EAX residue
                 * (irrelevant -- the app is quitting; boot_SignalDone above
                 * parks this thread anyway). Return game_NextState for a
                 * consistent contract. */
                return (uint16_t)game_NextState_605464;
            }
            input_PollAll_586180();
            rogueMouse_Poll_4E95BE();
            rogueKeyboard_Update_4E89C5();
            rogueJoystick_Update_4E83D2();
            if (game_MenuLeaveRequested_703529) {
                if (!game_PauseMenuActive_70352A)
                    break;
            }
            if (v4)
                rogueVideo_UseBuffer_4E831C(1);
            game_QuitRequested_703564 = (unsigned char)swe_ProcessFrame_4EAC08();   /* byte store of AL */
            if (FettMain_RunSpriteTimer_609A10)
                rogueVideo_SpriteTimerCallback_4E6F13(a1);
            if (v4) {
                rogueVideo_UseBuffer_4E831C(0);
                v4 = 0;
            }
            speech_TickHook_48B717(deltaTime);
            /* Faithful present (FettMain.c:171-172): the full screenBitmap->primary
             * blit fires only on the rare hal_ConsumeDirtyFlag display-reset latch.
             * Per-frame menu updates reach the visible front buffer via the SWE
             * dirty-rect RepaintRect path; the Direct-Blit anim spools straight to the
             * primary and is not overwritten. No page flip (the primary IS the visible
             * front buffer of the flip chain). Runs unchanged in both modes -- the
             * windowed offscreen-back-to-window flip lives at the DDraw layer below. */
            if (hal_ConsumeDirtyFlag_56EAC0())
                game_BlitRawScreen_4EB162();
            /* [WINDOWED-DEV] Windowing-layer present concession, confined to the DDraw
             * layer (d3d_PresentWindowed_dev in d3d_surface.c). No-op in faithful
             * fullscreen (the primary is the visible front buffer, so 2D writes appear
             * immediately and the binary never flips the 2D menu). In the windowed dev
             * build the composed frame lives on the offscreen back buffer and reaches
             * the window only via a d3d_FlipSurface Blt; this hook does that flip once
             * per frame on the game thread, render-semaphore guarded. It deliberately
             * avoids hal_PresentFrame, whose ExecuteCommandList walks the 3D command
             * chain (CLEAR ops) and would clear the back buffer every frame. */
            d3d_PresentWindowed_dev();
            game_PollScreenshotKey_475037();
        }
    } while (!game_MenuLeaveRequested_703529 || game_PauseMenuActive_70352A);
LABEL_38:
    rogueMemory_LogMemoryUsage_4EA1E6("FettMain_FruteLoop, turning off fett temporarily");
    insane_Timer_708608->Suspend_552BBE();
    snd_PageSetVolumeLocked_594EE1(0, 0x320u, pageHandle, 1);
    while (snd_IsPageHandleValid_59471A(pageHandle))
        ;
    /* The binary passes the song-page handle where audio_FreeSongs_45D624
     * expects a song id. */
    audio_FreeSongs_45D624((int)pageHandle);
    FettMain_MenuCleanup_4DC4D8(a3);
    rogueMemory_LogMemoryUsage_4EA1E6("FettMain_FruteLoop, before returning Next_N64 thing");
    if ((game_Options_704240 & 0x20) == 0)
        rogueVideo_ClearAllSprites_4E758A(a1);
    /* Binary 0x4DC45B: mov ax, word ptr [0x605464] -- the normal exit returns
     * (uint16_t)game_NextState_605464 in AX. Seeded to 1 at loop entry, so a
     * menu exit that does not override it proceeds to frontend screen 1
     * (SELECT LEVEL); menu FCode actions set game_NextState for other
     * destinations. */
    return (uint16_t)game_NextState_605464;
}

/* ------------------------------------------------------------------ */
/*  Menu subsystem cleanup / init.                                     */
/* ------------------------------------------------------------------ */

void __cdecl FettMain_MenuCleanup_4DC4D8(char cleanupFlags)
{
    char fullCleanup;

    fullCleanup = cleanupFlags & 0x10;
    if ((cleanupFlags & 0x10) != 0 || (cleanupFlags & 8) != 0)
        speech_Shutdown_48B0D8();
    if (fullCleanup || (cleanupFlags & 4) != 0) {
        audio_WaitAndFree_45D440();
        gsys_UnregisterResource_586D40(game_DataResourceId_7051F0);
        gsys_UnregisterResource_586D40(0xFFFFFFFF);   /* every remaining volume (data2) */
    }
    if (fullCleanup || (cleanupFlags & 2) != 0)
        game_FreeMaterialTable_4DC91A();
}

void __cdecl FettMain_MenuInit_4DC54E(char initFlags)
{
    char fullInit;

    fullInit = initFlags & 0x10;
    if ((initFlags & 0x10) != 0 || (initFlags & 2) != 0)
        game_InitDisplay_4DC5F0();
    if (fullInit || (initFlags & 4) != 0) {
        game_DataResourceId_7051F0 = gsys_RegisterResource_586B90(DATA_6056D0);
        gsys_RegisterResource_586B90(DATA2_6056D8);
        audio_Init_45D2B0();
    }
    if (fullInit || (initFlags & 8) != 0)
        speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
}

int __cdecl FettMain_IsGameInProgress_4DC5D7(void)
{
    return game_PauseState_653004 == 3;
}
