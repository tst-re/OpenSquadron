#pragma once

/**
 * @file snd_check_files.h
 * @brief Builds valid sound files that use every part of the formats, for the tests of the checks.
 *
 * The tests damage them at the offsets given here. The layouts are described in docs/formats/snd.md, snd-macro.md and
 * sng.md.
 */

#include <stddef.h>
#include <stdint.h>

#define CHECK_FILE_CAPACITY 4096u

/* Contents */
#define CHECK_SONG_GROUP 1u
#define CHECK_EFFECT_GROUP 2u
#define CHECK_SONG_ID 3u
#define CHECK_EFFECT_ID 5
#define CHECK_EFFECT_COUNT 2u
#define CHECK_PROGRAMS 4u /* program keys 0 to 3: a macro, a keymap, a layer, a layer that does not exist */

/** @brief A file in memory; size counts the used bytes. */
struct check_file
{
    _Alignas(8) uint8_t data[CHECK_FILE_CAPACITY];
    size_t size;
};

/** @brief The four files of the audio groups, a song, and where their parts are. */
struct check_files
{
    struct check_file proj;
    struct check_file pool;
    struct check_file sdir;
    struct check_file samp;
    struct check_file song;

    /* proj_SND */
    size_t effectGroup;
    size_t macroList;
    size_t melodicTable;
    size_t songRecord;
    size_t effectTable;
    size_t projEnd; /* end mark of the chain */

    /* pool_SND: the first record of each section, and the operations of macro 1 */
    size_t macros;
    size_t envelopes;
    size_t curve;
    size_t keymap;
    size_t layer;
    size_t macroOps;

    /* Song */
    size_t trackTable;
    size_t channelMap;
    size_t regionTable;
    size_t tempoTable;
    size_t track;       /* 3 records: region 0, region 1, loop */
    size_t region;      /* region 1, with both streams */
    size_t regionEvent; /* its end event */
};

void check_BuildFiles(struct check_files *files);

void check_Put16(uint8_t *data, unsigned int value);
void check_Put32(uint8_t *data, uint32_t value);
