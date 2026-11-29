/**
 * @file worldObjects_event.c
 * @brief Mission-state effect appliers: the generic game event
 *        (ApplyGameEvent) and the trigger / generator spline-node effect
 *        (ApplySplineNodeEvent).
 *
 * Original source file: WorldObjects.c
 * (D:/Scoundrel/Code/RoguePC/src/Objects/WorldObjects.c)
 */

#include "internal/worldObjects_internal.h"

void __cdecl worldObjects_ApplyGameEvent_4C1717(
        int flagId,
        unsigned int flagValue,
        int counterAId,
        int counterADelta,
        int counterBId,
        int counterBDelta)
{
    if ( flagId )
    {
        if ( flagId <= 0 || flagId > 128 )
            _assert(FLAG_GT_ZERO_AND_FLAG_LTEQ_MAX_GAME_FLAGS_60162C, WORLD_OBJECTS_C_6015F4, 972);
        if ( flagValue >= 2 )
            _assert(STATE_EQ_0_OR_STATE_EQ_1_60168C, WORLD_OBJECTS_C_601654, 973);
        mission_GameSystemFlags_70547F[flagId] = (uint8_t)flagValue;
    }
    if ( counterAId )
    {
        if ( counterAId <= 0 || counterAId > 128 )
            _assert(COUNTER_GT_ZERO_AND_COUNTER_LTEQ_MAX_GAME_COUNTERS_6016E4, WORLD_OBJECTS_C_6016AC, 979);
        mission_Counters_70525C[counterAId] += counterADelta;
    }
    if ( counterBId )
    {
        if ( counterBId <= 0 || counterBId > 128 )
            _assert(COUNTER2_GT_ZERO_AND_COUNTER2_LTEQ_MAX_GAME_COUNTERS_60174C, WORLD_OBJECTS_C_601714, 985);
        mission_Counters_70525C[counterBId] += counterBDelta;
    }
}

void __cdecl worldObjects_ApplySplineNodeEvent_4C17FD(struct l3d_spline_node *splineNode, uint8_t useFirstBlock)
{
    int nodeType;
    const struct l3d_spline_node *trigger;
    struct l3d_node_effect *blocks;
    struct l3d_node_effect *effect;

    nodeType = splineNode->type;
    if ( nodeType == OBJTYPE_TRIGGER )
    {
        trigger = splineNode;
        blocks = &splineNode->effects[0];
        if ( trigger->gate.flagId )
        {
            if ( trigger->gate.flagId <= 0 || trigger->gate.flagId > 128 )
                _assert(P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_6017B8, WORLD_OBJECTS_C_601780, 1033);
            if ( !mission_GameSystemFlags_70547F[trigger->gate.flagId] )
                return;
        }
        if ( trigger->gate.counterId )
        {
            if ( trigger->gate.counterId <= 0 || trigger->gate.counterId > 128 )
                _assert(P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_60182C, WORLD_OBJECTS_C_6017F4, 1040);
            if ( mission_Counters_70525C[trigger->gate.counterId] < trigger->gate.counterThreshold )
                return;
        }
    }
    else if ( nodeType == OBJTYPE_GENERATOR )
    {
        blocks = &splineNode->effects[1];
    }
    else
    {
        return;
    }

    if ( useFirstBlock == 1 )
        effect = blocks;
    else
        effect = blocks + 1;
    if ( effect->counterId )
    {
        if ( effect->counterId <= 0 || effect->counterId > 128 )
            _assert(PARAM_MODCOUNT_GT_0_AND_PARAM_MODCOUNT_LTEQ_MAX_GAME_COUNTERS_6018A8, WORLD_OBJECTS_C_601870, 1062);
        mission_Counters_70525C[effect->counterId] += effect->counterDelta;
    }
    if ( effect->flagId )
    {
        if ( effect->flagId <= 0 || effect->flagId > 128 )
            _assert(PARAM_SETFLAG_GT_0_AND_PARAM_SETFLAG_LTEQ_MAX_GAME_FLAGS_601920, WORLD_OBJECTS_C_6018E8, 1067);
        /* The check reads the full dword; the store writes its low byte. */
        if ( effect->flagValue != 0 && effect->flagValue != 1 )
            _assert(PARAM_SETFLAG_TO_EQ_0_OR_PARAM_SETFLAG_TO_EQ_1_601994, WORLD_OBJECTS_C_60195C, 1068);
        mission_GameSystemFlags_70547F[effect->flagId] = (uint8_t)effect->flagValue;
    }
}
