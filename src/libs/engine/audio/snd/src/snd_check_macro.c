/**
 * @file snd_check_macro.c
 * @brief Check of the macros of pool_SND: follows every path a voice can take (part of snd_check.h).
 *
 * Guard: the whole file.
 *
 * A state is a place in a macro together with the two places the voice remembers: where operation 0x01 returns to and
 * where the key-off trap leads. The values of a voice (key, volume, random numbers) are not known here, so both ways of
 * a condition are followed, and a macro that another operation names may also be missing, because its group is not
 * loaded. The states and the ways between them form a graph; a circle in it without a wait would keep the library in
 * one voice for ever.
 */

#include <stdlib.h>

#include "snd_check_internal.h"

#include "snd/snd_check.h"

#define CHECK_CHAIN_END 0xFFFFFFFFu

#define MACRO_IDS 0x4000u
#define MACRO_OP_SIZE 8
#define MACRO_PREFIX 8
#define MACRO_ID 4

/* No place: no return point, no trap, no macro. */
#define PLACE_NONE 0xFFFFFFFFu
/* The operation behind the last one of a macro. */
#define PLACE_OUTSIDE 0xFFFFFFFEu

/* The macros of the game have about 4000 states. */
#define MAX_STATES 0x40000u
#define STATE_SLOTS (2 * MAX_STATES)

/* A time in song ticks is divided by 256 after its conversion to 1/256 ms. At SND_MAX_TEMPO 7 ticks give at least 1. */
#define MIN_TICKS 7
_Static_assert(8 * (32000 * MIN_TICKS / (SND_MAX_TEMPO * 384 / 60)) >= 256, "shortest time in ticks");

/* Largest scale of a controller source in percent. */
#define MAX_SCALE 12799
_Static_assert(MAX_SCALE * 256 / 100 <= INT16_MAX && (MAX_SCALE + 1) * 256 / 100 > INT16_MAX, "largest scale");

#define MAX_NEXT 2

/* Operations */
enum macro_op
{
    OP_END = 0x00,
    OP_RETURN = 0x01,
    OP_SPLIT_KEY = 0x02,
    OP_SPLIT_VOLUME = 0x03,
    OP_WAIT = 0x04,
    OP_LOOP = 0x05,
    OP_CALL = 0x06,
    OP_WAIT_MS = 0x07,
    OP_PLAY_MACRO = 0x08,
    OP_SPLIT_MOD = 0x0A,
    OP_SPLIT_RANDOM = 0x13,
    OP_ADD_KEY = 0x18,
    OP_SET_KEY = 0x19,
    OP_LAST_KEY = 0x1A,
    OP_PORTAMENTO = 0x1B,
    OP_VIBRATO = 0x1C,
    OP_SWEEP_1 = 0x1D,
    OP_SWEEP_2 = 0x1E,
    OP_SET_TRAP = 0x28,
    OP_CLEAR_TRAP = 0x29,
    OP_FIRST_SOURCE = 0x40,
    OP_LAST_SOURCE = 0x46,
    OP_SETUP_LFO = 0x50
};

struct macro
{
    uint32_t offset; /* of its first operation in the file */
    uint32_t count;  /* operations */
    uint32_t first;  /* place of its first operation */
};

/* A place is the number of an operation, counted over all macros. */
struct macro_state
{
    uint32_t place;
    uint32_t returnPlace;
    uint32_t trapPlace;
    uint32_t mark;
};

enum state_mark
{
    STATE_NEW,
    STATE_OPEN, /* on the path that is being followed */
    STATE_DONE
};

struct macro_path
{
    uint32_t state;
    uint32_t nextWay;
};

struct macro_check
{
    const uint8_t *pool;
    struct macro *macros; /* by id; count 0 and first PLACE_NONE = no such macro */
    uint16_t *owner;      /* id of the macro of each place */
    struct macro_state *states;
    uint32_t stateCount;
    uint32_t *slots; /* hash table: number of a state + 1, 0 = free */
    struct macro_path *path;
};

/* Ways that lead on from a state. */
struct macro_ways
{
    struct macro_state next[MAX_NEXT];
    int count;
    bool waits; /* the voice certainly waits before it goes on */
};

static uint32_t snd_MacroHash(const struct macro_state *state)
{
    uint32_t hash = state->place * 0x9E3779B1u;

    hash = (hash ^ (hash >> 15) ^ state->returnPlace) * 0x85EBCA77u;
    hash = (hash ^ (hash >> 13) ^ state->trapPlace) * 0xC2B2AE3Du;

    return hash ^ (hash >> 16);
}

/* Number of a state, which is added when it is new. PLACE_NONE = no room. */
static uint32_t snd_MacroFindState(struct macro_check *check, const struct macro_state *state)
{
    uint32_t slot = snd_MacroHash(state) % STATE_SLOTS;
    const struct macro_state *known;

    for (; check->slots[slot] != 0; slot = (slot + 1) % STATE_SLOTS)
    {
        known = &check->states[check->slots[slot] - 1];

        if (known->place == state->place && known->returnPlace == state->returnPlace &&
            known->trapPlace == state->trapPlace)
        {
            return check->slots[slot] - 1;
        }
    }

    if (check->stateCount == MAX_STATES)
    {
        return PLACE_NONE;
    }

    check->states[check->stateCount] = *state;
    check->states[check->stateCount].mark = STATE_NEW;
    check->slots[slot] = ++check->stateCount;

    return check->stateCount - 1;
}

static const char *snd_MacroFindTarget(const struct macro_check *check, const uint8_t *op, uint32_t *target)
{
    const uint16_t id = snd_CheckRead16(op + 2);
    const uint16_t step = snd_CheckRead16(op + 4);

    *target = PLACE_NONE;

    if (id >= MACRO_IDS)
    {
        return "macro operation with an id that is no macro";
    }

    if (check->macros[id].first == PLACE_NONE)
    {
        return NULL;
    }

    if (step >= check->macros[id].count)
    {
        return "macro operation that leads outside a macro";
    }

    *target = check->macros[id].first + step;

    return NULL;
}

static void snd_MacroAddWay(struct macro_ways *ways, const struct macro_state *from, uint32_t place)
{
    ways->next[ways->count] = *from;
    ways->next[ways->count].place = place;
    ++ways->count;
}

/* Operands of a controller source: a source with a center may have a negative scale. */
static const char *snd_MacroCheckSource(const uint8_t *op)
{
    const uint8_t source = op[1];
    const bool centered = source == 1 || source == 10 || source == 0x80 || (source >= 0x82 && source <= 0x85);

    if (source > 0x85)
    {
        return "macro operation with an unknown controller source";
    }

    /* Above the limit the library's own scale, 256 for 100 percent, does not fit into 16 bits and becomes negative. */
    if (!centered && snd_CheckRead16(op + 2) > MAX_SCALE)
    {
        return "macro operation with a scale of a controller without a center below 0 or above 12799";
    }

    return NULL;
}

/* Operands that divide by zero or index a table, for the operations that only go on. */
static const char *snd_MacroCheckOperands(const uint8_t *op, unsigned int opcode)
{
    const uint16_t time = snd_CheckRead16(op + 6);
    const bool ticks = (op[5] & 1) == 0;

    if ((opcode == OP_PORTAMENTO || opcode == OP_VIBRATO) && ticks && time != 0 && time < MIN_TICKS)
    {
        return "macro operation with a time below 7 ticks";
    }

    if (opcode == OP_VIBRATO && op[1] == 0x80)
    {
        return "macro vibrato of 128 semitones";
    }

    if (opcode == OP_SETUP_LFO && op[1] > 1)
    {
        return "macro operation with an unknown oscillator";
    }

    if (opcode >= OP_FIRST_SOURCE && opcode <= OP_LAST_SOURCE)
    {
        return snd_MacroCheckSource(op);
    }

    return NULL;
}

/* Finds the ways on from a state. */
static const char *snd_MacroFindWays(const struct macro_check *check, const struct macro_state *state,
                                     struct macro_ways *ways)
{
    const struct macro *macro = &check->macros[check->owner[state->place]];
    const uint32_t step = state->place - macro->first;
    const uint8_t *op = check->pool + macro->offset + (size_t)MACRO_OP_SIZE * step;
    const uint32_t following = step + 1 < macro->count ? state->place + 1 : PLACE_OUTSIDE;
    const uint16_t time = snd_CheckRead16(op + 6);
    const unsigned int opcode = op[0] & 0x7F;
    const char *error = NULL;
    uint32_t target;

    ways->count = 0;
    ways->waits = false;

    switch (opcode)
    {
        case OP_END:
            break;

        case OP_RETURN:
            if (op[1] != 0 && state->returnPlace != PLACE_NONE)
            {
                /* The return point stays set. */
                snd_MacroAddWay(ways, state, state->returnPlace);
            }

            break;

        case OP_SPLIT_KEY:
        case OP_SPLIT_VOLUME:
        case OP_SPLIT_MOD:
        case OP_SPLIT_RANDOM:
            error = snd_MacroFindTarget(check, op, &target);
            snd_MacroAddWay(ways, state, following);

            if (target != PLACE_NONE)
            {
                snd_MacroAddWay(ways, state, target);
            }

            break;

        case OP_LOOP:
            if ((op[2] & 1) != 0 && time == 0)
            {
                return "macro operation with a random number below 0";
            }

            if (snd_CheckRead16(op + 4) >= macro->count)
            {
                return "macro operation that leads outside a macro";
            }

            snd_MacroAddWay(ways, state, following);
            snd_MacroAddWay(ways, state, macro->first + snd_CheckRead16(op + 4));
            break;

        case OP_CALL:
            error = snd_MacroFindTarget(check, op, &target);

            if (target != PLACE_NONE)
            {
                snd_MacroAddWay(ways, state, target);
                ways->next[0].returnPlace = following;
            }

            break;

        case OP_PLAY_MACRO:
            /* The new voice takes the place of one with the same sound, often of the calling one, and leaves links
             * between the voices that can form a circle. */
            return "macro operation 0x08, which the library cannot run safely";

        case OP_SET_TRAP:
            error = snd_MacroFindTarget(check, op, &target);
            snd_MacroAddWay(ways, state, following);

            if (target != PLACE_NONE)
            {
                snd_MacroAddWay(ways, state, following);
                ways->next[1].trapPlace = target;
            }

            break;

        case OP_CLEAR_TRAP:
            snd_MacroAddWay(ways, state, following);
            ways->next[0].trapPlace = PLACE_NONE;
            break;

        case OP_WAIT:
        case OP_WAIT_MS:
            if ((op[2] & 1) != 0 && time == 0)
            {
                return "macro operation with a random number below 0";
            }

            /* A wait for the key-off or the end of the sample does not wait without a sample; a random time may be 0. */
            ways->waits = time != 0 && ((op[1] | op[2] | op[3]) & 1) == 0;
            snd_MacroAddWay(ways, state, following);
            break;

        case OP_ADD_KEY:
        case OP_SET_KEY:
        case OP_LAST_KEY:
        case OP_SWEEP_1:
        case OP_SWEEP_2:
            ways->waits = time != 0;
            snd_MacroAddWay(ways, state, following);
            break;

        default:
            error = snd_MacroCheckOperands(op, opcode);
            snd_MacroAddWay(ways, state, following);
            break;
    }

    return error;
}

/* Adds the states the ways of a state lead to. */
static const char *snd_MacroAddStates(struct macro_check *check, const struct macro_ways *ways,
                                      uint32_t numbers[MAX_NEXT])
{
    struct macro_state trapped;
    int i;

    for (i = 0; i < ways->count; ++i)
    {
        if (ways->next[i].place == PLACE_OUTSIDE)
        {
            return "macro that runs past its last operation";
        }

        numbers[i] = snd_MacroFindState(check, &ways->next[i]);

        if (numbers[i] == PLACE_NONE)
        {
            return "macros with too many paths";
        }

        if (ways->next[i].trapPlace != PLACE_NONE)
        {
            /* The key-off may come at any time. It takes effect with the next mix buffer, so this is a new path. */
            trapped = ways->next[i];
            trapped.place = trapped.trapPlace;
            trapped.trapPlace = PLACE_NONE;

            if (snd_MacroFindState(check, &trapped) == PLACE_NONE)
            {
                return "macros with too many paths";
            }
        }
    }

    return NULL;
}

/* Follows all paths from a state as far as they lead without a certain wait. */
static const char *snd_MacroFollow(struct macro_check *check, uint32_t start)
{
    uint32_t numbers[MAX_NEXT];
    struct macro_ways ways;
    struct macro_path *top;
    const char *error;
    uint32_t depth = 1;
    uint32_t next;

    check->path[0].state = start;
    check->path[0].nextWay = 0;
    check->states[start].mark = STATE_OPEN;

    while (depth != 0)
    {
        top = &check->path[depth - 1];
        error = snd_MacroFindWays(check, &check->states[top->state], &ways);

        if (error == NULL)
        {
            error = snd_MacroAddStates(check, &ways, numbers);
        }

        if (error != NULL)
        {
            return error;
        }

        if (ways.waits || top->nextWay >= (uint32_t)ways.count)
        {
            check->states[top->state].mark = STATE_DONE;
            --depth;
            continue;
        }

        next = numbers[top->nextWay++];

        if (check->states[next].mark == STATE_OPEN)
        {
            return "macro that can run in a circle without a wait";
        }

        if (check->states[next].mark == STATE_NEW)
        {
            check->states[next].mark = STATE_OPEN;
            check->path[depth].state = next;
            check->path[depth].nextWay = 0;
            ++depth;
        }
    }

    return NULL;
}

/* Fills the table of the macros; with owner, also the macro of each place. Returns the number of places. */
static uint32_t snd_MacroReadSection(struct macro_check *check, uint32_t section)
{
    const uint8_t *record = check->pool + section;
    uint32_t places = 0;
    uint32_t stride;
    uint32_t i;
    uint16_t id;

    for (i = 0; i < MACRO_IDS; ++i)
    {
        check->macros[i].count = 0;
        check->macros[i].first = PLACE_NONE;
    }

    for (; snd_CheckRead32(record) != CHECK_CHAIN_END; record += stride)
    {
        stride = snd_CheckRead32(record);
        id = snd_CheckRead16(record + MACRO_ID);

        /* The library finds the first record of an id; others and ids that are no macro are never used. */
        if (id >= MACRO_IDS || check->macros[id].first != PLACE_NONE)
        {
            continue;
        }

        check->macros[id].offset = (uint32_t)(record - check->pool) + MACRO_PREFIX;
        check->macros[id].count = (stride - MACRO_PREFIX) / MACRO_OP_SIZE;
        check->macros[id].first = places;

        for (i = 0; check->owner != NULL && i < check->macros[id].count; ++i)
        {
            check->owner[places + i] = id;
        }

        places += check->macros[id].count;
    }

    return places;
}

static const char *snd_MacroCheckAll(struct macro_check *check)
{
    struct macro_state state = {0, PLACE_NONE, PLACE_NONE, STATE_NEW};
    const char *error;
    uint32_t id;
    uint32_t i;

    for (id = 0; id < MACRO_IDS; ++id)
    {
        if (check->macros[id].first == PLACE_NONE)
        {
            continue;
        }

        if (check->macros[id].count == 0)
        {
            return "macro without operations";
        }

        state.place = check->macros[id].first;

        if (snd_MacroFindState(check, &state) == PLACE_NONE)
        {
            return "macros with too many paths";
        }
    }

    /* The list grows while the paths are followed. */
    for (i = 0; i < check->stateCount; ++i)
    {
        if (check->states[i].mark == STATE_NEW)
        {
            error = snd_MacroFollow(check, i);

            if (error != NULL)
            {
                return error;
            }
        }
    }

    return NULL;
}

const char *snd_CheckMacros(const uint8_t *pool, uint32_t section)
{
    struct macro_check check = {pool, NULL, NULL, NULL, 0, NULL, NULL};
    const char *error = SND_CHECK_NO_MEMORY;

    check.macros = malloc(MACRO_IDS * sizeof(*check.macros));

    if (check.macros == NULL)
    {
        return error;
    }

    check.owner = malloc(((size_t)snd_MacroReadSection(&check, section) + 1) * sizeof(*check.owner));
    check.states = malloc(MAX_STATES * sizeof(*check.states));
    check.slots = calloc(STATE_SLOTS, sizeof(*check.slots));
    check.path = malloc(MAX_STATES * sizeof(*check.path));

    if (check.owner != NULL && check.states != NULL && check.slots != NULL && check.path != NULL)
    {
        snd_MacroReadSection(&check, section);
        error = snd_MacroCheckAll(&check);
    }

    free(check.macros);
    free(check.owner);
    free(check.states);
    free(check.slots);
    free(check.path);

    return error;
}
