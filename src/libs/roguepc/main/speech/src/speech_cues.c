/**
 * @file speech_cues.c
 * @brief SPEECH module -- the voice-line queue: enqueue gates, pause, lock.
 *
 * speech_TickHook_48B717 (speech_volume.c) drains the queue; the functions here
 * fill it and switch its gates. x87 compares: a "fcomp + test ah,1" branch is
 * taken for "less than OR unordered", so the delay raise to 0.5 s also applies
 * to a NaN delay; the port writes those tests as !(x >= y).
 *
 * Original source file: RoguePC\src\main\Speech.c.
 */

#include <stddef.h>
#include <stdint.h>

#include "speech/speech.h"
#include "internal/speech_cues_internal.h"

void __cdecl speech_ResetQueue_48B0A0(void)
{
    speech_QueueWriteIdx_64C0BC = 0;
    speech_QueueReadIdx_64C0C0 = 0;
    speech_QueueFreeSlots_64C080 = SPEECH_QUEUE_CAPACITY;
    speech_CurrentChannel_64C0C4 = 0;
    speech_DelayTimer_64C0DC = 0.0f;
    speech_FadeOutTimer_64C0E0 = 0.0f;
}

void __cdecl speech_PlayUnlessPaused_48B3FD(int cue, char volume, float delay, uint8_t idleOnly)
{
    if ( !mission_PauseFlag_704D28 && (!idleOnly || (uint8_t)speech_QueueFreeSlots_64C080 == SPEECH_QUEUE_CAPACITY) )
        speech_PlayConditional_48B44B(cue, volume, delay, (speech_QueueFlag)(idleOnly != 0 ? SPEECH_FLAG_IDLE_ONLY : 0));
}

void __cdecl speech_PlayConditional_48B44B(int cue, char volume, float delay, speech_QueueFlag flags)
{
    if ( cue < SPEECH_SAMPLE_ID_MAX
        && !speech_DisabledFlag_64C078
        && (!speech_LockedFlag_64C0B8 || (flags & SPEECH_FLAG_OVERRIDE_LOCK) != 0)
        && ((uint8_t)speech_QueueFreeSlots_64C080 == SPEECH_QUEUE_CAPACITY || (flags & SPEECH_FLAG_IDLE_ONLY) == 0)
        && (game_Options_704240 & 8) == 0       /* speech volume 0 */
        && cue != SPEECH_NULL_SAMPLE_ID )
    {
        if ( (flags & SPEECH_FLAG_PREEMPT) != 0 )
        {
            speech_StopByHandle_48B2A0(speech_CurrentChannel_64C0C4);
            speech_ResetQueue_48B0A0();
        }
        if ( speech_QueueFreeSlots_64C080 )
        {
            if ( (uint8_t)speech_QueueFreeSlots_64C080 == SPEECH_QUEUE_CAPACITY )
            {
                if ( !(delay >= 0.5f)           /* fcomp + test ah,1: < 0.5 or NaN */
                    && !speech_MusicDuckActive_7041CE
                    && (flags & (SPEECH_FLAG_DUCK_MUSIC | SPEECH_FLAG_DUCK_MUSIC_ALT)) != 0 )
                {
                    delay = 0.5f;
                }
                speech_DelayTimer_64C0DC = delay;
            }
            speech_Queue_64C0E8[speech_QueueWriteIdx_64C0BC].sampleId = (uint16_t)cue;
            speech_Queue_64C0E8[speech_QueueWriteIdx_64C0BC].flags = flags;
            speech_Queue_64C0E8[speech_QueueWriteIdx_64C0BC].volume = (uint8_t)volume;
            speech_Queue_64C0E8[speech_QueueWriteIdx_64C0BC].delay = delay;
            speech_QueueWriteIdx_64C0BC = (uint8_t)((speech_QueueWriteIdx_64C0BC + 1) % SPEECH_QUEUE_CAPACITY);
            --speech_QueueFreeSlots_64C080;
        }
        if ( (flags & SPEECH_FLAG_LOCK_AFTER) != 0 )
            speech_LockedFlag_64C0B8 = 1;
    }
}

void __cdecl speech_PlayConditionalNext_48B5C5(int cue, char volume, float delay, speech_QueueFlag flags)
{
    int32_t slot;

    if ( !speech_DisabledFlag_64C078
        && (!speech_LockedFlag_64C0B8 || (flags & SPEECH_FLAG_OVERRIDE_LOCK) != 0)
        && ((uint8_t)speech_QueueFreeSlots_64C080 == SPEECH_QUEUE_CAPACITY || (flags & SPEECH_FLAG_IDLE_ONLY) == 0)
        && (game_Options_704240 & 8) == 0 )     /* speech volume 0 */
    {
        if ( (flags & SPEECH_FLAG_PREEMPT) != 0 )
        {
            speech_StopByHandle_48B2A0(speech_CurrentChannel_64C0C4);
            speech_ResetQueue_48B0A0();
        }
        if ( speech_QueueFreeSlots_64C080 )
        {
            slot = (speech_QueueReadIdx_64C0C0 + 15) % SPEECH_QUEUE_CAPACITY;
            if ( !(delay >= 0.5f)               /* fcomp + test ah,1: < 0.5 or NaN */
                && !speech_MusicDuckActive_7041CE
                && (flags & (SPEECH_FLAG_DUCK_MUSIC | SPEECH_FLAG_DUCK_MUSIC_ALT)) != 0 )
            {
                delay = 0.5f;
            }
            speech_DelayTimer_64C0DC = delay;
            speech_Queue_64C0E8[slot].sampleId = (uint16_t)cue;
            speech_Queue_64C0E8[slot].flags = flags;
            speech_Queue_64C0E8[slot].volume = (uint8_t)volume;
            speech_Queue_64C0E8[slot].delay = delay;
            speech_QueueReadIdx_64C0C0 = (uint8_t)slot;
            --speech_QueueFreeSlots_64C080;
        }
        if ( (flags & SPEECH_FLAG_LOCK_AFTER) != 0 )
            speech_LockedFlag_64C0B8 = 1;
    }
}

int __cdecl speech_IsIdle_48BA54(void)
{
    return speech_QueueWriteIdx_64C0BC == speech_QueueReadIdx_64C0C0
        && !(uint8_t)speech_IsPlaying_48B2D5(speech_CurrentChannel_64C0C4);
}

void __cdecl speech_StopAndDisable_48BA8D(void)
{
    speech_StopByHandle_48B2A0(speech_CurrentChannel_64C0C4);
    speech_ResetQueue_48B0A0();
    speech_DisabledFlag_64C078 = 1;
}

void __cdecl speech_FadeOutAndLock_48BAAC(void)
{
    uint8_t savedChannel;

    savedChannel = speech_CurrentChannel_64C0C4;
    speech_ResetQueue_48B0A0();
    speech_CurrentChannel_64C0C4 = savedChannel;
    speech_FadeOutTimer_64C0E0 = 1.0f;
    speech_LockedFlag_64C0B8 = 1;
}

void __cdecl speech_Reenable_48BADB(void)
{
    speech_LockedFlag_64C0B8 = 0;
    speech_DisabledFlag_64C078 = 0;
}

void __cdecl speech_Pause_48BAEE(void)
{
    speech_PausedFlag_64C07C = 1;
    speech_FadeOutTimer_64C0E0 = 1.0f;
}

void __cdecl speech_Resume_48BB04(void)
{
    speech_PausedFlag_64C07C = 0;
}

int __cdecl speech_GetCurrentSample_48BB10(float *outRemaining)
{
    float outDurationSec;
    float position;

    if ( !(uint8_t)speech_IsPlaying_48B2D5(speech_CurrentChannel_64C0C4) )
        return -1;
    if ( outRemaining )
    {
        position = snd_StreamGetPosition_59D9A3(
                       speech_ChannelHandles_64C08C[speech_CurrentChannel_64C0C4],
                       &outDurationSec);
        *outRemaining = outDurationSec - position;
    }
    return (uint16_t)speech_LastSampleId_64C0D4;
}
