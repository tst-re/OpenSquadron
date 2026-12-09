/**
 * @file snd_codec.c
 * @brief Custom LSP-based ACELP-class parametric speech DECODER kernel and
 *        its stream-slot glue.
 *
 * Faithful 1:1 C port of the codec functions at 0x5BC440..0x5BEF99
 * in "Rogue Squadron.EXE" (engine "Scoundrel", Factor 5 / LucasArts 1998):
 * the decoder kernel plus the stream-slot glue that drives it. See snd_codec.h.
 *
 * Port rules: control flow, field accesses, constants
 * and magic numbers match the binary exactly. The decompiler's qmemcpy -> memcpy,
 * HIBYTE/LOBYTE/HIWORD -> explicit shifts/masks, _DWORD/__int16 ->
 * <stdint.h> spellings. No DSP refactoring; transcription only.
 *
 * Original namespace: codec.c (binary).
 */

#include "snd/snd_codec.h"

#include <string.h>

/* 0x645A00: __int16[4] -- the only codec LUT (pitch gain, Q.15). */
const int16_t codec_PitchGainTable_645A00[4] = { 3277, 11469, 21299, 32767 };

void __fastcall codec_memcpy_5BC440(uint8_t *dst, const uint8_t *src, uint32_t len)
{
    while (len) {
        *dst++ = *src++;
        --len;
    }
}

void __fastcall codec_memset_5BC48D(uint8_t *dst, uint8_t val, uint32_t len)
{
    while (len) {
        *dst++ = val;
        --len;
    }
}

void __fastcall codec_StreamSlotInit_5BC4C9(
        snd_StreamSlot *slot,
        void *encodedInputBuffer,
        int32_t *outputPcmRing,
        uint32_t outputPcmRingSize)
{
    codec_memset_5BC48D((uint8_t *)slot, 0, 0x190u);
    slot->pitchLagCache = 40;
    slot->encodedInputBuffer = encodedInputBuffer;
    slot->outputPcmRing = outputPcmRing;
    slot->outputPcmRingSize = outputPcmRingSize;
    slot->outputBufferLimit = 0;
    if (encodedInputBuffer)
        slot->codecStage = 1;
    else
        slot->codecStage = 0;
    slot->codecFlag1 = 0;
    slot->codecInitWord = 0;
    slot->sampleCount24 = 0;
    slot->framesRemaining = 0;
    slot->bitstreamCursor = 0;
    slot->inputReadPos = 0;
    slot->bitstreamBytePos = 0;
    slot->outputWritePos = 0;
    slot->flushAnchor = 0;
    slot->framesPerCall = 2;
    slot->dataReadyFlag = 0;
}

void __fastcall codec_StreamAdvance_5BC5C7(snd_StreamSlot *slot)
{
    uint32_t bytePosWord;
    uint8_t  *outFrame;
    uint32_t chunkLimit;
    int      copyLen;
    int      framesPerCall;

    framesPerCall = slot->framesPerCall;
    if (slot->dataReadyFlag)
    {
        slot->dataReadyFlag = 0;
        if (!slot->inputReadPos)
        {
            slot->framesRemaining = (uint16_t)(codec_bswap32_5BC9C3(*(uint32_t *)&slot->inputStaging[4]) >> 16);
            slot->codecInitWord = (uint16_t)codec_bswap32_5BC9C3(*(uint32_t *)&slot->inputStaging[4]);
            slot->sampleCount24 = codec_bswap32_5BC9C3(*(uint32_t *)&slot->inputStaging[8]) & 0xFFFFFF;
            slot->bitstreamCursor = 96;
        }
        slot->inputReadPos += 1024;
        if (slot->sampleCount24 <= 0x100)
            slot->sampleCount24 = 0;
        else
            slot->sampleCount24 -= 256;
        slot->codecFlag1 = 0;
    }
    if ((slot->codecStage == 1 || slot->codecStage == 2 || slot->codecStage == 3)
        && slot->inputReadPos - slot->bitstreamBytePos <= 0xC00)
    {
        if (slot->inputReadPos)
        {
            chunkLimit = slot->sampleCount24 <= 0x100 ? 4 * slot->sampleCount24 : 1024;
            copyLen = (int)chunkLimit;
        }
        else
        {
            copyLen = 1024;
        }
        if (copyLen > 0)
        {
            codec_memcpy_5BC440(
                (uint8_t *)&slot->inputStaging[4 * ((slot->inputReadPos % 0x1000) >> 2)],
                (const uint8_t *)slot->encodedInputBuffer + slot->inputReadPos,
                (uint32_t)copyLen);
            slot->dataReadyFlag = 1;
        }
    }
    while (slot->outputWritePos - slot->flushAnchor < slot->outputPcmRingSize - 160
           && (slot->codecStage == 1 || slot->framesRemaining)
           && ((slot->inputReadPos && !slot->sampleCount24)
               || slot->inputReadPos - slot->bitstreamBytePos > 0x24)
           && framesPerCall > 0)
    {
        outFrame = (uint8_t *)&slot->outputPcmRing[(slot->outputWritePos % slot->outputPcmRingSize) >> 1];
        codec_DecodeFrame_5BD7D3(slot, outFrame);
        bytePosWord = slot->bitstreamCursor >> 3;
        bytePosWord = (bytePosWord & ~0xFFu) | (bytePosWord & 0xFC); /* LOBYTE(bytePosWord) = bytePosWord & 0xFC */
        slot->bitstreamBytePos = bytePosWord;
        slot->outputWritePos += 160;
        if (!--slot->framesRemaining)
            slot->outputBufferLimit = slot->outputPcmRingSize;
        --framesPerCall;
    }
    if ((slot->codecStage == 3 || slot->codecStage == 4) && !slot->framesRemaining)
    {
        while (slot->outputWritePos - slot->flushAnchor < slot->outputPcmRingSize - 160 && framesPerCall > 0)
        {
            codec_memset_5BC48D(
                (uint8_t *)&slot->outputPcmRing[(slot->outputWritePos % slot->outputPcmRingSize) >> 1],
                0, 0x140u);
            slot->outputWritePos += 160;
            --framesPerCall;
        }
    }
    if (slot->codecStage == 1)
    {
        if (slot->outputWritePos - slot->flushAnchor >= slot->outputPcmRingSize - 320)
            slot->codecStage = 2;
    }
}

uint32_t __fastcall codec_StreamLockChunk_5BCA11(snd_StreamSlot *slot, uint32_t chunkPos)
{
    uint32_t v3;

    if (slot->codecStage != 3)
        return 0;
    if (slot->outputBufferLimit > 0)
    {
        slot->outputBufferLimit -= chunkPos;
        if ((int32_t)slot->outputBufferLimit <= 0)
        {
            slot->codecStage = 4;
            slot->outputBufferLimit = 0;
        }
    }
    if (slot->outputWritePos - slot->flushAnchor <= chunkPos)
        v3 = slot->outputWritePos - slot->flushAnchor;
    else
        v3 = chunkPos;
    slot->flushAnchor += v3;
    return v3;
}

void __fastcall codec_StreamSignalPlaying_5BCAC8(snd_StreamSlot *slot)
{
    if (slot->codecStage == 2)
        slot->codecStage = 3;
}

void __fastcall codec_StreamSignalEndOfStream_5BCAEC(snd_StreamSlot *slot)
{
    slot->codecStage = 4;
}

uint32_t __fastcall codec_bswap32_5BC9C3(uint32_t a)
{
    return (a << 24) | ((a << 8) & 0xFF0000) | ((a >> 8) & 0xFF00) | ((a >> 24) & 0xFF);
}

uint32_t __fastcall codec_BitstreamReadDword_5BEF4B(uint32_t dwordFromRing)
{
    return (dwordFromRing << 24) | ((dwordFromRing << 8) & 0xFF0000)
         | ((dwordFromRing >> 8) & 0xFF00) | ((dwordFromRing >> 24) & 0xFF);
}

void __fastcall codec_LpcSynthesizeFrame_5BCB10(
        snd_StreamSlot *slot,
        int16_t *lsfIndices,
        int32_t excitationBase,
        int32_t outFrame)
{
    int16_t *prevLsf;
    int coefIndex0;
    int coefIndex1;
    int coefIndex2;
    int coefIndex3;
    int16_t lspCoefs8[8];
    int16_t *curLsf;

    curLsf = &slot->lsfBufferA[8 * slot->lsfBufferFlag];
    prevLsf = &slot->lsfBufferA[8 * (slot->lsfBufferFlag ^ 1)];
    curLsf[0] = (int16_t)(2 * ((13421568 * (lsfIndices[0] - 32) + 0x4000) >> 15));
    curLsf[1] = (int16_t)(2 * ((13421568 * (lsfIndices[1] - 32) + 0x4000) >> 15));
    curLsf[2] = (int16_t)(2 * ((13107 * (((lsfIndices[2] - 16) << 10) - 4096) + 0x4000) >> 15));
    curLsf[3] = (int16_t)(2 * ((13107 * (((lsfIndices[3] - 16) << 10) + 5120) + 0x4000) >> 15));
    curLsf[4] = (int16_t)(2 * ((19223 * (((lsfIndices[4] - 8) << 10) - 188) + 0x4000) >> 15));
    curLsf[5] = (int16_t)(2 * ((17476 * (((lsfIndices[5] - 8) << 10) + 3584) + 0x4000) >> 15));
    curLsf[6] = (int16_t)(2 * ((31454 * (((lsfIndices[6] - 4) << 10) + 682) + 0x4000) >> 15));
    curLsf[7] = (int16_t)(2 * ((29708 * (((lsfIndices[7] - 4) << 10) + 2288) + 0x4000) >> 15));
    for (coefIndex0 = 0; coefIndex0 < 8; ++coefIndex0)
        lspCoefs8[coefIndex0] = (int16_t)((prevLsf[coefIndex0] >> 1) + (curLsf[coefIndex0] >> 2) + (prevLsf[coefIndex0] >> 2));
    codec_LpcLatticeFilter_5BCE13(slot, lspCoefs8, 13, excitationBase, outFrame);
    for (coefIndex1 = 0; coefIndex1 < 8; ++coefIndex1)
        lspCoefs8[coefIndex1] = (int16_t)((curLsf[coefIndex1] >> 1) + (prevLsf[coefIndex1] >> 1));
    codec_LpcLatticeFilter_5BCE13(slot, lspCoefs8, 14, excitationBase + 26, outFrame + 26);
    for (coefIndex2 = 0; coefIndex2 < 8; ++coefIndex2)
        lspCoefs8[coefIndex2] = (int16_t)((curLsf[coefIndex2] >> 1) + (curLsf[coefIndex2] >> 2) + (prevLsf[coefIndex2] >> 2));
    codec_LpcLatticeFilter_5BCE13(slot, lspCoefs8, 13, excitationBase + 54, outFrame + 54);
    for (coefIndex3 = 0; coefIndex3 < 8; ++coefIndex3)
        lspCoefs8[coefIndex3] = curLsf[coefIndex3];
    codec_LpcLatticeFilter_5BCE13(slot, lspCoefs8, 120, excitationBase + 80, outFrame + 80);
    slot->lsfBufferFlag ^= 1u;
}

void __fastcall codec_LpcLatticeFilter_5BCE13(
        snd_StreamSlot *slot,
        int16_t *lspCoefs8,
        int32_t sampleCount,
        int32_t inputBuffer,
        int32_t outputBuffer)
{
    int32_t signedClipped;
    int32_t clipped;
    int32_t highBandValue;
    int32_t companded;
    int32_t absCoef;
    int coefIndex;
    int stage;
    int32_t sample;
    int32_t *lpcFilterState;
    int sampleIndex;

    signedClipped = 0;
    clipped = 0;
    highBandValue = 0;
    companded = 0;
    lpcFilterState = slot->lpcFilterState;
    for (coefIndex = 0; coefIndex < 8; ++coefIndex)
    {
        if (lspCoefs8[coefIndex] >= 0)
            absCoef = lspCoefs8[coefIndex];
        else
            absCoef = -lspCoefs8[coefIndex];
        if (absCoef >= 11059)
        {
            if (absCoef >= 20070)
                highBandValue = (absCoef >> 2) + 26112;
            else
                highBandValue = absCoef + 11059;
            companded = highBandValue;
        }
        else
        {
            companded = 2 * absCoef;
        }
        if (companded <= 0x7FFF)
            clipped = companded;
        else
            clipped = 0x7FFF;
        if (lspCoefs8[coefIndex] >= 0)
            signedClipped = (signedClipped & ~0xFFFF) | (clipped & 0xFFFF); /* LOWORD(signedClipped) = clipped */
        else
            signedClipped = -clipped;
        lspCoefs8[coefIndex] = (int16_t)signedClipped;
    }
    for (sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        sample = *(int16_t *)(inputBuffer + 2 * sampleIndex);
        for (stage = 7; stage >= 0; --stage)
        {
            sample -= (lpcFilterState[stage] * lspCoefs8[stage] + 0x4000) >> 15;
            lpcFilterState[stage + 1] = ((sample * lspCoefs8[stage] + 0x4000) >> 15) + lpcFilterState[stage];
        }
        lpcFilterState[0] = sample;
        *(int16_t *)(outputBuffer + 2 * sampleIndex) = (int16_t)sample;
    }
}

void __fastcall codec_FrameSynthesize_5BCFC2(
        snd_StreamSlot *slot,
        int16_t *lsfIndices,
        int16_t *pitchLags,
        int16_t *gainIdx,
        int16_t *phaseIdx,
        int16_t *pulseGainIdx,
        int16_t *excitation,
        uint8_t *outFrame)
{
    int16_t masked;
    int16_t upperLimited;
    int16_t clippedSample;
    int subFrame;
    int sampleIndex;
    int doubled;
    int filterState;
    int16_t outScratch40[40];

    upperLimited = 0;
    clippedSample = 0;
    masked = 0;
    subFrame = 0;
    while (subFrame <= 3)
    {
        codec_BuildAlgebraicExcitation_5BD1F5(*pulseGainIdx, *phaseIdx, excitation, outScratch40);
        codec_PitchSynthesis_5BD108(slot, *pitchLags, *gainIdx, outScratch40);
        ++subFrame;
        ++pulseGainIdx;
        ++gainIdx;
        ++pitchLags;
        ++phaseIdx;
        excitation += 13;
    }
    codec_LpcSynthesizeFrame_5BCB10(slot, lsfIndices, (int32_t)(intptr_t)slot, (int32_t)(intptr_t)outFrame);
    filterState = slot->postfilterState;
    for (sampleIndex = 0; sampleIndex < 160; ++sampleIndex)
    {
        filterState = ((28180 * filterState + 0x4000) >> 15) + *(int16_t *)&outFrame[2 * sampleIndex];
        doubled = 2 * filterState;
        if (2 * filterState >= -32768)
        {
            if (doubled <= 0x7FFF)
            {
                masked = (int16_t)(2 * filterState);
                masked = (int16_t)((masked & ~0xFF) | (doubled & 0xF8)); /* LOBYTE(masked) = doubled & 0xF8 */
                upperLimited = masked;
            }
            else
            {
                upperLimited = 0x7FFF;
            }
            clippedSample = upperLimited;
        }
        else
        {
            clippedSample = (int16_t)-32768; /* decompiler: clippedSample = 0x8000 (negative full-scale, clip16) */
        }
        *(int16_t *)&outFrame[2 * sampleIndex] = clippedSample;
    }
    slot->postfilterState = (int16_t)filterState;
}

void __fastcall codec_PitchSynthesis_5BD108(
        snd_StreamSlot *slot,
        int16_t pitchLagOrCached,
        int16_t gainIdx,
        int16_t *algebraicExcitation40)
{
    int pitchLag;
    int shiftIndex;
    int sampleIndex;
    int16_t gain;

    if (pitchLagOrCached < 40 || pitchLagOrCached > 120)
        pitchLag = slot->pitchLagCache;
    else
        pitchLag = pitchLagOrCached;
    slot->pitchLagCache = (int16_t)pitchLag;
    gain = codec_PitchGainTable_645A00[gainIdx];
    for (shiftIndex = 0; shiftIndex < 120; ++shiftIndex)
    {
        slot->adaptiveCodebook[shiftIndex] = slot->adaptiveCodebook[shiftIndex + 40];
    }
    for (sampleIndex = 0; sampleIndex < 40; ++sampleIndex)
    {
        slot->adaptiveCodebook[sampleIndex + 120] =
            (int16_t)(((slot->adaptiveCodebook[sampleIndex + 120 - pitchLag] * gain + 0x4000) >> 15)
                    + algebraicExcitation40[sampleIndex]);
    }
}

void __fastcall codec_BuildAlgebraicExcitation_5BD1F5(
        int16_t pulseGainIdx,
        int16_t phaseIdx,
        int16_t *excitation13,
        int16_t *outScratch40)
{
    int16_t gainMantissa;
    int16_t gainExponent;
    int scaleIndex;
    int clearIndex;
    int placeIndex;

    switch (pulseGainIdx)
    {
        case 0:
            gainExponent = -4;
            gainMantissa = 7;
            break;
        case 1:
            gainExponent = -3;
            gainMantissa = 7;
            break;
        case 2:
            gainExponent = -2;
            gainMantissa = 3;
            break;
        case 3:
            gainExponent = -2;
            gainMantissa = 7;
            break;
        case 4:
            gainExponent = -1;
            gainMantissa = 1;
            break;
        case 5:
            gainExponent = -1;
            gainMantissa = 3;
            break;
        case 6:
            gainExponent = -1;
            gainMantissa = 5;
            break;
        case 7:
            gainExponent = -1;
            gainMantissa = 7;
            break;
        default:
            gainExponent = (int16_t)((pulseGainIdx - 8) >> 3);
            gainMantissa = (int16_t)(pulseGainIdx & 7);
            break;
    }
    for (scaleIndex = 0; scaleIndex < 13; ++scaleIndex)
    {
        excitation13[scaleIndex] = (int16_t)((((int16_t)(1 << ((6 - gainExponent - 1) & 31)))
            + ((((gainMantissa << 11) + 18431) * ((excitation13[scaleIndex] << 13) - 28672) + 0x4000) >> 15)) >> (6 - gainExponent));
    }
    for (clearIndex = 0; clearIndex <= 39; ++clearIndex)
    {
        outScratch40[clearIndex] = 0;
    }
    for (placeIndex = 0; placeIndex <= 12; ++placeIndex)
    {
        outScratch40[3 * placeIndex + phaseIdx] = excitation13[placeIndex];
    }
}

void __fastcall codec_FrameSilenceFill_5BEF13(uint8_t *outFrame, uint32_t len)
{
    while (len) {
        *outFrame++ = 0;
        --len;
    }
}

void __fastcall codec_DecodePackedFrame_5BD3BB(snd_StreamSlot *slot, const uint8_t *packed, uint8_t *outFrame)
{
  __int16 pitchLags[4];
  __int16 pulseGainIdx[4];
  __int16 phaseIdx[4];
  __int16 lsfIndices[8];
  int subFrame;
  __int16 excitation[52];
  __int16 gainIdx[4];
  lsfIndices[0] = (int16_t)(((int)packed[1] >> 6) & 3 | (4 * (*packed & 0xF)));
  lsfIndices[1] = (int16_t)(packed[1] & 0x3F);
  lsfIndices[2] = (int16_t)(((int)packed[2] >> 3) & 0x1F);
  lsfIndices[3] = (int16_t)(((int)packed[3] >> 6) & 3 | (4 * (packed[2] & 7)));
  lsfIndices[4] = (int16_t)(((int)packed[3] >> 2) & 0xF);
  lsfIndices[5] = (int16_t)(((int)packed[4] >> 6) & 3 | (4 * (packed[3] & 3)));
  lsfIndices[6] = (int16_t)(((int)packed[4] >> 3) & 7);
  lsfIndices[7] = (int16_t)(packed[4] & 7);
  for ( subFrame = 0; subFrame < 4; ++subFrame )
  {
    pitchLags[subFrame] = (int16_t)(((int)packed[7 * subFrame + 5] >> 1) & 0x7F);
    gainIdx[subFrame] = (int16_t)(((int)packed[7 * subFrame + 6] >> 7) & 1 | (2 * (packed[7 * subFrame + 5] & 1)));
    phaseIdx[subFrame] = (int16_t)(((int)packed[7 * subFrame + 6] >> 5) & 3);
    pulseGainIdx[subFrame] = (int16_t)(((int)packed[7 * subFrame + 7] >> 7) & 1 | (2 * (packed[7 * subFrame + 6] & 0x1F)));
    excitation[13 * subFrame] = (int16_t)(((int)packed[7 * subFrame + 7] >> 4) & 7);
    excitation[13 * subFrame + 1] = (int16_t)(((int)packed[7 * subFrame + 7] >> 1) & 7);
    excitation[13 * subFrame + 2] = (int16_t)(((int)packed[7 * subFrame + 8] >> 6) & 3 | (4 * (packed[7 * subFrame + 7] & 1)));
    excitation[13 * subFrame + 3] = (int16_t)(((int)packed[7 * subFrame + 8] >> 3) & 7);
    excitation[13 * subFrame + 4] = (int16_t)(packed[7 * subFrame + 8] & 7);
    excitation[13 * subFrame + 5] = (int16_t)(((int)packed[7 * subFrame + 9] >> 5) & 7);
    excitation[13 * subFrame + 6] = (int16_t)(((int)packed[7 * subFrame + 9] >> 2) & 7);
    excitation[13 * subFrame + 7] = (int16_t)(((int)packed[7 * subFrame + 10] >> 7) & 1 | (2 * (packed[7 * subFrame + 9] & 3)));
    excitation[13 * subFrame + 8] = (int16_t)(((int)packed[7 * subFrame + 10] >> 4) & 7);
    excitation[13 * subFrame + 9] = (int16_t)(((int)packed[7 * subFrame + 10] >> 1) & 7);
    excitation[13 * subFrame + 10] = (int16_t)(((int)packed[7 * subFrame + 11] >> 6) & 3 | (4 * (packed[7 * subFrame + 10] & 1)));
    excitation[13 * subFrame + 11] = (int16_t)(((int)packed[7 * subFrame + 11] >> 3) & 7);
    excitation[13 * subFrame + 12] = (int16_t)(packed[7 * subFrame + 11] & 7);
  }
  codec_FrameSynthesize_5BCFC2(slot, lsfIndices, pitchLags, gainIdx, phaseIdx, pulseGainIdx, excitation, outFrame);
}

void __fastcall codec_DecodeFrame_5BD7D3(snd_StreamSlot *slot, uint8_t *outFrame)
{
    int16_t pitchLags[4];
    int16_t pulseGainIdx[4];
    char *inputStaging;
    int16_t phaseIdx[4];
    int16_t lsfIndices[8];
    int subFrame;
    int16_t excitation[52];
    int32_t cursor;
    int ringDwordMask;
    uint32_t bitWord;
    int16_t gainIdx[4];
    int bitsLeft;

    inputStaging = slot->inputStaging;
    ringDwordMask = 1023;
    cursor = (int32_t)slot->bitstreamCursor;
    bitWord = codec_BitstreamReadDword_5BEF4B(
        *(uint32_t *)&slot->inputStaging[4 * ((cursor >> 5) & 0x3FF)]) >> (cursor & 0x1F);
    bitsLeft = 32 - (cursor & 0x1F);
    if (!slot->unvoicedRunCounter && !slot->silenceRunCounter)
    {
        if (bitsLeft <= 1)
        {
            subFrame = ((1 << bitsLeft) - 1) & bitWord;
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 1)
                subFrame |= (((1 << (1 - bitsLeft)) - 1) & bitWord) << bitsLeft;
            bitWord >>= 1 - bitsLeft;
            bitsLeft += 31;
        }
        else
        {
            subFrame = bitWord & 1;
            bitWord >>= 1;
            --bitsLeft;
        }
        if (subFrame)
        {
            if (bitsLeft <= 4)
            {
                slot->silenceRunCounter = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 4)
                    slot->silenceRunCounter |= (int16_t)((((1 << (4 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 4 - bitsLeft;
                bitsLeft += 28;
            }
            else
            {
                slot->silenceRunCounter = (int16_t)(bitWord & 0xF);
                bitWord >>= 4;
                bitsLeft -= 4;
            }
            ++slot->silenceRunCounter;
        }
        else
        {
            if (bitsLeft <= 7)
            {
                slot->unvoicedRunCounter = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 7)
                    slot->unvoicedRunCounter |= (int16_t)((((1 << (7 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 7 - bitsLeft;
                bitsLeft += 25;
            }
            else
            {
                slot->unvoicedRunCounter = (int16_t)(bitWord & 0x7F);
                bitWord >>= 7;
                bitsLeft -= 7;
            }
            ++slot->unvoicedRunCounter;
        }
    }
    if (slot->silenceRunCounter)
    {
        codec_FrameSilenceFill_5BEF13(outFrame, 0x140u);
        --slot->silenceRunCounter;
    }
    else
    {
        if (bitsLeft <= 6)
        {
            lsfIndices[0] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 6)
                lsfIndices[0] |= (int16_t)((((1 << (6 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 6 - bitsLeft;
            bitsLeft += 26;
        }
        else
        {
            lsfIndices[0] = (int16_t)(bitWord & 0x3F);
            bitWord >>= 6;
            bitsLeft -= 6;
        }
        if (bitsLeft <= 6)
        {
            lsfIndices[1] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 6)
                lsfIndices[1] |= (int16_t)((((1 << (6 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 6 - bitsLeft;
            bitsLeft += 26;
        }
        else
        {
            lsfIndices[1] = (int16_t)(bitWord & 0x3F);
            bitWord >>= 6;
            bitsLeft -= 6;
        }
        if (bitsLeft <= 5)
        {
            lsfIndices[2] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 5)
                lsfIndices[2] |= (int16_t)((((1 << (5 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 5 - bitsLeft;
            bitsLeft += 27;
        }
        else
        {
            lsfIndices[2] = (int16_t)(bitWord & 0x1F);
            bitWord >>= 5;
            bitsLeft -= 5;
        }
        if (bitsLeft <= 5)
        {
            lsfIndices[3] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 5)
                lsfIndices[3] |= (int16_t)((((1 << (5 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 5 - bitsLeft;
            bitsLeft += 27;
        }
        else
        {
            lsfIndices[3] = (int16_t)(bitWord & 0x1F);
            bitWord >>= 5;
            bitsLeft -= 5;
        }
        if (bitsLeft <= 4)
        {
            lsfIndices[4] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 4)
                lsfIndices[4] |= (int16_t)((((1 << (4 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 4 - bitsLeft;
            bitsLeft += 28;
        }
        else
        {
            lsfIndices[4] = (int16_t)(bitWord & 0xF);
            bitWord >>= 4;
            bitsLeft -= 4;
        }
        if (bitsLeft <= 4)
        {
            lsfIndices[5] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 4)
                lsfIndices[5] |= (int16_t)((((1 << (4 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 4 - bitsLeft;
            bitsLeft += 28;
        }
        else
        {
            lsfIndices[5] = (int16_t)(bitWord & 0xF);
            bitWord >>= 4;
            bitsLeft -= 4;
        }
        if (bitsLeft <= 3)
        {
            lsfIndices[6] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 3)
                lsfIndices[6] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 3 - bitsLeft;
            bitsLeft += 29;
        }
        else
        {
            lsfIndices[6] = (int16_t)(bitWord & 7);
            bitWord >>= 3;
            bitsLeft -= 3;
        }
        if (bitsLeft <= 3)
        {
            lsfIndices[7] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
            cursor += 32;
            bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
            if (bitsLeft != 3)
                lsfIndices[7] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
            bitWord >>= 3 - bitsLeft;
            bitsLeft += 29;
        }
        else
        {
            lsfIndices[7] = (int16_t)(bitWord & 7);
            bitWord >>= 3;
            bitsLeft -= 3;
        }
        for (subFrame = 0; subFrame < 4; ++subFrame)
        {
            if (bitsLeft <= 7)
            {
                pitchLags[subFrame] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 7)
                    pitchLags[subFrame] |= (int16_t)((((1 << (7 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 7 - bitsLeft;
                bitsLeft += 25;
            }
            else
            {
                pitchLags[subFrame] = (int16_t)(bitWord & 0x7F);
                bitWord >>= 7;
                bitsLeft -= 7;
            }
            if (bitsLeft <= 2)
            {
                gainIdx[subFrame] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 2)
                    gainIdx[subFrame] |= (int16_t)((((1 << (2 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 2 - bitsLeft;
                bitsLeft += 30;
            }
            else
            {
                gainIdx[subFrame] = (int16_t)(bitWord & 3);
                bitWord >>= 2;
                bitsLeft -= 2;
            }
            if (bitsLeft <= 2)
            {
                phaseIdx[subFrame] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 2)
                    phaseIdx[subFrame] |= (int16_t)((((1 << (2 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 2 - bitsLeft;
                bitsLeft += 30;
            }
            else
            {
                phaseIdx[subFrame] = (int16_t)(bitWord & 3);
                bitWord >>= 2;
                bitsLeft -= 2;
            }
            if (bitsLeft <= 6)
            {
                pulseGainIdx[subFrame] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 6)
                    pulseGainIdx[subFrame] |= (int16_t)((((1 << (6 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 6 - bitsLeft;
                bitsLeft += 26;
            }
            else
            {
                pulseGainIdx[subFrame] = (int16_t)(bitWord & 0x3F);
                bitWord >>= 6;
                bitsLeft -= 6;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 1] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 1] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 1] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 2] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 2] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 2] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 3] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 3] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 3] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 4] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 4] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 4] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 5] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 5] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 5] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 6] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 6] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 6] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 7] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 7] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 7] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 8] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 8] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 8] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 9] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 9] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 9] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 10] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 10] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 10] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 11] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 11] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 11] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
            if (bitsLeft <= 3)
            {
                excitation[13 * subFrame + 12] = (int16_t)(((1 << bitsLeft) - 1) & bitWord);
                cursor += 32;
                bitWord = codec_BitstreamReadDword_5BEF4B(*(uint32_t *)&inputStaging[4 * (ringDwordMask & (cursor >> 5))]);
                if (bitsLeft != 3)
                    excitation[13 * subFrame + 12] |= (int16_t)((((1 << (3 - bitsLeft)) - 1) & bitWord) << bitsLeft);
                bitWord >>= 3 - bitsLeft;
                bitsLeft += 29;
            }
            else
            {
                excitation[13 * subFrame + 12] = (int16_t)(bitWord & 7);
                bitWord >>= 3;
                bitsLeft -= 3;
            }
        }
        --slot->unvoicedRunCounter;
        codec_FrameSynthesize_5BCFC2(slot, lsfIndices, pitchLags, gainIdx, phaseIdx, pulseGainIdx, excitation, outFrame);
    }
    slot->bitstreamCursor = (uint32_t)(32 - bitsLeft + (cursor & 0xFFFFFFE0));
}
