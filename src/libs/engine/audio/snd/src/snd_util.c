/**
 * @file snd_util.c
 * @brief Small shared helpers: buffer alloc / free, the LCG random generator,
 *        the quarter-sine LFO lookup and the tempo-scalar publish / lookup.
 *
 * Address cluster 0x58B990..0x58BB0E.
 *
 * Original source file: snd.c (binary).
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_device.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

#include "snd_sinelut.inc"

unsigned int snd_LcgState_63EC04 = 1;

unsigned int snd_TempoScalarTable_6E18E8[9];

/** @brief Allocate a heap buffer (thin wrapper over libc malloc). */
void *__fastcall snd_AllocBuffer_58B990(size_t size) {
    return malloc(size);
}

/** @brief Free a heap buffer (thin wrapper over libc free). */
void __fastcall snd_FreeBuffer_58B9A7(void *buffer) {
    free(buffer);
}

/** @brief 32-bit linear-congruential PRNG step. */
unsigned int snd_RandomU32_58B9BE(void) {
    snd_LcgState_63EC04 *= 0xA8351D63u;
    return snd_LcgState_63EC04 >> 6;
}

int16_t __fastcall snd_LfoLut_58B9DB(int phase) {
    int idx = phase & 0x3FF;
    switch ((phase >> 10) & 3) {
    case 0:
        return snd_QuarterSineLut_63EC08[idx];
    case 1:
        return snd_QuarterSineLut_63EC08[1023 - idx];
    case 2:
        return (int16_t)-snd_QuarterSineLut_63EC08[idx];
    default:
        return (int16_t)-snd_QuarterSineLut_63EC08[1023 - idx];
    }
}

void __fastcall snd_PublishTempoToMixer_58BA8F(int tempoByte, uint8_t variant) {
    uint8_t v2 = variant;
    if (variant == 255) {
        v2 = 8;
    }
    snd_TempoScalarTable_6E18E8[v2] = 1536 * (unsigned int)tempoByte / 0xF0u;
}

unsigned int __fastcall snd_LookupTempoScalar_58BAD4(snd_Voice *obj) {
    int keygroupVariant;

    if (obj->keygroupVariant == 255) {
        keygroupVariant = 8;
    } else {
        keygroupVariant = obj->keygroupVariant;
    }
    return snd_TempoScalarTable_6E18E8[keygroupVariant];
}
