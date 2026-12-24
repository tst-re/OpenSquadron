/**
 * @file test_snd_codec.c
 * @brief Unit tests of the speech codec: decoder steps with known answers, frame parsers and the stream slot.
 *
 * The known answers come from an independent calculation of the formulas in docs/formats/speech.md. The two frame
 * parsers (bit stream and packed frame) are checked against each other.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <string.h>

#include "snd/snd_codec.h"

static snd_StreamSlot *test_NewSlot(void)
{
    snd_StreamSlot *s = (snd_StreamSlot *)calloc(1, sizeof(snd_StreamSlot));

    assert_non_null(s);

    return s;
}

/* Helpers: memory, byte order */

static void test_codec_bswap32_reverses_the_bytes(void **state)
{
    (void)state;
    assert_true(codec_bswap32_5BC9C3(0x11223344u) == 0x44332211u);
    assert_true(codec_BitstreamReadDword_5BEF4B(0x11223344u) == 0x44332211u);
    assert_true(codec_bswap32_5BC9C3(0u) == 0u);
    assert_true(codec_BitstreamReadDword_5BEF4B(0x000000FFu) == 0xFF000000u);
}

static void test_codec_memcpy_copies_forwards_byte_by_byte(void **state)
{
    uint8_t buf[8] = {'A', 'B', 'C', 'D', 'E', 0, 0, 0};

    (void)state;
    codec_memcpy_5BC440(buf + 1, buf, 4);
    /* a forward byte copy smears the first byte, it is not a memmove */
    assert_memory_equal(buf, "AAAAA", 5);
}

static void test_codec_memcpy_of_zero_bytes_does_nothing(void **state)
{
    uint8_t src[2] = {1, 2}, dst[2] = {9, 9};

    (void)state;
    codec_memcpy_5BC440(dst, src, 0);
    assert_true(dst[0] == 9 && dst[1] == 9);
}

static void test_codec_memset_and_silence_fill_write_every_byte(void **state)
{
    uint8_t buf[6];

    (void)state;
    memset(buf, 0x55, sizeof(buf));
    codec_memset_5BC48D(buf, 0xAB, 4);
    assert_true(buf[0] == 0xAB && buf[3] == 0xAB && buf[4] == 0x55);
    codec_FrameSilenceFill_5BEF13(buf, 5);
    assert_true(buf[0] == 0 && buf[4] == 0 && buf[5] == 0x55);
}

/* Stream slot glue */

static void test_codec_slot_layout_is_16872_bytes(void **state)
{
    (void)state;
    assert_int_equal((int)sizeof(snd_StreamSlot), 16872);
    assert_int_equal((int)offsetof(snd_StreamSlot, codecStage), 16829);
}

static void test_codec_slot_init_with_buffers_starts_the_preroll(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    static uint8_t enc[16];
    static int32_t ring[8];

    (void)state;
    memset(s, 0xCC, sizeof(*s));
    codec_StreamSlotInit_5BC4C9(s, enc, ring, 640);
    assert_int_equal(s->codecStage, 1);
    assert_int_equal(s->pitchLagCache, 40);
    assert_int_equal(s->framesPerCall, 2);
    assert_ptr_equal(s->encodedInputBuffer, enc);
    assert_ptr_equal(s->outputPcmRing, ring);
    assert_int_equal((int)s->outputPcmRingSize, 640);
    assert_int_equal(s->adaptiveCodebook[0], 0); /* the first 0x190 bytes are cleared */
    assert_int_equal(s->adaptiveCodebook[159], 0);
    assert_int_equal(s->silenceRunCounter, 0);
    assert_int_equal((int)s->inputReadPos, 0);
    assert_int_equal((int)s->bitstreamCursor, 0);
    assert_int_equal(s->dataReadyFlag, 0);
    assert_int_equal((unsigned char)s->inputStaging[0], 0xCC); /* the ring itself is left alone */
    free(s);
}

static void test_codec_slot_init_without_buffers_is_idle(void **state)
{
    snd_StreamSlot *s = test_NewSlot();

    (void)state;
    memset(s, 0xCC, sizeof(*s));
    codec_StreamSlotInit_5BC4C9(s, NULL, NULL, 0);
    assert_int_equal(s->codecStage, 0);
    assert_null(s->encodedInputBuffer);
    assert_int_equal((int)s->outputPcmRingSize, 0);
    free(s);
}

static void test_codec_signal_playing_only_moves_stage_2_to_3(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    int stage;

    (void)state;

    for (stage = 0; stage < 5; ++stage)
    {
        s->codecStage = (uint8_t)stage;
        codec_StreamSignalPlaying_5BCAC8(s);
        assert_int_equal(s->codecStage, stage == 2 ? 3 : stage);
    }

    free(s);
}

static void test_codec_signal_end_of_stream_forces_stage_4(void **state)
{
    snd_StreamSlot *s = test_NewSlot();

    (void)state;
    s->codecStage = 1;
    codec_StreamSignalEndOfStream_5BCAEC(s);
    assert_int_equal(s->codecStage, 4);
    free(s);
}

static void test_codec_lock_chunk_does_nothing_outside_stage_3(void **state)
{
    snd_StreamSlot *s = test_NewSlot();

    (void)state;
    s->codecStage = 2;
    s->outputWritePos = 500;
    s->outputBufferLimit = 100;
    assert_int_equal((int)codec_StreamLockChunk_5BCA11(s, 50), 0);
    assert_int_equal((int)s->flushAnchor, 0);
    assert_int_equal((int)s->outputBufferLimit, 100);
    free(s);
}

static void test_codec_lock_chunk_advances_the_flush_anchor_by_at_most_the_data(void **state)
{
    snd_StreamSlot *s = test_NewSlot();

    (void)state;
    s->codecStage = 3;
    s->outputWritePos = 300;
    s->flushAnchor = 100;
    assert_int_equal((int)codec_StreamLockChunk_5BCA11(s, 50), 50);
    assert_int_equal((int)s->flushAnchor, 150);
    assert_int_equal((int)codec_StreamLockChunk_5BCA11(s, 1000), 150); /* only 150 are left */
    assert_int_equal((int)s->flushAnchor, 300);
    assert_int_equal(s->codecStage, 3); /* limit was 0: no drain yet */
    free(s);
}

static void test_codec_lock_chunk_drains_to_stage_4_when_the_limit_runs_out(void **state)
{
    snd_StreamSlot *s = test_NewSlot();

    (void)state;
    s->codecStage = 3;
    s->outputWritePos = 1000;
    s->outputBufferLimit = 120;
    (void)codec_StreamLockChunk_5BCA11(s, 100);
    assert_int_equal((int)s->outputBufferLimit, 20);
    assert_int_equal(s->codecStage, 3);
    (void)codec_StreamLockChunk_5BCA11(s, 100);
    assert_int_equal((int)s->outputBufferLimit, 0);
    assert_int_equal(s->codecStage, 4);
    free(s);
}

/* Decoder kernel, known answers */

static void test_codec_pitch_gain_table_is_q15(void **state)
{
    (void)state;
    assert_int_equal(codec_PitchGainTable_645A00[0], 3277);
    assert_int_equal(codec_PitchGainTable_645A00[1], 11469);
    assert_int_equal(codec_PitchGainTable_645A00[2], 21299);
    assert_int_equal(codec_PitchGainTable_645A00[3], 32767);
}

static void test_codec_pitch_synthesis_shifts_the_history_and_adds_the_excitation(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    int16_t alg[40];
    int k;

    (void)state;

    for (k = 0; k < 160; ++k)
    {
        s->adaptiveCodebook[k] = (int16_t)k;
    }

    for (k = 0; k < 40; ++k)
    {
        alg[k] = (int16_t)(3 * k);
    }

    codec_PitchSynthesis_5BD108(s, 40, 3, alg);
    assert_int_equal(s->adaptiveCodebook[0], 40); /* shifted left by 40 */
    assert_int_equal(s->adaptiveCodebook[119], 159);
    assert_int_equal(s->adaptiveCodebook[120], 120); /* ((120 * 32767 + 0x4000) >> 15) + 0 */
    assert_int_equal(s->adaptiveCodebook[121], 124);
    assert_int_equal(s->adaptiveCodebook[122], 128);
    assert_int_equal(s->adaptiveCodebook[130], 160);
    assert_int_equal(s->adaptiveCodebook[159], 276);
    assert_int_equal(s->pitchLagCache, 40);
    free(s);
}

static void test_codec_pitch_synthesis_keeps_the_cached_lag_for_an_out_of_range_lag(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    int16_t alg[40];
    int k;

    (void)state;
    memset(alg, 0, sizeof(alg));
    codec_PitchSynthesis_5BD108(s, 60, 0, alg);
    assert_int_equal(s->pitchLagCache, 60);
    codec_PitchSynthesis_5BD108(s, 7, 0, alg); /* below 40: cached lag stays */
    assert_int_equal(s->pitchLagCache, 60);
    codec_PitchSynthesis_5BD108(s, 121, 0, alg); /* above 120: cached lag stays */
    assert_int_equal(s->pitchLagCache, 60);

    for (k = 0; k < 160; ++k)
    {
        s->adaptiveCodebook[k] = (int16_t)k;
    }

    codec_PitchSynthesis_5BD108(s, 60, 1, alg);     /* gain 11469 */
    assert_int_equal(s->adaptiveCodebook[120], 35); /* ((100 * 11469 + 0x4000) >> 15) */
    assert_int_equal(s->adaptiveCodebook[121], 35);
    assert_int_equal(s->adaptiveCodebook[122], 36);
    assert_int_equal(s->adaptiveCodebook[130], 39);
    assert_int_equal(s->adaptiveCodebook[159], 49);
    free(s);
}

static void test_codec_algebraic_excitation_scales_places_and_rewrites_the_input(void **state)
{
    int16_t ex[13], out[40];
    static const int16_t want7[13] = {-224, -160, -96, -32, 32, 96, 160, 224, -224, -160, -96, -32, 32};
    int k;

    (void)state;

    for (k = 0; k < 13; ++k)
    {
        ex[k] = (int16_t)(k % 8);
    }

    memset(out, 0x7F, sizeof(out));
    codec_BuildAlgebraicExcitation_5BD1F5(7, 2, ex, out);

    for (k = 0; k < 13; ++k)
    {
        assert_int_equal(ex[k], want7[k]); /* the input array is overwritten */
        assert_int_equal(out[3 * k + 2], want7[k]);
    }

    assert_int_equal(out[0], 0); /* all other positions are cleared */
    assert_int_equal(out[1], 0);
    assert_int_equal(out[3], 0);
    assert_int_equal(out[39], 0);
}

static void test_codec_algebraic_excitation_gain_words_select_the_level(void **state)
{
    int16_t ex[13], out[40];
    int k;

    (void)state;

    /* pulse gain word 0: exponent -4, mantissa 7 */
    for (k = 0; k < 13; ++k)
    {
        ex[k] = (int16_t)(k % 8);
    }

    codec_BuildAlgebraicExcitation_5BD1F5(0, 0, ex, out);
    assert_int_equal(ex[0], -28);
    assert_int_equal(ex[7], 28);
    assert_int_equal(out[0], -28);
    assert_int_equal(out[36], 4);

    /* pulse gain word 20: exponent (20 - 8) >> 3 = 1, mantissa 4 */
    for (k = 0; k < 13; ++k)
    {
        ex[k] = (int16_t)(k % 8);
    }

    codec_BuildAlgebraicExcitation_5BD1F5(20, 1, ex, out);
    assert_int_equal(ex[0], -728);
    assert_int_equal(ex[7], 728);
    assert_int_equal(out[1], -728);
}

static void test_codec_algebraic_excitation_word_63_has_no_rounding_term(void **state)
{
    int16_t ex[13], out[40];
    int k;

    (void)state;

    /* exponent 6: the right shift is 0 and the rounding shift count is -1, taken as 31 -> 0 */
    for (k = 0; k < 13; ++k)
    {
        ex[k] = (int16_t)(k % 8);
    }

    codec_BuildAlgebraicExcitation_5BD1F5(63, 3, ex, out);
    assert_int_equal(ex[0], -28671);
    assert_int_equal(ex[1], -20479);
    assert_int_equal(ex[7], 28671);
    assert_int_equal(out[3], -28671);
    assert_int_equal(out[39], 4096);
}

static void test_codec_lattice_filter_compands_the_coefficients_in_place(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    int16_t c[8] = {100, -100, 11058, 11059, 20069, 20070, 32767, -32768};
    int16_t in[2] = {0, 0}, out[2] = {1, 1};

    (void)state;
    codec_LpcLatticeFilter_5BCE13(s, c, 2, (int32_t)(intptr_t)in, (int32_t)(intptr_t)out);
    assert_int_equal(c[0], 200);
    assert_int_equal(c[1], -200);
    assert_int_equal(c[2], 22116);
    assert_int_equal(c[3], 22118);
    assert_int_equal(c[4], 31128);
    assert_int_equal(c[5], 31129);
    assert_int_equal(c[6], 32767);
    assert_int_equal(c[7], -32767);
    free(s);
}

static void test_codec_lattice_filter_known_answer(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    int16_t c[8] = {4000, -3000, 2000, 1000, 500, -250, 100, 50};
    int16_t in[6] = {1000, -500, 2000, 0, 300, -1200};
    int16_t out[6];
    static const int16_t want[6] = {1000, -686, 2293, -666, 820, -1729};
    static const int32_t wantState[9] = {-1729, 398, -186, 1834, -147, 413, 591, -131, 150};
    int k;

    (void)state;
    codec_LpcLatticeFilter_5BCE13(s, c, 6, (int32_t)(intptr_t)in, (int32_t)(intptr_t)out);

    for (k = 0; k < 6; ++k)
    {
        assert_int_equal(out[k], want[k]);
    }

    for (k = 0; k < 9; ++k)
    {
        assert_int_equal(s->lpcFilterState[k], wantState[k]);
    }

    free(s);
}

/* Frame parsers */

/* one parameter set used for the parser comparison */
static const int16_t test_FrameLsf[8] = {10, 20, 5, 6, 7, 8, 2, 3};
static const int16_t test_FrameLag[4] = {50, 100, 120, 41};
static const int16_t test_FrameGain[4] = {1, 2, 3, 0};
static const int16_t test_FramePhase[4] = {0, 1, 2, 3};
static const int16_t test_FramePulseGain[4] = {5, 20, 63, 8};

static int16_t test_FramePulse(int i)
{
    return (int16_t)((i * 3 + 1) & 7);
}

#define FRAME_FIELDS 76 /* 8 spectral indices + 4 sub-frames of 17 fields */

/* the fields of one coded frame in stream order: (value, bit count) */
static int test_FrameFields(int16_t *val, int *width)
{
    static const int lw[8] = {6, 6, 5, 5, 4, 4, 3, 3};
    int n = 0, i, j;

    for (i = 0; i < 8; ++i)
    {
        val[n] = test_FrameLsf[i];
        width[n++] = lw[i];
    }

    for (i = 0; i < 4; ++i)
    {
        val[n] = test_FrameLag[i];
        width[n++] = 7;
        val[n] = test_FrameGain[i];
        width[n++] = 2;
        val[n] = test_FramePhase[i];
        width[n++] = 2;
        val[n] = test_FramePulseGain[i];
        width[n++] = 6;
        for (j = 0; j < 13; ++j)
        {
            val[n] = test_FramePulse(i * 13 + j);
            width[n++] = 3;
        }
    }

    assert_int_equal(n, FRAME_FIELDS);

    return n;
}

/* bit stream reader layout: bits go in from the least significant end of each
 * big-endian dword; the dword is stored as 4 big-endian bytes */
static void test_PutStreamBits(uint8_t *ring, int *bitPos, uint32_t value, int width)
{
    int b;

    for (b = 0; b < width; ++b, ++*bitPos)
    {
        int word = *bitPos / 32, bit = *bitPos % 32;
        uint8_t *p = ring + 4 * word + (3 - bit / 8);
        if ((value >> b) & 1u)
        {
            *p = (uint8_t)(*p | (1u << (bit % 8)));
        }
    }
}

/* byte-aligned layout: most significant bit first, 4 unused bits at the start */
static void test_PutPackedBits(uint8_t *buf, int *bitPos, uint32_t value, int width)
{
    int b;

    for (b = width - 1; b >= 0; --b, ++*bitPos)
    {
        if ((value >> b) & 1u)
        {
            buf[*bitPos / 8] = (uint8_t)(buf[*bitPos / 8] | (0x80u >> (*bitPos % 8)));
        }
    }
}

static void test_codec_the_two_frame_parsers_give_the_same_samples(void **state)
{
    snd_StreamSlot *a = test_NewSlot(), *b = test_NewSlot();
    uint8_t packed[40];
    int16_t val[FRAME_FIELDS];
    int width[FRAME_FIELDS], n, i, pos;
    uint8_t outA[320], outB[320];

    (void)state;
    n = test_FrameFields(val, width);

    /* bit stream: header bit 0, run length 0 (7 bits) = one coded frame */
    memset(a->inputStaging, 0, sizeof(a->inputStaging));
    pos = 0;
    test_PutStreamBits((uint8_t *)a->inputStaging, &pos, 0, 1);
    test_PutStreamBits((uint8_t *)a->inputStaging, &pos, 0, 7);

    for (i = 0; i < n; ++i)
    {
        test_PutStreamBits((uint8_t *)a->inputStaging, &pos, (uint32_t)val[i], width[i]);
    }

    assert_int_equal(pos, 8 + 260);

    memset(packed, 0, sizeof(packed));
    pos = 4;

    for (i = 0; i < n; ++i)
    {
        test_PutPackedBits(packed, &pos, (uint32_t)val[i], width[i]);
    }

    assert_int_equal(pos, 264);

    memset(outA, 0xEE, sizeof(outA));
    memset(outB, 0xEE, sizeof(outB));
    codec_DecodeFrame_5BD7D3(a, outA);
    codec_DecodePackedFrame_5BD3BB(b, packed, outB);
    assert_memory_equal(outA, outB, 320);
    assert_int_equal((int)a->bitstreamCursor, 268);
    assert_int_equal(a->codedRunCounter, 0);
    assert_true(memcmp(outA, "\xEE\xEE\xEE\xEE", 4) != 0); /* the frame was written */

    /* a second frame continues from the saved filter and buffer state identically */
    memset(packed, 0, sizeof(packed));
    pos = 268;
    test_PutStreamBits((uint8_t *)a->inputStaging, &pos, 0, 8);
    pos = 268 + 8;

    for (i = 0; i < n; ++i)
    {
        test_PutStreamBits((uint8_t *)a->inputStaging, &pos, (uint32_t)val[i], width[i]);
    }

    pos = 4;

    for (i = 0; i < n; ++i)
    {
        test_PutPackedBits(packed, &pos, (uint32_t)val[i], width[i]);
    }

    codec_DecodeFrame_5BD7D3(a, outA);
    codec_DecodePackedFrame_5BD3BB(b, packed, outB);
    assert_memory_equal(outA, outB, 320);
    assert_int_equal((int)a->bitstreamCursor, 536);
    free(a);
    free(b);
}

static void test_codec_decode_frame_reads_a_silence_run_header(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    uint8_t out[320];
    int pos = 0;

    (void)state;
    /* flag 1, 4-bit run value 1 -> two silence frames */
    test_PutStreamBits((uint8_t *)s->inputStaging, &pos, 1, 1);
    test_PutStreamBits((uint8_t *)s->inputStaging, &pos, 1, 4);
    memset(out, 0xAA, sizeof(out));
    codec_DecodeFrame_5BD7D3(s, out);
    assert_int_equal(s->silenceRunCounter, 1);
    assert_int_equal((int)s->bitstreamCursor, 5);
    assert_true(out[0] == 0 && out[319] == 0);
    memset(out, 0xAA, sizeof(out));
    codec_DecodeFrame_5BD7D3(s, out);
    assert_int_equal(s->silenceRunCounter, 0);
    assert_int_equal((int)s->bitstreamCursor, 5); /* a silence frame reads no bits */
    assert_true(out[0] == 0 && out[319] == 0);
    free(s);
}

static void test_codec_decode_frame_header_run_counts_the_coded_frames(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    uint8_t out[320];
    int pos = 0;

    (void)state;
    test_PutStreamBits((uint8_t *)s->inputStaging, &pos, 0, 1); /* coded run */
    test_PutStreamBits((uint8_t *)s->inputStaging, &pos, 2, 7); /* 2 + 1 frames */
    codec_DecodeFrame_5BD7D3(s, out);
    assert_int_equal(s->codedRunCounter, 2); /* one frame was decoded */
    assert_int_equal((int)s->bitstreamCursor, 8 + 260);
    codec_DecodeFrame_5BD7D3(s, out); /* no new header while the run lasts */
    assert_int_equal(s->codedRunCounter, 1);
    assert_int_equal((int)s->bitstreamCursor, 8 + 520);
    free(s);
}

static void test_codec_decode_frame_reads_fields_that_cross_a_dword_boundary(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    uint8_t out[320];
    int pos = 0, i, n;
    int16_t val[FRAME_FIELDS];
    int width[FRAME_FIELDS];

    (void)state;
    n = test_FrameFields(val, width);
    memset(s->inputStaging, 0, sizeof(s->inputStaging));
    test_PutStreamBits((uint8_t *)s->inputStaging, &pos, 0, 1);
    test_PutStreamBits((uint8_t *)s->inputStaging, &pos, 0, 7);

    for (i = 0; i < n; ++i)
    {
        test_PutStreamBits((uint8_t *)s->inputStaging, &pos, (uint32_t)val[i], width[i]);
    }

    s->bitstreamCursor = 0;
    codec_DecodeFrame_5BD7D3(s, out);
    /* the stream is 268 bits long, so many fields straddle the 32-bit words */
    assert_int_equal((int)s->bitstreamCursor, 268);
    free(s);
}

/* Stream advance */

static void test_codec_stream_advance_preroll_decodes_two_frames(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    static uint8_t enc[2048];
    static int32_t ring[320]; /* 640 samples */

    (void)state;
    memset(enc, 0, sizeof(enc));
    enc[4] = 0;
    enc[5] = 2; /* two frames */
    enc[6] = 0;
    enc[7] = 0; /* sample rate, not used by the decoder */
    enc[8] = 0;
    enc[9] = 0;
    enc[10] = 1;
    enc[11] = 0x2C; /* 300 dwords */
    codec_StreamSlotInit_5BC4C9(s, enc, ring, 640);

    codec_StreamAdvance_5BC5C7(s); /* loads the first 1024-byte chunk */
    assert_int_equal(s->dataReadyFlag, 1);
    assert_int_equal((int)s->outputWritePos, 0);
    assert_int_equal(s->codecStage, 1);

    codec_StreamAdvance_5BC5C7(s); /* consumes it and decodes the two frames */
    assert_int_equal((int)s->inputReadPos, 1024);
    assert_int_equal(s->framesRemaining, 0);
    assert_int_equal((int)s->dwordsLeft, 44); /* 300 - 256 */
    assert_int_equal((int)s->outputWritePos, 320);
    assert_int_equal((int)s->bitstreamCursor, 96 + 2 * 268);
    assert_int_equal((int)s->bitstreamBytePos, 76);   /* (632 >> 3) with the low two bits cleared */
    assert_int_equal((int)s->outputBufferLimit, 640); /* the last frame was decoded */
    assert_int_equal(s->codecStage, 2);               /* pre-roll buffered */
    free(s);
}

static void test_codec_stream_advance_fills_silence_once_the_frames_are_done(void **state)
{
    snd_StreamSlot *s = test_NewSlot();
    static int32_t ring[320];

    (void)state;
    codec_StreamSlotInit_5BC4C9(s, (void *)ring, ring, 640);
    s->codecStage = 3;
    s->framesRemaining = 0;
    s->outputWritePos = 0;
    s->flushAnchor = 0;
    memset(ring, 0x77, sizeof(ring));
    codec_StreamAdvance_5BC5C7(s); /* framesPerCall = 2: two silence frames */
    assert_int_equal((int)s->outputWritePos, 320);
    assert_true(((uint8_t *)ring)[0] == 0 && ((uint8_t *)ring)[639] == 0);
    assert_true(((uint8_t *)ring)[640] == 0x77);
    free(s);
}

int main(void)
{
    const struct CMUnitTest snd_codec_tests[] = {
        cmocka_unit_test(test_codec_bswap32_reverses_the_bytes),
        cmocka_unit_test(test_codec_memcpy_copies_forwards_byte_by_byte),
        cmocka_unit_test(test_codec_memcpy_of_zero_bytes_does_nothing),
        cmocka_unit_test(test_codec_memset_and_silence_fill_write_every_byte),
        cmocka_unit_test(test_codec_slot_layout_is_16872_bytes),
        cmocka_unit_test(test_codec_slot_init_with_buffers_starts_the_preroll),
        cmocka_unit_test(test_codec_slot_init_without_buffers_is_idle),
        cmocka_unit_test(test_codec_signal_playing_only_moves_stage_2_to_3),
        cmocka_unit_test(test_codec_signal_end_of_stream_forces_stage_4),
        cmocka_unit_test(test_codec_lock_chunk_does_nothing_outside_stage_3),
        cmocka_unit_test(test_codec_lock_chunk_advances_the_flush_anchor_by_at_most_the_data),
        cmocka_unit_test(test_codec_lock_chunk_drains_to_stage_4_when_the_limit_runs_out),
        cmocka_unit_test(test_codec_pitch_gain_table_is_q15),
        cmocka_unit_test(test_codec_pitch_synthesis_shifts_the_history_and_adds_the_excitation),
        cmocka_unit_test(test_codec_pitch_synthesis_keeps_the_cached_lag_for_an_out_of_range_lag),
        cmocka_unit_test(test_codec_algebraic_excitation_scales_places_and_rewrites_the_input),
        cmocka_unit_test(test_codec_algebraic_excitation_gain_words_select_the_level),
        cmocka_unit_test(test_codec_algebraic_excitation_word_63_has_no_rounding_term),
        cmocka_unit_test(test_codec_lattice_filter_compands_the_coefficients_in_place),
        cmocka_unit_test(test_codec_lattice_filter_known_answer),
        cmocka_unit_test(test_codec_the_two_frame_parsers_give_the_same_samples),
        cmocka_unit_test(test_codec_decode_frame_reads_a_silence_run_header),
        cmocka_unit_test(test_codec_decode_frame_header_run_counts_the_coded_frames),
        cmocka_unit_test(test_codec_decode_frame_reads_fields_that_cross_a_dword_boundary),
        cmocka_unit_test(test_codec_stream_advance_preroll_decodes_two_frames),
        cmocka_unit_test(test_codec_stream_advance_fills_silence_once_the_frames_are_done),
    };

    return cmocka_run_group_tests(snd_codec_tests, NULL, NULL);
}
