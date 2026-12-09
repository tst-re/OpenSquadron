/**
 * @file snd_stream.c
 * @brief Speech stream manager: 8-slot stream pool, speech-bank caching,
 *        slot open / handle allocation / close, the hal-timer stream pump,
 *        the mixer ring callback, and subsystem init / shutdown.
 *
 * Heap substitutions (this is the snd lib; the stream buffers use the CRT):
 *   - gsys_Malloc_5846F0(size, 0)        -> malloc(size)
 *   - gsys_free_584960(p)                -> free(p)
 *
 * Threads and locks: snd_StreamFrameHook_59D622 runs on the hal 10 ms winmm
 * hook timer thread and holds snd_StreamSemaphore_702AE8 directly
 * (snd_StreamLock_59D97B / snd_StreamUnlock_59D98E). The game-thread API takes
 * the same semaphore through the re-entrant snd_StreamCodecLock_59D2C1 /
 * snd_StreamCodecUnlock_59D2EE (depth counter snd_StreamCodecLockDepth_702AF0,
 * not atomic). snd_StreamMixCallback_59D91C runs on the mixer thread without a
 * stream lock. Lock order: stream semaphore, then the mixer lock.
 *
 * Address cluster 0x59D0B0..0x59DC05.
 *
 * Original source file: snd.c (binary).
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "snd/snd_3d.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_types.h"
#include "snd/snd_vm.h"

extern void __fastcall hal_UnregisterHook_57C730(void (*callback)(void));
extern void __stdcall gsys_free_584960(void *ptr);
extern char __fastcall hal_RegisterHook_57C700(void (*callback)(void));

/*
 * Load-image note: the zero-initialised globals below whose EXE virtual
 * addresses are at or past the .data section's raw-data end (0x645C00) are
 * zero-filled by the loader at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */

void          *snd_NextStreamHandle_6E1BA0;

snd_StreamSlot snd_StreamSlots_6E1BA8[8];

HANDLE snd_StreamSemaphore_702AE8;

/* Never written: the bank is owned and freed by the speech module. */
uint8_t snd_StreamFormatExternalAlloc_702AEC = 0;

uint8_t        snd_StreamCodecInitialized_702AED;

int            snd_StreamCodecLockDepth_702AF0;

uint32_t      *snd_StreamBankOffsets_7DF128;

uint8_t       *snd_StreamBankBase_7DF12C;

uint32_t       snd_StreamBankEntryCount_7DF130;

void *__fastcall snd_StreamCodecOpen_59D0B0(unsigned int entryIdx, unsigned int sampleRate,
                                            uint8_t channelHint, uint8_t vol1, uint8_t vol2,
                                            uint8_t vol3, uint8_t vol4)
{
    unsigned int pcmBytes;
    unsigned int tocEntry;
    int32_t *ringBase;
    unsigned int ringSamples;
    int lockToken;
    int slotIdx;
    snd_StreamSlot *slot;

    if (snd_StreamCodecInitialized_702AED)
    {
        lockToken = snd_StreamCodecLock_59D2C1();
        if (entryIdx < snd_StreamBankEntryCount_7DF130)
        {
            for (slotIdx = 0; slotIdx < 8 && snd_StreamSlots_6E1BA8[slotIdx].state; ++slotIdx)
                ;
            if (slotIdx != 8)
            {
                slot = &snd_StreamSlots_6E1BA8[slotIdx];
                if (!sampleRate)
                    sampleRate = snd_BSwap32_59D273(snd_StreamBankOffsets_7DF128[entryIdx]) >> 24 != 0
                                     ? 16000u : 8000u;
                slot->channelHint = channelHint;
                slot->sampleRate = sampleRate;
                slot->vol1 = vol1;
                slot->vol2 = vol2;
                slot->vol3 = vol3;
                slot->vol4 = vol4;
                slot->bufferSize = 160 * ((8 * sampleRate / 0x1E + 159) / 0xA0);
                pcmBytes = (unsigned int)snd_PcmBufferBytes_59A162((int)slot->bufferSize);
                slot->pcmBuffer = malloc(pcmBytes); /* gsys_Malloc_5846F0(pcmBytes, 0) */
                if (slot->pcmBuffer)
                {
                    ringSamples = slot->bufferSize;
                    ringBase = (int32_t *)slot->pcmBuffer;
                    tocEntry = snd_BSwap32_59D273(snd_StreamBankOffsets_7DF128[entryIdx]);
                    codec_StreamSlotInit_5BC4C9(slot, &snd_StreamBankBase_7DF12C[tocEntry & 0xFFFFFF],
                                                ringBase, ringSamples);
                    slot->mixerHandle = -1;
                    slot->state = 1;
                    snd_StreamCodecUnlock_59D2EE(lockToken);
                    return snd_AllocateStreamHandle_59D320(slotIdx);
                }
            }
        }
        snd_StreamCodecUnlock_59D2EE(lockToken);
    }
    return (void *)-1;
}

uint32_t __fastcall snd_BSwap32_59D273(uint32_t x)
{
    return (x << 24) | ((x << 8) & 0xFF0000) | ((x >> 8) & 0xFF00) | ((x >> 24) & 0xFF);
}

int snd_StreamCodecLock_59D2C1(void)
{
    if (!snd_StreamCodecLockDepth_702AF0)
        WaitForSingleObject(snd_StreamSemaphore_702AE8, 0xFFFFFFFF);
    ++snd_StreamCodecLockDepth_702AF0;
    return 0;
}

void __fastcall snd_StreamCodecUnlock_59D2EE(int lockToken)
{
    (void)lockToken;
    if (!--snd_StreamCodecLockDepth_702AF0)
        ReleaseSemaphore(snd_StreamSemaphore_702AE8, 1, 0);
}

void *__fastcall snd_AllocateStreamHandle_59D320(int slotIdx)
{
    unsigned int otherIdx;

    while (1)
    {
        for (otherIdx = 0;
             otherIdx < 8
             && (!snd_StreamSlots_6E1BA8[otherIdx].state
                 || otherIdx == (unsigned int)slotIdx
                 || snd_StreamSlots_6E1BA8[otherIdx].streamHandle != snd_NextStreamHandle_6E1BA0);
             ++otherIdx)
        {
            ;
        }
        if (otherIdx == 8)
            break;
        snd_NextStreamHandle_6E1BA0 = (void *)((uintptr_t)snd_NextStreamHandle_6E1BA0 + 1);
        if ((uintptr_t)snd_NextStreamHandle_6E1BA0 == (uintptr_t)-1)
            snd_NextStreamHandle_6E1BA0 = 0;
    }
    snd_StreamSlots_6E1BA8[slotIdx].streamHandle = snd_NextStreamHandle_6E1BA0;
    snd_NextStreamHandle_6E1BA0 = (void *)((uintptr_t)snd_NextStreamHandle_6E1BA0 + 1);
    if ((uintptr_t)snd_NextStreamHandle_6E1BA0 == (uintptr_t)-1)
        snd_NextStreamHandle_6E1BA0 = 0;
    return snd_StreamSlots_6E1BA8[slotIdx].streamHandle;
}

bool __fastcall snd_StreamCodecClose_59D3FA(void *streamHandle)
{
    int slotIdx;
    int lockToken;

    if (streamHandle == (void *)-1)
        return 0;
    if (!snd_StreamCodecInitialized_702AED)
        return 0;
    slotIdx = snd_StreamSlotByHandle_59D447(streamHandle);
    if (slotIdx == -1)
        return 0;
    lockToken = snd_StreamCodecLock_59D2C1();
    snd_StreamCodecCloseSlot_59D49F(slotIdx);
    snd_StreamCodecUnlock_59D2EE(lockToken);
    return 1;
}

int __fastcall snd_StreamSlotByHandle_59D447(void *streamHandle)
{
    unsigned int slotIdx;

    for (slotIdx = 0; slotIdx < 8; ++slotIdx)
    {
        if (snd_StreamSlots_6E1BA8[slotIdx].state
            && snd_StreamSlots_6E1BA8[slotIdx].streamHandle == streamHandle)
            return (int)slotIdx;
    }
    return -1;
}

void __fastcall snd_StreamCodecCloseSlot_59D49F(int slotIdx)
{
    uint8_t state;

    state = snd_StreamSlots_6E1BA8[slotIdx].state;
    if (state == 1)
    {
        free(snd_StreamSlots_6E1BA8[slotIdx].pcmBuffer); /* gsys_free_584960 */
        snd_StreamSlots_6E1BA8[slotIdx].state = 0;
    }
    else if (state == 2)
    {
        codec_StreamSignalEndOfStream_5BCAEC(&snd_StreamSlots_6E1BA8[slotIdx]);
        snd_StreamSlots_6E1BA8[slotIdx].state = 3;
        snd_StreamSlots_6E1BA8[slotIdx].postRollCounter = 4;
    }
}

bool __fastcall snd_IsSoundActive_59D527(void *streamHandle)
{
    int slotIdx;

    if (!snd_StreamCodecInitialized_702AED)
        return 0;
    slotIdx = snd_StreamSlotByHandle_59D447(streamHandle);
    return slotIdx != -1 && snd_StreamSlots_6E1BA8[slotIdx].state != 0;
}

bool __fastcall snd_StreamCodecSetVolume_59D56F(void *streamHandle, uint8_t vol1, uint8_t vol2,
                                                uint8_t vol3, uint8_t vol4)
{
    int slotIdx;
    int lockToken;

    if (!snd_StreamCodecInitialized_702AED)
        return 0;
    slotIdx = snd_StreamSlotByHandle_59D447(streamHandle);
    if (slotIdx == -1)
        return 0;
    lockToken = snd_StreamCodecLock_59D2C1();
    if (snd_StreamSlots_6E1BA8[slotIdx].mixerHandle != -1)
        snd_DirectPcmSetVolumeLocked_59A174(snd_StreamSlots_6E1BA8[slotIdx].mixerHandle, vol1, vol2,
                                            vol3, vol4);
    snd_StreamSlots_6E1BA8[slotIdx].vol2 = vol2;
    snd_StreamSlots_6E1BA8[slotIdx].vol3 = vol3;
    snd_StreamSlots_6E1BA8[slotIdx].vol1 = vol1;
    snd_StreamCodecUnlock_59D2EE(lockToken);
    return 1;
}

void snd_StreamFrameHook_59D622(void)
{
    uint8_t state;
    int slotIdx;

    if (snd_StreamCodecInitialized_702AED)
    {
        snd_StreamLock_59D97B();
        for (slotIdx = 0; slotIdx < 8; ++slotIdx)
        {
            if (snd_StreamSlots_6E1BA8[slotIdx].state)
            {
                codec_StreamAdvance_5BC5C7(&snd_StreamSlots_6E1BA8[slotIdx]);
                state = snd_StreamSlots_6E1BA8[slotIdx].state;
                switch (state)
                {
                    case 1u:
                        if (snd_StreamSlots_6E1BA8[slotIdx].codecStage == 2)
                        {
                            /* 160.0f * framesRemaining / (int)rate (fidiv m32int). */
                            snd_StreamSlots_6E1BA8[slotIdx].durationSec =
                                (float)((double)snd_StreamSlots_6E1BA8[slotIdx].framesRemaining
                                        * 160.0
                                        / (double)(int)snd_StreamSlots_6E1BA8[slotIdx].sampleRate);
                            snd_StreamSlots_6E1BA8[slotIdx].playbackPos = 0;
                            snd_StreamSlots_6E1BA8[slotIdx].state = 2;
                            codec_StreamSignalPlaying_5BCAC8(&snd_StreamSlots_6E1BA8[slotIdx]);
                            snd_StreamSlots_6E1BA8[slotIdx].mixerHandle = snd_PlayDirectPcm_59A014(
                                snd_StreamSlots_6E1BA8[slotIdx].channelHint,
                                (int16_t *)snd_StreamSlots_6E1BA8[slotIdx].pcmBuffer,
                                snd_StreamSlots_6E1BA8[slotIdx].bufferSize,
                                snd_StreamSlots_6E1BA8[slotIdx].sampleRate,
                                snd_StreamSlots_6E1BA8[slotIdx].vol1,
                                snd_StreamSlots_6E1BA8[slotIdx].vol2,
                                snd_StreamSlots_6E1BA8[slotIdx].vol3,
                                snd_StreamSlots_6E1BA8[slotIdx].vol4,
                                (int)(intptr_t)snd_StreamMixCallback_59D91C,
                                slotIdx);
                            if (snd_StreamSlots_6E1BA8[slotIdx].mixerHandle == -1)
                            {
                                codec_StreamSignalEndOfStream_5BCAEC(&snd_StreamSlots_6E1BA8[slotIdx]);
                                free(snd_StreamSlots_6E1BA8[slotIdx].pcmBuffer); /* gsys_free */
                                snd_StreamSlots_6E1BA8[slotIdx].state = 0;
                            }
                        }
                        break;
                    case 2u:
                        if (snd_StreamSlots_6E1BA8[slotIdx].codecStage == 4)
                        {
                            snd_StreamSlots_6E1BA8[slotIdx].state = 3;
                            snd_StreamSlots_6E1BA8[slotIdx].postRollCounter = 4;
                        }
                        break;
                    case 3u:
                        if (snd_StreamSlots_6E1BA8[slotIdx].postRollCounter)
                        {
                            if (snd_StreamSlots_6E1BA8[slotIdx].postRollCounter == 2)
                            {
                                snd_StopDirectPcm_59A1DB(snd_StreamSlots_6E1BA8[slotIdx].mixerHandle);
                                snd_StreamSlots_6E1BA8[slotIdx].mixerHandle = -1;
                            }
                            --snd_StreamSlots_6E1BA8[slotIdx].postRollCounter;
                        }
                        else
                        {
                            free(snd_StreamSlots_6E1BA8[slotIdx].pcmBuffer); /* gsys_free */
                            snd_StreamSlots_6E1BA8[slotIdx].state = 0;
                        }
                        break;
                    default:
                        break;
                }
            }
        }
        snd_StreamUnlock_59D98E();
    }
}

uint8_t __fastcall snd_StreamMixCallback_59D91C(int16_t *region1, unsigned int region1Samples,
                                                int16_t *region2, unsigned int region2Samples,
                                                int slotIdx)
{
    (void)region1;
    (void)region2;
    if (snd_StreamCodecInitialized_702AED)
    {
        codec_StreamLockChunk_5BCA11(&snd_StreamSlots_6E1BA8[slotIdx],
                                     region2Samples + region1Samples);
        snd_StreamSlots_6E1BA8[slotIdx].playbackPos += region2Samples + region1Samples;
    }
    return 0;
}

void snd_StreamLock_59D97B(void)
{
    WaitForSingleObject(snd_StreamSemaphore_702AE8, 0xFFFFFFFF);
}

void snd_StreamUnlock_59D98E(void)
{
    ReleaseSemaphore(snd_StreamSemaphore_702AE8, 1, 0);
}

float __fastcall snd_StreamGetPosition_59D9A3(void *streamHandle, float *outDurationSec)
{
    int slotIdx;
    int lockToken;
    float positionSec;

    if (streamHandle == (void *)-1)
        return 0.0f;
    if (!snd_StreamCodecInitialized_702AED)
        return 0.0f;
    slotIdx = snd_StreamSlotByHandle_59D447(streamHandle);
    if (slotIdx == -1)
        return 0.0f;
    lockToken = snd_StreamCodecLock_59D2C1();
    if (snd_StreamSlots_6E1BA8[slotIdx].state == 2)
        /* x87: u32 zero-extended (fild m64) / (int)rate (fidiv m32int). */
        positionSec = (float)((double)snd_StreamSlots_6E1BA8[slotIdx].playbackPos
                              / (double)(int)snd_StreamSlots_6E1BA8[slotIdx].sampleRate);
    else
        positionSec = 0.0f;
    *outDurationSec = snd_StreamSlots_6E1BA8[slotIdx].durationSec;
    snd_StreamCodecUnlock_59D2EE(lockToken);
    return positionSec;
}

bool __fastcall snd_StreamCacheFormat_59DA6A(void *speechBank, int threadIndex)
{
    (void)threadIndex;
    if (!snd_StreamCodecInitialized_702AED)
        return 0;
    snd_StreamBankBase_7DF12C = (uint8_t *)speechBank;
    snd_StreamBankOffsets_7DF128 = (uint32_t *)((uint8_t *)speechBank + 4);
    snd_StreamBankEntryCount_7DF130 = snd_BSwap32_59D273(*(uint32_t *)speechBank);
    return 1;
}

void snd_StreamInit_59DAAF(void)
{
    int slotIdx;

    snd_StreamBankOffsets_7DF128 = 0;
    for (slotIdx = 0; slotIdx < 8; ++slotIdx)
    {
        codec_StreamSlotInit_5BC4C9(&snd_StreamSlots_6E1BA8[slotIdx], 0, 0, 0);
        snd_StreamSlots_6E1BA8[slotIdx].state = 0;
    }
    snd_StreamCreateSemaphore_59DB25();
    hal_RegisterHook_57C700(snd_StreamFrameHook_59D622);
    snd_StreamCodecInitialized_702AED = 1;
    snd_NextStreamHandle_6E1BA0 = 0;
}

void snd_StreamCreateSemaphore_59DB25(void)
{
    snd_StreamSemaphore_702AE8 = CreateSemaphoreA(0, 1, 1, 0);
}

void snd_StreamWaitIdle_59DB3D(void)
{
    int slotIdx;

    do
    {
        for (slotIdx = 0; slotIdx < 8 && !snd_StreamSlots_6E1BA8[slotIdx].state; ++slotIdx)
            ;
    } while (slotIdx != 8);
}

void snd_StreamShutdown_59DB7C(void)
{
    int lockToken;
    int slotIdx;

    lockToken = snd_StreamCodecLock_59D2C1();
    for (slotIdx = 0; slotIdx < 8; ++slotIdx)
        snd_StreamCodecCloseSlot_59D49F(slotIdx);
    snd_StreamCodecUnlock_59D2EE(lockToken);
    snd_StreamWaitIdle_59DB3D();
    snd_StreamCodecInitialized_702AED = 0;
    hal_UnregisterHook_57C730(snd_StreamFrameHook_59D622);
    if (snd_StreamBankOffsets_7DF128 && snd_StreamFormatExternalAlloc_702AEC)
        gsys_free_584960(snd_StreamBankOffsets_7DF128);
    snd_StreamCloseSemaphore_59DBF4();
}

void snd_StreamCloseSemaphore_59DBF4(void)
{
    CloseHandle(snd_StreamSemaphore_702AE8);
}
