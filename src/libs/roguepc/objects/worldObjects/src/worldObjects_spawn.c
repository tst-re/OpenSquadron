/**
 * @file worldObjects_spawn.c
 * @brief Type-dispatched message-object creation: the level placement path
 *        (SpawnObject) and the generator clone path (SpawnGeneratedObject).
 *
 * Flag words passed to message_NewObject: 1 = MSG_OMEM_SMALL (128-byte omem
 * slot), 2 = bit 1 only (256-byte omem slot), 4 = MSG_OMEM_SKIP (the handler
 * allocates its own vars), 0x22 = MSG_INIT_VIA_ARGS | bit 1. The last
 * argument is the message priority.
 *
 * Original source file: WorldObjects.c
 * (D:/Scoundrel/Code/RoguePC/src/Objects/WorldObjects.c)
 */

#include "internal/worldObjects_internal.h"

/** Flag word with only bit 1 set (no MSG_OMEM_SMALL: 256-byte omem slot). */
#define WORLDOBJECTS_FLAGWORD_BIT1  ((enum message_FlagWord)0x2)

uint16_t __cdecl worldObjects_SpawnObject_4C0CB6(struct l3d_object *initData)
{
    uint16_t msgId;
    float tickDt;
    const struct worldObjects_gdest_view *destDef;
    uint16_t destFlagWord;

    msgId = 0xFFFF;
    switch ( initData->type )
    {
        case OBJTYPE_TIE_FIGHTER:
        case OBJTYPE_TIE_INTERCEPTOR:
        case OBJTYPE_TIE_BOMBER:
        case OBJTYPE_TIE_D:
        case OBJTYPE_CLOUD_CAR:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(tieFighter_HandleMessage_4AE850, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_GUN_TURRET:
        case OBJTYPE_MISSILE_TURRET:
        case OBJTYPE_MEGA_TURRET:
        case OBJTYPE_REBEL_TURRET:
        case OBJTYPE_TALORAAN_TURRET:
            /* initData = gturret_node_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(gunTurret_HandleMessage_49D9A0, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x50u);
            break;
        case OBJTYPE_PROBE_DROID:
            /* initData = probeDroid_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(probeDroid_HandleMessage_4A2FD0, initData, MSG_OMEM_SKIP, 0x55u);
            break;
        case OBJTYPE_ATAT:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(atat_HandleMessage_48D0B2, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_SOUND_BOX:
            /* initData = soundBoxes_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(soundBoxes_HandleMessage_4AA290, initData, MSG_OMEM_SMALL, 0x64u);
            break;
        case OBJTYPE_DEST_BUILDING:
            /* initData = gdest_def * (l3d_object record, destroyable building
             * def). The flag word is built in 16 bits from the dword
             * allegiance at +0x88. */
            destDef = (const struct worldObjects_gdest_view *)initData;
            destFlagWord = (uint16_t)(((3u - (uint32_t)destDef->allegiance) << 6) | MSG_OMEM_SMALL);
            msgId = message_NewObject_46DB96(genericDestroyable_HandleMessage_49B430, initData,
                                             (enum message_FlagWord)destFlagWord, 0x28u);
            break;
        case OBJTYPE_GENERATOR:
            /* initData = objGenerator_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(objGenerator_HandleMessage_4A0BC0, initData, MSG_OMEM_SMALL, 0x64u);
            break;
        case OBJTYPE_ATST:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(atst_HandleMessage_492BC0, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_YACHT:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(yachts_HandleMessage_4C19D0, initData, MSG_OMEM_SKIP, 0x55u);
            break;
        case OBJTYPE_SHUTTLE:
        case OBJTYPE_HEAVY_SHUTTLE:
        case OBJTYPE_BOSS_SHUTTLE:
        case OBJTYPE_RAPTOR:
            /* initData = shuttle_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(shuttle_HandleMessage_4A7A20, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_TANK_DROID:
            /* initData = tankdroid_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(tankdroid_HandleMessage_4AC490, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_WINGMAN:
            /* initData = l3d_object * (handler reads raw offsets; wingmanType at +0x8C) */
            msgId = message_NewObject_46DB96(wingmen_HandleMessage_4B5AC0, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x5Au);
            break;
        case OBJTYPE_RADAR_DISH:
            /* initData = rdish_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(radarDish_HandleMessage_4A4DC0, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x5Au);
            break;
        case OBJTYPE_REBEL_TRANSPORT:
        case OBJTYPE_CARGO:
        case OBJTYPE_REBEL_COMBAT:
            /* initData = convoy_initData_payload * (l3d_object record) */
            msgId = message_NewObject_46DB96(convoy_MessageCallback_49882F, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x5Au);
            break;
        case OBJTYPE_TRAIN_CAR_A:
        case OBJTYPE_TRAIN_CAR_B:
        case OBJTYPE_TRAIN_CAR_C:
        case OBJTYPE_REBEL_TRAIN_A:
        case OBJTYPE_REBEL_TRAIN_B:
            /* initData = train_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(train_HandleMessage_4B0C10, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x64u);
            break;
        case OBJTYPE_SHIELD:
            /* initData = l3d_object * (shield handler reads raw float offsets, no typed def) */
            msgId = message_NewObject_46DB96(shield_HandleLevelMessage_4A6020, initData, MSG_OMEM_SKIP, 0x64u);
            break;
        case OBJTYPE_TRAIN_PILOT:
        case OBJTYPE_REBEL_TRAIN_PILOT:
        case OBJTYPE_LANDING_PLATFORM:
        case OBJTYPE_NONDESTRUCT_4B:
        case OBJTYPE_NONDESTRUCT_4F:
            /* initData = nondestr_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(nonDestructibles_HandleMessage_4A0630, initData, MSG_OMEM_SMALL, 0x28u);
            break;
        case OBJTYPE_WORLD_DEVASTATOR:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(worldDevastator_HandleMessage_4B8FA2, initData, MSG_OMEM_SKIP, 0x55u);
            break;
        case OBJTYPE_STORM_TROOPER:
        case OBJTYPE_REBEL_PILOT:
        case OBJTYPE_CIVILIAN:
        case OBJTYPE_BLACKGUARD:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(stormTrooper_HandleMessage_4AAAA0, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_ASSAULT_BOAT:
            /* initData = acraft_def * (l3d_object record), assault boat */
            msgId = message_NewObject_46DB96(attackCraft_HandleMessage_495570, initData, MSG_OMEM_SKIP, 0x55u);
            break;
        case OBJTYPE_SKIMMER:
            /* initData = acraft_def * (l3d_object record), skimmer */
            msgId = message_NewObject_46DB96(attackCraft_HandleMessage_495570, initData, MSG_OMEM_SKIP, 0x5Au);
            break;
        case OBJTYPE_GENERIC_VEHICLE:
            /* initData = genv_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(genericVehicle_HandleMessage_49C5F0, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x28u);
            break;
        case OBJTYPE_ATPT:
            /* initData = acraft_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(atpt_HandleMessage_4906CF, initData, WORLDOBJECTS_FLAGWORD_BIT1, 0x55u);
            break;
        case OBJTYPE_POWER_GENERATOR:
            /* initData = pgen_node_def * (l3d_object record) */
            msgId = message_NewObject_46DB96(powerGenerator_HandleMessage_4A10E0, initData, MSG_OMEM_SKIP, 0x64u);
            break;
        case OBJTYPE_TECH_ITEM:
            /* initData = l3d_object * (handler reads raw float offsets) */
            msgId = message_NewObject_46DB96(technologyItem_HandleMessage_4ADF40, initData, MSG_OMEM_SMALL, 0x64u);
            break;
        default:
            /* initData = l3d_object * (level placement record, generic static object) */
            msgId = message_NewObject_46DB96(l3d_ObjectMessageHandler_4CC0FC, initData, MSG_OMEM_SMALL, 0x28u);
            break;
    }
    tickDt = 1.0f / 30.0f;
    if ( msgId != 0xFFFF )
    {
        initData->objectId = msgId;
        /* data = float * (tick delta); the first tick primes the new object */
        message_PingTarget_46D80A(msgId, MSG_EVENT_TICK, &tickDt);
    }
    return msgId;
}

uint16_t __cdecl worldObjects_SpawnGeneratedObject_4C1145(struct objGenerator_spawn *spawnArgs)
{
    uint16_t msgId;
    float tickDt;

    msgId = 0xFFFF;
    switch ( spawnArgs->cloneTemplate->type )
    {
        case OBJTYPE_TIE_FIGHTER:
        case OBJTYPE_TIE_INTERCEPTOR:
        case OBJTYPE_TIE_BOMBER:
        case OBJTYPE_TIE_D:
        case OBJTYPE_CLOUD_CAR:
            /* initData = objGenerator_spawn * (INIT_FLOAT + MSG_INIT_VIA_ARGS; handler view tieFighter_init_args) */
            msgId = message_NewObjectFloatInit_46DF1C(tieFighter_HandleMessage_4AE850, spawnArgs,
                                                      (enum message_FlagWord)(MSG_INIT_VIA_ARGS | 0x2), 0x55u);
            break;
        case OBJTYPE_ATST:
            /* initData = objGenerator_spawn * (INIT_FLOAT + MSG_INIT_VIA_ARGS; AT-ST reads spawn args) */
            msgId = message_NewObjectFloatInit_46DF1C(atst_HandleMessage_492BC0, spawnArgs,
                                                      (enum message_FlagWord)(MSG_INIT_VIA_ARGS | 0x2), 0x55u);
            break;
        case OBJTYPE_YACHT:
            /* initData = objGenerator_spawn * (INIT_FLOAT + MSG_INIT_VIA_ARGS; handler view yacht_init_args) */
            msgId = message_NewObjectFloatInit_46DF1C(yachts_HandleMessage_4C19D0, spawnArgs,
                                                      (enum message_FlagWord)(MSG_INIT_VIA_ARGS | 0x2), 0x55u);
            break;
        case OBJTYPE_SHUTTLE:
        case OBJTYPE_HEAVY_SHUTTLE:
        case OBJTYPE_BOSS_SHUTTLE:
        case OBJTYPE_RAPTOR:
            /* initData = objGenerator_spawn * (INIT_FLOAT + MSG_INIT_VIA_ARGS; shuttle reads spawn args) */
            msgId = message_NewObjectFloatInit_46DF1C(shuttle_HandleMessage_4A7A20, spawnArgs,
                                                      (enum message_FlagWord)(MSG_INIT_VIA_ARGS | 0x2), 0x55u);
            break;
        case OBJTYPE_STORM_TROOPER:
        case OBJTYPE_REBEL_PILOT:
        case OBJTYPE_CIVILIAN:
        case OBJTYPE_BLACKGUARD:
            /* initData = objGenerator_spawn * (INIT_FLOAT + MSG_INIT_VIA_ARGS; storm trooper reads spawn args) */
            msgId = message_NewObjectFloatInit_46DF1C(stormTrooper_HandleMessage_4AAAA0, spawnArgs,
                                                      (enum message_FlagWord)(MSG_INIT_VIA_ARGS | 0x2), 0x55u);
            break;
        default:
            break;
    }
    tickDt = 1.0f / 30.0f;
    if ( msgId != 0xFFFF )
    {
        spawnArgs->cloneTemplate->objectId = msgId;
        /* data = float * (tick delta 1/30 s); the first tick primes the new object */
        message_PingTarget_46D80A(msgId, MSG_EVENT_TICK, &tickDt);
    }
    return msgId;
}
