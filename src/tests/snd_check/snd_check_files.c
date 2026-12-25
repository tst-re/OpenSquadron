/**
 * @file snd_check_files.c
 * @brief Builds valid sound files for the tests of the checks (see snd_check_files.h).
 */

#include <stdarg.h>
#include <setjmp.h>
#include <string.h>

#include "snd_check_files.h"

#include <cmocka.h>

#define PROJ_HEADER_SONG 40
#define PROJ_HEADER_EFFECT 32
#define SAMPLE_VALUES 400
#define SAMPLE_COUNT 2

void check_Put16(uint8_t *data, unsigned int value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

void check_Put32(uint8_t *data, uint32_t value)
{
    check_Put16(data, value & 0xFFFF);
    check_Put16(data + 2, value >> 16);
}

/* Adds bytes to the end of a file and returns their offset. */
static size_t check_Add(struct check_file *file, const void *bytes, size_t count)
{
    const size_t offset = file->size;

    assert_true(offset + count <= sizeof(file->data));

    if (bytes != NULL)
    {
        memcpy(file->data + offset, bytes, count);
    }

    file->size += count;

    return offset;
}

static size_t check_Add8(struct check_file *file, unsigned int value)
{
    const uint8_t byte = (uint8_t)value;

    return check_Add(file, &byte, 1);
}

static size_t check_Add16(struct check_file *file, unsigned int value)
{
    uint8_t bytes[2];

    check_Put16(bytes, value);

    return check_Add(file, bytes, sizeof(bytes));
}

static size_t check_Add32(struct check_file *file, uint32_t value)
{
    uint8_t bytes[4];

    check_Put32(bytes, value);

    return check_Add(file, bytes, sizeof(bytes));
}

/* proj_SND */

/* Ends a list of ids and fills it up to 4 bytes. */
static void check_EndList(struct check_file *proj)
{
    check_Add16(proj, 0xFFFF);

    while (proj->size % 4 != 0)
    {
        check_Add16(proj, 0xFFFF);
    }
}

/* Writes an offset field of a group; the offsets count from byte 8 of the group. */
static void check_LinkGroup(struct check_file *proj, size_t group, int field, size_t offset)
{
    check_Put32(proj->data + group + 8 + 4 * (size_t)field, (uint32_t)(offset - group - 8));
}

/* The id lists of a group: all objects of the pool. Returns the offset of the first one. */
static size_t check_AddLists(struct check_file *proj, size_t group)
{
    static const uint16_t macros[] = {1, 2, 3, 4, 5, 0xFFFF};
    static const uint16_t samples[] = {1, 2, 0xFFFF};
    static const uint16_t envelopes[] = {0xC001, 1, 0xFFFF};
    static const uint16_t keymaps[] = {0x4001, 0xFFFF};
    static const uint16_t layers[] = {0x8001, 0xFFFF};
    static const uint16_t *const lists[] = {macros, samples, envelopes, keymaps, layers};
    const size_t first = proj->size;
    int list;
    int i;

    for (list = 0; list < 5; ++list)
    {
        check_LinkGroup(proj, group, list, proj->size);

        for (i = 0; lists[list][i] != 0xFFFF; ++i)
        {
            check_Add16(proj, lists[list][i]);
        }

        check_EndList(proj);
    }

    return first;
}

static void check_AddDescriptor(struct check_file *proj, unsigned int object, unsigned int channel,
                                unsigned int program)
{
    check_Add16(proj, object);
    check_Add8(proj, 10);                       /* priority */
    check_Add8(proj, object == 0x8001 ? 1 : 8); /* voices; those of the layer replace each other */
    check_Add8(proj, channel);
    check_Add8(proj, program);
    check_Add16(proj, 0);
}

static void check_BuildProj(struct check_files *files)
{
    static const uint16_t objects[CHECK_PROGRAMS] = {1, 0x4001, 0x8001, 0x8099};
    struct check_file *proj = &files->proj;
    unsigned int i;

    check_Add(proj, NULL, PROJ_HEADER_SONG);
    check_Put16(proj->data + 4, CHECK_SONG_GROUP);
    files->macroList = check_AddLists(proj, 0);

    files->melodicTable = proj->size;
    check_LinkGroup(proj, 0, 5, proj->size);

    for (i = 0; i < CHECK_PROGRAMS; ++i)
    {
        check_AddDescriptor(proj, objects[i], i == 1 ? 5 : 0xFF, i);
    }

    check_AddDescriptor(proj, 0xFFFF, 0xFF, 0xFF);
    check_LinkGroup(proj, 0, 6, proj->size);
    check_AddDescriptor(proj, 2, 0xFF, 0);
    check_AddDescriptor(proj, 0xFFFF, 0xFF, 0xFF);

    files->songRecord = proj->size;
    check_LinkGroup(proj, 0, 7, proj->size);
    check_Add16(proj, CHECK_SONG_ID);
    check_Add16(proj, 0);

    for (i = 0; i < 16; ++i)
    {
        check_Add8(proj, i == 9 ? 0 : i % CHECK_PROGRAMS);
        check_Add8(proj, 127); /* volume */
        check_Add8(proj, 64);  /* pan */
        check_Add8(proj, 20);  /* reverb */
        check_Add32(proj, 0);
    }

    check_EndList(proj);
    check_Put32(proj->data, (uint32_t)proj->size);

    files->effectGroup = check_Add(proj, NULL, PROJ_HEADER_EFFECT);
    check_Put16(proj->data + files->effectGroup + 4, CHECK_EFFECT_GROUP);
    check_Put16(proj->data + files->effectGroup + 6, 1);
    check_AddLists(proj, files->effectGroup);

    files->effectTable = proj->size;
    check_LinkGroup(proj, files->effectGroup, 5, proj->size);
    check_Add16(proj, CHECK_EFFECT_COUNT);
    check_Add16(proj, 0);

    for (i = 0; i < CHECK_EFFECT_COUNT; ++i)
    {
        check_Add16(proj, CHECK_EFFECT_ID + i);
        check_Add16(proj, i == 0 ? 4 : 0x8001);
        check_Add8(proj, 4);  /* voices */
        check_Add8(proj, 20); /* priority */
        check_Add8(proj, 127);
        check_Add8(proj, 64);
        check_Add8(proj, 60);
        check_Add8(proj, 0);
        check_Add16(proj, 0);
    }

    check_Put32(proj->data + files->effectGroup, (uint32_t)(proj->size - files->effectGroup));
    files->projEnd = check_Add32(proj, 0xFFFFFFFF);
}

/* pool_SND */

/* Starts a record; its size is written by check_EndObject. */
static size_t check_BeginObject(struct check_file *pool, unsigned int id)
{
    const size_t record = check_Add32(pool, 0);

    check_Add16(pool, id);
    check_Add16(pool, 0);

    return record;
}

static void check_EndObject(struct check_file *pool, size_t record)
{
    check_Put32(pool->data + record, (uint32_t)(pool->size - record));
}

static size_t check_AddMacro(struct check_file *pool, unsigned int id, const uint8_t (*ops)[8], size_t count)
{
    const size_t record = check_BeginObject(pool, id);

    check_Add(pool, ops, 8 * count);
    check_EndObject(pool, record);

    return record;
}

static void check_BuildMacros(struct check_files *files)
{
    /* Bytes 2 and 3 name a macro, 4 and 5 a step, 6 and 7 a time or count. */
    static const uint8_t held[][8] = {
        {0x0C, 0x01, 0xC0},                /* envelope 0xC001 */
        {0x33, 12, 12},                    /* pitch wheel range */
        {0x40, 11, 100, 0, 0},             /* volume from controller 11 */
        {0x40, 1, 0xEC, 0xFF, 1},          /* and less with the mod wheel */
        {0x1C, 1, 20, 1, 0, 1, 200, 0},    /* vibrato, 200 ms */
        {0x28, 0, 5, 0, 0, 0},             /* key-off trap: macro 5 */
        {0x03, 100, 2, 0, 0, 0},           /* loud notes: macro 2 */
        {0x10, 1},                         /* start sample 1 */
        {0x07, 1, 0, 0, 0, 0, 0xFF, 0xFF}, /* wait for the key-off */
        {0x12},                            /* release */
        {0x00},
    };
    static const uint8_t loop[][8] = {
        {0x10, 2},
        {0x06, 0, 3, 0, 0, 0},       /* call macro 3 */
        {0x05, 0, 0, 0, 1, 0, 3, 0}, /* three times */
        {0x29},
        {0x12},
        {0x00},
    };
    static const uint8_t called[][8] = {
        {0x18, 3, 0, 1, 0, 1, 40, 0},   /* note key + 3, 40 ms */
        {0x0F, 100, 0, 1, 0, 1, 30, 0}, /* fade with curve 1 */
        {0x17, 58, 0, 62, 1, 0},        /* random key */
        {0x04, 0, 1, 0, 0, 0, 20, 0},   /* random wait below 20 ticks */
        {0x01, 1},                      /* return */
    };
    static const uint8_t effect[][8] = {
        {0x10, 1},
        {0x1B, 0, 1, 0, 0, 0, 50, 0},   /* portamento off, 50 ticks */
        {0x1D, 10, 20, 0, 0, 1, 40, 0}, /* pitch sweep */
        {0x50, 1, 100, 0},              /* oscillator 2 */
        {0x42, 0x83, 50, 0, 0},         /* drives the pitch wheel */
        {0x13, 128, 4, 0, 6, 0},        /* half the time one wait less */
        {0x07, 0, 0, 0, 0, 0, 60, 0},
        {0x11},
        {0x00},
    };
    static const uint8_t trap[][8] = {
        {0x0D, 100, 0, 1, 0, 0}, /* softer, with curve 1 */
        {0x12},
        {0x38, 0, 0, 0, 0xE8, 3, 0, 0}, /* age in 1000 ms */
        {0x00},
    };
    struct check_file *pool = &files->pool;

    files->macros = check_AddMacro(pool, 1, held, sizeof(held) / 8);
    files->macroOps = files->macros + 8;
    check_AddMacro(pool, 2, loop, sizeof(loop) / 8);
    check_AddMacro(pool, 3, called, sizeof(called) / 8);
    check_AddMacro(pool, 4, effect, sizeof(effect) / 8);
    check_AddMacro(pool, 5, trap, sizeof(trap) / 8);
    check_Add32(pool, 0xFFFFFFFF);
}

static void check_AddLayerEntry(struct check_file *pool, unsigned int macro, unsigned int low, unsigned int high)
{
    check_Add16(pool, macro);
    check_Add8(pool, low);
    check_Add8(pool, high);
    check_Add8(pool, 0xFE); /* two semitones down */
    check_Add8(pool, 100);  /* volume */
    check_Add16(pool, 1);
    check_Add8(pool, 80); /* pan */
    check_Add8(pool, 0);
    check_Add16(pool, 0);
}

static void check_BuildPool(struct check_files *files)
{
    struct check_file *pool = &files->pool;
    size_t record;
    unsigned int i;

    check_Add(pool, NULL, 16);
    check_Put32(pool->data, (uint32_t)pool->size);
    check_BuildMacros(files);

    /* Envelope 0xC001, curve 1 */
    check_Put32(pool->data + 4, (uint32_t)pool->size);
    files->envelopes = check_BeginObject(pool, 0xC001);
    check_Add16(pool, 20);
    check_Add16(pool, 50);
    check_Add16(pool, 0xC00);
    check_Add16(pool, 80);
    check_EndObject(pool, files->envelopes);
    files->curve = check_BeginObject(pool, 1);

    for (i = 0; i < 128; ++i)
    {
        check_Add8(pool, i * i / 127);
    }

    check_EndObject(pool, files->curve);
    check_Add32(pool, 0xFFFFFFFF);

    /* Keymap 0x4001: macro 1, macro 4, layer, nothing */
    check_Put32(pool->data + 8, (uint32_t)pool->size);
    files->keymap = check_BeginObject(pool, 0x4001);

    for (i = 0; i < 128; ++i)
    {
        static const uint16_t objects[] = {1, 4, 0x8001, 0xFFFF};

        check_Add16(pool, objects[i % 4]);
        check_Add8(pool, i % 5);
        check_Add8(pool, i % 7 == 0 ? 0x80 : 64);
        check_Add16(pool, 0);
        check_Add16(pool, 0);
    }

    check_EndObject(pool, files->keymap);
    check_Add32(pool, 0xFFFFFFFF);

    /* Layer 0x8001 */
    check_Put32(pool->data + 12, (uint32_t)pool->size);
    record = check_BeginObject(pool, 0x8001);
    files->layer = record;
    check_Add32(pool, 3);
    check_AddLayerEntry(pool, 0xFFFF, 0, 127);
    check_AddLayerEntry(pool, 1, 0, 127);
    check_AddLayerEntry(pool, 4, 40, 90);
    check_EndObject(pool, record);
    check_Add32(pool, 0xFFFFFFFF);
}

/* sdir_SND, samp_SND: sample 1 with a loop to its end, sample 2 without a loop */
static void check_BuildSamples(struct check_files *files)
{
    int sample;
    int i;

    for (sample = 1; sample <= SAMPLE_COUNT; ++sample)
    {
        check_Add32(&files->sdir, (uint32_t)sample);
        check_Add32(&files->sdir, (uint32_t)files->samp.size);
        check_Add32(&files->sdir, 60u << 24 | 22050u);
        check_Add32(&files->sdir, SAMPLE_VALUES);
        check_Add32(&files->sdir, sample == 1 ? 100 : 17);
        check_Add32(&files->sdir, sample == 1 ? SAMPLE_VALUES - 100 : 0);

        for (i = 0; i < SAMPLE_VALUES + 11; ++i)
        {
            const int phase = i % 100;

            check_Add16(&files->samp, (unsigned int)((phase < 50 ? phase : 100 - phase) * 600 - 15000) & 0xFFFF);
        }
    }

    check_Add32(&files->sdir, 0xFFFFFFFF);
}

/* Song */

static size_t check_AddRecord(struct check_file *song, uint32_t tick, unsigned int program, unsigned int region,
                              unsigned int last)
{
    const size_t offset = check_Add32(song, tick);

    check_Add8(song, program);
    check_Add8(song, program == 0xFF ? 0xFF : 110); /* volume */
    check_Add16(song, 0);
    check_Add16(song, region);
    check_Add16(song, last);

    return offset;
}

static size_t check_AddEvent(struct check_file *song, uint32_t tick, unsigned int duration, unsigned int data0,
                             unsigned int data1)
{
    const size_t offset = check_Add32(song, tick);

    check_Add16(song, duration);
    check_Add8(song, data0);
    check_Add8(song, data1);

    return offset;
}

static void check_BuildSong(struct check_files *files)
{
    static const uint8_t pitch[] = {0x08, 0x05, 0x81, 0x00, 0xFF, 0x80, 0x10, 0x20, 0x80, 0x00};
    static const uint8_t mod[] = {0x00, 0x90, 0x00, 0x20, 0x40, 0x80, 0x00};
    struct check_file *song = &files->song;
    size_t tracks[3];
    size_t regions[2];
    unsigned int i;

    check_Add(song, NULL, 24);
    check_Put32(song->data + 0x10, 120);
    check_Put32(song->data + 0x14, 96); /* loop start */

    files->track = check_AddRecord(song, 0, 0, 0, 0);
    check_AddRecord(song, 384, 1, 1, 0x0A02); /* two semitones up, velocity + 10 */
    check_AddRecord(song, 768, 0xFF, 0xFFFE, 1);
    tracks[0] = files->track;
    tracks[1] = check_AddRecord(song, 0, 2, 1, 0);
    check_AddRecord(song, 768, 0xFF, 0xFFFE, 0);
    tracks[2] = check_AddRecord(song, 192, 0, 0, 0); /* drums, no loop */
    check_AddRecord(song, 700, 0xFF, 0xFFFF, 0);

    files->trackTable = check_Add(song, NULL, 256);
    check_Put32(song->data, (uint32_t)files->trackTable);

    for (i = 0; i < 3; ++i)
    {
        check_Put32(song->data + files->trackTable + 4 * (size_t)i, (uint32_t)tracks[i]);
    }

    files->channelMap = song->size;
    check_Put32(song->data + 8, (uint32_t)song->size);

    for (i = 0; i < 64; ++i)
    {
        check_Add8(song, i == 0 ? 0 : i == 1 ? 2 : i == 2 ? 9 : 0xFF);
    }

    /* Region 0: notes, controllers, program. Region 1: notes and both streams. */
    regions[0] = check_Add32(song, 8);
    check_Add32(song, 0);
    check_Add32(song, 0);
    check_AddEvent(song, 0, 90, 60, 110);
    check_AddEvent(song, 24, 0, 0x80 + 127, 0x80 + 65); /* portamento on */
    check_AddEvent(song, 48, 0, 0x80 + 90, 0x80 + 11);
    check_AddEvent(song, 96, 90, 64, 80);
    check_AddEvent(song, 192, 0, 0x80 + 1, 0);
    check_AddEvent(song, 200, 100, 67, 90);
    check_AddEvent(song, 220, 0, 0x80 + 5, 1);
    check_AddEvent(song, 360, 0, 0xFF, 0xFF);

    regions[1] = check_Add32(song, 8);
    files->region = regions[1];
    check_Add32(song, 0);
    check_Add32(song, 0);
    check_AddEvent(song, 0, 300, 48, 100);
    check_AddEvent(song, 0, 300, 50, 70);
    check_AddEvent(song, 100, 40, 72, 120);
    files->regionEvent = check_AddEvent(song, 380, 0, 0xFF, 0xFF);
    check_Put32(song->data + files->region + 4, (uint32_t)check_Add(song, pitch, sizeof(pitch)));
    check_Put32(song->data + files->region + 8, (uint32_t)check_Add(song, mod, sizeof(mod)));

    while (song->size % 4 != 0)
    {
        check_Add8(song, 0);
    }

    files->regionTable = check_Add32(song, (uint32_t)regions[0]);
    check_Add32(song, (uint32_t)regions[1]);
    check_Put32(song->data + 4, (uint32_t)files->regionTable);

    files->tempoTable = check_Add32(song, 0);
    check_Add32(song, 140);
    check_Add32(song, 400);
    check_Add32(song, 200);
    check_Add32(song, 0xFFFFFFFF);
    check_Put32(song->data + 12, (uint32_t)files->tempoTable);
}

void check_BuildFiles(struct check_files *files)
{
    memset(files, 0, sizeof(*files));
    check_BuildProj(files);
    check_BuildPool(files);
    check_BuildSamples(files);
    check_BuildSong(files);
}
