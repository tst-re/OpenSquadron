/**
 * @file gameLoop.c
 * @brief gameLoop.lib -- central in-mission loop hub: level build plus the
 *        per-frame pause / death / respawn / cutscene / exit-countdown state
 *        machine that drives one flying mission.
 *
 * Faithful 1:1 port of GameLoop.c (D:\Scoundrel\Code\RoguePC\src\main\).
 * Every gameplay-module callee (craft / cockpit / camera / viewport / message /
 * object / world / l3d / ai / aiSys / score / speech / songMgr / soundBoxes /
 * snd / hal / controller / subtitles / text / particle / trails / sfx /
 * weapons / app / glide) is declared in gameLoop_internal.h (canonical
 * headers where they exist) and resolves at the final EXE link. math.lib is
 * the only linked dependency.
 */

#include "internal/gameLoop_internal.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>


/* ----- (0043AFED) ------------------------------------------------------- */
void gameLoop_ResetMissionObjectives_43AFED(void)
{
    unsigned int viewport;

    for ( viewport = 0; !viewport; viewport = 1 )
    {
        craft_SecondaryWeaponType_704942 = craft_SecondaryWeaponSelection_704223;
        craft_SecondaryWeaponCount_704943 = game_GetCraftSecondaryCount_43BE72(
                                              game_PlayerCraftKind_704221,
                                              craft_SecondaryWeaponSelection_704223);
    }
    mission_SecondaryFlagBits_704945 = 0;
    mission_PrimaryFlagBits_704946 = 0;
    score_LevelObjectiveCount_704947 = 0;
    memset(&mission_RunStats_7041D0, 0, 0x10u);
}

/* ----- (0043BF08) ------------------------------------------------------- */
void gameLoop_CacheLoadSaveFlags_43BF08(void)
{
    loadsave_UnlockFlagsAtLevelStart_704948 = loadsave_Flags_70423C[0] & 0xFFFC00;
}

/* ----- (00469B70) ------------------------------------------------------- */
void gameLoop_ResetCameraState_469B70(void)
{
    int viewport;

    for ( viewport = 0; viewport < 1; ++viewport )
    {
        math_SetIdentity_568550(&world_CraftSlots_704D40[viewport].cv.matrixSlot);
        world_CraftSlots_704D40[viewport].deviceActive = 0;
        world_CraftSlots_704D40[viewport].cv.field_294 = 0;
        world_CraftSlots_704D40[viewport].cv.field_298 = 0;
    }
    world_CraftSlots_704D40[0].deviceActive = 1;
    camera_FreezeAll_7051F5 = 0;
    gameLoop_WriteOnlyFlag_7051F4 = 0;
    camera_FreeLookEnableA_7051F6 = 0;
    camera_PausedExceptBlend_704FED = 0;
    gameLoop_WriteOnlyFlag_704FF6 = 0;
    gameLoop_WriteOnlyFlag_705500 = 0;
    gameLoop_WriteOnlyFlag_705130 = 0;
}

/* ----- (00469FA0) ------------------------------------------------------- */
void gameLoop_InitLevel_469FA0(void)
{
    int worldLoadBudget;
    int viewport;
    int camViewport;
    int craftViewport;
    int reg;
    camera_state *cam;
    int craftIndices[1];

    if ( (game_Options_704240 & 0x20) != 0 || (game_Options_704240 & 0x40) != 0 )
        srand(1u);
    message_InitNodePool_46D250();
    message_InitObjectPool_46D9C8();
    message_InitGroupIds_466160();
    object_InitDirectory_46F820();
    hal_SetFogEnabled_56EA60(1u);
    texAnim_AllocTable_48C380(16);
    texAnim_ResetPaletteCycles_48C8AA();
    audio_Init_45D2B0();
    animSystem_InitAnimCache_45D0F0();
    aiSys_ResetSubsystems_40AB80();
    gameEvents_Init_469C20();
    particle_Init_4731E0();
    shadows_ResetMaterialCache_48882E();
    hal_SetDitherMode_56E9C0(1u);
    text_Init_48CCF2(GAME_TXT_5F8708);
    subtitles_Init_48BB70();
    subtitles_SetPosition_48BC6E(game_PlayerCraftKind_704221 != 4 ? 0x24 : 0, -10);
    game_DifficultyIndex_705508 = game_LevelState_704220.selectedDifficulty; /* 0x704222, movzx */
    game_levelId_704264 = game_LevelState_704220.currentLevel;              /* dword store */
    mission_PauseFlag_704D28 = MISSION_PAUSE_NONE;
    l3d_VisibilityFlags_704D24 = 0;
    mission_ModeFlags_704D38 = 0;
    game_MissionSettleFrames_704CE0 = 0;
    gameLoop_ResetMissionObjectives_43AFED();
    gameLoop_CacheLoadSaveFlags_43BF08();
    if ( game_levelId_704264 == 10 )
        l3d_VisibilityFlags_704D24 |= 0x200u;           /* Taloraan (10) */
    if ( (loadsave_Flags_70423C[0] & 0x10) != 0 )
        l3d_VisibilityFlags_704D24 &= ~0x80u;          /* loadsave bit 0x10 set -> clear 0x80 */
    else
        l3d_VisibilityFlags_704D24 |= 0x80u;           /* loadsave bit 0x10 clear -> set 0x80 */
    camera_FreezeAll_7051F5 = 0;
    gameLoop_WriteOnlyFlag_7051F4 = 0;
    camera_FreeLookEnableA_7051F6 = 0;
    camera_PausedExceptBlend_704FED = 0;
    gameLoop_WriteOnlyFlag_704FF6 = 0;
    gameLoop_WriteOnlyFlag_705500 = 0;
    gameLoop_WriteOnlyFlag_705130 = 0;
    game_MissionFrameCounter_705504 = 0;
    render_FrameCounter_704FE4 = 0;
    memset(&mission_Counters_70525C[1], 0, 0x200u);      /* indices 1..128 only; index 0 is kept */
    memset(&mission_GameSystemFlags_70547F[1], 0, 0x80u);
    gameLoop_ResetCameraState_469B70();
    controller_InitLevelPlayerState_466A73();
    for ( viewport = 0; viewport < 1; ++viewport )
    {
        controller_ConsumeEvent_46861E(viewport, 0);
        controller_ConsumeEvent_46861E(viewport, 2);
        controller_ConsumeEvent_46861E(viewport, 1);
        controller_ConsumeEvent_46861E(viewport, 15);
        if ( game_PlayerCraftKind_704221 != 1 )
            controller_ConsumeEvent_46861E(viewport, 17);
    }
    controller_ConsumeEvent_46861E(viewport, 33);       /* loop counter after the loop: device 1 */
    camera_ResetDeepCopyInstances_461624();
    camera_InitSubsystem_461711();
    for ( camViewport = 0; camViewport < 1; ++camViewport )
    {
        cam = camera_Ring_705520[camViewport];
        if ( viewport_States_705000[camViewport].activeFlag )
        {
            cam->flagWord &= ~1u;                       /* clear flagWord bit 0x1 (16-bit and) */
            cam->targetMatrix = &world_CraftSlots_704D40[camViewport].cv.matrixSlot;
            camera_BuildTransformFromPosHpr_45DB4F(cam, &hpr, &hpr);
            cam->type = CAM_FOLLOW_TARGET;
        }
    }
    weapons_InitModule_4C632F();
    worldLoadBudget = game_GetWorldMaxTiles_46CAF9();
    world_LoadLevel_4D7BE6(worldLoadBudget);
    /* world.h types the handler's event as uint16_t (same ABI as the enum). */
    world_NodeId_704260 = message_NewObject_46DB96((message_callback)world_HandleMessage_4D4FC6, 0, MSG_OMEM_SKIP, 0x64u);
    if ( world_NodeId_704260 == 0xFFFF )
        _assert(WORLD_NODE_ID_NEQ_NODEL_NIL_5F8744, GAME_LOOP_C_5F8714, 286);
    for ( craftViewport = 0; craftViewport < 1; ++craftViewport )
        craftIndices[craftViewport] = game_PlayerCraftKind_704221;
    gameLoop_SpawnPlayerCraft_46B8EE(craftIndices);
    score_Init_47EECC();
    speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
    audio_AddSndListener_45D380();
    songMgr_InitForLevel_488870();
    songMgr_BuildSongList_488CD7();
    snd_SendCommand_5933DA(0x7Au, 0x3E8u, 0xFEu);       /* __fastcall: cl = 0x7A, dx = 1000, stack = 0xFE */
    game_ElapsedSeconds_704268 = 0.0f;
    game_MissionClockSeconds_704CDC = 0.0f;
    for ( reg = 0; reg < 8; ++reg )
        mission_FloatRegs_704D00[reg] = 0.0f;
    mission_RunStats_7041D0.completionTime = 0;
    mission_RunStats_7041D0.shotsFired = 0;
    mission_RunStats_7041D0.shotsHit = 0;
    mission_RunStats_7041D0.enemiesDestroyed = 0;
    mission_RunStats_7041D0.friendlySaves = 0;
    mission_RunStats_7041D0.bonusesCollected = 0;
    score_NotifyRespawn_47EF36();
    if ( !l3d_FindBoxByName_4CBA48(PLAYER_STARTPOSITION_5F8760) )
        _assert(PL_PARAM_NEQ_NULL_5F87A8, GAME_LOOP_C_5F8778, 336);
    aiSys_InitializeCurrentLevel_40AB20();
    sfx_InitAll_4876F2();
    if ( game_levelId_704264 != 10 )
        tileCache_OnLevelReady_4CF997(0x1000);          /* the callee is an empty hook and ignores it */
}

/* ----- (0046A3E4) ------------------------------------------------------- */


void __cdecl gameLoop_RunMissionLoop_46A3E4(void)
{
    float frameTime;
    float tickPayload[2];
    int i;
    struct viewport_state *viewport;
    struct game_mission_render_payload payload;
    struct hal_frame_timing frameTiming;
    float dt;

    tickPayload[1] = 0.0f;
    payload.field_4C = 0;
    game_MissionSettleFrames_704CE0 = 3;
    if ( (game_Options_704240 & 0x20) != 0 )
        controller_LoadDemoFile_46625A(game_DemoIndex_704244);
    while ( (l3d_VisibilityFlags_704D24 & 0x40) == 0 )
    {
        hal_GetFrameTiming_56A0F0(&frameTiming);
        /* fcomp 0.0f / test ah,41h / jnz: 1/30 when the raw time is <= 0 or
         * NaN; the raw time is copied as a dword. */
        if ( frameTiming.rawFrameTime > 0.0f )
            memcpy(&frameTime, &frameTiming.rawFrameTime, sizeof(frameTime));
        else
            frameTime = 0.033333335f;
        memcpy(&dt, &frameTime, sizeof(dt));
        if ( frameTime > 0.1f )
            dt = 0.1f;
        if ( (game_Options_704240 & 0x20) != 0 )
            dt = controller_GetDemoFrameDt_466549(dt);
        memcpy(&tickPayload[0], &dt, sizeof(tickPayload[0]));
        input_PollAll_586180();
        controller_PerFrameUpdate_466AE7(dt);
        for ( i = 0; game_MissionModeTable_5F8620[i].mode != 255; ++i )
        {
            if ( ((1u << game_MissionModeTable_5F8620[i].mode) & mission_ModeFlags_704D38) != 0 )
            {
                if ( game_MissionModeTable_5F8620[i].handler(game_MissionModeTable_5F8620[i].mode, dt) )
                    mission_ModeFlags_704D38 &= ~(1u << game_MissionModeTable_5F8620[i].mode);
            }
        }
        switch ( mission_PauseFlag_704D28 )
        {
            case MISSION_PAUSE_NONE:
                gameLoop_TickActivePlay_46AE36();
                break;
            case MISSION_PAUSE_RESPAWN:
                gameLoop_UpdateRespawnSequence_46B04A(dt);
                break;
            case MISSION_PAUSE_COMPLETE:
                gameLoop_CommitAdvanceAfterSpeech_46AF8A();
                break;
            case MISSION_PAUSE_FAILED:
                gameLoop_CommitRestartAfterSpeech_46AF45();
                break;
            case MISSION_PAUSE_PAUSED:
                gameLoop_null_46AFC8();
                break;
            case MISSION_PAUSE_EXIT_COUNTDOWN:
                gameLoop_TickExitCountdown_46AFCD(dt);
                break;
            default:
                break;
        }
        if ( (l3d_VisibilityFlags_704D24 & 1) != 0 )
        {
            worldWater_StepWaterAnim_4D92A3(0.0f);
        }
        else
        {
            game_ElapsedSeconds_704268 = game_ElapsedSeconds_704268 + dt;
            game_MissionClockSeconds_704CDC = game_MissionClockSeconds_704CDC + dt;
            for ( i = 0; i < 8; ++i )
                mission_FloatRegs_704D00[i] = mission_FloatRegs_704D00[i] + dt;
            if ( mission_PauseFlag_704D28 == MISSION_PAUSE_NONE )
            {
                aiSys_TickCurrentLevel_40AB59(dt);
            }
            message_PingTarget_46D80A(message_GroupIds_7071A0[3], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[4], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[1], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[10], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[5], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[0], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[6], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[8], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[7], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[9], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[31], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[27], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[28], MSG_EVENT_TICK, tickPayload);
            message_PingTarget_46D80A(message_GroupIds_7071A0[30], MSG_EVENT_TICK, tickPayload);
            worldWater_StepWaterAnim_4D92A3(dt);
            gameEvents_Tick_469C51(dt);
        }
        speech_TickHook_48B717(dt);
        subtitles_Tick_48BE89(dt);
        message_PingTarget_46D80A(message_GroupIds_7071A0[11], MSG_EVENT_TICK, tickPayload);
        camera_HandleCycleInput_4618B5();
        camera_TickFrame_4645A1(dt);
        audio_PublishListener_45D6FF(dt);
        songMgr_Tick_489A15(dt);
        l3d_CullForActiveCamera_4CBB8E();
        ++game_MissionFrameCounter_705504;
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        camera_ClearRenderQueues_4644C2();
        for ( i = 0; i < 1; ++i )
        {
            viewport = &viewport_States_705000[i];
            if ( viewport->activeFlag )
            {
                payload.camera = &viewport->viewCamera;
                payload.renderListBackground = &viewport->renderListBackground;
                payload.renderListSecondary = &viewport->renderListSecondary;
                payload.renderListCockpit = &viewport->renderListCockpit;
                payload.renderListHud = &viewport->renderListHud;
                payload.clipRegionList = &viewport->clipRegionList;
                viewport->clipRegionList.count = 0;
                viewport->clipRegionList.regions = viewport->clipRegions;
                math_BuildPoseFromMatrix4x3_46F44C(&payload.cameraXform, &viewport->activeCamera->matrix);
                /* scratch node: field_18 (+0xB4) is not written */
                viewport->scratchNode.firstChild = NULL;
                viewport->scratchNode.field_08 = 0;
                viewport->scratchNode.prev_scene_node = NULL;
                viewport->scratchNode.nextSibling = NULL;
                viewport->scratchNode.field_14 = 0;
                viewport->scratchNode.renderList = &viewport->scratchObject;
                math_SetIdentityWithTranslation_5685B0(
                    &viewport->scratchNode.localTransform,
                    payload.cameraXform.position.x,
                    payload.cameraXform.position.y,
                    payload.cameraXform.position.z);
                viewport->scratchObject.indirectObject = NULL;
                viewport->scratchObject.prev = NULL;
                viewport->scratchObject.next = NULL;
                viewport->scratchObject.flags = 0x49000000u;
                viewport->scratchObject.lightList = 0;
                viewport->scratchObject.normalCount = 0;
                viewport->scratchObject.vertexCount = 0;
                viewport->scratchObject.meshGroupList = NULL;
                hal_ClearCacheRef_56E960(&viewport->scratchObject);
                payload.renderBucket = &viewport->scratchObject;
                message_PingTarget_46D80A(message_GroupIds_7071A0[3], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[4], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[1], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[5], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[0], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[6], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[8], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[7], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[9], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[10], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[26], MSG_EVENT_RENDER, &payload);
                message_PingTarget_46D80A(message_GroupIds_7071A0[11], MSG_EVENT_RENDER, &payload);
                if ( camera_SecondaryViewActive_7051F8 == 1 && world_NodeId_704260 != 0xFFFF )
                {
                    message_PingTarget_46D80A(world_NodeId_704260, MSG_EVENT_RENDER, &payload);
                }
                subtitles_PrepareForRender_48BD5C(&viewport->viewCamera);
                /* link the scratch node at the head of the view's scene list:
                 * node.next = head; head->prev = &node.next; node.prev = 0;
                 * head = &node */
                viewport->scratchNode.nextSibling = (struct hal_scene_node *)viewport->viewCamera.sceneRoot;
                if ( viewport->scratchNode.nextSibling )
                    viewport->scratchNode.nextSibling->prev_scene_node = &viewport->scratchNode.nextSibling;
                viewport->scratchNode.prev_scene_node = NULL;
                viewport->viewCamera.sceneRoot = (struct hal_scene_node *)&viewport->scratchNode;
            }
        }
        if ( (l3d_VisibilityFlags_704D24 & 1) == 0 )
        {
            texAnim_Update_48C52A(dt);
            texAnim_UpdatePaletteCycles_48C9B0(dt);
        }
        worldWater_StepAnimatedTextures_4D9B71(dt);
        if ( game_MissionSettleFrames_704CE0 <= 0 )
        {
            hal_SetClearColor_56EA70((char)world_ClearColor_703F88.r, (char)world_ClearColor_703F88.g,
                                     (char)world_ClearColor_703F88.b);
            camera_BuildRenderCommands_464604();
        }
        else
        {
            hal_SetClearColor_56EA70(0, 0, 0);
            for ( i = 0; i < 1; ++i )
            {
                viewport = &viewport_States_705000[i];
                if ( viewport->activeFlag )
                {
                    viewport->renderListBackground = NULL;
                    viewport->renderListSecondary = NULL;
                    viewport->renderListCockpit = NULL;
                    viewport->renderListHud = NULL;
                    viewport->clipRegionList.count = 0;
                    viewport->clipRegionList.regions = viewport->clipRegions;
                    hal_SetClipRegionList_56DF70(NULL);
                    hal_SetClearEnabled_56EA90(1u);
                    viewport->viewCamera.sceneRoot = NULL;
                    viewport->viewCamera.overlayPass0 = NULL;
                    viewport->viewCamera.overlayPass1 = NULL;
                    hal_BuildViewportCommands_56D110((struct hal_scene_view *)&viewport->viewCamera);
                }
            }
            --game_MissionSettleFrames_704CE0;
        }
        ++render_FrameCounter_704FE4;
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
        game_PollDevHotkeys_475082();
        game_AdjustLODForFramerate_474DED(dt);
        app_SetLODLevel_4752AD(-1);
    }
    hal_WaitForIdle_56E7C0();
}

/* ----- (0046ADB5) ------------------------------------------------------- */
void __cdecl gameLoop_ShutdownMission_46ADB5(void)
{
    mission_RunStats_7041D0.completionTime = (int)game_ElapsedSeconds_704268;
    songMgr_FadeOutAndReset_489961(0.80000001f);
    speech_StopAndDisable_48BA8D();
    speech_Shutdown_48B0D8();
    subtitles_Shutdown_48BCEC();
    weapons_ShutdownModule_4C64C8();
    worldObjects_Shutdown_4C0CAF();
    text_Shutdown_48CE2C();
    message_FreeObjectPool_46DA88();
    particle_Cleanup_47331C();
    audio_RemoveSndListener_45D431();
    audio_WaitAndFree_45D440();
    texAnim_FreeTable_48C3EE();
    object_FreeAllModels_46F942();
    message_FreeNodePool_46D342();
    l3d_FreeLevelData_4CBA16();
    world_UnloadLevel_4D8A11();
    songMgr_Shutdown_488C9B();
    animSystem_FreeAnimCache_45D129();
    aiSys_FinalizeCurrentLevel_40AB46();
    aiSys_FreeAllSlabs_40ABB2();
}

/* ----- (0046AE36) ------------------------------------------------------- */
void gameLoop_TickActivePlay_46AE36(void)
{
    int slotIdx;
    struct viewport_controller_state *slot;

    for ( slotIdx = 0; slotIdx < 1; ++slotIdx )
    {
        slot = &world_CraftSlots_704D40[slotIdx];
        if ( slot->deviceActive
          && controller_IsEventActive_46833E(slotIdx, KEYFN_PAUSE)
          && !camera_FreezeAll_7051F5
          && !camera_PausedExceptBlend_704FED )
        {
            mission_ModeFlags_704D38 |= MISSION_MODE_PAUSE;    /* request mode 4 -> gameLoop_EnterPause_46B1A4 */
            camera_FreeLookEnableA_7051F6 = 1;
            slot->cv.field_294 = 0;                    /* craft_state +0x294 / +0x298: write-only in this binary */
            slot->cv.field_298 = 30;
            controller_ConsumeEvent_46861E(slotIdx, KEYFN_FIRE_MAIN);
        }
    }
    if ( (loadsave_Flags_70423C[0] & 0x8000000) != 0 )
    {
        /* matrixSlot.m[9..11] = translation row, promoted to double; the
         * buffer is 92 bytes. */
        sprintf(
          gameLoop_DebugPosText_705200,
          "\nX %.3f Y %.3f Z %.3f\n",
          world_CraftSlots_704D40[0].cv.matrixSlot.m[9],
          world_CraftSlots_704D40[0].cv.matrixSlot.m[10],
          world_CraftSlots_704D40[0].cv.matrixSlot.m[11]);
        hal_DrawDebugString_56F5C0(gameLoop_DebugPosText_705200);
    }
}

/* ----- (0046AF45) ------------------------------------------------------- */
void gameLoop_CommitRestartAfterSpeech_46AF45(void)
{
    if ( !gameLoop_PhaseStep_704D20 )
    {
        if ( speech_IsIdle_48BA54() )
        {
            game_MenuEntryState_704944 = 1;             /* 0x46AF5C: stored first ... */
            game_MenuEntryState_704944 = 2;             /* 0x46AF63: ... then 2 = restart */
            mission_ModeFlags_704D38 |= MISSION_MODE_EXIT;
            ++gameLoop_PhaseStep_704D20;                           /* latches the commit (runs once) */
        }
    }
}

/* ----- (0046AF8A) ------------------------------------------------------- */
void gameLoop_CommitAdvanceAfterSpeech_46AF8A(void)
{
    if ( !gameLoop_PhaseStep_704D20 )
    {
        if ( speech_IsIdle_48BA54() )
        {
            game_MenuEntryState_704944 = 1;             /* 1 = advance to the next level */
            mission_ModeFlags_704D38 |= MISSION_MODE_EXIT;
            ++gameLoop_PhaseStep_704D20;                           /* latches the commit (runs once) */
        }
    }
}

/* ----- (0046AFC8) ------------------------------------------------------- */
void gameLoop_null_46AFC8(void)
{
    ;
}

/* ----- (0046AFCD) ------------------------------------------------------- */
void __cdecl gameLoop_TickExitCountdown_46AFCD(float dt)
{
    double remaining;
    struct score_hud_element_color wipeColor = { 0, 0, 0, 0xFF };

    /* Second compare is fcomp; test ah,41h; jz skip: taken for <= 0.5 OR NaN,
     * on the unrounded difference. */
    if ( gameLoop_PhaseTimer_704D30 > 0.5f && !((double)gameLoop_PhaseTimer_704D30 - (double)dt > 0.5) )
        score_StartScreenWipe_47EF53(&wipeColor, 2.0f);
    remaining = (double)gameLoop_PhaseTimer_704D30 - (double)dt;
    gameLoop_PhaseTimer_704D30 = (float)remaining;                     /* fst stores the rounded value ... */
    if ( !(remaining >= 0.0) )                           /* ... the compare uses the unrounded st0; < 0 OR NaN */
        l3d_VisibilityFlags_704D24 |= 0x40u;
}

/* ----- (0046B04A) ------------------------------------------------------- */
void __cdecl gameLoop_UpdateRespawnSequence_46B04A(float dt)
{
    uint16_t craftMsgId;

    gameLoop_PhaseTimer_704D30 = gameLoop_PhaseTimer_704D30 + dt;                       /* phase timer, rounded to float by fstp */
    if ( !snd_IsInitialized_593DB0() && !gameLoop_PhaseStep_704D20 )
        gameLoop_PhaseStep_704D20 = gameLoop_PhaseTimer_704D30 > 1.0f;             /* no sound system: phase 0 -> 1 once timer > 1.0f */
    /* test ah,41h; jnz: only a timer > 7.0f (not NaN) leaves phase 0. */
    if ( gameLoop_PhaseStep_704D20 || !(gameLoop_PhaseTimer_704D30 > 7.0f) )
    {
        if ( gameLoop_PhaseStep_704D20 == 1 )
        {
            craftMsgId = world_GetPlayerCraftMsgId_4D9D7D(gameLoop_DeadPlayerSlot_704D34);
            message_PingTarget_46D80A(craftMsgId, MSG_EVENT_RESPAWN, 0);
            gameLoop_PhaseTimer_704D30 = 0.0f;
            gameLoop_PhaseStep_704D20 = 2;
        }
        else if ( gameLoop_PhaseStep_704D20 == 2 && gameLoop_PhaseTimer_704D30 >= 1.0f )
        {
            score_NotifyRespawn_47EF36();
            aiSys_RestartCurrentLevel_40AB33();
            songMgr_RestartCurrentSong_489141();
            soundBoxes_BroadcastReset_4AAA7E();
            speech_StopAndDisable_48BA8D();
            speech_Reenable_48BADB();
            mission_PauseFlag_704D28 = MISSION_PAUSE_NONE;   /* back to active play; phase byte stays 2 */
        }
    }
    else
    {
        gameLoop_PhaseStep_704D20 = 1;
    }
}

/* ----- (0046B141) ------------------------------------------------------- */
int __cdecl gameLoop_BeginExitCountdown_46B141(int modeCode, float dt)
{
    int slotIdx;

    (void)modeCode;
    (void)dt;
    for ( slotIdx = 0; slotIdx < 1; ++slotIdx )
        controller_ReleaseEvent_468688(slotIdx, KEYFN_FIRE_MAIN);
    if ( mission_PauseFlag_704D28 != MISSION_PAUSE_EXIT_COUNTDOWN )
    {
        mission_PauseFlag_704D28 = MISSION_PAUSE_EXIT_COUNTDOWN;
        snd_SendCommand_5933DA(0, 0x3E8u, 0xFFu);       /* fastcall: target 0 (cl), 1000 (dx), slot 0xFF (broadcast) */
        gameLoop_PhaseTimer_704D30 = 1.1f;                              /* exit countdown seconds */
    }
    return 1;
}

/* ----- (0046B1A4) ------------------------------------------------------- */
int __cdecl gameLoop_EnterPause_46B1A4(int modeCode, float dt)
{
    int slotIdx;
    struct viewport_controller_state *slot;

    (void)modeCode;
    (void)dt;
    if ( mission_PauseFlag_704D28 == MISSION_PAUSE_NONE )
    {
        mission_PauseFlag_704D28 = MISSION_PAUSE_PAUSED;
        l3d_VisibilityFlags_704D24 |= 1u;               /* bit 0x01: paused */
        /* 1 when bit 0x100 was clear; gameLoop_LeavePause_46B2C5 and
         * score_TickPauseMenu_47C45D clear bit 0x100 again only then. */
        gameLoop_PauseSetsBit100_704D2C = (l3d_VisibilityFlags_704D24 & 0x100u) == 0;
        l3d_VisibilityFlags_704D24 |= 0x100u;
        camera_FreezeAll_7051F5 = 1;
        camera_FreeLookEnableA_7051F6 = 1;
        input_StopAllActiveFFEffects_584E20();
        snd_AuxRampSetLocked_593722(0x32u, 0x1F4u, 0xFDu);
        snd_AuxRampSetLocked_593722(0, 0x1F4u, 0xFEu);
        speech_Pause_48BAEE();
        speech_MusicDuckActive_7041CE = 0;
        for ( slotIdx = 0; slotIdx < 1; ++slotIdx )
        {
            slot = &world_CraftSlots_704D40[slotIdx];
            if ( slot->deviceActive
              && controller_IsEventActive_46833E(slotIdx, KEYFN_PAUSE)
              && !camera_FreezeAll_7051F5
              && !camera_PausedExceptBlend_704FED )
            {
                slot->cv.field_294 = 0;                 /* never reached: camera_FreezeAll_7051F5 was set above */
                slot->cv.field_298 = 30;
                controller_ConsumeEvent_46861E(slotIdx, KEYFN_FIRE_MAIN);
            }
        }
    }
    return 1;
}

/* ----- (0046B2C5) ------------------------------------------------------- */
int __cdecl gameLoop_LeavePause_46B2C5(int modeCode, float dt)
{
    int slotIdx;

    (void)modeCode;
    (void)dt;
    if ( mission_PauseFlag_704D28 == MISSION_PAUSE_PAUSED )
    {
        mission_PauseFlag_704D28 = MISSION_PAUSE_NONE;
        l3d_VisibilityFlags_704D24 &= ~1u;
        if ( gameLoop_PauseSetsBit100_704D2C )
            l3d_VisibilityFlags_704D24 &= ~0x100u;      /* only if gameLoop_EnterPause_46B1A4 set it */
        camera_FreezeAll_7051F5 = 0;
        camera_FreeLookEnableA_7051F6 = 0;
        snd_AuxRampSetLocked_593722(0x7Fu, 0x1F4u, 0xFDu);
        snd_AuxRampSetLocked_593722(0x7Fu, 0x1F4u, 0xFEu);
        speech_Resume_48BB04();
        for ( slotIdx = 0; slotIdx < 1; ++slotIdx )
        {
            /* camera_FreezeAll_7051F5 was cleared above, so that test always passes. */
            if ( world_CraftSlots_704D40[slotIdx].deviceActive && !camera_FreezeAll_7051F5 && !camera_PausedExceptBlend_704FED )
                controller_ReleaseEvent_468688(slotIdx, KEYFN_FIRE_MAIN);
            glide_sub_573D40();                         /* cl = (u8)slotIdx is loaded; the callee (mov al, 1; retn) ignores it */
        }
    }
    return 1;
}

/* ----- (0046B3AC) ------------------------------------------------------- */
int __cdecl gameLoop_HandleMissionEndEvent_46B3AC(int modeCode, float dt)
{
    (void)dt;
    if ( mission_PauseFlag_704D28 )
        return 0;
    if ( modeCode == 3 )
    {
        mission_PauseFlag_704D28 = MISSION_PAUSE_COMPLETE;
    }
    else if ( modeCode == 2 )
    {
        mission_PauseFlag_704D28 = MISSION_PAUSE_FAILED;
    }
    else
    {
        if ( (game_Options_704240 & 0x20) != 0 )
        {
            mission_ModeFlags_704D38 |= MISSION_MODE_EXIT;   /* demo playback: exit, menu entry state 4 */
            game_MenuEntryState_704944 = 4;
            return 1;
        }
        weapons2_BackupSecondaryAmmo_421865();
        if ( game_levelId_704264 == 16 )
        {
            mission_ModeFlags_704D38 |= MISSION_MODE_FAILED; /* Beggar's Canyon: death fails the run; no life spent */
            return 1;
        }
        if ( (game_CheatFlags_704248[0] & CHEATF_INFINITE_LIVES) != 0 )
            ++game_PlayerLives_704940[gameLoop_DeadPlayerSlot_704D34];
        if ( --game_PlayerLives_704940[gameLoop_DeadPlayerSlot_704D34] )
        {
            songMgr_QueueBoxSong_48A6D1(29, 55, 0, 1);
            mission_PauseFlag_704D28 = MISSION_PAUSE_RESPAWN;
        }
        else
        {
            game_MenuEntryState_704944 = 3;             /* out of lives */
            mission_ModeFlags_704D38 |= MISSION_MODE_EXIT;
        }
    }
    gameLoop_PhaseStep_704D20 = 0;
    gameLoop_PhaseTimer_704D30 = 0.0f;
    return 1;
}

/* ----- (0046B4E0) ------------------------------------------------------- */
int __cdecl gameLoop_FadeMusicOnDeath_46B4E0(int modeCode, float dt)
{
    (void)modeCode;
    (void)dt;
    if ( mission_PauseFlag_704D28 == MISSION_PAUSE_RESPAWN )
    {
        songMgr_FadeOutAndReset_489961(0.75f);
        ++gameLoop_PhaseStep_704D20;
    }
    return 1;
}

/* ----- (0046B519) ------------------------------------------------------- */
int __cdecl gameLoop_EnterCutsceneView_46B519(int modeCode, float dt)
{
    uint16_t screenWidth;
    int16_t borderBottomRow;
    int barHeight;

    (void)modeCode;
    (void)dt;
    if ( mission_PauseFlag_704D28 != MISSION_PAUSE_CUTSCENE && mission_PauseFlag_704D28 )
        return 0;
    if ( !camera_CutsceneCameraName_64AF08 )
        _assert(CUT_SCENE_CAMERA_NAME_NEQ_NULL_5F8804, GAME_LOOP_C_5F87D4, 1363);
    if ( camera_CutsceneCameraName_64AF08 != camera_CableCamName_5F7834 )
    {
        /* l3d_object.spawnPosition (+0x10), no NULL check on the lookup. */
        l3d_AltCameraPos_704060 = *(math_vec3 *)((char *)l3d_FindBoxByName_4CBA48(camera_CutsceneCameraName_64AF08) + 16);
        l3d_VisibilityFlags_704D24 |= 8u;               /* cull from l3d_AltCameraPos_704060 */
        l3d_CullForActiveCamera_4CBB8E();
    }
    camera_SetupFromControlPoint_463D33(0, camera_CutsceneCameraName_64AF08);
    world_SetLODVisThreshold_4D8A7F(1.4117647f);          /* 480/340 */
    viewport_States_705000[0].viewCamera.fov = 46.041668f; /* 65 * 340/480 */
    viewport_States_705000[0].viewCamera.viewportHeight = 340 * app_GetYResolution_46CA85() / 480;
    barHeight = (app_GetYResolution_46CA85() - viewport_States_705000[0].viewCamera.viewportHeight) / 2;
    borderBottomRow = (int16_t)(app_GetYResolution_46CA85() - 1 - barHeight);
    screenWidth = app_GetXResolution_46CA7A();
    /* ecx = 0 is the unused __fastcall argument; edx = 0 (left x). */
    hal_SetBorderClearGeometry_56E2C0(0, 0, (uint16_t)barHeight, (uint16_t)screenWidth, (uint16_t)borderBottomRow, 0, 0, 0);
    subtitles_SetPosition_48BC6E(0, -4);
    l3d_VisibilityFlags_704D24 |= 0x104u;
    score_FadeAlpha_704CC0 = 0.0f;
    mission_PauseFlag_704D28 = MISSION_PAUSE_CUTSCENE;
    gameLoop_PhaseStep_704D20 = 0;
    gameLoop_PhaseTimer_704D30 = 0.0f;
    game_MissionSettleFrames_704CE0 = 3;
    tileCache_OnViewSwitch_4CF99C();
    object_UncacheModel_4712D5(0);
    trails_FlushSpawnedFx_41E640(0);
    return 1;
}

/* ----- (0046B6B3) ------------------------------------------------------- */
int __cdecl gameLoop_ResolveCutsceneEnd_46B6B3(int modeCode, float dt)
{
    (void)modeCode;
    (void)dt;
    if ( ((world_CraftSlots_704D40[0].cv.stateFlags & 8) != 0
       || (world_CraftSlots_704D40[0].cv.stateFlags & 0x10) != 0
       || (world_CraftSlots_704D40[0].cv.stateFlags & 0x20) != 0)
      && (--game_PlayerLives_704940[gameLoop_DeadPlayerSlot_704D34],
          !game_PlayerLives_704940[gameLoop_DeadPlayerSlot_704D34]) )
    {
        /* Dying craft: the condition spent a life; none left -> menu state 3
         * + exit. Lives left fall through. */
        game_MenuEntryState_704944 = 3;
        mission_ModeFlags_704D38 |= MISSION_MODE_EXIT;
        return 1;
    }
    else if ( (mission_ModeFlags_704D38 & MISSION_MODE_FAILED) != 0
           || (mission_ModeFlags_704D38 & MISSION_MODE_COMPLETE) != 0 )
    {
        /* Mission ended during the cutscene: failed -> state 4, else complete -> state 3. */
        mission_PauseFlag_704D28 = ((mission_ModeFlags_704D38 & MISSION_MODE_FAILED) != 0) + 3;
        mission_ModeFlags_704D38 &= ~0x0Cu;
        gameLoop_PhaseStep_704D20 = 0;
        gameLoop_PhaseTimer_704D30 = 0.0f;
        return 1;
    }
    else
    {
        l3d_VisibilityFlags_704D24 &= ~8u;              /* drop the alternate cull origin */
        weapons2_SoftResetSecondaryWeapons_421821();
        trails_FlushSpawnedFx_41E640(0);
        craft_PlaceAtSpawnPoint_40E765(&world_CraftSlots_704D40[0].cv, &world_CraftSlots_704D40[0].cv.pose.position);
        camera_RestartCameras_46444D(0);
        world_SetLODVisThreshold_4D8A7F(1.0f);
        viewport_States_705000[0].viewCamera.viewportHeight = app_GetYResolution_46CA85();
        viewport_States_705000[0].viewCamera.fov = 65.0f;
        hal_ResetBorderClear_56E320();
        subtitles_SetPosition_48BC6E(game_PlayerCraftKind_704221 != 4 ? 0x24 : 0, -10);
        l3d_VisibilityFlags_704D24 &= ~0x104u;
        mission_PauseFlag_704D28 = MISSION_PAUSE_NONE;
        gameLoop_PhaseStep_704D20 = 0;
        gameLoop_PhaseTimer_704D30 = 0.0f;
        game_MissionSettleFrames_704CE0 = 3;
        tileCache_OnViewSwitch_4CF99C();
        object_UncacheModel_4712D5(0);
        if ( (world_CraftSlots_704D40[0].cv.stateFlags & 8) != 0
          || (world_CraftSlots_704D40[0].cv.stateFlags & 0x10) != 0
          || (world_CraftSlots_704D40[0].cv.stateFlags & 0x20) != 0
          || (world_CraftSlots_704D40[0].cv.stateFlags & 0x40) != 0 )
        {
            /* Craft still dying: respawn sequence at step 1; clear the pending
             * death event. */
            weapons2_BackupSecondaryAmmo_421865();
            mission_PauseFlag_704D28 = MISSION_PAUSE_RESPAWN;
            gameLoop_PhaseStep_704D20 = 1;
            gameLoop_PhaseTimer_704D30 = 0.0f;
            mission_ModeFlags_704D38 &= ~(uint32_t)MISSION_MODE_PLAYER_DIED;
        }
        return 1;
    }
}

/* ----- (0046B8EE) ------------------------------------------------------- */
void __cdecl gameLoop_SpawnPlayerCraft_46B8EE(int *craftIndices)
{
    uint16_t cockpitMsgId;
    const char *craftDir;
    float initData[8];
    char path[80];
    int viewport;
    struct viewport_controller_state *slot;

    gameLoop_WorldCenter_705460.x = (world_hmap_703FA0.worldMaxX - world_hmap_703FA0.worldOriginX) / 2.0f
                                  + world_hmap_703FA0.worldOriginX;
    gameLoop_WorldCenter_705460.y = 0.0f;
    gameLoop_WorldCenter_705460.z = (world_hmap_703FA0.worldMaxZ - world_hmap_703FA0.worldOriginZ) / 2.0f
                                  + world_hmap_703FA0.worldOriginZ;
    for ( viewport = 0; viewport < 1; ++viewport )
    {
        slot = &world_CraftSlots_704D40[viewport];
        if ( slot->deviceActive )
        {
            slot->cv.selectedCraftIdx = craftIndices[viewport];
            if ( camera_SpawnAtstCheatCraft_462421(viewport) )
                return;                                 /* cheat craft: skip the craft, the cockpit and the other viewports */
            if ( !object_HasModel_4705EB(craftNames_5F8670[slot->cv.selectedCraftIdx]) )
            {
                if ( slot->cv.selectedCraftIdx == CRAFT_TIE )
                    craftDir = IMP_STUFF_5F8830;
                else
                    craftDir = PL_CRAFTS_5F8824;
                sprintf(path, "%s/%s", craftDir, craftNames_5F8670[slot->cv.selectedCraftIdx]);
                if ( slot->cv.selectedCraftIdx == CRAFT_VWING && (game_CheatFlags_704248[0] & CHEATF_SECRET_CRAFT) != 0 )
                    strcpy(path, PL_CRAFTS_RMOBIL_PATH_5F8844);
                if ( slot->cv.selectedCraftIdx == CRAFT_KOELSCH )
                    sprintf(path, "%s", craftNames_5F8670[slot->cv.selectedCraftIdx]);
                /* sbb/and/add: lodFlags 0x8001 for craft 8, 1 otherwise (16-bit). */
                object_LoadModel_46FA6C(
                  path,
                  slot->cv.selectedCraftIdx != CRAFT_KOELSCH ? 0 : (float *)(intptr_t)addCraft_KoelschResource_704258,
                  (uint16_t)(slot->cv.selectedCraftIdx != CRAFT_KOELSCH ? 1 : 0x8001),
                  0x10000);
            }
            initData[0] = (float)viewport;              /* MSG_EVENT_INIT payload: only [0] is written */
            message_NewObject_46DB96(craftCallbacks_5F8698[slot->cv.selectedCraftIdx], initData, MSG_OMEM_SKIP, 0x64u);
            if ( !object_HasModel_4705EB(cockpit_PerCraftAssetKey_5E8D48[slot->cv.selectedCraftIdx]) )
            {
                sprintf(path, "pl_crafts/%s", cockpit_PerCraftAssetKey_5E8D48[slot->cv.selectedCraftIdx]);
                if ( slot->cv.selectedCraftIdx == CRAFT_KOELSCH )
                    sprintf(path, "%s", cockpit_PerCraftAssetKey_5E8D48[slot->cv.selectedCraftIdx]);
                object_LoadModel_46FA6C(path, 0, 1, 0x10000);
            }
            cockpitMsgId = message_NewObject_46DB96(cockpit_HandleMessage_40D762, initData, MSG_OMEM_SKIP, 0x64u);
            slot->cv.cockpitMsgId = cockpitMsgId;
        }
    }
}
