/**
 * @file snd.c
 * @brief scoundrel_api snd group: the faithful MusyX song renderer and the speech (ACELP) decoder behind a flat C ABI.
 *
 * The group owns the AudioGroup file buffers (proj/pool/sdir/samp), a copy of the active .SNG and the packed speech
 * resource, keeping them alive for the lifetime of a render -- the registry and the active song page hold raw pointers
 * into them. Single-instance, not thread-safe; scoundrel_snd_Shutdown frees everything. Port-only code (no counterpart
 * in the original): it drives the faithful snd library through its offline render driver (snd_render.c).
 * Ported 1:1 from the obsolete snd_wrapper.c (entry points renamed). Declarations: scoundrel_api_snd.h.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "scoundrel_api.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_render.h"
#include "snd/snd_mixer.h"
#include "snd/snd_vm.h"
#include "snd/snd_stream.h"
#include "snd/snd_codec.h"

/* ------------------------------------------------------------------ */
/*  Wrapper-owned AudioGroup + song buffers                            */
/* ------------------------------------------------------------------ */

#define SND_WRAP_RATE 32000
#define SND_WRAP_CHANNELS 64

static void *s_proj;
static void *s_pool;
static void *s_sdir;
static void *s_samp;
static void *s_sng;
static int s_loaded;
static int s_songActive;
static int s_tailStarted;

/* The packed "speech" resource (resources/game/data/speech) for the speech
 * (.SAD/ACELP) decode path; kept alive while its entries are decoded -- the
 * codec's encodedInputBuffer points into it. */
static void *s_speech;
static int s_speechCount;

static void *slurp(const char *path, long *outLen) {
    FILE *f = fopen(path, "rb");
    long n;
    void *b;
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = malloc((size_t)(n > 0 ? n : 1));
    if (b && n > 0) {
        if (fread(b, 1, (size_t)n, f) != (size_t)n) {
            free(b);
            b = NULL;
        }
    }
    fclose(f);
    if (outLen) {
        *outLen = n;
    }
    return b;
}

static void freeAll(void) {
    free(s_proj);
    free(s_pool);
    free(s_sdir);
    free(s_samp);
    free(s_sng);
    free(s_speech);
    s_proj = s_pool = s_sdir = s_samp = s_sng = s_speech = NULL;
    s_speechCount = 0;
}

/* ------------------------------------------------------------------ */
/*  Exports                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Load the AudioGroup files (proj/pool/sdir/samp) from @p dir and
 *        init the offline renderer.
 *
 * No group is registered here: snd_InitInstrument_596DB2 pushes onto the
 * 16-entry snd_LoadedInstruments_7C3B80 stack without a bound check (same
 * as the game, which never loads more than a few groups), and proj.SND
 * holds more groups than that. scoundrel_snd_StartSong registers only the
 * group of the song it starts.
 *
 * @return 1 on success, 0 on any file / init failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_LoadAudioGroup(const char *dir) {
    char path[1024];

    if (!dir) {
        return 0;
    }
    freeAll();
    s_loaded = 0;
    s_songActive = 0;

    /*
     * Force a full engine teardown before reloading. snd_OfflineInit is a no-op
     * once initialised, so without this the sample/program registries keep the
     * PREVIOUS AudioGroup's entries -- whose pointers now dangle into the
     * just-freed file buffers. Re-registering a song with the same program ids
     * then no-ops (dup ids), leaving the dangling entries live -> RenderPcm
     * reads freed memory (AccessViolation) on the next song. Shutdown resets
     * snd_Initialized so the RenderInit below re-inits the registries clean.
     */
    snd_OfflineShutdown();

    snprintf(path, sizeof path, "%s/proj.SND", dir);
    s_proj = slurp(path, NULL);
    snprintf(path, sizeof path, "%s/pool.SND", dir);
    s_pool = slurp(path, NULL);
    snprintf(path, sizeof path, "%s/sdir.SND", dir);
    s_sdir = slurp(path, NULL);
    snprintf(path, sizeof path, "%s/samp.SND", dir);
    s_samp = slurp(path, NULL);
    if (!s_proj || !s_pool || !s_sdir || !s_samp) {
        freeAll();
        return 0;
    }

    snd_RenderInit(SND_WRAP_RATE, SND_WRAP_CHANNELS);
    s_loaded = 1;
    return 1;
}

/**
 * @brief Activate a song page for (program, pageId) using a caller-supplied
 *        .SNG, and bring it to full volume.
 *
 * Resets the registries (offline shutdown + init), registers only the
 * audio group @p program, then starts the page.
 *
 * @return 1 on success, 0 if not loaded / the group is not in proj.SND /
 *         activation failed.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_StartSong(int program, int pageId, const uint8_t *sng,
                                                        int len) {
    unsigned int pageHandle;
    int i;

    if (!s_loaded || !sng || len <= 0) {
        return 0;
    }
    /* Re-init the runtime so a previous song's voices / pages / registry
     * entries are cleared (snd_OfflineInit resets the registry counts and the
     * loaded-group stack only when the system is down). */
    snd_OfflineShutdown();
    snd_RenderInit(SND_WRAP_RATE, SND_WRAP_CHANNELS);
    if (!snd_InitInstrument_596DB2((snd_AudioGroupInstrument *)s_proj, (uint16_t)program, s_samp,
                                   (uint16_t *)s_sdir, (snd_AudioGroupPoolHeader *)s_pool)) {
        return 0;
    }

    free(s_sng);
    s_sng = malloc((size_t)len);
    if (!s_sng) {
        return 0;
    }
    memcpy(s_sng, sng, (size_t)len);

    pageHandle = snd_StartSongPage_59710B((uint16_t)program, (uint16_t)pageId, s_sng, NULL, 0);
    if (pageHandle == 0xFFFFFFFFu) {
        return 0;
    }

    /* Bring the page's master-volume ramp to full (the steady state the
     * in-engine song-start fade reaches; without it the page is silent). */
    for (i = 0; i < 8; ++i) {
        if (snd_SongPagePool_7C3BE0[i].pageActive) {
            uint8_t slot = snd_SongPagePool_7C3BE0[i].volGroup;
            snd_CcRamps_7D7E80[slot].currentValue = 0x7F0000;
            snd_CcRamps_7D7E80[slot].auxCurrent = 0x7F0000;
            break;
        }
    }
    s_songActive = 1;
    s_tailStarted = 0;
    return 1;
}

/** @brief Render granularity in stereo frames (one sequencer tick). */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_GetTicksPerBuffer(void) {
    return snd_RenderTicksPerBuffer();
}

/**
 * @brief One-pass-complete signal for the active song.
 *
 * Lets a caller render exactly one pass of a looping song instead of guessing a
 * length. Returns the active page's loop count (0 = still in the first
 * pass; >= 1 = it has looped back at least once), or -1 if no page is active
 * (a non-looping song reached its end and deactivated). Stop rendering when the
 * result is non-zero.
 *
 * @return 0 first pass, >=1 looped, -1 ended (no active page).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_SectionCounter(void) {
    int i;
    for (i = 0; i < 8; ++i) {
        if (snd_SongPagePool_7C3BE0[i].pageActive) {
            return (int)snd_SongPagePool_7C3BE0[i].loopCount;
        }
    }
    return -1;
}

/**
 * @brief Render up to @p frames stereo frames of the active song into
 *        @p out (interleaved i16), in whole ticks-per-buffer chunks.
 * @return Number of stereo frames actually written.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_RenderPcm(int16_t *out, int frames) {
    int tpb = snd_RenderTicksPerBuffer();
    int produced = 0;

    if (!s_songActive || !out || tpb <= 0) {
        return 0;
    }
    while (produced + tpb <= frames) {
        snd_RenderBuffer(out + (size_t)produced * 2);
        produced += tpb;
    }
    return produced;
}

/**
 * @brief Render the song's release tail (the natural decay after the last
 *        notes), without advancing the sequencer.
 *
 * Call after RenderPcm reaches the song's end/loop point to finish a one-shot
 * render gracefully instead of cutting while voices still ring (the game lets
 * them decay). The first call forces every active mixer channel into its ADSR
 * release; subsequent calls just keep mixing. Returns 0 once all channels have
 * decayed to silence (tail complete).
 *
 * @param out    Destination interleaved i16 buffer.
 * @param frames Max stereo frames to produce this call.
 * @return Frames written, or 0 when the tail is finished.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_RenderTail(int16_t *out, int frames) {
    int tpb = snd_RenderTicksPerBuffer();
    int produced = 0;
    int c;

    if (!s_songActive || !out || tpb <= 0) {
        return 0;
    }
    if (!s_tailStarted) {
        s_tailStarted = 1;
        for (c = 0; c < snd_MixChannelCount_7C1620; ++c) {
            if (snd_MmxChannels_7BFA20[c].active) {
                /* Force a moderate (~0.8 s) release so the tail decays cleanly;
                 * some programs hold an effectively-infinite release otherwise. */
                snd_MmxChannelSetReleaseTime_59C4C6((uint8_t)c, 800);
                snd_MmxChannelEnterRelease_59B156((uint8_t)c);
            }
        }
    }
    while (produced + tpb <= frames) {
        int active = 0;
        for (c = 0; c < snd_MixChannelCount_7C1620; ++c) {
            if (snd_MmxChannels_7BFA20[c].active) {
                active = 1;
                break;
            }
        }
        if (!active) {
            break; /* tail decayed to silence */
        }
        snd_MmxMixWriteOutput_59B193(tpb, out + (size_t)produced * 2);
        produced += tpb;
    }
    return produced;
}

/* ------------------------------------------------------------------ */
/*  Speech (.SAD / ACELP) decode path                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Load the packed "speech" resource and cache its format table.
 *
 * Tears down any active engine state, slurps @p path (the in-game
 * resources/game/data/speech file), brings up the offline mixer + voice
 * pool (snd_RenderInit, which also runs snd_StreamInit once per process),
 * then caches the big-endian TOC via snd_StreamCacheFormat.
 *
 * @param path  Path to the "speech" resource file.
 * @return Number of dialogue entries (TOC entry count), or 0 on failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_LoadSpeech(const char *path) {
    long len = 0;
    if (!path) {
        return 0;
    }
    snd_OfflineShutdown();
    freeAll();
    s_loaded = 0;
    s_songActive = 0;

    s_speech = slurp(path, &len);
    if (!s_speech) {
        return 0;
    }

    snd_RenderInit(SND_WRAP_RATE, SND_WRAP_CHANNELS); /* mixer + voice pool + stream init */
    if (!snd_StreamCodecInitialized_702AED) {
        snd_StreamInit_59DAAF();
    }
    /* threadIndex: the game passes game_ThreadIndex_704FF0; the wrapper has
     * no game thread seam and the callee does not read it -> 0. */
    if (!snd_StreamCacheFormat_59DA6A(s_speech, 0)) {
        freeAll();
        return 0;
    }
    s_speechCount = (int)snd_StreamBankEntryCount_7DF130;
    return s_speechCount;
}

/** @brief Number of dialogue entries from the last scoundrel_snd_LoadSpeech. */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_SpeechEntryCount(void) {
    return s_speechCount;
}

/**
 * @brief Decode one speech entry fully to mono 16-bit PCM at its native rate.
 *
 * Opens the entry through the real streaming driver
 * (snd_StreamCodecOpen -> codec_StreamSlotInit), then drives the codec
 * (codec_StreamAdvance) and drains the decoded PCM ring (the consumption the
 * mixer would do) into @p out until the stream ends. The ring carries raw
 * decoded PCM -- the mixer-side volume is not applied here -- so this yields
 * the entry's pristine waveform.
 *
 * @param entryIdx    TOC entry index (0 .. SpeechEntryCount-1).
 * @param out         Destination i16 mono buffer.
 * @param maxSamples  Capacity of @p out in samples.
 * @param outRate     Receives the entry's sample rate (8000 or 16000).
 * @return Samples written, or 0 on failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_DecodeSpeech(int entryIdx, int16_t *out,
                                                           int maxSamples, int *outRate) {
    void *handle;
    int slotIdx;
    snd_StreamSlot *slot;
    const int16_t *ring;
    unsigned int ringSize;
    int n = 0;
    long iter = 0;
    const long ITER_CAP = 2000000;

    if (!s_speech || !out || maxSamples <= 0 || entryIdx < 0 || entryIdx >= s_speechCount) {
        return 0;
    }

    /* Open with full mixer volumes (vol1..vol4; irrelevant to the drained
     * ring, which holds raw PCM, but keeps the slot in the normal active
     * state). */
    handle = snd_StreamCodecOpen_59D0B0((unsigned int)entryIdx, 0, 0xFF, 0x7F, 0x40, 0x40, 0x40);
    if (handle == (void *)-1) {
        return 0;
    }
    slotIdx = snd_StreamSlotByHandle_59D447(handle);
    if (slotIdx == -1) {
        return 0;
    }
    slot = &snd_StreamSlots_6E1BA8[slotIdx];
    if (outRate) {
        *outRate = (int)slot->sampleRate;
    }
    ring = (const int16_t *)slot->outputPcmRing;
    ringSize = slot->outputPcmRingSize;

    for (;;) {
        unsigned int pending, flushed, s, from;
        codec_StreamAdvance_5BC5C7(slot);
        if (slot->codecStage == 2) {
            codec_StreamSignalPlaying_5BCAC8(slot);
        }
        pending = slot->outputWritePos - slot->flushAnchor;
        flushed = (unsigned int)codec_StreamLockChunk_5BCA11(slot, pending);
        if (flushed) {
            from = slot->flushAnchor - flushed;
            for (s = from; s != slot->flushAnchor && n < maxSamples; ++s) {
                out[n++] = ring[s % ringSize];
            }
        }
        if (slot->framesRemaining == 0 && slot->codecStage == 4 &&
            slot->outputWritePos == slot->flushAnchor) {
            break;
        }
        if (n >= maxSamples) {
            break;
        }
        if (++iter >= ITER_CAP) {
            break;
        }
    }

    snd_StreamCodecClose_59D3FA(handle);
    return n;
}

/** @brief Tear down the renderer and free all AudioGroup / song / speech buffers. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_snd_Shutdown(void) {
    snd_OfflineShutdown();
    freeAll();
    s_loaded = 0;
    s_songActive = 0;
}
