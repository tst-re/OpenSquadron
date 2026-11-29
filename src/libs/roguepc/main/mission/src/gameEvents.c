/**
 * @file gameEvents.c
 * @brief Faithful 1:1 port of the gameEvents module
 *        (D:\Scoundrel\Code\RoguePC\src\main\GameEvents.c).
 *
 * The module is a fixed 48-slot pool of one-shot deferred callbacks used by
 * the per-level mission scripts. Two slot flavours share the pool:
 *
 *  - mode 0 (condition): fires when a gameFlags / gameCounters predicate
 *    holds. Both halves of the predicate are optional (index 0 == disabled).
 *  - mode 1 (timer): fires when a per-slot countdown, decremented by the
 *    frame delta, reaches zero.
 *
 * A slot is consumed (occupied cleared) at the moment it fires, before the
 * callback runs, so a callback is free to register a follow-up event.
 *
 * Hosted in mission.lib: the pump reads mission.lib's two script state banks
 * (mission_GameSystemFlags_70547F / mission_Counters_70525C) and has no other
 * dependency, so this placement introduces no new library edge. Its callers
 * (gameLoop.lib, game.lib) both sit above mission.lib and resolve the symbols
 * at the final EXE link, matching the existing cross-lib pattern.
 */

#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "internal/mission_internal.h"


/* ------------------------------------------------------------------ *
 * Assertion message constants (.data, verified against the shipped
 * EXE image bytes -- the decompiler's data export renders these as empty).
 * The binary carries four distinct copies of the source-path string,
 * one per assertion site; reproduced verbatim.
 * ------------------------------------------------------------------ */

char GAME_EVENTS_C_5F84E4[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameEvents.c";
char FLAG_LTEQ_MAX_GAME_FLAGS_5F8514[]             = "Flag <= MAX_GAME_FLAGS";
char GAME_EVENTS_C_5F852C[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameEvents.c";
char STATE_EQ_ZERO_OR_STATE_EQ_ONE_5F855C[]        = "State == 0 || State == 1";
char GAME_EVENTS_C_5F8578[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameEvents.c";
char COUNTER_LTEQ_MAX_GAME_COUNTERS_5F85A8[]       = "Counter <= MAX_GAME_COUNTERS";
char GAME_EVENTS_C_5F85C8[]                        = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameEvents.c";
char COUNTERLT_EQ_ZERO_OR_COUNTERLT_EQ_ONE_5F85F8[] = "CounterLT == 0 || CounterLT == 1";

/* ------------------------------------------------------------------ *
 * The slot pool. 0x64AF20 .. 0x64B21F -- 0x300 bytes == 48 * 16.
 * The address sits past the .data section's raw-data end (0x645C00),
 * so the loader zero-fills it; the phantom 0xFF seeds in the decompiler
 * data export are an artefact and are not reproduced.
 * ------------------------------------------------------------------ */

/** @brief The 48-entry deferred-event slot pool. Original: 0x64AF20. */
struct gameEvent gameEvents_Slots_64AF20[48] = { { 0 } };

/** @brief Float 0.0 compared against the timer in gameEvents_Tick. Original: 0x5C037C. */
float gameEvents_FloatZero_5C037C = 0.0f;

/** @brief Initialise the game-event slot pool. */
char __cdecl gameEvents_Init_469C20(void)
{
    int slotIndex;

    for ( slotIndex = 0; slotIndex < 48; ++slotIndex )
        gameEvents_Slots_64AF20[slotIndex].occupied = 0;
    return 1;
}

/** @brief Per-frame event pump: fire every event whose condition holds or whose timer has run out. */
char __cdecl gameEvents_Tick_469C51(float dt)
{
    uint8_t mode;
    int slotIndex;
    struct gameEvent *slot;

    slotIndex = 0;
    slot = gameEvents_Slots_64AF20;
    while ( slotIndex < 48 )
    {
        /* Binary zero-extends the byte and compares against 1: a slot with
         * any other .occupied value is skipped, not treated as free. */
        if ( slot->occupied != 1 )
            goto LABEL_2;
        mode = slot->mode;
        if ( mode )
        {
            if ( mode == 1 )
            {
                /* Store-then-reload through the float field is deliberate:
                 * the binary does fld/fsub/fstp before the fcomp, so the
                 * comparison sees the single-precision rounded value. */
                slot->u.timerSeconds = slot->u.timerSeconds - dt;
                /* fires on NaN too (fcomp; test ah,41h; jnz at 0x469D64) */
                if ( !(slot->u.timerSeconds > gameEvents_FloatZero_5C037C) )
                    goto LABEL_18;
            }
        }
        else if ( (!slot->u.cond.flag || mission_GameSystemFlags_70547F[slot->u.cond.flag] == slot->u.cond.state)
               && (!slot->u.cond.counter || slot->u.cond.counterLT
                   || mission_Counters_70525C[slot->u.cond.counter] >= slot->counterArg)
               && (!slot->u.cond.counter || slot->u.cond.counterLT != 1
                   || mission_Counters_70525C[slot->u.cond.counter] < slot->counterArg) )
        {
LABEL_18:
            /* the slot is freed before the callback runs */
            slot->occupied = 0;
            if ( !slot->suppressCallback )
                slot->callback();
        }
LABEL_2:
        ++slotIndex;
        ++slot;
    }
    return 1;
}

/** @brief Register a condition-mode event. */
uint8_t __cdecl gameEvents_RegisterCondition_469D9D(gameEvents_Callback callback, uint8_t flag, uint8_t state,
                                                    uint8_t counter, int counterArg, uint8_t counterLT)
{
    int slotIndex;

    for ( slotIndex = 0; slotIndex < 48 && gameEvents_Slots_64AF20[slotIndex].occupied; ++slotIndex )
        ;
    if ( slotIndex == 48 )
        return 0;
    /* the slot is marked occupied before the arguments are checked */
    gameEvents_Slots_64AF20[slotIndex].occupied = 1;
    gameEvents_Slots_64AF20[slotIndex].suppressCallback = 0;
    gameEvents_Slots_64AF20[slotIndex].mode = 0;
    gameEvents_Slots_64AF20[slotIndex].callback = callback;
    if ( flag > 0x80u )
        _assert(FLAG_LTEQ_MAX_GAME_FLAGS_5F8514, GAME_EVENTS_C_5F84E4, 261);
    gameEvents_Slots_64AF20[slotIndex].u.cond.flag = flag;
    if ( state && state != 1 )
        _assert(STATE_EQ_ZERO_OR_STATE_EQ_ONE_5F855C, GAME_EVENTS_C_5F852C, 263);
    gameEvents_Slots_64AF20[slotIndex].u.cond.state = state;
    if ( counter > 0x80u )
        _assert(COUNTER_LTEQ_MAX_GAME_COUNTERS_5F85A8, GAME_EVENTS_C_5F8578, 265);
    gameEvents_Slots_64AF20[slotIndex].u.cond.counter = counter;
    gameEvents_Slots_64AF20[slotIndex].counterArg = counterArg;
    if ( counterLT )
    {
        if ( counterLT != 1 )
            _assert(COUNTERLT_EQ_ZERO_OR_COUNTERLT_EQ_ONE_5F85F8, GAME_EVENTS_C_5F85C8, 268);
    }
    gameEvents_Slots_64AF20[slotIndex].u.cond.counterLT = counterLT;
    return 1;
}

/** @brief Register a timer-mode event. */
uint8_t __cdecl gameEvents_RegisterTimer_469F15(gameEvents_Callback callback, float timerSeconds)
{
    int slotIndex;

    for ( slotIndex = 0; slotIndex < 48 && gameEvents_Slots_64AF20[slotIndex].occupied; ++slotIndex )
        ;
    if ( slotIndex == 48 )
        return 0;
    gameEvents_Slots_64AF20[slotIndex].occupied = 1;
    gameEvents_Slots_64AF20[slotIndex].suppressCallback = 0;
    gameEvents_Slots_64AF20[slotIndex].mode = 1;
    gameEvents_Slots_64AF20[slotIndex].callback = callback;
    gameEvents_Slots_64AF20[slotIndex].u.timerSeconds = timerSeconds;
    return 1;
}
