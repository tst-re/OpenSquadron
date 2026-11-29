/**
 * @file game_frontend.c
 * @brief Frontend support left outside main_frontend.c: the per-run mission stats,
 *        the level -> base craft table, the frontend re-entry latches, two
 *        empty hooks and the Koelsch (Naboo N-1) material validation.
 *
 * The frontend state machine itself is in game_main_frontend.c.
 *
 * Original source files: game.c, add_craft.c (ValidateKoelschResource).
 */

#include <stdint.h>

#include "game/frontend.h"
#include "game/game.h"        /* game_ThreadIndex_704FF0 */
#include "game/level_state.h" /* game_level_state + game_LevelState_704220 */
#include "boot/app_state.h"   /* app_launch_config */
#include "gsys/resource.h"    /* gsys_GetResourceLength / LoadResource / GetData / UnloadResource */
#include "gsys/memory.h"      /* gsys_Malloc_5846F0 / gsys_free_584960 */
#include "gsys/log.h"         /* gsys_ReportFatalAssert (original _assert, continues) */

/* ------------------------------------------------------------------ */
/*  Frontend globals (game.c .data).                                   */
/* ------------------------------------------------------------------ */

/** @brief Per-run mission statistics. Original: mission_RunStats (0x7041D0). */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
struct mission_run_stats mission_RunStats_7041D0 = { 0 };

/** @brief Level id -> default craft variant. Original: game_LevelBaseCraft (0x5F8498). */
int game_LevelBaseCraft_5F8498[19] = { 0, 0, 2, 4, 0, 0, 4, 1, 0, 0, 2, 4, 0, 1, 0, 3, 7, 0, 4 };

/** @brief Frontend re-entry sub-state flags. Original: 0x704962 / 0x704963. */
/* game_FrontendReentry_704962, game_FrontendReentryAux_704963: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */

/* The Naboo N-1 material resource key, at 0x602AD0 (length query) and
 * 0x602B20 (load): "koelsch_HMT", the gsys resource-key form of
 * resources/game/data2/koelsch.HMT. */
static const char KOELSCH_HMT_602AD0[] = "koelsch_HMT";
static const char KOELSCH_HMT_602B20[] = "koelsch_HMT";

/* add_craft.c assertion strings (0x602B10 message, 0x602ADC source path). */
static const char DATA_NEQ_NULL_602B10[] = "data != NULL";
static const char ADD_CRAFT_C_602ADC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\add_craft\\add_craft.c";

/** @brief Validate the texture table of the "koelsch_HMT" craft material resource.
 *  Original: add_craft.c */
int __cdecl addCraft_ValidateKoelschResource_4D9D92(int a1)
{
    unsigned short entryCount;
    unsigned int   size;
    int            handleIndex;
    unsigned short i;
    unsigned int   tableOffset;
    void          *data;
    int            v8;

    v8 = 0;
    size = (unsigned int)gsys_GetResourceLength_5873F0(1, KOELSCH_HMT_602AD0);
    data = gsys_Malloc_5846F0(size, 0);
    if ( !data )
        gsys_ReportFatalAssert(DATA_NEQ_NULL_602B10, ADD_CRAFT_C_602ADC, 898);
    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0, 1, KOELSCH_HMT_602B20, 0);
    gsys_GetData_587500(game_ThreadIndex_704FF0, 0, (unsigned int)handleIndex, 0, (int)size, data);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
    /* Header dword at byte offset 4 holds the entry-table byte offset. */
    tableOffset = *(unsigned int *)((char *)data + 4);
    if ( tableOffset <= size && (tableOffset & 3) == 0 )
    {
        /* Entry count is a word at byte offset tableOffset. */
        entryCount = *(unsigned short *)((char *)data + tableOffset);
        if ( entryCount <= 0x28u )
        {
            for ( i = 0;
                  i < entryCount
               && tableOffset < size
               && *(unsigned int *)((char *)data + tableOffset + 4)
               && (*(unsigned int *)((char *)data + tableOffset + 4) & 3) == 0
               && *(unsigned int *)((char *)data + tableOffset + 4) <= size
               && *(unsigned int *)((char *)data + tableOffset + 40)
               && (*(unsigned int *)((char *)data + tableOffset + 40) & 3) == 0
               && *(unsigned int *)((char *)data + tableOffset + 40) <= size;
                  ++i )
            {
                tableOffset += 52;
            }
            if ( i == entryCount )
                v8 = a1;
        }
    }
    gsys_free_584960(data);
    return v8;
}
