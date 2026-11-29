#pragma once

/**
 * @file state.h
 * @brief M12.5b -- declaration of @ref game_state (the per-game-engine
 *        runtime state struct at @c 0x658DF0) plus the supporting
 *        cross-namespace globals consumed by the M12.5b script-builtin
 *        wrappers (file-queue head/tail, pause flag, cheat tables,
 *        front-end-state-machine signals, video-mode tables, ...).
 *
 * The struct layout MUST match the binary's @c game_state typedef:
 * tests poke fields by direct assignment and decompiler-extracted offsets
 * are load-bearing for any future binary diffing.
 *
 * Original source files: game.c (struct + globals).
 */

#include <stdint.h>
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh */
#include "game/cheats.h"     /* enum game_cheat_mask (CHEATF_* bits) */
#include "game/level_state.h" /* game_CheatFlags_704248 (field of game_LevelState_704220) */
#include "game/config.h"     /* struct game_config_data, GAMECFG_* enums */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Embedded substructures                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief 32-byte joystick / DirectInput axis snapshot.
 *
 * Original: game_joystick_state (typelib).
 */
struct game_joystick_state {
    int x;          /**< +0x00 axis X */
    int y;          /**< +0x04 axis Y */
    int z;          /**< +0x08 axis Z (slider) */
    int xRot;       /**< +0x0C rotation X */
    int yRot;       /**< +0x10 rotation Y */
    int zRot;       /**< +0x14 rotation Z */
    int pov;        /**< +0x18 POV-hat angle */
    int buttons;    /**< +0x1C button bitmask */
};
_Static_assert(sizeof(struct game_joystick_state) == 32, "game_joystick_state must be 32 bytes");

/**
 * @brief 16-byte snapshot of the previous frame's pointer/joystick
 *        position, used by @ref game_WhichController_4EC2F6 to detect
 *        whether the most-recent input came from mouse, joystick, or
 *        keyboard.
 *
 * Original: game_prev_input_state (typelib).
 */
struct game_prev_input_state {
    int mouseX;
    int mouseY;
    int joystickX;
    int joystickY;
};
_Static_assert(sizeof(struct game_prev_input_state) == 16, "game_prev_input_state must be 16 bytes");

/**
 * @brief Display-mode catalog row (12 bytes).
 *
 * Original: gfx_display_mode (typelib).
 */
struct gfx_display_mode {
    int width;
    int height;
    int modeIndex;
};
_Static_assert(sizeof(struct gfx_display_mode) == 12, "gfx_display_mode must be 12 bytes");

/**
 * @brief 16-byte bundle (.DAT/BUNDLE.NNN) on-disk header.
 *
 * @c totalSize / @c dataSize are big-endian on disk -- callers run
 * @c _byteswap_ulong on them after reading.
 *
 * Original: bundle_disk_header (typelib).
 */
struct bundle_disk_header {
    unsigned int tag;
    unsigned int totalSize;
    unsigned int unknown_08;
    unsigned int dataSize;
};
_Static_assert(sizeof(struct bundle_disk_header) == 16, "bundle_disk_header must be 16 bytes");

/* struct game_config_data (the active player's settings, instance
 * game_ConfigData_7035E0) and the GAMECFG_* enums: game/config.h. */

/* ------------------------------------------------------------------ */
/*  game_state -- the per-game-engine runtime state.                   */
/* ------------------------------------------------------------------ */

/**
 * @brief 2136-byte global game-engine state.
 *
 * The binary publishes a single instance at @c 0x658DF0. Field-offset
 * stability is load-bearing -- many M12.5b builtin wrappers index into
 * this struct directly (e.g. @c JoystickGetX returns
 * @c game_State.joystick.x). The decomp's @c game_state typedef is
 * mirrored here verbatim.
 *
 * Original: game_state (typelib; instance @c game_State at 0x658DF0).
 */
struct game_state {
    int                          editorMode;          /**< +0x000 */
    int                          showMenuBar;         /**< +0x004 */
    int                          quitRequested;       /**< +0x008  Exit() */
    int                          guiInputMode;        /**< +0x00C  MouseSet() result */
    int                          deselectEnabled;     /**< +0x010  MouseDeselect{On,Off} */
    int                          fullRepaintCount;    /**< +0x014 */
    struct insane_bitmap        *screenBitmap;        /**< +0x018 */
    struct rect_xywh           screenRect;          /**< +0x01C..+0x028  RefreshRect / BlitRawScreen */
    int                          lastRenderedFrame;   /**< +0x02C */
    int                          elapsedTimeMs;       /**< +0x030  GetTime() */
    int                          timingRemainder;     /**< +0x034 */
    int                          startTicks;          /**< +0x038 */
    int                          mouseX;              /**< +0x03C  MouseGetX */
    int                          mouseY;              /**< +0x040  MouseGetY */
    int                          inputZ;              /**< +0x044  MouseGetZ */
    int                          mouseButtons;        /**< +0x048  MouseGetB */
    int                          prevMouseButtons;    /**< +0x04C */
    int                          keyCode;             /**< +0x050 */
    int                          modifierKeys;        /**< +0x054  KeyboardReadScanCode() */
    struct game_joystick_state   joystick;            /**< +0x058..+0x078 */
    int                          lastBundleIndex;     /**< +0x078  GetStartupDisk() */
    char                        *pendingFilePath;     /**< +0x07C  ViewForward/Backward/Goto target */
    char                        *pendingFileName;     /**< +0x080 */
    int                          pendingFileFlags;    /**< +0x084 */
    char                         fileQueuePaths[10][200]; /**< +0x088..+0x858 */
};
_Static_assert(sizeof(struct game_state) == 2136, "game_state must be 2136 bytes");

/* ------------------------------------------------------------------ */
/*  Globals (M12.5b)                                                   */
/* ------------------------------------------------------------------ */

/** @brief Per-engine state (instance at 0x658DF0). */
extern struct game_state game_State_658DF0;

/** @brief Game-loop pause/state machine flag (0x653004). */
extern int  game_PauseState_653004;

/** @brief Last input came from the keyboard or mouse (0x60DB24, .data 1);
 *  read and written by game_WhichController_4EC2F6. */
extern int  game_KeyboardActive_60DB24;

/** @brief Previous-frame input snapshot of game_WhichController_4EC2F6 (0x659650, .bss). */
extern struct game_prev_input_state game_PrevInputState_659650;

/* View-history ring (game_QueueFileOpen_4EBDCA, ViewGoto / ViewForward /
 * ViewBackward / ViewGetPrev / ViewGetNext). */
/** @brief Current entry (0x60DB18, .data -1). */
extern int  game_FileQueueHead_60DB18;
/** @brief Newest entry still reachable forward (0x60DB1C, .data -1). */
extern int  game_FileQueueNewest_60DB1C;
/** @brief Highest entry ever queued (0x60DB20, .data -1). */
extern int  game_FileQueueHighest_60DB20;
/** @brief Lowest entry ViewBackward may return to (0x65964C, .bss). */
extern int  game_FileQueueFloor_65964C;
/** @brief File names of the 10 ring slots (0x658A50). */
extern char game_FileQueueNames_658A50[10][64];

/** @brief "A file open is in flight" guard (0x658DA4); cleared by
 *  @c game_QueueFileOpen, read by the loop's message dispatch. */
extern int  game_FileLoadBusy_658DA4;

/** @brief Disk-swap UI message (max 200 chars + NUL). */
extern char game_DiskSwapMessage_619860[200];

/* Front-end finite-state-machine signals (read by GotoCredits/Bio/HighScores). */
extern short         game_NextState_605464;
/** @brief Pause menu shown over a running mission (toggled by game_TogglePause_4DCA3A).
 *  FettMain_FruteLoop_4DC09A leaves only while it is 0. Original: game_PauseMenuActive (0x70352A). */
extern unsigned char game_PauseMenuActive_70352A;
/** @brief Menu leave request (StartGame / TogglePause / Goto* set it).
 *  Original: game_MenuLeaveRequested (0x703529). */
extern unsigned char game_MenuLeaveRequested_703529;
/** @brief Application quit request (game_RequestExit_4DD0C4; also the byte
 *  result of swe_ProcessFrame_4EAC08). Original: game_QuitRequested (0x703564). */
extern unsigned char game_QuitRequested_703564;

/* game_CheatFlags_704248 (35 cheats spread across two DWORDs; bit masks:
 * game_cheat_mask in game/cheats.h) is game_LevelState_704220.cheatFlags. */


/** @brief Explanation-line enable flag (FCode EnableExplanationLine; .data init 1).
 *  Original: game_ExplanationLineEnabled (0x608D8C). */
extern int           game_ExplanationLineEnabled_608D8C;

/**
 * @brief One (highlighted-object-name -> help-text) row of the config
 *        explanation-line table. Original: game_explanation_entry (typelib).
 */
struct game_explanation_entry {
    char *objectName;   /**< SLB object name to match against the hilite. */
    char *helpText;     /**< "/TXT_.../fallback" help string for the expline. */
};
_Static_assert(sizeof(struct game_explanation_entry) == 8, "game_explanation_entry must be 8 bytes");

/** @brief Object-name -> help-text table for the config explanation line
 *  ({NULL,NULL}-terminated). Original: 0x6056E8. */
extern struct game_explanation_entry game_ExplanationTable_6056E8[];

/** @brief Last object name shown on the explanation line (skip-if-unchanged
 *  cache). Original: 0x6530C0. */
extern char          game_LastExplanationName_6530C0[100];

/* game_UpdateExplanationLine_4DD0D2 (GAME vtable slot 10): game/game.h. */

/** @brief 1 until game_GetVDEVICE_4DBB95 has read the VDEVICE registry value. Original: 0x60359C (init 1). */
extern unsigned char game_VDeviceDirty_60359C;

/** @brief Cached VDEVICE name (registry value). */
extern char          game_VDeviceName_652FB0[64];

/** @brief Number of display modes offered by the video menu (counted by
 *  game_InitFettDefaults_4DA876). Original: game_NumOfferedResModes (0x703DBC). */
extern int           game_NumOfferedResModes_703DBC;

/** @brief Offered display modes, bit = game_config_resolution (built by
 *  game_InitFettDefaults_4DA876). Original: game_OfferedResModeMask (0x7035CC). */
extern uint16_t      game_OfferedResModeMask_7035CC;

/** @brief 10-row display-mode catalog. Sentinel terminator: width == 0. */
extern struct gfx_display_mode gfx_DisplayModeTable_603520[10];

/** @brief Anim-play screen X target (sticky between Play calls). */
extern int           game_AnimPosX_6A6AC0;

/** @brief Anim-play screen Y target. */
extern int           game_AnimPosY_6A6AC4;

/* String literal global -- writable so the binary's address-of works verbatim. */
extern char VDEVICE_605454[];

#ifdef __cplusplus
}
#endif
