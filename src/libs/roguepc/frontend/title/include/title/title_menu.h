/**
 * @file title/title_menu.h
 * @brief Public surface for the front-end (N64-style) menu page
 *        state-machine core.
 *
 * Mirrors the binary's `title` module 2D menu path: the singleton
 * `title_menu_state` describes one menu page (title + up to 8 entries),
 * built by `title_LoadMenuPage_45085A` from a `switch(page)` table and
 * stepped each frame by `title_StepMenuPage_4521D2` (cursor pulse +
 * slide-in transition + per-entry fade).
 *
 * Layout of `title_menu_state` (0xB4 bytes) is verified verbatim
 * against typelib index 894 (Rogue Squadron.EXE_types.h) and the field
 * accesses in title.c.
 *
 * Original source file: title.c (binary).
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  title_entry_pos (4 B) -- typelib index 893                          */
/* ------------------------------------------------------------------ */

/** @brief Per-entry screen position offset (relative to page centre). */
struct title_entry_pos {
    int16_t x;  /**< +0x00. */
    int16_t y;  /**< +0x02. */
};
_Static_assert(sizeof(struct title_entry_pos) == 4, "title_entry_pos must be 4 bytes");

/* ------------------------------------------------------------------ */
/*  title_menu_state (0xB4 B) -- typelib index 894                      */
/* ------------------------------------------------------------------ */

/**
 * @brief State for one front-end menu page.
 *
 * Field offsets validated against title.c body reads. The trailing
 * `entryRestLeft` / `entryRestTop` arrays store the resting layer
 * positions recorded by `title_InstallMenuEntries_451EE6` for the
 * slide-in animation; `titleLayerLeft` / `titleLayerTop` snapshot the
 * title layer position likewise.
 */
struct title_menu_state {
    const char            *title;             /**< +0x00. */
    uint8_t                pageFamily;        /**< +0x04. */
    uint8_t                pageSubFamily;     /**< +0x05. */
    char                   _pad006[2];        /**< +0x06. */
    const char            *entryLabels[8];    /**< +0x08. */
    uint8_t                entryActions[8];   /**< +0x28. */
    struct title_entry_pos entryPos[8];       /**< +0x30. */
    int16_t                pageOffsetX;       /**< +0x50. */
    int16_t                pageOffsetY;       /**< +0x52. */
    float                  entryAlphas[8];    /**< +0x54. */
    int                    entryArgs[8];      /**< +0x74. */
    uint8_t                cursorIndex;       /**< +0x94. */
    uint8_t                entryCount;        /**< +0x95. */
    int16_t                pageYBase;         /**< +0x96. */
    uint16_t               visibilityMask;    /**< +0x98. */
    int16_t                _pad09A;           /**< +0x9A. */
    float                  shadowOffset;      /**< +0x9C slide / drop-shadow offset of the cursor entry. */
    float                  highlightPhase;    /**< +0xA0. */
    float                  statusFade;          /**< +0xA4 (status cross-fade cursor). */
    char                   _pad0A8[4];        /**< +0xA8. */
    char                  *statusText;           /**< +0xAC (staged status message). */
    float                  entryRestLeft[8];  /**< +0xB0. */
    float                  entryRestTop[8];   /**< +0xD0. */
    float                  titleLayerLeft;    /**< +0xF0. */
    float                  titleLayerTop;     /**< +0xF4. */
};
_Static_assert(sizeof(struct title_menu_state) == 248, "title_menu_state must be 248 bytes");
_Static_assert(offsetof(struct title_menu_state, title) == 0x00, "title_menu_state.title");
_Static_assert(offsetof(struct title_menu_state, pageFamily) == 0x04, "title_menu_state.pageFamily");
_Static_assert(offsetof(struct title_menu_state, pageSubFamily) == 0x05, "title_menu_state.pageSubFamily");
_Static_assert(offsetof(struct title_menu_state, _pad006) == 0x06, "title_menu_state._pad006");
_Static_assert(offsetof(struct title_menu_state, entryLabels) == 0x08, "title_menu_state.entryLabels");
_Static_assert(offsetof(struct title_menu_state, entryActions) == 0x28, "title_menu_state.entryActions");
_Static_assert(offsetof(struct title_menu_state, entryPos) == 0x30, "title_menu_state.entryPos");
_Static_assert(offsetof(struct title_menu_state, pageOffsetX) == 0x50, "title_menu_state.pageOffsetX");
_Static_assert(offsetof(struct title_menu_state, pageOffsetY) == 0x52, "title_menu_state.pageOffsetY");
_Static_assert(offsetof(struct title_menu_state, entryAlphas) == 0x54, "title_menu_state.entryAlphas");
_Static_assert(offsetof(struct title_menu_state, entryArgs) == 0x74, "title_menu_state.entryArgs");
_Static_assert(offsetof(struct title_menu_state, cursorIndex) == 0x94, "title_menu_state.cursorIndex");
_Static_assert(offsetof(struct title_menu_state, entryCount) == 0x95, "title_menu_state.entryCount");
_Static_assert(offsetof(struct title_menu_state, pageYBase) == 0x96, "title_menu_state.pageYBase");
_Static_assert(offsetof(struct title_menu_state, visibilityMask) == 0x98, "title_menu_state.visibilityMask");
_Static_assert(offsetof(struct title_menu_state, _pad09A) == 0x9A, "title_menu_state._pad09A");
_Static_assert(offsetof(struct title_menu_state, shadowOffset) == 0x9C, "title_menu_state.shadowOffset");
_Static_assert(offsetof(struct title_menu_state, highlightPhase) == 0xA0, "title_menu_state.highlightPhase");
_Static_assert(offsetof(struct title_menu_state, statusFade) == 0xA4, "title_menu_state.statusFade");
_Static_assert(offsetof(struct title_menu_state, _pad0A8) == 0xA8, "title_menu_state._pad0A8");
_Static_assert(offsetof(struct title_menu_state, statusText) == 0xAC, "title_menu_state.statusText");
_Static_assert(offsetof(struct title_menu_state, entryRestLeft) == 0xB0, "title_menu_state.entryRestLeft");
_Static_assert(offsetof(struct title_menu_state, entryRestTop) == 0xD0, "title_menu_state.entryRestTop");
_Static_assert(offsetof(struct title_menu_state, titleLayerLeft) == 0xF0, "title_menu_state.titleLayerLeft");
_Static_assert(offsetof(struct title_menu_state, titleLayerTop) == 0xF4, "title_menu_state.titleLayerTop");

/* ------------------------------------------------------------------ */
/*  Owned globals                                                      */
/* ------------------------------------------------------------------ */

/** @brief Canonical singleton menu state. Original: 0x6492E8. */
extern struct title_menu_state title_MenuState_6492E8;

/** @brief Snapshot used by the quit-confirm dialog. Original: 0x64A4A8. */
extern struct title_menu_state title_MenuStateCopy_64A4A8;

/* ------------------------------------------------------------------ */
/*  Menu page state-machine core                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Alloc layers/backdrop/fonts for the menu.
 *
 * Original: title.c
 */
void title_InitMenuScene_4500A3(void);

/**
 * @brief Release the title-screen backdrop pool and optionally tear down the speech subsystem.
 * @param stopSpeech Non-zero to tear down the speech subsystem too.
 *
 * Original: title.c
 */
void title_CleanupScreen_45032D(char stopSpeech);

/**
 * @brief Build the title-screen menu page state for a page id.
 * @param page Page id (0..0xD).
 * @param controllerIndex Active controller -- forwarded to the option entry builder.
 * @param entryFlags Caller-supplied entry-flag bitfield.
 * @return Pointer to the populated singleton title_MenuState_6492E8.
 *
 * Original: title.c
 */
struct title_menu_state *title_LoadMenuPage_45085A(uint8_t page,
                                                   uint8_t controllerIndex,
                                                   char    entryFlags);

/**
 * @brief Install each visible menu entry as a fonts slot-5 layer + record the resting position for the
 *        slide-in animation.
 * @param menuState Menu state whose entry table is being installed.
 * @param entryMask Bitmask of which entries to install (1 << i).
 * @param fadeIn When 1, start with alpha=0.
 *
 * Original: title.c
 */
void title_InstallMenuEntries_451EE6(struct title_menu_state *menuState,
                                     int                      entryMask,
                                     char                     fadeIn);

/**
 * @brief Append filtered option-page entries from the option-table.
 * @param controllerIndex Active controller (selects save-flag bank).
 * @param menuState Menu state being populated.
 * @param pageId Option-page filter key.
 * @param baseEntryIndex Starting entry index.
 * @param language Language filter key.
 * @return The new entry-count (one past the last appended index).
 *
 * Original: title.c
 */
uint8_t title_AppendOptionEntries_452006(uint8_t                  controllerIndex,
                                         struct title_menu_state *menuState,
                                         uint8_t                  pageId,
                                         uint8_t                  baseEntryIndex,
                                         char                     language);

/**
 * @brief Clear the menu-state transition sentinels at the start of a new page-load cycle.
 * @param menuState Menu state to reset.
 */
void title_ClearMenuEntries_4521B7(struct title_menu_state *menuState);

/**
 * @brief Per-frame renderer + slide-in animator for one menu page.
 * @param menuState Menu state being rendered.
 * @param deltaTime Frame delta (drives shadowOffset + highlightPhase).
 * @param t Page fade-in cursor in [0..1].
 * @param drawEntries When 1, write per-entry alpha + shadow positions.
 * @param slideMode When 1, slide entries in from alternating sides.
 */
void title_StepMenuPage_4521D2(struct title_menu_state *menuState,
                               float                    deltaTime,
                               float                    t,
                               char                     drawEntries,
                               char                     slideMode);

/**
 * @brief Stage a status-message string for the menu page.
 * @param menuState Menu state to stage onto.
 * @param statusText Static string to display, or NULL to noop.
 */
void title_StageMenuStatus_45286E(struct title_menu_state *menuState,
                                  const char              *statusText);

/**
 * @brief Per-frame cross-fade animator for the staged status message.
 * @param menuState Menu state carrying the staged text + cursor.
 * @param deltaTime Frame delta (drives the statusFade cursor).
 */
void title_StepMenuStatus_452895(struct title_menu_state *menuState,
                                 float                    deltaTime);

/**
 * @brief Append a generic 2-button "ARE YOU SURE?" confirmation prompt.
 * @param menuState Menu page to overlay the prompt on.
 * @param confirmAction Action code assigned to entry 0 (the YES arm).
 * @param startOnYes When non-zero, default cursor on YES; else NO.
 */
void title_BuildAreYouSurePrompt_452B04(struct title_menu_state *menuState,
                                        uint8_t                  confirmAction,
                                        char                     startOnYes);

/**
 * @brief Snapshot the current menu state and replace it with a full-screen quit-confirm dialog.
 * @param menuState Menu state to snapshot + overlay (mutated in-place).
 * @return Pointer to title_MenuStateCopy_64A4A8 -- the snapshot to restore when YES / NO is pressed.
 */
struct title_menu_state *title_PushQuitConfirmDialog_452C01(struct title_menu_state *menuState);

/* ------------------------------------------------------------------ */
/*  Multi-screen page orchestrator (C2)                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Front-end per-frame menu loop + page-family state machine.
 * @param controllerIndex Active controller index.
 * @param entryFlags Entry-flag bitfield selecting the boot path.
 *
 * Original: title.c
 */
void title_RunMenuOrchestrator_44AEA0(uint8_t controllerIndex, char entryFlags);

/* ------------------------------------------------------------------ */
/*  Top-level title-screen main-menu loop (C3)                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Top-level title-screen loop: craft-carousel + 3D logo + menu page state machine, run per-frame
 *        until exit.
 * @param controllerIndex Active controller index.
 *
 * Original: title.c
 */
void title_RunBonusMenu_45B880(uint8_t controllerIndex);

/* ------------------------------------------------------------------ */
/*  2D title screens (C5): credits roll, mission tally, high scores.    */
/* ------------------------------------------------------------------ */

struct mission_run_stats;
struct game_high_score;

/**
 * @brief High-scores page state (title_HighScoreState_64AA18, 168 B).
 *
 * restLeft / restTop hold the resting layer positions captured when a
 * page of five rows is laid out: [0..4] font 11 layers 1..5, [5..9]
 * font 5 layers 2..6 (names), [10] font 8 layer 1 (medal icons); the
 * remaining slots are never written.
 */
struct title_highscore_state {
    uint8_t stage;         /**< +0x00 0 layout, 1 fade in, 2 hold, 3 fade out. */
    char    topRow;        /**< +0x01 first table row on the page (0 or 5). */
    char    pageStep;      /**< +0x02 +1 next page, -1 previous page. */
    char    _pad03;        /**< +0x03. */
    float   timer;         /**< +0x04 stage timer. */
    float   restLeft[20];  /**< +0x08. */
    float   restTop[20];   /**< +0x58. */
};
_Static_assert(sizeof(struct title_highscore_state) == 168, "title_highscore_state must be 168 bytes");
_Static_assert(offsetof(struct title_highscore_state, stage) == 0x00, "stage");
_Static_assert(offsetof(struct title_highscore_state, topRow) == 0x01, "topRow");
_Static_assert(offsetof(struct title_highscore_state, pageStep) == 0x02, "pageStep");
_Static_assert(offsetof(struct title_highscore_state, _pad03) == 0x03, "_pad03");
_Static_assert(offsetof(struct title_highscore_state, timer) == 0x04, "timer");
_Static_assert(offsetof(struct title_highscore_state, restLeft) == 0x08, "restLeft");
_Static_assert(offsetof(struct title_highscore_state, restTop) == 0x58, "restTop");

/** @brief High-scores page state singleton. Original: 0x64AA18. */
extern struct title_highscore_state title_HighScoreState_64AA18;

/**
 * @brief Run the end-credits scrolling screen per-frame loop.
 * @param controllerIndex Active controller index.
 *
 * Original: title.c
 */
void title_RunCreditsScreen_459483(uint8_t controllerIndex);

/**
 * @brief Run the mission-end tally / results screen per-frame loop.
 * @param playerIdx Input controller index.
 * @param scoreCtx Completed-run statistics.
 * @param level Level index (0..18).
 * @param mode Tally mode (0..3).
 *
 * Original: title.c
 */
void title_RunTallyScreen_457046(uint8_t playerIdx, struct mission_run_stats *scoreCtx,
                                 uint8_t level, uint8_t mode);

/**
 * @brief Reset the high-scores page state singleton (stage, top row, timer).
 * @return &title_HighScoreState_64AA18.
 *
 * Original: title.c
 */
struct title_highscore_state *title_InitHighScoreState_455DC8(void);

/**
 * @brief Per-frame renderer for the high-scores page (Rogues Gallery).
 * @param highScoreTable 10-row high-score table.
 * @param hState Page state (title_InitHighScoreState_455DC8).
 * @param controllerIndex Controller polled for page changes.
 * @param deltaTime Frame delta (seconds).
 * @param fadeAlpha Master fade alpha 0..1.
 * @param animFlag Non-zero accepts page-change input.
 *
 * Original: title.c
 */
void title_RenderHighScoresScreen_455DEA(struct game_high_score *highScoreTable,
                                         struct title_highscore_state *hState,
                                         char controllerIndex, float deltaTime, float fadeAlpha,
                                         char animFlag);

#ifdef __cplusplus
}
#endif
