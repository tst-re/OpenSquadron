/**
 * @file worldObjects_load.c
 * @brief Level model preload and module lifecycle: the model-variant
 *        selector, the per-type asset loader and the shutdown hook.
 *
 * Original source file: WorldObjects.c
 * (D:/Scoundrel/Code/RoguePC/src/Objects/WorldObjects.c)
 */

#include <stdio.h>

#include "internal/worldObjects_internal.h"

/** Walker tint {107, 115, 123} / 255, applied on Construction Yards. */
float worldObjects_walkerTint_600CC0[3] = { 0.41960785f, 0.4509804f, 0.48235294f };

/** Per-type "model already requested" flags, indexed by l3d_object.type (0..0x52). */
signed char worldObjects_typeLoaded_64C408[83];

/** Default model-path prefix: zero-filled, i.e. the empty string. */
char worldObjects_defaultPathPrefix_64C45C[4];

int __cdecl worldObjects_GetModelVariantFlag_46CA90(enum worldObjects_model_class modelClassId)
{
    int result;

    switch ( (int)modelClassId )
    {
        case 0:
            result = 0;
            break;
        case 1:
            result = 1;
            break;
        case 2:
            result = 1;
            break;
        case 3:
            result = 0;
            break;
        case 4:
            result = 0;
            break;
        case 5:
            result = 1;
            break;
        case 6:
            result = 0;
            break;
        case 7:
            result = 0;
            break;
        default:
            result = 0;
            break;
    }
    return result;
}

char worldObjects_LoadLevelModels_4C0100(void)
{
    BOOL hasModel;
    int shadowSlot;
    int objType;
    const char *pathPrefix;
    const char *modelName;
    uint8_t lodFlags;
    unsigned int objIdx;
    char pathBuf[40];
    float *tint;

    modelName = NULL;
    tint = NULL;
    memset(mission_ByteRegs_7041C0, 1, 6u);
    memset(worldObjects_typeLoaded_64C408, 0, 83u);
    memset(stormTrooper_animSet_7041B0, 0xFF, 0x10u);
    for ( objIdx = 0; objIdx < (unsigned int)l3d_LevelData_704040->numObjects; ++objIdx )
    {
        /* The binary tests byte +3 of the record (high byte of kind) and ANDs
         * the result with constant 0, so no object is ever skipped; that dead
         * test is omitted. */
        tint = NULL;
        objType = l3d_LevelData_704040->objects[objIdx]->type;
        pathPrefix = worldObjects_defaultPathPrefix_64C45C;
        lodFlags = 1;
        if ( !worldObjects_typeLoaded_64C408[objType] )
        {
            worldObjects_typeLoaded_64C408[objType] = 1;
            switch ( objType )
            {
                case OBJTYPE_TIE_FIGHTER:
                    pathPrefix = IMP_STUFF_PATH_600CCC;
                    modelName = TIEFIGHTER_600CD8;
                    goto loadModel;
                case OBJTYPE_GUN_TURRET:
                    pathPrefix = IMP_STUFF_PATH_600D28;
                    if ( worldObjects_GetModelVariantFlag_46CA90(WOMODELCLASS_TURRET) )
                        modelName = GUN_TURRETL_600D34;
                    else
                        modelName = GUN_TURRET_600D40;
                    goto loadModel;
                case OBJTYPE_PROBE_DROID:
                    pathPrefix = IMP_STUFF_PATH_600D4C;
                    modelName = PRBDROID_600D58;
                    goto loadModel;
                case OBJTYPE_ATAT:
                    pathPrefix = IMP_STUFF_PATH_600FD0;
                    modelName = ATAT_600FDC;
                    /* game_levelId_704264 is read as a full dword here. */
                    if ( game_levelId_704264 == GAME_LV_CONSTRUCTION_YARDS )
                        tint = worldObjects_walkerTint_600CC0;
                    animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATAT_WALK_PATH_600FE4);
                    animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATAT_DIE_PATH_600FF8);
                    goto loadModel;
                case OBJTYPE_TIE_INTERCEPTOR:
                    pathPrefix = IMP_STUFF_PATH_600CE4;
                    modelName = TIEINTER_600CF0;
                    goto loadModel;
                case OBJTYPE_TIE_BOMBER:
                    shadows_EnsureMaterialLoaded_487710(13);
                    pathPrefix = IMP_STUFF_PATH_600CFC;
                    modelName = TIEBOMBER_600D08;
                    goto loadModel;
                case OBJTYPE_DEST_BUILDING:
                    pathPrefix = GNRC_STUFF_PATH_600D88;
                    modelName = DESTBUILD_600D94;
                    goto loadModel;
                case OBJTYPE_MISSILE_TURRET:
                    pathPrefix = IMP_STUFF_PATH_600D64;
                    /* Original quirk: the selection is inverted relative to
                     * the gun turret (flag 1 -> plain model, 0 -> "...l"), so
                     * the shipped build loads mis_turretl. */
                    if ( worldObjects_GetModelVariantFlag_46CA90(WOMODELCLASS_TURRET) )
                        modelName = MIS_TURRET_600D70;
                    else
                        modelName = MIS_TURRETL_600D7C;
                    goto loadModel;
                case OBJTYPE_ATST:
                    pathPrefix = IMP_STUFF_PATH_60100C;
                    if ( worldObjects_GetModelVariantFlag_46CA90(WOMODELCLASS_ATST) )
                        modelName = ATST_HI_601018;
                    else
                        modelName = ATST_601020;
                    if ( game_levelId_704264 == GAME_LV_CONSTRUCTION_YARDS )
                        tint = worldObjects_walkerTint_600CC0;
                    animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_WALK_PATH_601028);
                    animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_START_PATH_60103C);
                    animSystem_FindOrLoadAnim_45D183(IMP_STUFF_ATST_STOP_PATH_601054);
                    goto loadModel;
                case OBJTYPE_SHUTTLE:
                    pathPrefix = IMP_STUFF_PATH_600DB8;
                    modelName = SHUTTLE_600DC4;
                    goto loadModel;
                case OBJTYPE_TANK_DROID:
                    pathPrefix = IMP_STUFF_PATH_600DCC;
                    modelName = TANKDROID_600DD8;
                    goto loadModel;
                case OBJTYPE_WINGMAN:
                    /* Cleared again so every wingman object is visited;
                     * object_HasModel_4705EB prevents a second load. tint is
                     * always NULL here. */
                    worldObjects_typeLoaded_64C408[objType] = 0;
                    switch ( l3d_LevelData_704040->objects[objIdx]->wingmanType )
                    {
                        case WINGMAN_YWING:
                            modelName = WMYWNG_60118C;
                            shadowSlot = 3;
                            hasModel = object_HasModel_4705EB(WMYWNG_60118C);
                            break;
                        case WINGMAN_AWING:
                            modelName = WMAWNG_601194;
                            shadowSlot = 0;
                            hasModel = object_HasModel_4705EB(WMAWNG_601194);
                            break;
                        case WINGMAN_VWING:
                            modelName = WMVWNG_60119C;
                            shadowSlot = 1;
                            hasModel = object_HasModel_4705EB(WMVWNG_60119C);
                            break;
                        case WINGMAN_SPEEDER:
                            modelName = WMSPDR_6011A4;
                            shadowSlot = 4;
                            hasModel = object_HasModel_4705EB(WMSPDR_6011A4);
                            break;
                        case WINGMAN_FALCON:
                            modelName = WMFALC_6011AC;
                            shadowSlot = 5;
                            hasModel = object_HasModel_4705EB(WMFALC_6011AC);
                            break;
                        case WINGMAN_TIE:
                            modelName = TIE_6011B4;
                            shadowSlot = 7;
                            hasModel = object_HasModel_4705EB(TIE_6011B4);
                            break;
                        case WINGMAN_T16:
                            modelName = T16_6011B8;
                            shadowSlot = 6;
                            hasModel = object_HasModel_4705EB(T16_6011B8);
                            break;
                        default:
                            modelName = WMXWNG_601184;
                            shadowSlot = 2;
                            hasModel = object_HasModel_4705EB(WMXWNG_601184);
                            break;
                    }
                    if ( !hasModel )
                    {
                        sprintf(pathBuf, "pl_crafts/%s", modelName);
                        object_LoadModel_46FA6C(pathBuf, tint, 1, 0);
                    }
                    shadows_EnsureMaterialLoaded_487710(shadowSlot);
                    continue;
                case OBJTYPE_MEGA_TURRET:
                    pathPrefix = IMP_STUFF_PATH_6010C0;
                    if ( game_levelId_704264 == 4 )   /* GAME_LV_GERRARD_V */
                    {
                        modelName = G5TURRET_6010CC;
                    }
                    else if ( game_levelId_704264 == GAME_LV_DEATH_STAR )
                    {
                        modelName = DSTURRET_6010D8;
                    }
                    else
                    {
                        modelName = MEGATURRET_6010E4;
                    }
                    goto loadModel;
                case OBJTYPE_TIE_D:
                    pathPrefix = IMP_STUFF_PATH_600D14;
                    modelName = TIE_D_600D20;
                    goto loadModel;
                case OBJTYPE_RADAR_DISH:
                    pathPrefix = GNRC_STUFF_PATH_600DA0;
                    modelName = RADARDISH_600DAC;
                    goto loadModel;
                case OBJTYPE_REBEL_TRANSPORT:
                    pathPrefix = REB_STUFF_PATH_600DE4;
                    modelName = R_TRANSP_600DF0;
                    goto loadModel;
                case OBJTYPE_HEAVY_SHUTTLE:
                    pathPrefix = IMP_STUFF_PATH_600FA8;
                    modelName = HVYSHUT_600FB4;
                    goto loadModel;
                case OBJTYPE_CARGO:
                    pathPrefix = IMP_STUFF_PATH_600DFC;
                    modelName = CARGO01_600E08;
                    goto loadModel;
                case OBJTYPE_REBEL_COMBAT:
                    pathPrefix = REB_STUFF_PATH_600E3C;
                    modelName = R_COMBAT_600E48;
                    goto loadModel;
                case OBJTYPE_TRAIN_CAR_A:
                case OBJTYPE_TRAIN_CAR_B:
                case OBJTYPE_TRAIN_CAR_C:
                    /* Train cars A/B/C share imp_stuff/train: mark all three loaded. */
                    worldObjects_typeLoaded_64C408[OBJTYPE_TRAIN_CAR_C] = 1;
                    worldObjects_typeLoaded_64C408[OBJTYPE_TRAIN_CAR_B] = 1;
                    worldObjects_typeLoaded_64C408[OBJTYPE_TRAIN_CAR_A] = 1;
                    pathPrefix = IMP_STUFF_PATH_6010F0;
                    modelName = TRAIN_6010FC;
                    goto loadModel;
                case OBJTYPE_SHIELD:
                    pathPrefix = GNRC_STUFF_PATH_600E54;
                    if ( l3d_LevelData_704040->objects[objIdx]->shieldHardened )
                        modelName = SHIELD_H_600E60;
                    else
                        modelName = SHIELD_600E6C;
                    lodFlags = 0;
                    goto loadModel;
                case OBJTYPE_TRAIN_PILOT:
                    pathPrefix = IMP_STUFF_PATH_601140;
                    modelName = TRAIN_PIL_60114C;
                    goto loadModel;
                case OBJTYPE_REBEL_TRAIN_A:
                case OBJTYPE_REBEL_TRAIN_B:
                    /* Rebel trains A/B share reb_stuff/r_train: mark both loaded. */
                    worldObjects_typeLoaded_64C408[OBJTYPE_REBEL_TRAIN_B] = 1;
                    worldObjects_typeLoaded_64C408[OBJTYPE_REBEL_TRAIN_A] = 1;
                    pathPrefix = REB_STUFF_PATH_601158;
                    modelName = R_TRAIN_601164;
                    goto loadModel;
                case OBJTYPE_REBEL_TRAIN_PILOT:
                    pathPrefix = REB_STUFF_PATH_60116C;
                    modelName = R_TR_PIL_601178;
                    goto loadModel;
                case OBJTYPE_WORLD_DEVASTATOR:
                    object_LoadModel_46FA6C(IMP_STUFF_WRLD_DVFX_PATH_600E74, tint, 0, 0);
                    pathPrefix = IMP_STUFF_PATH_600E88;
                    modelName = WRLD_DVSTR_600E94;
                    goto loadModel;
                case OBJTYPE_STORM_TROOPER:
                    pathPrefix = IMP_STUFF_PATH_600EA0;
                    modelName = TROOPER_600EAC;
                    goto loadModel;
                case OBJTYPE_REBEL_PILOT:
                    pathPrefix = REB_STUFF_PATH_600ECC;
                    modelName = R_PILOT_600ED8;
                    goto loadModel;
                case OBJTYPE_CIVILIAN:
                    pathPrefix = GNRC_STUFF_PATH_600EE0;
                    modelName = CIVILIAN_600EEC;
                    goto loadModel;
                case OBJTYPE_ASSAULT_BOAT:
                    pathPrefix = IMP_STUFF_PATH_600E10;
                    modelName = ASSBOAT_600E1C;
                    goto loadModel;
                case OBJTYPE_SKIMMER:
                    pathPrefix = IMP_STUFF_PATH_600E24;
                    modelName = WSKIMMER_600E30;
                    goto loadModel;
                case OBJTYPE_REBEL_TURRET:
                    pathPrefix = REB_STUFF_PATH_600EF8;
                    modelName = R_TURRET_600F04;
                    goto loadModel;
                case OBJTYPE_TALORAAN_TURRET:
                    pathPrefix = IMP_STUFF_PATH_600F10;
                    modelName = TAL_TURRET_600F1C;
                    goto loadModel;
                case OBJTYPE_CLOUD_CAR:
                    pathPrefix = GNRC_STUFF_PATH_600F28;
                    modelName = CLOUDCAR_600F34;
                    goto loadModel;
                case OBJTYPE_LANDING_PLATFORM:
                    if ( worldObjects_GetModelVariantFlag_46CA90(WOMODELCLASS_LANDING_PLATFORM) )
                        object_LoadModel_46FA6C(IMP_STUFF_LPLATFORMLO_PATH_600F40, tint, 1, 0x10000);
                    else
                        object_LoadModel_46FA6C(IMP_STUFF_LPLATFORM_PATH_600F58, tint, 1, 0x10000);
                    continue;
                case OBJTYPE_INVALID_45:
                    _assert(ZERO_60113C, WORLD_OBJECTS_C_601104, 249);
                    /* Original quirk: when the assert returns (Ignore), the
                     * common load block runs with modelName left from the
                     * previous object (NULL on the first) and the empty
                     * default prefix. */
                    goto loadModel;
                case OBJTYPE_ATPT:
                    pathPrefix = REB_STUFF_PATH_601068;
                    modelName = ATPT_I_HI_601074;
                    animSystem_FindOrLoadAnim_45D183(REB_STUFF_ATPT_WALK_PATH_601080);
                    animSystem_FindOrLoadAnim_45D183(REB_STUFF_ATPT_START_PATH_601094);
                    animSystem_FindOrLoadAnim_45D183(REB_STUFF_ATPT_STOP_PATH_6010AC);
                    goto loadModel;
                case OBJTYPE_BOSS_SHUTTLE:
                    pathPrefix = IMP_STUFF_PATH_600FBC;
                    modelName = BOSSHUT_600FC8;
                    goto loadModel;
                case OBJTYPE_POWER_GENERATOR:
                    pathPrefix = IMP_STUFF_PATH_600F6C;
                    modelName = PWRGEN_600F78;
                    goto loadModel;
                case OBJTYPE_TECH_ITEM:
                    pathPrefix = GNRC_STUFF_PATH_600F80;
                    modelName = POWERUP_600F8C;
                    lodFlags = 0;
                    goto loadModel;
                case OBJTYPE_RAPTOR:
                    pathPrefix = IMP_STUFF_PATH_600F94;
                    modelName = RAPTOR_600FA0;
                    goto loadModel;
                case OBJTYPE_BLACKGUARD:
                    pathPrefix = IMP_STUFF_PATH_600EB4;
                    modelName = BSOLDIER_600EC0;
                    goto loadModel;
                default:
                    modelName = NULL;
loadModel:
                    if ( modelName )
                    {
                        sprintf(pathBuf, "%s%s", pathPrefix, modelName);
                        if ( lodFlags )
                            object_LoadModel_46FA6C(pathBuf, tint, 1, 0);
                        else
                            object_LoadModel_46FA6C(pathBuf, tint, 0, 0);
                    }
                    break;
            }
        }
    }
    switch ( game_levelId_704264 )
    {
        case GAME_LV_JADE_MOON:
        case GAME_LV_CONSTRUCTION_YARDS:
        case GAME_LV_KESSEL_PRISONS:
        case GAME_LV_FEST:
        case GAME_LV_SULLUST:
        case GAME_LV_SEERDON:
            object_LoadModel_46FA6C(GNRC_STUFF_LAMPS_PATH_6011D4, tint, 1, 0x10000);
            break;
        default:
            break;
    }
    if ( worldObjects_typeLoaded_64C408[OBJTYPE_SHIELD] || game_levelId_704264 == GAME_LV_CALAMARI )
        shield_LoadPalette_4A79E2();
    /* Each block below sits behind a constant-true test in the binary; the
     * dead alternative loads the "..._lo" animation at speed 2.4. */
    if ( worldObjects_typeLoaded_64C408[OBJTYPE_STORM_TROOPER] )
    {
        sprintf(pathBuf, "%strp_anm_run", IMP_STUFF_PATH_6011E8);
        stormTrooper_animSet_7041B0[0].runTimerId = (int16_t)texAnim_LoadAnimation_48C617(ST_RUN_60120C, pathBuf);
        sprintf(pathBuf, "%strp_anm_sht", IMP_STUFF_PATH_6011E8);
        stormTrooper_animSet_7041B0[0].shootTimerId = (int16_t)texAnim_LoadAnimation_48C617(ST_SHT_601224, pathBuf);
        texAnim_SetAnimParams_48C451((uint16_t)stormTrooper_animSet_7041B0[0].runTimerId, 12.0f, 0);
        texAnim_SetAnimParams_48C451((uint16_t)stormTrooper_animSet_7041B0[0].shootTimerId, 12.0f, 0);
    }
    if ( worldObjects_typeLoaded_64C408[OBJTYPE_REBEL_PILOT] )
    {
        sprintf(pathBuf, "%sr_pilot_anm", REB_STUFF_PATH_601248);
        stormTrooper_animSet_7041B0[1].runTimerId = (int16_t)texAnim_LoadAnimation_48C617(RP_RUN_60126C, pathBuf);
        texAnim_SetAnimParams_48C451((uint16_t)stormTrooper_animSet_7041B0[1].runTimerId, 12.0f, 0);
    }
    if ( worldObjects_typeLoaded_64C408[OBJTYPE_CIVILIAN] )
    {
        sprintf(pathBuf, "%sciv_anm_run", GNRC_STUFF_PATH_601290);
        stormTrooper_animSet_7041B0[2].runTimerId = (int16_t)texAnim_LoadAnimation_48C617(CIV_RUN_6012B8, pathBuf);
        texAnim_SetAnimParams_48C451((uint16_t)stormTrooper_animSet_7041B0[2].runTimerId, 12.0f, 0);
    }
    if ( worldObjects_typeLoaded_64C408[OBJTYPE_BLACKGUARD] )
    {
        sprintf(pathBuf, "%sblk_anm_run", IMP_STUFF_PATH_6012DC);
        stormTrooper_animSet_7041B0[3].runTimerId = (int16_t)texAnim_LoadAnimation_48C617(IBU_RUN_601300, pathBuf);
        texAnim_SetAnimParams_48C451((uint16_t)stormTrooper_animSet_7041B0[3].runTimerId, 12.0f, 0);
    }
    return 1;
}

char worldObjects_Shutdown_4C0CAF(void)
{
    return 1;
}
