/**
 * @file roguepc.h
 * @brief The RoguePC game object file (0x4EA9F0..0x4EC782, game_roguepc.c):
 *        Fett module bring-up, the forced SWE frame, the root-panel /
 *        menu-bar window callback, the mouse / joystick / keyboard / view /
 *        time / disk FCode builtins, the controller detection and the
 *        post-init data-path registration.
 *
 * The swe_* functions of the same object file (swe_ShutdownView_4EAC5E,
 * swe_RenderFrame_4EAC82, swe_DispatchMessage_4EB181,
 * swe_ProcessMessages_4EB20C) are in the swe lib (swe/loop.h);
 * swe_KeyboardRead_4EC10E is in game_swe.c (game/menu_app.h).
 *
 * Original source file: unknown (RoguePC game object file, no assert string).
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

struct gui_window;

/* ------------------------------------------------------------------ */
/*  Bring-up and frame.                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Brings up the game side of the SWE runtime: screen bitmap, GUI root panel and menu bar, database, view
 *        system, swe set, startup script, then queues the command-line view.
 * @param argc Command-line argument count.
 * @param argv Command-line arguments; argv[1] = optional view file to open.
 */
void __cdecl game_InitFettModules_4EA9F0(int argc, char **argv);

/**
 * @brief One SWE frame (object evaluation + render) without input polling; returns quitRequested.
 */
int __cdecl game_ForceFrameUpdate_4EAF35(void);

/**
 * @brief game_State_658DF0.fullRepaintCount = 1.
 */
void __cdecl game_RequestFullRepaint_4EB153(void);

/**
 * @brief gra_BlitRawScreen builtin.
 */
int __cdecl game_BlitRawScreen_4EB162(void);

/* ------------------------------------------------------------------ */
/*  GUI callbacks (registered by swe_SetupDisplay_5081D0).             */
/* ------------------------------------------------------------------ */

/**
 * @brief Window procedure of the GUI root panel and of the menu bar: feeds mouse and key
 *        messages into the SWE object input (sobj_EditorInput) once per rendered frame.
 * @param window Target window (not read).
 * @param msg GUI message id.
 * @return 0.
 * @details For msg 1 (button press), 2 (mouse move), 3 (key) and 15 (button release), when (showMenuBar
 *          || !guiInputMode) and lastRenderedFrame != game_LastEditorInputFrame_60DB14:
 *          sobj_EditorInput(screenBitmap, NULL, mouseX, mouseY, mouseButtons, prevMouseButtons,
 *          elapsedTimeMs, showMenuBar, &deselectEnabled), then game_LastEditorInputFrame_60DB14 =
 *          lastRenderedFrame. Same call as game_RunEditorInputPass_4EC2B4.
 */
int __cdecl game_MainWndProc_4EB2D4(struct gui_window *window, int msg);

/* ------------------------------------------------------------------ */
/*  FCode builtins.                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief gra_RefreshRect.
 */
int __cdecl game_RefreshRect_4EBC0B(int x, int y, int width, int height);

/**
 * @brief Script builtin ctl_MouseSet(mode): guiInputMode = (mode == 0).
 * @param mode 0 = GUI input mode on, non-zero = off.
 * @return The new guiInputMode (1 or 0).
 * @details guiInputMode != 0 keeps the mouse with the GUI: game_MainWndProc_4EB2D4 then skips the
 *          SWE object input unless showMenuBar is set. FCode builtin: ctl_MouseSet, 1 argument.
 */
int __cdecl game_MouseSet_4EBC34(int mode);
/**
 * @brief ctl_MouseGetX.
 */
int __cdecl game_MouseGetX_4EBC4C(void);
/**
 * @brief ctl_MouseGetY.
 */
int __cdecl game_MouseGetY_4EBC56(void);
/**
 * @brief ctl_MouseGetZ.
 */
int __cdecl game_MouseGetZ_4EBC60(void);
/**
 * @brief ctl_MouseGetB.
 */
int __cdecl game_MouseGetB_4EBC6A(void);
/**
 * @brief ctl_MouseSetXY.
 */
int __cdecl game_MouseSetXY_4EBC74(int x, int y);
/**
 * @brief ctl_MouseDeselectOn.
 */
int __cdecl game_MouseDeselectOn_4EBC90(void);
/**
 * @brief ctl_MouseDeselectOff.
 */
int __cdecl game_MouseDeselectOff_4EBCA1(void);
/**
 * @brief ctl_MouseShow.
 */
int __cdecl game_MouseShow_4EBCB2(void);
/**
 * @brief ctl_MouseHide.
 */
int __cdecl game_MouseHide_4EBCC1(void);
/**
 * @brief ctl_MouseRestore.
 */
int __cdecl game_MouseRestore_4EBCD0(void);

/**
 * @brief ctl_JoystickGetX.
 */
int __cdecl game_JoystickGetX_4EBCDF(void);
/**
 * @brief ctl_JoystickGetY.
 */
int __cdecl game_JoystickGetY_4EBCE9(void);
/**
 * @brief ctl_JoystickGetZ.
 */
int __cdecl game_JoystickGetZ_4EBCF3(void);
/**
 * @brief ctl_JoystickGetXRot.
 */
int __cdecl game_JoystickGetXRot_4EBCFD(void);
/**
 * @brief ctl_JoystickGetYRot.
 */
int __cdecl game_JoystickGetYRot_4EBD07(void);
/**
 * @brief ctl_JoystickGetZRot.
 */
int __cdecl game_JoystickGetZRot_4EBD11(void);
/**
 * @brief ctl_JoystickGetPOV.
 */
int __cdecl game_JoystickGetPOV_4EBD1B(void);
/**
 * @brief ctl_JoystickGetB.
 */
int __cdecl game_JoystickGetB_4EBD25(void);
/**
 * @brief ctl_JoystickRead: JOY_* bit mask.
 */
int __cdecl game_JoystickRead_4EBD2F(void);

/**
 * @brief Exit builtin: quitRequested = 1.
 */
int __cdecl game_ScriptExit_4EBDB6(void);

/**
 * @brief Pushes a view (basePath, fileName) onto the 10-slot view history ring and makes it the pending
 *        view that swe_FrameAndLoadPending_4EB0AC loads on the next frame.
 * @param basePath Directory of the view (copied, no length check).
 * @param fileName View file name (copied, no length check).
 * @param flags Bit 0: start at time 100000 ms; bit 1: replace the current slot (no push).
 * @return 0.
 */
int __cdecl game_QueueFileOpen_4EBDCA(char *basePath, char *fileName, int flags);

/**
 * @brief Script builtin ViewGoto(basePath, fileName, flags): game_QueueFileOpen_4EBDCA(basePath,
 *        fileName, flags), then threadState[2] = 1 (yield the script thread).
 * @param threadState Builtin context: points to script_thread.tickContext (offset 0x5480);
 *       threadState[2] is script_thread.yieldFlag.
 * @param basePath View directory.
 * @param fileName View file name.
 * @param flags See game_QueueFileOpen_4EBDCA.
 * @return 0.
 * @details FCode builtin: ViewGoto, 3 arguments, table flag 1 (context pointer prepended).
 */
int __cdecl game_ViewGoto_4EBE97(int *threadState, char *basePath, char *fileName, int flags);
/**
 * @brief Script builtin ViewForward(mode): steps forward in the view history.
 * @param threadState Builtin context: points to script_thread.tickContext (offset 0x5480);
 *       threadState[2] is script_thread.yieldFlag.
 * @param mode -1 probe, 1 step and lock the history floor, other values step.
 * @return 0, or -1 when there is no forward entry.
 * @details Fails (-1) when game_FileQueueNewest_60DB1C <= game_FileQueueHead_60DB18. mode == -1 only
 *          probes (returns 0, no change). Otherwise ++head; mode == 1 also sets
 *          game_FileQueueFloor_65964C = head (ViewBackward cannot go below it); pendingFilePath / Name
 *          = slot head % 10, pendingFileFlags = 1 (start at 100000 ms, set directly), threadState[2] =
 *          1 (yield).
 *          FCode builtin: ViewForward, 1 argument, table flag 1.
 */
int __cdecl game_ViewForward_4EBEBC(int *threadState, int mode);
/**
 * @brief Script builtin ViewBackward(mode): steps back in the view history.
 * @param threadState Builtin context: points to script_thread.tickContext (offset 0x5480);
 *       threadState[2] is script_thread.yieldFlag.
 * @param mode -1 probe, 1 step and drop the forward history, other values step.
 * @return 0, or -1 when there is no earlier entry.
 * @details Fails (-1) when head - 1 < game_FileQueueFloor_65964C or head - 1 <=
 *          game_FileQueueNewest_60DB1C - 10 (slot already overwritten in the 10-slot ring). mode == -1
 *          only probes. Otherwise --head; mode == 1 also sets game_FileQueueNewest_60DB1C = head (drops
 *          the forward history; game_FileQueueHighest_60DB20 keeps the old end); pendingFilePath / Name
 *          = slot head % 10, pendingFileFlags = 1 (set directly), threadState[2] = 1.
 *          FCode builtin: ViewBackward, 1 argument, table flag 1.
 */
int __cdecl game_ViewBackward_4EBF4B(int *threadState, int mode);
/**
 * @brief Script builtin ViewGetPrev(outBasePath, outFileName, x): copies the history entry before the
 *        current one without moving.
 * @param outBasePath Receives the directory (may be NULL).
 * @param outFileName Receives the file name (may be NULL).
 * @return 0, or -1 when there is no earlier entry.
 * @details Same bounds test as game_ViewBackward_4EBF4B (-1 when not available). Copies slot (head - 1)
 *          % 10 path / name with strcpy into each non-NULL output. FCode builtin: ViewGetPrev, exactly
 *          3 script arguments; the third is not read.
 */
int __cdecl game_ViewGetPrev_4EBFF5(char *outBasePath, char *outFileName);
/**
 * @brief Script builtin ViewGetNext(outBasePath, outFileName, flags): copies the history entry after
 *        the current one without moving.
 * @param outBasePath Receives the directory (may be NULL).
 * @param outFileName Receives the file name (may be NULL).
 * @param flags Bit 0: test against the highest entry ever queued.
 * @return 0, or -1 when there is no next entry.
 * @details Available when game_FileQueueNewest_60DB1C > head, or (flags & 1) and
 *          game_FileQueueHighest_60DB20 > head (also sees entries dropped by ViewBackward(1)). Copies
 *          slot (head + 1) % 10 path / name into each non-NULL output. FCode builtin: ViewGetNext, 3
 *          arguments.
 */
int __cdecl game_ViewGetNext_4EC082(char *outBasePath, char *outFileName, int flags);

/**
 * @brief ctl_KeyboardReadScanCode.
 */
int __cdecl game_KeyboardReadScanCode_4EC118(void);
/**
 * @brief Script builtin ctl_KeyboardGetKeyState(index): rogueKeyboard_GetKeyState_4E8D94(index).
 * @param index Key index.
 * @return Key state of @p index.
 * @details FCode builtin: ctl_KeyboardGetKeyState, 1 argument.
 */
int __cdecl game_KeyboardGetKeyState_4EC122(int index);

/**
 * @brief GetTime builtin: elapsedTimeMs.
 */
int __cdecl game_GetTime_4EC133(void);
/**
 * @brief wor_GetStartupDisk builtin.
 */
int __cdecl game_GetStartupDisk_4EC13D(void);
/**
 * @brief Highest BUNDLE.00n with appended data; wor_GetCurrentDisk builtin.
 */
int __cdecl game_FindLastBundle_4EC147(void);

/**
 * @brief One SWE object-input pass (sobj_EditorInput) on the game_State_658DF0 snapshot.
 */
void __cdecl game_RunEditorInputPass_4EC2B4(void);

/**
 * @brief WhichController builtin.
 */
int __cdecl game_WhichController_4EC2F6(void);

/**
 * @brief Clear the screen bitmap and blit it.
 */
void __cdecl game_ClearScreen_4EC40C(void);

/**
 * @brief Disk-swap message + "Source Dir" bundle path 6.
 */
int __cdecl game_PostInit_4EC466(void);

/* ------------------------------------------------------------------ */
/*  Object-file globals (game_roguepc.c).                              */
/* ------------------------------------------------------------------ */

/** @brief CD-ROM check switch (0x60DB0C, .data 1); game_PostInit_4EC466 clears it. */
extern unsigned char game_CdCheckEnabled_60DB0C;
/** @brief First-run flag (0x60DB10, .data 1); cleared by game_InitFettModules_4EA9F0. */
extern int game_FirstRun_60DB10;
/** @brief Frame of the last object-input pass from game_MainWndProc_4EB2D4
 *         (0x60DB14, .data -1). */
extern int game_LastEditorInputFrame_60DB14;

#ifdef __cplusplus
}
#endif
