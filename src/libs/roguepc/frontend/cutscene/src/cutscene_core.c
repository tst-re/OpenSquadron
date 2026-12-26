/**
 * @file cutscene_core.c
 * @brief cutscene.lib lifecycle + script loader: active-view accessor, script
 *        existence predicate, script load/patch, per-level + per-session setup
 *        and teardown, two-pass craft-model loader, entry sort, and the
 *        vsync-snapped frame-delta helper.
 *
 * Faithful 1:1 port of cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

#include "app/reference_screen.h"

math_vec3 *cutscene_GetActiveViewPos_42A0A8(void)
{
    return cutscene_viewPos_647624;
}

char __cdecl cutscene_HasScript_42A0B2(uint8_t levelIndex, uint8_t cutsceneTypeId)
{
    char v3;

    v3 = cutsceneTypeId == CUTSCENE_INTRO;
    if ( cutsceneTypeId == CUTSCENE_EXTRP )
        v3 = 1;
    if ( levelIndex >= GAME_LV_BEGGARS_CANYON )
        v3 = 0;
    if ( levelIndex == GAME_LV_CORELLIA && cutsceneTypeId == CUTSCENE_SPECIAL )
        v3 = 1;
    if ( levelIndex == GAME_LV_LEC_LOGO && cutsceneTypeId == CUTSCENE_SPECIAL )
        return 1;
    return v3;
}

struct cutscene_data *__cdecl cutscene_LoadData_42A133(uint8_t levelIndex, uint8_t cutsceneTypeId)
{
    size_t v2;
    size_t v4;
    unsigned int i;
    unsigned int j;
    struct cutscene_data *cutsceneData;
    char buffer[32];

    sprintf(buffer, "cuts/id%d_%s", levelIndex, cutscene_CutseneTypeName_5ECD08[cutsceneTypeId]);
    cutsceneData = data_LoadRawData_469060(buffer, 256);
    cutscene_PatchPlayerCraftPaths_4312AE(cutsceneData, game_PlayerCraftKind_704221);
    cutscene_EntryCursor_64775C = 0;
    if ( levelIndex == GAME_LV_LEC_LOGO && (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 )
    {
        strcpy(cutsceneData->craftSlots[32].path, PL_CRAFTS_VWING_PATH_5EDFB8);
        strcpy(cutsceneData->craftSlots[35].path, PL_CRAFTS_VWING_PATH_5EDFC8);
    }
    cutscene_Objects_647630 = gsys_Malloc_5846F0(316 * cutsceneData->objectCount, 256);
    if ( !cutscene_Objects_647630 )
        _assert(CUT_OBJS_5EE00C, CUTSCENE_C_5EDFD8, 1294);
    memset(cutscene_Objects_647630, 0, 316 * cutsceneData->objectCount);
    for ( i = 0; i < cutsceneData->objectCount; ++i )
    {
        cutscene_Objects_647630[i].state = 0;
        cutscene_Objects_647630[i].animRate = 5.0f;
        cutscene_Objects_647630[i].fxEmitterMsgId = (uint16_t)-1;
        math_SetIdentity_568550(&cutscene_Objects_647630[i].transform);
        v2 = strlen(cutsceneData->craftSlots[i].path);
        v4 = v2 - 1;
        cutscene_Objects_647630[i].pathTrimIndex = (uint8_t)(v2 - 1);
        if ( strcmp(cutsceneData->craftSlots[i].path, PL_CRAFTS_T16_PATH_5EE018)
          && cutsceneData->craftSlots[i].path[v4] >= '0'
          && cutsceneData->craftSlots[i].path[v4] <= '9' )
        {
            while ( cutsceneData->craftSlots[i].path[v4] >= '0' && cutsceneData->craftSlots[i].path[v4] <= '9'
                 || cutsceneData->craftSlots[i].path[v4] == '_' )
                --v4;
            cutscene_Objects_647630[i].pathTrimIndex = (uint8_t)v4;
        }
    }
    cutscene_SortEntriesByOrder_42DB0A(cutsceneData);
    cutscene_LoadCraftModels_42B1C2(cutsceneData, levelIndex, 0);
    sfx_InitAll_4876F2();
    cutscene_LoadCraftModels_42B1C2(cutsceneData, levelIndex, 1);
    if ( levelIndex != GAME_LV_TALORAAN )
        tileCache_OnLevelReady_4CF997();
    cutscene_PreloadSongs_42D5F0(cutsceneData);
    for ( j = 0; j < 4; ++j )
    {
        cutscene_SongStreamHandles_646810[j] = 0xFFFFFFFFu;
        cutscene_VoiceHandles_647648[j] = -1;
    }
    return cutsceneData;
}

void cutscene_TeardownExtras_42A460(void)
{
    ;   /* Empty in the shipped build; the call slot is retained. */
}

void __cdecl cutscene_InitLevel_42A465(uint8_t levelIndex)
{
    struct layer *BackdropLayer_43266F;
    struct layer *layerNin;
    struct layer *layerF5;
    struct layer *layerFactor5;

    object_InitDirectory_46F820();
    world_FogStartFraction_703F44 = 0.89999998f;
    world_FogRange_703DC4 = 5.0f;
    hal_SetFogEnabled_56EA60(1u);
    world_LoadLevel_4D7BE6(world_LevelMaxTiles_5EDF68[levelIndex]);
    world_SetLODDistancePair_4D8A8C(16.0f, 24.0f);
    world_SetLODVisThreshold_4D8A7F((float)REFERENCE_SCREEN_HEIGHT / REFERENCE_LETTERBOX_VIEW_HEIGHT);
    /* world/world.h declares the handler's event parameter as uint16_t; the
     * message callback slot takes enum message_event_type (same 32-bit
     * cdecl ABI). */
    world_NodeId_704260 = message_NewObject_46DB96(
        (int (__cdecl *)(struct message_object *, enum message_event_type, void *))world_HandleMessage_4D4FC6,
        0, MSG_OMEM_SKIP, 0x64u);
    if ( world_NodeId_704260 == 0xFFFF )
        _assert(WORLD_NODE_ID_NEQ_NODEL_NIL_5EE05C, CUTSCENE_C_5EE028, 1427);
    switch ( levelIndex )
    {
        case GAME_LV_NONNAH:
            world_FogStartFraction_703F44 = 0.30000001f;
            break;
        case GAME_LV_CORELLIA:
            if ( game_CorelliaMedalCutscene_70426C[0] )
            {
                world_ClearColor_703F88.r = 0;
                world_ClearColor_703F88.g = 0;
                world_ClearColor_703F88.b = 0;
                cutscene_Backdrop_6475CC = cutscene_LoadBackdrop_431F8F(BIG_COR_5EE078, 64, 32, 0);
                BackdropLayer_43266F = cutscene_GetBackdropLayer_43266F(cutscene_Backdrop_6475CC);
                layers_Insert_43A665(cutscene_pool_647644, BackdropLayer_43266F, 0x14u);
                cutscene_BuildFireColorPalettes_430780();
            }
            break;
        case GAME_LV_CONSTRUCTION_YARDS:
            object_LoadModel_46FA6C(IMP_STUFF_ATST_PATH_5EE080, 0, 1, 0);
            object_LoadModel_46FA6C(IMP_STUFF_ATAT_PATH_5EE090, 0, 1, 0);
            break;
        case GAME_LV_CALAMARI:
            object_LoadModel_46FA6C(IMP_STUFF_WRLD_DVFX_PATH_5EE0A0, 0, 0, 0);
            break;
        case GAME_LV_LEC_LOGO:
            world_SetLODVisThreshold_4D8A7F(1.0f);
            world_ClearColor_703F88.r = (uint8_t)-1;
            world_ClearColor_703F88.g = (uint8_t)-1;
            world_ClearColor_703F88.b = (uint8_t)-1;
            cutscene_NinPcBackdrop_646714 = cutscene_LoadBackdrop_431F8F(NIN_PC_5EE0B4, 64, 32, 0);
            cutscene_F5Backdrop_64682C = cutscene_LoadBackdrop_431F8F(F5_5EE0BC, 64, 32, 0);
            cutscene_Factor5Backdrop_646710 = cutscene_LoadBackdrop_431F8F(FACTOR_5EE0C0, 128, 32, 1);
            layerNin = cutscene_GetBackdropLayer_43266F(cutscene_NinPcBackdrop_646714);
            layers_Insert_43A665(cutscene_pool_647644, layerNin, 0x14u);
            layerF5 = cutscene_GetBackdropLayer_43266F(cutscene_F5Backdrop_64682C);
            layers_Insert_43A665(cutscene_pool_647644, layerF5, 0x16u);
            layerFactor5 = cutscene_GetBackdropLayer_43266F(cutscene_Factor5Backdrop_646710);
            layers_Insert_43A665(cutscene_pool_647644, layerFactor5, 0x14u);
            world_FogStartFraction_703F44 = 0.97500002f;
            world_FogRange_703DC4 = 5.0f;
            break;
        default:
            break;
    }
    weapons_InitModule_4C632F();
    texAnim_AllocTable_48C380(16);
    shadows_ResetMaterialCache_48882E();
    particle_Init_4731E0();
    speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
}

void cutscene_ShutdownLevel_42A719(void)
{
    speech_Shutdown_48B0D8();
    world_UnloadLevel_4D8A11();
}

void __cdecl cutscene_LoadCraftModels_42B1C2(struct cutscene_data *data, uint8_t levelIndex, char allocPass)
{
    unsigned int flags;
    unsigned int flag;
    struct cutscene_craft_type *v5;
    int16_t v6;
    char *Str2;
    char v8;
    int16_t m;
    int16_t k;
    int16_t v11;
    int16_t i;
    int16_t j;
    uint8_t n;
    char craftPath[64];
    int v16;
    char Destination[1920];
    int v18;
    char Str1[64];

    /* v16/v18 are dedup loop counters that the binary keeps in byte stack
     * slots and masks with `and 0xff` on every read; the decompiler renders the
     * writes as LOBYTE() on otherwise-uninitialized ints. Ported verbatim
     * that leaves the upper 3 bytes as stack garbage, so `v18 < v16` and the
     * 32*v index reads walk out of bounds. Initialize the full int and mask
     * increments with (uint8_t) to reproduce the byte-slot semantics. */
    v16 = 0;
    for ( i = 0; i < 32; ++i )
        cutscene_AnimDataLod_646838[i] = 0;
    for ( j = 0; j < data->objectCount; ++j )
    {
        if ( (data->craftSlots[j].flags & 0x80) != 0 )
        {
            strcpy(craftPath, data->craftSlots[j].path);
            craftPath[cutscene_Objects_647630[j].pathTrimIndex + 1] = 0;
            for ( k = (int16_t)(strlen(craftPath) - 1); k >= 0; --k )
            {
                if ( craftPath[k] == '/' )
                {
                    ++k;
                    break;
                }
            }
            if ( k >= 0 )
                v6 = k;
            else
                v6 = 0;
            v11 = v6;
            if ( !cutscene_StrnDiffer_42BC9E(&craftPath[v6], L_5EE0C8, 2u) )
                v11 = v6 + 2;
            strcpy(Str1, craftPath);
            for ( m = v11; m < (int16_t)strlen(&Str1[v11]); m += 2 )
            {
                if ( Str1[m] >= 'A' && Str1[m] <= 'Z' )
                    Str1[m] |= 0x20u;
            }
            for ( n = 0;
                  strcmp(cutscene_CraftTypes_5ECF88[n].shortName, ASTERIX_5EE0CC)
               && strcmp(&Str1[v11], cutscene_CraftTypes_5ECF88[n].shortName);
                  ++n )
            {
                ;
            }
            if ( cutscene_StrnDiffer_42BC9E(craftPath, L_5EE0D0, 2u) )
            {
                v8 = 0;
                if ( strlen(cutscene_CraftTypes_5ECF88[n].pathLong) )
                    v5 = &cutscene_CraftTypes_5ECF88[n];
                else
                    v5 = (struct cutscene_craft_type *)craftPath;
                Str2 = (char *)v5;
                if ( levelIndex == GAME_LV_LEC_LOGO
                  && (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0
                  && !strcmp(v5->pathLong, PL_CRAFTS_VWING_PATH_5EE0D4) )
                {
                    Str2 = PL_CRAFTS_RMOBIL_PATH_5EE0E4;
                }
                v18 = 0;
                while ( v18 < v16 )
                {
                    if ( !strcmp(&Destination[32 * v18], Str2) )
                    {
                        v8 = 1;
                        break;
                    }
                    v18 = (uint8_t)(v18 + 1);
                }
                if ( !v8 && !allocPass )
                {
                    object_LoadModel_46FA6C(
                        Str2,
                        0,
                        (cutscene_CraftTypes_5ECF88[n].craftFlags & 0x40) != 0,
                        (cutscene_CraftTypes_5ECF88[n].craftFlags & 0x20) != 0 ? 0x10000 : 0);
                    strcpy(&Destination[32 * v16], Str2);
                    v16 = (uint8_t)(v16 + 1);
                }
            }
            if ( allocPass )
            {
                cutscene_Objects_647630[j].craftTypeIndex = n;
                cutscene_Objects_647630[j].craftFlags = cutscene_CraftTypes_5ECF88[n].craftFlags;
                if ( (cutscene_Objects_647630[j].craftFlags & 0x10) != 0 )
                {
                    cutscene_Objects_647630[j].simpleInstance = (struct object_simple_instance *)object_LookupAndDeepCopy_470C63(&Str1[v11]);
                    if ( !cutscene_Objects_647630[j].simpleInstance )
                        _assert(CUT_OBJS_I_SIMPLEINSTANCE_5EE12C, CUTSCENE_C_5EE0F8, 1912);
                    cutscene_Objects_647630[j].instance = cutscene_Objects_647630[j].simpleInstance;
                    flags = cutscene_Objects_647630[j].instance->header.modelData->sceneRoot->meshdef0->flags;
                    LOBYTE(flags) = flags & 0xF7;
                    cutscene_Objects_647630[j].instance->header.modelData->sceneRoot->meshdef0->flags = flags;
                    flag = cutscene_Objects_647630[j].simpleInstance->extra0.flags;
                    LOBYTE(flag) = flag & 0xF7;
                    cutscene_Objects_647630[j].simpleInstance->extra0.flags = flag;
                }
                else
                {
                    cutscene_Objects_647630[j].instance = object_LookupAndAllocInstance_4706D7(&Str1[v11]);
                    cutscene_Objects_647630[j].simpleInstance = 0;
                    if ( !cutscene_Objects_647630[j].instance )
                        _assert(CUT_OBJS_I_INSTANCE_5EE17C, CUTSCENE_C_5EE148, 1919);
                    if ( (cutscene_Objects_647630[j].craftFlags & 0x20) != 0
                      && (cutscene_Objects_647630[j].craftFlags & 0x40) == 0 )
                    {
                        object_SetFlags_471D89(&cutscene_Objects_647630[j].instance->header, 0, 0x10000u, 0);
                    }
                    sfxHolger_BindCraftGlows_4815A1(&cutscene_Objects_647630[j].glowAnim, cutscene_Objects_647630[j].instance);
                }
                cutscene_Objects_647630[j].instance->header.lodDepths =
                    (float *)cutscene_CraftTypes_5ECF88[n].distances;
                cutscene_Objects_647630[j].craftFx = 0;
                if ( (cutscene_Objects_647630[j].craftFlags & 1) != 0 )
                {
                    cutscene_Objects_647630[j].craftFx = craftFx_AllocState_4155AD(cutscene_Objects_647630[j].instance);
                    if ( !cutscene_Objects_647630[j].craftFx )
                        _assert(CUT_OBJS_I_CRAFTFX_5EE1C8, CUTSCENE_C_5EE194, 1933);
                }
                if ( (cutscene_Objects_647630[j].craftFlags & 4) != 0 )
                {
                    cutscene_Objects_647630[j].extraFx = shadows_AllocState_48785B(
                                                             cutscene_ShadowParams_5EDB08[n].xRadius,
                                                             cutscene_ShadowParams_5EDB08[n].zRadius,
                                                             cutscene_ShadowParams_5EDB08[n].shapeId);
                    cutscene_Objects_647630[j].extraFx->fadeHeight = 7.0f;
                    cutscene_Objects_647630[j].extraFx->lightSlant = 0.2f;
                }
                cutscene_Objects_647630[j].animLodIndex = 0xFFFF;
                if ( cutscene_CraftTypes_5ECF88[n].animDataPath[0] )
                {
                    if ( !cutscene_AnimDataLod_646838[n] )
                    {
                        cutscene_AnimDataLod_646838[n] = data_LoadRawData_469060(cutscene_CraftTypes_5ECF88[n].animDataPath, 256);
                        if ( !cutscene_AnimDataLod_646838[n] )
                            _assert(CUT_ANIMDATA_LOD_INDEX_5EE210, CUTSCENE_C_5EE1DC, 1948);
                        hal_RelocateAnimData_583B00(cutscene_AnimDataLod_646838[n]);
                    }
                    cutscene_Objects_647630[j].animLodIndex = hal_CreateSceneAnimTrack_583A70(
                                                                cutscene_Objects_647630[j].instance->part0.links[3],
                                                                cutscene_AnimDataLod_646838[n]);
                    cutscene_Objects_647630[j].animTrack = hal_EnableTrackChannel_583C80(
                                                             cutscene_Objects_647630[j].animLodIndex,
                                                             0);
                    hal_SetTrackDuration_583F20(cutscene_Objects_647630[j].animLodIndex, 1.0f);
                }
                if ( (cutscene_Objects_647630[j].craftFlags & 8) != 0 && (game_Options_704240 & 1) == 0 )
                {
                    object_SetFlags_471D89(&cutscene_Objects_647630[j].instance->header, 0, 0x20000000u, 0);
                    object_UncacheInstance_473139(&cutscene_Objects_647630[j].instance->header);
                }
                if ( cutscene_Objects_647630[j].craftTypeIndex == 14 )
                    worldDevastator_SpawnVortexes_4B8B6C(NULL, cutscene_Objects_647630[j].instance);
            }
        }
    }
}

char __cdecl cutscene_StrnDiffer_42BC9E(const char *s1, const char *s2, unsigned int n)
{
    uint16_t i;

    for ( i = 0; i < n; ++i )
    {
        if ( s1[i] != s2[i] )
            return 1;
    }
    return 0;
}

void __cdecl cutscene_SortEntriesByOrder_42DB0A(struct cutscene_data *data)
{
    struct cutscene_entry *src;
    uint16_t j;
    uint16_t i;
    struct cutscene_entry *entry;
    char dst[24];

    if ( data->entryCount > 1u )
    {
        for ( i = 0; i < data->entryCount; ++i )
        {
            for ( j = i + 1; j < data->entryCount; ++j )
            {
                src = &data->entries[i];
                entry = &data->entries[j];
                if ( data->entries[i].order > data->entries[j].order )
                {
                    memcpy(dst, src, 0x18u);
                    memcpy(src, entry, 0x18u);
                    memcpy(entry, dst, 0x18u);
                }
            }
        }
    }
}

void __cdecl cutscene_StartupSession_42DBF1(struct hal_scene_view *sceneView, uint8_t levelIndex)
{
    memcpy(&cutscene_AppSettingsBackup_6474E8, &app_settings_5F8898, 0x4Cu);
    cutscene_BaseXResolution_647750 = REFERENCE_SCREEN_WIDTH;
    cutscene_LetterboxHeight_646250 = REFERENCE_LETTERBOX_VIEW_HEIGHT;
    cutscene_LetterboxMargin_646298 = (uint16_t)((int32_t)((double)app_settings_5F8898.display.yResolution *
                                                           REFERENCE_LETTERBOX_BAR_HEIGHT / REFERENCE_SCREEN_HEIGHT));
    if ( levelIndex == GAME_LV_LEC_LOGO )
        cutscene_LetterboxMargin_646298 = 0;
    cutscene_BaseXResolution_647750 = app_settings_5F8898.display.xResolution;
    cutscene_LetterboxHeight_646250 = app_settings_5F8898.display.yResolution - 2 * cutscene_LetterboxMargin_646298;
    cutscene_BaseYResolution_6475C4 = app_settings_5F8898.display.yResolution;
    app_settings_5F8898.display.yResolution -= 2 * cutscene_LetterboxMargin_646298;
    app_settings_5F8898.graphics.viewportScaleX = cutscene_LetterboxMargin_646298;
    app_settings_5F8898.graphics.viewportScaleY = cutscene_LetterboxMargin_646298;
    app_settings_5F8898.sound.maxChannels = 18;
    app_settings_5F8898.sound.maxMelodicVoices = 16;
    app_settings_5F8898.sound.maxStreamingVoices = 6;
    app_ApplySettings_588070(&app_settings_5F8898.display, &app_settings_5F8898.graphics, &app_settings_5F8898.sound);
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90(DATA_5EE344);
    gsys_RegisterResource_586B90(DATA2_5EE34C);
    game_SessionStartHook_488860(2);
    message_InitNodePool_46D250();
    message_InitObjectPool_46D9C8();
    message_InitGroupIds_466160();
    audio_Init_45D2B0();
    text_Init_48CCF2(GAME_TXT_5EE354);
    subtitles_Init_48BB70();
    subtitles_SetPosition_48BC6E(0, -4);
    sceneView->lightList = 0;
    sceneView->overlayPass1 = 0;
    sceneView->overlayPass0 = 0;
    sceneView->viewportWidth = cutscene_BaseXResolution_647750;
    sceneView->viewportHeight = cutscene_LetterboxHeight_646250;
    sceneView->centerX = cutscene_BaseXResolution_647750 / 2;
    sceneView->centerY = cutscene_LetterboxHeight_646250 / 2;
    sceneView->fov = 65.0f;
    sceneView->nearClip = 0.1171875f;
    sceneView->farClip = 93.75f;
    hal_SetDitherMode_56E9C0(1u);
    cutscene_TopLayerPool_64623C = layers_CreatePool_43A5B0(4u);
    cutscene_pool_647644 = layers_CreatePool_43A5B0(4u);
}

void cutscene_ShutdownSession_42DDF2(void)
{
    text_Shutdown_48CE2C();
    gsys_UnregisterResource_586D40(game_DataResourceId_7051F0);
    gsys_UnregisterResource_586D40(0xFFFFFFFF);
    memcpy(&app_settings_5F8898, &cutscene_AppSettingsBackup_6474E8, 0x4Cu);
}

void __cdecl cutscene_PatchPlayerCraftPaths_4312AE(struct cutscene_data *data, uint8_t playerCraftSelection)
{
    unsigned int i;
    unsigned int craftSlotIndex;

    for ( i = 0; i < data->entryCount; ++i )
    {
        if ( data->entries[i].type == CUTSCENE_ENTRY_SET_REMAP_FLAG )
            cutscene_RemapHiToDstFlag_6475C8 = (uint16_t)data->entries[i].setRemapFlag.value;
        if ( game_CorelliaMedalCutscene_70426C[0] && !cutscene_DifficultyTier_647620 )
        {
            if ( data->entries[i].type == CUTSCENE_ENTRY_OBJECT_SHOW && data->entries[i].objectShow.objectIndex == 27 )
                data->entries[i].type = CUTSCENE_ENTRY_OBJECT_HIDE;
            if ( data->entries[i].type == CUTSCENE_ENTRY_PLAY_SPEECH )
            {
                data->entries[i].type = CUTSCENE_ENTRY_OBJECT_HIDE;
                data->entries[i].objectHide.objectIndex = 27;
            }
        }
        if ( data->entries[i].type == CUTSCENE_ENTRY_SET_PLAYER_CRAFT )
        {
            craftSlotIndex = data->entries[i].setPlayerCraft.craftSlotIndex;
            if ( data->entries[i].setPlayerCraft.falconSlotIndex )
            {
                if ( playerCraftSelection == CRAFT_FALCON )
                {
                    craftSlotIndex = data->entries[i].setPlayerCraft.falconSlotIndex;
                    if ( craftSlotIndex == 99 )
                        return;
                }
            }
            switch ( playerCraftSelection )
            {
                case CRAFT_XWING:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_XWING_PATH_5EE54C);
                    break;
                case CRAFT_YWING:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_YWING_PATH_5EE55C);
                    break;
                case CRAFT_AWING:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_AWING_PATH_5EE56C);
                    break;
                case CRAFT_VWING:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_VWING_PATH_5EE57C);
                    break;
                case CRAFT_SNOWSPEEDER:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_SNOWSPEEDER_PATH_5EE58C);
                    break;
                case CRAFT_FALCON:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_FALCON_PATH_5EE5A4);
                    break;
                case CRAFT_TIE:
                    strcpy(data->craftSlots[craftSlotIndex].path, TIE_INTER_5EE5B8);
                    break;
                case CRAFT_T16:
                    strcpy(data->craftSlots[craftSlotIndex].path, PL_CRAFTS_T16_PATH_5EE5C4);
                    break;
                case CRAFT_KOELSCH:
                    strcpy(data->craftSlots[craftSlotIndex].path, KOELSCH_5EE5D4);
                    break;
                default:
                    continue;
            }
        }
    }
}

float cutscene_GetFrameDt_431C20(void)
{
    double remainder;
    float renderTime;
    float remainderF;
    struct hal_frame_timing timing;

    hal_GetFrameTiming_56A0F0(&timing);
    renderTime = timing.renderTime;
    ++render_FrameCounter_704FE4;
    remainder = fmod(renderTime, timing.vsyncInterval);
    remainderF = (float)remainder;
    if ( remainder > 0.0f )
    {
        if ( (double)remainderF / timing.vsyncInterval >= 0.5f )
            renderTime = (float)((double)renderTime + timing.vsyncInterval - remainderF);
        else
            renderTime = (float)((double)renderTime - remainderF);
    }
    if ( renderTime <= 0.0f )
        renderTime = 0.016666668f;
    return renderTime;
}
