/**
 * @file title_craftfly.c
 * @brief Faithful 1:1 ports of the main-menu decorative fly-by craft
 *        animation (title.c, the extras/music-room screen).
 *
 * Covers:
 *   - title_AllocCraft_45C9B9    (allocate + seed fly-by state, preload
 *                                 the 18 craft model templates)
 *   - title_CraftAnimation_45CA82(per-frame 3-state stepper: fade-in /
 *                                 cruise / despawn+respawn; prepends the
 *                                 craft scene-node chain to the caller's
 *                                 scene-root accumulator)
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\frontend\title.c
 */

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "title_internal.h"

#include "title/title_splash.h"   /* title_BuildCraftTransforms_447483, struct hob_node */
#include "math/matrix.h"          /* math_SetIdentity / Scale / Rotate / Translate / SetIdentityWithTranslation */
#include "math/misc.h"            /* math_BuildPoseFromMatrix4x3_46F44C, math_SmoothStep_43D9C4 */
#include "hal/command.h"          /* hal_ClearCacheRef_56E960 */
#include "game/game.h"            /* title_ScreenElapsed_64A978 */

/* object_part / object_instance_hdr / object_simple_instance / hal_object:
 * object/object_types.h; sfxHolger_glow_anim: sfxHolger/sfxHolger_types.h
 * (both via title_internal.h). */

/* title_flyby (80 B, typelib title_flyby) -- fly-by-craft animation state. */
struct title_flyby {
    uint8_t                        state;       /* +0x00 (0 fade-in / 1 cruise / 2 despawn). */
    uint8_t                        craftIndex;  /* +0x01 (0..17 into title_FlybyCraftTable). */
    char                           _pad02[2];   /* +0x02. */
    float                          timer;       /* +0x04. */
    float                          spawnPhase;  /* +0x08. */
    float                          rotPhase;    /* +0x0C. */
    struct object_simple_instance *modelHandle; /* +0x10. */
    void                          *animHandle;  /* +0x14 (craftFx_state *). */
    struct sfxHolger_glow_anim     animContext; /* +0x18 (56 B, ends +0x50). */
};

_Static_assert(sizeof(struct title_flyby) == 0x50, "title_flyby must be 80 bytes");
_Static_assert(sizeof(struct title_scene_view) == 0x4C, "title_scene_view must be 76 bytes");

/* ------------------------------------------------------------------ */
/*  Cross-lib callees resolved at the final exe link (gsys / object /  */
/*  craftFx / sfxHolger / soundBoxes are not on title.lib's include    */
/*  path -- declared here with their faithful binary signatures, like  */
/*  title_scene.c's cross-lib externs). animHandle stays void* per the */
/*  title_flyby layout; craftFx_AllocState really returns craftFx_state*.*/
/* ------------------------------------------------------------------ */
extern void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
extern void  __stdcall gsys_free_584960(void *ptr);
extern void  __cdecl   sfx_InitAll_4876F2(void);
extern void  __cdecl   object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
extern void  __cdecl   sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                                       struct object_simple_instance *inst, float dt);
extern void  __cdecl   sfxHolger_RenderGlowAnchor_481D18(struct sfxHolger_glow_anim *animSub,
                                                         struct object_instance_hdr *inst,
                                                         struct hal_scene_view *view);
extern void  __cdecl   sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                       struct object_simple_instance *inst);

/* Model-name string constants (0x5F4D4C / 0x5F4D58 / 0x5F4D64). */
static const char IMP_SHUTTLE_5F4D4C[] = "imp_shuttle";
static const char WNGROT_A_5F4D58[]    = "wngrot_a";
static const char WNGROT_B_5F4D64[]    = "wngrot_b";

/* ------------------------------------------------------------------ */
/*  title_AllocCraft_45C9B9 (0x45C9B9)                                 */
/* ------------------------------------------------------------------ */

/** @brief Allocate + seed the decorative fly-by-craft animation state and preload the 18 craft model
 *  templates.
 *  Original: title.c */
struct title_flyby *title_AllocCraft_45C9B9(void)
{
    struct title_flyby *mb;
    uint8_t i;

    mb = (struct title_flyby *)gsys_Malloc_5846F0(0x50u, 0);
    if (!mb)
        assert(0 && "title_AllocCraft: mb != NULL"); /* MB_5F4D08 / TITLE.C:7503 */
    memset(mb, 0, 0x50u);
    for (i = 0; i < 0x12u; ++i)
        object_LoadModel_46FA6C(title_FlybyCraftTable_5F3290[i].modelPath, NULL, 0, 0);
    sfx_InitAll_4876F2();
    mb->state = 2;
    mb->craftIndex = (uint8_t)(rand() % 18);
    mb->timer = 0.0f;
    mb->spawnPhase = 0.0f;
    mb->modelHandle = 0;
    return mb;
}

/* ------------------------------------------------------------------ */
/*  title_CraftAnimation_45CA82 (0x45CA82)                             */
/* ------------------------------------------------------------------ */

/** @brief Per-frame stepper for the decorative fly-by craft on the main menu / extras screen.
 *  Original: title.c */
void title_CraftAnimation_45CA82(struct hal_scene_node **sceneRootLink,
                                 struct title_flyby *mb, float masterAlpha, float dt)
{
    float X;
    float v6;
    float v7;
    uint8_t state;
    struct math_matrix4x3 *p_matrix;
    float sx;
    struct object_part *partA;
    struct object_part *partB;
    struct hob_node *outMeshdef0Ptr;
    struct hob_node *outScenePtr;
    struct math_vec3 cameraOrigin;
    int v16;
    struct math_matrix4x3 m;

    for (v16 = 0; v16 < 4; ++v16)
    {
        title_LightListScratch_649790[v16] = 0;
        title_SceneView_6497A8.lightList[v16] = &title_LightListScratch_649790[v16];
    }
    title_SceneView_6497A8.sceneRoot = (struct hal_scene_node *)sceneRootLink;
    title_SceneView_6497A8.cacheRefPtr = &title_SceneCacheRef_64A9D0;
    math_SetIdentity_568550(&m);
    math_BuildPoseFromMatrix4x3_46F44C((math_pose *)&title_SceneView_6497A8.cameraXform, &m);
    title_FlybyNode_64A830.firstChild = 0;      /* dword_64A83C */
    title_FlybyNode_64A830.field_08 = 0;        /* dword_64A838 */
    title_FlybyNode_64A830.prev_scene_node = 0; /* dword_64A834 */
    title_FlybyNode_64A830.nextSibling = 0;     /* dword_64A830 */
    title_FlybyNode_64A830.field_14 = 0;        /* dword_64A844 */
    /* The 0x64A9D0 block is walked by HAL as a hal_object (the decompiler types its
     * first 48 bytes as hal_cache_ref and leaves the remaining 0x14 as a gap). */
    title_FlybyNode_64A830.renderList = (struct hal_object *)&title_SceneCacheRef_64A9D0; /* dword_64A840 */
    math_SetIdentityWithTranslation_5685B0(
        &title_FlybyNode_64A830.localTransform,
        title_SceneView_6497A8.cameraXform.m[0],
        title_SceneView_6497A8.cameraXform.m[1],
        title_SceneView_6497A8.cameraXform.m[2]);
    title_SceneCacheRef_64A9D0.consumerState[2] = 0;
    title_SceneCacheRef_64A9D0.consumerState[1] = 0;
    title_SceneCacheRef_64A9D0.consumerState[0] = 0;
    title_SceneCacheRef_64A9D0.consumerState[3] = 1224736768; /* 131072.0f */
    title_SceneCacheRef_64A9D0.consumerState[4] = 0;
    title_SceneCacheRef_64A9D0.consumerState[6] = 0;
    title_SceneCacheRef_64A9D0.consumerState[5] = 0;
    title_SceneCacheRef_64A9D0.consumerState[8] = 0;
    hal_ClearCacheRef_56E960((struct hal_object *)&title_SceneCacheRef_64A9D0);
    state = mb->state;
    if (mb->state)
    {
        if (state == 1)
        {
            if (mb->animHandle)
            {
                cameraOrigin.x = (float)(cos(title_ScreenElapsed_64A978 * (double)1.1f * (double)3.1415927f / 180.0) * 0.4000000059604645);
                cameraOrigin.y = (float)(sin(title_ScreenElapsed_64A978 * (double)1.3f * (double)3.1415927f / 180.0) * 0.4000000059604645);
                cameraOrigin.z = (float)(sin(title_ScreenElapsed_64A978 * (double)3.1415927f / 180.0) * 0.1000000014901161 + 8.0);
                craftFx_TickGlowAndVapor_4153E0(mb->animHandle, &cameraOrigin, 3.0f);
            }
            if (mb->animContext.typeAndFlags != 255)
            {
                sfxHolger_TickGlowAnchor_481C4E(&mb->animContext, mb->modelHandle, dt);
                sfxHolger_RenderGlowAnchor_481D18(&mb->animContext, &mb->modelHandle->header,
                                                  (struct hal_scene_view *)&title_SceneView_6497A8);
            }
            mb->timer = mb->timer + dt;
            if (mb->timer > 15.0f || (input_GetButtonsPressed_43E4BE(0) & 0x2000) != 0)
                mb->state = 2;
        }
        else if (state == 2)
        {
            mb->spawnPhase = mb->spawnPhase - dt;
            if (mb->spawnPhase < 0.0f)
            {
                if (mb->modelHandle)
                    object_DisposeInstance_4710E0(&mb->modelHandle->header);
                if (mb->animHandle)
                {
                    gsys_free_584960(mb->animHandle);
                    mb->animHandle = 0;
                }
                mb->craftIndex += (rand() & 1) + 1;
                mb->craftIndex %= 18;
                mb->modelHandle = (struct object_simple_instance *)
                    object_LookupAndAllocInstance_4706D7(title_FlybyCraftTable_5F3290[mb->craftIndex].modelName);
                if (!mb->modelHandle)
                    assert(0 && "title_CraftAnimation: mb->Instance != NULL"); /* MB_INSTANCE_5F4D3C / TITLE.C:7600 */
                mb->animHandle = craftFx_AllocState_4155AD(mb->modelHandle);
                if (*((int16_t *)mb->animHandle + 1) < 0)
                {
                    gsys_free_584960(mb->animHandle);
                    mb->animHandle = 0;
                }
                sfxHolger_BindCraftGlows_4815A1(&mb->animContext, mb->modelHandle);
                if (!strcmp(IMP_SHUTTLE_5F4D4C, title_FlybyCraftTable_5F3290[mb->craftIndex].modelName))
                {
                    partA = object_FindPartByName_471C50(&mb->modelHandle->header, WNGROT_A_5F4D58, &outMeshdef0Ptr);
                    partB = object_FindPartByName_471C50(&mb->modelHandle->header, WNGROT_B_5F4D64, &outScenePtr);
                    title_BuildCraftTransforms_447483(partA, partB, outMeshdef0Ptr, outScenePtr, 115.0f);
                }
                mb->spawnPhase = 0.0f;
                mb->timer = 0.0f;
                mb->state = 0;
            }
        }
    }
    else
    {
        mb->spawnPhase = mb->spawnPhase + dt;
        if (mb->spawnPhase > 1.0f)
        {
            mb->spawnPhase = 1.0f;
            mb->state = 1;
        }
    }
    mb->rotPhase = dt * 30.0f + mb->rotPhase;
    if (mb->spawnPhase * masterAlpha > 0.050000001f)
    {
        sx = (float)(math_SmoothStep_43D9C4(mb->spawnPhase)
                     * title_FlybyCraftTable_5F3290[mb->craftIndex].scale * (double)0.2f * masterAlpha);
        p_matrix = &mb->modelHandle->part0.matrix;
        math_SetScaleMatrix_568670(p_matrix, sx, sx, sx);
        math_RotateMatrixY_568790(p_matrix, mb->rotPhase);
        v7 = (float)(sin(title_ScreenElapsed_64A978) * 10.0 + 5.0);
        math_RotateMatrixX_5686B0(p_matrix, v7);
        v6 = (float)(sin(title_ScreenElapsed_64A978 / 2.0) * 2.5);
        math_RotateMatrixZ_568870(p_matrix, v6);
        X = title_FlybyCraftTable_5F3290[mb->craftIndex].yOffset + 0.1f;
        math_TranslateMatrix_568580(p_matrix, 0.0f, X, 7.0f);
        mb->modelHandle->part0.links[0] = *sceneRootLink;
        if (mb->modelHandle->part0.links[0])
            ((struct hal_scene_node *)mb->modelHandle->part0.links[0])->prev_scene_node =
                (struct hal_scene_node **)&mb->modelHandle->part0;
        mb->modelHandle->part0.links[1] = 0;
        *sceneRootLink = (struct hal_scene_node *)&mb->modelHandle->part0;
    }
}
