/**
 * @file queue.c
 * @brief Front-end voice-line queue.
 *
 * Faithful port of queue.c (D:\Scoundrel\Code\RoguePC\src\frontend\queue.c),
 * block 0x43E9A0..0x43EC2C. A queue plays up to eight speech lines through
 * speech_PlaySample_48B10D, one after another, with a pause between them;
 * the front-end selection screens create one per narration and cancel it
 * when the selection changes.
 *
 * Quirk kept from the original: when a stop fade ends, queue_Tick_43EA9E
 * stops the line and reports 1 without freeing the queue (36 bytes leaked per
 * cancelled narration).
 */

#include <stddef.h>
#include <stdint.h>

#include "speech/queue.h"

/* Cross-lib callees resolved at the final exe link (speech.lib does not
 * depend on gsys). */
extern void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
extern void  __stdcall gsys_free_584960(void *ptr);
extern void  gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

extern void  __cdecl speech_SetVolumeScale_48B312(float volume);
extern char  __cdecl speech_PlaySample_48B10D(unsigned int sampleId, uint8_t volume);
extern int   __cdecl speech_IsPlaying_48B2D5(uint8_t channel);
extern void  __cdecl speech_StopByHandle_48B2A0(uint8_t handle);

/* Binary .rdata: the text handed to the original's _assert (0x59DCF0). */
static const char Q_5F1440[]                              = "q";
static const char QUEUE_C_5F1410[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\queue.c";
static const char QUEUE_C_5F1444[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\queue.c";
static const char I_LTEQ_SPEECH_MAX_QUEUE_LENGTH_5F1474[] = "i <= SPEECH_MAX_QUEUE_LENGTH";

struct speech_voice_queue *__cdecl queue_Create_43E9A0(const uint16_t *lineIds, float delay, char volume)
{
    uint16_t i;
    struct speech_voice_queue *queue;

    queue = (struct speech_voice_queue *)gsys_Malloc_5846F0(0x24u, 0);
    if ( !queue )
        gsys_ReportFatalAssert(Q_5F1440, QUEUE_C_5F1410, 28);
    queue->lineGap = delay;
    queue->volume = (uint8_t)volume;
    queue->elapsed = 0.0f;
    queue->cursor = 0;
    queue->activeHandle = 0;
    queue->lineStarted = 0;
    queue->stopReq = 0;
    queue->fadeT = 0.0f;
    speech_SetVolumeScale_48B312(1.0f);
    i = 0;
    while ( lineIds[i] != 0xFFFF )
    {
        queue->lineIds[i] = lineIds[i];
        if ( ++i > 8u )
            gsys_ReportFatalAssert(I_LTEQ_SPEECH_MAX_QUEUE_LENGTH_5F1474, QUEUE_C_5F1444, 45);
    }
    queue->lineCount = i;
    return queue;
}

char __cdecl queue_Tick_43EA9E(struct speech_voice_queue *queue, float deltaTime)
{
    float masterVolume;

    if ( !queue )
        return 1;
    if ( queue->stopReq == 1 )
    {
        if ( !queue->activeHandle )
        {
            gsys_free_584960(queue);
            return 1;
        }
        queue->fadeT = queue->fadeT + deltaTime;
        if ( queue->fadeT > 1.0f )
            queue->fadeT = 1.0f;
        masterVolume = 1.0f - queue->fadeT;
        speech_SetVolumeScale_48B312(masterVolume);
        if ( queue->fadeT == 1.0f )
        {
            speech_StopByHandle_48B2A0(queue->activeHandle);
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        if ( queue->lineStarted )
        {
            if ( queue->activeHandle )
            {
                if ( !speech_IsPlaying_48B2D5(queue->activeHandle) )
                    queue->activeHandle = 0;
            }
            else
            {
                queue->elapsed = queue->elapsed + deltaTime;
                if ( queue->elapsed > (double)queue->lineGap )
                {
                    queue->elapsed = 0.0f;
                    queue->lineStarted = 0;
                }
            }
        }
        else
        {
            if ( queue->cursor == queue->lineCount )
            {
                gsys_free_584960(queue);
                return 1;
            }
            queue->activeHandle = (uint8_t)speech_PlaySample_48B10D(queue->lineIds[queue->cursor], queue->volume);
            queue->lineStarted = 1;
            ++queue->cursor;
        }
        return 0;
    }
}

void __cdecl queue_RequestStop_43EC20(struct speech_voice_queue *queue)
{
    queue->stopReq = 1;
}
