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

#include <stdbool.h>
#include <stdint.h>

#include "game/frontend.h"
#include "game/game.h"        /* game_ThreadIndex_704FF0 */
#include "game/level_state.h" /* game_level_state + game_LevelState_704220 */
#include "boot/app_state.h"   /* app_launch_config */
#include "gsys/resource.h"    /* gsys_LoadFile */
#include "gsys/memory.h"      /* gsys_free_584960 */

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
 * to zero-init here to match the shipped load image.
 */
struct mission_run_stats mission_RunStats_7041D0 = { 0 };

/** @brief Level id -> default craft variant. Original: game_LevelBaseCraft (0x5F8498). */
int game_LevelBaseCraft_5F8498[19] = { 0, 0, 2, 4, 0, 0, 4, 1, 0, 0, 2, 4, 0, 1, 0, 3, 7, 0, 4 };

/** @brief Frontend re-entry sub-state flags. Original: 0x704962 / 0x704963. */
/* game_FrontendReentry_704962, game_FrontendReentryAux_704963: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */

/* The material resource of the Naboo N-1. */
static const char KOELSCH_HMT_602AD0[] = "koelsch_HMT";

/* The package "data2", registered after "data". */
#define ADDCRAFT_KOELSCH_PACKAGE 1

/* The most textures the table may have. */
#define ADDCRAFT_MAX_TEXTURES 40

/* An entry of the texture table, and how much of it is read: up to the offset of the name at 40. */
#define ADDCRAFT_TEXTURE_ENTRY_SIZE 52
#define ADDCRAFT_TEXTURE_ENTRY_READ 44

/* Checks an offset of the resource: not 0, a multiple of 4 and not past the end. */
static bool addCraft_IsOffsetValid(const char *field, unsigned int size)
{
    unsigned int offset = *(const unsigned int *)field;

    return offset != 0 && (offset & 3) == 0 && offset <= size;
}

/* Checks the texture table. The offset of the table is at 4, the number of textures at the start of the table. */
static bool addCraft_IsTextureTableValid(const char *data, unsigned int size)
{
    unsigned short texCount;
    unsigned short texIdx;
    unsigned int texCursor;

    /* Guard: the original reads the offset, the number and the entries also past the end of the file. */
    if (size < 8)
    {
        return false;
    }

    texCursor = *(const unsigned int *)(data + 4);

    if (texCursor > size - sizeof(texCount) || (texCursor & 3) != 0)
    {
        return false;
    }

    texCount = *(const unsigned short *)(data + texCursor);

    if (texCount > ADDCRAFT_MAX_TEXTURES)
    {
        return false;
    }

    for (texIdx = 0; texIdx < texCount; ++texIdx)
    {
        if (texCursor > size || size - texCursor < ADDCRAFT_TEXTURE_ENTRY_READ ||
            !addCraft_IsOffsetValid(data + texCursor + 4, size) || !addCraft_IsOffsetValid(data + texCursor + 40, size))
        {
            return false;
        }

        texCursor += ADDCRAFT_TEXTURE_ENTRY_SIZE;
    }

    return true;
}

float *__cdecl addCraft_ValidateKoelschResource_4D9D92(float *tint)
{
    void *data;
    int size;
    float *validTint = NULL;

    /* Port change: one call loads the file, and a file that is not there is not valid. The original goes on and
     * reads from address 4. */
    if (gsys_LoadFile(game_ThreadIndex_704FF0, ADDCRAFT_KOELSCH_PACKAGE, KOELSCH_HMT_602AD0, 0, &data, &size) !=
        GSYS_LOAD_FILE_OK)
    {
        return NULL;
    }

    if (addCraft_IsTextureTableValid(data, (unsigned int)size))
    {
        validTint = tint;
    }

    gsys_free_584960(data);
    return validTint;
}
