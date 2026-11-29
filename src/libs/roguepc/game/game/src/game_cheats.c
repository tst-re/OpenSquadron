/**
 * @file game_cheats.c
 * @brief Passcode (cheat) validation: CRC-32 hashing of a typed code, the
 *        35-slot hash table, set/clear of the game_CheatFlags_704248 bits and
 *        the persistent-slot predicate.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\frontend\cheats.c
 */

#include <stdbool.h>
#include <stdint.h>

#include "game/cheats.h"
#include "game/level_state.h" /* game_CheatFlags_704248 */
#include "gsys/memory.h"      /* gsys_Malloc_5846F0 / gsys_free_584960 */
#include "gsys/log.h"         /* gsys_ReportFatalAssert */

/** Original _assert(msg, file, line): reports and returns, execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Data (cheats.c .data / .rdata).                                    */
/* ------------------------------------------------------------------ */

/** Original: game_CheatHashes (0x5EB300). CRC-32 (seed 0xFAC5FAC5, no final
 *  XOR) of the first 10 bytes of each of the 35 passcode slots; entry 35 is
 *  the 0 sentinel. */
static const uint32_t game_CheatHashes_5EB300[36] = {
    0x00A9376Cu, 0x805F0F41u, 0xB68659F0u, 0x4AA10C79u, 0x0CE22BCBu, 0x2E1079FFu,
    0xA80DB204u, 0x91EECDDDu, 0x1E671117u, 0x50526652u, 0x72450975u, 0xFE0AA95Fu,
    0xCA01C401u, 0x99BF247Du, 0x262FFC1Du, 0xE7D7DA0Au, 0x2924C00Cu, 0xD4B04D32u,
    0x64474B16u, 0xFD3049DAu, 0x06B3B920u, 0xE21F2FA8u, 0x72CBE48Cu, 0x92213E97u,
    0xB12B1CF9u, 0x384D3AEBu, 0xA9F611F6u, 0x47DB24F6u, 0x3E6CC9DEu, 0x2D3F7565u,
    0xC8C76235u, 0x425DADD1u, 0x65D300E9u, 0x38547007u, 0x646A2B91u, 0x00000000u,
};

/** Original: game_PersistentCheatSlots (0x5EB390). 0xFF-terminated list of the
 *  cheat slots stored in the saved settings (CHEAT_CONCERT_HALL,
 *  CHEAT_AT_THE_MOVIES, CHEAT_LOWRES_MODES, CHEAT_FF_CONTROL, CHEAT_FF_ENABLE). */
static const uint8_t game_PersistentCheatSlots_5EB390[8] = {
    19u, 20u, 30u, 33u, 34u, 255u, 0u, 0u
};

/** Original: CHEATS_C_5EB398 (assert source path). */
static const char CHEATS_C_5EB398[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\cheats.c";
/** Original: CODE_TABLE_NEQ_NULL_5EB3C8 (assert expression). */
static const char CODE_TABLE_NEQ_NULL_5EB3C8[] = "code_table != NULL";

/* ------------------------------------------------------------------ */
/*  Functions.                                                          */
/* ------------------------------------------------------------------ */

char __cdecl game_ActivateCheat_4291E0(const char *cheatCode, char mode, char *outIsPersistent)
{
    uint8_t   headSlot;
    uint32_t  hash;
    uint8_t   slot;
    bool      isActive;
    bool      matched;
    uint32_t *crcTable;

    isActive = 0;
    matched = 0;
    crcTable = game_BuildCRC32Table_42959E();
    hash = game_HashString_429549(crcTable, (char *)cheatCode, 0xAu);
    for (slot = 0; slot < 0x23u; ++slot) {
        if (game_CheatHashes_5EB300[slot] == hash) {
            if (mode) {
                if (mode == 1)
                    game_CheatFlags_704248[(int)slot >> 5] &= ~(1 << (slot & 0x1F));
            } else {
                game_CheatFlags_704248[(int)slot >> 5] |= 1 << (slot & 0x1F);
            }
            isActive = ((1 << (slot & 0x1F)) & game_CheatFlags_704248[(int)slot >> 5]) != 0;
            matched = 1;
            if (((1 << (slot & 0x1F)) & game_CheatFlags_704248[(int)slot >> 5]) != 0
                && slot >= 7u && slot <= 0x12u) {
                /* slots 7..18 (head variants) are exclusive: clear all, re-set this one */
                for (headSlot = 7; headSlot <= 0x12u; ++headSlot)
                    game_CheatFlags_704248[(int)headSlot >> 5] &= ~(1 << (headSlot & 0x1F));
                game_CheatFlags_704248[(int)slot >> 5] |= 1 << (slot & 0x1F);
            }
            break;
        }
    }
    gsys_free_584960(crcTable);
    *outIsPersistent = 0;
    if (matched && game_IsPersistentCheat_429642(slot))
        *outIsPersistent = 1;
    if (matched && slot == 4)
        matched = 0;   /* slot 4 (CHEAT_SILENT_4): bit changed but reported as no match */
    if (matched)
        return (char)(2 - isActive);   /* 1 = bit now set, 2 = bit now clear */
    else
        return 0;
}

int game_GetNumCheats_429494(void)
{
    int activeCount;
    int slot;

    activeCount = 0;
    for (slot = 0; slot < 35; ++slot) {
        if (((1 << (slot & 0x1F)) & game_CheatFlags_704248[slot >> 5]) != 0)
            ++activeCount;
    }
    return activeCount;
}

uint8_t __cdecl game_GetCheatIndex_4294EB(char *cheatStr)
{
    uint32_t  hash;
    int       slot;
    uint32_t *crcTable;

    crcTable = game_BuildCRC32Table_42959E();
    hash = game_HashString_429549(crcTable, cheatStr, 0xAu);
    for (slot = 0; slot < 35 && game_CheatHashes_5EB300[slot] != hash; ++slot)
        ;
    gsys_free_584960(crcTable);
    return (uint8_t)slot;
}

uint32_t __cdecl game_HashString_429549(uint32_t *crcTable, char *str, uint32_t len)
{
    uint32_t pos;
    uint32_t crc;

    crc = 0xFAC5FAC5u;
    for (pos = 0; pos < len; ++pos)
        crc = (crc >> 8) ^ crcTable[(uint8_t)(str[pos] ^ crc)];
    return crc;
}

uint32_t *game_BuildCRC32Table_42959E(void)
{
    uint32_t  byteValue;
    uint32_t  bit;
    uint32_t  crc;
    uint32_t *crcTable;

    crcTable = (uint32_t *)gsys_Malloc_5846F0(0x400u, 0);
    if (!crcTable)
        _assert(CODE_TABLE_NEQ_NULL_5EB3C8, CHEATS_C_5EB398, 278);
    for (byteValue = 0; byteValue < 0x100; ++byteValue) {
        crc = byteValue;
        for (bit = 0; bit < 8; ++bit) {
            if ((crc & 1) != 0)
                crc = (crc >> 1) ^ 0xEDB88320u;
            else
                crc >>= 1;
        }
        crcTable[byteValue] = crc;
    }
    return crcTable;
}

bool __cdecl game_IsPersistentCheat_429642(uint8_t cheatIndex)
{
    uint8_t listPos;

    for (listPos = 0; ; ++listPos) {
        if (game_PersistentCheatSlots_5EB390[listPos] == 255)
            return 0;
        if (game_PersistentCheatSlots_5EB390[listPos] == cheatIndex)
            break;
    }
    return 1;
}
