/**
 * @file snd_check.c
 * @brief Checks of the sound files (see snd_check.h); the macros are in snd_check_macro.c.
 *
 * Guard: the whole file.
 */

#include <stdlib.h>

#include "snd/snd_check.h"

#include "snd_check_internal.h"

#define CHECK_LIST_END 0xFFFFu
#define CHECK_CHAIN_END 0xFFFFFFFFu

/* Programs and keys are looked up in tables of 128 entries. */
#define CHECK_MAX_PROGRAM 127
#define CHECK_CHANNELS 16
#define CHECK_NONE 0xFF

/* proj_SND */
#define PROJ_GROUP_TYPE 0x06
#define PROJ_OFFSET_BASE 0x08 /* the offsets of a group count from here */
#define PROJ_MACROS 0x08
#define PROJ_LISTS 5 /* macros, samples, envelopes, keymaps, layers */
#define PROJ_EFFECTS 0x1C
#define PROJ_MELODIC 0x1C
#define PROJ_DRUMS 0x20
#define PROJ_SONGS 0x24
#define PROJ_HEADER 32
#define PROJ_SONG_GROUP_HEADER 40
#define PROJ_TYPE_SONG 0
#define PROJ_TYPE_EFFECT 1
#define PROJ_DESC_SIZE 8
#define PROJ_DESC_CHANNEL 4
#define PROJ_DESC_PROGRAM 5
#define PROJ_SONG_SIZE 132
#define PROJ_SONG_CHANNELS 4
#define PROJ_SONG_CHANNEL_SIZE 8
#define PROJ_EFFECT_HEADER 4
#define PROJ_EFFECT_SIZE 12
#define PROJ_EFFECT_OBJECT 2

#define OBJECT_TYPE_MASK 0xC000u
#define OBJECT_TYPE_MACRO 0x0000u
#define OBJECT_TYPE_KEYMAP 0x4000u

/* pool_SND */
#define POOL_HEADER 16
#define POOL_PREFIX 8
#define POOL_ID 4
#define POOL_ENVELOPE_SIZE 8
#define POOL_CURVE_SIZE 128
#define POOL_KEYMAP_SIZE 1024
#define POOL_LAYER_HEADER 4
#define POOL_LAYER_ENTRY 12

/* sdir_SND */
#define SDIR_RECORD 24
#define SDIR_DATA 0x04
#define SDIR_COUNT 0x0C
#define SDIR_LOOP_START 0x10
#define SDIR_LOOP_LENGTH 0x14

/* The mixer reads 4 values and steps by up to 4. A shorter loop does not catch the position again. */
#define SAMPLE_MIN_LOOP 4
#define SAMPLE_VALUES_AFTER_LOOP 3
#define SAMPLE_VALUES_AFTER_END 11
_Static_assert(SND_SAMPLE_PADDING == SAMPLE_VALUES_AFTER_END * 2, "padding of the sample data");

/* Songs */
#define SONG_HEADER 24
#define SONG_TRACK_TABLE 0x00
#define SONG_REGION_TABLE 0x04
#define SONG_CHANNEL_MAP 0x08
#define SONG_TEMPO_TABLE 0x0C
#define SONG_TEMPO 0x10
#define SONG_LOOP_START 0x14
#define SONG_TRACKS 64
#define SONG_RECORD 12
#define SONG_RECORD_PROGRAM 0x04
#define SONG_RECORD_REGION 0x08
#define SONG_RECORD_TARGET 0x0A
#define SONG_REGION_END 0xFFFFu
#define SONG_REGION_LOOP 0xFFFEu
#define SONG_REGION_HEADER 12
#define SONG_REGION_PITCH 0x04
#define SONG_REGION_MOD 0x08
#define SONG_EVENT 8
#define SONG_EVENT_KIND 6
#define SONG_TEMPO_RECORD 8

/* Longest mix buffer, 1/50 s, as a 16.16 part of a second. At every output rate the buffer is this long or shorter. */
#define SONG_MAX_BUFFER_Q16 (0x10000u / 50)

/* Speech */
#define SPEECH_STREAM_HEADER 12
#define SPEECH_FRAME_COUNT 4
#define SPEECH_FIRST_READ 1024

/* proj_SND */

/* An id list, ended by 0xFFFF. */
static const char *snd_CheckIdList(const uint8_t *proj, size_t size, uint64_t offset, bool macros)
{
    uint16_t id;

    for (;; offset += 2)
    {
        if (!snd_CheckFits(size, offset, 2))
        {
            return "id list outside the file";
        }

        id = snd_CheckRead16(proj + offset);

        if (id == CHECK_LIST_END)
        {
            return NULL;
        }

        /* The table of the macros has no room for other ids. */
        if (macros && (id & OBJECT_TYPE_MASK) != OBJECT_TYPE_MACRO)
        {
            return "id that is no macro in a list of macros";
        }
    }
}

static const char *snd_CheckDescriptors(const uint8_t *proj, size_t size, uint64_t offset)
{
    uint8_t channel;
    uint8_t program;

    for (;; offset += PROJ_DESC_SIZE)
    {
        if (!snd_CheckFits(size, offset, PROJ_DESC_PROGRAM + 1))
        {
            return "descriptor table outside the file";
        }

        channel = proj[offset + PROJ_DESC_CHANNEL];
        program = proj[offset + PROJ_DESC_PROGRAM];

        if (program == CHECK_NONE)
        {
            return NULL;
        }

        if (program > CHECK_MAX_PROGRAM)
        {
            return "descriptor with a program key above 127";
        }

        if (channel >= CHECK_CHANNELS && channel != CHECK_NONE)
        {
            return "descriptor with a MIDI channel above 15";
        }
    }
}

static const char *snd_CheckSongRecords(const uint8_t *proj, size_t size, uint64_t offset)
{
    int channel;

    for (;; offset += PROJ_SONG_SIZE)
    {
        if (!snd_CheckFits(size, offset, 2))
        {
            return "song records outside the file";
        }

        if (snd_CheckRead16(proj + offset) == CHECK_LIST_END)
        {
            return NULL;
        }

        if (!snd_CheckFits(size, offset, PROJ_SONG_SIZE))
        {
            return "song records outside the file";
        }

        for (channel = 0; channel < CHECK_CHANNELS; ++channel)
        {
            if (proj[offset + PROJ_SONG_CHANNELS + PROJ_SONG_CHANNEL_SIZE * channel] > CHECK_MAX_PROGRAM)
            {
                return "song record with a program key above 127";
            }
        }
    }
}

static const char *snd_CheckEffects(const uint8_t *proj, size_t size, uint64_t offset)
{
    const uint8_t *effect;
    unsigned int count;
    unsigned int i;

    if (!snd_CheckFits(size, offset, PROJ_EFFECT_HEADER))
    {
        return "effect table outside the file";
    }

    count = snd_CheckRead16(proj + offset);

    if (!snd_CheckFits(size, offset + PROJ_EFFECT_HEADER, (uint64_t)PROJ_EFFECT_SIZE * count))
    {
        return "effect table outside the file";
    }

    effect = proj + offset + PROJ_EFFECT_HEADER;

    for (i = 0; i < count; ++i, effect += PROJ_EFFECT_SIZE)
    {
        /* An effect plays its key with bit 7 set, which reads behind the 128 entries of a keymap. */
        if ((snd_CheckRead16(effect + PROJ_EFFECT_OBJECT) & OBJECT_TYPE_MASK) == OBJECT_TYPE_KEYMAP)
        {
            return "effect that plays a keymap";
        }
    }

    return NULL;
}

static const char *snd_CheckGroup(const uint8_t *proj, size_t size, uint64_t group)
{
    const uint64_t base = group + PROJ_OFFSET_BASE;
    const char *error;
    uint16_t type;
    int i;

    if (!snd_CheckFits(size, group, PROJ_HEADER))
    {
        return "group record outside the file";
    }

    type = snd_CheckRead16(proj + group + PROJ_GROUP_TYPE);

    if (type == PROJ_TYPE_SONG && !snd_CheckFits(size, group, PROJ_SONG_GROUP_HEADER))
    {
        return "group record outside the file";
    }

    for (i = 0; i < PROJ_LISTS; ++i)
    {
        error = snd_CheckIdList(proj, size, base + snd_CheckRead32(proj + group + PROJ_MACROS + 4 * i), i == 0);

        if (error != NULL)
        {
            return error;
        }
    }

    if (type == PROJ_TYPE_EFFECT)
    {
        return snd_CheckEffects(proj, size, base + snd_CheckRead32(proj + group + PROJ_EFFECTS));
    }

    if (type != PROJ_TYPE_SONG)
    {
        return NULL;
    }

    error = snd_CheckDescriptors(proj, size, base + snd_CheckRead32(proj + group + PROJ_MELODIC));

    if (error == NULL)
    {
        error = snd_CheckDescriptors(proj, size, base + snd_CheckRead32(proj + group + PROJ_DRUMS));
    }

    if (error == NULL)
    {
        error = snd_CheckSongRecords(proj, size, base + snd_CheckRead32(proj + group + PROJ_SONGS));
    }

    return error;
}

const char *snd_CheckProj(const void *proj, size_t size)
{
    const uint8_t *data = proj;
    uint64_t group = 0;
    const char *error;
    uint32_t next;

    for (;;)
    {
        if (!snd_CheckFits(size, group, 4))
        {
            return "chain of groups outside the file";
        }

        next = snd_CheckRead32(data + group);

        if (next == CHECK_CHAIN_END)
        {
            return NULL;
        }

        /* Also refuses 0 and negative offsets, with which the chain never ends. */
        if (next < PROJ_HEADER || next > INT32_MAX)
        {
            return "group record that does not lead forward";
        }

        error = snd_CheckGroup(data, size, group);

        if (error != NULL)
        {
            return error;
        }

        group += next;
    }
}

/* pool_SND */

enum pool_section
{
    POOL_MACROS,
    POOL_ENVELOPES,
    POOL_KEYMAPS,
    POOL_LAYERS,
    POOL_SECTIONS
};

/* true when a record of stride bytes, prefix included, holds its whole object. */
static bool snd_CheckObjectFits(const uint8_t *record, uint32_t stride, enum pool_section section)
{
    uint64_t need = 0;
    uint16_t id = snd_CheckRead16(record + POOL_ID);

    switch (section)
    {
        case POOL_ENVELOPES:
            /* The volume operations of a macro look for a curve under these ids. */
            need = id >= 1 && id <= 255 ? POOL_CURVE_SIZE : POOL_ENVELOPE_SIZE;
            break;
        case POOL_KEYMAPS:
            need = POOL_KEYMAP_SIZE;
            break;
        case POOL_LAYERS:
            need = POOL_LAYER_HEADER;

            if (stride >= POOL_PREFIX + POOL_LAYER_HEADER)
            {
                need += (uint64_t)POOL_LAYER_ENTRY * snd_CheckRead32(record + POOL_PREFIX);
            }

            break;
        default: /* snd_CheckMacros */
            break;
    }

    return stride >= POOL_PREFIX + need;
}

static const char *snd_CheckSection(const uint8_t *pool, size_t size, uint64_t record, enum pool_section section)
{
    uint32_t stride;

    for (;; record += stride)
    {
        if (!snd_CheckFits(size, record, 4))
        {
            return "section of sound objects outside the file";
        }

        stride = snd_CheckRead32(pool + record);

        if (stride == CHECK_CHAIN_END)
        {
            return NULL;
        }

        if (stride < POOL_PREFIX)
        {
            return "sound object that does not lead forward";
        }

        if (!snd_CheckFits(size, record, stride))
        {
            return "sound object outside the file";
        }

        if (!snd_CheckObjectFits(pool + record, stride, section))
        {
            return "sound object larger than its record";
        }
    }
}

const char *snd_CheckPool(const void *pool, size_t size)
{
    const uint8_t *data = pool;
    const char *error;
    int section;

    if (size < POOL_HEADER)
    {
        return "file shorter than its header";
    }

    for (section = POOL_MACROS; section < POOL_SECTIONS; ++section)
    {
        error = snd_CheckSection(data, size, snd_CheckRead32(data + 4 * section), (enum pool_section)section);

        if (error != NULL)
        {
            return error;
        }
    }

    return snd_CheckMacros(data, snd_CheckRead32(data + 4 * POOL_MACROS));
}

/* sdir_SND and samp_SND */

const char *snd_CheckSamples(const void *sdir, size_t sdirSize, size_t sampSize)
{
    const uint8_t *data = sdir;
    const uint8_t *record;
    uint64_t offset;
    uint64_t loopEnd;
    uint64_t values;
    uint32_t loopLength;
    uint32_t count;

    for (offset = 0;; offset += SDIR_RECORD)
    {
        if (!snd_CheckFits(sdirSize, offset, 2))
        {
            return "sample directory without an end";
        }

        record = data + offset;

        if (snd_CheckRead16(record) == CHECK_LIST_END)
        {
            return NULL;
        }

        if (!snd_CheckFits(sdirSize, offset, SDIR_RECORD))
        {
            return "sample directory without an end";
        }

        count = snd_CheckRead32(record + SDIR_COUNT) & 0xFFFFFF;
        loopLength = snd_CheckRead32(record + SDIR_LOOP_LENGTH);
        values = (uint64_t)count + SAMPLE_VALUES_AFTER_END;

        if (count == 0)
        {
            return "sample without values";
        }

        if (loopLength != 0)
        {
            loopEnd = (uint64_t)snd_CheckRead32(record + SDIR_LOOP_START) + loopLength;

            if (loopLength < SAMPLE_MIN_LOOP)
            {
                return "sample loop shorter than 4 values";
            }

            if (loopEnd > count)
            {
                return "sample loop behind the end of the sample";
            }

            if (loopEnd == count)
            {
                values = (uint64_t)count + SAMPLE_VALUES_AFTER_LOOP;
            }
        }

        if (!snd_CheckFits(sampSize, snd_CheckRead32(record + SDIR_DATA), 2 * values))
        {
            return "sample outside the sample data";
        }
    }
}

/* Songs */

struct snd_song_check
{
    const uint8_t *data;
    size_t size;
    uint8_t *events;  /* one bit for each offset: the events from here on are checked */
    uint8_t *streams; /* the same for the controller streams */
};

/* Marks an offset; true when it was marked before. Regions may share events, so each is checked only once. */
static bool snd_CheckMark(uint8_t *bits, uint64_t offset)
{
    const uint8_t bit = (uint8_t)(1u << (offset & 7));
    const bool marked = (bits[offset >> 3] & bit) != 0;

    bits[offset >> 3] |= bit;

    return marked;
}

static const char *snd_CheckEvents(const struct snd_song_check *check, uint64_t offset)
{
    for (;; offset += SONG_EVENT)
    {
        if (!snd_CheckFits(check->size, offset, SONG_EVENT))
        {
            return "region without an end";
        }

        if (snd_CheckMark(check->events, offset) ||
            snd_CheckRead16(check->data + offset + SONG_EVENT_KIND) == CHECK_LIST_END)
        {
            return NULL;
        }
    }
}

/* A stream of pairs of numbers with one or two bytes each, ended by 80 00. */
static const char *snd_CheckStream(const struct snd_song_check *check, uint64_t offset)
{
    static const char error[] = "controller stream without an end";
    const uint8_t *data = check->data;

    for (;;)
    {
        /* The sequencer looks at two bytes also when the number has one. */
        if (!snd_CheckFits(check->size, offset, 2))
        {
            return error;
        }

        if (snd_CheckMark(check->streams, offset) || (data[offset] == 0x80 && data[offset + 1] == 0))
        {
            return NULL;
        }

        offset += (data[offset] & 0x80) != 0 ? 2 : 1;

        if (!snd_CheckFits(check->size, offset, 1) ||
            !snd_CheckFits(check->size, offset, (data[offset] & 0x80) != 0 ? 2 : 1))
        {
            return error;
        }

        offset += (data[offset] & 0x80) != 0 ? 2 : 1;
    }
}

static const char *snd_CheckRegion(const struct snd_song_check *check, unsigned int index)
{
    const uint8_t *data = check->data;
    const uint64_t entry = (uint64_t)snd_CheckRead32(data + SONG_REGION_TABLE) + 4u * index;
    const char *error;
    uint32_t region;
    uint32_t stream;
    int field;

    if (!snd_CheckFits(check->size, entry, 4))
    {
        return "region outside the region table";
    }

    region = snd_CheckRead32(data + entry);

    if (!snd_CheckFits(check->size, region, SONG_REGION_HEADER))
    {
        return "region outside the file";
    }

    error = snd_CheckEvents(check, (uint64_t)region + SONG_REGION_HEADER);

    for (field = SONG_REGION_PITCH; field <= SONG_REGION_MOD && error == NULL; field += 4)
    {
        stream = snd_CheckRead32(data + region + field);

        if (stream != 0)
        {
            error = snd_CheckStream(check, stream);
        }
    }

    return error;
}

/* Checks the tempo table and finds the highest tempo of the song. */
static const char *snd_CheckTempos(const struct snd_song_check *check, uint32_t *maxTempo)
{
    const uint8_t *data = check->data;
    uint64_t offset = snd_CheckRead32(data + SONG_TEMPO_TABLE);
    uint32_t tempo = snd_CheckRead32(data + SONG_TEMPO);

    *maxTempo = 0;

    for (;; offset += SONG_TEMPO_RECORD)
    {
        /* Tempo 0 divides by zero in the macros, and so does one that overflows. */
        if (tempo == 0 || tempo > SND_MAX_TEMPO)
        {
            return "tempo of 0 or above 1000";
        }

        if (tempo > *maxTempo)
        {
            *maxTempo = tempo;
        }

        if (!snd_CheckFits(check->size, offset, 4))
        {
            return "tempo table without an end";
        }

        if (snd_CheckRead32(data + offset) == CHECK_CHAIN_END)
        {
            return NULL;
        }

        if (!snd_CheckFits(check->size, offset, SONG_TEMPO_RECORD))
        {
            return "tempo table without an end";
        }

        tempo = snd_CheckRead32(data + offset + 4);
    }
}

/* How far the sequencer looks ahead, in ticks: half a mix buffer, as snd_SeqRecomputeTempoDelta_5967B2 counts it. */
static uint32_t snd_CheckLookAhead(uint32_t tempo)
{
    const uint32_t ticksPerSecond = tempo * 384 / 60;

    return (ticksPerSecond * SONG_MAX_BUFFER_Q16 >> 16) >> 1;
}

static const char *snd_CheckTrack(const struct snd_song_check *check, uint32_t track, uint32_t lookAhead)
{
    const uint8_t *data = check->data;
    const uint32_t loopStart = snd_CheckRead32(data + SONG_LOOP_START);
    const char *error;
    const uint8_t *record;
    uint64_t index;
    uint16_t region;
    uint8_t program;

    for (index = 0;; ++index)
    {
        if (!snd_CheckFits(check->size, track + index * SONG_RECORD, SONG_RECORD))
        {
            return "track without an end";
        }

        record = data + track + index * SONG_RECORD;
        region = snd_CheckRead16(record + SONG_RECORD_REGION);
        program = record[SONG_RECORD_PROGRAM];

        if (region == SONG_REGION_END)
        {
            return NULL;
        }

        if (region == SONG_REGION_LOOP)
        {
            if (snd_CheckRead16(record + SONG_RECORD_TARGET) >= index)
            {
                return "track loop that does not lead back";
            }

            /* Otherwise the loop record is due again at once and the sequencer never leaves the track. */
            if (snd_CheckRead32(record) <= (uint64_t)loopStart + lookAhead)
            {
                return "track loop that is too short";
            }

            return NULL;
        }

        if (program > CHECK_MAX_PROGRAM && program != CHECK_NONE)
        {
            return "track with a program key above 127";
        }

        error = snd_CheckRegion(check, region);

        if (error != NULL)
        {
            return error;
        }
    }
}

static const char *snd_CheckTracks(const struct snd_song_check *check)
{
    const uint8_t *data = check->data;
    const uint32_t tracks = snd_CheckRead32(data + SONG_TRACK_TABLE);
    const uint32_t channels = snd_CheckRead32(data + SONG_CHANNEL_MAP);
    const char *error;
    uint32_t maxTempo;
    uint32_t track;
    unsigned int i;

    if (!snd_CheckFits(check->size, tracks, 4 * SONG_TRACKS))
    {
        return "track table outside the file";
    }

    if (!snd_CheckFits(check->size, channels, SONG_TRACKS))
    {
        return "channel map outside the file";
    }

    error = snd_CheckTempos(check, &maxTempo);

    for (i = 0; i < SONG_TRACKS && error == NULL; ++i)
    {
        track = snd_CheckRead32(data + tracks + 4 * i);

        if (track == 0)
        {
            continue;
        }

        if (data[channels + i] >= CHECK_CHANNELS)
        {
            return "track with a MIDI channel above 15";
        }

        error = snd_CheckTrack(check, track, snd_CheckLookAhead(maxTempo));
    }

    return error;
}

const char *snd_CheckSong(const void *song, size_t size)
{
    struct snd_song_check check = {song, size, NULL, NULL};
    const char *error = SND_CHECK_NO_MEMORY;

    if (size < SONG_HEADER)
    {
        return "file shorter than its header";
    }

    check.events = calloc(size / 8 + 1, 1);
    check.streams = calloc(size / 8 + 1, 1);

    if (check.events != NULL && check.streams != NULL)
    {
        error = snd_CheckTracks(&check);
    }

    free(check.events);
    free(check.streams);

    return error;
}

/* Speech */

static uint32_t snd_CheckReadBig32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) | ((uint32_t)data[2] << 8) | (uint32_t)data[3];
}

const char *snd_CheckSpeech(const void *bank, size_t size)
{
    const uint8_t *data = bank;
    const uint8_t *stream;
    uint32_t count;
    uint32_t offset;
    uint32_t length;
    uint32_t i;

    if (!snd_CheckFits(size, 0, 4))
    {
        return "file shorter than its header";
    }

    count = snd_CheckReadBig32(data);

    if (!snd_CheckFits(size, 4, 4 * (uint64_t)count))
    {
        return "table of streams outside the file";
    }

    for (i = 0; i < count; ++i)
    {
        offset = snd_CheckReadBig32(data + 4 + 4 * (size_t)i) & 0xFFFFFF;

        if (!snd_CheckFits(size, offset, SPEECH_STREAM_HEADER))
        {
            return "speech stream outside the file";
        }

        stream = data + offset;
        length = 4 * (snd_CheckReadBig32(stream + 8) & 0xFFFFFF);

        if (!snd_CheckFits(size, offset, length > SPEECH_FIRST_READ ? length : SPEECH_FIRST_READ))
        {
            return "speech stream outside the file";
        }

        /* The count is taken down before it is compared with 0, so 0 plays 65536 frames. */
        if (stream[SPEECH_FRAME_COUNT] == 0 && stream[SPEECH_FRAME_COUNT + 1] == 0)
        {
            return "speech stream without frames";
        }
    }

    return NULL;
}
