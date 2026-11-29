/**
 * @file game_level14_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 14 (Seerdon's Revenge) mission script (game_level14.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming).
 *
 * Original source file: the level-14 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 *
 * String constants (blank in the master export). Every literal below is read
 * back byte-for-byte out of .data in the retail image: the anchors are
 * SCREAMING case, and only MUSICRNG_LevelSettings is mixed. Do not "correct"
 * the casing. Extents are first byte -> last byte, inclusive:
 *   0x609750 -> 0x609763 = 0x14 (20) bytes -> "MOFF_SEERDON_CAMERA"   (19+NUL)
 *   0x609764 -> 0x60977A = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *   0x60977C -> 0x609788 = 0x0D (13) bytes -> "MOFF_SEERDON"          (12+NUL)
 *   0x60978C -> 0x609798 = 0x0D (13) bytes -> "MOFF_SEERDON"          (12+NUL)
 *   0x60979C -> 0x6097A8 = 0x0D (13) bytes -> "MOFF_SEERDON"          (12+NUL)
 *   0x6097AC -> 0x6097B8 = 0x0D (13) bytes -> "MOFF_SEERDON"          (12+NUL)
 *   0x6097BC -> 0x6097C8 = 0x0D (13) bytes -> "MOFF_SEERDON"          (12+NUL)
 */

#include "internal/game_level14_internal.h"

char MOFF_SEERDON_CAMERA_609750[]             = "MOFF_SEERDON_CAMERA";
char MUSICRNG_LEVELSETTINGS_609764[]          = "MUSICRNG_LevelSettings";
char MOFF_SEERDON_60977C[]                    = "MOFF_SEERDON";
char MOFF_SEERDON_60978C[]                    = "MOFF_SEERDON";
char MOFF_SEERDON_60979C[]                    = "MOFF_SEERDON";
char MOFF_SEERDON_6097AC[]                    = "MOFF_SEERDON";
char MOFF_SEERDON_6097BC[]                    = "MOFF_SEERDON";

/* ------------------------------------------------------------------ */
/*  Level-14 per-mission scratch state -- reset by                      */
/*  game_Level14_Initialize_4E3EE0, read/written by Tick_4E40FE.         */
/*  SpeechBusy blocks the speech queue until float reg 7 >= 6.0; every   */
/*  other int latches one dialogue/objective branch once (MOFF_SEERDON   */
/*  box life stages, bacta losses, Seerdon entrance/taunt).              */
/* ------------------------------------------------------------------ */
int  game_Level14_SeerdonLife201Latch_653B58  = 0;
int  game_Level14_SeerdonLife401Latch_653B5C  = 0;
int  game_Level14_SeerdonLife601Latch_653B60  = 0;
int  game_Level14_SeerdonLife801Latch_653B64  = 0;
int  game_Level14_SeerdonLife1001Latch_653B68 = 0;
int  game_Level14_SpeechBusy_653B6C           = 0;
int  game_Level14_ClusterUpgradeLatch_653B70  = 0;
int  game_Level14_BactaLost2Latch_653B74      = 0;
int  game_Level14_IntroLatch_653B78           = 0;
int  game_Level14_SeerdonTauntLatch_653B7C    = 0;
int  game_Level14_CivilianWarnLatch_653B80    = 0;
int  game_Level14_SeerdonEntranceLatch_653B84 = 0;
int  game_Level14_BactaLost7Latch_653B88      = 0;
int  game_Level14_BactaLost10Latch_653B8C     = 0;
int  game_Level14_Secondary3Latch_653B90      = 0;
