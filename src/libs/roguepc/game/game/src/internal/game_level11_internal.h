#pragma once

/**
 * @file game_level11_internal.h
 * @brief Cross-lib forward declarations + Level-11-local state consumed by
 *        game_level11.c / game_level11_globals.c.
 *
 * The mission-script API (flag / counter / register banks, condition and
 * timer registration, box helpers, speech and music cues) comes from
 * mission.lib's public header mission/mission.h, included below; this
 * header adds the Level-11-local declarations only.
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
/*  Level-11 mission script). Values transcribed from the master export */
/*  (Rogue Squadron.EXE_types.h, enum speech_cue) -- mission.lib's       */
/*  already-ported mission_PlaySpeechCueDelayed_40BB5D takes a plain     */
/*  `int cueId` (the enum itself has not been ported wholesale), so      */
/*  these are declared as plain enum constants local to this TU.        */
/* ------------------------------------------------------------------ */
enum game_level11_speech_cue {
    CUE_ROGUE_TEN_STANDING_BY_45                   = 0x2D,
    CUE_ROGUE_SEVEN_STANDING_BY_66                 = 0x42,
    CUE_RETURN_TO_BASE_COMMANDER_85                = 0x55,
    CUE_ROGUE_SQUADRON_MISSION_IS_A_93             = 0x5D,
    CUE_REBEL_INTRUDERS_BY_ORDER_OF_MOFF_146       = 0x92,
    CUE_ROGUE_EIGHT_STANDING_BY_155                = 0x9B,
    CUE_FIGHTERS_AT_TWO_SEVEN_173                  = 0xAD,
    CUE_ROGUE_SQUADRON_REPORT_IN_264               = 0x108,
    CUE_I_COPY_282                                 = 0x11A,
    CUE_I_M_ON_IT_283                              = 0x11B,
    CUE_THE_GATE_IS_DOWN_REPEAT_THE_GATE_584       = 0x248,
    CUE_MOFF_SEERDON_583                           = 0x247,
    CUE_THERE_THEY_ARE_LOOKS_LIKE_WE_LL_361        = 0x169,
    CUE_ABORT_MISSION_THE_AT_PTS_HAVE_363          = 0x16B,
    CUE_LET_S_MAKE_SURE_THEY_GET_TO_THE_362        = 0x16A,
    CUE_NOW_LET_S_GO_BACK_AND_TAKE_CARE_364        = 0x16C,
    CUE_WATCH_FOR_ENEMY_FIGHTERS_504               = 0x1F8,
    CUE_GOOD_JOB_541                               = 0x21D,
    CUE_EXCELLENT_WORK_542                         = 0x21E,
    CUE_ROGUE_NINE_STANDING_BY_605                 = 0x25D,
    CUE_WE_VE_DONE_IT_THE_AT_PTS_HAVE_586          = 0x24A,
    CUE_SIR_WE_VE_FOUND_SOME_SEEKER_754            = 0x2F2,
};

/* ------------------------------------------------------------------ */
/*  L3DP mission-box / cutscene-camera / music-range name literals.     */
/*  Genuinely missing everywhere; defined in game_level11_globals.c.     */
/* ------------------------------------------------------------------ */
extern char HEAVYLIFTERSHUTTLECAMERA_609598[];
extern char AT_PT_01_6095B4[];
extern char AT_PT_02_6095C0[];
extern char AT_PT_03_6095CC[];
extern char HEAVYLIFTERSHUTTLECAMERA_6095D8[];
extern char FACILITYCAMERA_6095F4[];
extern char MUSICRNG_LEVELSETTINGS_609604[];
extern char MUSICRNG_LEVELSETTINGS_60961C[];
extern char MUSICRNG_LEVELSETTINGS_609634[];
extern char MUSICRNG_LEVELSETTINGS_60964C[];
extern char MUSICRNG_LEVELSETTINGS_609664[];

/* ------------------------------------------------------------------ */
/*  Level-11 per-mission scratch state (all int except the float        */
/*  EscortMusicTimer). Reset by game_Level11_Initialize_4E2F30, used by */
/*  Tick_4E306E / UpdateEscortMusic_4E3775. Defined in                  */
/*  game_level11_globals.c.                                             */
/* ------------------------------------------------------------------ */
extern int   game_Level11_Flag22First_653B00;        /* 0x653B00 -- flag22 goal reached before flag124 */
extern int   game_Level11_FirstGoalDone_653B04;      /* 0x653B04 -- first of the two goals (flag22 / flag124) done */
extern int   game_Level11_EscortMusicMode_653B08;    /* 0x653B08 -- current MUSICRNG_LevelSettings field (2 = timed mode) */
extern int   game_Level11_ByteReg1Latch_653B0C;      /* 0x653B0C -- flag125 -> byte reg 1 = 1, one-shot */
extern int   game_Level11_MusicStartLatch_653B10;    /* 0x653B10 -- UpdateEscortMusic: Target = 0 step, one-shot */
extern float game_Level11_EscortMusicTimer_653B14;   /* 0x653B14 -- mode-2 hold countdown (seconds) */
extern int   game_Level11_SpeechBusy_653B18;         /* 0x653B18 -- speech queue blocked until float reg 7 >= 12 */
extern int   game_Level11_AtPtNearLatch_653B1C;      /* 0x653B1C -- AT_PT_0n within 16.0 -> secondary bit 1, one-shot */
extern int   game_Level11_EscortMusicRequest_653B20; /* 0x653B20 -- 0 idle, 1 requested (Target = 1), 2 consumed */
extern int   game_Level11_EscortMusicTarget_653B24;  /* 0x653B24 -- music field the helper returns to */
extern int   game_Level11_ByteReg0Latch_653B28;      /* 0x653B28 -- flag123 -> byte reg 0 = 1, one-shot */
extern int   game_Level11_ReportInLatch_653B2C;      /* 0x653B2C -- "Rogue Squadron, report in" step, one-shot */
extern int   game_Level11_ThereTheyAreLatch_653B30;  /* 0x653B30 -- "There they are" step, one-shot */
extern int   game_Level11_FacilityCamLatch_653B34;   /* 0x653B34 -- flag125 FacilityCamera step, one-shot */
extern int   game_Level11_SeerdonIntroLatch_653B38;  /* 0x653B38 -- Moff Seerdon intro step, one-shot */
extern int   game_Level11_GateDownLatch_653B3C;      /* 0x653B3C -- "The gate is down" step, one-shot */
extern int   game_Level11_Counter44Latch_653B40;     /* 0x653B40 -- counter44 == 2 step, one-shot */
extern int   game_Level11_Flag124First_653B44;       /* 0x653B44 -- flag124 goal reached before flag22 */

#ifdef __cplusplus
}
#endif
