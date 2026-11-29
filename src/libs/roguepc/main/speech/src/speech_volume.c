/**
 * @file speech_volume.c
 * @brief SPEECH module -- stream slots, volumes, startup / shutdown and the
 *        per-frame tick.
 *
 * Eight round-robin stream slots play the voice lines through the snd stream
 * codec; callers use 1-based channels (slot + 1). speech_TickHook_48B717 drains
 * the line queue (speech_cues.c), ducks music / SFX under speech and runs the
 * pause / mission-end fade-out.
 *
 * x87 notes: the timer updates are "fld; fadd/fsub; fst; fcomp", so each compare
 * uses the unrounded difference while the global keeps the float-rounded value;
 * the port keeps the difference in a double. "fcomp + test ah,1" is taken for
 * "less than OR unordered" and "test ah,41h" for "less, equal OR unordered",
 * written here as !(x >= y) and !(x > y).
 *
 * Original source file: RoguePC\src\main\Speech.c.
 */

#include <stddef.h>
#include <stdint.h>

#include "speech/speech.h"
#include "internal/speech_cues_internal.h"

/* ------------------------------------------------------------------ */
/*  Volume and channel globals (.bss, zero at load).                   */
/* ------------------------------------------------------------------ */

float    speech_UserVolume_64C0D8;          /* options slider / 127 */
float    speech_VolumeScale_64C0B0;         /* runtime scale */
float    speech_EffectiveVolume_64C088;     /* user volume * scale */
uint8_t  speech_ChannelVolumes_64C0C7[9];   /* 1-based, [0] unused */
void    *speech_ChannelHandles_64C08C[9];   /* 1-based, [0] unused; -1 = free */

/* ------------------------------------------------------------------ */
/*  speech_CueStreamIndex_5FBD10 -- cue id -> voice stream index.       */
/*  0 = no recording (stream 0 plays). The same index selects the       */
/*  subtitle line passed to subtitles_Show_48BD0C. Contents checked     */
/*  against the retail EXE (756 x int16, .data 0x5FBD10).              */
/* ------------------------------------------------------------------ */

int16_t speech_CueStreamIndex_5FBD10[SPEECH_SAMPLE_ID_MAX] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    0, 16, 17, 18, 19, 0, 20, 21, 22, 23, 24, 25, 26, 0, 27, 28,
    29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 0, 0, 0, 39, 0, 40,
    41, 42, 43, 44, 45, 0, 0, 46, 47, 48, 49, 50, 51, 0, 52, 0,
    0, 53, 54, 0, 0, 0, 0, 55, 56, 57, 58, 59, 60, 61, 0, 62,
    63, 64, 0, 65, 0, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76,
    0, 77, 78, 79, 80, 81, 0, 82, 0, 83, 84, 85, 86, 87, 88, 89,
    0, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104,
    105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 0, 117, 118, 119,
    120, 0, 121, 122, 123, 0, 124, 0, 0, 125, 0, 126, 0, 0, 0, 127,
    0, 0, 0, 0, 128, 129, 0, 0, 0, 0, 130, 131, 0, 132, 0, 133,
    0, 134, 0, 0, 0, 135, 136, 137, 0, 0, 138, 139, 140, 0, 0, 141,
    0, 0, 0, 0, 142, 0, 0, 0, 0, 0, 0, 143, 144, 0, 0, 0,
    0, 145, 146, 147, 148, 0, 149, 150, 151, 152, 0, 153, 154, 155, 156, 157,
    158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173,
    174, 175, 176, 177, 178, 179, 0, 0, 0, 180, 181, 0, 0, 182, 183, 0,
    184, 185, 186, 187, 188, 0, 0, 189, 190, 191, 192, 193, 0, 194, 195, 196,
    197, 198, 199, 200, 201, 202, 203, 204, 205, 0, 206, 207, 0, 208, 209, 210,
    0, 0, 211, 212, 213, 214, 215, 216, 217, 0, 218, 219, 220, 221, 222, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
    240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 0, 250, 251, 252, 253, 0,
    254, 0, 255, 256, 0, 257, 258, 0, 259, 260, 261, 262, 263, 264, 265, 266,
    267, 268, 0, 269, 270, 271, 0, 272, 0, 273, 274, 275, 276, 277, 278, 279,
    280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 0, 291, 292, 293, 294,
    295, 296, 297, 0, 0, 0, 298, 299, 300, 0, 0, 0, 301, 302, 303, 304,
    305, 306, 307, 0, 0, 0, 0, 0, 0, 0, 308, 309, 310, 0, 0, 0,
    0, 0, 0, 0, 0, 311, 312, 313, 314, 315, 316, 317, 318, 319, 0, 320,
    0, 0, 321, 0, 0, 0, 0, 0, 322, 323, 324, 325, 326, 327, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    328, 329, 330, 331, 332, 333, 334, 335, 336, 337, 338, 0, 339, 340, 341, 0,
    0, 342, 0, 343, 344, 0, 345, 346, 347, 0, 348, 349, 0, 0, 350, 351,
    352, 0, 0, 353, 0, 354, 355, 356, 357, 0, 0, 0, 358, 359, 360, 361,
    362, 363, 364, 0, 0, 0, 365, 366, 367, 368, 0, 0, 369, 0, 370, 371,
    372, 373, 374, 375, 376, 0, 0, 377, 0, 378, 0, 0, 379, 380, 381, 0,
    0, 382, 383, 0, 384, 385, 386, 0, 387, 388, 389, 0, 390, 0, 391, 0,
    392, 0, 0, 393, 394, 395, 396, 397, 398, 399, 400, 401, 402, 403, 404, 405,
    406, 0, 407, 408, 409, 0, 410, 411, 412, 0, 413, 414, 0, 0, 0, 415,
    416, 417, 418, 419, 420, 421, 422, 423, 0, 424, 425, 0, 0, 426, 0, 0,
    427, 428, 429, 430, 431, 432, 433, 434, 435, 436, 437, 438, 439, 440, 441, 442,
    443, 0, 444, 0, 445, 446, 447, 448, 449, 450, 451, 452, 453, 454, 455, 456,
    457, 458, 459, 460, 461, 462, 463, 464, 465, 466, 467, 468, 0, 469, 0, 0,
    0, 0, 0, 470, 0, 0, 471, 0, 0, 472, 0, 473, 474, 0, 475, 476,
    0, 477, 478, 479, 480, 481, 482, 0, 483, 484, 485, 0, 0, 486, 487, 488,
    489, 0, 0, 0, 490, 491, 492, 0, 493, 0, 0, 0, 494, 495, 496, 497,
    498, 499, 500, 501, 502, 503, 504, 505, 506, 507, 508, 509, 510, 511, 512, 513,
    514, 515, 516, 517, 518, 519, 520, 521, 522, 523, 524, 525, 526, 527, 528, 529,
    530, 531, 532, 533, 534, 535, 536, 537, 538, 539, 540, 541, 0, 542, 543, 0,
    0, 0, 544, 545
};

char __cdecl speech_Startup_48AF00(uint8_t packageId, uint8_t masterVolume)
{
    int32_t slot;
    char res;

    snd_StreamInit_59DAAF();
    if ( packageId >= 1 )
        gsys_ReportFatalAssert(PACKAGE_ID_LT_SPEECH_NUM_PACKAGES_5FC330, SPEECH_C_5FC304, 297);
    speech_EffectiveVolume_64C088 = (float)((double)masterVolume / 127.0f);
    speech_UserVolume_64C0D8 = speech_EffectiveVolume_64C088;
    speech_VolumeScale_64C0B0 = 1.0f;
    speech_ResetQueue_48B0A0();
    speech_SpeechRAM_64C084 = data_LoadRawDataDefault_469116(speech_PackageNames_5FC2F8[packageId]);
    if ( !speech_SpeechRAM_64C084 )
        gsys_ReportFatalAssert(SPEECHRAM_5FC3D8, SPEECH_C_5FC3AC, 317);
    res = snd_StreamCacheFormat_59DA6A(speech_SpeechRAM_64C084, game_ThreadIndex_704FF0);
    if ( !res )
        gsys_ReportFatalAssert(RES_NEQ_FALSE_5FC410, SPEECH_C_5FC3E4, 320);
    for ( slot = 0; slot < SPEECH_CHANNEL_COUNT; ++slot )
        speech_ChannelHandles_64C08C[slot + 1] = (void *)-1;
    speech_RotatingSlot_64C0B4 = 0;
    speech_MusicDuckActive_7041CE = 0;
    speech_LockedFlag_64C0B8 = 0;
    speech_PausedFlag_64C07C = 0;
    speech_DisabledFlag_64C078 = 0;
    return res;
}

char __cdecl speech_Shutdown_48B0D8(void)
{
    snd_StreamShutdown_59DB7C();
    if (speech_SpeechRAM_64C084)
        gsys_free_584960(speech_SpeechRAM_64C084);
    else
        gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, speech_ResourceHandle_64C0D0);
    return 1;
}

char __cdecl speech_PlaySample_48B10D(int cue, uint8_t volume)
{
    uint8_t codecVolume;
    void   *streamHandle;

    if ( cue < 0 || cue >= SPEECH_SAMPLE_ID_MAX )
        return 0;
    speech_RotatingSlot_64C0B4 = (int16_t)((speech_RotatingSlot_64C0B4 + 1) % SPEECH_CHANNEL_COUNT);
    speech_StopSlot_48B1C8((uint8_t)speech_RotatingSlot_64C0B4);
    codecVolume = (uint8_t)(int32_t)((double)volume * speech_EffectiveVolume_64C088);
    streamHandle = snd_StreamCodecOpen_59D0B0((uint32_t)(int32_t)speech_CueStreamIndex_5FBD10[cue], 0, 0xFFu,
                                              codecVolume, 0x40u, 0, 0);
    if ( streamHandle == (void *)-1 )
        return 0;
    speech_ChannelHandles_64C08C[speech_RotatingSlot_64C0B4 + 1] = streamHandle;
    speech_ChannelVolumes_64C0C7[speech_RotatingSlot_64C0B4 + 1] = volume;
    return (char)(speech_RotatingSlot_64C0B4 + 1);
}

void __cdecl speech_StopSlot_48B1C8(uint8_t slot)
{
    if ( speech_ChannelHandles_64C08C[slot + 1] != (void *)-1 )
    {
        if ( (uint8_t)snd_IsSoundActive_59D527(speech_ChannelHandles_64C08C[slot + 1]) )
            snd_StreamCodecClose_59D3FA(speech_ChannelHandles_64C08C[slot + 1]);
        speech_ChannelHandles_64C08C[slot + 1] = (void *)-1;
    }
}

void __cdecl speech_StopAllSlots_48B225(void)
{
    uint8_t slot;

    for ( slot = 0; slot < SPEECH_CHANNEL_COUNT; ++slot )
        speech_StopSlot_48B1C8(slot);
    speech_RotatingSlot_64C0B4 = 0;
}

void __cdecl speech_StopLastSlot_48B260(void)
{
    speech_StopSlot_48B1C8((uint8_t)speech_RotatingSlot_64C0B4);
    if ( --speech_RotatingSlot_64C0B4 < 0 )
        speech_RotatingSlot_64C0B4 += SPEECH_CHANNEL_COUNT;
}

void __cdecl speech_StopByHandle_48B2A0(uint8_t channel)
{
    if ( channel >= 1 && channel <= SPEECH_CHANNEL_COUNT )
        speech_StopSlot_48B1C8((uint8_t)(channel - 1));
}

int __cdecl speech_IsPlaying_48B2D5(uint8_t channel)
{
    if ( !channel || speech_ChannelHandles_64C08C[channel] == (void *)-1 )
        return 0;
    return (uint8_t)snd_IsSoundActive_59D527(speech_ChannelHandles_64C08C[channel]);
}

void __cdecl speech_SetVolumeScale_48B312(float scale)
{
    uint8_t channelVolume;
    uint8_t channel;

    speech_VolumeScale_64C0B0 = scale;
    speech_EffectiveVolume_64C088 = speech_UserVolume_64C0D8 * scale;
    for ( channel = 1; channel <= SPEECH_CHANNEL_COUNT; ++channel )
    {
        if ( (uint8_t)speech_IsPlaying_48B2D5(channel) == 1 )
        {
            channelVolume = (uint8_t)(int32_t)((double)speech_ChannelVolumes_64C0C7[channel]
                                               * speech_EffectiveVolume_64C088);
            speech_SetChannelVolume_48B397(channel, channelVolume);
        }
    }
}

void __cdecl speech_SetChannelVolume_48B397(uint8_t channel, uint8_t volume)
{
    if (speech_ChannelHandles_64C08C[channel] != (void *)-1)
        snd_StreamCodecSetVolume_59D56F(speech_ChannelHandles_64C08C[channel], volume, 64u, 0, 0);
}

void __cdecl speech_SetUserVolume_48B3CC(uint8_t volume)
{
    speech_UserVolume_64C0D8 = (float)((double)volume / 127.0f);
    speech_SetVolumeScale_48B312(speech_VolumeScale_64C0B0);
}

void __cdecl speech_TickHook_48B717(float deltaTime)
{
    double  duckDelayLeft;
    double  delayLeft;
    double  idleTime;
    double  fadeLeft;
    uint8_t fadedVolume;

    if ( speech_QueueWriteIdx_64C0BC == speech_QueueReadIdx_64C0C0
        && (uint8_t)speech_QueueFreeSlots_64C080 == SPEECH_QUEUE_CAPACITY )
    {
        if ( speech_MusicDuckActive_7041CE )
        {
            if ( !(uint8_t)speech_IsPlaying_48B2D5(speech_CurrentChannel_64C0C4) )
            {
                idleTime = (double)speech_DelayTimer_64C0DC + (double)deltaTime;
                speech_DelayTimer_64C0DC = (float)idleTime;
                if ( idleTime >= 0.25f )        /* test ah,1 / jnz: NaN keeps ducking */
                {
                    snd_AuxRampSetLocked_593722(0x7Fu, 0x12Cu, 0xFFu);
                    speech_MusicDuckActive_7041CE = 0;
                }
            }
        }
    }
    else if ( !(uint8_t)speech_IsPlaying_48B2D5(speech_CurrentChannel_64C0C4)
              && (!speech_PausedFlag_64C07C
                  || (!(speech_FadeOutTimer_64C0E0 > 0.0f)      /* test ah,41h: <= 0 or NaN */
                      && (speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].flags
                          & SPEECH_FLAG_PLAY_WHILE_PAUSED) != 0)) )
    {
        if ( speech_DelayTimer_64C0DC > 0.0f )
        {
            if ( speech_MusicDuckActive_7041CE
                || (speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].flags
                    & (SPEECH_FLAG_DUCK_MUSIC | SPEECH_FLAG_DUCK_MUSIC_ALT)) == 0 )
            {
                delayLeft = (double)speech_DelayTimer_64C0DC - (double)deltaTime;
                speech_DelayTimer_64C0DC = (float)delayLeft;
                if ( !(delayLeft >= 0.0f) )     /* < 0 or NaN */
                    speech_DelayTimer_64C0DC = 0.0f;
            }
            else
            {
                duckDelayLeft = (double)speech_DelayTimer_64C0DC - (double)deltaTime;
                speech_DelayTimer_64C0DC = (float)duckDelayLeft;
                if ( !(duckDelayLeft >= 0.5f) ) /* < 0.5 or NaN */
                {
                    snd_AuxRampSetLocked_593722(0x46u, 0x258u, 0xFDu);
                    snd_AuxRampSetLocked_593722(0x5Au, 0x258u, 0xFEu);
                    speech_MusicDuckActive_7041CE = 1;
                }
            }
        }
        else
        {
            speech_CurrentChannel_64C0C4 = (uint8_t)speech_PlaySample_48B10D(
                speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].sampleId,
                speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].volume);
            speech_LastSampleId_64C0D4 = (int16_t)speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].sampleId;
            if ( (speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].flags & SPEECH_FLAG_SUBTITLES_SHOW) != 0
                && (game_Options_704240 & 0x10) == 0 )  /* subtitles off */
            {
                subtitles_Show_48BD0C(
                    (uint16_t)speech_CueStreamIndex_5FBD10[speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].sampleId],
                    speech_ChannelHandles_64C08C[speech_CurrentChannel_64C0C4]);
            }
            speech_QueueReadIdx_64C0C0 = (uint8_t)((speech_QueueReadIdx_64C0C0 + 1) % SPEECH_QUEUE_CAPACITY);
            ++speech_QueueFreeSlots_64C080;
            if ( speech_QueueWriteIdx_64C0BC == speech_QueueReadIdx_64C0C0 )
                speech_DelayTimer_64C0DC = 0.0f;
            else
                speech_DelayTimer_64C0DC = speech_Queue_64C0E8[speech_QueueReadIdx_64C0C0].delay;
        }
    }
    if ( speech_FadeOutTimer_64C0E0 > 0.0f )
    {
        fadeLeft = (double)speech_FadeOutTimer_64C0E0 - (double)deltaTime * 2.0f;
        speech_FadeOutTimer_64C0E0 = (float)fadeLeft;
        if ( !(fadeLeft >= 0.0f) )              /* < 0 or NaN */
        {
            speech_FadeOutTimer_64C0E0 = 0.0f;
            speech_StopByHandle_48B2A0(speech_CurrentChannel_64C0C4);
            subtitles_Hide_48BD4D();
        }
        if ( (uint8_t)speech_IsPlaying_48B2D5(speech_CurrentChannel_64C0C4) )
        {
            fadedVolume = (uint8_t)(int32_t)((double)speech_ChannelVolumes_64C0C7[speech_CurrentChannel_64C0C4]
                                             * speech_EffectiveVolume_64C088
                                             * speech_FadeOutTimer_64C0E0);
            speech_SetChannelVolume_48B397(speech_CurrentChannel_64C0C4, fadedVolume);
        }
    }
}
