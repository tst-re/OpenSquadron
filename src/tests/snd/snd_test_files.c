/**
 * @file snd_test_files.c
 * @brief Builds small valid sound files in memory (see snd_test_files.h).
 */

#include <stdarg.h>
#include <setjmp.h>
#include <string.h>

#include "snd_test_files.h"

#include <cmocka.h>

/* Writes into a buffer of fixed size; a test fails when it is full. */
struct test_writer
{
    uint8_t *data;
    size_t size;
    size_t capacity;
};

static struct test_writer test_Writer(uint8_t *data, size_t capacity)
{
    struct test_writer writer = {data, 0, capacity};

    memset(data, 0, capacity);

    return writer;
}

static void test_Put8(struct test_writer *writer, unsigned int value)
{
    assert_true(writer->size < writer->capacity);
    writer->data[writer->size++] = (uint8_t)value;
}

static void test_Put16(struct test_writer *writer, unsigned int value)
{
    test_Put8(writer, value & 0xFF);
    test_Put8(writer, (value >> 8) & 0xFF);
}

static void test_Put32(struct test_writer *writer, uint32_t value)
{
    test_Put16(writer, value & 0xFFFF);
    test_Put16(writer, value >> 16);
}

static void test_PutBig32(struct test_writer *writer, uint32_t value)
{
    test_Put8(writer, value >> 24);
    test_Put8(writer, (value >> 16) & 0xFF);
    test_Put8(writer, (value >> 8) & 0xFF);
    test_Put8(writer, value & 0xFF);
}

/* Checks the offset of the next part against the one the file names. */
static void test_ExpectAt(const struct test_writer *writer, size_t offset)
{
    assert_int_equal(writer->size, offset);
}

/* Macro operation: opcode, byte 1, bytes 2-3, 4-5 and 6-7. */
static void test_PutOp(struct test_writer *writer, unsigned int opcode, unsigned int b1, unsigned int w2,
                       unsigned int w4, unsigned int w6)
{
    test_Put8(writer, opcode);
    test_Put8(writer, b1);
    test_Put16(writer, w2);
    test_Put16(writer, w4);
    test_Put16(writer, w6);
}

static void test_BuildProj(struct test_writer *writer)
{
    int channel;

    /* Song group; offsets count from byte 8 of the record. */
    test_Put32(writer, 0xD4);
    test_Put16(writer, SND_TEST_SONG_GROUP);
    test_Put16(writer, 0);
    test_Put32(writer, 0x28 - 8); /* macros */
    test_Put32(writer, 0x2C - 8); /* samples */
    test_Put32(writer, 0x30 - 8); /* envelopes */
    test_Put32(writer, 0x30 - 8); /* keymaps */
    test_Put32(writer, 0x30 - 8); /* layers */
    test_Put32(writer, 0x34 - 8); /* melodic table */
    test_Put32(writer, 0x44 - 8); /* drum table */
    test_Put32(writer, 0x4C - 8); /* song records */

    test_ExpectAt(writer, 0x28);
    test_Put16(writer, 1);
    test_Put16(writer, 0xFFFF);
    test_Put16(writer, 1);
    test_Put16(writer, 0xFFFF);
    test_Put32(writer, 0xFFFFFFFF);

    /* Descriptor: macro 1, priority 10, 16 voices, no channel, program key 0. */
    test_ExpectAt(writer, 0x34);
    test_Put16(writer, 1);
    test_Put8(writer, 10);
    test_Put8(writer, 16);
    test_Put8(writer, 0xFF);
    test_Put8(writer, 0);
    test_Put16(writer, 0);
    test_Put32(writer, 0xFFFFFFFF);
    test_Put32(writer, 0xFFFFFFFF);

    test_ExpectAt(writer, 0x44);
    test_Put32(writer, 0xFFFFFFFF);
    test_Put32(writer, 0xFFFFFFFF);

    test_ExpectAt(writer, 0x4C);
    test_Put16(writer, SND_TEST_SONG_ID);
    test_Put16(writer, 0);

    for (channel = 0; channel < 16; ++channel)
    {
        test_Put8(writer, 0);   /* program key */
        test_Put8(writer, 127); /* volume */
        test_Put8(writer, 64);  /* pan */
        test_Put8(writer, 0);
        test_Put32(writer, 0);
    }

    test_Put32(writer, 0xFFFFFFFF);

    /* Effect group; its record ends after the effect table offset. */
    test_ExpectAt(writer, 0xD4);
    test_Put32(writer, 0x3C);
    test_Put16(writer, SND_TEST_EFFECT_GROUP);
    test_Put16(writer, 1);
    test_Put32(writer, 0x20 - 8); /* macros */
    test_Put32(writer, 0x24 - 8); /* samples */
    test_Put32(writer, 0x28 - 8); /* envelopes */
    test_Put32(writer, 0x28 - 8); /* keymaps */
    test_Put32(writer, 0x28 - 8); /* layers */
    test_Put32(writer, 0x2C - 8); /* effects */
    test_Put16(writer, 2);
    test_Put16(writer, 0xFFFF);
    test_Put16(writer, 1);
    test_Put16(writer, 0xFFFF);
    test_Put32(writer, 0xFFFFFFFF);

    /* One effect: macro 2, 4 voices, priority 20, volume 127, pan 64, key 60. */
    test_ExpectAt(writer, 0xD4 + 0x2C);
    test_Put16(writer, 1);
    test_Put16(writer, 0);
    test_Put16(writer, SND_TEST_EFFECT_ID);
    test_Put16(writer, 2);
    test_Put8(writer, 4);
    test_Put8(writer, 20);
    test_Put8(writer, 127);
    test_Put8(writer, 64);
    test_Put8(writer, 60);
    test_Put8(writer, 0);
    test_Put16(writer, 0);

    /* End of the chain. */
    test_ExpectAt(writer, 0xD4 + 0x3C);
    test_Put32(writer, 0xFFFFFFFF);
}

static void test_BuildPool(struct test_writer *writer)
{
    test_Put32(writer, 0x10); /* macros */
    test_Put32(writer, 0x64); /* envelopes */
    test_Put32(writer, 0x64); /* keymaps */
    test_Put32(writer, 0x64); /* layers */

    /* Macro 1: plays the sample until the key-off. */
    test_Put32(writer, 40);
    test_Put16(writer, 1);
    test_Put16(writer, 0);
    test_PutOp(writer, 0x10, 1, 0, 0, 0);      /* start sample 1 */
    test_PutOp(writer, 0x07, 1, 0, 0, 0xFFFF); /* wait for the key-off */
    test_PutOp(writer, 0x12, 0, 0, 0, 0);      /* release */
    test_PutOp(writer, 0x00, 0, 0, 0, 0);      /* end */

    /* Macro 2: plays the sample for a fixed time. */
    test_ExpectAt(writer, 0x38);
    test_Put32(writer, 40);
    test_Put16(writer, 2);
    test_Put16(writer, 0);
    test_PutOp(writer, 0x10, 1, 0, 0, 0);
    test_PutOp(writer, 0x07, 0, 0, 0, SND_TEST_EFFECT_MS);
    test_PutOp(writer, 0x12, 0, 0, 0, 0);
    test_PutOp(writer, 0x00, 0, 0, 0, 0);

    test_Put32(writer, 0xFFFFFFFF);
    test_ExpectAt(writer, 0x64);
    test_Put32(writer, 0xFFFFFFFF);
}

void snd_test_BuildGroups(struct snd_test_group_files *files)
{
    struct test_writer proj = test_Writer(files->proj, sizeof(files->proj));
    struct test_writer pool = test_Writer(files->pool, sizeof(files->pool));
    struct test_writer sdir = test_Writer(files->sdir, sizeof(files->sdir));
    struct test_writer samp = test_Writer(files->samp, sizeof(files->samp));
    int i;

    test_BuildProj(&proj);
    test_BuildPool(&pool);

    test_Put32(&sdir, 1);                  /* sample 1 */
    test_Put32(&sdir, 0);                  /* data offset */
    test_Put32(&sdir, 60u << 24 | 22050u); /* root key 60, 22050 Hz */
    test_Put32(&sdir, 100);                /* 100 values, 16-bit PCM */
    test_Put32(&sdir, 0);                  /* loop over all values */
    test_Put32(&sdir, 100);
    test_Put32(&sdir, 0xFFFFFFFF);

    /* A triangle wave, then its first values again for the interpolation at the loop end. */
    for (i = 0; i < 103; ++i)
    {
        int phase = i % 100;
        int value = (phase < 50 ? phase : 100 - phase) * 600 - 15000;

        test_Put16(&samp, (unsigned int)value & 0xFFFF);
    }

    files->projSize = proj.size;
    files->poolSize = pool.size;
    files->sdirSize = sdir.size;
    files->sampSize = samp.size;
}

/* Song */

static void test_PutTrackRecord(struct test_writer *writer, uint32_t tick, unsigned int program, unsigned int volume,
                                unsigned int region, unsigned int last)
{
    test_Put32(writer, tick);
    test_Put8(writer, program);
    test_Put8(writer, volume);
    test_Put16(writer, 0);
    test_Put16(writer, region);
    test_Put16(writer, last);
}

static void test_PutEvent(struct test_writer *writer, uint32_t tick, unsigned int duration, unsigned int data0,
                          unsigned int data1)
{
    test_Put32(writer, tick);
    test_Put16(writer, duration);
    test_Put8(writer, data0);
    test_Put8(writer, data1);
}

size_t snd_test_BuildSong(uint8_t *song)
{
    struct test_writer writer = test_Writer(song, SND_TEST_SONG_CAPACITY);
    int track;

    test_Put32(&writer, 0x30);  /* track table */
    test_Put32(&writer, 0x194); /* region table */
    test_Put32(&writer, 0x130); /* channel map */
    test_Put32(&writer, 0x198); /* tempo table */
    test_Put32(&writer, 120);   /* tempo */
    test_Put32(&writer, 0);     /* loop start */

    test_PutTrackRecord(&writer, 0, 0, 127, 0, 0);
    test_PutTrackRecord(&writer, 768, 0xFF, 0, 0xFFFE, 0); /* loop to record 0 */

    test_ExpectAt(&writer, 0x30);
    test_Put32(&writer, 0x18);

    for (track = 1; track < 64; ++track)
    {
        test_Put32(&writer, 0);
    }

    test_ExpectAt(&writer, 0x130);
    test_Put8(&writer, 0);

    for (track = 1; track < 64; ++track)
    {
        test_Put8(&writer, 0xFF);
    }

    /* Region 0 without controller streams: two notes. */
    test_ExpectAt(&writer, 0x170);
    test_Put32(&writer, 8);
    test_Put32(&writer, 0);
    test_Put32(&writer, 0);
    test_PutEvent(&writer, 0, 192, 60, 100);
    test_PutEvent(&writer, 384, 192, 64, 100);
    test_PutEvent(&writer, 768, 0, 0xFF, 0xFF);

    test_ExpectAt(&writer, 0x194);
    test_Put32(&writer, 0x170);

    test_ExpectAt(&writer, 0x198);
    test_Put32(&writer, 0);
    test_Put32(&writer, 120);
    test_Put32(&writer, 384);
    test_Put32(&writer, 60);
    test_Put32(&writer, 0xFFFFFFFF);

    return writer.size;
}

/* Speech */

/* Bits of a stream: words are big-endian, their bits are used from the lowest up. */
struct test_bit_writer
{
    uint8_t *data;
    unsigned int bit;
};

static void test_PutBits(struct test_bit_writer *bits, unsigned int value, int count)
{
    int i;

    for (i = 0; i < count; ++i, ++bits->bit)
    {
        uint8_t *byte = &bits->data[bits->bit / 32 * 4 + 3 - bits->bit % 32 / 8];

        *byte = (uint8_t)(*byte | ((value >> i) & 1u) << (bits->bit % 8));
    }
}

/* A number from low to high, from a fixed sequence. */
static unsigned int test_Draw(uint32_t *sequence, unsigned int low, unsigned int high)
{
    *sequence = *sequence * 1103515245u + 12345u;
    return low + (*sequence >> 16) % (high - low + 1);
}

/* A coded frame with moderate gains, so the decoder does not run into its limits. */
static void test_PutCodedFrame(struct test_bit_writer *bits, uint32_t *sequence)
{
    static const int width[8] = {6, 6, 5, 5, 4, 4, 3, 3};
    int i;
    int subframe;

    for (i = 0; i < 8; ++i)
    {
        unsigned int center = 1u << (width[i] - 1);

        test_PutBits(bits, test_Draw(sequence, center - center / 4, center + center / 4), width[i]);
    }

    for (subframe = 0; subframe < 4; ++subframe)
    {
        test_PutBits(bits, test_Draw(sequence, 40, 120), 7); /* lag */
        test_PutBits(bits, test_Draw(sequence, 0, 2), 2);    /* pitch gain */
        test_PutBits(bits, test_Draw(sequence, 0, 3), 2);    /* phase */
        test_PutBits(bits, test_Draw(sequence, 20, 36), 6);  /* pulse gain */

        for (i = 0; i < 13; ++i)
        {
            test_PutBits(bits, test_Draw(sequence, 0, 7), 3);
        }
    }
}

/* Writes a stream at the end of the file: coded frames (1 to 128), then frames of silence (0 to 16). */
static void test_PutStream(struct test_writer *writer, unsigned int rate, int codedFrames, int silentFrames)
{
    unsigned int bitCount = 8u + 260u * (unsigned int)codedFrames + (silentFrames != 0 ? 5u : 0u);
    unsigned int words = (bitCount + 31) / 32;
    struct test_bit_writer bits;
    uint32_t sequence = rate;
    int frame;

    test_PutBig32(writer, 0x4D4F5254);
    test_PutBig32(writer, (uint32_t)(codedFrames + silentFrames) << 16 | rate);
    test_PutBig32(writer, 3 + words);

    assert_true(writer->size + 4 * words <= writer->capacity);
    bits.data = writer->data + writer->size;
    bits.bit = 0;
    writer->size += 4 * words;

    test_PutBits(&bits, 0, 1);
    test_PutBits(&bits, (unsigned int)codedFrames - 1, 7);

    for (frame = 0; frame < codedFrames; ++frame)
    {
        test_PutCodedFrame(&bits, &sequence);
    }

    if (silentFrames != 0)
    {
        test_PutBits(&bits, 1, 1);
        test_PutBits(&bits, (unsigned int)silentFrames - 1, 4);
    }

    assert_int_equal(bits.bit, bitCount);
}

size_t snd_test_BuildSpeechBank(uint8_t *bank)
{
    struct test_writer writer = test_Writer(bank, SND_TEST_SPEECH_CAPACITY);
    const uint32_t first = 4 + 4 * SND_TEST_SPEECH_COUNT;
    const uint32_t firstWords = 3 + (8 + 260 * 30 + 5 + 31) / 32;

    test_PutBig32(&writer, SND_TEST_SPEECH_COUNT);
    test_PutBig32(&writer, first);
    test_PutBig32(&writer, 1u << 24 | (first + 4 * firstWords)); /* 16000 Hz */

    test_PutStream(&writer, 8000, 30, 10);
    test_ExpectAt(&writer, first + 4 * firstWords);
    test_PutStream(&writer, 16000, 60, 0);

    assert_true(first + 4 * firstWords + 1024 <= writer.capacity);

    return writer.size;
}
