/**
 * @file speech_cues_globals.c
 * @brief SPEECH module -- queue / flag globals and the package-name table.
 *
 * All of these sit in .bss (past the .data raw-data end 0x645C00), so the
 * loader zero-fills them; the 0xFF bytes in the data export are an export
 * artefact. speech_Startup_48AF00 and speech_ResetQueue_48B0A0 set the real
 * idle state (16 free slots, flags clear) before any other speech call runs.
 *
 * Original source file: RoguePC\src\main\Speech.c.
 */

#include <stddef.h>

#include "internal/speech_cues_internal.h"

char               speech_DisabledFlag_64C078;
char               speech_PausedFlag_64C07C;
char               speech_QueueFreeSlots_64C080;
void              *speech_SpeechRAM_64C084;
int16_t            speech_RotatingSlot_64C0B4;
char               speech_LockedFlag_64C0B8;
uint8_t            speech_QueueWriteIdx_64C0BC;
uint8_t            speech_QueueReadIdx_64C0C0;
uint8_t            speech_CurrentChannel_64C0C4;
int                speech_ResourceHandle_64C0D0;
int16_t            speech_LastSampleId_64C0D4;
float              speech_DelayTimer_64C0DC;
float              speech_FadeOutTimer_64C0E0;
speech_QueueEntry  speech_Queue_64C0E8[SPEECH_QUEUE_CAPACITY];
char               speech_MusicDuckActive_7041CE;

/** @brief Package resource names by package id (.data 0x5FC2F8 -> "speech" at 0x5FC2FC). */
char              *speech_PackageNames_5FC2F8[1] = { "speech" };

/* Assert strings (.data 0x5FC304..0x5FC41C). */
char SPEECH_C_5FC304[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\Speech.c";
char PACKAGE_ID_LT_SPEECH_NUM_PACKAGES_5FC330[] = "package_id < SPEECH_NUM_PACKAGES";
char SPEECH_C_5FC3AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\Speech.c";
char SPEECHRAM_5FC3D8[] = "SpeechRAM";
char SPEECH_C_5FC3E4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\Speech.c";
char RES_NEQ_FALSE_5FC410[] = "res != FALSE";
