/**
 * @file scroller_briefing.c
 * @brief The mission-briefing frame-loop driver: planet backdrop, receding
 *        STAR WARS logo, text crawl, hyperspace lift and squadron fly-in,
 *        played before the first mission of each of the four chapters.
 *
 * The helpers this drives live in scroller.c; the data it walks lives in
 * scroller_globals.c.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdio.h>   /* sprintf */

#include "internal/scroller_internal.h"

void __cdecl scroller_BeginBriefing_43EC30(uint8_t playerIdx, uint8_t crawlIdx)
{
    struct layer          *planetLayer;
    double                 logoZCalc;
    double                 fogCalc;
    double                 warpCalc;
    double                 cameraYCalc;
    double                 planetYCalc;
    int16_t                planetYInt;
    double                 revealCalc;
    struct layer          *planetLayer2;
    float                  logoSx;
    float                  logoSy;
    float                  cullRadius;
    float                  logoSz;
    float                  logoTz;
    float                  alphaHi;
    float                  alphaClamped;
    float                  planetLift;
    math_matrix4x3        *logoMatrix;
    math_vec3              fxEye;
    float                  flyScale;
    float                  flyAlpha;
    math_matrix4x3        *flyMatrix;
    uint8_t                state;
    float                  elapsed;
    struct hal_scene_node  textNode;
    int                    postLogoFrames;
    float                  cameraY;
    float                  scrollSpeed;
    uint8_t                cuePlayed;
    uint8_t                i;
    float                  textY;
    float                  logoZ;
    float                  revealTime;
    float                  fogDensity;
    struct backdrop       *planet;
    uint8_t                skipPressed;
    float                  textHeight;
    char                   planetName[32];
    float                  fogStart;
    float                  deltaTime;
    uint8_t                logoVisible;
    uint8_t                revealDone;
    float                  warpT;
    float                  planetY;
    struct hal_scene_node *logoNode;

    scroller_SetupCamera_43F809();
    sprintf(planetName, "planet_%d", crawlIdx);
    planet = backdrop_LoadFromJPEG_427070(planetName, 2, 64, 32, 0, game_ThreadIndex_704FF0);
    if (!planet)
        _assert(PLANET_5F162C, SCROLLER_C_5F15F8, 189);
    backdrop_SetPosition_4283A9(planet, -320, 150);
    planetLayer = backdrop_GetLayer_42839E(planet);
    layers_Insert_43A665(scroller_layersPool_647D24, planetLayer, 0xAu);
    object_InitDirectory_46F820();
    object_LoadModel_46FA6C(FRONTEND_STARWARS_STARWARS_PATH_5F1634, 0, 0, 0);
    scroller_RegisterCraftAsset_4411CF(crawlIdx);
    scroller_BuildScene_440B40(crawlIdx);
    texAnim_AllocTable_48C380(4);
    craftFx_LoadMaterialFromPath_414850((char *)FRONTEND_REF_TM_PATH_5F1650);
    textHeight = scroller_BuildTextRows_43F965(crawlIdx, &textNode);
    textY = -5.0f;
    /* Crawl speed scales with the text height (1.2 per row). */
    scrollSpeed = textHeight / 28.799999f * 1.05f;
    fogDensity = 1.1f;
    fogStart = 15.0f;
    logoVisible = 1;
    /* Logo distance; the logo node uses 0.2 * logoZ. */
    logoZ = 10.6f;
    postLogoFrames = 0;
    elapsed = 0.0f;
    cameraY = 0.0f;
    warpT = 0.0f;
    revealTime = 0.0f;
    cuePlayed = 0;
    state = 0;
    scroller_InitAudio_4403D6(crawlIdx);
    while (1)
    {
        deltaTime = (float)game_CalcDeltaTime_43D4FB();
        elapsed = elapsed + deltaTime;
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        revealDone = 0;
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        scroller_camera_6480C8.sceneRoot = 0;
        scroller_camera_6480C8.overlayPass1 = layers_BuildRenderList_43AA6F(scroller_layersPool_647D24);
        /* Camera matrix; the returned matrix is ignored here. */
        scroller_SetTextPerspective_43F921(cameraY);
        scroller_UpdateAudio_44089D(deltaTime, cameraY, crawlIdx);

        /* Link the STAR_WARS object's scene node: instance part0 at +0x0C
         * (sibling links at +0x0C / +0x10, matrix at +0x28) is laid out as a
         * hal_scene_node. */
        {
            struct hal_scene_node *starWarsNode =
                (struct hal_scene_node *)&scroller_objs_647D58[0].Inst->part0;
            starWarsNode->nextSibling = scroller_camera_6480C8.sceneRoot;
            if (scroller_camera_6480C8.sceneRoot)
                starWarsNode->nextSibling->prev_scene_node = (struct hal_scene_node **)starWarsNode;
            starWarsNode->prev_scene_node = 0;
            scroller_camera_6480C8.sceneRoot = starWarsNode;
        }
        hal_SetClearEnabled_56EA90(1u);
        hal_BuildViewportCommands_56D110(&scroller_camera_6480C8);
        hal_FlushPass_56E330();
        scroller_camera_6480C8.sceneRoot = 0;
        scroller_camera_6480C8.overlayPass1 = layers_BuildRenderList_43AA6F(scroller_backdropFadePool_647D20);
        switch (state)
        {
            case 0u:
                /* Text node intro pose, then fall into state 1. */
                math_SetIdentityWithTranslation_5685B0(&textNode.localTransform, 0.60000002f, textY, 4.1999998f);
                math_RotateMatrixX_5686B0(&textNode.localTransform, -72.0f);
                math_TranslateMatrix_568580(&textNode.localTransform, 0.0f, -0.12f, 0.0f);
                textNode.nextSibling = scroller_camera_6480C8.sceneRoot;
                if (scroller_camera_6480C8.sceneRoot)
                    textNode.nextSibling->prev_scene_node = (struct hal_scene_node **)&textNode;
                textNode.prev_scene_node = 0;
                scroller_camera_6480C8.sceneRoot = &textNode;
                state = 1;
                goto LABEL_10;
            case 1u:
LABEL_10:
                /* Logo recedes; compares the unrounded sum. */
                logoZCalc = (double)deltaTime * 10.0f + logoZ;
                logoZ = (float)logoZCalc;
                if (logoZCalc > 140.0f)
                {
                    fogStart = 15.0f;
                    fogDensity = 1.5f;
                    logoVisible = 0;
                    state = 2;
                }
                /* test ah,41h: past 90 (not NaN) the crawl scrolls */
                if (!(logoZ > 90.0f))
                    break;
                textY = textY - deltaTime * scrollSpeed / 1.65f;
LABEL_18:
                math_SetIdentityWithTranslation_5685B0(&textNode.localTransform, 0.2f, textY, 4.1999998f);
                math_RotateMatrixX_5686B0(&textNode.localTransform, -72.0f);
                math_TranslateMatrix_568580(&textNode.localTransform, 0.0f, -0.12f, 0.0f);
                textNode.nextSibling = scroller_camera_6480C8.sceneRoot;
                if (scroller_camera_6480C8.sceneRoot)
                    textNode.nextSibling->prev_scene_node = (struct hal_scene_node **)&textNode;
                textNode.prev_scene_node = 0;
                scroller_camera_6480C8.sceneRoot = &textNode;
                break;
            case 2u:
                textY = textY - deltaTime * scrollSpeed / 1.65f;
                /* After 82.5 s (not NaN): thicken the fog. */
                if (!(elapsed > 82.5f))
                    goto LABEL_18;
                fogCalc = (double)deltaTime / 2.0f + fogDensity;
                fogDensity = (float)fogCalc;
                /* test ah,1: density >= 2.5 (not NaN), compared unrounded */
                if (!(fogCalc >= 2.5f))
                    goto LABEL_18;
                /* No text this frame. */
                state = 3;
                break;
            case 3u:
                /* Hyperspace lift. */
                warpCalc = (double)deltaTime / 4.0f + warpT;
                warpT = (float)warpCalc;
                if (warpCalc > 1.0f)
                    warpT = 1.0f;
                cameraYCalc = (double)math_SmoothStep_43D9C4(warpT) * 5.0f;
                cameraY = (float)cameraYCalc;
                /* cameraY > 2.1 (not NaN, unrounded product) */
                if (!(cameraYCalc > (double)2.0999999f))
                    planetLift = 0.0f;
                else
                    planetLift = (float)(((double)cameraY - (double)2.0999999f) * 128.0f / (double)2.9000001f);
                planetYCalc = (double)150.0f - (double)planetLift;
                /* Dead store; ftol converts the unrounded difference. */
                planetY = (float)planetYCalc;
                (void)planetY;
                planetYInt = (int16_t)(long)planetYCalc;
                backdrop_SetPosition_4283A9(planet, -320, planetYInt);
                if (warpT == 1.0f)
                {
                    fogDensity = 1.5f;
                    fogStart = 20.0f;
                    scroller_UncacheObjectChain_4402CB(&textNode);
                    state = 4;
                }
                break;
            case 4u:
                /* Squadron fly-in. */
                revealCalc = (double)revealTime + deltaTime;
                revealTime = (float)revealCalc;
                if (revealCalc > 0.30000001f && !cuePlayed)
                {
                    snd_KeyOnPageLocked_58EE59(37, 115, 0x40u);
                    cuePlayed = 1;
                }
                for (i = 0; i < (int)scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
                {
                    flyScale = 0.0125f;
                    flyMatrix = &scroller_flyObjs_647DC8[i].Inst->part0.matrix;
                    scroller_flyObjs_647DC8[i].alpha = deltaTime / 7.0f + scroller_flyObjs_647DC8[i].alpha;
                    if (scroller_flyObjs_647DC8[i].alpha > 0.98000002f)
                        revealDone = 1;
                    /* Integer-mov copy; clamp below: < 0 or NaN -> 0, > 1 -> 1. */
                    memcpy(&flyAlpha, &scroller_flyObjs_647DC8[i].alpha, sizeof(flyAlpha));
                    if (flyAlpha >= 0.0f)
                    {
                        if (flyAlpha <= 1.0f)
                        {
                            alphaHi = flyAlpha;
                        }
                        else
                        {
                            flyAlpha = 1.0f;
                            alphaHi = 1.0f;
                        }
                        alphaClamped = alphaHi;
                    }
                    else
                    {
                        alphaClamped = 0.0f;
                    }
                    flyAlpha = alphaClamped;
                    math_SetScaleMatrix_568670(flyMatrix, flyScale, flyScale, flyScale);
                    mathUtility_ComputeSplineFollowOrientation_43D62A(
                        &scroller_flyObjs_647DC8[i].routeSpline,
                        &scroller_flyObjs_647DC8[i].routeOrigin,
                        &scroller_flyObjs_647DC8[i].posCurrent,
                        &scroller_flyObjs_647DC8[i].eulerAngles,
                        4.0f,
                        flyScale,
                        flyAlpha);
                    math_RotateMatrixZ_568870(flyMatrix, scroller_flyObjs_647DC8[i].eulerAngles.z);
                    math_RotateMatrixX_5686B0(flyMatrix, scroller_flyObjs_647DC8[i].eulerAngles.x);
                    math_RotateMatrixY_568790(flyMatrix, scroller_flyObjs_647DC8[i].eulerAngles.y);
                    scroller_flyObjs_647DC8[i].posCurrent.x = scroller_flyObjs_647DC8[i].posCurrent.x + 0.625f;
                    scroller_flyObjs_647DC8[i].posCurrent.y = scroller_flyObjs_647DC8[i].posCurrent.y + 1.375f;
                    math_TranslateMatrix_568580(
                        flyMatrix,
                        scroller_flyObjs_647DC8[i].posCurrent.x,
                        scroller_flyObjs_647DC8[i].posCurrent.y,
                        scroller_flyObjs_647DC8[i].posCurrent.z);
                    cullRadius = scroller_flyObjs_647DC8[i].Inst->header.modelData->boundingRadius * flyScale;
                    object_QueueIfVisible_4715B2(
                        (struct hal_scene_view *)&scroller_camera_6480C8,
                        &scroller_flyObjs_647DC8[i].Inst->header,
                        &scroller_flyObjs_647DC8[i].posCurrent,
                        cullRadius);
                    fxEye.x = 0.0f;
                    fxEye.y = cameraY;
                    fxEye.z = 0.0f;
                    craftFx_TickGlowAndVapor_4153E0(scroller_flyObjs_647DC8[i].craftFx, &fxEye, 6.0f);
                }
                break;
            default:
                break;
        }
        if (logoVisible == 1)
        {
            /* STARWARS_LOGO instance node matrix (instance + 0x28). */
            logoMatrix = &scroller_objs_647D58[1].Inst->part0.matrix;
            memcpy(&scroller_objs_647D58[1].translate.z, &logoZ, sizeof(logoZ));   /* integer-mov copy */
            logoSz = scroller_objs_647D58[1].scale.z * 0.2f;
            logoSy = scroller_objs_647D58[1].scale.y * 0.2f;
            logoSx = scroller_objs_647D58[1].scale.x * 0.2f;
            math_SetScaleMatrix_568670(logoMatrix, logoSx, logoSy, logoSz);
            math_RotateMatrixX_5686B0(logoMatrix, scroller_objs_647D58[1].rotation.x);
            math_RotateMatrixY_568790(logoMatrix, scroller_objs_647D58[1].rotation.y);
            math_RotateMatrixZ_568870(logoMatrix, scroller_objs_647D58[1].rotation.z);
            logoTz = scroller_objs_647D58[1].translate.z * 0.2f;
            math_TranslateMatrix_568580(
                logoMatrix,
                scroller_objs_647D58[1].translate.x,
                scroller_objs_647D58[1].translate.y,
                logoTz);
            logoNode = (struct hal_scene_node *)&scroller_objs_647D58[1].Inst->part0;
            logoNode->nextSibling = scroller_camera_6480C8.sceneRoot;
            if (scroller_camera_6480C8.sceneRoot)
                logoNode->nextSibling->prev_scene_node = (struct hal_scene_node **)logoNode;
            logoNode->prev_scene_node = 0;
            scroller_camera_6480C8.sceneRoot = logoNode;
        }
        else
        {
            if (++postLogoFrames == 4)
            {
                /* 4th frame after the logo went off. */
                object_DisposeInstance_4710E0(&scroller_objs_647D58[1].Inst->header);
                scroller_objs_647D58[1].Inst = 0;
            }
            if (postLogoFrames == 8)
            {
                /* 8th frame: show the planet layer. */
                planetLayer2 = backdrop_GetLayer_42839E(planet);
                layers_SetVisible_43A922(scroller_layersPool_647D24, planetLayer2, 1);
            }
        }
        hal_SetFog_56E9E0(0, 0, 0, fogStart, fogDensity);
        hal_SetClearEnabled_56EA90(0);
        hal_BuildViewportCommands_56D110(&scroller_camera_6480C8);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
        game_PollScreenshotKey_475037();
        /* Result stored in skipPressed, then overwritten with 1. */
        game_HasSeenCutscene_43BC6F((uint8_t)(crawlIdx + 1));
        skipPressed = 1;
        /* Skip combo. */
        skipPressed = (input_GetButtonsPressed_43E4BE(playerIdx) & 0x9000) != 0;
        if (backdrop_FadeIn_42896B(scroller_backdropFadePool_647D20, &scroller_camera_6480C8, deltaTime))
            break;
        if ((skipPressed || revealDone) && !backdrop_IsActive_42895A())
        {
            /* Skip or fly-in done, no fade running: fade out song and screen. */
            snd_PageSetVolumeLocked_594EE1(0, 0x12Cu, scroller_audioConfig_648008.pageHandle, 1);
            snd_SendCommand_5933DA(0, 0x12Cu, 0xFEu);
            backdrop_Init_428856(scroller_backdropFadePool_647D20, &scroller_camera_6480C8, 16.0f);
        }
    }
    snd_StopAll_592E45();
    while (!(uint8_t)snd_PollMixer_593788())
        ;
    hal_WaitForIdle_56E7C0();
    /* The binary also pushes &scroller_camera_6480C8 (unused by the callee). */
    backdrop_Shutdown_4289F1(scroller_backdropFadePool_647D20);
    /* The binary also pushes planet (unused by the callee). */
    backdrop_FreeId_42838D();
    /* The binary also pushes crawlIdx (unused by the callee). */
    scroller_TickShareSnd_440B36();
    scroller_DisposeObjects_44112F(crawlIdx);
    scroller_FreeObjectChain_4402F4(&textNode);
    scroller_FreeResources_43F8EF();
    game_MarkCutsceneSeen_43BCAA((uint8_t)(crawlIdx + 1));
}
