#pragma once

/**
 * @file game_level10_internal.h
 * @brief Cross-lib forward declarations consumed by game_level10.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-10-local declarations only.
 *
 * Unlike Level 9 / Level 3, the Level-10 (Battle Above Taloraan) mission
 * script owns no per-mission scratch-state globals and no L3DP box/camera
 * name literals -- every data item referenced by game_Level10_Initialize /
 * Restart / Finalize / Tick and its 22 event callbacks is either a mission
 * register/counter/flag index (plain integer literal) or a speech-cue id
 * (declared as the local enum below). Confirmed against the master data
 * export: the per-level scratch-state array has no Level-10 entry --
 * game_Level9_LostCount_653AFC (0x653AFC) is immediately followed by
 * game_Level11_Flag22First_653B00 (0x653B00), a 4-byte gap that exactly matches
 * one `unsigned char[4]` slot with nothing attributable to Level 10. No new
 * TU (`game_level10_globals.c`) is needed for this batch.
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
/*  Level-10 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCue_40BB46 / _Delayed_40BB5D take   */
/*  a plain `int cueId` (the enum itself has not been ported wholesale), */
/*  so these are declared as plain enum constants local to this TU.      */
/* ------------------------------------------------------------------ */
enum game_level10_speech_cue {
    CUE_RETURN_TO_BASE_COMMANDER_85                = 0x55,
    CUE_CHECK_YOUR_FIRE_170                        = 0xAA,
    CUE_EXCELLENT_WORK_177                         = 0xB1,
    CUE_IF_YOU_CAN_T_HANDLE_YOUR_182               = 0xB6,
    CUE_SKYWALKER_WHAT_ARE_YOU_DOING_196           = 0xC4,
    CUE_NICE_JOB_SKYWALKER_I_M_BEGINNING_229       = 0xE5,
    CUE_THIS_REMINDS_ME_OF_BESPIN_MY_234           = 0xEA,
    CUE_IT_S_THE_TIBANNA_GAS_CALIBRATE_TO_235      = 0xEB,
    CUE_CHECK_YOUR_FIRE_SKYWALKER_THOSE_236        = 0xEC,
    CUE_STANDARD_IMPERIAL_SWARM_MANEUVER_237       = 0xED,
    CUE_THERE_S_A_LOT_OF_IMPERIAL_238              = 0xEE,
    CUE_STICK_TO_THE_OBJECTIVES_287                = 0x11F,
    CUE_HERE_S_SOMETHING_ADVANCED_LASERS_345       = 0x159,
    CUE_THE_BLUE_ONES_ARE_CIVILIAN_LET_S_359       = 0x167,
    CUE_CHECK_YOUR_FIRE_535                        = 0x217,
    CUE_GOOD_SHOOTING_540                          = 0x21C,
    CUE_GOOD_JOB_541                               = 0x21D,
    CUE_EXCELLENT_WORK_542                         = 0x21E,
    CUE_I_M_HAVING_TROUBLE_WITH_MY_580             = 0x244,
    CUE_INCOMING_TIES_582                          = 0x246,
    CUE_GOOD_WORK_601                              = 0x259,
};

#ifdef __cplusplus
}
#endif
