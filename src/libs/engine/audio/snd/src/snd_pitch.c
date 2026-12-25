/**
 * @file snd_pitch.c
 * @brief Vec / matrix math used by the 3D solver and the pitch helpers:
 *        note -> pitch ratio, pitch snap, transpose and pitch-bend
 *        lookups.
 *
 * Original source file: snd.c (binary).
 */

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_vm.h"

/* The byte-exact Q20 note-transpose ratio LUTs. */
#include "snd_pitchtables.inc"

#include "snd_pitchbendlut.inc"

/* Last entry of the transpose tables. */
#define SND_MAX_TRANSPOSE 127

unsigned int snd_MixFrequency_6E1B74 = 32000;

/** @brief Affine 4x3 transform of a 3D point: out = M_rot*in + T. 0x5987A0. */
void __fastcall snd_TransformPoint4x3_5987A0(const math_matrix4x3 *matrix,
                                             const math_vec3 *inputPoint,
                                             math_vec3 *outputPoint) {
    outputPoint->x = matrix->m[0] * inputPoint->x + matrix->m[1] * inputPoint->y +
                     matrix->m[2] * inputPoint->z + matrix->m[9];
    outputPoint->y = matrix->m[3] * inputPoint->x + matrix->m[4] * inputPoint->y +
                     matrix->m[5] * inputPoint->z + matrix->m[10];
    outputPoint->z = matrix->m[6] * inputPoint->x + matrix->m[7] * inputPoint->y +
                     matrix->m[8] * inputPoint->z + matrix->m[11];
}

/** @brief Normalize a vec3 in place; return its original magnitude. 0x598849. */
float __fastcall snd_Vec3Normalize_598849(math_vec3 *vec) {
    float x;
    float v4;

    x = vec->x * vec->x + vec->y * vec->y + vec->z * vec->z;
    v4 = snd_FloatSqrt_598B3F(x);
    vec->x = vec->x / v4;
    vec->y = vec->y / v4;
    vec->z = vec->z / v4;
    return v4;
}

/** @brief Vec3 cross product: result = a x b. Original 0x5988B9. */
void __fastcall snd_Vec3Cross_5988B9(math_vec3 *result, const math_vec3 *a, const math_vec3 *b) {
    result->x = a->y * b->z - a->z * b->y;
    result->y = a->z * b->x - a->x * b->z;
    result->z = a->x * b->y - a->y * b->x;
}

/** @brief Invert an affine 4x3 transform (adjugate / det). Original 0x598926. */
void __fastcall snd_InvertMatrix4x3_598926(math_matrix4x3 *outInverse,
                                           const math_matrix4x3 *inMatrix) {
    double v2;
    float v3;
    float v4;
    float v5;
    float v6;

    v6 = inMatrix->m[4] * inMatrix->m[8] - inMatrix->m[7] * inMatrix->m[5];
    v5 = -(inMatrix->m[3] * inMatrix->m[8] - inMatrix->m[6] * inMatrix->m[5]);
    v4 = inMatrix->m[3] * inMatrix->m[7] - inMatrix->m[6] * inMatrix->m[4];
    v2 = 1.0 / (v6 * inMatrix->m[0] + v5 * inMatrix->m[1] + v4 * inMatrix->m[2]);
    v3 = (float)v2;
    outInverse->m[0] = (float)(v2 * v6);
    outInverse->m[3] = v3 * v5;
    outInverse->m[6] = v3 * v4;
    outInverse->m[1] = -v3 * (inMatrix->m[1] * inMatrix->m[8] - inMatrix->m[7] * inMatrix->m[2]);
    outInverse->m[4] = (inMatrix->m[0] * inMatrix->m[8] - inMatrix->m[6] * inMatrix->m[2]) * v3;
    outInverse->m[7] = -v3 * (inMatrix->m[0] * inMatrix->m[7] - inMatrix->m[6] * inMatrix->m[1]);
    outInverse->m[2] = (inMatrix->m[1] * inMatrix->m[5] - inMatrix->m[4] * inMatrix->m[2]) * v3;
    outInverse->m[5] = -v3 * (inMatrix->m[0] * inMatrix->m[5] - inMatrix->m[3] * inMatrix->m[2]);
    outInverse->m[8] = (inMatrix->m[0] * inMatrix->m[4] - inMatrix->m[3] * inMatrix->m[1]) * v3;
    outInverse->m[9] = -inMatrix->m[9] * outInverse->m[0] - inMatrix->m[10] * outInverse->m[1] -
                       inMatrix->m[11] * outInverse->m[2];
    outInverse->m[10] = -inMatrix->m[9] * outInverse->m[3] - inMatrix->m[10] * outInverse->m[4] -
                        inMatrix->m[11] * outInverse->m[5];
    outInverse->m[11] = -inMatrix->m[9] * outInverse->m[6] - inMatrix->m[10] * outInverse->m[7] -
                        inMatrix->m[11] * outInverse->m[8];
}

/** @brief Float square root (float-precision libm wrapper). Original 0x598B3F. */
float snd_FloatSqrt_598B3F(float x) {
    return (float)sqrt(x);
}

unsigned int snd_NoteToPitchRatio_598B60(uint8_t note, unsigned int lookupCtx) {
    unsigned int ctx = lookupCtx ? lookupCtx : 0x40005622u;
    uint8_t baseNote = (uint8_t)(ctx >> 24);
    unsigned int baseRate = ctx & 0xFFFFFF;
    unsigned int semitones = note >= baseNote ? note - baseNote : baseNote - note;
    unsigned int ratioQ20;
    unsigned int targetRate;

    /* Guard: a macro can move the key out of 0 to 127, and the tables have 128 entries. */
    if (semitones > SND_MAX_TRANSPOSE)
    {
        semitones = SND_MAX_TRANSPOSE;
    }

    if (note >= baseNote)
    {
        ratioQ20 = snd_PitchTransposeUpLut_63F510[semitones];
    }
    else
    {
        ratioQ20 = snd_PitchTransposeDownLut_63F710[semitones];
    }

    targetRate = (unsigned int)(((uint64_t)ratioQ20 * (uint64_t)baseRate) >> 20);
    return snd_RateToQ12PitchRatio_599249(targetRate);
}

unsigned int snd_RateToQ12PitchRatio_599249(unsigned int sampleRate)
{
    uint64_t v1 = (uint64_t)sampleRate << 13;
    unsigned int result = ((unsigned int)(v1 / snd_MixFrequency_6E1B74) + 1) >> 1;

    if (result > 0x4000)
    {
        return 0x4000;
    }

    return result;
}

int snd_PitchSemitoneUp_598BBB(uint16_t inputPitch) {
    return (int)((1102736LL * inputPitch) >> 20);
}

int snd_PitchSemitoneDown_598BD2(uint16_t inputPitch) {
    return (int)((989724LL * inputPitch) >> 20);
}

int snd_PitchTransposeUp_598BE9(uint16_t inputPitch, int semitoneOffset) {
    return (int)(((uint64_t)snd_PitchTransposeUpLut_63F510[semitoneOffset] * inputPitch) >> 20);
}

int snd_PitchTransposeDown_598C06(uint16_t inputPitch, int semitoneOffset) {
    return (int)(((uint64_t)snd_PitchTransposeDownLut_63F710[semitoneOffset] * inputPitch) >> 20);
}

void snd_PitchBendUp_598C23(uint16_t phaseSubunit, unsigned int *pCurr, unsigned int *pNext,
                            uint16_t inputPitch) {
    const unsigned int *v4 = &snd_PitchBendUpLut_63F910[phaseSubunit % 768u];
    unsigned int sh = phaseSubunit / 768u;
    /* shl eax, cl: the CPU masks the count to 5 bits. */
    *pCurr = (unsigned int)(((uint64_t)*v4 * inputPitch) >> 20) << (sh & 31);
    *pNext = (unsigned int)(((uint64_t)v4[1] * inputPitch) >> 20) << (sh & 31);
}

void snd_PitchBendDown_598C7E(uint16_t phaseSubunit, unsigned int *pCurr, unsigned int *pNext,
                              uint16_t inputPitch) {
    const unsigned int *v4 = &snd_PitchBendDownLut_640514[phaseSubunit % 0x300u];
    unsigned int sh = phaseSubunit / 0x300u;
    /* shr eax, cl: the CPU masks the count to 5 bits. */
    *pCurr = (unsigned int)(((uint64_t)*v4 * inputPitch) >> 20) >> (sh & 31);
    *pNext = (unsigned int)(((uint64_t)v4[1] * inputPitch) >> 20) >> (sh & 31);
}
