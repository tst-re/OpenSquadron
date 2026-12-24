/**
 * @file snd_dpcm.c
 * @brief Direct-PCM streaming-voice bridge: MMX detection, the per-tick
 *        streaming PreMix / PostMix dispatchers, streaming sample-slot
 *        reset, and direct-PCM play / volume / stop.
 *
 * A streaming speech voice is a looping MMX mixer channel reading the
 * codec PCM ring.
 *
 * Address cluster 0x599DA2..0x59A22F.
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

#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_render.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

extern uint8_t snd_Initialized_6E1940;
void snd_LockMixer_598530(void);
void snd_UnlockMixer_59855B(void);

snd_RingBufDesc snd_BufferDesc_7C1760[64];

/** @brief CPUID-based MMX feature test. */
uint8_t snd_HasMMX_599DA2(int unused) {
    int hasMmx;
    (void)unused;
    __asm {
        mov eax, 1
        cpuid
        and edx, 0x800000
        mov hasMmx, edx
    }
    return hasMmx != 0;
}

void snd_ResetStreamingSampleSlots_599DC0(void)
{
    int i;

    for (i = 0; i < snd_MaxChannels_7DA3A0; ++i)
        snd_BufferDesc_7C1760[i].active = 0;
}

void snd_StreamRingsPostMix_599DF6(void)
{
    int channelIdx;
    unsigned int playPos;

    for (channelIdx = 0; channelIdx < snd_MaxChannels_7DA3A0; ++channelIdx)
    {
        if (snd_BufferDesc_7C1760[channelIdx].active == 1)
        {
            playPos = snd_ChanIface_GetPlayPos_5986FF((uint8_t)channelIdx);
            if (snd_BufferDesc_7C1760[channelIdx].lastReportedPos != playPos)
            {
                if (snd_BufferDesc_7C1760[channelIdx].lastReportedPos >= playPos)
                {
                    if (snd_BufferDesc_7C1760[channelIdx].callback(
                            &snd_BufferDesc_7C1760[channelIdx]
                                 .head[snd_BufferDesc_7C1760[channelIdx].lastReportedPos],
                            snd_BufferDesc_7C1760[channelIdx].lengthSamples
                                - snd_BufferDesc_7C1760[channelIdx].lastReportedPos,
                            snd_BufferDesc_7C1760[channelIdx].head,
                            playPos,
                            snd_BufferDesc_7C1760[channelIdx].callbackCookie))
                    {
                        snd_NoopStreamFlush_598712(
                            &snd_BufferDesc_7C1760[channelIdx]
                                 .head[snd_BufferDesc_7C1760[channelIdx].lastReportedPos],
                            snd_BufferDesc_7C1760[channelIdx].lengthSamples
                                - snd_BufferDesc_7C1760[channelIdx].lastReportedPos);
                        snd_NoopStreamFlush_598712(snd_BufferDesc_7C1760[channelIdx].head, playPos);
                    }
                }
                else if (snd_BufferDesc_7C1760[channelIdx].callback(
                             &snd_BufferDesc_7C1760[channelIdx]
                                  .head[snd_BufferDesc_7C1760[channelIdx].lastReportedPos],
                             playPos - snd_BufferDesc_7C1760[channelIdx].lastReportedPos,
                             NULL,
                             0,
                             snd_BufferDesc_7C1760[channelIdx].callbackCookie))
                {
                    snd_NoopStreamFlush_598712(
                        &snd_BufferDesc_7C1760[channelIdx]
                             .head[snd_BufferDesc_7C1760[channelIdx].lastReportedPos],
                        playPos - snd_BufferDesc_7C1760[channelIdx].lastReportedPos);
                }
            }
            snd_BufferDesc_7C1760[channelIdx].lastReportedPos = playPos;
        }
    }
}

void snd_StreamRingsPreMix_599FBB(void)
{
    int i;

    for (i = 0; i < snd_MaxChannels_7DA3A0; ++i)
    {
        if (snd_BufferDesc_7C1760[i].active == 1)
            snd_RefreshRingWrapTail_598722(snd_BufferDesc_7C1760[i].head,
                                           snd_BufferDesc_7C1760[i].lengthSamples);
    }
}

int __fastcall snd_PlayDirectPcm_59A014(
        uint8_t priority,
        int16_t *pcmHead,
        unsigned int sampleCount,
        unsigned int sampleRate,
        uint8_t vol1,
        uint8_t vol2,
        uint8_t vol3,
        uint8_t vol4,
        int chunkCallback,
        int callbackCookie)
{
    double v10;
    uint16_t v11;
    snd_SampleDesc sampleDesc;
    int channelIdx;

    if (!snd_Initialized_6E1940)
        return -1;
    snd_LockMixer_598530();
    channelIdx = snd_AllocStreamSlot_58DF10(priority);
    if (channelIdx != -1)
    {
        snd_BufferDesc_7C1760[channelIdx].head = pcmHead;
        snd_BufferDesc_7C1760[channelIdx].lengthSamples = (int)sampleCount;
        snd_BufferDesc_7C1760[channelIdx].callback = (snd_RingChunkCallback)(intptr_t)chunkCallback;
        snd_BufferDesc_7C1760[channelIdx].active = 1;
        snd_BufferDesc_7C1760[channelIdx].lastReportedPos = 0;
        snd_BufferDesc_7C1760[channelIdx].callbackCookie = callbackCookie;
        sampleDesc.rateAndRootKey = (int32_t)(sampleRate | 0x400000);
        sampleDesc.dataBase = (int32_t)(intptr_t)pcmHead;
        sampleDesc.startSample = 0;
        sampleDesc.endSample = sampleCount;
        sampleDesc.loopStartSample = 0;
        sampleDesc.loopLength = (int32_t)sampleCount;
        sampleDesc.sampleFormat = 0;
        snd_ChanIface_LoadSample_5985A1((uint8_t)channelIdx, &sampleDesc, 1);
        v10 = (double)sampleRate / (double)snd_MixFrequency_7DE90C;
        /* ftol to a 32-bit int, low word kept. */
        v11 = (uint16_t)(int32_t)(v10 * 4096.0);
        snd_ChanIface_SetPitch_598654((uint8_t)channelIdx, v11);
        snd_ChanIface_SetVolume_59866F((uint8_t)channelIdx, (unsigned int)vol1 << 16,
                                       (unsigned int)vol2 << 16, vol3 << 16, vol4 << 16);
        snd_ChanIface_KickVoice_598621((uint8_t)channelIdx);
    }
    snd_UnlockMixer_59855B();
    return channelIdx;
}

int __fastcall snd_PcmBufferBytes_59A162(int sampleBufferSize)
{
    return 2 * sampleBufferSize + 8;
}

void __fastcall snd_DirectPcmSetVolumeLocked_59A174(
        int channelIdx,
        uint8_t vol1,
        uint8_t vol2,
        uint8_t vol3,
        uint8_t vol4)
{
    if (snd_Initialized_6E1940)
    {
        if (channelIdx != -1)
        {
            snd_LockMixer_598530();
            snd_ChanIface_SetVolume_59866F((uint8_t)channelIdx, (unsigned int)vol1 << 16,
                                           (unsigned int)vol2 << 16, vol3 << 16, vol4 << 16);
            snd_UnlockMixer_59855B();
        }
    }
}

void __fastcall snd_StopDirectPcm_59A1DB(int slotIdx)
{
    if (snd_Initialized_6E1940)
    {
        snd_LockMixer_598530();
        if (snd_BufferDesc_7C1760[slotIdx].active == 1)
        {
            snd_BufferDesc_7C1760[slotIdx].active = 0;
            snd_FreeStreamSlot_58DFAE(slotIdx);
        }
        snd_UnlockMixer_59855B();
    }
}
