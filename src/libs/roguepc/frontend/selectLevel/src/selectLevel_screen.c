/**
 * @file selectLevel_screen.c
 * @brief Mission-select (galaxy map) frontend screen: lifecycle, per-frame
 *        tick, interactive selection state machines, 3D diorama animation,
 *        craft-blueprint layers, medal readouts, and preview audio.
 *
 * Floating-point expressions are written so that the /arch:IA32 (x87) build
 * evaluates them like the original: explicit (double) casts where the value
 * stays on the FPU stack, explicit (float) casts where it is stored, and
 * memcpy where the original copies a float with integer moves (an x87
 * load/store would quiet a signalling NaN).
 *
 * Original source: D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c
 */

#include "internal/selectLevel_internal.h"

/* BYTE1(x) &= ~1u -> clear bit 8 of the dword. */
#define SL_CLEAR_BYTE1_BIT0(x)  ((x) &= ~0x100)

/* Compare a float's raw bit pattern to a 32-bit literal. */
static __inline int sl_float_bits_eq(float f, unsigned int bits)
{
    unsigned int u;
    memcpy(&u, &f, sizeof(u));
    return u == bits;
}

/* Bit-exact float copy (integer move). */
static __inline void sl_copy_f32(float *dst, const float *src)
{
    memcpy(dst, src, sizeof(*dst));
}

/* ================================================================== */

//----- (00447680) --------------------------------------------------------
void __cdecl selectLevel_Init_447680(char padId, int levelMask, int unlockMask)
{
    void *songData;
    char *modelKey;
    char *titleText;
    char *headerText;
    char *pressText;
    hal_light_node *nextLight;
    hal_light_node *prevLight;
    unsigned int i;
    unsigned int j;
    unsigned int k;
    l3d_object *g;
    char levelFileName[40];

    selectLevel_AvailableLevelsMask_6491A4 = unlockMask;
    if ( (unlockMask & levelMask) == 0 )
        levelMask = 1;
    selectLevel_CurrLevel_6490BC = (uint8_t)-1;
    for ( i = 0; i < 0x13; ++i )
    {
        if ( ((1 << i) & levelMask) != 0 )
        {
            selectLevel_CurrLevel_6490BC = (uint8_t)i;
            selectLevel_LevelIndex_649050 = (uint8_t)i;
            selectLevel_PrevLevel_6491A8 = (uint8_t)i;
            break;
        }
    }
    if ( selectLevel_CurrLevel_6490BC == 255 )
        _assert(CURR_LEVEL_NEQ_0XFF_5F2670, SELECT_LEVEL_C_5F2638, 227);
    selectLevel_RepromptFlag_649054 = 0;
    selectLevel_ResultCode_64884C = 0xFFFFFF;
    selectLevel_DescShown_648850 = 0;
    selectLevel_GlyphPollActive_6491C8 = 0;
    selectLevel_DescAnimPhase_6491E0 = 0;
    selectLevel_GlyphTimer_64926C = 1.0f;
    selectLevel_BackLatch_649190 = 0;
    selectLevel_PreviewReplayTimer_649070 = 2.0f;
    selectLevel_SelectBlend_649194 = 0.0f;
    selectLevel_SelectBlendRate_6486E0 = 0.0f;
    speech_Startup_48AF00(0, game_Volumes_704250[GAME_VOLUME_SPEECH]);
    selectLevel_Queue_6491C0 = 0;
    selectLevel_PreviewCueFired_6491A0 = 0;
    audio_SetInstrument_45D488(3u);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 5);
    snd_SendCommand_5933DA(0x74u, 0, 0xFDu);
    snd_SendCommand_5933DA(0x7Fu, 0, 0xFEu);
    songData = audio_GetSongData_45D6C0(5);
    selectLevel_SongPage_649124 = snd_StartSongPageLocked_597258(3u, 5u, songData, 0);
    selectLevel_MusicVoice_649060 = snd_KeyOnPageLocked_58EE59(43, 60, 0x40u);
    selectLevel_PadId_649068 = padId;
    render_FrameCounter_704FE4 = 0;
    selectLevel_AnimClock_6491B0 = 0.0f;
    selectLevel_ScrollAccum_6491CC = 0.0f;
    selectLevel_halSceneView_649130.lightList = selectLevel_LightList_6486E8;
    selectLevel_halSceneView_649130.overlayPass1 = 0;
    selectLevel_halSceneView_649130.overlayPass0 = 0;
    /* +0x10 / +0x14 receive the viewport size 640 x 340 here. */
    selectLevel_halSceneView_649130.viewportWidth = 640;
    selectLevel_halSceneView_649130.viewportHeight = 340;
    selectLevel_halSceneView_649130.centerX = 320;
    selectLevel_halSceneView_649130.centerY = 170;
    selectLevel_halSceneView_649130.fov = 45.0f;
    selectLevel_halSceneView_649130.nearClip = 0.1171875f;
    selectLevel_halSceneView_649130.farClip = 97.65625f;
    math_SetIdentity_568550(&selectLevel_halSceneView_649130.matrix);
    hal_SetClearEnabled_56EA90(1u);
    hal_SetClearDepthEnabled_56EAA0(1);
    hal_SetClearColorEnabled_56EAB0(0);
    selectLevel_LayerPool_6486D8 = layers_CreatePool_43A5B0(0x40u);
    for ( j = 0; j < 4; ++j )
    {
        if ( j )
            prevLight = &selectLevel_LightList_6486E8[j - 1];
        else
            prevLight = 0;
        selectLevel_LightList_6486E8[j].prev = prevLight;
        if ( j >= 3 )
            nextLight = 0;
        else
            nextLight = &selectLevel_LightList_6486E8[j + 1];
        selectLevel_LightList_6486E8[j].next = nextLight;
        selectLevel_LightList_6486E8[j].type = 1;
        selectLevel_LightList_6486E8[j].worldPos.x = 0.0f;
        selectLevel_LightList_6486E8[j].worldPos.y = 0.0f;
        selectLevel_LightList_6486E8[j].worldPos.z = 0.0f;
        selectLevel_LightList_6486E8[j].worldDir.x = 0.0f;
        selectLevel_LightList_6486E8[j].worldDir.y = 1.0f;
        selectLevel_LightList_6486E8[j].worldDir.z = 0.0f;
        selectLevel_LightList_6486E8[j].colorR = 0.30000001f;
        selectLevel_LightList_6486E8[j].colorG = 0.30000001f;
        selectLevel_LightList_6486E8[j].colorB = 0.30000001f;
        selectLevel_LightList_6486E8[j].attenRange = 0.0f;
        selectLevel_LightList_6486E8[j].coneAngleDeg = 1.0f;
    }
    selectLevel_LightList_6486E8[1].type = 0;
    selectLevel_LightList_6486E8[1].colorR = 0.1f;
    selectLevel_LightList_6486E8[1].colorG = 0.1f;
    selectLevel_LightList_6486E8[1].colorB = 0.1f;
    selectLevel_LightList_6486E8[2].type = 2;
    selectLevel_LightList_6486E8[2].colorR = 1.0f;
    selectLevel_LightList_6486E8[2].colorG = 1.0f;
    selectLevel_LightList_6486E8[2].colorB = 1.8f;
    selectLevel_LightList_6486E8[2].worldPos.x = 0.0f;
    selectLevel_LightList_6486E8[2].worldPos.y = -8.0f;
    selectLevel_LightList_6486E8[2].worldPos.z = 0.0f;
    selectLevel_LightList_6486E8[2].attenRange = 55.0f;
    selectLevel_LightList_6486E8[3].type = 2;
    selectLevel_LightList_6486E8[3].colorR = 0.80000001f;
    selectLevel_LightList_6486E8[3].colorG = 0.80000001f;
    selectLevel_LightList_6486E8[3].colorB = 0.80000001f;
    selectLevel_LightList_6486E8[3].worldPos.x = 0.0f;
    selectLevel_LightList_6486E8[3].worldPos.y = 0.0f;
    selectLevel_LightList_6486E8[3].worldPos.z = 0.0f;
    selectLevel_LightList_6486E8[3].attenRange = 250.0f;
    selectLevel_BridgeLevel_6490C0 = (l3d_LevelData *)l3d_LoadLevelData_4CAB56(FRONTEND_BRIDGE_PATH_5F2684);
    if ( !selectLevel_BridgeLevel_6490C0 )
        _assert(BRIDGE_LEVEL_NEQ_NULL_5F26CC, SELECT_LEVEL_C_5F2694, 302);
    selectLevel_LevelObjs_6491E8[0].name = BRIDGE_5F26E4;
    selectLevel_LevelObjs_6491E8[1].name = CONSOLE_5F26EC;
    selectLevel_LevelObjs_6491E8[2].name = STEPS_5F26F8;
    selectLevel_LevelObjs_6491E8[3].name = LIGHTS_5F2700;
    /* assert(i == FRONT_MAX_OBJ) (line 310) is always true here (4 names
     * stored) and is not present in the code. */
    object_InitDirectory_46F820();
    object_LoadModel_46FA6C(FRONTEND_BRIDGE_BRIDGE_PATH_5F2754, 0, 0, 0);
    for ( k = 0; k < 4; ++k )
    {
        modelKey = selectCraft_ExtractModelKey_441360(selectLevel_LevelObjs_6491E8[k].name);
        selectLevel_LevelObjs_6491E8[k].inst = object_LookupAndAllocInstance_4706D7(modelKey);
        if ( !selectLevel_LevelObjs_6491E8[k].inst )
            _assert(LEVEL_OBJS_I_INST_NEQ_NULL_5F27A4, SELECT_LEVEL_C_5F276C, 317);
        math_SetIdentity_568550(&selectLevel_LevelObjs_6491E8[k].inst->part0.matrix);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[k].inst->header, 0, 0x14800000u, 0);
        selectLevel_LevelObjs_6491E8[k].def = (l3d_object *)l3d_HashTableLookup_4CBA60(
                                                selectLevel_BridgeLevel_6490C0,
                                                selectLevel_LevelObjs_6491E8[k].name + 1);
        g = selectLevel_LevelObjs_6491E8[k].def;
        if ( !g )
            _assert(G_NEQ_NULL_5F27F8, SELECT_LEVEL_C_5F27C0, 325);
        selectLevel_LevelObjs_6491E8[k].cachedPos = g->spawnPosition;
        selectLevel_LevelObjs_6491E8[k].cachedEuler = &g->spawnEulerXYZ;
        selectLevel_LevelObjs_6491E8[k].cachedScaleX = g->scaleXYZ.x;
    }
    object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[0].inst->header, 0, 0x40000u, 0);
    fonts_LoadFxMaterials_4339A3(0);
    fonts_LoadDefinition_432E5A(selectLevel_LayerPool_6486D8, 0, 0xAu, 0x80u);
    fonts_LoadDefinition_432E5A(selectLevel_LayerPool_6486D8, 2u, 2u, 0x80u);
    fonts_LoadDefinition_432E5A(selectLevel_LayerPool_6486D8, 6u, 1u, 0x200u);
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    fonts_InsertLayers_43429A(0, 0xAu);
    fonts_InsertLayers_43429A(2u, 0xAu);
    fonts_InsertLayers_43429A(6u, 0x14u);
    fonts_SetLayerColor_433C82(0, 0, &selectLevel_ForegroundColor_5F24D4);
    fonts_SetLayerColor_433C82(0, 1u, &selectLevel_ForegroundColor_5F24D4);
    fonts_SetLayerColor_433C82(0, 2u, &selectLevel_TitleShadowColor_5F24D0);
    fonts_SetLayerColor_433C82(0, 3u, &selectLevel_TitleShadowColor_5F24D0);
    selectLevel_BuildCraftPrompt_44A4FC(0, 0);
    titleText = text_GetString_48CD2A(selectLevel_CurrLevel_6490BC);
    selectLevel_TitleInstance_64919C = fonts_CreateInstance_434B2B(0, titleText, 0x10u, 0, -320, 117);
    headerText = text_GetString_48CD2A(FRONT_STR_SELECT_LEVEL);
    selectLevel_FontInstance_648854 = fonts_CreateInstance_434B2B(0, headerText, 0x10u, 2u, -320, -163);
    fonts_SetLayerColor_433C82(2u, 0, &selectLevel_ForegroundColor_5F24D4);
    pressText = text_GetString_48CD2A(FRONT_STR_PRESS_LEVEL_PC);
    fonts_SetupLayer_43432A(2u, pressText, 0, -320, 151);
    fonts_SetLayerColor_433C82(6u, 0, &selectLevel_ColorEnabled_5F24D8);
    selectLevel_PromptGlyph_649128 = fonts_CreateGlyphLayer_434F0D(6u, 0x3Cu, 0, -212, -95, 0x96u, 1.35f);
    sprintf(levelFileName, "level%d", selectLevel_CurrLevel_6490BC);
    selectLevel_Backdrop_64905C = backdrop_LoadFromJPEG_427070(levelFileName, 2, 64, 20, 4, game_ThreadIndex_704FF0);
    selectLevel_BackdropLayer_648E98 = backdrop_GetLayer_42839E(selectLevel_Backdrop_64905C);
    selectLevel_BackdropLayer_648E98->properties |= 0x9000003;
    selectLevel_BackdropLayerPtr_6486E4 = &selectLevel_BackdropLayerCopy_6490C8;
    memcpy(
        &selectLevel_BackdropLayerCopy_6490C8,
        selectLevel_BackdropLayer_648E98,
        sizeof(selectLevel_BackdropLayerCopy_6490C8));
    selectLevel_InitSceneElements_449D5D();
    selectLevel_LoadCraftBlueprints_44A0E4(selectLevel_LayerPool_6486D8);
    selectLevel_SetupMedalLayers_44A855(selectLevel_CurrLevel_6490BC);
    layers_Insert_43A665(selectLevel_LayerPool_6486D8, selectLevel_BackdropLayer_648E98, 0xAu);
    layers_Insert_43A665(selectLevel_LayerPool_6486D8, selectLevel_BackdropLayerPtr_6486E4, 0xAu);
    layers_SetVisible_43A922(selectLevel_LayerPool_6486D8, selectLevel_BackdropLayer_648E98, 1);
    layers_SetVisible_43A922(selectLevel_LayerPool_6486D8, selectLevel_BackdropLayerPtr_6486E4, 1);
    selectLevel_LayoutCraftLayers_44A2F2(selectLevel_LayerPool_6486D8, selectLevel_CurrLevel_6490BC);
    /* The call site pushes 5; backdrop_null_428A6D takes no argument. */
    backdrop_null_428A6D();
    selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_IDLE;
    selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_ENTER;
}

//----- (00447F9F) --------------------------------------------------------
int __cdecl selectLevel_Tick_447F9F(void)
{
    double blend;
    uint8_t promptAlpha;

    selectLevel_DeltaTime_64906C = (float)game_CalcDeltaTime_43D4FB();
    input_PollAll_586180();
    game_PollFrontendInput_43E424();
    selectLevel_ScrollAccum_6491CC = selectLevel_DeltaTime_64906C * 30.0f + selectLevel_ScrollAccum_6491CC;
    glide_sub_573D40();
    selectLevel_UpdatePreviewAudio_44A6BC(selectLevel_DeltaTime_64906C);
    selectLevel_UpdateSelection_4482C6();
    selectLevel_PollGlyphIdle_44944A();
    selectLevel_UpdateQueue_44A4C7(selectLevel_DeltaTime_64906C);
    fonts_UpdateInstance_434DB0(
        selectLevel_TitleInstance_64919C,
        selectLevel_TextAlpha_649268,
        selectLevel_DeltaTime_64906C);
    fonts_UpdateInstance_434DB0(
        selectLevel_FontInstance_648854,
        selectLevel_TextAlpha_649268,
        selectLevel_DeltaTime_64906C);
    blend = selectLevel_SelectBlendRate_6486E0 * selectLevel_DeltaTime_64906C + selectLevel_SelectBlend_649194;
    selectLevel_SelectBlend_649194 = (float)blend;
    if ( blend > 1.0 )
        selectLevel_SelectBlend_649194 = 1.0f;
    if ( !(selectLevel_SelectBlend_649194 >= 0.0f) )
        selectLevel_SelectBlend_649194 = 0.0f;   /* < 0 or NaN -> 0 */
    selectLevel_UpdateMedalLayers_44A9AA(
        selectLevel_CurrLevel_6490BC,
        selectLevel_PrevLevel_6491A8,
        selectLevel_SelectBlend_649194);
    promptAlpha = (uint8_t)(int32_t)(selectLevel_TextAlpha_649268 * 255.0f);
    fonts_SetLayerAlpha_433D0E(2u, 0, promptAlpha);
    selectLevel_AnimateLevelObjects_44953F(selectLevel_DeltaTime_64906C);
    selectLevel_halSceneView_649130.sceneRoot = 0;
    selectLevel_UpdateSceneTransforms_448CBB();
    /* Push the lights, console, steps and bridge part nodes to the head of
     * the scene list: next = root, root->prev = node, prev = 0, root = node. */
    selectLevel_LevelObjs_6491E8[3].inst->part0.links[0] = selectLevel_halSceneView_649130.sceneRoot;
    if ( selectLevel_halSceneView_649130.sceneRoot )
        ((struct object_part *)selectLevel_LevelObjs_6491E8[3].inst->part0.links[0])->links[1] = &selectLevel_LevelObjs_6491E8[3].inst->part0;
    selectLevel_LevelObjs_6491E8[3].inst->part0.links[1] = 0;
    selectLevel_halSceneView_649130.sceneRoot = (hal_scene_node *)&selectLevel_LevelObjs_6491E8[3].inst->part0;
    selectLevel_LevelObjs_6491E8[1].inst->part0.links[0] = &selectLevel_LevelObjs_6491E8[3].inst->part0;
    if ( selectLevel_halSceneView_649130.sceneRoot )
        ((struct object_part *)selectLevel_LevelObjs_6491E8[1].inst->part0.links[0])->links[1] = &selectLevel_LevelObjs_6491E8[1].inst->part0;
    selectLevel_LevelObjs_6491E8[1].inst->part0.links[1] = 0;
    selectLevel_halSceneView_649130.sceneRoot = (hal_scene_node *)&selectLevel_LevelObjs_6491E8[1].inst->part0;
    selectLevel_LevelObjs_6491E8[2].inst->part0.links[0] = &selectLevel_LevelObjs_6491E8[1].inst->part0;
    if ( selectLevel_halSceneView_649130.sceneRoot )
        ((struct object_part *)selectLevel_LevelObjs_6491E8[2].inst->part0.links[0])->links[1] = &selectLevel_LevelObjs_6491E8[2].inst->part0;
    selectLevel_LevelObjs_6491E8[2].inst->part0.links[1] = 0;
    selectLevel_halSceneView_649130.sceneRoot = (hal_scene_node *)&selectLevel_LevelObjs_6491E8[2].inst->part0;
    selectLevel_LevelObjs_6491E8[0].inst->part0.links[0] = &selectLevel_LevelObjs_6491E8[2].inst->part0;
    if ( selectLevel_halSceneView_649130.sceneRoot )
        ((struct object_part *)selectLevel_LevelObjs_6491E8[0].inst->part0.links[0])->links[1] = &selectLevel_LevelObjs_6491E8[0].inst->part0;
    selectLevel_LevelObjs_6491E8[0].inst->part0.links[1] = 0;
    selectLevel_halSceneView_649130.sceneRoot = (hal_scene_node *)&selectLevel_LevelObjs_6491E8[0].inst->part0;
    hal_BeginFrame_56A210();
    selectLevel_halSceneView_649130.overlayPass1 = layers_BuildRenderList_43AA6F(selectLevel_LayerPool_6486D8);
    hal_BuildViewportCommands_56D110(&selectLevel_halSceneView_649130);
    hal_EndCommandList_56E780();
    hal_PresentFrame_56E7E0();
    selectLevel_HandleBackButton_44923E();
    if ( !backdrop_FadeIn_42896B(
              selectLevel_LayerPool_6486D8,
              &selectLevel_halSceneView_649130,
              selectLevel_DeltaTime_64906C) )
        return 0xFFFFFF;
    if ( selectLevel_ResultCode_64884C == 16777214 )
        return 16777214;
    else
        return selectLevel_ResultCode_64884C;
}

//----- (0044828A) --------------------------------------------------------
void __cdecl selectLevel_Shutdown_44828A(void)
{
    snd_StopAll_592E45();
    while ( !(uint8_t)snd_PollMixer_593788() )
        ;
    hal_WaitForIdle_56E7C0();
    /* The call site pushes (pool, &selectLevel_halSceneView_649130); the
     * callee reads only the pool. */
    backdrop_Shutdown_4289F1(selectLevel_LayerPool_6486D8);
    backdrop_null_428A72();
    speech_Shutdown_48B0D8();
}

//----- (004482C6) --------------------------------------------------------
/** @brief Per-frame selection logic: preview transition, description prompt, screen phase and view
 *  matrix.
 *  Original: select_level.c */
void selectLevel_UpdateSelection_4482C6(void)
{
    double yaw;
    double fadeOutT;
    unsigned int fadeInCue;
    double fadeInT;
    char *descText;
    double introTimer;
    double browseTimer;
    double swayAmp;
    char *titleText;
    char *confirmText;
    float camZ;
    double camOffsetZ;
    int introCue;
    int fadeOutCue;
    uint8_t flagOut;
    float easeT;
    struct math_matrix4x3 m;

    yaw = selectLevel_DeltaTime_64906C * 5.0f + selectLevel_DioramaYaw_6486DC;
    selectLevel_DioramaYaw_6486DC = (float)yaw;
    if ( yaw >= 360.0 )
        selectLevel_DioramaYaw_6486DC = selectLevel_DioramaYaw_6486DC - 360.0f;
    switch ( selectLevel_State_6491BC )
    {
        case SELECTLEVEL_PREVIEW_IDLE:
            if ( selectLevel_LevelIndex_649050 != selectLevel_CurrLevel_6490BC )
            {
                fadeOutCue = snd_KeyOnPageLocked_58EE59(44, 81, 0x40u);
                snd_BroadcastPitchWheel14Locked_58F4A0(fadeOutCue, 0);
                selectLevel_TransitionT_6491C4 = 0.0f;
                selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_FADEOUT;
            }
            break;
        case SELECTLEVEL_PREVIEW_FADEOUT:
            fadeOutT = selectLevel_DeltaTime_64906C * 1.2717f + selectLevel_TransitionT_6491C4;
            selectLevel_TransitionT_6491C4 = (float)fadeOutT;
            if ( fadeOutT > 1.0 )
                selectLevel_TransitionT_6491C4 = 1.0f;
            selectLevel_SceneAnimT_648848 = 1.0f - math_SmoothStep_43D9C4(selectLevel_TransitionT_6491C4);
            if ( selectLevel_TransitionT_6491C4 >= 1.0f )
            {
                if ( selectLevel_LaunchPending_6491D8 == 1 )
                {
                    if ( !backdrop_IsActive_42895A() )
                        selectLevel_TeardownPreview_449399();
                    selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_COMMIT;
                    selectLevel_ResultCode_64884C = selectLevel_CurrLevel_6490BC;
                }
                else
                {
                    selectLevel_byte_6490B8 = 0;
                    selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_LOADWAIT;
                    selectLevel_LevelIndex_649050 = selectLevel_CurrLevel_6490BC;
                    if ( !selectLevel_SkipBackdropLoad_6491AC )
                    {
                        sprintf(selectLevel_FileName_649090, "level%d", selectLevel_LevelIndex_649050);
                        backdrop_Load_428A77(selectLevel_Backdrop_64905C, selectLevel_FileName_649090);
                        selectLevel_LayoutCraftLayers_44A2F2(selectLevel_LayerPool_6486D8, selectLevel_LevelIndex_649050);
                    }
                }
            }
            break;
        case SELECTLEVEL_PREVIEW_LOADWAIT:
            /* backdrop_null_428A94 writes 0 to flagOut and returns 1. */
            if ( backdrop_null_428A94(&flagOut) || selectLevel_SkipBackdropLoad_6491AC )
            {
                fadeInCue = snd_KeyOnPageLocked_58EE59(44, 81, 0x40u);
                snd_BroadcastPitchWheel14Locked_58F4A0(fadeInCue, 0x3000u);
                selectLevel_TransitionT_6491C4 = 0.0f;
                selectLevel_SkipBackdropLoad_6491AC = 0;
                selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_FADEIN;
            }
            break;
        case SELECTLEVEL_PREVIEW_FADEIN:
            fadeInT = selectLevel_DeltaTime_64906C * 1.2717f + selectLevel_TransitionT_6491C4;
            selectLevel_TransitionT_6491C4 = (float)fadeInT;
            if ( fadeInT > 1.0 )
                selectLevel_TransitionT_6491C4 = 1.0f;
            easeT = math_SmoothStep_43D9C4(selectLevel_TransitionT_6491C4);
            sl_copy_f32(&selectLevel_SceneAnimT_648848, &easeT);
            if ( selectLevel_DioramaActive_649064 == 1 )
            {
                selectLevel_DioramaSlideX_6490FC = math_SmoothStep_43D9C4(selectLevel_TransitionT_6491C4) * -300.0f;
                sl_copy_f32(&selectLevel_TextAlpha_649268, &easeT);
                selectLevel_CamPitch_6491B8 = (1.0f - easeT) * -8.0f + easeT * -1.6f;
                selectLevel_CamOffsetY_6490F8 = (1.0f - easeT) * -6.0999999f + easeT * -3.5999999f;
                selectLevel_CamOffsetZ_64918C = (1.0f - easeT) * -43.0f + easeT * -36.5f;
            }
            if ( sl_float_bits_eq(selectLevel_TransitionT_6491C4, 0x3F800000u) )
            {
                if ( selectLevel_DioramaActive_649064 == 1 )
                {
                    selectLevel_LightList_6486E8[2].next = 0;
                    object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[2].inst->header, 0, 0x20000000u, 0);
                    object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[3].inst->header, 0, 0x20000000u, 0);
                    object_UncacheInstance_473139(&selectLevel_LevelObjs_6491E8[2].inst->header);
                    object_UncacheInstance_473139(&selectLevel_LevelObjs_6491E8[3].inst->header);
                    glide_sub_573D40();   /* The call site sets ecx = 1; the callee ignores it. */
                    selectLevel_DioramaActive_649064 = 0;
                }
                selectLevel_TransitionT_6491C4 = 0.0f;
                selectLevel_Phase_6491B4 = (uint8_t)(3 - (selectLevel_RepromptFlag_649054 != 1));
                selectLevel_PreviewCueFired_6491A0 = 0;
                selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_IDLE;
            }
            break;
        default:
            break;
    }
    if ( (selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_BROWSE || selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_CONFIRM)
      && selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_IDLE
      && !selectLevel_DescAnimPhase_6491E0
      && ((input_GetButtonsPressed_43E4BE(selectLevel_PadId_649068) & 0xF) != 0 || selectLevel_PendingScroll_6491D4) )
    {
        selectLevel_PendingScroll_6491D4 = 0;
        if ( selectLevel_DescShown_648850 )
        {
            fonts_StartGlyphScroll_435CA0(selectLevel_PromptGlyph_649128);
            if ( selectLevel_GlyphCueVoice_5F24E0 != (unsigned int)-1 )
            {
                snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
                selectLevel_GlyphCueVoice_5F24E0 = (unsigned int)-1;
            }
            selectLevel_GlyphPollActive_6491C8 = 1;
            selectLevel_PreviewCueFired_6491A0 = 1;
            selectLevel_PreviewReplayTimer_649070 = -10.0f;
        }
        else if ( fonts_IsGlyphIdle_435C51(selectLevel_PromptGlyph_649128) )
        {
            selectLevel_DescShown_648850 = 1;
            fonts_SetLayoutFlags_434B08(5, 0, 424);
            descText = text_GetString_48CD2A(selectLevel_CurrLevel_6490BC + 33);
            fonts_SetGlyphText_43510B(selectLevel_PromptGlyph_649128, descText, 8u);
            fonts_SetLayoutFlags_434B08(2, 640, 0);
            selectLevel_DescAnimPhase_6491E0 = -1;
        }
    }
    switch ( selectLevel_Phase_6491B4 )
    {
        case SELECTLEVEL_PHASE_ENTER:
            selectLevel_PhaseTimer_6491DC = 0.0f;
            selectLevel_CamSwayAmp_649058 = 0.0f;
            selectLevel_DioramaSlideX_6490FC = 0.0f;
            selectLevel_DioramaActive_649064 = 1;
            selectLevel_LaunchPending_6491D8 = 0;
            selectLevel_SceneAnimT_648848 = 0.0f;
            selectLevel_dword_648E94 = 0;
            selectLevel_TextAlpha_649268 = 0.0f;
            selectLevel_FlickerTimer_649198 = 5.0f;
            selectLevel_CamPitch_6491B8 = -8.0f;
            selectLevel_CamOffsetY_6490F8 = -6.0999999f;
            selectLevel_CamOffsetZ_64918C = -43.0f;
            selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_INTRO;
            selectLevel_SkipBackdropLoad_6491AC = 0;
            selectLevel_PendingScroll_6491D4 = 0;
            selectLevel_BackdropFade_6491D0 = 0.80000001f;
            goto LABEL_44;
        case SELECTLEVEL_PHASE_INTRO:
LABEL_44:
            introTimer = selectLevel_PhaseTimer_6491DC + selectLevel_DeltaTime_64906C;
            selectLevel_PhaseTimer_6491DC = (float)introTimer;
            if ( introTimer >= 0.5 )
            {
                selectLevel_PhaseTimer_6491DC = 0.0f;
                selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_BROWSE;
                selectLevel_TransitionT_6491C4 = 0.0f;
                selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_FADEIN;
                introCue = snd_KeyOnPageLocked_58EE59(44, 81, 0x40u);
                snd_BroadcastPitchWheel14Locked_58F4A0(introCue, 0x3000u);
                selectLevel_SelectBlendRate_6486E0 = 1.0f;
            }
            goto LABEL_83;
        case SELECTLEVEL_PHASE_BROWSE:
            browseTimer = selectLevel_PhaseTimer_6491DC + selectLevel_DeltaTime_64906C;
            selectLevel_PhaseTimer_6491DC = (float)browseTimer;
            swayAmp = browseTimer / 5.0;
            selectLevel_CamSwayAmp_649058 = (float)swayAmp;
            if ( swayAmp >= (double)0.3f )   /* unrounded quotient; NaN keeps it */
                selectLevel_CamSwayAmp_649058 = 0.30000001f;
            if ( (input_GetButtonsPressed_43E4BE(selectLevel_PadId_649068) & 0x800200) != 0 )
            {
                selectLevel_PrevLevel_6491A8 = selectLevel_CurrLevel_6490BC;
                if ( selectLevel_CurrLevel_6490BC )
                    --selectLevel_CurrLevel_6490BC;
LABEL_52:
                if ( selectLevel_PrevLevel_6491A8 != selectLevel_CurrLevel_6490BC )
                {
                    snd_KeyOnPageLocked_58EE59(23, 100, 0x40u);
                    titleText = text_GetString_48CD2A(selectLevel_CurrLevel_6490BC);
                    fonts_SwapInstanceText_434C53(selectLevel_TitleInstance_64919C, titleText);
                    if ( selectLevel_Queue_6491C0 )
                        queue_RequestStop_43EC20(selectLevel_Queue_6491C0);
                    selectLevel_PreviewReplayTimer_649070 = 1.0f;
                    if ( selectLevel_DescShown_648850 )
                    {
                        fonts_StartGlyphScroll_435CA0(selectLevel_PromptGlyph_649128);
                        if ( selectLevel_GlyphCueVoice_5F24E0 != (unsigned int)-1 )
                        {
                            snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
                            selectLevel_GlyphCueVoice_5F24E0 = (unsigned int)-1;
                        }
                        selectLevel_DescShown_648850 = 0;
                        selectLevel_GlyphPollActive_6491C8 = 1;
                        selectLevel_PendingScroll_6491D4 = 1;
                    }
                }
                goto LABEL_83;
            }
            if ( (input_GetButtonsPressed_43E4BE(selectLevel_PadId_649068) & 0x400100) != 0 )
            {
                selectLevel_PrevLevel_6491A8 = selectLevel_CurrLevel_6490BC;
                if ( (selectLevel_AvailableLevelsMask_6491A4 & (1 << (selectLevel_CurrLevel_6490BC + 1))) != 0 )
                    ++selectLevel_CurrLevel_6490BC;
                goto LABEL_52;
            }
            if ( (input_GetButtonsPressed_43E4BE(selectLevel_PadId_649068) & 0x9000) != 0
              && !fonts_IsInstanceFading_434EFB(selectLevel_FontInstance_648854)
              && selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_IDLE )
            {
                if ( selectLevel_DescShown_648850 )
                {
                    fonts_StartGlyphScroll_435CA0(selectLevel_PromptGlyph_649128);
                    if ( selectLevel_GlyphCueVoice_5F24E0 != (unsigned int)-1 )
                    {
                        snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
                        selectLevel_GlyphCueVoice_5F24E0 = (unsigned int)-1;
                    }
                    selectLevel_DescShown_648850 = 0;
                    selectLevel_GlyphPollActive_6491C8 = 1;
                }
                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                confirmText = text_GetString_48CD2A(0x3A);
                fonts_SwapInstanceText_434C53(selectLevel_FontInstance_648854, confirmText);
                selectLevel_BuildCraftPrompt_44A4FC(selectLevel_CurrLevel_6490BC, 0);
                selectLevel_LayoutCraftLayers_44A2F2(selectLevel_LayerPool_6486D8, selectLevel_CurrLevel_6490BC);
                selectLevel_SelectBlendRate_6486E0 = -1.0f;
                selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_CONFIRM;
                selectLevel_RepromptFlag_649054 = 1;
            }
LABEL_83:
            math_SetIdentity_568550(&m);
            math_RotateMatrixX_5686B0(&m, selectLevel_CamPitch_6491B8);
            camOffsetZ = selectLevel_CamOffsetZ_64918C;
            /* sin and the products stay in x87 precision; one rounding to float. */
            camZ = (float)(sin((double)selectLevel_ScrollAccum_6491CC / 10.0)
                         * (double)selectLevel_CamSwayAmp_649058
                         * (double)0.1f
                         + camOffsetZ
                         + (double)0.2f);
            math_TranslateMatrix_568580(&m, 0.0f, selectLevel_CamOffsetY_6490F8, camZ);
            math_RotateMatrixY_568790(&m, selectLevel_DioramaYaw_6486DC);
            math_InvertMatrix4x3_568400(&selectLevel_halSceneView_649130.matrix, &m);
            return;
        case SELECTLEVEL_PHASE_CONFIRM:
            if ( (input_GetButtonsPressed_43E4BE(selectLevel_PadId_649068) & 0x9000) != 0
              && !fonts_IsInstanceFading_434EFB(selectLevel_FontInstance_648854)
              && !selectLevel_LaunchPending_6491D8 )
            {
                if ( selectLevel_DescShown_648850 )
                {
                    fonts_StartGlyphScroll_435CA0(selectLevel_PromptGlyph_649128);
                    if ( selectLevel_GlyphCueVoice_5F24E0 != (unsigned int)-1 )
                    {
                        snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
                        selectLevel_GlyphCueVoice_5F24E0 = (unsigned int)-1;
                    }
                    selectLevel_DescShown_648850 = 0;
                    selectLevel_GlyphPollActive_6491C8 = 1;
                }
                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                snd_PageSetVolumeLocked_594EE1(0, 0x3E8u, selectLevel_SongPage_649124, 1);
                snd_SendCommand_5933DA(0, 0x3E8u, 0xFEu);
                selectLevel_LaunchPending_6491D8 = 1;
                selectLevel_SkipBackdropLoad_6491AC = 1;
                selectLevel_LevelIndex_649050 = (uint8_t)-1;
                selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_COMMIT;
            }
            goto LABEL_83;
        case SELECTLEVEL_PHASE_COMMIT:
            goto LABEL_83;
        default:
            _assert(FALSE_5F284C, SELECT_LEVEL_C_5F2814, 741);
            goto LABEL_83;
    }
}

//----- (00448CBB) --------------------------------------------------------
/** @brief Animate the 7 diorama scene elements and push them onto the scene list.
 *  Original: select_level.c */
void selectLevel_UpdateSceneTransforms_448CBB(void)
{
    double panelPulse;
    double iconPulse;
    int elemIdx;
    float sx;
    float barHeight;
    float barTilt;
    float iconScale;
    float tiltAmp;
    float barBase;
    struct math_vec3 axis;
    struct math_quat q;
    struct math_vec3 a2;
    uint8_t i;
    selectLevel_IconLayout iconLayout;

    iconLayout.yaw[0] = -67.0f;
    iconLayout.yaw[1] = 9.3699999f;
    iconLayout.yaw[2] = 82.82f;
    iconLayout.pos[0].x = -11.31f;
    iconLayout.pos[0].y = 3.3900001f;
    iconLayout.pos[0].z = 4.71f;
    iconLayout.pos[1].x = -1.47f;
    iconLayout.pos[1].y = 3.3900001f;
    iconLayout.pos[1].z = -12.15f;
    iconLayout.pos[2].x = 12.27f;
    iconLayout.pos[2].y = 3.3900001f;
    iconLayout.pos[2].z = 1.59f;
    iconLayout.up.x = 0.0f;
    iconLayout.up.y = 1.0f;
    iconLayout.up.z = 0.0f;
    sx = math_SmoothStep_43D9C4(selectLevel_SceneAnimT_648848) * 11.0f + 1.0f;
    math_SetScaleMatrix_568670(&selectLevel_SceneElements_648858[0].node.localTransform, sx, 4.0f, 8.0f);
    math_RotateMatrixY_568790(&selectLevel_SceneElements_648858[0].node.localTransform, selectLevel_DioramaYaw_6486DC);
    math_TranslateMatrix_568580(&selectLevel_SceneElements_648858[0].node.localTransform, 0.0f, 5.8000002f, 0.0f);
    panelPulse = sin((double)selectLevel_AnimClock_6491B0 / 8.0);
    selectLevel_SceneElements_648858[0].vertexColor[2].a = (uint8_t)(int32_t)(panelPulse * 100.0 + 155.0);
    selectLevel_SceneElements_648858[0].draw.flags |= 0x20u;
    selectLevel_SceneElements_648858[0].node.nextSibling = selectLevel_halSceneView_649130.sceneRoot;
    if ( selectLevel_halSceneView_649130.sceneRoot )
        selectLevel_SceneElements_648858[0].node.nextSibling->prev_scene_node = &selectLevel_SceneElements_648858[0].node.nextSibling;
    selectLevel_SceneElements_648858[0].node.prev_scene_node = 0;
    selectLevel_halSceneView_649130.sceneRoot = &selectLevel_SceneElements_648858[0].node;
    for ( i = 1; i < 4u; ++i )
    {
        barBase = (1.0f - selectLevel_SceneAnimT_648848) * 4.0f + 2.5f;
        barHeight = (float)(rand() & 0x1F) / 64.0f + barBase;
        math_SetScaleMatrix_568670(&selectLevel_SceneElements_648858[i].node.localTransform, 0.2f, barHeight, 8.0f);
        tiltAmp = selectLevel_SceneAnimT_648848 * 0.89999998f + 0.1f;
        barTilt = (float)((rand() & 0x7F) - 64) * tiltAmp / 1.3f;
        math_RotateMatrixZ_568870(&selectLevel_SceneElements_648858[i].node.localTransform, barTilt);
        math_RotateMatrixY_568790(&selectLevel_SceneElements_648858[i].node.localTransform, selectLevel_DioramaYaw_6486DC);
        math_TranslateMatrix_568580(&selectLevel_SceneElements_648858[i].node.localTransform, 0.0f, 5.8000002f, 0.0f);
        selectLevel_SceneElements_648858[i].draw.flags |= 0x20u;
        selectLevel_SceneElements_648858[i].node.nextSibling = selectLevel_halSceneView_649130.sceneRoot;
        if ( selectLevel_halSceneView_649130.sceneRoot )
            selectLevel_SceneElements_648858[i].node.nextSibling->prev_scene_node = &selectLevel_SceneElements_648858[i].node.nextSibling;
        selectLevel_SceneElements_648858[i].node.prev_scene_node = 0;
        selectLevel_halSceneView_649130.sceneRoot = &selectLevel_SceneElements_648858[i].node;
    }
    for ( i = 4; i < 7u; ++i )
    {
        iconScale = 8.0f * selectLevel_SceneAnimT_648848 + 0.1f;
        math_SetScaleMatrix_568670(&selectLevel_SceneElements_648858[i].node.localTransform, iconScale, iconScale, iconScale);
        math_RotateMatrixY_568790(&selectLevel_SceneElements_648858[i].node.localTransform, iconLayout.yaw[i - 4]);
        a2.x = -iconLayout.pos[i - 4].x;
        a2.y = -iconLayout.pos[i - 4].y;
        a2.z = -iconLayout.pos[i - 4].z;
        math_Vec3Cross_568B20(&axis, &a2, &iconLayout.up);
        math_QuatFromAxisAngle_568C50(&q, &axis, 40.0f);
        math_RotateMatrixByQuat_5690D0(&selectLevel_SceneElements_648858[i].node.localTransform, &q);
        math_TranslateMatrix_568580(
            &selectLevel_SceneElements_648858[i].node.localTransform,
            iconLayout.pos[i - 4].x,
            iconLayout.pos[i - 4].y,
            iconLayout.pos[i - 4].z);
        iconPulse = sin((double)selectLevel_AnimClock_6491B0 / 8.0);
        elemIdx = i;
        selectLevel_SceneElements_648858[elemIdx].vertexColor[2].a = (uint8_t)(int32_t)(iconPulse * 40.0 + 95.0);
        selectLevel_SceneElements_648858[i].draw.flags |= 0x20u;
        selectLevel_SceneElements_648858[i].node.nextSibling = selectLevel_halSceneView_649130.sceneRoot;
        if ( selectLevel_halSceneView_649130.sceneRoot )
            selectLevel_SceneElements_648858[i].node.nextSibling->prev_scene_node = &selectLevel_SceneElements_648858[i].node.nextSibling;
        selectLevel_SceneElements_648858[i].node.prev_scene_node = 0;
        selectLevel_halSceneView_649130.sceneRoot = &selectLevel_SceneElements_648858[i].node;
    }
}

//----- (0044923E) --------------------------------------------------------
/** @brief Handle the back button (pad bit 0x4000).
 *  Original: select_level.c */
void selectLevel_HandleBackButton_44923E(void)
{
    char *selectText;
    char backPressed;

    backPressed = 0;
    if ( (selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_BROWSE || selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_CONFIRM)
      && selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_IDLE
      && !selectLevel_DescAnimPhase_6491E0
      && (input_GetButtonsPressed_43E4BE(selectLevel_PadId_649068) & 0x4000) != 0
      && !selectLevel_BackLatch_649190 )
    {
        backPressed = 1;
    }
    if ( (backPressed || selectLevel_BackLatch_649190) && !fonts_IsInstanceFading_434EFB(selectLevel_FontInstance_648854) )
    {
        if ( selectLevel_DescShown_648850 )
        {
            fonts_StartGlyphScroll_435CA0(selectLevel_PromptGlyph_649128);
            if ( selectLevel_GlyphCueVoice_5F24E0 != (unsigned int)-1 )
            {
                snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
                selectLevel_GlyphCueVoice_5F24E0 = (unsigned int)-1;
            }
            selectLevel_DescShown_648850 = 0;
            selectLevel_GlyphPollActive_6491C8 = 1;
        }
        if ( selectLevel_RepromptFlag_649054 == 1 )
        {
            selectText = text_GetString_48CD2A(FRONT_STR_SELECT_LEVEL);
            fonts_SwapInstanceText_434C53(selectLevel_FontInstance_648854, selectText);
            snd_KeyOnPageLocked_58EE59(25, 95, 0x40u);
            selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_BROWSE;
            selectLevel_SelectBlendRate_6486E0 = 1.0f;
            selectLevel_RepromptFlag_649054 = 0;
        }
        else if ( !backdrop_IsActive_42895A() )
        {
            selectLevel_TeardownPreview_449399();
            selectLevel_Phase_6491B4 = SELECTLEVEL_PHASE_COMMIT;
            selectLevel_State_6491BC = SELECTLEVEL_PREVIEW_IDLE;
            selectLevel_ResultCode_64884C = 16777214;
        }
    }
}

//----- (00449399) --------------------------------------------------------
/** @brief Fade out the menu music and release the diorama objects before the screen exits.
 *  Original: select_level.c */
void selectLevel_TeardownPreview_449399(void)
{
    snd_PageSetVolumeLocked_594EE1(0, 0x190u, selectLevel_SongPage_649124, 1);
    snd_SendCommand_5933DA(0, 0x190u, 0xFEu);
    if ( selectLevel_Queue_6491C0 )
        queue_RequestStop_43EC20(selectLevel_Queue_6491C0);
    object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[2].inst->header, 0, 0x10000000u, 0);
    object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[3].inst->header, 0, 0x10000000u, 0);
    object_UncacheInstance_473139(&selectLevel_LevelObjs_6491E8[2].inst->header);
    object_UncacheInstance_473139(&selectLevel_LevelObjs_6491E8[3].inst->header);
    glide_sub_573D40();   /* The call site sets ecx = 1; the callee ignores it. */
    backdrop_Init_428856(selectLevel_LayerPool_6486D8, &selectLevel_halSceneView_649130, 24.0f);
}

//----- (0044944A) --------------------------------------------------------
/** @brief Advance the description glyph fade (DescAnimPhase / GlyphTimer).
 *  Original: select_level.c */
void selectLevel_PollGlyphIdle_44944A(void)
{
    double fadeInTimer;
    double fadeOutTimer;

    if ( selectLevel_GlyphPollActive_6491C8 && fonts_IsGlyphIdle_435C51(selectLevel_PromptGlyph_649128) )
    {
        selectLevel_DescAnimPhase_6491E0 = 1;
        selectLevel_GlyphPollActive_6491C8 = 0;
    }
    if ( selectLevel_DescAnimPhase_6491E0 == -1 )
    {
        if ( selectLevel_GlyphTimer_64926C > 0.30000001f )
        {
            fadeInTimer = selectLevel_GlyphTimer_64926C - selectLevel_DeltaTime_64906C;
            selectLevel_GlyphTimer_64926C = (float)fadeInTimer;
            if ( !(fadeInTimer > 0.0) )
                selectLevel_GlyphTimer_64926C = 0.0f;   /* <= 0 or NaN -> 0 */
        }
        else
        {
            selectLevel_GlyphTimer_64926C = 0.30000001f;
            selectLevel_DescAnimPhase_6491E0 = 0;
        }
    }
    else if ( selectLevel_DescAnimPhase_6491E0 == 1 )
    {
        if ( !(selectLevel_GlyphTimer_64926C >= 1.0f) )   /* < 1 or NaN */
        {
            fadeOutTimer = selectLevel_GlyphTimer_64926C + selectLevel_DeltaTime_64906C;
            selectLevel_GlyphTimer_64926C = (float)fadeOutTimer;
            if ( fadeOutTimer >= 1.0 )
                selectLevel_GlyphTimer_64926C = 1.0f;
        }
        else
        {
            selectLevel_GlyphTimer_64926C = 1.0f;
            selectLevel_DescAnimPhase_6491E0 = 0;
            selectLevel_DescShown_648850 = 0;
        }
    }
}

//----- (0044953F) --------------------------------------------------------
/** @brief Animate the backdrop layers, lights, object flags, craft blueprint layers and the
 *  press-prompt alpha for one frame.
 *  Original: select_level.c */
void __cdecl selectLevel_AnimateLevelObjects_44953F(float deltaTime)
{
    double flicker;
    double fadeDown;
    double fadeUp;
    double backEase;
    double frontEase;
    int craftMask;
    double promptRamp;
    double glyphRamp;
    uint8_t promptAlphaByte;
    float frontAlpha;
    float backAlpha;
    int jitterY;
    float frontTop;
    int jitterX;
    float frontLeft;
    float scaleY;
    float scaleX;
    float rimLight;
    unsigned int i;
    float glyphAlpha;
    float shimmer;     /* the same stack slot later holds shipAlpha */
    float shipAlpha;
    float backdropFade;
    float promptAlpha;
    float baseScale;

    selectLevel_BackdropLayer_648E98->color.a = 0xD2;
    selectLevel_BackdropLayerPtr_6486E4->color.a = 0x8C;
    if ( selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_BROWSE || selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_CONFIRM )
    {
        flicker = selectLevel_FlickerTimer_649198 - deltaTime;
        selectLevel_FlickerTimer_649198 = (float)flicker;
        if ( !(flicker >= 0.0) )   /* < 0 or NaN */
        {
            if ( selectLevel_FlickerTimer_649198 + deltaTime >= 0.0f )
                snd_KeyOnPageLocked_58EE59(45, 80, 0x40u);
            selectLevel_BackdropLayerPtr_6486E4->color.a = (uint8_t)(rand() % 63 + 80);
            if ( !(selectLevel_FlickerTimer_649198 >= -0.40000001f) )   /* < -0.4 or NaN */
                selectLevel_FlickerTimer_649198 = (float)(rand() & 7) + 2.0f;
        }
    }
    /* sin * (double)0.3f + (double)0.6f in x87 precision, one rounding to float. */
    rimLight = (float)(sin((double)selectLevel_AnimClock_6491B0 / 8.0) * (double)0.3f + (double)0.6f);
    if ( (selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_FADEOUT
       || selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_FADEIN
       || selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_LOADWAIT)
      && selectLevel_Phase_6491B4 != SELECTLEVEL_PHASE_COMMIT )
    {
        rimLight = rimLight * selectLevel_SceneAnimT_648848;
    }
    selectLevel_LightList_6486E8[2].colorR = rimLight * 0.25f;
    selectLevel_LightList_6486E8[2].colorG = rimLight * 0.40000001f;
    sl_copy_f32(&selectLevel_LightList_6486E8[2].colorB, &rimLight);
    sl_copy_f32(&selectLevel_LightList_6486E8[3].worldPos.y, &selectLevel_DioramaSlideX_6490FC);
    if ( selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_LOADWAIT || selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_COMMIT )
    {
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[0].inst->header, 0, 0, 0x20u);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[1].inst->header, 0, 0, 0x20u);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[2].inst->header, 0, 0, 0x20u);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[3].inst->header, 0, 0, 0x20u);
    }
    else
    {
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[0].inst->header, 0, 0x20u, 0x100000u);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[1].inst->header, 0, 0x20u, 0x100000u);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[2].inst->header, 0, 0x20u, 0x100000u);
        object_SetFlags_471D89(&selectLevel_LevelObjs_6491E8[3].inst->header, 0, 0x20u, 0x100000u);
        selectLevel_AnimClock_6491B0 = deltaTime * 30.0f + selectLevel_AnimClock_6491B0;
    }
    shimmer = (float)sin((double)selectLevel_ScrollAccum_6491CC / 3.0);
    baseScale = (math_SmoothStep_43D9C4(selectLevel_SceneAnimT_648848) * 0.85000002f + 0.15000001f) * 0.89999998f;
    selectLevel_BackdropLayer_648E98->color.r = (uint8_t)(int32_t)(shimmer * 24.0f + 200.0f);
    selectLevel_BackdropLayer_648E98->color.g = (uint8_t)(int32_t)(shimmer * 24.0f + 200.0f);
    selectLevel_BackdropLayer_648E98->color.b = (uint8_t)(int32_t)(shimmer * 25.0f + 230.0f);
    scaleX = (float)(sin((double)selectLevel_ScrollAccum_6491CC / 13.0) * (double)0.03f + baseScale);
    scaleY = (float)(sin((double)selectLevel_ScrollAccum_6491CC / 19.0) * (double)0.03f + baseScale);
    selectLevel_BackdropLayer_648E98->left = -160.0f * scaleX;
    selectLevel_BackdropLayer_648E98->top = -105.0f * scaleY - 45.0f;
    sl_copy_f32(&selectLevel_BackdropLayer_648E98->xScale, &scaleX);
    sl_copy_f32(&selectLevel_BackdropLayer_648E98->yScale, &scaleY);
    if ( !(selectLevel_FlickerTimer_649198 >= 0.0f) )   /* < 0 or NaN */
    {
        scaleX = (float)(rand() & 0xF) / 100.0f + scaleX;
        scaleY = (float)(rand() & 0xF) / 100.0f + scaleY;
        shimmer = (float)(rand() & 0xF) / 15.0f;
    }
    selectLevel_BackdropLayerPtr_6486E4->color.r = (uint8_t)(int32_t)(shimmer * 25.0f + 230.0f);
    selectLevel_BackdropLayerPtr_6486E4->color.b = (uint8_t)(int32_t)(shimmer * 24.0f + 200.0f);
    selectLevel_BackdropLayerPtr_6486E4->color.g = (uint8_t)(int32_t)(shimmer * 24.0f + 200.0f);
    frontLeft = -160.0f * scaleX;
    jitterX = rand() & 3;
    selectLevel_BackdropLayerPtr_6486E4->left = (float)jitterX + frontLeft;
    frontTop = -105.0f * scaleY - 45.0f;
    jitterY = rand() & 1;
    selectLevel_BackdropLayerPtr_6486E4->top = (float)jitterY + frontTop;
    sl_copy_f32(&selectLevel_BackdropLayerPtr_6486E4->xScale, &scaleX);
    sl_copy_f32(&selectLevel_BackdropLayerPtr_6486E4->yScale, &scaleY);
    if ( selectLevel_RepromptFlag_649054 == 1 )
    {
        if ( selectLevel_BackdropFade_6491D0 > 0.090000004f )
        {
            fadeDown = selectLevel_BackdropFade_6491D0 - deltaTime;
            selectLevel_BackdropFade_6491D0 = (float)fadeDown;
            if ( !(fadeDown >= (double)0.09f) )   /* < 0.09 or NaN */
                selectLevel_BackdropFade_6491D0 = 0.090000004f;
        }
    }
    else if ( !(selectLevel_BackdropFade_6491D0 >= 0.80000001f) )   /* < 0.8 or NaN */
    {
        fadeUp = selectLevel_BackdropFade_6491D0 + deltaTime;
        selectLevel_BackdropFade_6491D0 = (float)fadeUp;
        if ( fadeUp > (double)0.8f )
            selectLevel_BackdropFade_6491D0 = 0.80000001f;
    }
    sl_copy_f32(&backdropFade, &selectLevel_BackdropFade_6491D0);
    backAlpha = selectLevel_BackdropLayer_648E98->color.a * selectLevel_SceneAnimT_648848;
    backEase = math_SmoothStep_43D9C4(selectLevel_GlyphTimer_64926C);
    selectLevel_BackdropLayer_648E98->color.a = (uint8_t)(int32_t)(backEase * backAlpha * backdropFade);
    frontAlpha = selectLevel_BackdropLayerPtr_6486E4->color.a * selectLevel_SceneAnimT_648848;
    frontEase = math_SmoothStep_43D9C4(selectLevel_GlyphTimer_64926C);
    selectLevel_BackdropLayerPtr_6486E4->color.a = (uint8_t)(int32_t)(frontEase * frontAlpha * backdropFade);
    /* The original then computes min(GlyphTimer * 2, 1) into the shimmer /
     * shipAlpha slot; the value is overwritten below and never read. */
    if ( selectLevel_RepromptFlag_649054 == 1 )
    {
        shipAlpha = 245.0f * selectLevel_SceneAnimT_648848 * selectLevel_GlyphTimer_64926C;
        if ( !(selectLevel_FlickerTimer_649198 >= 0.0f) )   /* < 0 or NaN */
            shipAlpha = (float)(rand() % 63 + 80) * selectLevel_SceneAnimT_648848;
    }
    else
    {
        shipAlpha = 0.0f;
    }
    for ( i = 0; i < 9; ++i )
    {
        craftMask = game_GetLevelCraftMask_43D04A(selectLevel_CurrLevel_6490BC);
        SL_CLEAR_BYTE1_BIT0(craftMask);
        if ( ((1 << i) & craftMask) != 0 )
        {
            selectLevel_ShipLayers_648EA0[i].color.a = (uint8_t)(int32_t)(shipAlpha);
            selectLevel_ShipLayers_648EA0[i].xScale = scaleX * selectLevel_ShipScaleX_5F24E8[i];
            selectLevel_ShipLayers_648EA0[i].yScale = scaleY * selectLevel_ShipScaleY_5F2510[i];
            selectLevel_ShipLayers_648EA0[i].left = selectLevel_CraftIconPos_649100[i].x
                                                  - (selectLevel_ShipLayers_648EA0[i].xScale * 64.0f - 64.0f) / 2.0f;
            selectLevel_ShipLayers_648EA0[i].top = selectLevel_CraftIconPos_649100[i].y
                                                 - (selectLevel_ShipLayers_648EA0[i].yScale * 64.0f - 64.0f) / 2.0f;
            /* visible = shipAlpha != 0 and not NaN */
            layers_SetVisible_43A922(selectLevel_LayerPool_6486D8, &selectLevel_ShipLayers_648EA0[i],
                                     shipAlpha < 0.0f || shipAlpha > 0.0f);
        }
    }
    promptRamp = 1.0 - (selectLevel_BackdropFade_6491D0 - 0.090000004f) * 1.4084507f;
    promptAlpha = (float)promptRamp;
    if ( !(promptRamp >= 0.0) )   /* < 0 or NaN */
        promptAlpha = 0.0f;
    if ( promptAlpha > 1.0f )
        promptAlpha = 1.0f;
    if ( selectLevel_Phase_6491B4 == SELECTLEVEL_PHASE_COMMIT )
        promptAlpha = promptAlpha * selectLevel_SceneAnimT_648848;
    glyphRamp = (selectLevel_GlyphTimer_64926C - 0.30000001f) * 1.4285715f;
    glyphAlpha = (float)glyphRamp;
    if ( !(glyphRamp >= 0.0) )   /* < 0 or NaN */
        glyphAlpha = 0.0f;
    if ( glyphAlpha > 1.0f )
        glyphAlpha = 1.0f;
    promptAlphaByte = (uint8_t)(int32_t)(promptAlpha * glyphAlpha * 255.0f);
    fonts_SetLayerAlpha_433D0E(2u, 1u, promptAlphaByte);
}

//----- (00449D5D) --------------------------------------------------------
/** @brief Build the 7 single-triangle scene elements of the diorama.
 *  Original: select_level.c */
void __cdecl selectLevel_InitSceneElements_449D5D(void)
{
    unsigned int faceFlags;
    selectLevel_SceneElement *e;
    unsigned int j;
    unsigned int i;
    float *verts;

    for ( i = 0; i < 7; ++i )
    {
        e = &selectLevel_SceneElements_648858[i];
        e->node.firstChild = 0;
        e->node.field_08 = 0;
        e->node.prev_scene_node = 0;
        e->node.nextSibling = 0;
        e->node.renderList = &e->draw;
        e->node.field_14 = 0;
        e->draw.prev = 0;
        e->draw.next = 0;
        e->draw.indirectObject = 0;
        e->draw.flags = 0x09000009u;
        e->draw.distance = 0.0f;
        e->draw.lightList = 0;
        e->draw.vertexCount = 3;
        e->draw.normalCount = 0;
        e->draw.meshGroupList = &e->faceChain;
        e->draw.vertexBuffer = e->verts;
        e->draw.normalBuffer = 0;
        hal_ClearCacheRef_56E960(&e->draw);
        e->faceChain.prev = 0;
        e->faceChain.next = 0;
        e->faceChain.faceData = &e->face;
        e->faceChain.faceCount = 1;
        e->face.flags = 0x10u;
        e->face.layoutWord = 0x080C5000u;
        e->face.reserved08 = 0;
        e->face.materialIdx = 0;
        faceFlags = e->face.flags;
        faceFlags = (faceFlags & ~0xFFu) | ((faceFlags | 0x82u) & 0xFFu);
        e->face.flags = faceFlags;
        e->face.reserved08 = 0;
        e->face.materialIdx = 0;
        for ( j = 0; j < 3; ++j )
            e->vertIdx[j] = (uint16_t)j;
        if ( i )
        {
            if ( i >= 4 )
            {
                e->vertexColor[0].r = 0;
                e->vertexColor[0].g = 0;
                e->vertexColor[0].b = 55;
                e->vertexColor[0].a = 0;
                e->vertexColor[1].r = 0;
                e->vertexColor[1].g = 0;
                e->vertexColor[1].b = 55;
                e->vertexColor[1].a = 0;
                e->vertexColor[2].r = 30;
                e->vertexColor[2].g = 30;
                e->vertexColor[2].b = 225;
                e->vertexColor[2].a = 155;
            }
            else
            {
                e->vertexColor[0].r = 255;
                e->vertexColor[0].g = 255;
                e->vertexColor[0].b = 255;
                e->vertexColor[0].a = 0;
                e->vertexColor[1].r = 255;
                e->vertexColor[1].g = 255;
                e->vertexColor[1].b = 255;
                e->vertexColor[1].a = 0;
                e->vertexColor[2].r = 80;
                e->vertexColor[2].g = 80;
                e->vertexColor[2].b = 255;
                e->vertexColor[2].a = 200;
            }
        }
        else
        {
            e->vertexColor[0].r = 180;
            e->vertexColor[0].g = 180;
            e->vertexColor[0].b = 245;
            e->vertexColor[0].a = 0;
            e->vertexColor[1].r = 180;
            e->vertexColor[1].g = 180;
            e->vertexColor[1].b = 245;
            e->vertexColor[1].a = 0;
            e->vertexColor[2].r = 0;
            e->vertexColor[2].g = 0;
            e->vertexColor[2].b = 160;
            e->vertexColor[2].a = 0;
        }
        verts = (float *)e->draw.vertexBuffer;
        verts[0] = 1.0f;
        verts[1] = -2.0f;
        verts[2] = 0.0f;
        verts[3] = -1.0f;
        verts[4] = -2.0f;
        verts[5] = 0.0f;
        verts[6] = 0.0f;
        verts[7] = 0.0f;
        verts[8] = 0.0f;
    }
}

//----- (0044A0E4) --------------------------------------------------------
/** @brief Load the nine craft blueprint images and create their 2D layers.
 *  Original: select_level.c */
void __cdecl selectLevel_LoadCraftBlueprints_44A0E4(layers_pool *pool)
{
    int16_t blueprintMaterialId;
    char buffer[32];
    struct hal_material material;
    unsigned int i;
    char *blueprints[9];
    halHelper_texBlob *data;
    struct hal_tex_info *texInfo;

    blueprints[0] = XWING_5F285C;
    blueprints[1] = YWING_5F286C;
    blueprints[2] = AWING_5F287C;
    blueprints[3] = VWING_5F288C;
    blueprints[4] = SPEEDER_5F289C;
    blueprints[5] = FALCON_5F28AC;
    blueprints[6] = INTERCEPTOR_5F28C0;
    blueprints[7] = T16_5F28D0;
    blueprints[8] = XWING_5F28DC;
    for ( i = 0; i < 9; ++i )
    {
        sprintf(buffer, "blueprints/%s", blueprints[i]);
        data = (halHelper_texBlob *)data_LoadRawDataDefault_469116(buffer);
        if ( !data )
            _assert(TMP_5F292C, SELECT_LEVEL_C_5F28F4, 1144);
        texInfo = &data->texInfo;
        halHelper_FixupTexInfoPointers_46C2D0(&data->texInfo, &data->texInfo);
        material.type = 1;
        strcpy(material.name, texInfo->name);
        texInfo->texture_format.formatWord = 0x2004;
        blueprintMaterialId = hal_CreateMaterial_5698B0(&material, texInfo, 1);
        selectLevel_ShipImages_649078[i] = blueprintMaterialId;
        if ( selectLevel_ShipImages_649078[i] == 0xFFFF )
            _assert(SHIPIMAGES_I_NEQ_HAL_MATERR_5F2968, SELECT_LEVEL_C_5F2930, 1155);
        memset(&selectLevel_ShipLayers_648EA0[i], 0, 0x30u);
        selectLevel_ShipLayers_648EA0[i].layerMap = &selectLevel_ShipImages_649078[i];
        selectLevel_ShipLayers_648EA0[i].yTileCount = 1;
        selectLevel_ShipLayers_648EA0[i].xTileCount = 1;
        sl_copy_f32(&selectLevel_ShipLayers_648EA0[i].xScale, &selectLevel_ShipScaleX_5F24E8[i]);
        sl_copy_f32(&selectLevel_ShipLayers_648EA0[i].yScale, &selectLevel_ShipScaleY_5F2510[i]);
        selectLevel_ShipLayers_648EA0[i].properties = 3; /* HAL_LAYER_TRANSLUCENT | HAL_LAYER_USE_COLOR */
        selectLevel_ShipLayers_648EA0[i].color.r = 0;
        selectLevel_ShipLayers_648EA0[i].color.g = 0;
        selectLevel_ShipLayers_648EA0[i].color.b = 0;
        selectLevel_ShipLayers_648EA0[i].color.a = 255;
        layers_Insert_43A665(pool, &selectLevel_ShipLayers_648EA0[i], 0xAu);
        gsys_free_584960(data);
    }
}

//----- (0044A2F2) --------------------------------------------------------
/** @brief Place, tint and show / hide the craft blueprint layers for a mission.
 *  Original: select_level.c */
void __cdecl selectLevel_LayoutCraftLayers_44A2F2(layers_pool *pool, uint8_t level)
{
    int enabledRaw;
    int presentRaw;
    struct hal_color_rgba color;
    int presentMask;
    int craftCount;
    int slot;
    unsigned int countIdx;
    unsigned int craftIdx;
    int enabledMask;

    enabledRaw = game_GetEnabledCraftMask_43CEC8(level);
    SL_CLEAR_BYTE1_BIT0(enabledRaw);
    enabledMask = enabledRaw;
    presentRaw = game_GetLevelCraftMask_43D04A(level);
    SL_CLEAR_BYTE1_BIT0(presentRaw);
    presentMask = presentRaw;
    craftCount = 0;
    for ( countIdx = 0; countIdx < 9; ++countIdx )
    {
        if ( ((1 << countIdx) & presentRaw) != 0 )
            ++craftCount;
    }
    slot = 0;
    for ( craftIdx = 0; craftIdx < 9; ++craftIdx )
    {
        if ( ((1 << craftIdx) & presentMask) != 0 )
        {
            selectLevel_ShipLayers_648EA0[craftIdx].left =
                (float)((((double)selectLevel_CraftIconLayout_5F2538[craftCount - 1][slot].x / (double)1.5f) - 32.0)
                        * 640.0 / 512.0);
            selectLevel_CraftIconPos_649100[craftIdx].x = (int16_t)(int32_t)selectLevel_ShipLayers_648EA0[craftIdx].left;
            selectLevel_ShipLayers_648EA0[craftIdx].top =
                (float)((((double)selectLevel_CraftIconLayout_5F2538[craftCount - 1][slot].y / (double)1.1f) - 75.0)
                        * 340.0 / 340.0);
            selectLevel_CraftIconPos_649100[craftIdx].y = (int16_t)(int32_t)selectLevel_ShipLayers_648EA0[craftIdx].top;
            ++slot;
        }
        if ( ((1 << craftIdx) & enabledMask) != 0 )
            color = selectLevel_ColorEnabled_5F24D8;
        else
            color = selectLevel_ColorDisabled_5F24DC;
        selectLevel_ShipLayers_648EA0[craftIdx].color = color;
        layers_SetVisible_43A922(pool, &selectLevel_ShipLayers_648EA0[craftIdx], ((1 << craftIdx) & presentMask) != 0);
    }
}

//----- (0044A4C7) --------------------------------------------------------
/** @brief Tick the mission preview voice queue.
 *  Original: select_level.c */
void __cdecl selectLevel_UpdateQueue_44A4C7(float dt)
{
    if ( selectLevel_Queue_6491C0 )
    {
        if ( queue_Tick_43EA9E(selectLevel_Queue_6491C0, dt) == 1 )
            selectLevel_Queue_6491C0 = 0;
    }
}

//----- (0044A4FC) --------------------------------------------------------
/** @brief Build the loadout text (font 2, layer 1) shown for a mission.
 *  Original: select_level.c */
void __cdecl selectLevel_BuildCraftPrompt_44A4FC(uint8_t level, int unusedArg)
{
    int craftMask;
    char *primaryLabel;
    size_t len1;
    size_t len2;
    int yOffset;
    char *blastersName;
    char *defenseLabel;
    char *shieldName;
    char *shieldPrefix;
    char *blasterPrefix;
    int craftCount;
    uint8_t i;
    char buffer[256];

    (void)unusedArg;
    craftCount = 0;
    craftMask = game_GetLevelCraftMask_43D04A(level);
    SL_CLEAR_BYTE1_BIT0(craftMask);
    for ( i = 0; i < 9u; ++i )
    {
        if ( ((1 << i) & craftMask) != 0 )
            ++craftCount;
    }
    if ( (loadsave_Flags_70423C[0] & 0x400) != 0 )
        blasterPrefix = text_GetString_48CD2A(FRONT_STR_ADVANCED);
    else
        blasterPrefix = selectLevel_EmptyStr0_649270;
    primaryLabel = text_GetString_48CD2A(FRONT_STR_PRIMARY_WPN);
    sprintf(buffer, "%s%s", primaryLabel, blasterPrefix);
    defenseLabel = text_GetString_48CD2A(FRONT_STR_DEFENSE);
    blastersName = text_GetString_48CD2A(FRONT_STR_PRI_LASER);
    len1 = strlen(buffer);
    sprintf(&buffer[len1], "%s\n%s", blastersName, defenseLabel);
    if ( (loadsave_Flags_70423C[0] & 0x20000) != 0 )
        shieldPrefix = text_GetString_48CD2A(FRONT_STR_ADVANCED);
    else
        shieldPrefix = selectLevel_EmptyStr1_649274;
    shieldName = text_GetString_48CD2A(FRONT_STR_SHIELD);
    len2 = strlen(buffer);
    sprintf(&buffer[len2], "%s%s", shieldPrefix, shieldName);
    /* y = (craftCount != 1) ? -48 : -3 (neg / sbb / and 0xD3 / add -3). */
    yOffset = -(craftCount != 1);
    yOffset = (yOffset & ~0xFF) | ((yOffset & 0xD3) & 0xFF);
    fonts_SetupLayer_43432A(2u, buffer, 1u, -320, (int16_t)(yOffset - 3));
    fonts_SetLayerColor_433C82(2u, 1u, &selectLevel_ForegroundColor_5F24D4);
}

//----- (0044A6BC) --------------------------------------------------------
/** @brief Drive the prompt glyph sounds and the mission preview voice line.
 *  Original: select_level.c */
void __cdecl selectLevel_UpdatePreviewAudio_44A6BC(float dt)
{
    double timer;
    uint16_t lineIds[2];

    lineIds[0] = 0;
    lineIds[1] = 0xFFFF;
    switch ( fonts_UpdateGlyph_4351EF(selectLevel_PromptGlyph_649128, dt) )
    {
        case 1:
            if ( !selectLevel_Queue_6491C0 )
            {
                lineIds[0] = (uint16_t)(selectLevel_CurrLevel_6490BC + 633);
                selectLevel_Queue_6491C0 = queue_Create_43E9A0(lineIds, 0.69999999f, 110);
                selectLevel_PreviewCueFired_6491A0 = 1;
                selectLevel_PreviewReplayTimer_649070 = -10.0f;
            }
            selectLevel_GlyphCueVoice_5F24E0 = snd_KeyOnPageLocked_58EE59(67, 50, 0x40u);
            break;
        case 2:
            snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
            selectLevel_GlyphCueVoice_5F24E0 = (unsigned int)-1;
            break;
        case 3:
            if ( selectLevel_Queue_6491C0 )
                queue_RequestStop_43EC20(selectLevel_Queue_6491C0);
            snd_BroadcastKeyOffLocked_58F878(selectLevel_GlyphCueVoice_5F24E0);
            goto LABEL_9;
        case 4:
LABEL_9:
            snd_KeyOnPageLocked_58EE59(66, 85, 0x40u);
            break;
        default:
            break;
    }
    if ( selectLevel_State_6491BC == SELECTLEVEL_PREVIEW_IDLE )
    {
        /* The unrounded difference feeds the > -5.0f test; the < 0.0f test
         * reloads the stored float. */
        timer = (double)selectLevel_PreviewReplayTimer_649070 - (double)dt;
        selectLevel_PreviewReplayTimer_649070 = (float)timer;
        if ( timer > -5.0
          && selectLevel_PreviewReplayTimer_649070 < 0.0f
          && !selectLevel_PreviewCueFired_6491A0
          && !selectLevel_Queue_6491C0
          && selectLevel_Phase_6491B4 != SELECTLEVEL_PHASE_COMMIT )
        {
            lineIds[0] = (uint16_t)(selectLevel_CurrLevel_6490BC + 633);
            selectLevel_Queue_6491C0 = queue_Create_43E9A0(lineIds, 0.69999999f, 110);
            selectLevel_PreviewCueFired_6491A0 = 1;
            selectLevel_PreviewReplayTimer_649070 = -10.0f;
        }
    }
}

//----- (0044A855) --------------------------------------------------------
/** @brief Create the medal icon and left / right marker text layers on font 0.
 *  Original: select_level.c */
void __cdecl selectLevel_SetupMedalLayers_44A855(uint8_t unusedLevel)
{
    layer *activeMedal;
    layer *inactiveMedal;
    uint8_t i;

    (void)unusedLevel;
    fonts_SetupLayer_43432A(0, XX_5F299C, 6u, -320, 114);
    fonts_SetupLayer_43432A(0, XX_5F29A0, 9u, -320, 114);
    fonts_SetLayerScale_434073(0, 6u, 1.0f);
    fonts_SetLayerScale_434073(0, 9u, 1.0f);
    activeMedal = fonts_GetLayer_434254(0, 6u);
    layers_SetPriority_43A9D7(selectLevel_LayerPool_6486D8, activeMedal, 0x19u);
    inactiveMedal = fonts_GetLayer_434254(0, 9u);
    layers_SetPriority_43A9D7(selectLevel_LayerPool_6486D8, inactiveMedal, 0x19u);
    fonts_SetupLayer_43432A(0, asc_5F29A4, 4u, -320, 118);
    fonts_SetupLayer_43432A(0, asc_5F29A8, 7u, -320, 118);
    fonts_SetupLayer_43432A(0, asc_5F29AC, 5u, -320, 118);
    fonts_SetupLayer_43432A(0, asc_5F29B0, 8u, -320, 118);
    for ( i = 4; i < 0xAu; ++i )
    {
        fonts_SetLayerAlpha_433D0E(0, i, 0);
        fonts_SetLayerColor_433C82(0, i, &selectLevel_ForegroundColor_5F24D4);
        fonts_SetLayerScale_434073(0, i, 1.0f);
    }
}

//----- (0044A9AA) --------------------------------------------------------
/** @brief Per-frame placement and fading of the medal icons and the left / right markers around the
 *  mission title.
 *  Original: select_level.c */
void __cdecl selectLevel_UpdateMedalLayers_44A9AA(uint8_t currentLevel, uint8_t prevLevel, float blend)
{
    uint8_t prevArrowA;
    uint8_t nextArrowA;
    uint8_t prevArrowI;
    uint8_t nextArrowI;
    double nextPulseI;
    double prevPulseI;
    int inactiveTitleAlpha;
    uint16_t inactiveMatId;
    double nextPulseA;
    double prevPulseA;
    int activeTitleAlpha;
    uint16_t activeMatId;
    int nextUnlocked;
    layer *activeTitle;
    layer *inactiveTitle;
    int16_t activeRightX;
    int16_t inactiveRightX;
    int16_t activeLeftX;
    int16_t inactiveLeftX;
    layer *activeMedal;
    layer *inactiveMedal;
    uint8_t activeAlpha;
    uint8_t inactiveAlpha;

    nextUnlocked = ((1 << (currentLevel + 1)) & selectLevel_AvailableLevelsMask_6491A4) != 0;
    activeTitle = fonts_GetInstanceActiveLayer_434D59(selectLevel_TitleInstance_64919C);
    activeLeftX = activeTitle->offsets->x - 34;
    activeRightX = activeTitle->offsets[activeTitle->xTileCount - 1].x + 28;
    fonts_GetLayer_434254(0, 4u)->offsets->x = activeLeftX + 2;
    fonts_GetLayer_434254(0, 5u)->offsets->x = activeRightX - 2;
    activeMedal = fonts_GetLayer_434254(0, 6u);
    if ( title_medalCounts_70494C[currentLevel] )
        activeMatId = fonts_GetAlphaMatId_435FE9(0, title_medalCounts_70494C[currentLevel] + 1);
    else
        activeMatId = (uint16_t)-1;
    activeMedal->layerMap[1] = activeMatId;
    *activeMedal->layerMap = activeMatId;
    activeMedal->offsets->x = activeLeftX - 2;
    activeMedal->offsets[1].x = activeRightX - 7;
    if ( activeTitle->color.a == 255 )
        activeTitleAlpha = 254;
    else
        activeTitleAlpha = activeTitle->color.a;
    activeAlpha = (uint8_t)(int32_t)((double)activeTitleAlpha * (double)blend);
    fonts_SetLayerAlpha_433D0E(0, 6u, activeAlpha);
    layers_SetVisible_43A922(selectLevel_LayerPool_6486D8, activeMedal, *activeMedal->layerMap != 0xFFFF);
    if ( currentLevel )
    {
        prevPulseA = (sin((double)selectLevel_ScrollAccum_6491CC / 9.0) * 0.5 + 0.5) * (double)activeAlpha;
        prevArrowA = (uint8_t)(int32_t)(prevPulseA);
    }
    else
    {
        prevArrowA = (uint8_t)(int32_t)(0.0);
    }
    fonts_SetLayerAlpha_433D0E(0, 4u, prevArrowA);
    if ( nextUnlocked )
    {
        nextPulseA = (sin((double)selectLevel_ScrollAccum_6491CC / 9.0) * 0.5 + 0.5) * (double)activeAlpha;
        nextArrowA = (uint8_t)(int32_t)(nextPulseA);
    }
    else
    {
        nextArrowA = (uint8_t)(int32_t)(0.0);
    }
    fonts_SetLayerAlpha_433D0E(0, 5u, nextArrowA);
    inactiveTitle = fonts_GetInstanceInactiveLayer_434D81(selectLevel_TitleInstance_64919C);
    inactiveLeftX = inactiveTitle->offsets->x - 34;
    inactiveRightX = inactiveTitle->offsets[inactiveTitle->xTileCount - 1].x + 28;
    fonts_GetLayer_434254(0, 7u)->offsets->x = inactiveLeftX + 2;
    fonts_GetLayer_434254(0, 8u)->offsets->x = inactiveRightX - 2;
    inactiveMedal = fonts_GetLayer_434254(0, 9u);
    if ( title_medalCounts_70494C[prevLevel] )
        inactiveMatId = fonts_GetAlphaMatId_435FE9(0, title_medalCounts_70494C[prevLevel] + 1);
    else
        inactiveMatId = (uint16_t)-1;
    inactiveMedal->layerMap[1] = inactiveMatId;
    *inactiveMedal->layerMap = inactiveMatId;
    inactiveMedal->offsets->x = inactiveLeftX - 2;
    inactiveMedal->offsets[1].x = inactiveRightX - 7;
    if ( inactiveTitle->color.a == 255 )
        inactiveTitleAlpha = 254;
    else
        inactiveTitleAlpha = inactiveTitle->color.a;
    inactiveAlpha = (uint8_t)(int32_t)((double)inactiveTitleAlpha * (double)blend);
    fonts_SetLayerAlpha_433D0E(0, 9u, inactiveAlpha);
    layers_SetVisible_43A922(selectLevel_LayerPool_6486D8, inactiveMedal, *inactiveMedal->layerMap != 0xFFFF);
    if ( currentLevel )
    {
        prevPulseI = (sin((double)selectLevel_ScrollAccum_6491CC / 9.0) * 0.5 + 0.5) * (double)inactiveAlpha;
        prevArrowI = (uint8_t)(int32_t)(prevPulseI);
    }
    else
    {
        prevArrowI = (uint8_t)(int32_t)(0.0);
    }
    fonts_SetLayerAlpha_433D0E(0, 7u, prevArrowI);
    if ( nextUnlocked )
    {
        nextPulseI = (sin((double)selectLevel_ScrollAccum_6491CC / 9.0) * 0.5 + 0.5) * (double)inactiveAlpha;
        nextArrowI = (uint8_t)(int32_t)(nextPulseI);
    }
    else
    {
        nextArrowI = (uint8_t)(int32_t)(0.0);
    }
    fonts_SetLayerAlpha_433D0E(0, 8u, nextArrowI);
}
