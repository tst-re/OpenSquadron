/**
 * @file queue.h
 * @brief Front-end voice-line queue (queue.c): plays a short list of speech
 *        lines one after another with a pause between them.
 *
 * The queue is a 36-byte heap object. @ref queue_Create_43E9A0 allocates it,
 * @ref queue_Tick_43EA9E advances it once per frame (and frees it when it is
 * done), @ref queue_RequestStop_43EC20 asks it to fade out. The front-end
 * screens (selectLevel, selectCraft, title) each hold one live queue.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Longest line list a queue accepts. */
#define SPEECH_MAX_QUEUE_LENGTH 8

/**
 * @brief The queue object.
 *
 * Original: speech_voice_queue (36 bytes).
 */
struct speech_voice_queue {
    float    lineGap;       /**< +0x00 Pause between two lines, in seconds. */
    float    elapsed;       /**< +0x04 Time accumulated since the last line ended. */
    uint16_t lineIds[SPEECH_MAX_QUEUE_LENGTH]; /**< +0x08 Speech line IDs. */
    uint16_t lineCount;     /**< +0x18 Number of lines. */
    uint8_t  cursor;        /**< +0x1A Next line to play. */
    uint8_t  volume;        /**< +0x1B Volume passed to speech_PlaySample for each line. */
    uint8_t  activeHandle;  /**< +0x1C Handle of the playing line, 0 when none. */
    uint8_t  lineStarted;   /**< +0x1D A line was started and its pause is not over yet. */
    uint8_t  stopReq;       /**< +0x1E Stop requested: the next tick fades out. */
    uint8_t  pad_1F;        /**< +0x1F */
    float    fadeT;         /**< +0x20 Fade-out progress, 0..1. */
};
_Static_assert(sizeof(struct speech_voice_queue) == 36, "speech_voice_queue must be 36 bytes");

/**
 * @brief Allocates a queue and fills it from a list of line IDs.
 * @param lineIds 0xFFFF-terminated list of speech line IDs (at most 8).
 * @param delay Pause between two lines, in seconds (the first line starts on the first tick).
 * @param volume Volume handed to speech_PlaySample_48B10D for every line.
 * @return The new queue.
 *
 * Original: queue.c
 */
struct speech_voice_queue *__cdecl queue_Create_43E9A0(const uint16_t *lineIds, float delay, char volume);

/**
 * @brief Advances a queue by one frame.
 * @param queue Queue, or NULL.
 * @param deltaTime Frame time in seconds.
 * @return 1 when the queue is finished (or NULL), otherwise 0.
 */
char __cdecl queue_Tick_43EA9E(struct speech_voice_queue *queue, float deltaTime);

/**
 * @brief Asks a queue to stop; the next tick fades the voice out.
 * @param queue Queue (must not be NULL).
 */
void __cdecl queue_RequestStop_43EC20(struct speech_voice_queue *queue);

#ifdef __cplusplus
}
#endif
