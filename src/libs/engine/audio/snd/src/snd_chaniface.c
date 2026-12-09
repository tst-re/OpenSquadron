/**
 * @file snd_chaniface.c
 * @brief Recursive mixer lock and the chan-iface shims between the VM and
 *        the channel dispatch layer, plus small no-op hooks and the ring
 *        wrap-tail refresh.
 *
 * The VM opcodes talk to the mixer through a 3-level indirection:
 *   VM op -> snd_ChanIface_X_598xxx -> snd_ChannelX_59Axxx (FPU/MMX
 *   dispatch on snd_MixPath_6E1B98) -> snd_MmxChannelX / snd_FpuChannelX.
 *
 * Address cluster 0x598530..0x59879F.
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
#include "snd/snd_render.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

/*
 * Load-image note: the zero-initialised globals below whose EXE virtual
 * addresses are at or past the .data section's raw-data end (0x645C00) are
 * zero-filled by the loader at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */

/** Game-thread nesting depth of snd_LockMixer_598530 (not per thread). */
int snd_MixLockCount_6E19B0;

/** FPU-path reverb enable byte; written only by snd_SetFpuReverbEnable_5986DC. */
uint8_t snd_FpuReverbEnable_6E1B91 = 0;

void snd_LockMixer_598530(void) {
    if (!snd_MixLockCount_6E19B0 && snd_MixSemaphore_6E195C != NULL) {
        WaitForSingleObject(snd_MixSemaphore_6E195C, INFINITE);
    }
    ++snd_MixLockCount_6E19B0;
}

void snd_UnlockMixer_59855B(void) {
    if (!--snd_MixLockCount_6E19B0 && snd_MixSemaphore_6E195C != NULL) {
        ReleaseSemaphore(snd_MixSemaphore_6E195C, 1, NULL);
    }
}

char __fastcall snd_ChanIface_IsActive_598587(uint8_t channelIdx) {
    return snd_ChannelIsActive_59A279(channelIdx);
}

/** @brief Always returns 0 (no streaming backend busy state); checked by snd_PollMixer_593788. */
char snd_StreamingBusyStub_59859A(void) {
    return 0;
}

void __fastcall snd_ChanIface_LoadSample_5985A1(uint8_t channelIdx,
                                                const snd_SampleDesc *sampleDesc,
                                                char resetEnv) {
    snd_ChannelLoadSample_59A3BC(channelIdx, sampleDesc, (uint8_t)resetEnv);
}

void __fastcall snd_ChanIface_StopSample_5985C2(uint8_t channelIdx, char enterRelease) {
    snd_ChannelSetReleaseTime_59A372(channelIdx, 0x11u);
    if (enterRelease) {
        snd_ChannelEnterRelease_59A624(channelIdx);
    }
}

void __fastcall snd_ChanIface_ReleaseTail_5985F3(uint8_t channelIdx) {
    snd_ChannelReleaseTail_59A594(channelIdx);
}

void __fastcall snd_ChanIface_SetEnvelope_598606(uint8_t channelIdx,
                                                 const snd_EnvelopePacket *envelope) {
    snd_ChannelSetEnvelope_59A2C9(channelIdx, envelope);
}

void __fastcall snd_ChanIface_KickVoice_598621(uint8_t channelIdx) {
    snd_ChannelKickVoice_59A545(channelIdx, 1u);
}

void __fastcall snd_ChanIface_StopVoice_598636(uint8_t channelIdx) {
    snd_ChannelStopVoice_59A5DC(channelIdx);
}

/** @brief Empty chan-iface hook. */
void __fastcall snd_null_598649(unsigned int voiceIdx) {
    (void)voiceIdx;
}

void __fastcall snd_ChanIface_SetPitch_598654(uint8_t channelIdx, uint16_t pitchQ4) {
    snd_ChannelSetPitch_59A4D4(channelIdx, pitchQ4);
}

void __fastcall snd_ChanIface_SetVolume_59866F(uint8_t channelIdx, unsigned int vol,
                                               unsigned int pan, int aux1, int aux2) {
    snd_ChannelSetVolume_59A66C(channelIdx, (int)vol, (int)pan, aux1, aux2);
}

void __fastcall snd_ChanIface_StopIfActive_598698(uint8_t channelIdx) {
    if (snd_ChannelIsActive_59A279(channelIdx)) {
        snd_ChannelSetReleaseTime_59A372(channelIdx, 0x11u);
        snd_ChannelEnterRelease_59A624(channelIdx);
    }
}

void __fastcall snd_ChanIface_Clear_5986C9(uint8_t channelIdx) {
    snd_ChannelClear_59A999(channelIdx);
}

void __fastcall snd_SetFpuReverbEnable_5986DC(char enable) {
    snd_FpuReverbEnable_6E1B91 = (uint8_t)enable;
}

void __fastcall snd_NoopShutdownHook_5986EF(int arg) {
    (void)arg;
}

void snd_NoopTickInner_5986FA(void) {
}

unsigned int __fastcall snd_ChanIface_GetPlayPos_5986FF(uint8_t channelIdx) {
    return snd_ChannelGetPlayPos_59A9D9(channelIdx);
}

void __fastcall snd_NoopStreamFlush_598712(int16_t *data, unsigned int sampleCount) {
    (void)data;
    (void)sampleCount;
}

void __fastcall snd_RefreshRingWrapTail_598722(int16_t *ring, int lengthSamples) {
    ring[lengthSamples] = *ring;
    ring[lengthSamples + 1] = ring[1];
    ring[lengthSamples + 2] = ring[2];
    ring[lengthSamples + 3] = ring[3];
}

void *__fastcall snd_TranslateSampleAddr_59877E(void *samplePool) {
    return samplePool;
}

void __fastcall snd_SetOutputPaused_59878C(char paused) {
    snd_OutputPaused_6E1964 = paused;
}
