/**
 * @file selectCraft_data.c
 * @brief Module data + state globals for the selectCraft hangar screen.
 *
 * Constant tables (.rdata) and mutable runtime state (.bss/.data) are
 * transcribed 1:1 from the original selectCraft module.
 * Storage / linkage matches the original binary (module-local globals).
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include "internal/selectCraft_internal.h"

/* ------------------------------------------------------------------ */
/*  Empty strings used as level-background names [16] / [18].          */
/* ------------------------------------------------------------------ */
char unk_6486CC = 0;
char unk_6486D0 = 0;

/* Empty "ADVANCED " prefix of the secondary-weapon label. */
char selectCraft_EmptyLabelPrefix_6486D4[4];

/* ------------------------------------------------------------------ */
/*  Module-local scratch globals shared across the selectCraft TUs.    */
/*  The binary names these bare (decompiler global slots): alpha holds   */
/*  the current fade/blend factor, deltaTime the frame delta seconds.  */
/*  Declared extern in selectCraft_internal.h; defined once here.      */
/* ------------------------------------------------------------------ */
float alpha;       /* 0x64820C */
float deltaTime;   /* 0x64830C */

/* ------------------------------------------------------------------ */
/*  Constant tables.                                                   */
/* ------------------------------------------------------------------ */
math_vec3 selectCraft_AabbCornerSigns_5F1220[8] =
{
    { -1.0f, -1.0f, -1.0f },
    {  1.0f,  1.0f, -1.0f },
    {  1.0f, -1.0f, -1.0f },
    { -1.0f,  1.0f, -1.0f },
    { -1.0f, -1.0f,  1.0f },
    {  1.0f,  1.0f,  1.0f },
    {  1.0f, -1.0f,  1.0f },
    { -1.0f,  1.0f,  1.0f }
};

unsigned __int8 selectCraft_AabbEdgeCorners_5F1280[24] =
{
    0u, 2u, 1u, 2u, 1u, 3u, 0u, 3u,
    4u, 6u, 5u, 6u, 5u, 7u, 4u, 7u,
    0u, 4u, 2u, 6u, 3u, 7u, 1u, 5u
};

/* LOD switch depth table of every hangar object instance
 * (object_instance_hdr.lodDepths points here). The object library reads up
 * to four floats from this pointer; in the binary the following words are
 * selectCraft_IntroFadeTimer_5F1A44 and selectCraft_cameraOriginDefault_5F1A48. */
float selectCraft_HangarLodDepths_5F1A40 = 100.0f;
float selectCraft_IntroFadeTimer_5F1A44 = 0.5f;
math_vec3 selectCraft_cameraOriginDefault_5F1A48 = { 1.0f, -27.0f, 1.0f };
char selectCraft_CraftIdToTextIdx_5F1A58[9] = { 0, 4, 0, 2, 1, 3, 5, 6, 8 };
/* Cursor column -> craft slot (1..8). Columns 0..6 are navigable; column 7
 * is the TIE reached through the Falcon detour. */
unsigned __int8 selectCraft_ColumnToCraft_5F1A68[8] = { 2u, 8u, 5u, 4u, 6u, 1u, 3u, 7u };
char selectCraft_ColumnToTextIdx_5F1A70[8] = { 0, 8, 3, 1, 5, 4, 2, 6 };

float selectCraft_ColumnSplineT_5F1A78[8] =
{
    0.82800001f, 0.89679998f, 0.99529999f, 0.13770001f,
    0.3001f, 0.54860002f, 0.69599998f, 0.0f
};

float selectCraft_ColumnSplineParam_5F1A98[8] =
{
    0.79680002f, 0.89719999f, 0.00060000003f,
    0.1605f, 0.3716f, 0.53189999f, 0.66509998f, 0.0f
};

float selectCraft_CraftShowcaseSpeed_5F1AB4[9] =
{
    0.0f, 0.5f, 0.30000001f, 0.30000001f, 0.5f, 0.5f, 0.25f, 0.5f, 0.15000001f
};

math_vec3 selectCraft_cameraUpDefault_5F1B00 = { 0.0f, 1.0f, 0.0f };
math_vec3 selectCraft_cameraHeadingDefault_5F1B10 = { 1.0f, 0.0f, 0.0f };

/* Music-page transition request template (song 4 on confirm). */
snd_PageTransitionRequest selectCraft_MusicPageRequest_5F1AD8 =
{
    0u, 5000u, 0, 0u, 1500u, 0, NULL, 3u, 4u, 122u, { 0, 0, 0 }, 0u, 0u, 0u, 0u, 0
};

/* Per-craft description speech line ids, 0xFFFF-terminated, enqueued by
 * queue_Create_43E9A0 when the craft's description plays. */
const uint16_t selectCraft_VoiceLinesCraft3_5F1B20[4] = { 0x75, 0x76, 0x77, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft5_5F1B28[5] = { 0x7D, 0x7E, 0x7F, 0x80, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft2_5F1B38[3] = { 0x81, 0x82, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft4_5F1B40[4] = { 0x86, 0x87, 0x88, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft1_5F1B48[3] = { 0x78, 0x79, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft6_5F1B50[4] = { 0x83, 0x84, 0x85, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft7_5F1B58[4] = { 0x7A, 0x7B, 0x7C, 0xFFFF };
const uint16_t selectCraft_VoiceLinesCraft8_5F1B60[1] = { 0xFFFF };

/* Craft slot (1..8) -> description line list; slot 0 is unused. */
const uint16_t *selectCraft_lineIds_5F1B64[9] =
{
    NULL,
    selectCraft_VoiceLinesCraft1_5F1B48,
    selectCraft_VoiceLinesCraft2_5F1B38,
    selectCraft_VoiceLinesCraft3_5F1B20,
    selectCraft_VoiceLinesCraft4_5F1B40,
    selectCraft_VoiceLinesCraft5_5F1B28,
    selectCraft_VoiceLinesCraft6_5F1B50,
    selectCraft_VoiceLinesCraft7_5F1B58,
    selectCraft_VoiceLinesCraft8_5F1B60,
};

unsigned __int8 selectCraft_SlotToHangarObj_5F1B88[8] = { 3u, 5u, 2u, 4u, 1u, 6u, 7u, 8u };
char selectCraft_CraftShadowClass_5F1B90[9] = { 0, 4, 2, 0, 3, 1, 5, 9, 8 };

math_vec3 selectCraft_ShadowScale_5F1BA0[8] =
{
    { 3.5f, 0.0f, 3.5f },
    { 6.0f, 0.0f, 5.0f },
    { 6.0f, 0.0f, 6.5f },
    { 4.5f, 0.0f, 8.0f },
    { 3.5f, 0.0f, 3.5f },
    { 16.5f, 0.0f, 14.5f },
    { 3.5f, 0.0f, 3.5f },
    { 4.8000002f, 0.0f, 6.5f }
};

hal_color_rgba selectCraft_FontColorGold_5F1C00 = { 225u, 175u, 0u, 255u };
hal_color_rgba selectCraft_FontColorGray_5F1C04 = { 215u, 216u, 215u, 255u };
/* Initial colour of every shadow record; only the alpha (0x6E) is used. */
hal_color_rgba selectCraft_PropShadowColor_5F1C08 = { 255u, 128u, 128u, 110u };

char *selectCraft_LevelBackgroud_5F1C10[19] =
{
    "+e_tatooine",
    "+e_barkesh",
    "+e_chorax",
    "+e_corellia",
    "+e_kasan",
    "+e_jade",
    "+e_con",
    "+e_kile",
    "+e_kessel",
    "+e_kessel",
    "+e_taloraan",
    "+e_research",
    "+e_chandrila",
    "+e_volcano",
    "+e_bacta",
    "+e_calamari",
    &unk_6486CC,
    "+e_dread",
    &unk_6486D0
};

/* Per-level decor side (0 = x -18, 1 = x +18) and exit camera route
 * (CamRoutes[side + 2]). Indexed by level 0..18; the last 5 bytes are
 * alignment padding up to selectCraft_DecorScale_5F1C78. */
char selectCraft_ModeDecorSide_5F1C60[24] =
{
    0, 1, 0, 1, 0, 1, 0, 1,
    0, 1, 1, 1, 0, 1, 0, 1,
    0, 1, 1, 0, 0, 0, 0, 0
};

/* Per-level decor model scale. */
float selectCraft_DecorScale_5F1C78[19] =
{
    10.0f, 5.8000002f, 7.0f, 5.0f, 6.0f,
    12.0f, 7.0f, 5.0f, 4.0f, 4.0f,
    10.0f, 6.1999998f, 5.5f, 7.5f, 7.0f,
    14.0f, 1.0f, 4.0f, 1.0f
};

char selectCraft_byte_5F1CC8[160] =
{
    '\x8E', 0, 0, 0, 5, '\x90', 0x0C, 0x0A, 0, 0,
    0, 0, 0, 0, 3, 0, 4, 0, 1, 0,
    0, 0, 0, 0, 0, 0, 0, 8, 0, 0x10,
    0, 8, 0, 0x10, 0, 0, 0, 0, 0, 0,
    '\x8E', 0, 0, 0, 5, '\x90', 0x0C, 0x0A, 0, 0,
    0, 0, 1, 0, 4, 0, 5, 0, 2, 0,
    0, 0x10, 0, 0, 0, 0x10, 0, 8, 0, 0,
    0, 8, 0, 0, 0, 0, 0, 0, 0, 0,
    '\x8E', 0, 0, 0, 5, '\x90', 0x0C, 0x0A, 0, 0,
    0, 0, 3, 0, 6, 0, 7, 0, 4, 0,
    0, 0, 0, 8, 0, 0, 0, 0x10, 0, 0x10,
    0, 0x10, 0, 0x10, 0, 8, 0, 0, 0, 0,
    '\x8E', 0, 0, 0, 5, '\x90', 0x0C, 0x0A, 0, 0,
    0, 0, 4, 0, 7, 0, 8, 0, 5, 0,
    0, 0x10, 0, 8, 0, 0x10, 0, 0x10, 0, 0,
    0, 0x10, 0, 0, 0, 8, 0, 0, 0, 0
};

/* ------------------------------------------------------------------ */
/*  Mutable runtime state (.bss / .data).                              */
/* ------------------------------------------------------------------ */
unsigned int selectCraft_KeyOnVoice_648128;
char selectCraft_NameScratch_648130[32];
float selectCraft_FalconDetourDir_648150;
float selectCraft_cameraLerpPosT_648154;
layers_pool *selectCraft_LayerPool_648158;
char selectCraft_CamRouteFromIdx_64815C;
char selectCraft_PrevCraftIdx_648160;
unsigned __int8 selectCraft_CursorCraftIdx_648164;
int selectCraft_vestigialInit_648168;
int selectCraft_vestigialInit_64816C;
char selectCraft_vestigialInit_648170;
int selectCraft_vestigialInit_648174;
int selectCraft_vestigialInit_648178;
int selectCraft_vestigialInit_64817C;
int selectCraft_vestigialInit_648180;
int selectCraft_vestigialInit_648184;
int selectCraft_vestigialInit_648188;
float selectCraft_vestigialPhaseTime_64818C;
float selectCraft_vestigialPhaseTime_648190;
float selectCraft_vestigialPhaseTime_648194;
int selectCraft_vestigialInit_648198;
int selectCraft_vestigialInit_64819C;
float selectCraft_CamPosRouteT_6481C0;
math_vec3 selectCraft_CraftStartRot_6481C8;
float selectCraft_CamPosRouteSpeed_6481D4;
unsigned __int8 selectCraft_CursorColumn_6481D8;
math_vec3 selectCraft_cameraLerpSrcPos_6481E0;
float selectCraft_CamTargetRouteSpeed_6481EC;
uint16_t selectCraft_activeCursorObjIdx_6481F0;
uint16_t selectCraft_XwingObjIdx_6481F4;
float selectCraft_VaporSpeed_6481F8;
math_vec3 selectCraft_CraftStartPos_648200;
uint16_t selectCraft_ObjectCount_648210;
char selectCraft_LabelBuffer_648218[4][48];
math_vec3 selectCraft_cameraLerpSrcTarget_6482D8;
char selectCraft_ConfirmArmed_6482E4;
uint16_t selectCraft_StarsObjIdx_6482E8[2];
float selectCraft_CamTargetRouteT_6482EC;
unsigned __int8 selectCraft_ScreenMode_6482F0;
int selectCraft_ExitResult_6482F4;
unsigned __int8 selectCraft_TieUnlocked_6482F8;
selectCraft_HangarObj *selectCraft_HangarObjs_6482FC;
char selectCraft_SavedColumn_648300;
char selectCraft_AudioListenerAdded_648304;
char selectCraft_FalconUnlocked_648308;
math_vec3 selectCraft_CameraSnapTarget_648310;
math_vec3 selectCraft_CameraEndPos_648320;
math_vec3 selectCraft_CamWatch_648330[9];
char selectCraft_LabelSelection_64839C;
math_vec3 selectCraft_CamStart_6483A0[8];
char selectCraft_VoiceSwitchPending_648400;
char selectCraft_DisplayedColumn_648404;
unsigned int selectCraft_MusicSongPage_648408;
float selectCraft_ConfirmAnimT_64840C;
float selectCraft_CraftLastShadowY_648410[8];
hal_scene_view selectCraft_Camera_648430;
font_instance *selectCraft_LabelFont_64848C;
unsigned int selectCraft_SoundPageHandle_648490;
font_instance *selectCraft_Font_648494;
uint16_t selectCraft_PilotAnimIdx_648498;
math_vec3 selectCraft_CameraRouteTarget_6484A0;
unsigned __int8 selectCraft_CamRouteToIdx_6484AC;
uint16_t selectCraft_Transport2ObjIdx_6484B0;
float selectCraft_cameraLerpTargetT_6484B4;
math_vec3 selectCraft_cameraLerpCurPos_6484B8;
float selectCraft_CameraPitch_6484C8;
float selectCraft_CameraYaw_6484CC;
float selectCraft_CameraRoll_6484D0;
uint16_t selectCraft_ScratchObjIdx_6484D4[2];
float selectCraft_CameraRouteT_6484D8;
uint16_t selectCraft_AnimObjCount_6484DC;
speech_voice_queue *selectCraft_Queue_6484E0;
math_vec3 selectCraft_CameraSnapPos_6484E8;
char selectCraft_CraftVoicePlayed_6484F7[9];
selectCraft_camRoute selectCraft_CamRoutes_648500[6];
float selectCraft_AnimPhase_6485D8;
uint16_t selectCraft_TieInterObjIdx_6485DC;
uint16_t selectCraft_KoelschObjIdx_6485E0;
uint16_t selectCraft_RoofObjIdx_6485E4;
float selectCraft_Layer2AlphaScale_6485E8;
math_vec3 selectCraft_CameraRoutePos_6485F0;
float selectCraft_CraftRestY_6485FC;
int selectCraft_Context_648600;
snd_Listener selectCraft_AudioListener_648608;
char selectCraft_SeqCraft_648690;
unsigned __int8 selectCraft_KoelschPresent_648694;
float selectCraft_SeqHoldTime_648698;
uint16_t selectCraft_DecorObjIdx_64869C;
math_vec3 selectCraft_cameraLerpCurTarget_6486A0;
uint16_t selectCraft_HangarPcObjIdx_6486AC[2];
char selectCraft_CameraSeqState_6486B0;
math_vec3 selectCraft_AudioListenerPos_6486B8;
l3d_LevelData *selectCraft_HangarLevel_6486C4;
unsigned __int8 selectCraft_LabelBufferSlot_6486C8;

/* ------------------------------------------------------------------ */
/*  Compile-time struct-size verification against the binary.          */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof(selectCraft_HangarObj)        == 608, "selectCraft_HangarObj must be 608 bytes");
_Static_assert(sizeof(selectCraft_shadow_material)  == 428, "selectCraft_shadow_material must be 428 bytes");
_Static_assert(sizeof(selectCraft_shadow_records)   == 284, "selectCraft_shadow_records must be 284 bytes");
_Static_assert(sizeof(selectCraft_shadow_record)    ==  40, "selectCraft_shadow_record must be 40 bytes");
_Static_assert(sizeof(selectCraft_camRoute)         ==  36, "selectCraft_camRoute must be 36 bytes");
_Static_assert(sizeof(snd_3dSource)                 ==  68, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(snd_3dSource, flags)        ==   8, "snd_3dSource.flags at +0x08");
_Static_assert(sizeof(snd_Listener)                 == 136, "snd_Listener must be 136 bytes");
_Static_assert(sizeof(snd_PageTransitionRequest)    ==  40, "snd_PageTransitionRequest must be 40 bytes");
_Static_assert(sizeof(math_spline)                  ==  12, "math_spline must be 12 bytes");
_Static_assert(sizeof(object_simple_instance)       == 156, "object_simple_instance must be 156 bytes");
_Static_assert(offsetof(object_simple_instance, part0) == 0x0C, "object_simple_instance.part0 at +0x0C");
_Static_assert(offsetof(object_simple_instance, part0.matrix) == 0x28, "object_simple_instance.part0.matrix at +0x28");
_Static_assert(sizeof(object_instance_hdr)          ==  12, "object_instance_hdr must be 12 bytes");
_Static_assert(offsetof(hob_object, bbox)           == 0x5C, "hob_object.bbox at +0x5C");
_Static_assert(sizeof(hal_object)                   ==  68, "hal_object must be 68 bytes");
_Static_assert(sizeof(hal_scene_view)               ==  92, "hal_scene_view must be 92 bytes");
_Static_assert(sizeof(hal_scene_node)               ==  76, "hal_scene_node must be 76 bytes");
_Static_assert(sizeof(hal_cache_ref)                ==  48, "hal_cache_ref must be 48 bytes");
