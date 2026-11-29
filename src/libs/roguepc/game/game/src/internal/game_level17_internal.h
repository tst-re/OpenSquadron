#pragma once

/**
 * @file game_level17_internal.h
 * @brief Cross-lib forward declarations + Level-17-local string literals
 *        consumed by game_level17.c / game_level17_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-17-local declarations only.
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
/*  Level-17 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCueDelayed_40BB5D takes a plain     */
/*  `int cueId` (the enum itself has not been ported wholesale), so      */
/*  these are declared as plain enum constants local to this TU.        */
/* ------------------------------------------------------------------ */
enum game_level17_speech_cue {
    CUE_RAOWR_1                                    = 0x1,
    CUE_ROMF_2                                      = 0x2,
    CUE_ROMF_3                                      = 0x3,
    CUE_YEE_HA_141                                  = 0x8D,
    CUE_HELP_ME_OUT_HERE_147                        = 0x93,
    CUE_I_M_HIT_150                                 = 0x96,
    CUE_I_COPY_282                                  = 0x11A,
    CUE_HAN_CHEWIE_WHA_WHAT_ARE_YOU_DOING_317       = 0x13D,
    CUE_THANKS_HAN_AND_GOOD_LUCK_319                = 0x13F,
    CUE_CUT_THE_CHATTER_WEDGE_HOLD_EM_OFF_322       = 0x142,
    CUE_HELP_ME_OUT_HERE_428                        = 0x1AC,
    CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_486        = 0x1E6,
    CUE_MORE_FIGHTERS_INBOUND_ON_ONE_491            = 0x1EB,
    CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496            = 0x1F0,
    CUE_SORRY_I_M_OUT_499                           = 0x1F3,
    CUE_AH_THEY_GOT_MY_STABILIZER_503               = 0x1F7,
    CUE_FIRE_PROTON_TORPEDOES_537                   = 0x219,
    CUE_WE_JUST_LOST_ROGUE_NINE_558                 = 0x22E,
    CUE_INCOMING_TIES_582                           = 0x246,
    CUE_LOOK_AT_THE_SIZE_OF_THAT_THING_692          = 0x2B4,
    CUE_LUKE_YOU_VE_SWITCHED_OFF_YOUR_696           = 0x2B8,
};

/* ------------------------------------------------------------------ */
/*  L3DP cutscene-camera / music-range name literals genuinely missing   */
/*  everywhere (not owned by camera.lib or any other already-linked      */
/*  lib) -- new definitions in game_level17_globals.c; extern-declared   */
/*  here. Content reconstructed from the byte extent to the next data    */
/*  item in the master export:                                           */
/*    0x6098BC -> 0x6098C3 = 0x07 (7) bytes  -> "Cam_01"                (6+NUL) */
/*    0x6098C4 -> 0x6098DA = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL) */
/*    Screaming case, read back from .data. Do not "correct" it.          */
/*  (the latter is identical content to MUSICRNG_LEVELSETTINGS_609298 /  */
/*  _609688 -- the same literal is duplicated per-level in .rdata, as     */
/*  already observed for Level 2 / Level 12).                            */
/* ------------------------------------------------------------------ */
extern char CAM_01_6098BC[];
extern char MUSICRNG_LEVELSETTINGS_6098C4[];

#ifdef __cplusplus
}
#endif
