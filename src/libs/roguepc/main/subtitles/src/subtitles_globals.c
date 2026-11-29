/**
 * @file subtitles_globals.c
 * @brief subtitles.lib-owned data: the module-private state pointer, the
 *        dedicated subtitle font-slot id, and assertion / resource-name
 *        string constants.
 *
 * Faithful 1:1 port of subtitles.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\subtitles.c). String contents recovered
 * from the shipped EXE .rdata at the labelled virtual addresses where
 * available; otherwise reconstructed from the symbol name (source export
 * had blank string contents for these entries).
 */

#include <stdint.h>
#include "internal/subtitles_internal.h"

/** @brief Subtitle overlay state pointer (gsys-heap allocated by subtitles_Init). Original: subtitles_State_7041C8. */
struct subtitles_state *subtitles_State_7041C8;

/** @brief Dedicated subtitle font-slot id (always 11). Original: subtitles_FontSlotId_7041CC. */
uint16_t subtitles_FontSlotId_7041CC;

/* ================================================================== */
/*  Resource-name / placeholder-text literals                          */
/* ================================================================== */

/* SAY-table resource loaded by text_LoadSayResource_48CD17. The archive entry
   name is "voice_TXT" -- gsys sanitises '.' to '_', same as "front_TXT" /
   "game_TXT". Read from .rdata 0x5FC420 (76 6F 69 63 65 5F 54 58 54 00). */
char VOICE_TXT_5FC420[] = "voice_TXT";

/* Placeholder text passed to fonts_SetupLayer_43432A during Init. The embedded
   newline makes the layer two lines tall, which is what makes offsets[1].y the
   per-line height that Init latches into subtitles_state.lineHeight.
   Read from .rdata 0x5FC468 (41 0A 41 00). */
char AA_5FC468[] = "A\nA";

/* ================================================================== */
/*  Assertion source-file + condition-message constants                */
/* ================================================================== */

char SUBTITLES_C_5FC42C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\Subtitles.c";
char SUB_NEQ_NULL_5FC45C[] = "sub != NULL";
