/**
 * @file scroller_briefing.c
 * @brief The screen before the first mission of each of the four chapters: the logo, the text crawl, the rise of the
 *        camera to the planet and the squadron that flies in.
 *
 * Its parts are in scroller.c, its data in scroller_globals.c.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdio.h> /* sprintf */

#define SCROLLER_FILE "scroller_briefing.c"

#include "internal/scroller_internal.h"

/** Size of the planet picture's tiles and where the picture is. */
#define SCROLLER_PLANET_TILE_WIDTH 64
#define SCROLLER_PLANET_TILE_HEIGHT 32
#define SCROLLER_PLANET_LEFT (-320)
#define SCROLLER_PLANET_TOP 150.0f

/** The logo is drawn at a fifth of its size and distance. */
#define SCROLLER_LOGO_SCALE 0.2f

/** Distance of the logo: at the start, when the text starts to move, and when it disappears; and its speed. */
#define SCROLLER_LOGO_START 10.6f
#define SCROLLER_LOGO_TEXT_START 90.0f
#define SCROLLER_LOGO_END 140.0f
#define SCROLLER_LOGO_SPEED 10.0f

/** Frames after the logo until it is freed, and until the planet is shown. */
#define SCROLLER_FRAMES_TO_FREE_LOGO 4
#define SCROLLER_FRAMES_TO_SHOW_PLANET 8

/** Place of the text in front of the camera, and how far it is tilted back. */
#define SCROLLER_TEXT_START_Y (-5.0f)
#define SCROLLER_TEXT_Z 4.2f
#define SCROLLER_TEXT_TILT (-72.0f)
#define SCROLLER_TEXT_OFFSET_Y (-0.12f)

/** The text moves at its usual speed when it is this high: 24 rows. */
#define SCROLLER_USUAL_TEXT_HEIGHT 28.8f

/** Seconds from the start of the screen until the fog gets thicker, and the density that ends the text. */
#define SCROLLER_TEXT_SECONDS 82.5f
#define SCROLLER_TEXT_END_FOG 2.5f

/** The rise of the camera: its seconds and height, and the height from which the planet moves. */
#define SCROLLER_LIFT_SECONDS 4.0f
#define SCROLLER_LIFT_HEIGHT 5.0f
#define SCROLLER_LIFT_PLANET_START 2.1f
#define SCROLLER_LIFT_PLANET_PIXELS 128.0f

/** The flight of the squadron. */
#define SCROLLER_FLY_SECONDS 7.0f
#define SCROLLER_FLY_END 0.98f
#define SCROLLER_FLY_SCALE 0.0125f
#define SCROLLER_FLY_BANK_GAIN 4.0f
#define SCROLLER_FLY_OFFSET_X 0.625f
#define SCROLLER_FLY_OFFSET_Y 1.375f
#define SCROLLER_FLY_SOUND_SECONDS 0.3f

/** Buttons that end the screen. */
#define SCROLLER_SKIP_BUTTONS 0x9000

/** Steps of the screen, in their order. */
enum scroller_state
{
    SCROLLER_STATE_START = 0, /**< First frame: the text is placed. */
    SCROLLER_STATE_LOGO = 1,  /**< The logo moves away; the text follows. */
    SCROLLER_STATE_TEXT = 2,  /**< Only the text. */
    SCROLLER_STATE_LIFT = 3,  /**< The camera rises and the planet comes into view. */
    SCROLLER_STATE_FLYBY = 4, /**< The squadron flies in. */
};

/** The screen while it runs. */
struct scroller_briefing
{
    uint8_t crawlIdx;
    enum scroller_state state;
    float deltaTime;
    float elapsed;
    struct backdrop *planet;
    struct hal_scene_node textNode;
    float textY;
    float scrollSpeed;
    float fogStart;
    float fogDensity;
    bool isLogoVisible;
    float logoZ;
    int framesWithoutLogo;
    float liftTime; /**< Part of the rise that is done, 0 to 1. */
    float cameraY;
    float flyTime;
    bool isFlySoundStarted;
    bool isFlyDone;
};

/* Puts a node in front of the others of the scene. */
static void scroller_AddSceneNode(struct hal_scene_node *node)
{
    node->nextSibling = scroller_camera_6480C8.sceneRoot;

    if (node->nextSibling)
    {
        node->nextSibling->prev_scene_node = (struct hal_scene_node **)node;
    }

    node->prev_scene_node = 0;
    scroller_camera_6480C8.sceneRoot = node;
}

/* The first part of an instance has the layout of a scene node. */
static struct hal_scene_node *scroller_GetObjectNode(const struct scroller_obj *object)
{
    return (struct hal_scene_node *)&object->Inst->part0;
}

static void scroller_StartBriefing(struct scroller_briefing *briefing, uint8_t crawlIdx)
{
    char planetName[32];
    float textHeight;

    memset(briefing, 0, sizeof(*briefing));
    briefing->crawlIdx = crawlIdx;
    scroller_SetupCamera_43F809();

    sprintf(planetName, "planet_%d", crawlIdx);
    briefing->planet = backdrop_LoadFromJPEG_427070(planetName, 2, SCROLLER_PLANET_TILE_WIDTH,
                                                    SCROLLER_PLANET_TILE_HEIGHT, 0, game_ThreadIndex_704FF0);
    SCROLLER_ASSERT(briefing->planet != NULL);
    backdrop_SetPosition_4283A9(briefing->planet, SCROLLER_PLANET_LEFT, (int16_t)SCROLLER_PLANET_TOP);
    layers_Insert_43A665(scroller_layersPool_647D24, backdrop_GetLayer_42839E(briefing->planet), 10);

    object_InitDirectory_46F820();
    object_LoadModel_46FA6C("frontend/starwars/starwars", 0, 0, 0);
    scroller_RegisterCraftAsset_4411CF(crawlIdx);
    scroller_BuildScene_440B40(crawlIdx);
    texAnim_AllocTable_48C380(4);
    craftFx_LoadMaterialFromPath_414850("frontend/ref_TM");

    textHeight = scroller_BuildTextRows_43F965(crawlIdx, &briefing->textNode);
    briefing->textY = SCROLLER_TEXT_START_Y;
    briefing->scrollSpeed = textHeight / SCROLLER_USUAL_TEXT_HEIGHT * 1.05f;
    briefing->fogStart = 15.0f;
    briefing->fogDensity = 1.1f;
    briefing->isLogoVisible = true;
    briefing->logoZ = SCROLLER_LOGO_START;

    scroller_InitAudio_4403D6(crawlIdx);
}

static void scroller_ShowText(struct scroller_briefing *briefing, float x)
{
    math_matrix4x3 *matrix = &briefing->textNode.localTransform;

    math_SetIdentityWithTranslation_5685B0(matrix, x, briefing->textY, SCROLLER_TEXT_Z);
    math_RotateMatrixX_5686B0(matrix, SCROLLER_TEXT_TILT);
    math_TranslateMatrix_568580(matrix, 0.0f, SCROLLER_TEXT_OFFSET_Y, 0.0f);
    scroller_AddSceneNode(&briefing->textNode);
}

static void scroller_MoveText(struct scroller_briefing *briefing)
{
    briefing->textY = briefing->textY - briefing->deltaTime * briefing->scrollSpeed / 1.65f;
}

static void scroller_UpdateLogo(struct scroller_briefing *briefing)
{
    briefing->logoZ = briefing->deltaTime * SCROLLER_LOGO_SPEED + briefing->logoZ;

    if (briefing->logoZ > SCROLLER_LOGO_END)
    {
        briefing->fogStart = 15.0f;
        briefing->fogDensity = 1.5f;
        briefing->isLogoVisible = false;
        briefing->state = SCROLLER_STATE_TEXT;
    }

    if (briefing->logoZ > SCROLLER_LOGO_TEXT_START)
    {
        scroller_MoveText(briefing);
        scroller_ShowText(briefing, 0.2f);
    }
}

static void scroller_UpdateText(struct scroller_briefing *briefing)
{
    scroller_MoveText(briefing);

    if (briefing->elapsed > SCROLLER_TEXT_SECONDS)
    {
        briefing->fogDensity = briefing->deltaTime / 2.0f + briefing->fogDensity;

        if (briefing->fogDensity >= SCROLLER_TEXT_END_FOG)
        {
            briefing->state = SCROLLER_STATE_LIFT;
            return;
        }
    }

    scroller_ShowText(briefing, 0.2f);
}

static void scroller_UpdateLift(struct scroller_briefing *briefing)
{
    float planetLift = 0.0f;

    briefing->liftTime = briefing->deltaTime / SCROLLER_LIFT_SECONDS + briefing->liftTime;

    if (briefing->liftTime > 1.0f)
    {
        briefing->liftTime = 1.0f;
    }

    briefing->cameraY = math_SmoothStep_43D9C4(briefing->liftTime) * SCROLLER_LIFT_HEIGHT;

    if (briefing->cameraY > SCROLLER_LIFT_PLANET_START)
    {
        planetLift = (briefing->cameraY - SCROLLER_LIFT_PLANET_START) * SCROLLER_LIFT_PLANET_PIXELS /
                     (SCROLLER_LIFT_HEIGHT - SCROLLER_LIFT_PLANET_START);
    }

    backdrop_SetPosition_4283A9(briefing->planet, SCROLLER_PLANET_LEFT, (int16_t)(SCROLLER_PLANET_TOP - planetLift));

    if (briefing->liftTime == 1.0f)
    {
        briefing->fogStart = 20.0f;
        briefing->fogDensity = 1.5f;
        scroller_UncacheObjectChain_4402CB(&briefing->textNode);
        briefing->state = SCROLLER_STATE_FLYBY;
    }
}

static float scroller_ClampToUnit(float value)
{
    if (value < 0.0f)
    {
        return 0.0f;
    }

    return value > 1.0f ? 1.0f : value;
}

/* Moves a craft of the squadron along its route and draws it. */
static void scroller_UpdateFlyObject(struct scroller_briefing *briefing, struct scroller_flyObj *fly)
{
    math_matrix4x3 *matrix = &fly->Inst->part0.matrix;
    math_vec3 camera = {0.0f, briefing->cameraY, 0.0f};

    fly->alpha = briefing->deltaTime / SCROLLER_FLY_SECONDS + fly->alpha;

    if (fly->alpha > SCROLLER_FLY_END)
    {
        briefing->isFlyDone = true;
    }

    math_SetScaleMatrix_568670(matrix, SCROLLER_FLY_SCALE, SCROLLER_FLY_SCALE, SCROLLER_FLY_SCALE);
    mathUtility_ComputeSplineFollowOrientation_43D62A(&fly->routeSpline, &fly->routeOrigin, &fly->posCurrent,
                                                      &fly->eulerAngles, SCROLLER_FLY_BANK_GAIN, SCROLLER_FLY_SCALE,
                                                      scroller_ClampToUnit(fly->alpha));
    math_RotateMatrixZ_568870(matrix, fly->eulerAngles.z);
    math_RotateMatrixX_5686B0(matrix, fly->eulerAngles.x);
    math_RotateMatrixY_568790(matrix, fly->eulerAngles.y);
    fly->posCurrent.x += SCROLLER_FLY_OFFSET_X;
    fly->posCurrent.y += SCROLLER_FLY_OFFSET_Y;
    math_TranslateMatrix_568580(matrix, fly->posCurrent.x, fly->posCurrent.y, fly->posCurrent.z);

    object_QueueIfVisible_4715B2(&scroller_camera_6480C8, &fly->Inst->header, &fly->posCurrent,
                                 fly->Inst->header.modelData->boundingRadius * SCROLLER_FLY_SCALE);
    craftFx_TickGlowAndVapor_4153E0(fly->craftFx, &camera, 6.0f);
}

static void scroller_UpdateFlyby(struct scroller_briefing *briefing)
{
    briefing->flyTime += briefing->deltaTime;

    if (briefing->flyTime > SCROLLER_FLY_SOUND_SECONDS && !briefing->isFlySoundStarted)
    {
        snd_KeyOnPageLocked_58EE59(37, 115, 64);
        briefing->isFlySoundStarted = true;
    }

    for (int i = 0; i < scroller_crawlFlyCount_5F149C[briefing->crawlIdx]; ++i)
    {
        scroller_UpdateFlyObject(briefing, &scroller_flyObjs_647DC8[i]);
    }
}

static void scroller_UpdateState(struct scroller_briefing *briefing)
{
    switch (briefing->state)
    {
        case SCROLLER_STATE_START:
            scroller_ShowText(briefing, 0.6f);
            briefing->state = SCROLLER_STATE_LOGO;
            scroller_UpdateLogo(briefing);
            break;
        case SCROLLER_STATE_LOGO:
            scroller_UpdateLogo(briefing);
            break;
        case SCROLLER_STATE_TEXT:
            scroller_UpdateText(briefing);
            break;
        case SCROLLER_STATE_LIFT:
            scroller_UpdateLift(briefing);
            break;
        case SCROLLER_STATE_FLYBY:
            scroller_UpdateFlyby(briefing);
            break;
    }
}

static void scroller_ShowLogo(const struct scroller_briefing *briefing)
{
    struct scroller_obj *logo = &scroller_objs_647D58[SCROLLER_OBJECT_LOGO];
    math_matrix4x3 *matrix = &logo->Inst->part0.matrix;

    logo->translate.z = briefing->logoZ;
    math_SetScaleMatrix_568670(matrix, logo->scale.x * SCROLLER_LOGO_SCALE, logo->scale.y * SCROLLER_LOGO_SCALE,
                               logo->scale.z * SCROLLER_LOGO_SCALE);
    math_RotateMatrixX_5686B0(matrix, logo->rotation.x);
    math_RotateMatrixY_568790(matrix, logo->rotation.y);
    math_RotateMatrixZ_568870(matrix, logo->rotation.z);
    math_TranslateMatrix_568580(matrix, logo->translate.x, logo->translate.y, logo->translate.z * SCROLLER_LOGO_SCALE);
    scroller_AddSceneNode(scroller_GetObjectNode(logo));
}

/* A few frames after the logo it is freed, and the planet is shown. */
static void scroller_ReplaceLogoByPlanet(struct scroller_briefing *briefing)
{
    struct scroller_obj *logo = &scroller_objs_647D58[SCROLLER_OBJECT_LOGO];

    ++briefing->framesWithoutLogo;

    if (briefing->framesWithoutLogo == SCROLLER_FRAMES_TO_FREE_LOGO)
    {
        object_DisposeInstance_4710E0(&logo->Inst->header);
        logo->Inst = 0;
    }

    if (briefing->framesWithoutLogo == SCROLLER_FRAMES_TO_SHOW_PLANET)
    {
        layers_SetVisible_43A922(scroller_layersPool_647D24, backdrop_GetLayer_42839E(briefing->planet), 1);
    }
}

static void scroller_DrawFrame(struct scroller_briefing *briefing)
{
    glide_sub_573D40();
    hal_BeginFrame_56A210();

    /* First the stars and the planet, then everything else over them. */
    scroller_camera_6480C8.sceneRoot = 0;
    scroller_camera_6480C8.overlayPass1 = layers_BuildRenderList_43AA6F(scroller_layersPool_647D24);
    scroller_SetTextPerspective_43F921(briefing->cameraY);
    scroller_UpdateAudio_44089D(briefing->deltaTime, briefing->cameraY, briefing->crawlIdx);
    scroller_AddSceneNode(scroller_GetObjectNode(&scroller_objs_647D58[SCROLLER_OBJECT_STARS]));
    hal_SetClearEnabled_56EA90(1);
    hal_BuildViewportCommands_56D110(&scroller_camera_6480C8);
    hal_FlushPass_56E330();

    scroller_camera_6480C8.sceneRoot = 0;
    scroller_camera_6480C8.overlayPass1 = layers_BuildRenderList_43AA6F(scroller_backdropFadePool_647D20);
    scroller_UpdateState(briefing);

    if (briefing->isLogoVisible)
    {
        scroller_ShowLogo(briefing);
    }
    else
    {
        scroller_ReplaceLogoByPlanet(briefing);
    }

    hal_SetFog_56E9E0(0, 0, 0, briefing->fogStart, briefing->fogDensity);
    hal_SetClearEnabled_56EA90(0);
    hal_BuildViewportCommands_56D110(&scroller_camera_6480C8);
    hal_EndCommandList_56E780();
    hal_PresentFrame_56E7E0();
}

static void scroller_StartFadeOut(void)
{
    snd_PageSetVolumeLocked_594EE1(0, 300, scroller_audioConfig_648008.pageHandle, 1);
    snd_SendCommand_5933DA(0, 300, 0xFE);
    backdrop_Init_428856(scroller_backdropFadePool_647D20, &scroller_camera_6480C8, 16.0f);
}

static void scroller_EndBriefing(struct scroller_briefing *briefing)
{
    snd_StopAll_592E45();

    while (!(uint8_t)snd_PollMixer_593788())
    {
    }

    hal_WaitForIdle_56E7C0();
    backdrop_Shutdown_4289F1(scroller_backdropFadePool_647D20);
    backdrop_FreeId_42838D();
    scroller_TickShareSnd_440B36();
    scroller_DisposeObjects_44112F(briefing->crawlIdx);
    scroller_FreeObjectChain_4402F4(&briefing->textNode);
    scroller_FreeResources_43F8EF();
    game_MarkCutsceneSeen_43BCAA((uint8_t)(briefing->crawlIdx + 1));
}

void __cdecl scroller_BeginBriefing_43EC30(uint8_t playerIdx, uint8_t crawlIdx)
{
    struct scroller_briefing briefing;
    bool isFadedOut = false;

    scroller_StartBriefing(&briefing, crawlIdx);

    while (!isFadedOut)
    {
        bool isSkipped;

        briefing.deltaTime = game_CalcDeltaTime_43D4FB();
        briefing.elapsed += briefing.deltaTime;
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        scroller_DrawFrame(&briefing);
        game_PollScreenshotKey_475037();

        isSkipped = (input_GetButtonsPressed_43E4BE(playerIdx) & SCROLLER_SKIP_BUTTONS) != 0;
        isFadedOut =
            backdrop_FadeIn_42896B(scroller_backdropFadePool_647D20, &scroller_camera_6480C8, briefing.deltaTime) != 0;

        if (!isFadedOut && (isSkipped || briefing.isFlyDone) && !backdrop_IsActive_42895A())
        {
            scroller_StartFadeOut();
        }
    }

    scroller_EndBriefing(&briefing);
}
