/**
 * @file game_level3.c
 * @brief Level 3 (Corellia) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 3 of the level
 * table aiSys_LevelFunctions_5E8738) plus the condition and timer
 * callbacks registered from game_Level3_Initialize_4E0270: the Madine
 * contact/rescue sequence, the government-building and Han/Chewie arrival
 * cutscenes, the Capital Tower evacuation and the building damage
 * objectives. The Tick resolves failure (flags 4/18/21) and completion
 * (counter 22).
 *
 * Original source: the Level3 object file of the game module (its source file name is not known).
 */

#include "game/game_level3.h"
#include "internal/game_level3_internal.h"


/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level3_Initialize_4E0270(void)
{
    game_Level3_FailLatch_653A8C = 0;
    game_Level3_LossTotal_653A90 = 0;
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level3_ArmStartShuttle_4E09C9, 0, 0, 0x19u, 2);
    mission_RegisterCondition_40B526(game_Level3_CueProtonUpgrade_4E0A66, 0x1Au, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level3_CueUseTowCables_4E0A91, 0x1Cu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level3_SetFlag17_4E09B8, 0, 0, 0x12u, 2);
    mission_RegisterCondition_40B526(game_Level3_CueCityUnderAttack_4E0734, 0, 0, 5u, 1);
    mission_RegisterCondition_40B526(game_Level3_ArmGvtBuildingCutscene_4E05B3, 0, 0, 0x1Du, 6);
    mission_RegisterCondition_40B526(game_Level3_OnFormUp_4E066F, 0, 0, 3u, 1);
    mission_RegisterCondition_40B526(game_Level3_CueProbeDroids_4E06FD, 0, 0, 4u, 1);
    mission_RegisterCondition_40B526(game_Level3_CueTechCenter_4E0720, 0, 0, 0xAu, 1);
    mission_RegisterCondition_40B526(game_Level3_ArmHanArrival_4E0839, 0, 0, 0xEu, 4);
    mission_RegisterCondition_40B526(game_Level3_CueEvacuateTower_4E0980, 0x11u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level3_ArmMadineRescue_4E0757, 0, 0, 0x13u, 8);
    mission_RegisterCondition_40B526(game_Level3_OnMadineEvacDispatch_4E0A3A, 0, 0, 0x15u, 2);
    mission_RegisterCondition_40B526(game_Level3_DestroyGvtBuilding_4E0AB4, 0x24u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level3_DestroyTechCenter_4E0ACB, 0x25u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level3_DestroyGvtBuilding2_4E0AE2, 0x26u, 1, 0, 0);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 1);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 2);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 3);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 4);
    mission_RegisterCondition_40B526(game_Level3_ClearFlag111_4E0AF9, 0, 0, 0x6Fu, 3);
    return 0;
}

int __cdecl game_Level3_Restart_4E042D(void)
{
    return 0;
}

int __cdecl game_Level3_Finalize_4E0434(void)
{
    int counter27;

    counter27 = mission_GetCounter_40B390(27);
    game_Level3_LossTotal_653A90 = mission_GetCounter_40B390(28) + counter27;
    mission_SetFriendlySaves_40B4FC(100 - game_Level3_LossTotal_653A90);
    return 0;
}

int __cdecl game_Level3_Tick_4E046F(float dt)
{
    (void)dt;
    if (mission_GetGameSystemFlag_40B312(4) >= 1 && !game_Level3_FailLatch_653A8C)
    {
        game_Level3_FailLatch_653A8C = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_DamageBox_40B94E(HAN_SOLO_STATIONARY_6092D4, 99999);
        mission_DamageBox_40B94E(RIEEKAN_SHUTTLE_STATIONARY_6092E8, 99999);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GENERAL_RIEEKAN_320, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331, 0.5f);
    }
    if (mission_GetGameSystemFlag_40B312(18) >= 1 && !game_Level3_FailLatch_653A8C)
    {
        game_Level3_FailLatch_653A8C = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THEY_DESTROYED_THE_BUILDING_567, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_CM14I25_6, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MISSION_IS_A_93, 0.5f);
    }
    if (mission_GetCounter_40B390(22) >= 1)
    {
        mission_SetSecondaryFlagBit_40B426(2);
        mission_SetSecondaryFlagBit_40B426(3);
        mission_SetSecondaryFlagBit_40B426(4);
        mission_SignalMissionComplete_40B4CC();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7, 0.0f);
    }
    if (mission_GetGameSystemFlag_40B312(21) >= 1 && !game_Level3_FailLatch_653A8C)
    {
        game_Level3_FailLatch_653A8C = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_JUST_LOST_CONTACT_WITH_THE_86, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MISSION_IS_A_93, 0.5f);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Government-building cutscene.                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level3_ArmGvtBuildingCutscene_4E05B3(void)
{
    mission_RegisterTimer_40B557(game_Level3_OnGvtBuildingHit_4E05CA, 3.0f);
}

void __cdecl game_Level3_OnGvtBuildingHit_4E05CA(void)
{
    mission_AddCounter_40B360(1, 6);
    mission_SetGameSystemFlag_40B2A3(6, 1);
    mission_SetGameSystemFlag_40B2A3(39, 1);
    mission_SetCutsceneCamera_40B57A(CAMERA_GVT_BLDG_609304);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_REPEAT_UNDER_ATTACK_GET_BACK_HERE_90, 0.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_YOU_HEARD_HIM_FULL_THROTTLE_BACK_565, 0.0f);
    mission_AddCounter_40B360(13, 1);
    mission_RegisterTimer_40B557(game_Level3_ClearCutsceneFlag6_4E065E, 2.0f);
    mission_SetSecondaryFlagBit_40B426(1);
    mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
    mission_SetGameSystemFlag_40B2A3(110, 1);
}

void __cdecl game_Level3_ClearCutsceneFlag6_4E065E(void)
{
    mission_SetGameSystemFlag_40B2A3(6, 0);
}

/* ------------------------------------------------------------------ */
/*  Madine contact / rescue sequence.                                  */
/* ------------------------------------------------------------------ */

void __cdecl game_Level3_OnFormUp_4E066F(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_FORM_UP_257, 0.0f);
    mission_RegisterTimer_40B557(game_Level3_MadineContactDialogue_4E06A1, 6.0f);
    mission_SetGameSystemFlag_40B2A3(33, 1);
}

void __cdecl game_Level3_MadineContactDialogue_4E06A1(void)
{
    mission_SetClearPrimaryFlagBit_40B3CE(0, 1);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_PICKING_UP_SOMETHING_STRANGE_ON_653, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.2f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INCREASE_SPEED_FULL_THROTTLE_259, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RIGHT_WITH_YOU_BOSS_495, 0.0f);
    mission_AddCounter_40B360(12, 1);
}

void __cdecl game_Level3_CueProbeDroids_4E06FD(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_IMPERIAL_PROBE_DROIDS_DEAD_AHEAD_629, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_OUR_DEFECTOR_MUST_BE_HOTTER_THAN_564, 0.0f);
}

void __cdecl game_Level3_CueTechCenter_4E0720(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_S_THE_TECH_CENTER_CRIX_563, 0.0f);
}

void __cdecl game_Level3_CueCityUnderAttack_4E0734(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THEY_RE_ATTACKING_THE_CITY_316, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_GROUP_THOSE_BOMBERS_ARE_91, 2.5f);
}

void __cdecl game_Level3_ArmMadineRescue_4E0757(void)
{
    mission_RegisterTimer_40B557(game_Level3_MadineRescueDialogue_4E076E, 3.0f);
}

void __cdecl game_Level3_MadineRescueDialogue_4E076E(void)
{
    mission_RegisterTimer_40B557(game_Level3_MadineCutscene_4E07BE, 5.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_CAN_YOU_HEAR_ME_ROGUE_SQUADRON_4, 0.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_AFFIRMATIVE_LUKE_I_VE_GOT_MY_566, 0.5f);
    mission_SetClearPrimaryFlagBit_40B3CE(0, 3);
    mission_SetGameSystemFlag_40B2A3(40, 1);
}

void __cdecl game_Level3_MadineCutscene_4E07BE(void)
{
    mission_SetCutsceneCamera_40B57A(AMERA_CM_1_609314);
    mission_AddCounter_40B360(15, 1);
    mission_SetGameSystemFlag_40B2A3(8, 1);
    mission_RegisterTimer_40B557(game_Level3_MadineCutsceneEnd_4E081C, 8.0f);
    mission_SetGameSystemFlag_40B2A3(110, 0);
    mission_SetGameSystemFlag_40B2A3(111, 1);
    mission_QueueEventSong_40BBAA(3u);
}

void __cdecl game_Level3_MadineCutsceneEnd_4E081C(void)
{
    mission_SetGameSystemFlag_40B2A3(9, 1);
    mission_SetGameSystemFlag_40B2A3(8, 0);
}

/* ------------------------------------------------------------------ */
/*  Han/Chewie arrival cutscene.                                       */
/* ------------------------------------------------------------------ */

void __cdecl game_Level3_ArmHanArrival_4E0839(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_MORE_BOMBERS_HEADED_THIS_WAY_92, 0.0f);
    mission_AddCounter_40B360(17, 1);
    mission_RegisterTimer_40B557(game_Level3_HanChewieArrivalCutscene_4E0868, 5.0f);
}

void __cdecl game_Level3_HanChewieArrivalCutscene_4E0868(void)
{
    mission_SetGameSystemFlag_40B2A3(11, 1);
    mission_SetGameSystemFlag_40B2A3(12, 1);
    mission_SetCutsceneCamera_40B57A(CAMERA_SOLO_NEW_609320);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_VE_GOT_A_PROBLEM_HERE_488, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_486, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HOLD_ON_WEDGE_342, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_YEE_HA_141, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RAOWR_1, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HAN_CHEWIE_WHA_WHAT_ARE_YOU_DOING_317, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HOW_YA_DOIN_KID_THOUGHT_I_MIGHT_142, 0.0f);
    mission_RegisterTimer_40B557(game_Level3_SetFlag16_4E096F, 15.0f);
    mission_RegisterTimer_40B557(game_Level3_SetFlag31_4E095E, 16.0f);
    mission_RegisterTimer_40B557(game_Level3_CueWalkerAtTower_4E0A7D, 20.0f);
    mission_SetGameSystemFlag_40B2A3(111, 0);
    mission_RegisterTimer_40B557(game_Level3_QueueArrivalSong_4E094F, 6.0f);
}

void __cdecl game_Level3_QueueArrivalSong_4E094F(void)
{
    mission_QueueEventSong_40BBAA(5u);
}

void __cdecl game_Level3_SetFlag31_4E095E(void)
{
    mission_SetGameSystemFlag_40B2A3(31, 1);
}

void __cdecl game_Level3_SetFlag16_4E096F(void)
{
    mission_SetGameSystemFlag_40B2A3(16, 1);
}

/* ------------------------------------------------------------------ */
/*  Capital Tower evacuation / start shuttle.                          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level3_CueEvacuateTower_4E0980(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROMF_3, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROMF_2, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_CHEWIE_SAYS_WE_SHOULD_START_143, 0.0f);
    mission_AddCounter_40B360(20, 1);
}

void __cdecl game_Level3_SetFlag17_4E09B8(void)
{
    mission_SetGameSystemFlag_40B2A3(17, 1);
}

void __cdecl game_Level3_ArmStartShuttle_4E09C9(void)
{
    mission_RegisterTimer_40B557(game_Level3_OnStartShuttle_4E09E0, 3.0f);
}

void __cdecl game_Level3_OnStartShuttle_4E09E0(void)
{
    mission_SetGameSystemFlag_40B2A3(19, 1);
    mission_SetGameSystemFlag_40B2A3(20, 1);
    mission_AddCounter_40B360(23, 1);
    mission_SetCutsceneCamera_40B57A(CAMERA_HL_SHUTTLE_609330);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUES_I_VE_GOT_TROUBLE_OVER_HERE_5, 0.0f);
    mission_AddCounter_40B360(6, 1);
    mission_SetGameSystemFlag_40B2A3(111, 1);
}

void __cdecl game_Level3_OnMadineEvacDispatch_4E0A3A(void)
{
    mission_AddCounter_40B360(24, 1);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_COMMANDER_SKYWALKER_WE_ARE_670, 0.0f);
    mission_SetClearPrimaryFlagBit_40B3CE(0, 4);
}

/* ------------------------------------------------------------------ */
/*  Bonus cues / objectives / misc flag.                               */
/* ------------------------------------------------------------------ */

void __cdecl game_Level3_CueProtonUpgrade_4E0A66(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SIR_WE_VE_FOUND_SOME_ADVANCED_755, 2.0f);
}

void __cdecl game_Level3_CueWalkerAtTower_4E0A7D(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_SPOTTED_AN_IMPERIAL_WALKER_671, 0.0f);
}

void __cdecl game_Level3_CueUseTowCables_4E0A91(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_USE_YOUR_HARPOONS_AND_TOW_CABLES_294, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GO_FOR_THE_LEGS_295, 0.0f);
}

void __cdecl game_Level3_DestroyGvtBuilding_4E0AB4(void)
{
    mission_DamageBox_40B94E(GVT_BLDG_MAIN_609344, 15000);
}

void __cdecl game_Level3_DestroyTechCenter_4E0ACB(void)
{
    mission_DamageBox_40B94E(TECH_CENTER_MAIN_609354, 13000);
}

void __cdecl game_Level3_DestroyGvtBuilding2_4E0AE2(void)
{
    mission_DamageBox_40B94E(GVT_BLDG_MAIN_609368, 15000);
}

void __cdecl game_Level3_ClearFlag111_4E0AF9(void)
{
    mission_SetGameSystemFlag_40B2A3(111, 0);
}
