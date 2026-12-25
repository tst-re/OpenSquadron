/**
 * @file test_snd_check.c
 * @brief Checks of the sound files (snd/snd_check.h): every kind of damage they refuse, and that files they accept run.
 *
 * Every check reads a copy of its file in a block of exactly its size, so AddressSanitizer reports a read outside it.
 */

/* getenv is used as in standard C; MSVC would otherwise ask for its _s variant. */
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snd/snd.h"
#include "snd/snd_check.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"

#include "snd_check_files.h"
#include "snd_test_files.h"
#include "snd_test_render.h"

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

enum test_kind
{
    TEST_PROJ,
    TEST_POOL,
    TEST_SDIR,
    TEST_SAMP,
    TEST_SONG,
    TEST_SPEECH,
    TEST_KINDS
};

static struct check_files test_Files;
static struct check_file test_Speech;

/* The speech bank is larger than the other files. */
static _Alignas(8) uint8_t test_Bank[SND_TEST_SPEECH_CAPACITY];
static size_t test_BankSize;

static int test_Build(void **state)
{
    (void)state;
    check_BuildFiles(&test_Files);
    test_BankSize = snd_test_BuildSpeechBank(test_Bank);

    /* Two streams of one frame of silence. */
    memset(&test_Speech, 0, sizeof(test_Speech));
    memcpy(test_Speech.data, "\0\0\0\2\0\0\0\14\1\0\0\34", 12);
    memcpy(test_Speech.data + 12, "MORT\0\1\37\100\0\0\0\4\0\0\0\1", 16);
    memcpy(test_Speech.data + 28, "MORT\0\1\76\200\0\0\0\4\0\0\0\1", 16);
    test_Speech.size = 28 + 1024;

    return 0;
}

static uint8_t *test_Copy(const uint8_t *data, size_t size)
{
    uint8_t *copy = malloc(size != 0 ? size : 1);

    assert_non_null(copy);
    memcpy(copy, data, size);

    return copy;
}

static struct check_file *test_File(enum test_kind kind)
{
    struct check_file *const files[TEST_KINDS] = {&test_Files.proj, &test_Files.pool, &test_Files.sdir,
                                                  &test_Files.samp, &test_Files.song, &test_Speech};

    return files[kind];
}

/* Runs the check of a file, cut to size bytes. */
static const char *test_CheckSized(enum test_kind kind, size_t size)
{
    const char *result = "no check";
    uint8_t *copy;

    if (kind == TEST_SAMP)
    {
        return snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, size);
    }

    copy = test_Copy(test_File(kind)->data, size);

    switch (kind)
    {
        case TEST_PROJ:
            result = snd_CheckProj(copy, size);
            break;
        case TEST_POOL:
            result = snd_CheckPool(copy, size);
            break;
        case TEST_SDIR:
            result = snd_CheckSamples(copy, size, test_Files.samp.size);
            break;
        case TEST_SONG:
            result = snd_CheckSong(copy, size);
            break;
        case TEST_SPEECH:
            result = snd_CheckSpeech(copy, size);
            break;
        default:
            break;
    }

    free(copy);

    return result;
}

static const char *test_Check(enum test_kind kind)
{
    return test_CheckSized(kind, test_File(kind)->size);
}

/* A change of 1, 2 or 4 bytes and the text the check answers with; NULL = the file stays allowed. */
struct test_damage
{
    size_t offset;
    int width;
    uint32_t value;
    const char *error;
};

static void test_Apply(uint8_t *data, const struct test_damage *damage)
{
    switch (damage->width)
    {
        case 1:
            data[damage->offset] = (uint8_t)damage->value;
            break;
        case 2:
            check_Put16(data + damage->offset, damage->value);
            break;
        default:
            check_Put32(data + damage->offset, damage->value);
            break;
    }
}

/* Applies each change alone to the valid file. */
static void test_ExpectErrors(enum test_kind kind, const struct test_damage *damages, size_t count)
{
    struct check_file *file = test_File(kind);
    struct check_file valid = *file;
    size_t i;

    for (i = 0; i < count; ++i)
    {
        const char *error;

        assert_true(damages[i].offset + (size_t)damages[i].width <= valid.size);
        test_Apply(file->data, &damages[i]);
        error = test_Check(kind);
        *file = valid;

        if (error == NULL || damages[i].error == NULL ? error != damages[i].error
                                                      : strcmp(error, damages[i].error) != 0)
        {
            fail_msg("change %u: \"%s\" instead of \"%s\"", (unsigned int)i, error != NULL ? error : "allowed",
                     damages[i].error != NULL ? damages[i].error : "allowed");
        }
    }
}

/* Valid files */

static void test_snd_check_valid_files_are_allowed(void **state)
{
    int kind;

    (void)state;

    for (kind = 0; kind < TEST_KINDS; ++kind)
    {
        assert_null(test_Check((enum test_kind)kind));
    }

    assert_null(snd_CheckSpeech(test_Bank, test_BankSize));
}

static void test_snd_check_small_files_of_the_other_tests_are_allowed(void **state)
{
    static struct snd_test_group_files groups;
    static _Alignas(8) uint8_t song[SND_TEST_SONG_CAPACITY];
    size_t songSize = snd_test_BuildSong(song);

    (void)state;
    snd_test_BuildGroups(&groups);
    assert_null(snd_CheckProj(groups.proj, groups.projSize));
    assert_null(snd_CheckPool(groups.pool, groups.poolSize));
    assert_null(snd_CheckSamples(groups.sdir, groups.sdirSize, groups.sampSize));
    assert_null(snd_CheckSong(song, songSize));
}

/* Truncated files: every length below the shortest allowed one is refused. */

static void test_ExpectShortest(enum test_kind kind, size_t shortest)
{
    size_t size;

    for (size = 0; size < shortest; ++size)
    {
        if (test_CheckSized(kind, size) == NULL)
        {
            fail_msg("file %d is allowed with %u of %u bytes", (int)kind, (unsigned int)size, (unsigned int)shortest);
        }
    }

    assert_null(test_CheckSized(kind, shortest));
}

static void test_snd_check_truncated_files_are_refused(void **state)
{
    (void)state;
    test_ExpectShortest(TEST_PROJ, test_Files.proj.size);
    test_ExpectShortest(TEST_POOL, test_Files.pool.size);
    test_ExpectShortest(TEST_SDIR, test_Files.sdir.size - 2); /* the end mark has 2 bytes */
    test_ExpectShortest(TEST_SAMP, test_Files.samp.size);
    test_ExpectShortest(TEST_SONG, test_Files.song.size);
    test_ExpectShortest(TEST_SPEECH, test_Speech.size);
}

/* proj_SND */

static void test_snd_check_proj_damage_is_refused(void **state)
{
    const struct check_files *f = &test_Files;
    const size_t effect = f->effectTable + 4;
    const struct test_damage damages[] = {
        {0, 4, 0, "group record that does not lead forward"},
        {0, 4, 31, "group record that does not lead forward"},
        {0, 4, (uint32_t)-64, "group record that does not lead forward"},
        {f->effectGroup, 4, 0x7FFFFFFF, "chain of groups outside the file"},
        {f->projEnd, 4, 64, "group record outside the file"},
        {8, 4, 0x7FFFFFFF, "id list outside the file"},
        {12, 4, (uint32_t)-64, "id list outside the file"},
        {24, 4, 0x10000, "id list outside the file"},
        {f->macroList, 2, 0x4000, "id that is no macro in a list of macros"},
        {f->macroList, 2, 0xC001, "id that is no macro in a list of macros"},
        {f->effectGroup + 8, 4, 0x10000, "id list outside the file"},
        {28, 4, 0x10000, "descriptor table outside the file"},
        {32, 4, 0x10000, "descriptor table outside the file"},
        {f->melodicTable + 5, 1, 128, "descriptor with a program key above 127"},
        {f->melodicTable + 5, 1, 254, "descriptor with a program key above 127"},
        {f->melodicTable + 4, 1, 16, "descriptor with a MIDI channel above 15"},
        {f->melodicTable + 4, 1, 254, "descriptor with a MIDI channel above 15"},
        {36, 4, 0x10000, "song records outside the file"},
        {f->songRecord + 4, 1, 128, "song record with a program key above 127"},
        {f->songRecord + 4 + 8 * 15, 1, 255, "song record with a program key above 127"},
        {f->effectGroup + 28, 4, 0x10000, "effect table outside the file"},
        {f->effectTable, 2, 0xFFFF, "effect table outside the file"},
        {effect + 2, 2, 0x4001, "effect that plays a keymap"},
        {effect + 12 + 2, 2, 0x7FFF, "effect that plays a keymap"},
    };

    (void)state;
    test_ExpectErrors(TEST_PROJ, damages, COUNT(damages));
}

static void test_snd_check_proj_harmless_values_are_allowed(void **state)
{
    const struct check_files *f = &test_Files;
    const struct test_damage changes[] = {
        {4, 2, 0xFFFF, NULL},                     /* group id */
        {6, 2, 7, NULL},                          /* unknown type: only the id lists are read */
        {f->macroList, 2, 0x3FFF, NULL},          /* macro that does not exist */
        {f->melodicTable, 2, 0xFFFE, NULL},       /* object that does not exist */
        {f->melodicTable + 3, 1, 0, NULL},        /* no voices */
        {f->melodicTable + 4, 1, 15, NULL},       /* last channel */
        {f->melodicTable + 5, 1, 127, NULL},      /* last program key */
        {f->songRecord + 5, 1, 255, NULL},        /* volume */
        {f->effectTable + 4 + 2, 2, 0x3FFF, NULL} /* macro that does not exist */
    };

    (void)state;
    test_ExpectErrors(TEST_PROJ, changes, COUNT(changes));
}

/* pool_SND */

static void test_snd_check_pool_damage_is_refused(void **state)
{
    const struct check_files *f = &test_Files;
    const struct test_damage damages[] = {
        {0, 4, 0x10000, "section of sound objects outside the file"},
        {4, 4, 0xFFFFFFF0, "section of sound objects outside the file"},
        {8, 4, 0x10000, "section of sound objects outside the file"},
        {12, 4, 0x10000, "section of sound objects outside the file"},
        {f->macros, 4, 0, "sound object that does not lead forward"},
        {f->macros, 4, 7, "sound object that does not lead forward"},
        {f->layer, 4, 0x10000, "sound object outside the file"},
        {f->keymap, 4, (uint32_t)-1032, "sound object outside the file"},
        {f->macros, 4, 8, "sound object outside the file"},
        {f->envelopes, 4, 15, "sound object larger than its record"},
        {f->curve, 4, 8 + 127, "sound object larger than its record"},
        {f->envelopes + 4, 2, 1, "sound object larger than its record"},
        {f->envelopes + 4, 2, 255, "sound object larger than its record"},
        {f->keymap, 4, 1031, "sound object larger than its record"},
        {f->layer, 4, 11, "sound object larger than its record"},
        {f->layer + 8, 4, 4, "sound object larger than its record"},
        {f->layer + 8, 4, 0xFFFFFFFF, "sound object larger than its record"},
    };

    (void)state;
    test_ExpectErrors(TEST_POOL, damages, COUNT(damages));
}

static void test_snd_check_pool_harmless_values_are_allowed(void **state)
{
    const struct check_files *f = &test_Files;
    const struct test_damage changes[] = {
        {f->envelopes + 4, 2, 0, NULL},       /* 0 names no curve */
        {f->envelopes + 4, 2, 256, NULL},     /* and neither does an id above 255 */
        {f->envelopes + 8, 4, 0, NULL},       /* times */
        {f->envelopes + 12, 2, 0xFFFF, NULL}, /* sustain level */
        {f->keymap + 8, 2, 0xC123, NULL},     /* object that does not exist */
        {f->layer + 8, 4, 0, NULL},           /* no entries */
        {f->layer + 12, 2, 0x4001, NULL},     /* no macro */
    };

    (void)state;
    test_ExpectErrors(TEST_POOL, changes, COUNT(changes));
}

/* Macros. The operations replace the first ones of macro 1, which has 11; the rest of it ends the macro. */

struct test_macro
{
    uint8_t ops[6][8];
    int count;
    const char *error;
};

static void test_ExpectMacros(const struct test_macro *macros, size_t count)
{
    const struct check_file valid = test_Files.pool;
    size_t i;

    for (i = 0; i < count; ++i)
    {
        const char *error;

        memcpy(test_Files.pool.data + test_Files.macroOps, macros[i].ops, 8 * (size_t)macros[i].count);
        error = test_Check(TEST_POOL);
        test_Files.pool = valid;

        if (error == NULL || macros[i].error == NULL ? error != macros[i].error : strcmp(error, macros[i].error) != 0)
        {
            fail_msg("macro %u: \"%s\" instead of \"%s\"", (unsigned int)i, error != NULL ? error : "allowed",
                     macros[i].error != NULL ? macros[i].error : "allowed");
        }
    }
}

static void test_snd_check_macro_operands_are_refused(void **state)
{
    static const char target[] = "macro operation that leads outside a macro";
    static const char noMacro[] = "macro operation with an id that is no macro";
    static const char random[] = "macro operation with a random number below 0";
    static const char ticks[] = "macro operation with a time below 7 ticks";
    static const char scale[] = "macro operation with a scale of a controller without a center below 0 or above 12799";
    static const char source[] = "macro operation with an unknown controller source";
    static const struct test_macro macros[] = {
        {{{0x02, 0, 2, 0, 6, 0}}, 1, target},
        {{{0x03, 0, 2, 0, 0xFF, 0xFF}}, 1, target},
        {{{0x0A, 0, 2, 0, 6, 0}}, 1, target},
        {{{0x13, 0, 2, 0, 6, 0}}, 1, target},
        {{{0x06, 0, 2, 0, 6, 0}}, 1, target},
        {{{0x28, 0, 2, 0, 6, 0}}, 1, target},
        {{{0x05, 0, 0, 0, 11, 0, 1, 0}}, 1, target},
        {{{0x02, 0, 0x00, 0x40}}, 1, noMacro},
        {{{0x06, 0, 0x01, 0x80}}, 1, noMacro},
        {{{0x28, 0, 0xFF, 0xFF}}, 1, noMacro},
        {{{0x86, 0, 0xFF, 0xFF}}, 1, noMacro}, /* bit 7 of the operation is ignored */
        {{{0x04, 0, 1}}, 1, random},
        {{{0x07, 0, 1}}, 1, random},
        {{{0x05, 0, 1}}, 1, random},
        {{{0x1B, 1, 1, 0, 0, 0, 1, 0}}, 1, ticks},
        {{{0x1C, 0, 1, 0, 0, 0, 6, 0}}, 1, ticks},
        {{{0x1C, 0x80, 0, 0, 0, 1, 100, 0}}, 1, "macro vibrato of 128 semitones"},
        {{{0x50, 2, 100, 0}}, 1, "macro operation with an unknown oscillator"},
        {{{0x40, 7, 0xFF, 0xFF}}, 1, scale},
        {{{0x46, 0x81, 0x9C, 0xFF}}, 1, scale},
        {{{0x46, 7, 0x00, 0x32}}, 1, scale},  /* 12800 */
        {{{0x40, 11, 0xFF, 0x63}}, 1, scale}, /* 25599 */
        {{{0x41, 0x86, 100, 0}}, 1, source},
        {{{0x45, 0xFF, 100, 0}}, 1, source},
        {{{0x08, 0, 2, 0, 0, 0}}, 1, "macro operation 0x08, which the library cannot run safely"},
    };

    (void)state;
    test_ExpectMacros(macros, COUNT(macros));
}

static void test_snd_check_macro_circles_without_a_wait_are_refused(void **state)
{
    static const char circle[] = "macro that can run in a circle without a wait";
    static const struct test_macro macros[] = {
        {{{0x06, 0, 1, 0, 0, 0}}, 1, circle},
        {{{0x02, 0, 1, 0, 0, 0}}, 1, circle},
        {{{0x12}, {0x05, 0, 0, 0, 0, 0, 3, 0}}, 2, circle},
        /* waits that may be left out: for the key-off, for the end of the sample, for a random or no time */
        {{{0x07, 1, 0, 0, 0, 0, 0xFF, 0xFF}, {0x06, 0, 1, 0, 0, 0}}, 2, circle},
        {{{0x07, 0, 0, 1, 0, 0, 0xFF, 0xFF}, {0x06, 0, 1, 0, 0, 0}}, 2, circle},
        {{{0x04, 0, 1, 0, 0, 0, 50, 0}, {0x06, 0, 1, 0, 0, 0}}, 2, circle},
        {{{0x04}, {0x06, 0, 1, 0, 0, 0}}, 2, circle},
        {{{0x19, 60}, {0x06, 0, 1, 0, 0, 0}}, 2, circle},
        /* the start of a sample waits only in some cases */
        {{{0x10, 1, 0, 0, 0, 0, 1, 0}, {0x06, 0, 1, 0, 0, 0}}, 2, circle},
        /* the return point stays set, so a second return comes back to itself */
        {{{0x06, 0, 3, 0, 0, 0}, {0x01, 1}}, 2, circle},
        /* in the key-off trap */
        {{{0x28, 0, 1, 0, 2, 0}, {0x00}, {0x06, 0, 1, 0, 2, 0}}, 3, circle},
    };

    (void)state;
    test_ExpectMacros(macros, COUNT(macros));
}

static void test_snd_check_macro_loops_with_a_wait_are_allowed(void **state)
{
    static const struct test_macro macros[] = {
        {{{0x07, 0, 0, 0, 0, 0, 1, 0}, {0x06, 0, 1, 0, 0, 0}}, 2, NULL},
        {{{0x04, 0, 0, 0, 0, 0, 1, 0}, {0x05, 0, 0, 0, 0, 0, 3, 0}}, 2, NULL},
        {{{0x19, 60, 0, 0, 0, 1, 1, 0}, {0x02, 0, 1, 0, 0, 0}}, 2, NULL},
        {{{0x06, 0, 0x99, 0, 0xFF, 0xFF}}, 1, NULL}, /* a missing macro ends the voice */
        {{{0x02, 0, 0x99, 0, 0xFF, 0xFF}}, 1, NULL},
        {{{0x01, 1}}, 1, NULL},                                                   /* nothing to return to: the end */
        {{{0x1B, 1, 1, 0, 0, 0, 7, 0}, {0x1C, 0x81, 0, 0, 0, 0, 7, 0}}, 2, NULL}, /* shortest times */
        {{{0x1C, 0, 1, 0, 0, 1, 1, 0}, {0x1B, 0}}, 2, NULL},
        {{{0x40, 0x85, 0x9C, 0xFF}, {0x46, 91, 0, 0}}, 2, NULL},
        {{{0x46, 7, 0xFF, 0x31}, {0x40, 1, 0xFF, 0x63}}, 2, NULL}, /* 12799; with a center any scale */
    };

    (void)state;
    test_ExpectMacros(macros, COUNT(macros));
}

/* Replaces the macro section by one macro. */
static void test_SetMacro(const uint8_t (*ops)[8], unsigned int count)
{
    uint8_t *macro = test_Files.pool.data + test_Files.macros;

    check_Put32(macro, 8 + 8 * count);
    check_Put16(macro + 4, 1);
    memcpy(macro + 8, ops, 8 * (size_t)count);
    check_Put32(macro + 8 + 8 * (size_t)count, 0xFFFFFFFF);
}

static void test_snd_check_macros_that_run_past_their_end_are_refused(void **state)
{
    static const char past[] = "macro that runs past its last operation";
    static const uint8_t noEnd[][8] = {{0x12}};
    static const uint8_t noEndAfterWait[][8] = {{0x07, 0, 0, 0, 0, 0, 0xFF, 0xFF}};
    static const uint8_t returnBehind[][8] = {
        {0x02, 60, 1, 0, 2, 0}, {0x02, 0, 1, 0, 3, 0}, {0x01, 1}, {0x06, 0, 1, 0, 2}};
    static const uint8_t callAtTheEnd[][8] = {
        {0x02, 60, 1, 0, 2, 0}, {0x02, 0, 1, 0, 3, 0}, {0x00}, {0x06, 0, 1, 0, 2}};
    const struct check_file valid = test_Files.pool;

    (void)state;
    test_SetMacro(noEnd, COUNT(noEnd));
    assert_string_equal(test_Check(TEST_POOL), past);
    test_SetMacro(noEndAfterWait, COUNT(noEndAfterWait));
    assert_string_equal(test_Check(TEST_POOL), past);
    test_SetMacro(returnBehind, COUNT(returnBehind));
    assert_string_equal(test_Check(TEST_POOL), past);

    /* A call may be the last operation when nothing returns to it. */
    test_SetMacro(callAtTheEnd, COUNT(callAtTheEnd));
    assert_null(test_Check(TEST_POOL));

    test_SetMacro(noEnd, 0);
    assert_string_equal(test_Check(TEST_POOL), "macro without operations");
    test_Files.pool = valid;
}

/* A chain of calls and traps with more paths than any real file: the check gives up instead of running for long. */
static void test_snd_check_macros_with_too_many_paths_are_refused(void **state)
{
    enum
    {
        TRAPS = 900,
        CALLS = 900,
        COUNT_OPS = TRAPS + CALLS + 2,
        SIZE = 16 + 8 + 8 * COUNT_OPS + 4
    };

    uint8_t *pool = calloc(1, SIZE);
    uint8_t *op;
    int i;

    (void)state;
    assert_non_null(pool);
    check_Put32(pool, 16);

    for (i = 1; i < 4; ++i)
    {
        check_Put32(pool + 4 * (size_t)i, SIZE - 4);
    }

    check_Put32(pool + 16, 8 + 8 * COUNT_OPS);
    check_Put16(pool + 20, 1);
    check_Put32(pool + SIZE - 4, 0xFFFFFFFF);

    /* Each trap leads to another step, and each call sets another return point. */
    for (i = 0; i < TRAPS; ++i)
    {
        op = pool + 24 + 8 * (size_t)i;
        op[0] = 0x28;
        check_Put16(op + 2, 1);
        check_Put16(op + 4, (unsigned int)(TRAPS + i));
    }

    for (; i < TRAPS + CALLS; ++i)
    {
        op = pool + 24 + 8 * (size_t)i;
        op[0] = i % 2 == 0 ? 0x02 : 0x06;
        check_Put16(op + 2, 1);
        check_Put16(op + 4, (unsigned int)i + 1);
    }

    assert_string_equal(snd_CheckPool(pool, SIZE), "macros with too many paths");
    free(pool);
}

/* sdir_SND and samp_SND */

static void test_snd_check_sample_damage_is_refused(void **state)
{
    static const char loop[] = "sample loop behind the end of the sample";
    static const char outside[] = "sample outside the sample data";
    const struct test_damage damages[] = {
        {0x0C, 4, 0, "sample without values"},
        {0x0C, 4, 0xFF000000, "sample without values"},
        {0x14, 4, 3, "sample loop shorter than 4 values"},
        {0x14, 4, 301, loop},
        {0x14, 4, 0xFFFFFFFF, loop},
        {0x10, 4, 0xFFFFFFF0, loop},
        {0x04, 4, 0x10000, outside},
        {0x04, 4, (uint32_t)-800, outside},
        {24 + 0x0C, 4, 401, outside},
        {24 + 0x0C, 4, 0xFFFFFF, outside},
        {24 + 0x04, 4, 822 + 2, outside},
        {48, 2, 9, "sample directory without an end"},
    };

    (void)state;
    test_ExpectErrors(TEST_SDIR, damages, COUNT(damages));
}

static void test_snd_check_sample_needs_the_values_the_mixer_reads(void **state)
{
    uint8_t *sdir = test_Files.sdir.data + 24;
    const struct check_file valid = test_Files.sdir;
    const size_t end = test_Files.samp.size - SND_SAMPLE_PADDING; /* end of sample 2 */

    (void)state;
    assert_null(snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, end + 22));
    assert_non_null(snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, end + 21));

    /* A loop to the end of the sample needs 3 values, one that ends before it 11. */
    check_Put32(sdir + 0x10, 396);
    check_Put32(sdir + 0x14, 4);
    assert_null(snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, end + 6));
    assert_non_null(snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, end + 5));
    check_Put32(sdir + 0x10, 395);
    assert_null(snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, end + 22));
    assert_non_null(snd_CheckSamples(test_Files.sdir.data, test_Files.sdir.size, end + 21));
    test_Files.sdir = valid;
}

/* Songs */

static void test_snd_check_song_damage_is_refused(void **state)
{
    static const char tempo[] = "tempo of 0 or above 1000";
    static const char stream[] = "controller stream without an end";
    const struct check_files *f = &test_Files;
    const size_t loop = f->track + 24;
    const struct test_damage damages[] = {
        {0x00, 4, 0x10000, "track table outside the file"},
        {0x04, 4, 0x10000, "region outside the region table"},
        {0x08, 4, 0xFFFFFFFF, "channel map outside the file"},
        {0x0C, 4, 0x10000, "tempo table without an end"},
        {0x10, 4, 0, tempo},
        {0x10, 4, 1001, tempo},
        {0x10, 4, 0x800000, tempo},
        {f->tempoTable + 4, 4, 0, tempo},
        {f->tempoTable + 12, 4, 1001, tempo},
        {f->tempoTable + 16, 4, 500, "tempo table without an end"},
        {f->trackTable + 4, 4, 0x10000, "track without an end"},
        {f->trackTable + 4 * 63, 4, 24, "track with a MIDI channel above 15"},
        {f->channelMap, 1, 16, "track with a MIDI channel above 15"},
        {f->track + 4, 1, 128, "track with a program key above 127"},
        {f->track + 4, 1, 254, "track with a program key above 127"},
        {f->track + 8, 2, 0x4000, "region outside the region table"},
        {f->track + 8, 2, 0xFFFD, "region outside the region table"},
        {f->regionTable, 4, 0x10000, "region outside the file"},
        {f->regionTable, 4, 0xFFFFFFFF, "region outside the file"},
        {f->region + 4, 4, 0x10000, stream},
        {f->region + 8, 4, 0xFFFFFFFF, stream},
        {loop + 10, 2, 2, "track loop that does not lead back"},
        {loop + 10, 2, 0xFFFF, "track loop that does not lead back"},
        {loop, 4, 0, "track loop that is too short"},
        {loop, 4, 96, "track loop that is too short"},
        {0x14, 4, 0xFFFFFFFF, "track loop that is too short"},
    };

    (void)state;
    test_ExpectErrors(TEST_SONG, damages, COUNT(damages));
}

/* Without its end mark a region or a stream runs on through the rest of the file. */
static void test_snd_check_song_parts_without_an_end_are_refused(void **state)
{
    struct check_file *song = &test_Files.song;
    const uint32_t end = (uint32_t)song->size;
    uint32_t i;

    (void)state;

    /* Region 1 moves behind the file and gets no end. */
    memcpy(song->data + end, song->data + test_Files.region, 12 + 24);
    check_Put32(song->data + end + 4, 0);
    check_Put32(song->data + end + 8, 0);
    check_Put32(song->data + test_Files.regionTable + 4, end);
    song->size = end + 12 + 24;
    assert_string_equal(test_Check(TEST_SONG), "region without an end");

    /* The same for a stream: the end mark is cut, or stands where a value is read. */
    check_BuildFiles(&test_Files);

    for (i = 0; i < 8; ++i)
    {
        song->data[end + i] = i == 5 ? 0x80 : 0x00;
    }

    song->size = end + 8;
    check_Put32(song->data + test_Files.region + 4, end);
    assert_string_equal(test_Check(TEST_SONG), "controller stream without an end");
    check_Put32(song->data + test_Files.region + 4, end + 1);
    assert_null(test_Check(TEST_SONG));
}

/* The sequencer looks half a mix buffer ahead: 12 ticks at tempo 200, 63 at tempo 1000. */
static void test_snd_check_song_loop_depends_on_the_tempo(void **state)
{
    const size_t loop = test_Files.track + 24;
    const size_t tempo = test_Files.tempoTable + 12;
    const struct test_damage damages[] = {
        {loop, 4, 96 + 12, "track loop that is too short"},
        {loop, 4, 96 + 13, NULL},
    };

    (void)state;
    test_ExpectErrors(TEST_SONG, damages, COUNT(damages));
    check_Put32(test_Files.song.data + tempo, 1000);
    check_Put32(test_Files.song.data + loop, 96 + 63);
    assert_string_equal(test_Check(TEST_SONG), "track loop that is too short");
    check_Put32(test_Files.song.data + loop, 96 + 64);
    assert_null(test_Check(TEST_SONG));
    check_BuildFiles(&test_Files);
}

static void test_snd_check_song_harmless_values_are_allowed(void **state)
{
    const struct check_files *f = &test_Files;
    const struct test_damage changes[] = {
        {0x10, 4, 1, NULL},                       /* slowest tempo */
        {0x10, 4, 1000, NULL},                    /* fastest tempo */
        {f->trackTable, 4, 0, NULL},              /* track that is not used */
        {f->channelMap + 5, 1, 200, NULL},        /* channel of a track that is not used */
        {f->track, 4, 0xFFFFFFFF, NULL},          /* records that are not sorted */
        {f->track + 5, 1, 200, NULL},             /* volume */
        {f->track + 10, 2, 0x8080, NULL},         /* transpose */
        {f->regionEvent - 8 + 6, 2, 0x05FF, NULL} /* kind of event that does not exist */
    };

    (void)state;
    test_ExpectErrors(TEST_SONG, changes, COUNT(changes));
}

/* Speech */

static void test_snd_check_speech_damage_is_refused(void **state)
{
    static const char table[] = "table of streams outside the file";
    static const char outside[] = "speech stream outside the file";
    const struct test_damage damages[] = {
        /* the values are stored big-endian */
        {0, 4, 0xFFFFFFFF, table},
        {0, 4, 0x00020000, table},
        {4, 4, 0xFFFFFF00, outside},
        {4, 4, 0x1D000000, outside}, /* less than 1024 bytes follow */
        {12 + 8, 4, 0x05010000, outside},
        {12 + 8, 4, 0xFFFFFF00, outside},
        {12 + 4, 2, 0, "speech stream without frames"},
    };
    const struct test_damage changes[] = {{0, 4, 0, NULL},           /* no streams */
                                          {12, 4, 0, NULL},          /* magic */
                                          {12 + 4, 2, 0xFFFF, NULL}, /* more frames than data */
                                          {12 + 6, 2, 0, NULL},      /* rate of the stream header */
                                          {12 + 8, 4, 0, NULL}, /* size of 0: the first 1024 bytes are read anyway */
                                          {12 + 8, 4, 0x04010000, NULL},   /* up to the last byte */
                                          {4, 4, 0x1C000000, NULL},        /* the same stream twice */
                                          {12 + 12, 4, 0xFFFFFFFF, NULL}}; /* bits */

    (void)state;
    test_ExpectErrors(TEST_SPEECH, damages, COUNT(damages));
    test_ExpectErrors(TEST_SPEECH, changes, COUNT(changes));
}

/* Guards of the library */

static char test_InitGroup(uint8_t *const files[TEST_KINDS], unsigned int groupId)
{
    return snd_InitInstrument_596DB2((snd_AudioGroup *)files[TEST_PROJ], (uint16_t)groupId, files[TEST_SAMP],
                                     (uint16_t *)files[TEST_SDIR], (snd_AudioGroupPoolHeader *)files[TEST_POOL]);
}

static void test_snd_check_group_17_is_not_loaded(void **state)
{
    uint8_t *const files[TEST_KINDS] = {test_Files.proj.data, test_Files.pool.data, test_Files.sdir.data,
                                        test_Files.samp.data, test_Files.song.data, NULL};
    int i;

    (void)state;
    assert_true(snd_test_Start(&snd_test_GameSettings));

    for (i = 0; i < SND_MAX_LOADED_GROUPS; ++i)
    {
        assert_int_equal(test_InitGroup(files, CHECK_SONG_GROUP), 1);
    }

    /* The effects of the group are not registered either. */
    assert_int_equal(test_InitGroup(files, CHECK_EFFECT_GROUP), 0);
    assert_null(snd_FindSongPage_58D7F9(CHECK_EFFECT_ID));

    /* The 16 groups can be unloaded, and then there is room again. */
    assert_int_equal(snd_UninitInstrument_596F38(), 1);
    assert_int_equal(test_InitGroup(files, CHECK_EFFECT_GROUP), 1);
    assert_non_null(snd_FindSongPage_58D7F9(CHECK_EFFECT_ID));

    for (i = 0; i < SND_MAX_LOADED_GROUPS; ++i)
    {
        assert_int_equal(snd_UninitInstrument_596F38(), 1);
    }

    assert_int_equal(snd_UninitInstrument_596F38(), 0);
    snd_test_Stop();
}

static void test_snd_check_pitch_of_a_distant_key_is_limited(void **state)
{
    const unsigned int rate = 22050;

    (void)state;
    assert_true(snd_test_Start(&snd_test_GameSettings));

    /* The key is limited to 127 semitones above or below the base key. */
    assert_int_equal(snd_NoteToPitchRatio_598B60(255, 100u << 24 | rate),
                     snd_NoteToPitchRatio_598B60(227, 100u << 24 | rate));
    assert_int_equal(snd_NoteToPitchRatio_598B60(0, 255u << 24 | 0xFFFFFF),
                     snd_NoteToPitchRatio_598B60(128, 255u << 24 | 0xFFFFFF));

    /* Inside the limit nothing changes: 12 semitones are a factor of 2. */
    assert_int_equal(snd_NoteToPitchRatio_598B60(60, 60u << 24 | rate), 0x1000);
    assert_uint_in_range(snd_NoteToPitchRatio_598B60(72, 60u << 24 | rate), 0x1FFF, 0x2001);
    assert_uint_in_range(snd_NoteToPitchRatio_598B60(48, 60u << 24 | rate), 0x7FF, 0x801);
    snd_test_Stop();
}

/* Random damage: a file with changed bytes is refused, or the library plays it. */

/* A Debug build is about ten times slower. */
#ifdef _DEBUG
#define RANDOM_RUNS 50
#else
#define RANDOM_RUNS 300
#endif

#define RANDOM_BLOCKS 120
#define RANDOM_TIMEOUT_MS 120000

static volatile unsigned int test_Run;

static DWORD WINAPI test_WatchTime(void *finished)
{
    if (WaitForSingleObject(finished, RANDOM_TIMEOUT_MS) == WAIT_TIMEOUT)
    {
        fprintf(stderr, "run %u of the random damage does not end\n", test_Run);
        ExitProcess(3);
    }

    return 0;
}

static unsigned int test_Random(uint32_t *state, unsigned int limit)
{
    *state = *state * 1664525u + 1013904223u;

    return (unsigned int)((uint64_t)(*state >> 4) * limit >> 28);
}

static void test_DamageRandomly(uint8_t *data, size_t size, uint32_t *random)
{
    static const uint8_t special[] = {0x00, 0x01, 0x7F, 0x80, 0xFE, 0xFF};
    unsigned int changes = 1 + test_Random(random, 4);

    while (changes-- > 0)
    {
        uint8_t *byte = &data[test_Random(random, (unsigned int)size)];

        switch (test_Random(random, 3))
        {
            case 0:
                *byte = (uint8_t)test_Random(random, 256);
                break;
            case 1:
                *byte = special[test_Random(random, COUNT(special))];
                break;
            default:
                *byte = (uint8_t)(*byte + test_Random(random, 9) - 4);
                break;
        }
    }
}

/* Plays the song, both effects and a stream at the same time. */
static void test_PlayAll(uint8_t *const files[TEST_KINDS])
{
    unsigned int song;
    unsigned int stream;
    int block;

    assert_true(snd_test_Start(&snd_test_GameSettings));
    assert_true(snd_test_StartSpeech(files[TEST_SPEECH]));
    test_InitGroup(files, CHECK_SONG_GROUP);
    test_InitGroup(files, CHECK_EFFECT_GROUP);
    snd_SendCommand_5933DA(127, 0, 0xFE);

    song = snd_StartSongPageLocked_597258(CHECK_SONG_GROUP, CHECK_SONG_ID, files[TEST_SONG], NULL);
    snd_PageSetVolumeLocked_594EE1(127, 0, song, 0);

    for (stream = 0; stream < SND_TEST_SPEECH_COUNT; ++stream)
    {
        snd_StreamCodecOpen_59D0B0(stream, 0, 0xFF, 127, 64, 0, 0);
    }

    for (block = 0; block < RANDOM_BLOCKS; ++block)
    {
        if (block % 40 == 0)
        {
            const int effect = snd_KeyOnPageLocked_58EE59(CHECK_EFFECT_ID, 255, 255);

            snd_KeyOnPageLocked_58EE59(CHECK_EFFECT_ID + 1, 255, 255);

            if (block == 40)
            {
                snd_BroadcastKeyOffLocked_58F878((unsigned int)effect);
            }
        }

        assert_non_null(snd_test_RenderBlock());
    }

    assert_true(snd_test_StopSpeech());
    snd_test_Stop();
}

static const char *test_CheckAll(uint8_t *const files[TEST_KINDS], const size_t sizes[TEST_KINDS])
{
    const char *error = snd_CheckProj(files[TEST_PROJ], sizes[TEST_PROJ]);

    error = error != NULL ? error : snd_CheckPool(files[TEST_POOL], sizes[TEST_POOL]);
    error = error != NULL ? error : snd_CheckSamples(files[TEST_SDIR], sizes[TEST_SDIR], sizes[TEST_SAMP]);
    error = error != NULL ? error : snd_CheckSong(files[TEST_SONG], sizes[TEST_SONG]);

    return error != NULL ? error : snd_CheckSpeech(files[TEST_SPEECH], sizes[TEST_SPEECH]);
}

/* Damages one file (run 0: none) and plays the files if the checks allow them. Returns whether they do. */
static bool test_RunRandomly(unsigned int run)
{
    const uint8_t *const valid[TEST_KINDS] = {test_Files.proj.data, test_Files.pool.data, test_Files.sdir.data,
                                              test_Files.samp.data, test_Files.song.data, test_Bank};
    const size_t sizes[TEST_KINDS] = {test_Files.proj.size, test_Files.pool.size, test_Files.sdir.size,
                                      test_Files.samp.size, test_Files.song.size, test_BankSize};
    uint32_t random = run * 2654435761u;
    uint8_t *files[TEST_KINDS];
    bool allowed;
    int kind;

    for (kind = 0; kind < TEST_KINDS; ++kind)
    {
        files[kind] = test_Copy(valid[kind], sizes[kind]);
    }

    if (run != 0)
    {
        test_Random(&random, 1);
        kind = (int)test_Random(&random, TEST_KINDS);
        test_DamageRandomly(files[kind], sizes[kind], &random);
    }

    allowed = test_CheckAll(files, sizes) == NULL;

    if (allowed)
    {
        test_PlayAll(files);
    }

    for (kind = 0; kind < TEST_KINDS; ++kind)
    {
        free(files[kind]);
    }

    return allowed;
}

/* The variable OsqCheckRuns gives other runs: the first one and their number, e.g. "1000 50000". */
static void test_snd_check_random_damage_is_refused_or_plays(void **state)
{
    const char *setting = getenv("OsqCheckRuns");
    unsigned int first = 0;
    unsigned int runs = RANDOM_RUNS;
    unsigned int allowed = 0;
    HANDLE finished = NULL;
    HANDLE watch = NULL;

    (void)state;

    if (setting != NULL)
    {
        assert_int_equal(sscanf(setting, "%u %u", &first, &runs), 2);
    }
    else
    {
        finished = CreateEventA(NULL, TRUE, FALSE, NULL);
        watch = CreateThread(NULL, 0, test_WatchTime, finished, 0, NULL);
        assert_non_null(watch);
    }

    for (test_Run = first; test_Run - first < runs; ++test_Run)
    {
        if (setting != NULL)
        {
            /* Names the run that crashes or does not end. */
            fprintf(stderr, "run %u\n", test_Run);
        }

        allowed += test_RunRandomly(test_Run);
    }

    if (watch != NULL)
    {
        SetEvent(finished);
        WaitForSingleObject(watch, INFINITE);
        CloseHandle(watch);
        CloseHandle(finished);
    }

    print_message("%u of %u damaged files are allowed and play\n", allowed, runs);
    assert_uint_in_range(allowed, 1, runs);
}

int main(void)
{
    const struct CMUnitTest snd_check_tests[] = {
        cmocka_unit_test_setup(test_snd_check_valid_files_are_allowed, test_Build),
        cmocka_unit_test_setup(test_snd_check_small_files_of_the_other_tests_are_allowed, test_Build),
        cmocka_unit_test_setup(test_snd_check_truncated_files_are_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_proj_damage_is_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_proj_harmless_values_are_allowed, test_Build),
        cmocka_unit_test_setup(test_snd_check_pool_damage_is_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_pool_harmless_values_are_allowed, test_Build),
        cmocka_unit_test_setup(test_snd_check_macro_operands_are_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_macro_circles_without_a_wait_are_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_macro_loops_with_a_wait_are_allowed, test_Build),
        cmocka_unit_test_setup(test_snd_check_macros_that_run_past_their_end_are_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_macros_with_too_many_paths_are_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_sample_damage_is_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_sample_needs_the_values_the_mixer_reads, test_Build),
        cmocka_unit_test_setup(test_snd_check_song_damage_is_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_song_parts_without_an_end_are_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_song_loop_depends_on_the_tempo, test_Build),
        cmocka_unit_test_setup(test_snd_check_song_harmless_values_are_allowed, test_Build),
        cmocka_unit_test_setup(test_snd_check_speech_damage_is_refused, test_Build),
        cmocka_unit_test_setup(test_snd_check_group_17_is_not_loaded, test_Build),
        cmocka_unit_test_setup(test_snd_check_pitch_of_a_distant_key_is_limited, test_Build),
        cmocka_unit_test_setup(test_snd_check_random_damage_is_refused_or_plays, test_Build),
    };

    return cmocka_run_group_tests(snd_check_tests, NULL, NULL);
}
