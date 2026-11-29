/**
 * @file cutscene_player.c
 * @brief The cutscene player: the Corellia medal-ceremony entry and the
 *        per-frame playback loop that drives every other cutscene_ function.
 *
 * Original source file: cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

void __cdecl cutscene_PlaySpecial_4296A0(uint8_t *levelMedalRanks, uint8_t controllerIndex)
{
    unsigned char i;
    char allRank1 = 1, allRank2 = 1, allRank3 = 1;

    for (i = 0; i <= 0xF; ++i) {
        if (levelMedalRanks[i] < 3) allRank3 = 0;
        if (levelMedalRanks[i] < 2) allRank2 = 0;
        if (!levelMedalRanks[i]) allRank1 = 0;
    }

    cutscene_DifficultyTier_647620 = (allRank1 != 0);
    if (allRank2) cutscene_DifficultyTier_647620 = 2;
    if (allRank3) cutscene_DifficultyTier_647620 = 3;

    cutscene_Play_429778(3u, CUTSCENE_SPECIAL, controllerIndex);
}

void __cdecl cutscene_Play_429778(uint16_t levelIndex, uint8_t cutsceneTypeId, uint8_t controllerIndex)
{
    uint8_t savedSpeechVolume, savedSfxVolume, savedMusicVolume;
    uint8_t savedOptionBit0;
    struct hal_scene_view sceneView;
    struct cutscene_data *data;
    float t;
    float fadeGain = 1.0f;
    char activeShot = 0;
    int j;

    if (!cutscene_HasScript_42A0B2((uint8_t)levelIndex, cutsceneTypeId)) {
        return;
    }

    savedSpeechVolume = game_Volumes_704250[GAME_VOLUME_MUSIC];
    savedSfxVolume = game_Volumes_704250[GAME_VOLUME_SFX];
    savedMusicVolume = game_Volumes_704250[GAME_VOLUME_SPEECH];
    savedOptionBit0 = (uint8_t)(game_Options_704240 & 1);

    if (cutsceneTypeId == CUTSCENE_SPECIAL || (game_Options_704240 & 0x20) != 0) {
        game_Volumes_704250[GAME_VOLUME_MUSIC] = 127;
        game_Volumes_704250[GAME_VOLUME_SFX] = 127;
        game_Volumes_704250[GAME_VOLUME_SPEECH] = 127;
        if (game_ExpansionPak_704253) {
            game_Options_704240 |= 1u;
        }
        game_InitAudio_43BD11();
    }

    game_levelId_704264 = levelIndex;
    game_LevelState_704220.currentLevel = (uint8_t)levelIndex;
    game_DifficultyIndex_705508 = 0;
    cutscene_TimeLockFlag_647628 = 0;
    cutscene_PlaybackTime_647634 = 0.0f;
    cutscene_RemapAltCounter_646828 = 0;
    render_FrameCounter_704FE4 = 0;
    cutscene_RenderFreezeFrames_6474B8 = 3;
    game_CutsceneActive_7041CF = 1;
    l3d_CutsceneExtrpFlag_704200 = (cutsceneTypeId == CUTSCENE_EXTRP);
    game_CorelliaMedalCutscene_70426C[0] = (cutsceneTypeId == CUTSCENE_SPECIAL && levelIndex == 3);
    cutscene_AutoSkipFlag_64762C = 0;
    cutscene_RemapHiToDstFlag_6475C8 = 0;
    cutscene_YWingOverlayEnabled_647754 = 0;
    cutscene_DoubleSceneRoot_646820 = 0;
    game_ElapsedSeconds_704268 = 0.0f;

    cutscene_StartupSession_42DBF1(&sceneView, (uint8_t)levelIndex);
    cutscene_InitLevel_42A465((uint8_t)levelIndex);
    cutscene_LoadYWingOverlay_42F033((uint8_t)levelIndex, cutsceneTypeId);
    data = cutscene_LoadData_42A133((uint8_t)levelIndex, cutsceneTypeId);
    cutscene_Data_6475C0 = data;
    cutscene_InitWingRotators_42E6A9();
    cutscene_ClearFxEvents_42FF1A();
    cutscene_FrameIndex_64624C = 0;
    t = 0.0f;

    /* Initial active shot: the first of the 6 camera shots whose position-X
     * channel index is non-zero (0x42AC08 reads [data + shot*32 + 0x1318]).
     * Leading shot slots are empty; cutscene_TickTimeline_42CA35 only changes
     * the shot on an explicit SWITCH_SHOT entry, so a cutscene without one
     * (e.g. the LEC-logo intro) plays entirely on this shot. */
    for (activeShot = 0;
         activeShot < 6 && !data->cameraShots[(uint8_t)activeShot].chPosX;
         ++activeShot) {
    }

    sceneView.sceneRoot = NULL;
    for (j = 0; j < 4; ++j) {
        cutscene_SceneListHeads_646798[j] = NULL;
    }

    cutscene_viewPos_647624 = cutscene_ResolveCameraSpline_42ABE1(&sceneView, data, (uint8_t)activeShot, &cutscene_CameraState_647658.matrix, 0.0f);
    cutscene_StartCraftAmbientSounds_42DE1F(data, &cutscene_CameraState_647658.matrix);

    for (;;) {
        float dt = cutscene_GetFrameDt_431C20();
        float fadeVolume;
        float tempoT;
        int skipRequested;
        float fadeRatePerSec;

        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        cutscene_PlaybackTime_647634 += dt;
        game_ElapsedSeconds_704268 += dt;

        if (cutscene_TickFadeOut_432B57(cutscene_TopLayerPool_64623C, &sceneView, dt)) {
            break;
        }

        fadeVolume = cutscene_GetFadeVolumeFactor_432C0A();
        if (fadeVolume != 1.0f) {
            speech_SetVolumeScale_48B312(fadeVolume);
        }

        tempoT = t + dt * fadeGain / data->tempoScale;
        t = (tempoT >= 0.99994999f) ? 0.99994999f : tempoT;
        cutscene_FrameIndex_64624C = (uint32_t)(int32_t)(t * data->durationFraction * data->tempoScale);

        /* Skip request: the binary computes several candidate values (SPECIAL
         * level-19 seen check / demo mode / auto / not seen) into the same
         * byte and overwrites each with the next; only the final live
         * skip-button poll reaches the reads below. */
        skipRequested = (input_GetButtonsPressed_43E4BE(controllerIndex) & 0xD001) != 0;

        if (game_CorelliaMedalCutscene_70426C[0]) {
            if (cutscene_DifficultyTier_647620 == 1) {
                if ((int)cutscene_FrameIndex_64624C > 545) cutscene_AutoSkipFlag_64762C = 1;
            } else if (cutscene_DifficultyTier_647620 == 2) {
                if ((int)cutscene_FrameIndex_64624C > 1150) cutscene_AutoSkipFlag_64762C = 1;
            } else if (cutscene_DifficultyTier_647620 == 0) {
                if ((int)cutscene_FrameIndex_64624C > 545) cutscene_AutoSkipFlag_64762C = 1;
            }
        }

        if (((game_Options_704240 & 0x400) != 0 || (game_Options_704240 & 0x20) != 0) && skipRequested) {
            game_Options_704240 |= 0x800u;
        }

        if ((cutscene_FrameIndex_64624C >= data->totalFrames - 10 || skipRequested || cutscene_AutoSkipFlag_64762C)
            && !cutscene_IsFadingOut_432B46()) {
            fadeRatePerSec = (game_CorelliaMedalCutscene_70426C[0] != 0) ? 6.0f : 16.0f;
            cutscene_BeginFadeOut_43267A(cutscene_TopLayerPool_64623C, &sceneView, fadeRatePerSec);
            snd_SendCommand_5933DA(0, (game_CorelliaMedalCutscene_70426C[0] != 0) ? 1350 : 300, 0xFDu);
            snd_SendCommand_5933DA(0, 0x12Cu, 0xFEu);
        }

        glide_sub_573D40();
        /* 4th argument: the current normalised progress t (the binary pushes
         * the float bits). Wing-rotator entries capture it as the animation's
         * start progress. */
        activeShot = cutscene_TickTimeline_42CA35(data, cutscene_FrameIndex_64624C, activeShot, t, 0);
        cutscene_viewPos_647624 = cutscene_ResolveCameraSpline_42ABE1(&sceneView, data, (uint8_t)activeShot, &cutscene_CameraState_647658.matrix, t);
        cutscene_BeginSceneFrame_42A728(&sceneView, &cutscene_CameraState_647658.matrix);
        cutscene_TickObjectsAndShadows_42BCF4((struct hal_scene_view *)&sceneView, data, t, dt);
        cutscene_TickWingRotators_42E915(t);
        cutscene_TickFxEvents_42FF98(&sceneView, dt);
        cutscene_TickEmitterPositions_43110F(data);

        {
            float tickArg = dt;
            message_PingTarget_46D80A(message_GroupIds_7071A0[6], MSG_EVENT_TICK, &tickArg);
            message_PingTarget_46D80A(message_GroupIds_7071A0[8], MSG_EVENT_TICK, &tickArg);
            message_PingTarget_46D80A(message_GroupIds_7071A0[10], MSG_EVENT_TICK, &tickArg);
            message_PingTarget_46D80A(message_GroupIds_7071A0[3], MSG_EVENT_TICK, &tickArg);
            message_PingTarget_46D80A(message_GroupIds_7071A0[4], MSG_EVENT_TICK, &tickArg);
            message_PingTarget_46D80A(message_GroupIds_7071A0[7], MSG_EVENT_TICK, &tickArg);
            message_PingTarget_46D80A(message_GroupIds_7071A0[27], MSG_EVENT_TICK, &tickArg);
        }

        worldWater_StepWaterAnim_4D92A3(dt);
        texAnim_Update_48C52A(dt);
        worldWater_StepAnimatedTextures_4D9B71(dt);

        if (cutsceneTypeId == CUTSCENE_SPECIAL) {
            if (levelIndex == 3) {
                cutscene_TickCorelliaMedalCutscene_4318A5(cutscene_FrameIndex_64624C);
            } else if (levelIndex == 19) {
                fadeGain = cutscene_TickLecLogoBackdrops_43154A(cutscene_FrameIndex_64624C);
            }
        }

        l3d_CullObjectsForView_4CBBCC(cutscene_viewPos_647624);
        cutscene_TickSceneNodes_42A891(&sceneView);
        speech_TickHook_48B717(dt);
        subtitles_Tick_48BE89(dt);
        cutscene_TickAudioListener_42E358(data, (math_vec3 *)&cutscene_CameraState_647658.matrix, dt);
        hal_BeginFrame_56A210();
        cutscene_RenderFrame_42A96D(&sceneView, (uint8_t)levelIndex);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
        game_PollScreenshotKey_475037();
    }

    hal_WaitForIdle_56E7C0();
    cutscene_EndFadeOut_432BDD(cutscene_TopLayerPool_64623C);
    audio_WaitAndFree_45D440();
    cutscene_TeardownExtras_42A460();
    cutscene_ShutdownLevel_42A719();
    cutscene_ShutdownSession_42DDF2();

    if (cutsceneTypeId == CUTSCENE_SPECIAL || (game_Options_704240 & 0x20) != 0) {
        game_Volumes_704250[GAME_VOLUME_MUSIC] = savedSpeechVolume;
        game_Volumes_704250[GAME_VOLUME_SFX] = savedSfxVolume;
        game_Volumes_704250[GAME_VOLUME_SPEECH] = savedMusicVolume;
        game_InitAudio_43BD11();
        game_Options_704240 &= ~1u;
        if (savedOptionBit0) {
            game_Options_704240 |= 1u;
        }
    }

    game_CutsceneActive_7041CF = 0;
    l3d_CutsceneExtrpFlag_704200 = 0;
    game_CorelliaMedalCutscene_70426C[0] = 0;
    if (cutsceneTypeId == CUTSCENE_SPECIAL && levelIndex == 19) {
        game_MarkCutsceneSeen_43BCAA(0);
    }
    if ((game_Options_704240 & 0x20) == 0 && cutsceneTypeId != CUTSCENE_SPECIAL) {
        game_MarkCutsceneSeen_43BCAA((uint8_t)((cutsceneTypeId != CUTSCENE_INTRO ? 22 : 6) + levelIndex));
    }
    game_SessionEndHook_48886A();
}
