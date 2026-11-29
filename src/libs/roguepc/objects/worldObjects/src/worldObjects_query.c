/**
 * @file worldObjects_query.c
 * @brief Per-type spatial-grid classification (ClassifyObjectGridPlacement)
 *        and mission-state spawn gating (ShouldSpawnObject).
 *
 * Original source file: WorldObjects.c
 * (D:/Scoundrel/Code/RoguePC/src/Objects/WorldObjects.c)
 */

#include "internal/worldObjects_internal.h"

enum worldObjects_grid_placement __cdecl worldObjects_ClassifyObjectGridPlacement_4C12C3(struct l3d_object *objectPtr)
{
    enum worldObjects_grid_placement result;

    /* The binary first runs a constant-true test (xor eax,eax; test eax,eax)
     * whose return-0 branch is dead; it is omitted. */
    switch ( objectPtr->type )
    {
        case OBJTYPE_NONE:
        case OBJTYPE_MARKER_52:
            result = WOPLACE_GRID;
            break;
        case OBJTYPE_TIE_FIGHTER:
        case OBJTYPE_GUN_TURRET:
        case OBJTYPE_PROBE_DROID:
        case OBJTYPE_ATAT:
        case OBJTYPE_TIE_INTERCEPTOR:
        case OBJTYPE_TIE_BOMBER:
        case OBJTYPE_MISSILE_TURRET:
        case OBJTYPE_ATST:
        case OBJTYPE_YACHT:
        case OBJTYPE_SHUTTLE:
        case OBJTYPE_TANK_DROID:
        case OBJTYPE_WINGMAN:
        case OBJTYPE_MEGA_TURRET:
        case OBJTYPE_TIE_D:
        case OBJTYPE_RADAR_DISH:
        case OBJTYPE_REBEL_TRANSPORT:
        case OBJTYPE_HEAVY_SHUTTLE:
        case OBJTYPE_CARGO:
        case OBJTYPE_REBEL_COMBAT:
        case OBJTYPE_TRAIN_CAR_A:
        case OBJTYPE_TRAIN_CAR_B:
        case OBJTYPE_TRAIN_CAR_C:
        case OBJTYPE_REBEL_TRAIN_A:
        case OBJTYPE_REBEL_TRAIN_B:
        case OBJTYPE_WORLD_DEVASTATOR:
        case OBJTYPE_STORM_TROOPER:
        case OBJTYPE_REBEL_PILOT:
        case OBJTYPE_CIVILIAN:
        case OBJTYPE_ASSAULT_BOAT:
        case OBJTYPE_SKIMMER:
        case OBJTYPE_REBEL_TURRET:
        case OBJTYPE_TALORAAN_TURRET:
        case OBJTYPE_CLOUD_CAR:
        case OBJTYPE_GENERIC_VEHICLE:
        case OBJTYPE_ATPT:
        case OBJTYPE_BOSS_SHUTTLE:
        case OBJTYPE_POWER_GENERATOR:
        case OBJTYPE_RAPTOR:
        case OBJTYPE_BLACKGUARD:
            result = (enum worldObjects_grid_placement)(WOPLACE_NON_GRID - (objectPtr->dynamicPlacementExt != NULL));
            break;
        case OBJTYPE_DEST_BUILDING:
            result = WOPLACE_GRID;
            break;
        case OBJTYPE_TRIGGER:
            result = WOPLACE_GRID;
            break;
        case OBJTYPE_GENERATOR:
            result = (enum worldObjects_grid_placement)(WOPLACE_NON_GRID - (objectPtr->genSpawnExt != NULL));
            break;
        case OBJTYPE_SHIELD:
            result = (enum worldObjects_grid_placement)(WOPLACE_NON_GRID - (objectPtr->staticPlacementExt != NULL));
            break;
        case OBJTYPE_TRAIN_PILOT:
        case OBJTYPE_REBEL_TRAIN_PILOT:
        case OBJTYPE_LANDING_PLATFORM:
        case OBJTYPE_NONDESTRUCT_4B:
        case OBJTYPE_NONDESTRUCT_4F:
            result = (enum worldObjects_grid_placement)(WOPLACE_NON_GRID - (objectPtr->staticPlacementExt != NULL));
            break;
        case OBJTYPE_TECH_ITEM:
            result = WOPLACE_GRID;
            break;
        default:
            result = WOPLACE_NONE;
            break;
    }
    return result;
}

int __cdecl worldObjects_ShouldSpawnObject_4C1435(struct l3d_object *objectPtr)
{
    const struct l3d_object *placementRec;   /* creature / craft / turret / building block */
    const struct l3d_object *staticRec;      /* non-destructible block */
    const struct l3d_object *generatorRec;   /* generator block */

    switch ( objectPtr->type )
    {
        case OBJTYPE_TIE_FIGHTER:
        case OBJTYPE_GUN_TURRET:
        case OBJTYPE_PROBE_DROID:
        case OBJTYPE_ATAT:
        case OBJTYPE_TIE_INTERCEPTOR:
        case OBJTYPE_TIE_BOMBER:
        case OBJTYPE_DEST_BUILDING:
        case OBJTYPE_MISSILE_TURRET:
        case OBJTYPE_ATST:
        case OBJTYPE_YACHT:
        case OBJTYPE_SHUTTLE:
        case OBJTYPE_TANK_DROID:
        case OBJTYPE_WINGMAN:
        case OBJTYPE_MEGA_TURRET:
        case OBJTYPE_TIE_D:
        case OBJTYPE_RADAR_DISH:
        case OBJTYPE_REBEL_TRANSPORT:
        case OBJTYPE_HEAVY_SHUTTLE:
        case OBJTYPE_CARGO:
        case OBJTYPE_REBEL_COMBAT:
        case OBJTYPE_TRAIN_CAR_A:
        case OBJTYPE_TRAIN_CAR_B:
        case OBJTYPE_TRAIN_CAR_C:
        case OBJTYPE_SHIELD:
        case OBJTYPE_REBEL_TRAIN_A:
        case OBJTYPE_REBEL_TRAIN_B:
        case OBJTYPE_WORLD_DEVASTATOR:
        case OBJTYPE_STORM_TROOPER:
        case OBJTYPE_REBEL_PILOT:
        case OBJTYPE_CIVILIAN:
        case OBJTYPE_ASSAULT_BOAT:
        case OBJTYPE_SKIMMER:
        case OBJTYPE_REBEL_TURRET:
        case OBJTYPE_TALORAAN_TURRET:
        case OBJTYPE_CLOUD_CAR:
        case OBJTYPE_GENERIC_VEHICLE:
        case OBJTYPE_ATPT:
        case OBJTYPE_BOSS_SHUTTLE:
        case OBJTYPE_POWER_GENERATOR:
        case OBJTYPE_RAPTOR:
        case OBJTYPE_BLACKGUARD:
        case OBJTYPE_MARKER_52:
            placementRec = objectPtr;
            if ( placementRec->gate.flagId )
            {
                if ( placementRec->gate.flagId <= 0 || placementRec->gate.flagId > 128 )
                    _assert(P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60135C, WORLD_OBJECTS_C_601324, 893);
                if ( !mission_GameSystemFlags_70547F[placementRec->gate.flagId] )
                    return 0;
            }
            if ( placementRec->gate.counterId )
            {
                if ( placementRec->gate.counterId <= 0 || placementRec->gate.counterId > 128 )
                    _assert(P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6013D0, WORLD_OBJECTS_C_601398, 899);
                if ( mission_Counters_70525C[placementRec->gate.counterId] < placementRec->gate.counterThreshold )
                    return 0;
            }
            return 1;
        case OBJTYPE_TRAIN_PILOT:
        case OBJTYPE_REBEL_TRAIN_PILOT:
        case OBJTYPE_LANDING_PLATFORM:
        case OBJTYPE_NONDESTRUCT_4B:
        case OBJTYPE_TECH_ITEM:
        case OBJTYPE_NONDESTRUCT_4F:
            staticRec = objectPtr;
            if ( staticRec->gate.flagId )
            {
                if ( staticRec->gate.flagId <= 0 || staticRec->gate.flagId > 128 )
                    _assert(P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60144C, WORLD_OBJECTS_C_601414, 916);
                if ( !mission_GameSystemFlags_70547F[staticRec->gate.flagId] )
                    return 0;
            }
            if ( staticRec->gate.counterId )
            {
                if ( staticRec->gate.counterId <= 0 || staticRec->gate.counterId > 128 )
                    _assert(P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6014C0, WORLD_OBJECTS_C_601488, 922);
                if ( mission_Counters_70525C[staticRec->gate.counterId] < staticRec->gate.counterThreshold )
                    return 0;
            }
            return 1;
        case OBJTYPE_GENERATOR:
            generatorRec = objectPtr;
            if ( generatorRec->genGate.flagId )
            {
                if ( generatorRec->genGate.flagId <= 0 || generatorRec->genGate.flagId > 128 )
                    _assert(P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60153C, WORLD_OBJECTS_C_601504, 934);
                if ( !mission_GameSystemFlags_70547F[generatorRec->genGate.flagId] )
                    return 0;
            }
            if ( generatorRec->genGate.counterId )
            {
                if ( generatorRec->genGate.counterId <= 0 || generatorRec->genGate.counterId > 128 )
                    _assert(P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6015B0, WORLD_OBJECTS_C_601578, 940);
                if ( mission_Counters_70525C[generatorRec->genGate.counterId] < generatorRec->genGate.counterThreshold )
                    return 0;
            }
            return 1;
        default:
            return 1;
    }
}
