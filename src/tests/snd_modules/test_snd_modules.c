/**
 * @file test_snd_modules.c
 * @brief Unit tests of the parts of the sound library: macro operations, voice allocation, registries, controller
 *        routing, 3D sources, tempo, mixer and speech streams.
 *
 * The expected values are calculated by hand or by a second implementation in the test, not taken from the library.
 * Every test starts and stops the library through snd_test_render.h.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <string.h>

#include "snd_internal.h"

#include "snd_test_render.h"

/* A macro operation: opcode, byte 1, and the bytes 2-3, 4-5 and 6-7 as 16-bit values. */
static snd_SoundMacroOp_t test_Op(uint8_t opcode, uint8_t flags, uint16_t imm0, uint16_t imm1, uint16_t imm2)
{
    snd_SoundMacroOp_t o;

    o.opcode = opcode;
    o.flags = flags;
    o.imm0 = imm0;
    o.imm1 = imm1;
    o.imm2 = imm2;

    return o;
}

/* Wait (0x04) without a limit: the macro stops here. */
static snd_SoundMacroOp_t test_WaitForever(void)
{
    return test_Op(0x04, 0, 0, 0, 0xFFFF);
}

/* The random generator of the library: the state is multiplied, the result is the state without its low 6 bits. */
static uint32_t test_ReferenceRandom(uint32_t *state)
{
    *state *= 0xA8351D63u;
    return *state >> 6;
}

static int test_StartLibrary(void **state)
{
    static const struct snd_test_settings settings = {
        .frequency = 32000, .maxChannels = 64, .maxMelodicVoices = 48, .maxStreamingVoices = 16, .flags = 1};

    (void)state;
    return snd_test_Start(&settings) ? 0 : -1;
}

static int test_StopLibrary(void **state)
{
    (void)state;
    snd_StreamActive_6E1924 = 0;
    snd_test_Stop();

    return 0;
}

/* A voice that runs its macro in the next step. */
static snd_Voice *test_MacroVoice(int slot, snd_SoundMacroOp_t *program)
{
    snd_Voice *v = &snd_Voices_7D1F80[slot];

    memset(v, 0, sizeof(*v));
    v->programBase = program;
    v->programPC = program;
    v->keygroupId = 0;
    v->keygroupVariant = 0xFF;
    v->vidHandle = (unsigned int)slot;
    v->parentHandle = -1;
    v->childHandle = -1;

    return v;
}

/* Macro operations */

/* Split by chance (0x13) uses the low byte of the random number and branches when it is at least byte 1. */
static void run_split_rnd(uint32_t seed, uint8_t threshold, int expectTaken)
{
    static snd_SoundMacroOp_t target[2];
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    target[0] = test_Op(0x31, 0, 0x1234, 0, 0); /* set age to 0x1234 << 16 */
    target[1] = test_WaitForever();
    prog[0] = test_Op(0x13, threshold, 0x0101, 0, 0);
    prog[1] = test_WaitForever();
    snd_UnregisterProgram_58D33F(0x0101);
    assert_int_equal(snd_RegisterProgram_58D154(0x0101, target), 1);

    v = test_MacroVoice(3, prog);
    snd_LcgState_63EC04 = seed;
    snd_VmStep_59257C(v);

    if (expectTaken)
    {
        assert_int_equal(v->age, 0x12340000u);
        assert_ptr_equal(v->programBase, target);
    }
    else
    {
        assert_int_equal(v->age, 0);
        assert_ptr_equal(v->programBase, prog);
    }
}

static void test_snd_vm_split_rnd_compares_low_byte(void **state)
{
    uint32_t s = 0x13579BDF;
    uint32_t r = test_ReferenceRandom(&s);
    uint8_t lo = (uint8_t)r;

    (void)state;
    /* The full draw is far above any byte threshold, the low byte decides. */
    assert_true((r & 0xFFFF) > 0xFF);

    if (lo > 0)
    {
        run_split_rnd(0x13579BDF, lo, 1); /* r == byte1 -> taken */
    }

    if (lo < 0xFF)
    {
        run_split_rnd(0x13579BDF, (uint8_t)(lo + 1), 0); /* r < byte1 -> not taken */
    }
}

static void test_snd_vm_split_rnd_skipped_without_keygroup(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    (void)state;
    /* A voice without a MIDI channel (keygroupId 0xFF) skips the operation and draws no number. */
    prog[0] = test_Op(0x13, 0, 0x0101, 0, 0);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(3, prog);
    v->keygroupId = 0xFF;
    snd_LcgState_63EC04 = 77;
    snd_VmStep_59257C(v);
    assert_int_equal(snd_LcgState_63EC04, 77);
    assert_ptr_equal(v->programBase, prog);
}

/* Random key (0x17) draws the detune first, (r & 0xFFFF) % 201 - 100, and then the key, low + (r & 0xFFFF) %
 * (high - low + 1). */
static void test_snd_vm_random_note_masks_both_draws(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;
    uint32_t s = 0x00C0FFEE;
    uint32_t r1 = test_ReferenceRandom(&s);
    uint32_t r2 = test_ReferenceRandom(&s);
    int expDetune = (int)(r1 & 0xFFFF) % 201 - 100;
    int expNote = 40 + (int)(r2 & 0xFFFF) % (52 - 40 + 1);

    (void)state;
    /* The test discriminates the masks: the unmasked draws give other results. */
    assert_int_not_equal(expNote, 40 + (int)(r2 % 13u));
    assert_int_not_equal(expDetune, (int)(r1 % 201u) - 100);

    /* Absolute range [byte1 = 40, byte3 = 52], imm1 low byte != 0 -> random detune. */
    prog[0] = test_Op(0x17, 40, (uint16_t)(52 << 8), 0x0001, 0);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(4, prog);
    snd_LcgState_63EC04 = 0x00C0FFEE;
    snd_VmStep_59257C(v);
    assert_int_equal(v->currentNote, expNote);
    assert_int_equal(v->detune, (int8_t)expDetune);
}

static void test_snd_vm_random_note_swaps_reversed_range(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;
    uint32_t s = 0x2468ACE1;
    uint32_t r = test_ReferenceRandom(&s);

    (void)state;
    /* byte1 > byte3 swaps; detune = byte2 without a draw. */
    prog[0] = test_Op(0x17, 90, (uint16_t)((70 << 8) | 0x05), 0, 0);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(4, prog);
    snd_LcgState_63EC04 = 0x2468ACE1;
    snd_VmStep_59257C(v);
    assert_int_equal(v->currentNote, 70 + (int)(r & 0xFFFF) % 21);
    assert_int_equal(v->detune, 5);
}

/* Wait (0x04) with a random time: (r & 0xFFFF) % time. The timer counts in 1/256 ms. */
static void test_snd_vm_wait_ticks_random_masks_draw(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;
    uint32_t seed = 0x0BADF00D;
    uint32_t s;
    uint32_t r;
    int exp;

    (void)state;

    /* Pick a seed with a nonzero result so the op yields. */
    for (;;)
    {
        s = seed;
        r = test_ReferenceRandom(&s);
        if ((r & 0xFFFF) % 1000 != 0 && (r & 0xFFFF) % 1000 != r % 1000)
        {
            break;
        }
        ++seed;
    }

    exp = (int)((r & 0xFFFF) % 1000) << 8;
    prog[0] = test_Op(0x04, 0, 0x0001, 0x0100, 1000);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(5, prog);
    snd_LcgState_63EC04 = seed;
    snd_VmStep_59257C(v);
    assert_int_equal(v->waitTimer, exp);
    assert_ptr_equal(v->programPC, &prog[1]);
}

/* Wait (0x04) in song ticks: 384 ticks are a quarter note, so half a second at tempo 120 and one second at tempo 60.
 * The timer counts in 1/256 ms. */
static void test_snd_vm_wait_in_ticks_follows_the_tempo(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    (void)state;
    prog[0] = test_Op(0x04, 0, 0, 0, 384);
    prog[1] = test_WaitForever();

    snd_PublishTempoToMixer_58BA8F(120, 0xFF);
    v = test_MacroVoice(5, prog);
    snd_VmStep_59257C(v);
    assert_int_equal(v->waitTimer, 500 * 256);

    snd_PublishTempoToMixer_58BA8F(60, 0xFF);
    v = test_MacroVoice(5, prog);
    snd_VmStep_59257C(v);
    assert_int_equal(v->waitTimer, 1000 * 256);
}

/* Loop (0x05) with a random count: (r & 0xFFFF) % count. The operations before the loop run once more than that. */
static void test_snd_vm_loop_random_masks_draw(void **state)
{
    static snd_SoundMacroOp_t prog[3];
    snd_Voice *v;
    uint32_t seed = 0x31415926;
    uint32_t s;
    uint32_t r;

    (void)state;

    for (;;)
    {
        s = seed;
        r = test_ReferenceRandom(&s);
        if ((r & 0xFFFF) % 50 != r % 50)
        {
            break;
        }
        ++seed;
    }

    prog[0] = test_Op(0x37, 0, 1, 0, 0);       /* add 1 to the priority */
    prog[1] = test_Op(0x05, 0, 0x0001, 0, 50); /* loop to step 0, random count below 50 */
    prog[2] = test_WaitForever();
    v = test_MacroVoice(6, prog);
    snd_LcgState_63EC04 = seed;
    snd_VmStep_59257C(v);
    assert_int_equal(v->priority, 1 + (int)((r & 0xFFFF) % 50));
    assert_int_equal(v->loopCountdown, 0);
}

/* Add age (0x30) adds a signed number to the upper 16 bits of the age, taken as unsigned, and limits the result to
 * 0 to 0xFFFF. */
static void run_add_age(unsigned int age, int16_t delta, unsigned int expected)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    prog[0] = test_Op(0x30, 0, (uint16_t)delta, 0, 0);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(7, prog);
    v->age = age;
    snd_VmStep_59257C(v);
    assert_int_equal(v->age, expected);
}

static void test_snd_vm_add_age_count_is_unsigned_shift(void **state)
{
    (void)state;
    /* Key-on age 0xEA600000: the unsigned shift gives 0xEA60, a signed one a negative number. */
    run_add_age(0xEA600000u, 0x10, 0xEA700000u);
    run_add_age(0xFFF00000u, 0x20, 0xFFFF0000u);
    run_add_age(0x00050000u, -6, 0);
    run_add_age(0x00050000u, -5, 0);
    run_add_age(0x0005FFFFu, 2, 0x00070000u);
}

/* Fade pan (0x0E) starts at byte 1 and moves by a signed width in a time in ms. The slope is an unsigned division. */
static void test_snd_vm_fade_pan_slope_is_unsigned(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    (void)state;
    prog[0] = test_Op(0x0E, 0x40, 3, 0x00FF, 0); /* width -1, 3 ms */
    prog[1] = test_WaitForever();
    v = test_MacroVoice(8, prog);
    snd_VmStep_59257C(v);
    assert_int_equal(v->flags & 0x8000u, 0x8000u);
    assert_int_equal(v->pan, 0x400000);
    assert_int_equal(v->fade.panFadeTime, 3u << 8);
    assert_int_equal(v->fade.panFadeTarget, 0x400000 - 0x10000);
    assert_int_equal((uint32_t)v->panFadeSlope, 0xFFFF0000u / 3u); /* 0x55550000 */

    /* time 0 -> slope = width << 16. */
    prog[0] = test_Op(0x0E, 0x10, 0, 0x0005, 0);
    v = test_MacroVoice(8, prog);
    snd_VmStep_59257C(v);
    assert_int_equal(v->panFadeSlope, 5 << 16);
    assert_int_equal(v->fade.panFadeTarget, 0x150000);
}

/* Scale volume (0x0D) multiplies the current volume or that of the note, shifts the product right by 7 as an unsigned
 * number, adds the offset and limits the result to 0x7F0000. */
static void test_snd_vm_scale_volume_is_unsigned(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    (void)state;
    prog[0] = test_Op(0x0D, 0x40, 0x0005, 0, 0);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(9, prog);
    v->volume = 0x400000;
    snd_VmStep_59257C(v);
    assert_int_equal(v->volume, 0x250000u);

    /* 0xFF0000 * 0xFF = 0xFE010000: >> 7 = 0x01FC0200, above the limit (a signed shift would
     * give 0xFFFC0200, and with 0x100000 added 0x000C0200, below it). */
    prog[0] = test_Op(0x0D, 0xFF, 0x0010, 0x0100, 0);
    v = test_MacroVoice(9, prog);
    v->volume = 0x100000;
    v->startVolume = 0xFF0000;
    snd_VmStep_59257C(v);
    assert_int_equal(v->volume, 0x7F0000u);
}

/* Start sample (0x10) starts at an offset, which byte 3 scales by (127 - volume) / 127 (unsigned). An offset past the
 * end starts at the last value. */
static void run_start_sample(uint8_t mode, uint32_t w1, unsigned int volume, int32_t expStart)
{
    static snd_SoundMacroOp_t prog[2];
    static snd_SampleSdirEntry sdir;
    snd_Voice *v;
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[10];

    sdir.rateAndRootKey = 0x3C007D00u;  /* root key 60, 32000 Hz */
    sdir.endSampleAndFmt = 0x02001388u; /* format 2, 5000 samples */
    sdir.loopStartSample = 100;
    sdir.loopLength = 200;
    snd_UnregisterSample_58CE33(0x8123);
    assert_int_equal(snd_RegisterSample_58CCDD(0x8123, &sdir, 0x00ABCDE0), 1);

    prog[0] = test_Op(0x10, 0x23, (uint16_t)(0x81 | (mode << 8)), (uint16_t)w1, (uint16_t)(w1 >> 16));
    prog[1] = test_WaitForever();
    v = test_MacroVoice(10, prog);
    v->flags = 0x100; /* pitch override: skip the trailing pitch / wait */
    v->volume = volume;
    memset(ch, 0, sizeof(*ch));
    snd_VmStep_59257C(v);
    assert_int_equal(ch->startSample, expStart);
    assert_int_equal(ch->endSample, 5000u);
    assert_int_equal(ch->dataBase, 0x00ABCDE0);
    assert_int_equal(ch->loopStartSample, 100);
    assert_int_equal(ch->loopLength, 200);
    assert_int_equal(ch->adsrReleaseTime, 40); /* reset envelope (flags & 0x200 == 0) */
    assert_int_equal(v->sampleDataBase, 0x00ABCDE0);
    assert_int_equal(v->rootKeyRate, 0x3C007D00u);
    assert_int_equal(v->flags & 0x20u, 0x20u);
}

static void test_snd_vm_start_sample_fills_the_channel(void **state)
{
    (void)state;
    run_start_sample(0, 1234, 0x400000, 1234);
    run_start_sample(1, 1000, 0x400000, (int32_t)(63u * 1000u / 127u)); /* 496 */
    run_start_sample(0, 6000, 0, 4999);                                 /* clamp end - 1 */
    run_start_sample(0, 0xFFFFFFF0u, 0, 4999);                          /* unsigned compare */
    /* volume >> 16 > 127: (127 - 200) * 10 wraps, unsigned division by 127. */
    run_start_sample(1, 10, 200u << 16, 4999);
}

static void test_snd_vm_start_sample_unknown_id_continues(void **state)
{
    static snd_SoundMacroOp_t prog[2];
    snd_Voice *v;

    (void)state;
    /* The sample is not found: the voice stays as it is. */
    prog[0] = test_Op(0x10, 0x55, 0x0077, 0, 0);
    prog[1] = test_WaitForever();
    v = test_MacroVoice(11, prog);
    snd_VmStep_59257C(v);
    assert_int_equal(v->flags & 0x20u, 0);
    assert_int_equal(v->waitTimer, 0xFFFF);
}

/* Voice allocation */

static snd_SoundMacroOp_t test_DummyMacro[1];

static void test_ClearVoices(void)
{
    memset(snd_Voices_7D1F80, 0, sizeof(snd_Voices_7D1F80));
    snd_MaxChannels_7DA3A0 = 64;
    snd_StreamActive_6E1924 = 0;
}

static void test_SetVoice(int i, uint8_t prio, unsigned int age, uint8_t isSfx, uint16_t rootId)
{
    snd_Voices_7D1F80[i].programBase = test_DummyMacro;
    snd_Voices_7D1F80[i].priority = prio;
    snd_Voices_7D1F80[i].age = age;
    snd_Voices_7D1F80[i].streamFlag = isSfx;
    snd_Voices_7D1F80[i].rootObjectId = rootId;
}

static void test_snd_pick_victim_blocked_returns_minus_one(void **state)
{
    (void)state;
    test_ClearVoices();
    snd_StreamActive_6E1924 = 1; /* only streams get voices */
    assert_int_equal(snd_PickVictimVoice_58DB01(255, 255, 0xFFFF, 0), -1);
    snd_StreamActive_6E1924 = 0;
}

static void test_snd_pick_victim_takes_the_lowest_priority_then_age(void **state)
{
    int i;

    (void)state;
    test_ClearVoices();
    snd_MaxMelodicVoices_7DE910 = 64;
    snd_MaxStreamingVoices_7CCBC8 = 64;

    /* maxVoices 0xFF and cap >= MaxChannels -> fallback pass only.
     * Every slot gets priority 50 except the ones under test. */
    for (i = 0; i < 64; ++i)
    {
        snd_Voices_7D1F80[i].priority = 50;
    }

    /* Lower priority wins. */
    snd_Voices_7D1F80[20].priority = 10;
    snd_Voices_7D1F80[30].priority = 10;
    /* Same priority: lower age, unsigned: 0x80000000 > 0x10000. */
    snd_Voices_7D1F80[20].age = 0x80000000u;
    snd_Voices_7D1F80[30].age = 0x00010000u;
    assert_int_equal(snd_PickVictimVoice_58DB01(10, 255, 0xFFFF, 0), 30);

    /* Equal age: the lower index stays (strict compare). */
    snd_Voices_7D1F80[20].age = 0x00010000u;
    assert_int_equal(snd_PickVictimVoice_58DB01(10, 255, 0xFFFF, 0), 20);

    /* flags & 1 slots are skipped. */
    snd_Voices_7D1F80[20].flags = 1;
    snd_Voices_7D1F80[30].flags = 1;
    assert_int_equal(snd_PickVictimVoice_58DB01(50, 255, 0xFFFF, 0), 0);

    /* Victim priority above the request -> -1. */
    assert_int_equal(snd_PickVictimVoice_58DB01(49, 255, 0xFFFF, 0), -1);
}

static void test_snd_pick_victim_keeps_the_class_limit(void **state)
{
    (void)state;
    test_ClearVoices();
    snd_MaxMelodicVoices_7DE910 = 2;
    snd_MaxStreamingVoices_7CCBC8 = 48;
    /* Two music voices fill the melodic cap: class victim = lower prio, then
     * lower unsigned age. */
    test_SetVoice(5, 20, 0x90000000u, 0, 0x100);
    test_SetVoice(9, 20, 0x00020000u, 0, 0x101);
    snd_Voices_7D1F80[1].priority = 0; /* a free slot the class pass ignores */
    assert_int_equal(snd_PickVictimVoice_58DB01(20, 8, 0x200, 0), 9);
    /* Request priority below the victim -> -1. */
    assert_int_equal(snd_PickVictimVoice_58DB01(19, 8, 0x200, 0), -1);
    /* SFX class: cap MaxStreaming not reached -> fallback picks the
     * lowest-priority slot (free slot 0). */
    assert_int_equal(snd_PickVictimVoice_58DB01(19, 8, 0x200, 1), 0);
}

static void test_snd_pick_victim_keeps_the_object_limit(void **state)
{
    (void)state;
    test_ClearVoices();
    snd_MaxMelodicVoices_7DE910 = 48;
    snd_MaxStreamingVoices_7CCBC8 = 16;
    test_SetVoice(3, 40, 0x00050000u, 0, 0x8001);
    test_SetVoice(7, 30, 0x00090000u, 1, 0x8001); /* other class, same root id */
    test_SetVoice(8, 10, 0x00010000u, 0, 0x0002);
    /* sameIdCount 2 >= maxVoices 2 -> id victim (lowest prio among id 0x8001). */
    assert_int_equal(snd_PickVictimVoice_58DB01(30, 2, 0x8001, 0), 7);
    assert_int_equal(snd_PickVictimVoice_58DB01(29, 2, 0x8001, 0), -1);
    /* maxVoices 3: id cap not reached -> fallback (free slot 0, priority 0). */
    assert_int_equal(snd_PickVictimVoice_58DB01(0, 3, 0x8001, 0), 0);
}

/* snd_RestartChannelToNote_58E15E takes the variant for the last note from the voice after the last one. With 64 voices
 * the original reads past the array there and gets the top byte of snd_CcRamps_7D7E80[1].auxStep; the library reads that
 * byte directly. */
static void test_snd_restart_channel_to_note_reads_the_variant_past_the_voices(void **state)
{
    snd_Voice *v;
    unsigned int vid;

    (void)state;
    v = &snd_Voices_7D1F80[12];
    v->keygroupId = 3;
    v->keygroupVariant = 2;
    v->flags = 0x10;
    v->vidHandle = 0x00013C0Cu;
    v->childHandle = -1;
    v->parentHandle = -1;
    snd_AssignNewVid_58D978(v);
    snd_MmxChannels_7BFA20[12].active = 1;
    snd_CcRamps_7D7E80[1].auxStep = 0x05123456;
    snd_KeygroupLastNoteKeyed_7D0DC0[5][3] = 0x11;
    snd_KeygroupLastNoteKeyed_7D0DC0[2][3] = 0x22;
    vid = snd_RestartChannelToNote_58E15E(60, 3, 2);
    assert_int_not_equal(vid, 0xFFFFFFFFu);
    assert_int_equal(v->currentNote, 60);
    assert_int_equal(snd_KeygroupLastNoteKeyed_7D0DC0[5][3], 60);
    assert_int_equal(snd_KeygroupLastNoteKeyed_7D0DC0[2][3], 0x22);
    snd_MmxChannels_7BFA20[12].active = 0;
}

/* A layer whose voices replace each other leaves a voice that is its own child. In a chain it would send a key-off round
 * for ever. */
static void test_snd_restart_channel_to_note_ends_the_chain(void **state)
{
    snd_Voice *first = &snd_Voices_7D1F80[12];
    snd_Voice *second = &snd_Voices_7D1F80[13];
    unsigned int vid;
    int slot;

    (void)state;

    for (slot = 12; slot <= 13; ++slot)
    {
        snd_Voices_7D1F80[slot].keygroupId = 3;
        snd_Voices_7D1F80[slot].keygroupVariant = 2;
        snd_Voices_7D1F80[slot].flags = 0x10;
        snd_Voices_7D1F80[slot].vidHandle = 0x00013C00u | (unsigned int)slot;
        snd_MmxChannels_7BFA20[slot].active = 1;
    }

    first->childHandle = -1;
    first->parentHandle = -1;
    snd_AssignNewVid_58D978(first);
    second->childHandle = (int)second->vidHandle;
    second->parentHandle = (int)second->vidHandle;

    vid = snd_RestartChannelToNote_58E15E(60, 3, 2);
    assert_int_equal(snd_FindVoiceVid_58DA8C(vid), (int)first->vidHandle);
    assert_int_equal(first->childHandle, (int)second->vidHandle);
    assert_int_equal(second->parentHandle, (int)first->vidHandle);
    assert_int_equal(second->childHandle, -1);

    assert_int_equal(snd_BroadcastKeyOff_58F7E9(vid), 0);
    assert_int_equal(first->flags & 8, 8);
    assert_int_equal(second->flags & 8, 8);
    snd_MmxChannels_7BFA20[12].active = 0;
    snd_MmxChannels_7BFA20[13].active = 0;
}

/* A voice can sound on after its macro has ended. It has no handle then, so it can not be part of a chain. */
static void test_snd_restart_channel_to_note_skips_an_ended_voice(void **state)
{
    snd_Voice *ended = &snd_Voices_7D1F80[12];
    snd_Voice *live = &snd_Voices_7D1F80[13];
    unsigned int vid;
    int slot;

    (void)state;

    for (slot = 12; slot <= 13; ++slot)
    {
        snd_Voices_7D1F80[slot].keygroupId = 3;
        snd_Voices_7D1F80[slot].keygroupVariant = 2;
        snd_Voices_7D1F80[slot].flags = 0x10;
        snd_Voices_7D1F80[slot].currentNote = 50;
        snd_Voices_7D1F80[slot].childHandle = -1;
        snd_Voices_7D1F80[slot].parentHandle = -1;
        snd_MmxChannels_7BFA20[slot].active = 1;
    }

    ended->vidHandle = 0xFFFFFFFFu;

    /* The ended voice alone does not continue: the caller starts a new voice. */
    live->vidHandle = 0xFFFFFFFFu;
    assert_int_equal(snd_RestartChannelToNote_58E15E(60, 3, 2), 0xFFFFFFFFu);
    assert_int_equal(ended->currentNote, 50);

    live->vidHandle = 0x00013C0Du;
    snd_AssignNewVid_58D978(live);
    vid = snd_RestartChannelToNote_58E15E(60, 3, 2);
    assert_int_equal(snd_FindVoiceVid_58DA8C(vid), (int)live->vidHandle);
    assert_int_equal(live->currentNote, 60);
    assert_int_equal(live->parentHandle, -1);
    assert_int_equal(ended->currentNote, 50);
    snd_MmxChannels_7BFA20[12].active = 0;
    snd_MmxChannels_7BFA20[13].active = 0;
}

/* Registries */

static snd_KeymapEntry test_Keymaps[4][128];

static void test_snd_registry_keymaps_are_sorted_unsigned(void **state)
{
    (void)state;
    /* The ids are sorted as unsigned numbers. */
    assert_int_equal(snd_RegisterKeymap_58C705(0x9000, test_Keymaps[0]), 1);
    assert_int_equal(snd_RegisterKeymap_58C705(0x0010, test_Keymaps[1]), 1);
    assert_int_equal(snd_RegisterKeymap_58C705(0xFFFF, test_Keymaps[2]), 1);
    assert_int_equal(snd_RegisterKeymap_58C705(0x7FFF, test_Keymaps[3]), 1);
    assert_int_equal(snd_KeymapCount_7D1740, 4);
    assert_int_equal(snd_KeymapTable_7D1760[0].id, 0x0010);
    assert_int_equal(snd_KeymapTable_7D1760[1].id, 0x7FFF);
    assert_int_equal(snd_KeymapTable_7D1760[2].id, 0x9000);
    assert_int_equal(snd_KeymapTable_7D1760[3].id, 0xFFFF);
    /* Duplicate id -> 0, table unchanged. */
    assert_int_equal(snd_RegisterKeymap_58C705(0x9000, test_Keymaps[1]), 0);
    assert_int_equal(snd_KeymapCount_7D1740, 4);
    assert_ptr_equal(snd_FindKeymap_58D717(0x9000), test_Keymaps[0]);
    assert_ptr_equal(snd_FindKeymap_58D717(0xFFFF), test_Keymaps[2]);
    assert_ptr_equal(snd_FindKeymap_58D717(0x0010), test_Keymaps[1]);
    assert_null(snd_FindKeymap_58D717(0x8000));
    /* Unregister shifts the tail down. */
    assert_int_equal(snd_UnregisterKeymap_58C83A(0x7FFF), 1);
    assert_int_equal(snd_UnregisterKeymap_58C83A(0x7FFF), 0);
    assert_int_equal(snd_KeymapCount_7D1740, 3);
    assert_int_equal(snd_KeymapTable_7D1760[1].id, 0x9000);
    assert_ptr_equal(snd_FindKeymap_58D717(0xFFFF), test_Keymaps[2]);
}

static void test_snd_registry_effect_duplicate_overwrites(void **state)
{
    snd_SongPageRecord *rec;

    (void)state;
    assert_int_equal(snd_RegisterSongPage_58CEF5(0x8005, 0x10, 1, 2, 3, 4, 5), 1);
    assert_int_equal(snd_RegisterSongPage_58CEF5(0x0005, 0x20, 1, 2, 3, 4, 5), 1);
    /* Duplicate id: the fields overwrite the existing record. */
    assert_int_equal(snd_RegisterSongPage_58CEF5(0x8005, 0x30, 9, 8, 7, 6, 60), 1);
    assert_int_equal(snd_PageIdTableCount_7CCBC4, 2);
    assert_int_equal(snd_PageIdTable_7CCBE0[0].fxId, 0x0005);
    rec = snd_FindSongPage_58D7F9(0x8005);
    assert_non_null(rec);
    assert_int_equal(rec->macroId, 0x30);
    assert_int_equal(rec->defPan, 9);
    assert_int_equal(rec->defVolume, 8);
    assert_int_equal(rec->priority, 7);
    assert_int_equal(rec->maxVoices, 6);
    assert_int_equal(rec->key, 60);
    assert_int_equal(rec->volGroup, 31);
    assert_int_equal(snd_UnregisterSongPage_58D092(0x8005), 1);
    assert_null(snd_FindSongPage_58D7F9(0x8005));
    assert_non_null(snd_FindSongPage_58D7F9(0x0005));
}

static void test_snd_registry_samples_with_high_ids_are_found(void **state)
{
    static snd_SampleSdirEntry e[3];
    snd_SampleDesc d;

    (void)state;
    e[0].rateAndRootKey = 0x40002B11;
    e[0].endSampleAndFmt = 0x03000400;
    e[0].loopStartSample = 7;
    e[0].loopLength = 9;
    e[1] = e[0];
    e[1].rateAndRootKey = 0x41000001;
    e[2] = e[0];
    e[2].rateAndRootKey = 0x42000002;
    assert_int_equal(snd_RegisterSample_58CCDD(0xC000, &e[0], 0x1000), 1);
    assert_int_equal(snd_RegisterSample_58CCDD(0x0001, &e[1], 0x2000), 1);
    assert_int_equal(snd_RegisterSample_58CCDD(0x8000, &e[2], 0x3000), 1);
    assert_int_equal(snd_RegisterSample_58CCDD(0x8000, &e[1], 0x4000), 0);
    /* snd_FindSample_58D5ED: a hit fills the descriptor, startSample 0. */
    memset(&d, 0xCC, sizeof(d));
    assert_int_equal(snd_FindSample_58D5ED(0xC000, &d), 0);
    assert_int_equal(d.rateAndRootKey, 0x40002B11);
    assert_int_equal(d.dataBase, 0x1000);
    assert_int_equal(d.startSample, 0);
    assert_int_equal(d.endSample, 0x400u);
    assert_int_equal(d.sampleFormat, 3);
    assert_int_equal(d.loopStartSample, 7);
    assert_int_equal(d.loopLength, 9);
    assert_int_equal(snd_FindSample_58D5ED(0x8000, &d), 0);
    assert_int_equal(d.dataBase, 0x3000);
    assert_int_equal(snd_FindSample_58D5ED(0x8001, &d), -1);
    assert_int_equal(snd_UnregisterSample_58CE33(0xC000), 1);
    assert_int_equal(snd_FindSample_58D5ED(0xC000, &d), -1);
}

static void test_snd_registry_macros_are_found_in_their_buckets(void **state)
{
    static snd_SoundMacroOp_t p[4][1];

    (void)state;
    /* Bucket = id >> 6, sorted inside the bucket. */
    assert_int_equal(snd_RegisterProgram_58D154(0x0045, p[0]), 1);
    assert_int_equal(snd_RegisterProgram_58D154(0x0041, p[1]), 1);
    assert_int_equal(snd_RegisterProgram_58D154(0x7FC0, p[2]), 1);
    assert_int_equal(snd_RegisterProgram_58D154(0x0003, p[3]), 1);
    assert_int_equal(snd_RegisterProgram_58D154(0x0041, p[3]), 0);
    assert_int_equal(snd_ProgramCount_7D8380, 4);
    assert_ptr_equal(snd_FindProgram_58D53C(0x0045), p[0]);
    assert_ptr_equal(snd_FindProgram_58D53C(0x0041), p[1]);
    assert_ptr_equal(snd_FindProgram_58D53C(0x7FC0), p[2]);
    assert_ptr_equal(snd_FindProgram_58D53C(0x0003), p[3]);
    assert_null(snd_FindProgram_58D53C(0x0044));
    /* UnregisterProgram always returns 0. */
    assert_int_equal(snd_UnregisterProgram_58D33F(0x0041), 0);
    assert_null(snd_FindProgram_58D53C(0x0041));
    assert_ptr_equal(snd_FindProgram_58D53C(0x0045), p[0]);
    assert_ptr_equal(snd_FindProgram_58D53C(0x7FC0), p[2]);
    assert_int_equal(snd_ProgramCount_7D8380, 3);
}

static int __cdecl cmp_u16(const void *a, const void *b)
{
    return *(const uint16_t *)a - *(const uint16_t *)b;
}

static void test_snd_bsearch_finds_every_element(void **state)
{
    static const uint16_t t[7] = {1, 5, 9, 0x7FFF, 0x8000, 0xA000, 0xFFFF};
    uint16_t key;
    int i;

    (void)state;

    /* lo = 1, hi = count, mid = (lo + hi) >> 1, element mid - 1. */
    for (i = 0; i < 7; ++i)
    {
        key = t[i];
        assert_ptr_equal(snd_BSearch_58D49D(&key, t, 7, 2, cmp_u16), &t[i]);
    }

    key = 6;
    assert_null(snd_BSearch_58D49D(&key, t, 7, 2, cmp_u16));
    key = 0;
    assert_null(snd_BSearch_58D49D(&key, t, 7, 2, cmp_u16));
    assert_null(snd_BSearch_58D49D(&key, t, 0, 2, cmp_u16));
}

/* Controller routing */

static snd_Voice *test_ControllerVoice(void)
{
    snd_Voice *v = &snd_Voices_7D1F80[20];

    memset(v, 0, sizeof(*v));
    v->keygroupId = 4;
    v->keygroupVariant = 0xFF;
    memset(snd_VoiceCcShared_7CEC40[4], 0, sizeof(snd_VoiceCcShared_7CEC40[4]));
    /* CC 7 (unipolar): value = cc[7 + 32] | cc[7] << 7 = 0x2000. */
    snd_VoiceCcShared_7CEC40[4][7] = 0x40;

    return v;
}

static void test_SetRoute(snd_VoiceCcRoutingRecord *r, int i, uint8_t src, uint8_t comb, int16_t w)
{
    r->entries[i].sourceCode = src;
    r->entries[i].combine = comb;
    r->entries[i].weight = w;
}

static void test_snd_cc_unipolar_routes_are_combined(void **state)
{
    snd_Voice *v = test_ControllerVoice();
    snd_VoiceCcRoutingRecord *r = &v->ccRoutes[0];

    (void)state;
    /* op 0: acc = (0x2000 * 0x80) >> 8 = 0x1000. op 3 keeps. */
    test_SetRoute(r, 0, 7, 0, 0x80);
    test_SetRoute(r, 1, 7, 3, 0x100);
    test_SetRoute(r, 2, 7, 0xFF, 0x100);
    r->entryCount = 3;
    assert_int_equal(snd_VoiceGetCcRouteRoot_58C316(v), 0x1000);
    /* op 1 (limited): 0x1000 + 0x2000 = 0x3000; again -> 0x3FFF. */
    test_SetRoute(r, 1, 7, 1, 0x100);
    r->entryCount = 2;
    assert_int_equal(snd_VoiceGetCcRouteRoot_58C316(v), 0x3000);
    test_SetRoute(r, 2, 7, 1, 0x100);
    r->entryCount = 3;
    assert_int_equal(snd_VoiceGetCcRouteRoot_58C316(v), 0x3FFF);
    /* op 2, shifted right by 14, unsigned: 0x1000 * 0x2000 >> 14 = 0x800. */
    test_SetRoute(r, 1, 7, 2, 0x100);
    r->entryCount = 2;
    assert_int_equal(snd_VoiceGetCcRouteRoot_58C316(v), 0x800);
}

static void test_snd_cc_unipolar_negative_weight_wraps(void **state)
{
    snd_Voice *v = test_ControllerVoice();
    snd_VoiceCcRoutingRecord *r = &v->ccRoutes[1];
    int routed;

    (void)state;
    /* (0x2000 * -0x100) >> 8 = -0x2000: only the upper clamp exists. */
    test_SetRoute(r, 0, 7, 0, -0x100);
    r->entryCount = 1;
    routed = snd_VoiceGetCcRoute0_58C625(v); /* zero-extended u16 */
    assert_int_equal(routed, 0xE000);
    /* acc 0 + (-0x2000) as unsigned > 0x3FFF -> 0x3FFF. */
    test_SetRoute(r, 0, 7, 0, 0);
    test_SetRoute(r, 1, 7, 1, -0x100);
    r->entryCount = 2;
    assert_int_equal(snd_VoiceGetCcRoute0_58C625(v), 0x3FFF);
}

static void test_snd_cc_bipolar_routes_are_combined(void **state)
{
    snd_Voice *v = test_ControllerVoice();
    snd_VoiceCcRoutingRecord *r = &v->ccRoutes[3];

    (void)state;
    v->lfo0.output = 0x800; /* source 0xA0: 2 * lfo0 = 0x1000 */
    v->lfo1.output = 0x800;
    /* op 0: c = 0x1000 -> acc 0x3000; op 3 / 0xFF keep c. */
    test_SetRoute(r, 0, 0xA0, 0, 0x100);
    test_SetRoute(r, 1, 0xA1, 3, 0x100);
    test_SetRoute(r, 2, 0xA1, 0x80, 0x100);
    r->entryCount = 3;
    assert_int_equal(snd_VoiceGetCcRoute2_58C65D(v), 0x3000);
    /* op 1: 0x1000 + 0x1000 clamps to 0x1FFF -> 0x3FFF. */
    test_SetRoute(r, 1, 0xA1, 1, 0x100);
    r->entryCount = 2;
    assert_int_equal(snd_VoiceGetCcRoute2_58C65D(v), 0x3FFF);
    /* op 2, shifted right by 13, signed: 0x1000 * 0x1000 >> 13 = 0x800 -> 0x2800. */
    test_SetRoute(r, 1, 0xA1, 2, 0x100);
    assert_int_equal(snd_VoiceGetCcRoute2_58C65D(v), 0x2800);
    /* First entry op 3: c = 0 - 0x2000 unchanged -> 0. */
    test_SetRoute(r, 0, 0xA0, 3, 0x100);
    r->entryCount = 1;
    assert_int_equal(snd_VoiceGetCcRoute2_58C65D(v), 0);
    /* Negative LFO, clamp to -0x2000. */
    v->lfo0.output = -0x1800;
    test_SetRoute(r, 0, 0xA0, 0, 0x100);
    assert_int_equal(snd_VoiceGetCcRoute2_58C65D(v), 0);
}

/* 3D sources */

static void test_snd_3d_unlink_source_clears_high_flags(void **state)
{
    static snd_3dSource a, b, c;

    (void)state;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&c, 0, sizeof(c));
    a.next = &b;
    b.prev = &a;
    b.next = &c;
    c.prev = &b;
    a.voiceId = b.voiceId = c.voiceId = -1;
    b.flags = 0x12355678u;
    a.flags = 0x00010001u;
    snd_3dSrcList_7DF124 = &a;
    /* The neighbours are linked; flags &= 0xFFFF. */
    assert_int_equal(snd_IsSourceActive_58A6B8(&b), 1);
    assert_int_equal(snd_StopSource_58ADA8(&b), 1);
    assert_int_equal(b.flags, 0x5678u);
    assert_ptr_equal(a.next, &c);
    assert_ptr_equal(c.prev, &a);
    assert_int_equal(snd_IsSourceActive_58A6B8(&b), 0);
    assert_int_equal(snd_GetVoiceId_58AE40(&b), -1);
    /* Head removal updates snd_3dSrcList_7DF124. */
    snd_UnlinkSource_58ADD6(&a);
    assert_ptr_equal(snd_3dSrcList_7DF124, &c);
    assert_int_equal(a.flags, 1u);
    snd_UnlinkSource_58ADD6(&c);
    assert_null(snd_3dSrcList_7DF124);
}

static void test_snd_3d_clamp_pitch14_compares_all_bits(void **state)
{
    (void)state;
    /* The limit compares all 32 bits, unsigned. */
    assert_int_equal(snd_ClampPitch14_58AD37(0), 0);
    assert_int_equal(snd_ClampPitch14_58AD37(0x2000), 0x2000);
    assert_int_equal(snd_ClampPitch14_58AD37(0x3FFF), 0x3FFF);
    assert_int_equal(snd_ClampPitch14_58AD37(0x4000), 0x3FFF);
    assert_int_equal(snd_ClampPitch14_58AD37(0x10005), 0x3FFF); /* not truncated to 5 */
    assert_int_equal(snd_ClampPitch14_58AD37((unsigned int)-1), 0x3FFF);
    assert_int_equal(snd_ClampPitch14_58AD37((unsigned int)(int)(-0.5f * 8192.0f)), 0x3FFF);
}

/* Tempo */

/* The length of a mix buffer in song ticks, as a 16.16 number: t = tempo * 0x600 / 0xF0 ticks a second, times
 * r = (buffer frames << 16) / frequency, times the speed (0x100 = 1.0) >> 8. All steps keep 32 bits. The cases below
 * give these values. */
static void run_tempo(unsigned int tempo, int tpb, int freq, uint16_t speed, unsigned int lo, unsigned int hi,
                      unsigned int half)
{
    static snd_SongPage page;
    snd_SongPage *savedPage = snd_ActivePageBase_7CCBC0;
    int savedTpb = snd_TicksPerBuffer_7CCBCC;
    int savedFreq = snd_MixFrequency_7DE90C;

    memset(&page, 0, sizeof(page));
    page.currentTempo = tempo;
    page.speed = speed;
    snd_ActivePageBase_7CCBC0 = &page;
    snd_TicksPerBuffer_7CCBCC = tpb;
    snd_MixFrequency_7DE90C = freq;
    snd_SeqRecomputeTempoDelta_5967B2();
    snd_ActivePageBase_7CCBC0 = savedPage;
    snd_TicksPerBuffer_7CCBCC = savedTpb;
    snd_MixFrequency_7DE90C = savedFreq;
    assert_int_equal(page.tempoDeltaLo, lo);
    assert_int_equal(page.tempoDeltaHi, hi);
    assert_int_equal(page.tempoDeltaHalf, half);
}

static void test_snd_seq_tempo_delta_wraps_at_32_bits(void **state)
{
    (void)state;
    /* 120 BPM: t 768, r 41943040/32000 = 1310, d = 1006080 = 15:23040. */
    run_tempo(120, 640, 32000, 0x100, 23040, 15, 7);
    /* 150 BPM, half speed: t 960, d = 1257600 * 128 >> 8 = 628800 = 9:38976. */
    run_tempo(150, 640, 32000, 0x80, 38976, 9, 4);
    /* 22050 Hz: tpb 432, r = 28311552/22050 = 1283, d = 640 * 1283 = 821120. */
    run_tempo(100, 432, 22050, 0x100, 34688, 12, 6);
    /* d * 0xFFFF wraps: 1676800 * 65535 mod 2^32 = 2514905600, >> 8 = 9823850. */
    run_tempo(200, 640, 32000, 0xFFFF, 58986, 149, 74);
    /* 44100 Hz: tpb 880, t 620, r 1307, d = 810340 * 0x1C0 >> 8 = 1418095. */
    run_tempo(97, 880, 44100, 0x1C0, 41839, 21, 10);
}

/* Mixer */

static uint32_t test_FloatBits(float f)
{
    uint32_t u;

    memcpy(&u, &f, 4);

    return u;
}

static void test_snd_mix_gain_table_is_contiguous(void **state)
{
    (void)state;
    /* One table: vol[128], pan[3], 32767.0f, 0x00010001. */
    assert_int_equal(sizeof(snd_MixGainTablesMmx_64135C) / sizeof(float), 133);
    assert_ptr_equal(snd_PanCurveMmx_64155C, &snd_MixGainTablesMmx_64135C[128]);
    assert_int_equal(test_FloatBits(snd_MixGainTablesMmx_64135C[0]), 0);
    assert_int_equal(test_FloatBits(snd_MixGainTablesMmx_64135C[127]), 0x3F800000u);
    assert_int_equal(test_FloatBits(snd_MixGainTablesMmx_64135C[128]), 0);
    assert_int_equal(test_FloatBits(snd_MixGainTablesMmx_64135C[129]), test_FloatBits(0.7079f));
    assert_int_equal(test_FloatBits(snd_MixGainTablesMmx_64135C[130]), 0x3F800000u);
    assert_int_equal(test_FloatBits(snd_GainToI16Scale_641568), test_FloatBits(32767.0f));
    assert_int_equal(test_FloatBits(snd_MixGainTablesMmx_64135C[132]), 0x00010001u);
}

/* Expected float bit patterns from the formulas with every operation rounded to 24 bits, the
 * precision of the mix thread. */
static void run_gains(int vol, int pan, int aux1, int aux2, uint32_t l, uint32_t r, uint32_t a, uint32_t b)
{
    float outL, outR, outA, outB;

    snd_ComputeMmxMixGains_59A748(&outL, &outR, &outA, &outB, vol, pan, aux1, aux2);
    assert_int_equal(test_FloatBits(outL), l);
    assert_int_equal(test_FloatBits(outR), r);
    assert_int_equal(test_FloatBits(outA), a);
    assert_int_equal(test_FloatBits(outB), b);
}

static void test_snd_mix_gains_are_rounded_after_every_operation(void **state)
{
    (void)state;
    /* Inputs whose results differ from a double-precision evaluation in all four outputs. */
    run_gains(0x2692EF, 0x68A092, 0x4D32B5, 0x4B06AD, 0x3C238F19u, 0x3D139BDAu, 0x3D231BA1u, 0x3E5B6181u);
    run_gains(0x0412E3, 0x1E610B, 0x5ECA9E, 0x4C06E3, 0x396ABF9Du, 0x38B821A7u, 0x39E6F4ADu, 0x3E61D942u);
    /* Surround pan 0x800000: L = dry * 0.7079, R = dry * -0.7079. */
    run_gains(0x7F0000, 0x800000, 0x200000, 0x0C551A, 0x3F19ED81u, 0xBF19ED81u, 0x3E80498Fu, 0x3BA38147u);
    /* Pan 0x900000 indexes past the pan curve into 32767.0f (contiguous table). */
    run_gains(0x7F0000, 0x900000, 0, 0, 0x3E876119u, 0x45FED8DFu, 0, 0);
    /* vol / aux2 clamp signed to 0x7F0000. */
    run_gains(0x8F0000, 0, 0x3FFFFF, 0x8F0000, 0x3F3193A0u, 0, 0x3F00498Cu, 0x3F3538EFu);
}

/* gains * 32767.0f, stored as 16-bit integers (round to nearest even, 0x8000
 * when out of range) in order B, R, A, L; SetTargetVolumes(ch, R, L, A, B). */
static void run_set_volume(int vol, int pan, int aux1, int aux2, int16_t b, int16_t r, int16_t a, int16_t l)
{
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[2];

    memset(ch, 0, sizeof(*ch));
    snd_ChannelSetVolume_59A66C(2, vol, pan, aux1, aux2);
    assert_int_equal(ch->targetVolAuxB, b);
    assert_int_equal(ch->targetVolR, r);
    assert_int_equal(ch->targetVolAuxA, a);
    assert_int_equal(ch->targetVolL, l);
}

static void test_snd_mix_set_volume_rounds_to_even(void **state)
{
    (void)state;
    /* AuxB * 32767 = 52.5 exactly -> 52 (even); L 22728.9 -> 22729. */
    run_set_volume(0x7F0000, 0x400000, 0, 0x070CF2, 52, 23090, 0, 22729);
    /* AuxB 163.5 -> 164 (even); R negative. */
    run_set_volume(0x7F0000, 0x800000, 0x200000, 0x0C551A, 164, -19702, 8210, 19702);
    run_set_volume(0x3A1234, 0x2C0000, 0x100000, 0x123456, 361, 2556, 713, 4174);
    /* R = 8155.1 * 32767 is out of range -> 0x8000, the result of the x87 for such values. */
    run_set_volume(0x7F0000, 0x900000, 0, 0, 0, -32768, 0, 8664);
    /* 0.7079f * 32767 = 23195.76 -> 23196 (truncation would give 23195). */
    run_set_volume(0x123456, 0x7F0000, 0x7F0000, 0x7F0000, 23196, 0, 359, 0);
}

/* Second implementation of the mix kernel, step by step with the results of the MMX instructions: 4-tap resampler
 * (pmaddwd), saturated pairs (packssdw), 32.32 phase, gain lanes 0, 1, 1, 2. */
typedef struct ref_ch
{
    int16_t tv[4];
    int32_t adsrCurrent;
    int rampReset;
    int32_t rampVol[4];
    int32_t loopLength, loopStart;
    uint32_t end;
    int gate;
    int32_t pos;
    uint32_t frac;
    int32_t pitch;
    int active;
    int16_t lastOut[4][4];
} ref_ch;

static int16_t test_Saturate16(int64_t x)
{
    return (int16_t)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
}

static void test_ReferenceMix(ref_ch *ch, const int16_t *data, int16_t *bus[4], int n)
{
    int32_t tgt[4];
    uint32_t lane[4][4];
    uint32_t stepv[4];
    int32_t wend, wtgt;
    uint32_t stepInt, stepFrac, frac;
    int32_t pos;
    int still = 1;
    int b, j, k, blk, posOut = 0;

    for (b = 0; b < 4; ++b)
    {
        tgt[b] = (int32_t)((uint32_t)(int32_t)ch->tv[b] * (uint32_t)ch->adsrCurrent);
    }

    if (ch->rampReset)
    {
        memcpy(ch->rampVol, tgt, sizeof(tgt));
    }

    for (b = 0; b < 4; ++b)
    {
        int32_t d = (int32_t)((uint32_t)tgt[b] - (uint32_t)ch->rampVol[b]) / n;
        uint32_t cur = (uint32_t)ch->rampVol[b];
        for (k = 0; k < 4; ++k)
        {
            lane[b][k] = cur;
            cur += (uint32_t)d;
        }
        stepv[b] = (uint32_t)d << 2;
    }

    memcpy(ch->rampVol, tgt, sizeof(tgt));

    if (ch->loopLength && (ch->gate || ch->end <= (uint32_t)(ch->loopStart + ch->loopLength)))
    {
        wend = ch->loopStart + ch->loopLength;
        wtgt = ch->loopStart;
    }
    else
    {
        wend = (int32_t)(ch->end + 8);
        wtgt = (int32_t)ch->end;
        if ((uint32_t)(ch->pos + n) >= ch->end)
        {
            still = 0;
        }
    }

    stepInt = (uint32_t)ch->pitch >> 16;
    stepFrac = (uint32_t)ch->pitch << 16;
    frac = ch->frac;
    pos = ch->pos;

    for (blk = 0; blk < (int)((unsigned int)n >> 2); ++blk)
    {
        int32_t pairs[4][2];
        int16_t w0[4], w1[4], smp[4];
        for (k = 0; k < 4; ++k)
        {
            const int16_t *taps = &snd_PitchCoefQ15_641574[(frac >> 26) * 4];
            const int16_t *s = &data[pos];
            int32_t m0 = (int32_t)((uint32_t)(s[0] * taps[0]) + (uint32_t)(s[1] * taps[1]));
            int32_t m1 = (int32_t)((uint32_t)(s[2] * taps[2]) + (uint32_t)(s[3] * taps[3]));
            uint64_t t = (uint64_t)frac + stepFrac;
            frac = (uint32_t)t;
            pos = (int32_t)((uint32_t)pos + stepInt + (uint32_t)(t >> 32));
            if ((int32_t)((uint32_t)pos - (uint32_t)wend) >= 0)
            {
                pos = (int32_t)((uint32_t)pos - (uint32_t)wend + (uint32_t)wtgt);
            }
            pairs[k][0] = m0 >> 15;
            pairs[k][1] = m1 >> 15;
        }
        /* packssdw + pmaddwd {1,1,1,1} + packssdw. */
        w0[0] = test_Saturate16(pairs[0][0]);
        w0[1] = test_Saturate16(pairs[0][1]);
        w0[2] = test_Saturate16(pairs[1][0]);
        w0[3] = test_Saturate16(pairs[1][1]);
        w1[0] = test_Saturate16(pairs[2][0]);
        w1[1] = test_Saturate16(pairs[2][1]);
        w1[2] = test_Saturate16(pairs[3][0]);
        w1[3] = test_Saturate16(pairs[3][1]);
        smp[0] = test_Saturate16((int32_t)w0[0] + w0[1]);
        smp[1] = test_Saturate16((int32_t)w0[2] + w0[3]);
        smp[2] = test_Saturate16((int32_t)w1[0] + w1[1]);
        smp[3] = test_Saturate16((int32_t)w1[2] + w1[3]);
        for (b = 0; b < 4; ++b)
        {
            static const int laneOf[4] = {0, 1, 1, 2};
            int16_t g[4];
            for (j = 0; j < 4; ++j)
            {
                g[j] = test_Saturate16((int32_t)lane[b][laneOf[j]] >> 16);
            }
            for (k = 0; k < 3; ++k)
            {
                lane[b][k] += stepv[b]; /* the lane that no gain uses stays */
            }
            for (j = 0; j < 4; ++j)
            {
                int16_t c = test_Saturate16(((int32_t)smp[j] * g[j]) >> 15);
                ch->lastOut[b][j] = c;
                bus[b][posOut + j] = test_Saturate16((int32_t)bus[b][posOut + j] + c);
            }
        }
        posOut += 4;
    }

    ch->pos = pos;
    ch->frac = frac;
    ch->rampReset = 0;
    ch->active = still;
}

static uint32_t test_RandomState = 0x9E3779B9u;

static uint32_t test_Random(void)
{
    test_RandomState ^= test_RandomState << 13;
    test_RandomState ^= test_RandomState >> 17;
    test_RandomState ^= test_RandomState << 5;

    return test_RandomState;
}

static int32_t test_RandomInRange(int32_t lo, int32_t hiExcl)
{
    return lo + (int32_t)(test_Random() % (uint32_t)(hiExcl - lo));
}

static void test_snd_mix_mmx_kernel_matches_the_reference(void **state)
{
    static int16_t data[4000];
    static int16_t busP[4][880], busR[4][880];
    static const int sizes[4] = {16, 32, 640, 880};
    int trial, i, b;
    int mismatches = 0;

    (void)state;

    for (trial = 0; trial < 300; ++trial)
    {
        snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[0];
        ref_ch rc;
        int n = sizes[test_Random() & 3];
        int loop = (int)(test_Random() & 1);
        int16_t *bp[4], *br[4];
        for (i = 0; i < 4000; ++i)
        {
            data[i] = (int16_t)test_RandomInRange(-32768, 32768);
        }
        memset(&rc, 0, sizeof(rc));
        for (b = 0; b < 4; ++b)
        {
            rc.tv[b] = (int16_t)test_RandomInRange(-32768, 32768);
            rc.rampVol[b] = (int32_t)test_Random();
        }
        switch (test_Random() % 3)
        {
            case 0:
                rc.adsrCurrent = 0x10000;
                break;
            case 1:
                rc.adsrCurrent = test_RandomInRange(0, 0x10001);
                break;
            default:
                rc.adsrCurrent = test_RandomInRange(0, 0x40000);
                break;
        }
        rc.rampReset = (int)(test_Random() & 1);
        rc.end = (uint32_t)test_RandomInRange(200, 3000);
        rc.loopStart = test_RandomInRange(0, (int32_t)rc.end - 50);
        rc.loopLength = loop ? (int32_t)rc.end - rc.loopStart : 0;
        rc.gate = (int)(test_Random() & 1);
        rc.pos = test_RandomInRange(0, (int32_t)rc.end);
        rc.frac = test_Random();
        rc.pitch = (test_Random() & 1) ? 0x10000 : test_RandomInRange(1, 0x40001);
        for (b = 0; b < 4; ++b)
        {
            for (i = 0; i < n; ++i)
            {
                busP[b][i] = busR[b][i] = (int16_t)test_RandomInRange(-32768, 32768);
            }
            bp[b] = busP[b];
            br[b] = busR[b];
        }
        /* Channel set up like a sustained voice (envelope step leaves adsrCurrent). */
        memset(ch, 0, sizeof(*ch));
        ch->active = 1;
        ch->adsrState = 2;
        ch->adsrReleaseTime = 0xFFFF;
        ch->targetVolR = rc.tv[0];
        ch->targetVolL = rc.tv[1];
        ch->targetVolAuxA = rc.tv[2];
        ch->targetVolAuxB = rc.tv[3];
        ch->adsrCurrent = rc.adsrCurrent;
        ch->rampReset = (uint8_t)rc.rampReset;
        memcpy(ch->rampVol, rc.rampVol, sizeof(rc.rampVol));
        ch->loopLength = rc.loopLength;
        ch->loopStartSample = rc.loopStart;
        ch->endSample = rc.end;
        ch->adsrGate = (uint8_t)rc.gate;
        ch->startSample = rc.pos;
        ch->playCursor = rc.frac;
        ch->pitchRatio = rc.pitch;
        ch->dataBase = (int32_t)(intptr_t)data;

        snd_MmxMixChannel(0, bp[0], bp[1], bp[2], bp[3], n);
        test_ReferenceMix(&rc, data, br, n);

        if (memcmp(busP, busR, sizeof(busP)) != 0 || ch->startSample != rc.pos || ch->playCursor != rc.frac ||
            ch->active != rc.active || ch->rampReset != 0 || memcmp(ch->rampVol, rc.rampVol, sizeof(rc.rampVol)) != 0 ||
            memcmp(ch->lastOut, rc.lastOut, sizeof(rc.lastOut)) != 0)
        {
            if (mismatches < 3)
            {
                print_error("kernel mismatch trial %d n=%d\n", trial, n);
            }
            ++mismatches;
        }
    }

    memset(&snd_MmxChannels_7BFA20[0], 0, sizeof(snd_MmxChannels_7BFA20[0]));
    assert_int_equal(mismatches, 0);
}

static void test_snd_mix_mmx_kernel_uses_the_gain_lanes_of_mmx(void **state)
{
    static int16_t data[64];
    int16_t bus[4][4];
    int16_t *bp[4];
    snd_MmxChannelState *ch = &snd_MmxChannels_7BFA20[0];
    int i;

    (void)state;

    /* Constant input 0x4000 at unity pitch through tap set 0 (frac 0):
     * (3129 + 26285 + 3398 - 33) * 0x4000 >> 15 split in pairs -> 16389. */
    for (i = 0; i < 64; ++i)
    {
        data[i] = 0x4000;
    }

    memset(bus, 0, sizeof(bus));

    for (i = 0; i < 4; ++i)
    {
        bp[i] = bus[i];
    }

    memset(ch, 0, sizeof(*ch));
    ch->active = 1;
    ch->adsrState = 2;
    ch->adsrGate = 1;
    ch->adsrCurrent = 0x10000;
    ch->targetVolR = 0x4000; /* target 0x40000000 */
    ch->rampVol[0] = 0;      /* ramp 0 -> 0x40000000 over 4 samples */
    ch->endSample = 1000;
    ch->pitchRatio = 0x10000;
    ch->dataBase = (int32_t)(intptr_t)data;
    snd_MmxMixChannel(0, bp[0], bp[1], bp[2], bp[3], 4);
    /* step d = 0x10000000; lanes 0, d, d, 2d -> gains 0, 0x1000, 0x1000, 0x2000
     * (a per-sample ramp would be 0, 0x1000, 0x2000, 0x3000). */
    assert_int_equal(bus[0][0], 0);
    assert_int_equal(bus[0][1], (16389 * 0x1000) >> 15);
    assert_int_equal(bus[0][2], (16389 * 0x1000) >> 15);
    assert_int_equal(bus[0][3], (16389 * 0x2000) >> 15);
    assert_int_equal(ch->lastOut[0][3], (16389 * 0x2000) >> 15);
    memset(ch, 0, sizeof(*ch));
}

/* Stream */

static void test_snd_stream_mix_callback_adds_both_regions(void **state)
{
    snd_StreamSlot *slot = &snd_StreamSlots_6E1BA8[2];
    uint8_t saved = snd_StreamCodecInitialized_702AED;

    (void)state;
    slot->codecStage = 0; /* codec_StreamLockChunk returns at once */
    slot->playbackPos = 100;
    snd_StreamCodecInitialized_702AED = 1;
    /* playbackPos += n1 + n2; the result is 0. */
    assert_int_equal(snd_StreamMixCallback_59D91C(NULL, 30, NULL, 12, 2), 0);
    assert_int_equal(slot->playbackPos, 142u);
    snd_StreamCodecInitialized_702AED = 0;
    assert_int_equal(snd_StreamMixCallback_59D91C(NULL, 30, NULL, 12, 2), 0);
    assert_int_equal(slot->playbackPos, 142u);
    snd_StreamCodecInitialized_702AED = saved;
}

static float run_position(uint32_t pos, uint32_t rate, uint8_t slotState, float *dur)
{
    snd_StreamSlot *slot = &snd_StreamSlots_6E1BA8[3];

    slot->state = slotState;
    slot->streamHandle = (void *)(intptr_t)0x1234;
    slot->playbackPos = pos;
    slot->sampleRate = rate;
    slot->durationSec = 2.5f;

    return snd_StreamGetPosition_59D9A3((void *)(intptr_t)0x1234, dur);
}

static void test_snd_stream_get_position_seconds(void **state)
{
    uint8_t saved = snd_StreamCodecInitialized_702AED;
    float dur = 0.0f;
    float p;

    (void)state;
    snd_StreamCodecInitialized_702AED = 1;
    /* The position is unsigned, the rate signed. */
    p = run_position(44100, 44100, 2, &dur);
    assert_int_equal(test_FloatBits(p), test_FloatBits(1.0f));
    assert_int_equal(test_FloatBits(dur), test_FloatBits(2.5f));
    p = run_position(0x80000000u, 22050, 2, &dur);
    assert_int_equal(test_FloatBits(p), test_FloatBits((float)(2147483648.0 / 22050.0)));
    p = run_position(12345, 32000, 2, &dur);
    assert_int_equal(test_FloatBits(p), test_FloatBits((float)(12345.0 / 32000.0)));
    /* Signed divisor: rate 0xFFFFFFFF counts as -1. */
    p = run_position(10, 0xFFFFFFFFu, 2, &dur);
    assert_int_equal(test_FloatBits(p), test_FloatBits(-10.0f));
    /* state != 2 -> 0, duration still written. */
    dur = 0.0f;
    p = run_position(500, 44100, 1, &dur);
    assert_int_equal(test_FloatBits(p), 0);
    assert_int_equal(test_FloatBits(dur), test_FloatBits(2.5f));
    /* Invalid handle -1 -> 0. */
    assert_int_equal(test_FloatBits(snd_StreamGetPosition_59D9A3((void *)(intptr_t)-1, &dur)), 0);
    snd_StreamSlots_6E1BA8[3].state = 0;
    snd_StreamCodecInitialized_702AED = saved;
}

int main(void)
{
    const struct CMUnitTest snd_modules_tests[] = {
        cmocka_unit_test_setup_teardown(test_snd_vm_split_rnd_compares_low_byte, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_split_rnd_skipped_without_keygroup, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_random_note_masks_both_draws, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_random_note_swaps_reversed_range, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_wait_ticks_random_masks_draw, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_wait_in_ticks_follows_the_tempo, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_loop_random_masks_draw, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_add_age_count_is_unsigned_shift, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_fade_pan_slope_is_unsigned, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_scale_volume_is_unsigned, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_start_sample_fills_the_channel, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_vm_start_sample_unknown_id_continues, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_pick_victim_blocked_returns_minus_one, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_pick_victim_takes_the_lowest_priority_then_age, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_pick_victim_keeps_the_class_limit, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_pick_victim_keeps_the_object_limit, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_restart_channel_to_note_reads_the_variant_past_the_voices,
                                        test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_restart_channel_to_note_skips_an_ended_voice, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_restart_channel_to_note_ends_the_chain, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_registry_keymaps_are_sorted_unsigned, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_registry_effect_duplicate_overwrites, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_registry_samples_with_high_ids_are_found, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_registry_macros_are_found_in_their_buckets, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_bsearch_finds_every_element, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_cc_unipolar_routes_are_combined, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_cc_unipolar_negative_weight_wraps, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_cc_bipolar_routes_are_combined, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_3d_unlink_source_clears_high_flags, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_3d_clamp_pitch14_compares_all_bits, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_seq_tempo_delta_wraps_at_32_bits, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_mix_gain_table_is_contiguous, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_mix_gains_are_rounded_after_every_operation, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_mix_set_volume_rounds_to_even, test_StartLibrary, test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_mix_mmx_kernel_matches_the_reference, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_mix_mmx_kernel_uses_the_gain_lanes_of_mmx, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_stream_mix_callback_adds_both_regions, test_StartLibrary,
                                        test_StopLibrary),
        cmocka_unit_test_setup_teardown(test_snd_stream_get_position_seconds, test_StartLibrary, test_StopLibrary),
    };

    return cmocka_run_group_tests(snd_modules_tests, NULL, NULL);
}
