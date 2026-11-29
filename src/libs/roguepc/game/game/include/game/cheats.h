#pragma once

/**
 * @file cheats.h
 * @brief Canonical cheat-unlock bit masks for @ref game_CheatFlags_704248.
 *
 * Single source of truth for the @c CHEATF_* bits. Before this header
 * existed each consumer carried its own private @c #define copy and
 * several of those copies disagreed with the binary, so a gate could
 * silently test the wrong bit.
 *
 * Values mirror the binary's @c game_cheat_mask enum (see
 * the original type definitions). Every mask that a ported
 * call site actually reads was additionally confirmed against the
 * instruction operand in the retail image, e.g. the page-subfamily gate
 * in @c title_RunBonusMenu_45B880 at 0x45BE47 / 0x45BE5D masks 0x80000
 * and 0x100000 respectively.
 *
 * Bits are spread across two DWORDs: index 0 holds cheats 0..31 (the
 * masks below), index 1 holds cheats 32..34. Note that a few masks are
 * read through @c game_CheatFlags_704248[1] as well -- the mask value is
 * the same, only the word index differs.
 *
 * The passcode functions below live in game_cheats.c.
 *
 * Original source file: frontend\cheats.c (cheat table + activation).
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Cheat-unlock bit masks applied to @ref game_CheatFlags_704248.
 *
 * Original: game_cheat_mask (typelib).
 */
enum game_cheat_mask {
    CHEATF_BONUS_MISSION_A  = 0x1,          /**< bonus mission A unlocked. */
    CHEATF_SECRET_CRAFT     = 0x2,          /**< secret craft (V-wing) unlocked. */
    CHEATF_FALCON           = 0x4,          /**< Millennium Falcon unlocked. */
    CHEATF_TIE_INTERCEPTOR  = 0x8,          /**< TIE interceptor unlocked. */
    CHEATF_SILENT_4         = 0x10,
    CHEATF_DEV_TEAM_PIC     = 0x20,         /**< dev-team picture unlocked. */
    CHEATF_EXPERT           = 0x40,         /**< expert mode (reduced craft health). */
    CHEATF_HEAD_1           = 0x80,
    CHEATF_HEAD_2           = 0x100,
    CHEATF_HEAD_3           = 0x200,
    CHEATF_HEAD_4           = 0x400,
    CHEATF_CREDITS          = 0x800,
    CHEATF_HEAD_6           = 0x1000,
    CHEATF_HEAD_7           = 0x2000,
    CHEATF_UNK_14           = 0x4000,
    CHEATF_AT_ST            = 0x8000,       /**< AT-ST playable. */
    CHEATF_HEAD_10          = 0x10000,
    CHEATF_HEAD_11          = 0x20000,
    CHEATF_HEAD_12          = 0x40000,
    CHEATF_CONCERT_HALL     = 0x80000,      /**< "concert hall" music room (MAESTRO). */
    CHEATF_AT_THE_MOVIES    = 0x100000,     /**< "at the movies" cutscene player (DIRECTOR). */
    CHEATF_UNK_21           = 0x200000,
    CHEATF_INFINITE_LIVES   = 0x400000,
    CHEATF_UNK_23           = 0x800000,
    CHEATF_ALL_POWERUPS     = 0x1000000,
    CHEATF_UNK_25           = 0x2000000,
    CHEATF_BONUS_MISSION_16 = 0x4000000,
    CHEATF_BONUS_MISSION_17 = 0x8000000,
    CHEATF_BONUS_MISSION_18 = 0x10000000,
    CHEATF_UNK_29           = 0x20000000,
    CHEATF_LOWRES_MODES        = 0x40000000,
    CHEATF_UNK_31           = 0x80000000,
};

/* ------------------------------------------------------------------ */
/*  Passcode functions (game_cheats.c, original frontend\cheats.c).     */
/* ------------------------------------------------------------------ */

/**
 * @brief Validate a passcode and set or clear its cheat bit.
 * @param cheatCode Passcode (10 bytes are hashed; callers pad with '-').
 * @param mode 0 = activate, 1 = deactivate.
 * @param outIsPersistent Out: 1 if the matched slot is persistent, else 0.
 * @return 0 = no match (or slot 4), 1 = slot bit now set, 2 = slot bit now clear.
 *
 * Original: cheats.c
 */
char __cdecl game_ActivateCheat_4291E0(const char *cheatCode, char mode, char *outIsPersistent);
/**
 * @brief Count the active cheat slots.
 *
 * Original: cheats.c
 */
int game_GetNumCheats_429494(void);
/**
 * @brief Resolve a passcode to its cheat slot index.
 * @param cheatStr Passcode (10 bytes are hashed).
 * @return Slot index 0..34, or 35 when no slot matches.
 * @details Builds a CRC table, hashes the first 10 bytes of @p cheatStr (seed 0xFAC5FAC5) and returns
 *          the first slot of game_CheatHashes_5EB300 holding that hash. The table is freed before
 *          returning. Callers zero-extend the byte and compare it with 35.
 */
uint8_t __cdecl game_GetCheatIndex_4294EB(char *cheatStr);
/**
 * @brief CRC-32 of a byte string with seed 0xFAC5FAC5.
 * @param crcTable 256-entry CRC table.
 * @param str Input bytes.
 * @param len Number of bytes to hash (passcodes use 10).
 * @return CRC value.
 * @details Reflected table-driven CRC-32 (table from game_BuildCRC32Table_42959E, poly 0xEDB88320),
 *          initial value 0xFAC5FAC5, no final XOR: crc = table[(crc ^ str[i]) & 0xFF] ^ (crc >> 8). The
 *          byte is loaded with movsx; the & 0xFF makes the sign irrelevant.
 *
 * Original: cheats.c
 */
uint32_t __cdecl game_HashString_429549(uint32_t *crcTable, char *str, uint32_t len);
/**
 * @brief Allocate + fill the 256-entry CRC-32 table (caller frees).
 *
 * Original: cheats.c
 */
uint32_t *game_BuildCRC32Table_42959E(void);
/**
 * @brief Test whether a cheat slot is persistent (stored in the settings).
 * @param cheatIndex Cheat slot index (0..34).
 * @return true if the slot is persistent.
 * @details Scans game_PersistentCheatSlots_5EB390 = {19, 20, 30, 33, 34, 0xFF} (CHEAT_CONCERT_HALL,
 *          CHEAT_AT_THE_MOVIES, CHEAT_LOWRES_MODES, CHEAT_FF_CONTROL, CHEAT_FF_ENABLE) up to the 0xFF
 *          terminator. Persistent slots are copied to game_SavedSettings_6477F0.persistentCheatFlags by
 *          game_SaveSettings_43BAA8 and back by game_RestoreSettings_43B8FB.
 *
 * Original: cheats.c
 */
bool __cdecl game_IsPersistentCheat_429642(uint8_t cheatIndex);

#ifdef __cplusplus
}
#endif
