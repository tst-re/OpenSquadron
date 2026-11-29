#pragma once

/**
 * @file game_level2_internal.h
 * @brief Cross-lib forward declarations + Level-2-local state consumed by
 *        game_level2.c / game_level2_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-2-local declarations only.
 *
 * Internal-only header -- do not move to @c include/game/.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  mission.lib public API.                                            */
/* ------------------------------------------------------------------ */
#include "mission/mission.h"

/* ------------------------------------------------------------------ */
/*  Cutscene camera name literals owned by camera.lib                  */
/*  (camera_pending_externs.c); extern only.                           */
/* ------------------------------------------------------------------ */
extern char CAMERA_01_609274[];
extern char CAMERA_02_609280[];
extern char CAMERA_03_60928C[];
extern char CAMERA_04_6092B0[];
extern char CAMERA_05_6092BC[];
extern char CAMERA_06_6092C8[];

/* ------------------------------------------------------------------ */
/*  Speech-cue identifiers used by the Level-2 script (values of the   */
/*  speech_cue enum; mission_PlaySpeechCue* take a plain int cue id).  */
/* ------------------------------------------------------------------ */
enum game_level2_speech_cue {
    CUE_I_COPY_37                                   = 0x25,
    CUE_THE_NONNAH_IS_REPORTING_THAT_THEY_83        = 0x53,
    CUE_RETURN_TO_BASE_COMMANDER_85                 = 0x55,
    CUE_WE_VE_JUST_LOST_CONTACT_WITH_THE_86         = 0x56,
    CUE_I_AM_PICKING_UP_MULTIPLE_SIGNALS_164        = 0xA4,
    CUE_STAY_LOW_269                                = 0x10D,
    CUE_INBOUND_FIGHTERS_285                        = 0x11D,
    CUE_THROTTLE_UP_ROGUES_WE_HAVE_TO_312           = 0x138,
    CUE_OKAY_ROGUES_LET_S_KEEP_THE_CREW_313         = 0x139,
    CUE_RIGHT_WITH_YOU_BOSS_495                     = 0x1EF,
    CUE_I_COPY_483                                  = 0x1E3,
    CUE_TAKE_OUT_THOSE_TANKS_501                    = 0x1F5,
};

/* ------------------------------------------------------------------ */
/*  Music box name literal, defined in game_level2_globals.c.          */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_LEVELSETTINGS_609298[];

/* ------------------------------------------------------------------ */
/*  Level-2 search-location latches, defined in game_level2_globals.c. */
/* ------------------------------------------------------------------ */
extern int game_Level2_SearchLocFoundA_653A80; /* 0x653A80 -- found-ship cutscene latch, search location A */
extern int game_Level2_SearchLocFoundB_653A84; /* 0x653A84 -- found-ship cutscene latch, search location B */
extern int game_Level2_SearchLocFoundC_653A88; /* 0x653A88 -- found-ship cutscene latch, search location C */

/* ------------------------------------------------------------------ */
/*  Game-system flag index list {110, 111, 112, 0} (bytes 6E 6F 70 00), */
/*  consumed by mission_SetGameSystemFlagList_40B2D5 in                 */
/*  game_Level2_EnterLevelMusic_4DFFA4, which clears all three flags.   */
/*  Uppercase literal name kept as given.                               */
/* ------------------------------------------------------------------ */
extern unsigned char NOP_609270[4];

#ifdef __cplusplus
}
#endif
