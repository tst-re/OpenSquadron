/**
 * @file world_message.c
 * @brief Message callback of the per-level world (terrain) object: INIT
 *        allocates the world vars block and creates the sky sub-object;
 *        RENDER sets the terrain fog, updates the LOD state, runs the camera
 *        Z-axis motion check, builds the visible tile set and links the
 *        terrain scene node into the secondary render list.
 *
 * world_HandleMessage_4D4FC6, plus the LOD-region markers
 * world_MarkRegionSmooth_4D4C90 / world_MarkRegionHalfStep_4D4E2B.
 *
 * Original source: world.c (D:\Scoundrel\Code\RoguePC\src\world\world.c).
 */

#include "internal/world_internal.h"

/*
 * Message-event codes and the omem flag (values of the message module's
 * message_event_type / message_omem enums; world is a lower layer and does
 * not include the message headers).
 */
#ifndef MSG_EVENT_INIT
#define MSG_EVENT_INIT    1
#endif
#ifndef MSG_EVENT_RENDER
#define MSG_EVENT_RENDER  4
#endif
#ifndef MSG_OMEM_SKIP
#define MSG_OMEM_SKIP     4
#endif

/* ================================================================== */
/*  Local layout mirrors (owners are higher layers or not reachable    */
/*  from world's include path; offsets from the decompiler types)             */
/* ================================================================== */

/**
 * @brief Message object (0x3C B). Original: message_object. Only @c vars
 *        (+0x04) is accessed here.
 */
struct message_object
{
    int (__cdecl *callback)(struct message_object *, uint16_t, void *); /* +0x00 */
    void     *vars;               /* +0x04 per-object vars block */
    math_vec3 *positionPtr;       /* +0x08 */
    void     *target;             /* +0x0C object_simple_instance * */
    void     *aiVars;             /* +0x10 aiSys_AiVars * */
    uint16_t  flagWord;           /* +0x14 message_FlagWord (16-bit) */
    uint16_t  Id;                 /* +0x16 */
    uint8_t   omemSlotIdx;        /* +0x18 */
    uint8_t   type19;             /* +0x19 */
    uint8_t   flag1A;             /* +0x1A */
    uint8_t   num_groups_member;  /* +0x1B */
    uint16_t  groupMembers[16];   /* +0x1C */
};
_Static_assert(sizeof(struct message_object) == 0x3C, "message_object must be 60 bytes");
_Static_assert(offsetof(struct message_object, vars) == 0x04, "message_object.vars must be at +0x04");

/** @brief hal draw object (0x44 B). Original: hal_object. */
struct hal_object
{
    struct hal_object *next;            /* +0x00 */
    struct hal_object *prev;            /* +0x04 */
    struct hal_object *indirectObject;  /* +0x08 */
    uint32_t  flags;                    /* +0x0C material | render flags */
    struct hal_light_node *lightList;   /* +0x10 */
    int       vertexCount;              /* +0x14 */
    int       normalCount;              /* +0x18 */
    float     distance;                 /* +0x1C */
    void     *meshGroupList;            /* +0x20 */
    void     *vertexBuffer;             /* +0x24 */
    void     *normalBuffer;             /* +0x28 */
    uint32_t  cacheFlags;               /* +0x2C */
    int       frameId;                  /* +0x30 */
    void     *solidCmdList;             /* +0x34 */
    void     *transCmdList;             /* +0x38 */
    void     *cachedBlocks;             /* +0x3C */
    void     *cachedDrawList;           /* +0x40 */
};
_Static_assert(sizeof(struct hal_object) == 0x44, "hal_object must be 68 bytes");
_Static_assert(offsetof(struct hal_object, flags) == 0x0C, "hal_object.flags must be at +0x0C");
_Static_assert(offsetof(struct hal_object, meshGroupList) == 0x20, "hal_object.meshGroupList must be at +0x20");
_Static_assert(offsetof(struct hal_object, normalBuffer) == 0x28, "hal_object.normalBuffer must be at +0x28");

/** @brief hal scene-graph node (0x4C B). Original: hal_scene_node. */
struct hal_scene_node
{
    struct hal_scene_node  *nextSibling;      /* +0x00 */
    struct hal_scene_node **prev_scene_node;  /* +0x04 slot that points at this node */
    int                     field_08;         /* +0x08 */
    struct hal_scene_node  *firstChild;       /* +0x0C */
    struct hal_object      *renderList;       /* +0x10 */
    int                     field_14;         /* +0x14 */
    int                     field_18;         /* +0x18 */
    math_matrix4x3          localTransform;   /* +0x1C */
};
_Static_assert(sizeof(struct hal_scene_node) == 0x4C, "hal_scene_node must be 76 bytes");
_Static_assert(offsetof(struct hal_scene_node, renderList) == 0x10, "hal_scene_node.renderList must be at +0x10");
_Static_assert(offsetof(struct hal_scene_node, localTransform) == 0x1C,
               "hal_scene_node.localTransform must be at +0x1C");

/**
 * @brief MSG_EVENT_RENDER payload built by gameLoop_RunMissionLoop_46A3E4
 *        (0x50 B). Original: game_mission_render_payload.
 *
 * cutscene_TickSceneNodes_42A891 passes a cutscene_render_cache * instead;
 * both layouts agree on the only two fields read here (+0x00 camera /
 * sceneView, +0x08 secondary render-list head).
 */
struct game_mission_render_payload
{
    struct hal_scene_view          *camera;               /* +0x00 */
    void                       **renderListBackground; /* +0x04 */
    struct hal_scene_node      **renderListSecondary;  /* +0x08 (decompiler data: void **) */
    void                       **renderListCockpit;    /* +0x0C */
    void                       **renderListHud;        /* +0x10 */
    struct hal_clip_region_list *clipRegionList;       /* +0x14 */
    math_matrix4x3               cameraXform;          /* +0x18 */
    void                        *renderBucket;         /* +0x48 */
    int32_t                      field_4C;             /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 0x50,
               "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, renderListSecondary) == 0x08,
               "game_mission_render_payload.renderListSecondary must be at +0x08");

/**
 * @brief World object vars block (0xE8 B, gsys_Malloc'd in INIT).
 *        Original: world_vars.
 */
struct world_vars
{
    struct hal_scene_node node;            /* +0x00 terrain scene node */
    struct hal_object     drawA;           /* +0x4C draw object, level world material A */
    struct hal_object     drawB;           /* +0x90 draw object, level world material B */
    uint16_t              skyMsgId;        /* +0xD4 sky sub-object message id */
    uint16_t              pad_D6;          /* +0xD6 */
    int                   renderCount;     /* +0xD8 RENDER calls outside cutscene playback */
    math_vec3             prevCameraAxisZ; /* +0xDC camera Z axis of the previous RENDER */
};
_Static_assert(sizeof(struct world_vars) == 0xE8, "world_vars must be 232 bytes");
_Static_assert(offsetof(struct world_vars, drawA) == 0x4C, "world_vars.drawA must be at +0x4C");
_Static_assert(offsetof(struct world_vars, drawB) == 0x90, "world_vars.drawB must be at +0x90");
_Static_assert(offsetof(struct world_vars, skyMsgId) == 0xD4, "world_vars.skyMsgId must be at +0xD4");
_Static_assert(offsetof(struct world_vars, renderCount) == 0xD8, "world_vars.renderCount must be at +0xD8");
_Static_assert(offsetof(struct world_vars, prevCameraAxisZ) == 0xDC,
               "world_vars.prevCameraAxisZ must be at +0xDC");

//----- (004D4C90) --------------------------------------------------------
void __cdecl world_MarkRegionSmooth_4D4C90(float xMin, float xMax, float zMin, float zMax)
{
    uint16_t wordValue; // cx
    int colMax; // [esp+4h] [ebp-14h]
    int colMin; // [esp+8h] [ebp-10h]
    int rowMax; // [esp+Ch] [ebp-Ch]
    int rowMin; // [esp+10h] [ebp-8h]
    int col; // [esp+14h] [ebp-4h]

    colMin = (int32_t)((xMin - world_hmap_703FA0.worldOriginX) / 2.0); // grid column/row range: (world - origin) / 2.0 truncated, clamped to the grid; bounds inclusive
    if ( colMin < 0 )
        colMin = 0;
    colMax = (int32_t)((xMax - world_hmap_703FA0.worldOriginX) / 2.0);
    if ( colMax >= world_hmap_703FA0.gridWidth )
        colMax = world_hmap_703FA0.gridWidth - 1;
    rowMin = (int32_t)((zMin - world_hmap_703FA0.worldOriginZ) / 2.0);
    if ( rowMin < 0 )
        rowMin = 0;
    rowMax = (int32_t)((zMax - world_hmap_703FA0.worldOriginZ) / 2.0);
    if ( rowMax >= world_hmap_703FA0.gridHeight )
        rowMax = world_hmap_703FA0.gridHeight - 1;
    /* rows rowMin..rowMax */
    while ( rowMin <= rowMax )
    {
        for ( col = colMin; col <= colMax; ++col )
        {
            wordValue = world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowMin + col];
            wordValue |= WORLD_HMAPWORD_SMOOTH;   /* grid word bit set via a high-byte OR (word |= 0x8000) */
            world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowMin + col] = wordValue;
            /* same flag on the shared cell stencil entry (word & 0x1FFF): cells[].flags |= 1 */
            world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowMin + col] & WORLD_HMAPWORD_CELL_INDEX_MASK].flags |= WORLD_HMAPCELL_SMOOTH;
        }
        ++rowMin;
    }
}

//----- (004D4E2B) --------------------------------------------------------
void __cdecl world_MarkRegionHalfStep_4D4E2B(float xMin, float xMax, float zMin, float zMax)
{
    uint16_t wordValue; // cx
    int colMax; // [esp+4h] [ebp-14h]
    int colMin; // [esp+8h] [ebp-10h]
    int rowMax; // [esp+Ch] [ebp-Ch]
    int rowMin; // [esp+10h] [ebp-8h]
    int col; // [esp+14h] [ebp-4h]

    colMin = (int32_t)((xMin - world_hmap_703FA0.worldOriginX) / 2.0); // grid column/row range: (world - origin) / 2.0 truncated, clamped to the grid; bounds inclusive
    if ( colMin < 0 )
        colMin = 0;
    colMax = (int32_t)((xMax - world_hmap_703FA0.worldOriginX) / 2.0);
    if ( colMax >= world_hmap_703FA0.gridWidth )
        colMax = world_hmap_703FA0.gridWidth - 1;
    rowMin = (int32_t)((zMin - world_hmap_703FA0.worldOriginZ) / 2.0);
    if ( rowMin < 0 )
        rowMin = 0;
    rowMax = (int32_t)((zMax - world_hmap_703FA0.worldOriginZ) / 2.0);
    if ( rowMax >= world_hmap_703FA0.gridHeight )
        rowMax = world_hmap_703FA0.gridHeight - 1;
    /* rows rowMin..rowMax */
    while ( rowMin <= rowMax )
    {
        for ( col = colMin; col <= colMax; ++col )
        {
            wordValue = world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowMin + col];
            wordValue |= WORLD_HMAPWORD_HALFSTEP;   /* grid word bit set via a high-byte OR (word |= 0x4000) */
            world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowMin + col] = wordValue;
            /* same flag on the shared cell stencil entry (word & 0x1FFF): cells[].flags |= 2 */
            world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowMin + col] & WORLD_HMAPWORD_CELL_INDEX_MASK].flags |= WORLD_HMAPCELL_HALFSTEP;
        }
        ++rowMin;
    }
}

//----- (004D4FC6) --------------------------------------------------------
int __cdecl world_HandleMessage_4D4FC6(struct message_object *obj, uint16_t eventType, void *data)
{
  double axisDot;                                       // st7
  float initScaleY;                                     // [esp+0h] [ebp-3Ch]
  float fogStart;                                       // [esp+0h] [ebp-3Ch]
  float renderScaleY;                                   // [esp+0h] [ebp-3Ch]
  float fogDensity;                                     // [esp+4h] [ebp-38h]
  uint8_t motionCheckEnabled;                           // [esp+8h] [ebp-34h]
  math_vec3 cameraAxisZ;                                // [esp+10h] [ebp-2Ch] BYREF
  float axisDotStored;                                  // [esp+1Ch] [ebp-20h]
  struct game_mission_render_payload *renderPayload;    // [esp+20h] [ebp-1Ch]
  void *tileMeshGroups;                                 // [esp+24h] [ebp-18h]
  math_vec3 terrainOrigin;                              // [esp+28h] [ebp-14h] BYREF
  uint8_t doMotionCheck;                                // [esp+34h] [ebp-8h] (byte in an int slot)
  struct world_vars *wv;                                // [esp+38h] [ebp-4h]

  wv = (struct world_vars *)obj->vars;
  /* eventType arrives in a 32-bit cdecl slot; the code masks it with 0xFFFF
   * (and edx,0FFFFh) before the compares. Handled: MSG_EVENT_INIT (1),
   * MSG_EVENT_RENDER (4); every other code falls through to return 1. */
  if ( eventType == MSG_EVENT_INIT )
  {
    /* MSG_EVENT_INIT -- payload: initData == NULL (both creators push 0:
     * gameLoop_InitLevel_469FA0 and cutscene_InitLevel_42A465), not read.
     * The object is created with MSG_OMEM_SKIP, so the vars are gsys_Malloc'd
     * here and released by message_FreeObjectVars_46E263. */
    (void)data;
    wv = (struct world_vars *)gsys_Malloc_5846F0(0xE8u, 0);
    obj->vars = wv;
    if ( !wv )
      _assert(WV_NEQ_NULL_602744, WORLD_PC_C_602718, 1928);
    wv->drawA.next = &wv->drawB;
    wv->drawA.indirectObject = 0;
    wv->drawA.prev = 0;
    wv->drawA.flags = game_GetLevelWorldDrawFlagsA_46C925() | 0x80040000;
    wv->drawA.lightList = 0;
    wv->drawA.normalCount = 0;
    wv->drawA.vertexCount = 0;
    wv->drawA.meshGroupList = 0;
    wv->drawA.normalBuffer = 0;
    wv->drawA.vertexBuffer = 0;
    hal_ClearCacheRef_56E960(&wv->drawA);
    wv->drawB.next = 0;
    wv->drawB.prev = &wv->drawA;
    wv->drawB.indirectObject = 0;
    wv->drawB.flags = game_GetLevelWorldDrawFlagsB_46C971() | 0x80040000;
    wv->drawB.lightList = 0;
    wv->drawB.normalCount = 0;
    wv->drawB.vertexCount = 0;
    wv->drawB.meshGroupList = 0;
    wv->drawB.normalBuffer = 0;
    wv->drawB.vertexBuffer = 0;
    hal_ClearCacheRef_56E960(&wv->drawB);
    wv->node.firstChild = 0;
    wv->node.field_08 = 0;
    wv->node.prev_scene_node = 0;
    wv->node.nextSibling = 0;
    wv->node.renderList = &wv->drawA;
    wv->node.field_14 = 0;
    math_SetIdentity_568550(&wv->node.localTransform);
    initScaleY = world_hmap_703FA0.vScale / 16.0f;
    math_ScaleMatrix_5685F0(&wv->node.localTransform, 1.0f, initScaleY, 1.0f);
    wv->renderCount = 0;
    /* sky sub-object: initData NULL, MSG_OMEM_SKIP, priority 100; it receives
     * the forwarded RENDER payload. */
    wv->skyMsgId = message_NewObject_46DB96((void *)sky_HandleMessage_4CC990, 0, MSG_OMEM_SKIP, 0x64u);
  }
  else if ( eventType == MSG_EVENT_RENDER )
  {
    /* MSG_EVENT_RENDER -- payload: game_mission_render_payload * from
     * gameLoop_RunMissionLoop_46A3E4 (stack local), or cutscene_render_cache *
     * from cutscene_TickSceneNodes_42A891 (&cutscene_RenderCache_6467B0).
     * Only +0x00 (camera / sceneView, same hal_scene_view layout) and +0x08
     * (secondary render-list head) are read; both layouts agree there. */
    renderPayload = (struct game_mission_render_payload *)data;
    /* drawB.meshGroupList is reset each frame; world_BuildVisibleTileSet_4D5543
     * fills it through its OUT pointer. */
    wv->drawB.meshGroupList = 0;
    if ( game_levelId_704264 == 10 )            /* GAME_LV_TALORAAN, 32-bit compare */
    {
      world_ActiveLODScalar_602710 = 22.0f;
      tileMeshGroups = 0;
    }
    else
    {
      /* 3rd argument: hal_scene_view+0x20 fov (degrees). */
      tileMeshGroups = world_BuildVisibleTileSet_4D5543(&terrainOrigin,
                                                        &wv->drawB.meshGroupList,
                                                        renderPayload->camera->fov);
    }
    world_ComputeLODFromCamera_4D8AAF(renderPayload->camera);
    /* fog: start = farClip * world_FogStartFraction_703F44, density =
     * 32.0f / (farClip - start); hal_scene_view+0x28 farClip. */
    fogDensity = (float)(32.0f
                       / ((double)renderPayload->camera->farClip
                          - (double)renderPayload->camera->farClip * world_FogStartFraction_703F44));
    fogStart = renderPayload->camera->farClip * world_FogStartFraction_703F44;
    /* The b argument is pushed as EDX with only DL = blue loaded (the upper
     * bytes hold the camera pointer); hal_SetFog_56E9E0 reads the low byte. */
    hal_SetFog_56E9E0(world_ClearColor_703F88.r, world_ClearColor_703F88.g, world_ClearColor_703F88.b,
                      fogStart, fogDensity);
    hal_SetFogEnabled_56EA60(1u);
    /* The camera-motion check runs only outside cutscene playback, after more
     * than 4 RENDER calls (signed compare), with game_Options_704240 bit 0,
     * l3d_VisibilityFlags_704D24 bit 0 and camera_PausedExceptBlend_704FED
     * all clear. */
    if ( game_CutsceneActive_7041CF == 1 )
    {
      doMotionCheck = 0;
    }
    else
    {
      motionCheckEnabled = ++wv->renderCount > 4
                        && (game_Options_704240 & 1) == 0
                        && (l3d_VisibilityFlags_704D24 & 1) == 0
                        && !camera_PausedExceptBlend_704FED;
      doMotionCheck = motionCheckEnabled;
    }
    if ( doMotionCheck == 1 )
    {
      /* current camera Z axis = active camera matrix column 2 (m[2], m[5],
       * m[8]), normalized */
      cameraAxisZ.x = viewport_States_705000[0].activeCamera->matrix.m[2];
      cameraAxisZ.y = viewport_States_705000[0].activeCamera->matrix.m[5];
      cameraAxisZ.z = viewport_States_705000[0].activeCamera->matrix.m[8];
      math_Vec3Normalize_568A80(&cameraAxisZ);
      axisDot = math_Vec3Dot_568B00(&cameraAxisZ, &wv->prevCameraAxisZ);
      axisDotStored = (float)axisDot;
      (void)axisDotStored;
      /* dot(current, previous Z axis) vs flt_5C153C = 0.9999f, compared
       * unrounded; fcomp + test ah,1: below or NaN takes the camera-turned
       * branch. */
      if ( !(axisDot >= 0.9999f) )
      {
        /* camera turned: render_StateFlags_704FE8 |= 0x11 (byte or),
         * viewport_StateFlags_70512C &= ~0x11, bits 0x30000000 cleared on
         * drawA and drawB */
        render_StateFlags_704FE8 |= 0x11u;
        viewport_StateFlags_70512C &= 0xFFFFFFEE;
        wv->drawA.flags &= 0xCFFFFFFF;
        wv->drawB.flags &= 0xCFFFFFFF;
      }
      else
      {
        /* camera still: viewport_StateFlags_70512C |= 0x11,
         * render_StateFlags_704FE8 &= ~0x11, drawA.flags bits 0x30000000 set;
         * drawB.flags is assigned from drawA.flags (material A and B are the
         * same whenever this branch runs, the gate requires game_Options_704240
         * bit 0 clear) */
        viewport_StateFlags_70512C |= 0x11u;
        render_StateFlags_704FE8 &= 0xFFFFFFEE;
        wv->drawA.flags = wv->drawA.flags & 0xCFFFFFFF | 0x30000000;
        wv->drawB.flags = wv->drawA.flags & 0xCFFFFFFF | 0x30000000;
      }
      /* outside cutscene playback, with viewport bit 0 clear and the tow
       * cable neither idle nor settled: force the camera-still flag pair
       * (the tow-cable result is tested as a byte: and eax,0FFh) */
      if ( !game_CutsceneActive_7041CF
        && (viewport_StateFlags_70512C & 1) == 0
        && !(uint8_t)towCable_IsIdleOrReleased_41E33C() )
      {
        viewport_StateFlags_70512C |= 0x11u;
        render_StateFlags_704FE8 &= 0xFFFFFFEE;
      }
    }
    /* previous camera Z axis = current one (raw dword copies), normalized;
     * done every RENDER */
    wv->prevCameraAxisZ.x = viewport_States_705000[0].activeCamera->matrix.m[2];
    wv->prevCameraAxisZ.y = viewport_States_705000[0].activeCamera->matrix.m[5];
    wv->prevCameraAxisZ.z = viewport_States_705000[0].activeCamera->matrix.m[8];
    math_Vec3Normalize_568A80(&wv->prevCameraAxisZ);
    if ( tileMeshGroups )
    {
      /* tiles visible: drawA.meshGroupList = result, node transform =
       * scale(1, vScale / 16, 1) then translate(terrainOrigin), node pushed
       * at the head of *renderPayload->renderListSecondary */
      wv->drawA.meshGroupList = tileMeshGroups;
      renderScaleY = world_hmap_703FA0.vScale / 16.0f;
      math_SetScaleMatrix_568670(&wv->node.localTransform, 1.0f, renderScaleY, 1.0f);
      math_TranslateMatrix_568580(&wv->node.localTransform, terrainOrigin.x, terrainOrigin.y, terrainOrigin.z);
      wv->node.nextSibling = *renderPayload->renderListSecondary;
      if ( wv->node.nextSibling )
        wv->node.nextSibling->prev_scene_node = &wv->node.nextSibling;
      *renderPayload->renderListSecondary = &wv->node;
      wv->node.prev_scene_node = 0;
    }
    /* sky RENDER is forwarded with the same payload except during cutscene
     * playback of level 19 (GAME_LV_LEC_LOGO) */
    if ( game_CutsceneActive_7041CF != 1 || game_levelId_704264 != 19 )
      message_PingTarget_46D80A(wv->skyMsgId, MSG_EVENT_RENDER, renderPayload);
    /* glide_sub_573D40 is called twice with ECX = viewport_StateFlags_70512C
     * then render_StateFlags_704FE8; the callee is mov al,1 / retn and
     * ignores ECX */
    glide_sub_573D40();
    glide_sub_573D40();
  }
  return 1;
}
