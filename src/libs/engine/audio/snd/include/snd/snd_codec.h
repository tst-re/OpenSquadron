#pragma once

/**
 * @file snd_codec.h
 * @brief Parametric speech decoder of the snd subsystem (the "codec_"
 *        namespace) and the per-slot streaming state it works on.
 *
 * The 17 functions of codec.c at 0x5BC440..0x5BEF99: the decoder kernel, the
 * stream-slot glue that drives it (codec_StreamSlotInit_5BC4C9,
 * codec_StreamAdvance_5BC5C7, codec_StreamLockChunk_5BCA11,
 * codec_StreamSignalPlaying_5BCAC8, codec_StreamSignalEndOfStream_5BCAEC)
 * and codec_DecodePackedFrame_5BD3BB, which nothing calls.
 *
 * A frame is 160 samples built from 4 sub-frames of 40 samples. The sample
 * rate is a property of the stream, not of the decoder.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  snd_StreamSlot -- 16872 B per-slot streaming + codec state.        */
/*                                                                     */
/*  The decoder uses the first 400 bytes (adaptiveCodebook .. pad398), */
/*  the I/O pointers, the inputStaging[4096] ring and the advance-state */
/*  fields at the back of the slot.                                    */
/* ------------------------------------------------------------------ */
typedef struct snd_StreamSlot {
    /* --- codecPrelude: first 400 B of working state --- */
    int16_t  adaptiveCodebook[160];   /* +0..+319   LTP history */
    int32_t  lpcFilterState[9];       /* +320..+355 lattice filter state (9 x 32 bit) */
    int16_t  postfilterState;         /* +356       state of the output recursive filter */
    int16_t  pitchLagCache;           /* +358       last accepted pitch lag (40..120) */
    int16_t  lsfBufferA[8];           /* +360..+375 dequantised spectral values, buffer A */
    int16_t  lsfBufferB[8];           /* +376..+391 buffer B (current / previous frame) */
    int16_t  lsfBufferFlag;           /* +392       index of the current buffer, toggled each frame */
    int16_t codedRunCounter;          /* +394       coded frames left in the current run */
    int16_t  silenceRunCounter;       /* +396       silence frames left in the current run */
    char     pad398[2];               /* +398 */

    /* --- I/O pointers + encoded bitstream ring --- */
    void     *encodedInputBuffer;     /* +400 caller-supplied source */
    int32_t  *outputPcmRing;          /* +404 mixer-consumer PCM ring base */
    uint32_t outputPcmRingSize;       /* +408 ring size in 16-bit samples */
    char     inputStaging[4096];      /* +412..+4507 input bitstream ring */
    char     codecTail[12288];        /* +4508..+16795 not touched by the codec */

    /* --- advance state (back of the slot) --- */
    uint16_t framesRemaining;         /* +16796 */
    uint16_t headerSampleRate;        /* +16798 sample rate from the stream header, not read back */
    uint32_t dwordsLeft;              /* +16800 dwords of the stream still to load */
    uint32_t outputBufferLimit;       /* +16804 */
    uint32_t bitstreamCursor;         /* +16808 bit position in inputStaging */
    uint32_t bitstreamBytePos;        /* +16812 */
    uint32_t inputReadPos;            /* +16816 */
    uint32_t flushAnchor;             /* +16820 */
    uint32_t outputWritePos;          /* +16824 */
    uint8_t  codecFlag1;              /* +16828 */
    int8_t   codecStage;              /* +16829 0 idle, 1 pre-roll, 2 buffered, 3 playing, 4 drain */
    char     framesPerCall;           /* +16830 */
    uint8_t  dataReadyFlag;           /* +16831 */
    uint8_t  state;                   /* +16832 stream manager: 0 free, 1 loaded, 2 playing, 3 draining */
    uint8_t  vol1;                    /* +16833 mixer volume byte 1 */
    uint8_t  vol2;                    /* +16834 mixer volume byte 2 */
    uint8_t  vol3;                    /* +16835 mixer volume byte 3 */
    uint8_t  channelHint;             /* +16836 snd_PlayDirectPcm_59A014 channel allocator hint */
    char     pad16837[3];             /* +16837 */
    uint32_t sampleRate;              /* +16840 */
    int32_t  mixerHandle;             /* +16844 */
    void     *pcmBuffer;              /* +16848 */
    uint32_t bufferSize;              /* +16852 */
    uint32_t playbackPos;             /* +16856 */
    float    durationSec;             /* +16860 seconds of frames not yet decoded at voice start */
    uint8_t  postRollCounter;         /* +16864 */
    uint8_t  vol4;                    /* +16865 mixer volume byte 4 */
    char     pad16866[2];             /* +16866 */
    void     *streamHandle;           /* +16868 */
} snd_StreamSlot;

_Static_assert(sizeof(snd_StreamSlot) == 0x41E8, "snd_StreamSlot must be 16872 bytes");
_Static_assert(offsetof(snd_StreamSlot, lpcFilterState) == 320, "lpcFilterState offset");
_Static_assert(offsetof(snd_StreamSlot, postfilterState) == 356, "postfilterState offset");
_Static_assert(offsetof(snd_StreamSlot, lsfBufferA) == 360, "lsfBufferA offset");
_Static_assert(offsetof(snd_StreamSlot, codedRunCounter) == 394, "codedRunCounter offset");
_Static_assert(offsetof(snd_StreamSlot, encodedInputBuffer) == 400, "encodedInputBuffer offset");
_Static_assert(offsetof(snd_StreamSlot, inputStaging) == 412, "inputStaging offset");
_Static_assert(offsetof(snd_StreamSlot, framesRemaining) == 16796, "framesRemaining offset");
_Static_assert(offsetof(snd_StreamSlot, bitstreamCursor) == 16808, "bitstreamCursor offset");
_Static_assert(offsetof(snd_StreamSlot, outputWritePos) == 16824, "outputWritePos offset");
_Static_assert(offsetof(snd_StreamSlot, codecStage) == 16829, "codecStage offset");
_Static_assert(offsetof(snd_StreamSlot, state) == 0x41C0, "state offset");
_Static_assert(offsetof(snd_StreamSlot, vol1) == 0x41C1, "vol1 offset");
_Static_assert(offsetof(snd_StreamSlot, vol2) == 0x41C2, "vol2 offset");
_Static_assert(offsetof(snd_StreamSlot, vol3) == 0x41C3, "vol3 offset");
_Static_assert(offsetof(snd_StreamSlot, channelHint) == 0x41C4, "channelHint offset");
_Static_assert(offsetof(snd_StreamSlot, pad16837) == 0x41C5, "pad16837 offset");
_Static_assert(offsetof(snd_StreamSlot, sampleRate) == 0x41C8, "sampleRate offset");
_Static_assert(offsetof(snd_StreamSlot, mixerHandle) == 0x41CC, "mixerHandle offset");
_Static_assert(offsetof(snd_StreamSlot, pcmBuffer) == 0x41D0, "pcmBuffer offset");
_Static_assert(offsetof(snd_StreamSlot, bufferSize) == 0x41D4, "bufferSize offset");
_Static_assert(offsetof(snd_StreamSlot, playbackPos) == 0x41D8, "playbackPos offset");
_Static_assert(offsetof(snd_StreamSlot, durationSec) == 0x41DC, "durationSec offset");
_Static_assert(offsetof(snd_StreamSlot, postRollCounter) == 0x41E0, "postRollCounter offset");
_Static_assert(offsetof(snd_StreamSlot, vol4) == 0x41E1, "vol4 offset");
_Static_assert(offsetof(snd_StreamSlot, pad16866) == 0x41E2, "pad16866 offset");
_Static_assert(offsetof(snd_StreamSlot, streamHandle) == 0x41E4, "streamHandle offset");

/* ------------------------------------------------------------------ */
/*  Codec LUT                                                          */
/* ------------------------------------------------------------------ */

/** 4-entry pitch gain table in Q15: 3277, 11469, 21299, 32767. */
extern const int16_t codec_PitchGainTable_645A00[4];

/* ------------------------------------------------------------------ */
/*  Decoder kernel                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Copies len bytes from src to dst, one byte at a time, forwards.
 * @param dst Destination.
 * @param src Source.
 * @param len Byte count.
 */
void     __fastcall codec_memcpy_5BC440(uint8_t *dst, const uint8_t *src, uint32_t len);
/**
 * @brief Fills len bytes at dst with val, one byte at a time.
 * @param dst Destination.
 * @param val Fill byte.
 * @param len Byte count.
 */
void     __fastcall codec_memset_5BC48D(uint8_t *dst, uint8_t val, uint32_t len);
/**
 * @brief Reverses the byte order of a 32-bit value.
 * @param a Input dword.
 * @return The byte-swapped dword.
 *
 * Original: codec.c
 */
uint32_t __fastcall codec_bswap32_5BC9C3(uint32_t a);
/**
 * @brief Reverses the byte order of a 32-bit value (bitstream word reader).
 * @param dwordFromRing Dword as stored in the input ring.
 * @return The byte-swapped dword.
 */
uint32_t __fastcall codec_BitstreamReadDword_5BEF4B(uint32_t dwordFromRing);
/**
 * @brief Zeroes len bytes of the output PCM frame, one byte at a time.
 * @param outFrame Output PCM buffer.
 * @param len Byte count.
 */
void     __fastcall codec_FrameSilenceFill_5BEF13(uint8_t *outFrame, uint32_t len);

/**
 * @brief Dequantises the 8 spectral indices and synthesises the 160-sample frame.
 * @param slot Streaming slot.
 * @param lsfIndices The 8 quantised indices (6, 6, 5, 5, 4, 4, 3, 3 bits).
 * @param excitationBase Address of slot->adaptiveCodebook.
 * @param outFrame Address of the 160 output samples.
 */
void     __fastcall codec_LpcSynthesizeFrame_5BCB10(snd_StreamSlot *slot, int16_t *lsfIndices,
                                         int32_t excitationBase, int32_t outFrame);
/**
 * @brief 8-stage lattice synthesis filter over sampleCount samples.
 * @param slot Streaming slot (owner of lpcFilterState).
 * @param lspCoefs8 8 coefficients, replaced by their companded values.
 * @param sampleCount Samples to filter (13, 14, 13 and 120 in LpcSynthesizeFrame).
 * @param inputBuffer Address of the input samples.
 * @param outputBuffer Address of the output samples.
 *
 * Original: codec.c
 */
void     __fastcall codec_LpcLatticeFilter_5BCE13(snd_StreamSlot *slot, int16_t *lspCoefs8,
                                       int32_t sampleCount, int32_t inputBuffer,
                                       int32_t outputBuffer);
/**
 * @brief Synthesises 160 output samples from the parameters of one frame.
 * @param slot Streaming slot.
 * @param lsfIndices 8 spectral indices.
 * @param pitchLags 4 pitch lags (7 bits each).
 * @param gainIdx 4 pitch gain indices (2 bits each).
 * @param phaseIdx 4 pulse position phases (2 bits each).
 * @param pulseGainIdx 4 pulse gain words (6 bits each).
 * @param excitation 4 * 13 pulse magnitudes (3 bits each); modified in place.
 * @param outFrame Receives 160 signed 16-bit samples.
 */
void     __fastcall codec_FrameSynthesize_5BCFC2(snd_StreamSlot *slot, int16_t *lsfIndices,
                                      int16_t *pitchLags, int16_t *gainIdx,
                                      int16_t *phaseIdx, int16_t *pulseGainIdx,
                                      int16_t *excitation, uint8_t *outFrame);
/**
 * @brief Long-term (pitch) synthesis of one 40-sample sub-frame.
 * @param slot Streaming slot (owner of adaptiveCodebook and pitchLagCache).
 * @param pitchLagOrCached Lag in samples, 40..120, or anything else for the stored lag.
 * @param gainIdx 2-bit index into the gain table.
 * @param algebraicExcitation40 The sub-frame's 40-sample fixed-codebook excitation.
 *
 * Original: codec.c
 */
void     __fastcall codec_PitchSynthesis_5BD108(snd_StreamSlot *slot, int16_t pitchLagOrCached,
                                     int16_t gainIdx, int16_t *algebraicExcitation40);
/**
 * @brief Builds the 40-sample fixed-codebook excitation of one sub-frame.
 * @param pulseGainIdx 6-bit gain word.
 * @param phaseIdx 2-bit position phase.
 * @param excitation13 13 3-bit magnitudes; replaced by the scaled values.
 * @param outScratch40 Receives the 40-sample excitation.
 *
 * Original: codec.c
 */
void     __fastcall codec_BuildAlgebraicExcitation_5BD1F5(int16_t pulseGainIdx, int16_t phaseIdx,
                                               int16_t *excitation13, int16_t *outScratch40);
/**
 * @brief Decodes one frame from the slot's bit stream into 160 samples (or silence).
 * @param slot Streaming slot (bitstream in inputStaging, state in the run counters).
 * @param outFrame Output buffer for 320 bytes.
 *
 * Original: codec.c
 */
void     __fastcall codec_DecodeFrame_5BD7D3(snd_StreamSlot *slot, uint8_t *outFrame);
/**
 * @brief Decodes one frame from a byte-aligned packed layout into 160 samples.
 * @param slot Streaming slot.
 * @param packed The 33 packed frame bytes.
 * @param outFrame Receives 160 signed 16-bit samples.
 */
void     __fastcall codec_DecodePackedFrame_5BD3BB(snd_StreamSlot *slot, const uint8_t *packed,
                                        uint8_t *outFrame);

/* ------------------------------------------------------------------ */
/*  Stream-slot glue                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialises a streaming slot's codec state and binds its buffers.
 * @param slot Streaming slot.
 * @param encodedInputBuffer Encoded source data; NULL for a reset.
 * @param outputPcmRing PCM ring of 16-bit samples read by the mixer; NULL for a reset.
 * @param outputPcmRingSize Ring size in samples; 0 for a reset.
 */
void     __fastcall codec_StreamSlotInit_5BC4C9(snd_StreamSlot *slot, void *encodedInputBuffer,
                                     int32_t *outputPcmRing, uint32_t outputPcmRingSize);
/**
 * @brief Advances the decoder of one streaming slot by up to framesPerCall frames.
 * @param slot Streaming slot.
 */
void     __fastcall codec_StreamAdvance_5BC5C7(snd_StreamSlot *slot);
/**
 * @brief Accounts for a chunk the mixer has consumed from a slot's output ring.
 * @param slot Streaming slot.
 * @param chunkPos Samples consumed by the mixer.
 * @return The amount flushAnchor advanced (the caller ignores it).
 */
uint32_t __fastcall codec_StreamLockChunk_5BCA11(snd_StreamSlot *slot, uint32_t chunkPos);
/**
 * @brief Moves a slot from codecStage 2 (pre-roll buffered) to 3 (playing).
 * @param slot Streaming slot (thiscall, ECX).
 * @details Does nothing in any other codecStage.
 */
void     __fastcall codec_StreamSignalPlaying_5BCAC8(snd_StreamSlot *slot);
/**
 * @brief Sets codecStage = 4 (final drain).
 * @param slot Streaming slot (thiscall, ECX).
 */
void     __fastcall codec_StreamSignalEndOfStream_5BCAEC(snd_StreamSlot *slot);

#ifdef __cplusplus
}
#endif
