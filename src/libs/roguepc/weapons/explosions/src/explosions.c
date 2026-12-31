/**
 * @file explosions.c
 * @brief Fire-burst, ion-flash and smoke sprite particles: spawners, their
 *        message handlers, and the module init that loads the material tables
 *        and builds the per-level palettes.
 *
 * Every sprite is a small message object (MSG_OMEM_SMALL, priority 10) whose
 * vars hold a HAL sprite record. The handlers share one event protocol:
 * - MSG_EVENT_INIT: data is the spawner's InitArgs struct (stack payload).
 * - MSG_EVENT_TICK: data is a float * holding the frame delta in seconds.
 * - MSG_EVENT_RENDER: data is the mission loop's game_mission_render_payload.
 *   A sprite that passes the frustum test stores its camera-relative position
 *   as signed 8.8 fixed point and is pushed onto the head of the render
 *   bucket's sprite list.
 *
 * Floating-point expressions keep the original x87 evaluation: intermediates
 * are carried in double and rounded to float once, at the store.
 *
 * Original source file: explosions.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 */

#include "internal/explosions_internal.h"

uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const struct math_vec3 *origin)
{
    uint16_t tmp_id;
    explosions_FireSparkInitArgs initArgs;  /* MSG_EVENT_INIT payload: explosions_FireSparkInitArgs */

    /* Only origin and sizeScale are written: pad04, sizeScaleCopy and pad10
     * stay uninitialised, as in the original (the handler never reads them). */
    initArgs.origin = origin;
    initArgs.sizeScale = 1.0f;
    tmp_id = message_NewObject_46DB96(explosions_FireBurstHandler_4C2DA8, &initArgs, MSG_OMEM_SMALL,
                                      EXPLOSIONS_PRIORITY);
    if (tmp_id == EXPLOSIONS_NODE_NIL)
        gsys_ReportFatalAssert(TMP_ID_NEQ_NODE_NIL_601AC4, EXPLOSIONS_C_601A90, 473);
    return tmp_id;
}

int __cdecl explosions_FireBurstHandler_4C2DA8(struct message_object *self, uint16_t eventType, void *data)
{
    explosions_FireSparkState *vars = (explosions_FireSparkState *)self->vars;

    if (eventType == MSG_EVENT_INIT)
    {
        const explosions_FireSparkInitArgs *initArgs = (const explosions_FireSparkInitArgs *)data;
        float sizeJitter;
        float size;

        vars->frameFlags = HAL_SPRITE_TRANSLUCENT;
        vars->frameFlags |= (uint16_t)(rand() & HAL_SPRITE_UV_RANDOM_MASK);
        /* [2.5, 3.5]; the quotient and the sum stay in one x87 chain. */
        sizeJitter = (float)((double)(rand() & 0xFF) / 255.0 + 2.5);
        size = (float)(0.25 * (double)initArgs->sizeScale * (double)sizeJitter);
        vars->sizeY = size;
        vars->sizeX = size;
        vars->worldPos = *initArgs->origin;
        vars->age = 0.0f;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[EXPLOSIONS_SPRITE_GROUP], self);
    }
    else if (eventType == MSG_EVENT_TICK)
    {
        const float *dt = (const float *)data;

        /* 20 flipbook frames per second. */
        vars->age = (float)((double)*dt * 20.0 + (double)vars->age);
        if ((int32_t)vars->age >= 20)
        {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
    }
    else if (eventType == MSG_EVENT_RENDER)
    {
        struct explosions_render_payload_view *payload = (struct explosions_render_payload_view *)data;
        int32_t frame;

        if (view_IsVisibleInFrustum_569100(payload->camera, NULL, &vars->worldPos, 1.0f, NULL))
        {
            frame = (int32_t)vars->age;
            vars->bitmapId = explosions_Explo2Mats_704120[frame];
            /* Equal to 0.5 (or NaN) keeps the base frame. */
            if (frame < 19 && (double)vars->age - (double)frame > 0.5)
                vars->bitmapId = explosions_Explo2HiMats_704160[frame];
            /* Camera-relative position in signed 8.8 fixed point: the low 16
             * bits of the truncated value, so it wraps beyond 128 units. */
            vars->relPosX = (int16_t)(int32_t)(((double)vars->worldPos.x - (double)payload->cameraXform.position.x) * 256.0);
            vars->relPosY = (int16_t)(int32_t)(((double)vars->worldPos.y - (double)payload->cameraXform.position.y) * 256.0);
            vars->relPosZ = (int16_t)(int32_t)(((double)vars->worldPos.z - (double)payload->cameraXform.position.z) * 256.0);
            /* Push onto the head of the render bucket's sprite list. */
            vars->next = payload->renderBucket->meshGroupList;
            if (vars->next)
                ((struct explosions_sprite_link *)vars->next)->prev = vars;
            vars->prev = NULL;
            payload->renderBucket->meshGroupList = vars;
        }
    }
    return 1;
}

void __cdecl explosions_SpawnFireBurstSized_4C300B(const struct math_vec3 *origin, float sizeScale)
{
    explosions_FireSparkInitArgs initArgs;  /* MSG_EVENT_INIT payload: explosions_FireSparkInitArgs */

    /* pad04 and pad10 stay uninitialised; sizeScaleCopy is never read. */
    initArgs.origin = origin;
    initArgs.sizeScale = sizeScale;
    initArgs.sizeScaleCopy = sizeScale;
    if (message_NewObject_46DB96(explosions_FireBurstHandler_4C2DA8, &initArgs, MSG_OMEM_SMALL,
                                 EXPLOSIONS_PRIORITY) == EXPLOSIONS_NODE_NIL)
        gsys_ReportFatalAssert(TMP_ID_NEQ_NODE_NIL_601B0C, EXPLOSIONS_C_601AD8, 488);
}

void __cdecl explosions_SpawnIonFlashSmall_4C3068(const struct math_vec3 *origin, float scale)
{
    explosions_IonInitArgs initArgs;  /* MSG_EVENT_INIT payload: explosions_IonInitArgs */

    initArgs.origin = origin;
    initArgs.scale1 = scale * 0.4f;
    initArgs.scaleDelta = scale * 0.85f;
    initArgs.mode = EXPLOSIONS_FLASH_SMALL;
    initArgs.colorOverride = NULL;
    if (message_NewObject_46DB96(explosions_IonFlashHandler_4C30DC, &initArgs, MSG_OMEM_SMALL,
                                 EXPLOSIONS_PRIORITY) == EXPLOSIONS_NODE_NIL)
        gsys_ReportFatalAssert(TMP_ID_NEQ_NODE_NIL_601B54, EXPLOSIONS_C_601B20, 504);
}

int __cdecl explosions_IonFlashHandler_4C30DC(struct message_object *self, uint16_t eventType, void *data)
{
    explosions_IonFlashState *vars = (explosions_IonFlashState *)self->vars;

    if (eventType == MSG_EVENT_INIT)
    {
        const explosions_IonInitArgs *initArgs = (const explosions_IonInitArgs *)data;
        int randJitter;

        vars->frameFlags = HAL_SPRITE_TRANSLUCENT | HAL_SPRITE_VERTEX_COLOR;
        vars->frameFlags |= (uint16_t)(rand() & HAL_SPRITE_UV_RANDOM_MASK);
        vars->color.b = 0xFF;
        vars->color.g = 0xFF;
        vars->color.r = 0xFF;
        vars->color.a = 0xFF;
        vars->colorAlphaFloat = 255.0f;
        vars->mode = initArgs->mode;
        if (vars->mode == EXPLOSIONS_FLASH_LARGE)
            vars->bitmapId = explosions_Ion2Mats_704190[0];
        else
            vars->bitmapId = explosions_IonMats_7040C0[0];
        /* Size factor in [0.625, 0.875]; one x87 chain, rounded once at the store. */
        randJitter = rand() & 0x7F;
        vars->scale1 = (float)((fabs(((double)randJitter - 64.0) / 256.0) + 0.625) * (double)initArgs->scale1);
        vars->scaleDelta = (float)(0.875 * (double)initArgs->scaleDelta - (double)vars->scale1);
        vars->sizeY = vars->scale1;
        vars->sizeX = vars->sizeY;
        if (initArgs->colorOverride)
        {
            vars->color.r = initArgs->colorOverride->r;
            vars->color.g = initArgs->colorOverride->g;
            vars->color.b = initArgs->colorOverride->b;
        }
        vars->worldPos = *initArgs->origin;
        vars->age = 0.0f;
        vars->framePhase = 0.0f;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[EXPLOSIONS_SPRITE_GROUP], self);
        return 1;
    }

    if (eventType == MSG_EVENT_TICK)
    {
        const float *dt = (const float *)data;

        vars->framePhase = (float)((double)vars->framePhase + (double)*dt);
        if (vars->mode == EXPLOSIONS_FLASH_LARGE)
        {
            /* 8 frames in 0.5 s, linear fade to 0 at 0.5 s, double growth rate. */
            vars->age = (float)((double)vars->framePhase * 8.0 * 2.0);
            vars->colorAlphaFloat = (float)(255.0 - (double)vars->framePhase * 255.0 * 2.0);
            vars->scale1 = (float)((double)vars->scaleDelta * (double)*dt * 2.0 + (double)vars->scale1);
            vars->sizeY = vars->scale1;
            vars->sizeX = vars->sizeY;
            /* Destroyed only when framePhase > 0.5; equal or NaN keeps it. */
            if (vars->framePhase > 0.5f)
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            vars->color.a = (uint8_t)(int32_t)vars->colorAlphaFloat;
            return 1;
        }

        /* Small: 20 frames per second. */
        vars->age = (float)((double)*dt * 20.0 + (double)vars->age);
        vars->scale1 = (float)((double)vars->scaleDelta * (double)*dt + (double)vars->scale1);
        vars->sizeY = vars->scale1;
        vars->sizeX = vars->sizeY;
        /* Full alpha until framePhase reaches 0.5; NaN also returns here. */
        if (!(vars->framePhase >= 0.5f))
            return 1;
        vars->colorAlphaFloat = (float)((double)vars->colorAlphaFloat - 512.0 * (double)*dt);
        /* Destroyed when alpha <= 0 or NaN. */
        if (!(vars->colorAlphaFloat > 0.0f))
        {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
        vars->color.a = (uint8_t)(int32_t)vars->colorAlphaFloat;
        return 1;
    }

    if (eventType == MSG_EVENT_RENDER)
    {
        struct explosions_render_payload_view *payload = (struct explosions_render_payload_view *)data;

        if (view_IsVisibleInFrustum_569100(payload->camera, NULL, &vars->worldPos, 1.0f, NULL))
        {
            /* Signed modulo: a negative age would index before the table. */
            if (vars->mode == EXPLOSIONS_FLASH_LARGE)
                vars->bitmapId = explosions_Ion2Mats_704190[(int32_t)vars->age % 8];
            else
                vars->bitmapId = explosions_IonMats_7040C0[(int32_t)vars->age % 6];
            /* Camera-relative position in signed 8.8 fixed point: the low 16
             * bits of the truncated value, so it wraps beyond 128 units. */
            vars->relPosX = (int16_t)(int32_t)(((double)vars->worldPos.x - (double)payload->cameraXform.position.x) * 256.0);
            vars->relPosY = (int16_t)(int32_t)(((double)vars->worldPos.y - (double)payload->cameraXform.position.y) * 256.0);
            vars->relPosZ = (int16_t)(int32_t)(((double)vars->worldPos.z - (double)payload->cameraXform.position.z) * 256.0);
            /* Push onto the head of the render bucket's sprite list. */
            vars->next = payload->renderBucket->meshGroupList;
            if (vars->next)
                ((struct explosions_sprite_link *)vars->next)->prev = vars;
            vars->prev = NULL;
            payload->renderBucket->meshGroupList = vars;
        }
    }
    return 1;
}

void __cdecl explosions_SpawnIonFlashLarge_4C3534(const struct math_vec3 *origin, float intensity, float scale,
                                                  const explosions_RGBA *colorOverride)
{
    explosions_IonInitArgs initArgs;  /* MSG_EVENT_INIT payload: explosions_IonInitArgs */

    initArgs.origin = origin;
    initArgs.scale1 = intensity;
    initArgs.scaleDelta = scale;
    initArgs.mode = EXPLOSIONS_FLASH_LARGE;
    initArgs.colorOverride = colorOverride;
    if (message_NewObject_46DB96(explosions_IonFlashHandler_4C30DC, &initArgs, MSG_OMEM_SMALL,
                                 EXPLOSIONS_PRIORITY) == EXPLOSIONS_NODE_NIL)
        gsys_ReportFatalAssert(TMP_ID_NEQ_NODE_NIL_601B9C, EXPLOSIONS_C_601B68, 520);
}

void __cdecl explosions_SpawnSmoke_4C359B(const struct math_vec3 *origin, float intensity,
                                          const explosions_RGBA *palette)
{
    explosions_SmokeInitArgs initArgs;  /* MSG_EVENT_INIT payload: explosions_SmokeInitArgs */

    initArgs.origin = origin;
    initArgs.intensity = intensity;
    initArgs.palette = palette;
    if (message_NewObject_46DB96(explosions_SmokeHandler_4C35F8, &initArgs, MSG_OMEM_SMALL,
                                 EXPLOSIONS_PRIORITY) == EXPLOSIONS_NODE_NIL)
        gsys_ReportFatalAssert(TMP_ID_NEQ_NODE_NIL_601BE4, EXPLOSIONS_C_601BB0, 534);
}

int __cdecl explosions_SmokeHandler_4C35F8(struct message_object *self, uint16_t eventType, void *data)
{
    explosions_SmokeState *vars = (explosions_SmokeState *)self->vars;

    if (eventType == MSG_EVENT_INIT)
    {
        const explosions_SmokeInitArgs *initArgs = (const explosions_SmokeInitArgs *)data;
        float sizeJitter;
        float size;

        vars->frameFlags = HAL_SPRITE_TRANSLUCENT | HAL_SPRITE_VERTEX_COLOR;
        vars->frameFlags |= (uint16_t)(rand() & HAL_SPRITE_UV_RANDOM_MASK);
        vars->angleDeg = 0.0f;
        vars->color.r = initArgs->palette->r;
        vars->color.g = initArgs->palette->g;
        vars->color.b = initArgs->palette->b;
        vars->colorAlphaFloat = (float)initArgs->palette->a;
        vars->color.a = (uint8_t)(int32_t)vars->colorAlphaFloat;
        vars->bitmapId = explosions_SmokeMats_7041A0[0];
        /* [2.5, 3.5]; the quotient and the sum stay in one x87 chain. */
        sizeJitter = (float)((double)(rand() & 0xFF) / 255.0 + 2.5);
        size = (float)(0.25 * (double)initArgs->intensity * (double)sizeJitter);
        vars->sizeY = size;
        vars->sizeX = size;
        vars->worldPos = *initArgs->origin;
        vars->age = 0.0f;
        vars->framePhase = 0.0f;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[EXPLOSIONS_SPRITE_GROUP], self);
    }
    else if (eventType == MSG_EVENT_TICK)
    {
        const float *dt = (const float *)data;

        vars->framePhase = (float)((double)vars->framePhase + (double)*dt);
        vars->colorAlphaFloat = (float)((double)vars->colorAlphaFloat - 512.0 * (double)*dt);
        /* 10 percent per tick, not per second: the growth depends on the frame rate. */
        vars->sizeX = vars->sizeX * 1.1f;
        vars->sizeY = vars->sizeY * 1.1f;
        vars->worldPos.y = (float)((double)vars->worldPos.y - 1.0 * (double)*dt);
        /* Destroyed when alpha <= 0 or NaN. */
        if (!(vars->colorAlphaFloat > 0.0f))
        {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
        vars->color.a = (uint8_t)(int32_t)vars->colorAlphaFloat;
    }
    else if (eventType == MSG_EVENT_RENDER)
    {
        struct explosions_render_payload_view *payload = (struct explosions_render_payload_view *)data;

        if (view_IsVisibleInFrustum_569100(payload->camera, NULL, &vars->worldPos, 1.0f, NULL))
        {
            /* Camera-relative position in signed 8.8 fixed point: the low 16
             * bits of the truncated value, so it wraps beyond 128 units. */
            vars->relPosX = (int16_t)(int32_t)(((double)vars->worldPos.x - (double)payload->cameraXform.position.x) * 256.0);
            vars->relPosY = (int16_t)(int32_t)(((double)vars->worldPos.y - (double)payload->cameraXform.position.y) * 256.0);
            vars->relPosZ = (int16_t)(int32_t)(((double)vars->worldPos.z - (double)payload->cameraXform.position.z) * 256.0);
            /* Push onto the head of the render bucket's sprite list. */
            vars->next = payload->renderBucket->meshGroupList;
            if (vars->next)
                ((struct explosions_sprite_link *)vars->next)->prev = vars;
            vars->prev = NULL;
            payload->renderBucket->meshGroupList = vars;
        }
    }
    return 1;
}

/* Number of handles a list of materials has room for. */
#define EXPLOSIONS_COUNT(list) ((int)(sizeof(list) / sizeof((list)[0])))

void __cdecl explosions_Init_4C38CA(void)
{
    int i;
    uint8_t *smkexplo_pal;

    /* Port change: the number of textures the effects show, and the room for them. */
    halHelper_LoadMaterialList_46C416(EXPLO2_IMGS_601C04, EXPLO_TEX_601BF8, explosions_Explo2Mats_704120, 0, 0, 20,
                                      EXPLOSIONS_COUNT(explosions_Explo2Mats_704120));
    halHelper_LoadMaterialList_46C416(EXPLO2HI_IMGS_601C1C, EXPLH_TEX_601C10, explosions_Explo2HiMats_704160, 0, 0, 19,
                                      EXPLOSIONS_COUNT(explosions_Explo2HiMats_704160));
    halHelper_LoadMaterialList_46C416(IONEXP_IMGS_601C38, IEXPLO_TX_601C2C, explosions_IonMats_7040C0, 0, 0, 6,
                                      EXPLOSIONS_COUNT(explosions_IonMats_7040C0));
    halHelper_LoadMaterialList_46C416(IONEX2_IMGS_601C50, IEXPL2_TX_601C44, explosions_Ion2Mats_704190, 0, 0, 8,
                                      EXPLOSIONS_COUNT(explosions_Ion2Mats_704190));
    halHelper_LoadMaterialList_46C416(SMKEXP_IMGS_601C68, SEXPLO_TX_601C5C, explosions_SmokeMats_7041A0, 0, 0, 1,
                                      EXPLOSIONS_COUNT(explosions_SmokeMats_7041A0));
    /* Guard: 32 colors for the ground and 32 for the water, one for each level. */
    smkexplo_pal = (uint8_t *)data_LoadRawDataOfSize(SMKEXP_PAL_601C74, 256);
    /* The original assert can return; the loop below then reads through NULL. */
    if (!smkexplo_pal)
        gsys_ReportFatalAssert(SMKEXPLO_PAL_NEQ_NULL_601CB4, EXPLOSIONS_C_601C80, 567);
    for (i = 0; i < 16; ++i)
    {
        explosions_PaletteGround_7040E0[i].r = smkexplo_pal[4 * game_levelId_704264];
        explosions_PaletteGround_7040E0[i].g = smkexplo_pal[4 * game_levelId_704264 + 1];
        explosions_PaletteGround_7040E0[i].b = smkexplo_pal[4 * game_levelId_704264 + 2];
        explosions_PaletteGround_7040E0[i].a = (uint8_t)(0xFF - 16 * i);
        explosions_PaletteWater_704080[i].r = smkexplo_pal[4 * game_levelId_704264 + 0x80];
        explosions_PaletteWater_704080[i].g = smkexplo_pal[4 * game_levelId_704264 + 0x81];
        explosions_PaletteWater_704080[i].b = smkexplo_pal[4 * game_levelId_704264 + 0x82];
        explosions_PaletteWater_704080[i].a = (uint8_t)(0xFF - 16 * i);
    }
    gsys_free_584960(smkexplo_pal);
}
