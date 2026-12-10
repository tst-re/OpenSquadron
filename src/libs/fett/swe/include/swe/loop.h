#pragma once

/**
 * @file loop.h
 * @brief SWE per-frame loop -- the live-menu gate: tick the FCode threads,
 *        poll input, accumulate + repaint dirty rects, advance elapsed time,
 *        and drive @ref sobj_EvaluateAll_4EED39 once per frame so a loaded
 *        SLB animates + redraws across N frames.
 *
 * Namespace prefix: swe_
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 *                       (the joystick pollers: Input.c)
 */

#include "insane/bitmap.h"      /* struct insane_bitmap, struct rect_xywh */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  swe_tick_context -- the 28-byte per-frame context the FCode VM      */
/*  Tick is handed. @c screenBitmap is typed @c int in    */
/*  the binary but is really @c insane_bitmap*.                         */
/* ------------------------------------------------------------------ */

struct swe_tick_context {
    struct insane_bitmap *screenBitmap;   /**< +0x00 */
    int                   reserved;       /**< +0x04 */
    int                   frameNumber;    /**< +0x08 */
    int                   active;         /**< +0x0C */
    int                   mouseX;         /**< +0x10 */
    int                   mouseY;         /**< +0x14 */
    int                   mouseButtons;   /**< +0x18 */
};
_Static_assert(sizeof(struct swe_tick_context) == 28, "swe_tick_context must be 28 bytes");

/* ------------------------------------------------------------------ */
/*  Loop-state globals (defined in swe_loop.c)                          */
/* ------------------------------------------------------------------ */

/** @brief First-frame-after-load flag -- triggers the editor menu-bar
 *         visibility check exactly once. Original: swe_FirstFrame (0x708600). */
extern int  swe_FirstFrame_708600;

/** @brief Editor "Scripts Disabled" panel handle (0 = not shown). The
 *         scripts-panel + editor-script gating is editor-only; 0 at runtime.
 *         Original: swe_ScriptsDisabledPanel (0x6AE730). */
extern struct gui_window *swe_ScriptsDisabledPanel_6AE730;

/** @brief Busy-wait flag set while a file load is in flight; RunLoopScripts
 *         spins on it. Original: swe_FileLoadBusy (0x6AE958). */
extern int  swe_FileLoadBusy_6AE958;

/** @brief DEBUG_BOX dispatch enable (dev-only; 0 at runtime).
 *         Original: swe_DebugEnabled (0x659648). */
extern char swe_DebugEnabled_659648;

/* ------------------------------------------------------------------ */
/*  Raw input-device layer (resolved at link time).                     */
/*  swe.lib reads these device globals directly; the publishers live    */
/*  in the rogue input layer.                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief 148-byte mouse/cursor device state. Only a few
 *        fields are read by @ref rogueMouse_GetWheel_4E9F82; the full layout
 *        is mirrored so the offsets match the real device global.
 *
 * Original: rogueMouse_State (typelib).
 */
struct rogueMouse_State {
    int cursorReady;        /**< +0x00 */
    int updating;           /**< +0x04 */
    int cursorSet;          /**< +0x08 */
    int hotspotX;           /**< +0x0C */
    int hotspotY;           /**< +0x10 */
    int visibleFlags[16];   /**< +0x14 */
    int visibleStackIndex;  /**< +0x54 */
    int refCount;           /**< +0x58 */
    int posX;               /**< +0x5C */
    int posY;               /**< +0x60 */
    int buttonsHeld;        /**< +0x64 */
    int buttonsPressed;     /**< +0x68 */
    int posZ;               /**< +0x6C (wheel value, accumulated) */
    int cursorX;            /**< +0x70 */
    int cursorY;            /**< +0x74 */
    unsigned char _unused78[4]; /**< +0x78 */
    int sprite;             /**< +0x7C */
    int moved;       /**< +0x80 */
    int newSprite;          /**< +0x84 */
    int newSprite2;         /**< +0x88 */
    int prevPosX;           /**< +0x8C */
    int prevPosY;           /**< +0x90 */
};
_Static_assert(sizeof(struct rogueMouse_State) == 148, "rogueMouse_State must be 148 bytes");

extern struct rogueMouse_State rogueMouse_State_658784;
extern int rogueMouse_PrevWheel_658818;

/* ------------------------------------------------------------------ */
/*  Joystick pollers (Input.c)                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Read the mouse wheel (z) value into @p outZ.
 * @param outZ Output wheel value (may be NULL).
 * @param flags Bit 7: filter-unchanged.
 * @return Not meaningful (callers ignore it).
 * @details If the cursor is visible: writes the current z value; when bit 7 of @p flags is set, writes
 *          -1 if the value is unchanged since the last visible call. If the cursor is hidden: writes
 *          -100. The function belongs to the rogueMouse block (0x4E93B0..0x4EA01D) and is defined in
 *          rogue.lib (rogueMouse.c), together with rogueMouse_PrevWheel_658818.
 */
int __cdecl rogueMouse_GetWheel_4E9F82(int *outZ, char flags);

/**
 * @brief Reads all stored axes, the POV hat as a 4-way mask and the buttons.
 * @param outX X axis.
 * @param outY Y axis.
 * @param outZ Z axis.
 * @param outRx Rx axis.
 * @param outRy Ry axis.
 * @param outRz Rz axis.
 * @param outHatBits POV hat as a direction mask.
 * @param outButtons Button word.
 * @return 0.
 * @details Each output may be NULL, with one quirk: outRx is written only when outX is non-NULL, outRy
 *          only when outY is, outRz only when outZ is (they share the guards). outHatBits receives
 *          controller_GetPovDirectionBits_46893F() (0x1000 up, 0x2000 right, 0x4000 down, 0x8000 left,
 *          0 centred) and outButtons the button word.
 */
int __cdecl rogueJoystick_GetAxes_4E8885(int *outX, int *outY, int *outZ,
                                         int *outRx, int *outRy, int *outRz,
                                         int *outHatBits, int *outButtons);

/* ------------------------------------------------------------------ */
/*  Message + editor-panel + loop-script leaves (View.c)                */
/* ------------------------------------------------------------------ */

/**
 * @brief Display a message in the DEBUG_BOX object (dev-only; inert at runtime).
 */
void __cdecl swe_DispatchMessage_4EB181(const char *message);

/**
 * @brief Dispatch @p directMsg, or drain + concatenate the LecShare message queue and dispatch the
 *        result. (View.c @ 0x4EB20C).
 */
void __cdecl swe_ProcessMessages_4EB20C(char *directMsg);

/**
 * @brief Run the view-level + per-layer VIEW_LOOP (event 102) scripts.
 */
int swe_RunLoopScripts_5068A1(void);

/**
 * @brief Show (y=0) / hide (y=-18) the editor menu bar.
 */
void __cdecl swe_ShowMenuBar_50845F(int show);

/**
 * @brief Show/hide/toggle the editor "Scripts Disabled" panel (editor-only; inert at runtime). (View.c
 *        @ 0x506940).
 */
void __cdecl swe_ToggleScriptsPanel_506940(int mode);

/**
 * @brief Window callback for the "Scripts Disabled" panel.
 */
int __cdecl swe_ScriptsPanelCallback_5069E6(int window, int msgId, int param);

/* ------------------------------------------------------------------ */
/*  The frame loop core (View.c)                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Process one frame: quit check, run the loop scripts, render + load any pending SLB, and on the
 *        first frame after a load set the editor menu-bar visibility.
 * @return 1 if a quit was requested, 0 otherwise.
 */
int __cdecl swe_ProcessFrame_4EAC08(void);

/**
 * @brief Tear down the active SweetView view (frees screenBitmap + scripts).
 */
int swe_ShutdownView_4EAC5E(void);

/**
 * @brief Render one frame: build the tick context, advance the FCode threads, repaint the dirty rects,
 *        poll mouse/joystick/keyboard, run gui input, drain messages, advance elapsed time, then
 *        evaluate (interpolate + render) every instance.
 * @param inputFlags Bit 0: force gui input mode 1 around ProcessInput.
 * @return The current quit-requested flag.
 */
int __cdecl swe_RenderFrame_4EAC82(int inputFlags);

/**
 * @brief Render a frame, then load the pending SLB if one was queued.
 * @param inputFlags Passed to @ref swe_RenderFrame_4EAC82.
 * @return RenderFrame's result, or the LoadView result when a load fires.
 *
 * Original: View.c
 */
int __cdecl swe_FrameAndLoadPending_4EB0AC(int inputFlags);

/**
 * @brief Load a view (SLB), running the Exit scripts of the current view first, then the Enter scripts
 *        of the new one. Both are skipped while the editor "Scripts Disabled" panel is shown.
 * @param basePath Directory path of the SLB.
 * @param fileName SLB file name.
 * @return 0 on success, non-zero (parse error) or -1 (exit-script abort).
 *
 * Original: View.c
 */
int __cdecl swe_LoadView_506620(char *basePath, char *fileName);

#ifdef __cplusplus
}
#endif
