#pragma once

/**
 * @file game_level18_internal.h
 * @brief Cross-lib forward declarations + Level-18-local state consumed by
 *        game_level18.c / game_level18_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-18-local declarations only.
 *
 * Internal-only header -- do not move to @c include/game/.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  mission.lib public API.                                            */
/* ------------------------------------------------------------------ */
#include "mission/mission.h"

/* ------------------------------------------------------------------ */
/*  Speech-cue identifiers (speech_cue enum subset actually used by the */
/*  Level-18 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCueDelayed_40BB5D takes a plain     */
/*  `int cueId` (the enum itself has not been ported wholesale), so      */
/*  these are declared as plain enum constants local to this TU.        */
/* ------------------------------------------------------------------ */
enum game_level18_speech_cue {
    CUE_CM14I25_6                               = 0x6,
    CUE_ROGUE_SQUADRON_WE_NEED_AIR_COVER_17     = 0x11,
    CUE_I_COPY_282                              = 0x11A,
    CUE_I_M_ON_IT_283                           = 0x11B,
    CUE_USE_YOUR_HARPOONS_AND_TOW_CABLES_294    = 0x126,
    CUE_GO_FOR_THE_LEGS_295                     = 0x127,
    CUE_HERE_WE_GO_DACK_311                     = 0x137,
    CUE_DON_T_GET_COCKY_314                     = 0x13A,
    CUE_THANKS_318                              = 0x13E,
    CUE_GOOD_SHOOTING_540                       = 0x21C,
    CUE_ROGUE_TEN_NEEDS_OUR_HELP_550            = 0x226,
    CUE_ANOTHER_VICTORY_FOR_ROGUE_560           = 0x230,
    CUE_THE_TRANSPORTS_CAN_T_ESCAPE_700         = 0x2BC,
    CUE_ROGUE_TEN_IS_DOWN_IN_SECTOR_701         = 0x2BD,
    CUE_GOOD_WORK_ROGUE_SQUADRON_THE_BASE_702   = 0x2BE,
    CUE_DON_T_DO_ANYTHING_FOOLISH_LIKE_703      = 0x2BF,
};

/* ------------------------------------------------------------------ */
/*  L3DP mission-box / cutscene-camera / music-range name literals.     */
/*  CAMERA_FAIL_6098EC / CAMERA_FAIL_6098F8 / CAMERA_WIN_CUT_1_609904 /  */
/*  CAMERA_ON_ATAT_609918 / CAMERA_ON_ROGUE_6099B0 are already owned by  */
/*  camera.lib (see camera_pending_externs.c / camera_internal.h) and    */
/*  are NOT redefined here -- extern-only. The rest are genuinely        */
/*  missing everywhere; defined in game_level18_globals.c.               */
/* ------------------------------------------------------------------ */
extern char REB_GENERATOR_6098DC[];
extern char CAMERA_FAIL_6098EC[];              /* owned by camera.lib */
extern char CAMERA_FAIL_6098F8[];              /* owned by camera.lib */
extern char CAMERA_WIN_CUT_1_609904[];         /* owned by camera.lib */
extern char CAMERA_ON_ATAT_609918[];           /* owned by camera.lib */
extern char WINGMAN_TO_BIG_BATTLE_609928[];
extern char WINGMAN_SPEEDER1_609940[];
extern char WINGMAN_TO_BIG_BATTLE_609954[];
extern char WINGMAN_SPEEDER2_60996C[];
extern char MUSICRNG_LEVELSETTINGS_609980[];
extern char MUSICRNG_LEVELSETTINGS_609998[];
extern char CAMERA_ON_ROGUE_6099B0[];          /* owned by camera.lib */
extern char REB_GENERATOR_6099C0[];
extern char REB_GENERATOR_6099D0[];

/* ------------------------------------------------------------------ */
/*  Level-18 per-mission scratch state (all int). State0/State3 are     */
/*  Tick one-shot fail/win                                              */
/*  latches; State1 is the AT-AT-cutscene / Rogue-Ten-help shared arm    */
/*  flag (set by OnAtatCutscene_4E5A6B, consumed by                     */
/*  CueRogueTenHelp_4E5BF1); State2 is a music-crossfade mode selector   */
/*  written by OnAtatCutscene_4E5A6B (=2) / ArmRogueCutscene_4E5B1B (=1),*/
/*  consumed ONLY here: a full-image scan finds five references to        */
/*  0x653BD0, all inside level 18 -- the zero in Initialize plus two       */
/*  write/read pairs feeding the second argument of TriggerMusicEnter,     */
/*  each read one instruction after its own write; nothing external reads  */
/*  it. (State1 is not only read by CueRogueTenHelp -- that callback also  */
/*  WRITES it, so the AT-AT cutscene and the Rogue-Ten line latch each     */
/*  other out, whichever fires first.) Defined in game_level18_globals.c.  */
/* ------------------------------------------------------------------ */
extern int game_Level18_State0_653BC8; /* 0x653BC8 -- Tick: generator-fail one-shot latch (paths A and B share it) */
extern int game_Level18_State1_653BCC; /* 0x653BCC -- OnAtatCutscene arm flag, read by CueRogueTenHelp (cnt3==6 gate) */
extern int game_Level18_State2_653BD0; /* 0x653BD0 -- music-crossfade mode selector (2 = AT-AT cutscene, 1 = Rogue-Ten cutscene) */
extern int game_Level18_State3_653BD4; /* 0x653BD4 -- Tick: win-cutscene (cnt4==8) one-shot latch */

#ifdef __cplusplus
}
#endif
