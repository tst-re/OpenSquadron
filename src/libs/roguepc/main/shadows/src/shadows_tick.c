/**
 * @file shadows_tick.c
 * @brief Per-tick shadow update, terrain grid projection and alpha write.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 */
#include "internal/shadows_internal.h"

/* ------------------------------------------------------------------ */
/*  Module data                                                        */
/* ------------------------------------------------------------------ */

/** @brief Occlusion rays cast during the current render frame (at most 3). Original: 0x64BD0C (.bss). */
uint16_t shadows_TickDebounceCounter_64BD0C;
/** @brief Render frame shadows_TickDebounceCounter_64BD0C belongs to. Original: 0x64BD10 (.bss). */
uint32_t shadows_TickDebounceTag_64BD10;

/* ------------------------------------------------------------------ */
/*  Functions                                                          */
/* ------------------------------------------------------------------ */

void __cdecl shadows_TickAndProject_487B58(
        struct hal_scene_node **chainHead,
        struct hal_scene_view *camera,
        math_pose *xform,
        struct shadows_state *self)
{
    int absRamp;
    float fadeAlphaScale;
    int flippedRamp;
    math_vec3 groundPos;
    math_vec3 rayDir;
    float heightFactor;
    double fade;
    uint8_t alpha;

    if ( xform )
    {
        groundPos.x = xform->axisX.x * self->axialOffset
                    + xform->position.x
                    + (xform->axisY.y * xform->axisX.z - xform->axisY.z * xform->axisX.y) * self->lateralOffset;
        groundPos.z = xform->axisX.z * self->axialOffset
                    + xform->position.z
                    + (xform->axisY.x * xform->axisX.y - xform->axisY.y * xform->axisX.x) * self->lateralOffset;
        groundPos.y = world_QueryHeightAndNormal_4C8BA0(groundPos.x, groundPos.z, &camera_QueryHeightAndNormalContext_7064A4, NULL);
        /* Y-down: heightFactor > 0 while the owner is above the ground */
        heightFactor = (groundPos.y - xform->position.y) * self->lightSlant;
        groundPos.x = world_hmap_703FA0.dirLights[0]->vec.x * heightFactor + groundPos.x;
        groundPos.z = world_hmap_703FA0.dirLights[0]->vec.z * heightFactor + groundPos.z;
        groundPos.y = world_QueryHeightAndNormal_4C8BA0(groundPos.x, groundPos.z, &camera_QueryHeightAndNormalContext_7064A4, NULL);
    }
    else
    {
        groundPos.x = self->node.localTransform.m[9];
        groundPos.y = self->node.localTransform.m[10];
        groundPos.z = self->node.localTransform.m[11];
    }
    if ( !chainHead || view_IsVisibleInFrustum_569100(camera, NULL, &groundPos, 1.0f, NULL) )
    {
        if ( --self->cooldownTicks <= 0 )
        {
            if ( shadows_TickDebounceTag_64BD10 != (uint32_t)render_FrameCounter_704FE4 )
            {
                shadows_TickDebounceTag_64BD10 = (uint32_t)render_FrameCounter_704FE4;
                shadows_TickDebounceCounter_64BD0C = 0;
            }
            if ( shadows_TickDebounceCounter_64BD0C >= 3u )
            {
                self->cooldownTicks = (int16_t)(rand() & 7);
            }
            else
            {
                ++shadows_TickDebounceCounter_64BD0C;
                /* ray from the landing point to the viewport-0 camera position */
                rayDir.x = viewport_States_705000[0].activeCamera->matrix.m[9] - groundPos.x;
                rayDir.y = viewport_States_705000[0].activeCamera->matrix.m[10] - groundPos.y;
                rayDir.z = viewport_States_705000[0].activeCamera->matrix.m[11] - groundPos.z;
                if ( world_RaycastHeightmap_4C9973(&groundPos, &rayDir, &camera_QueryHeightAndNormalContext_7064A4, NULL) )
                {
                    /* occluded: fade out */
                    self->alphaRamp = (int16_t)-abs(self->alphaRamp);
                }
                else if ( self->alphaRamp <= 0 )
                {
                    /* visible: make the ramp positive (0 becomes 1) */
                    if ( self->alphaRamp )
                        flippedRamp = -self->alphaRamp;
                    else
                        flippedRamp = 1;
                    self->alphaRamp = (int16_t)flippedRamp;
                }
                self->cooldownTicks = (int16_t)((rand() & 7) + 4);
            }
        }
        if ( self->alphaRamp )
        {
            if ( self->alphaRamp >= 0 )
            {
                self->alphaRamp += 32;
                if ( self->alphaRamp > 255 )
                    self->alphaRamp = 255;
            }
            else
            {
                self->alphaRamp += 32;
                if ( self->alphaRamp >= 0 )
                    self->alphaRamp = 0;
            }
            if ( xform )
            {
                /* The sign test uses the unrounded value (fst + fcomp, C0 set
                 * for < 0 and for NaN); the clamp uses the float copy. */
                fade = 1.0 - ((double)groundPos.y - xform->position.y) / self->fadeHeight;
                heightFactor = (float)fade;
                if ( !(fade >= 0.0) )
                    return;
                if ( heightFactor > 1.0f )
                    heightFactor = 1.0f;
                fadeAlphaScale = heightFactor * self->alphaScale;
                absRamp = abs(self->alphaRamp);
                /* product kept unrounded, truncated by ftol; the callee uses the low byte */
                alpha = (uint8_t)(int32_t)((double)absRamp * fadeAlphaScale);
                shadows_ApplyRampAlpha_488412(&self->ramp, alpha);
                shadows_ProjectCornersToTerrain_487F49(&groundPos, self, xform, 0.5f, 0.5f);
                math_SetIdentityWithTranslation_5685B0(&self->node.localTransform, groundPos.x, groundPos.y, groundPos.z);
            }
            else
            {
                /* no pose: no height fade, no grid projection */
                alpha = (uint8_t)(int32_t)((double)abs(self->alphaRamp) * self->alphaScale);
                shadows_ApplyRampAlpha_488412(&self->ramp, alpha);
            }
            if ( chainHead )
            {
                /* push the embedded node; the head entry keeps a NULL back-link */
                self->node.nextSibling = *chainHead;
                if ( self->node.nextSibling )
                    self->node.nextSibling->prev_scene_node = &self->node.nextSibling;
                *chainHead = &self->node;
                self->node.prev_scene_node = NULL;
            }
        }
    }
}

void __cdecl shadows_ProjectCornersToTerrain_487F49(
        math_vec3 *worldPos,
        struct shadows_state *self,
        math_pose *xform,
        float reserved14,
        float reserved18)
{
    float worldX;
    float worldZ;
    float dimY;
    float dimX;
    float sideX;
    float sideZ;
    math_vec3 *grid;

    (void)reserved14;
    (void)reserved18;

    dimX = self->dimX;
    dimY = self->dimY;
    grid = self->gridVertices;
    /* side.y is also computed and stored in the original but never read. */
    if ( !(xform->axisY.y >= 0.0f) )
    {
        sideX = -(xform->axisY.y * xform->axisX.z - xform->axisY.z * xform->axisX.y) * dimX;
        sideZ = -(xform->axisY.x * xform->axisX.y - xform->axisY.y * xform->axisX.x) * dimX;
    }
    else
    {
        sideX = (xform->axisY.y * xform->axisX.z - xform->axisY.z * xform->axisX.y) * dimX;
        sideZ = (xform->axisY.x * xform->axisX.y - xform->axisY.y * xform->axisX.x) * dimX;
    }
    /* corners: grid[0], [2], [6], [8] */
    grid[0].x = xform->axisX.x * dimY - sideX;
    grid[0].z = xform->axisX.z * dimY - sideZ;
    grid[2].x = xform->axisX.x * dimY + sideX;
    grid[2].z = xform->axisX.z * dimY + sideZ;
    grid[6].x = -xform->axisX.x * dimY - sideX;
    grid[6].z = -xform->axisX.z * dimY - sideZ;
    grid[8].x = -xform->axisX.x * dimY + sideX;
    grid[8].z = -xform->axisX.z * dimY + sideZ;
    worldZ = worldPos->z + grid[0].z;
    worldX = worldPos->x + grid[0].x;
    grid[0].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[2].z;
    worldX = worldPos->x + grid[2].x;
    grid[2].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[6].z;
    worldX = worldPos->x + grid[6].x;
    grid[6].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[8].z;
    worldX = worldPos->x + grid[8].x;
    grid[8].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    /* midpoints: (b - a) / 2 + a; grid[1] = mid(0,2), [3] = mid(0,6),
     * [4] = mid(0,8) (centre), [5] = mid(8,2), [7] = mid(8,6); the whole
     * expression stays in an x87 register, one rounding at the float store */
    grid[1].x = (float)(((double)grid[2].x - grid[0].x) / 2.0 + grid[0].x);
    grid[1].z = (float)(((double)grid[2].z - grid[0].z) / 2.0 + grid[0].z);
    grid[3].x = (float)(((double)grid[6].x - grid[0].x) / 2.0 + grid[0].x);
    grid[3].z = (float)(((double)grid[6].z - grid[0].z) / 2.0 + grid[0].z);
    grid[4].x = (float)(((double)grid[8].x - grid[0].x) / 2.0 + grid[0].x);
    grid[4].z = (float)(((double)grid[8].z - grid[0].z) / 2.0 + grid[0].z);
    grid[5].x = (float)(((double)grid[2].x - grid[8].x) / 2.0 + grid[8].x);
    grid[5].z = (float)(((double)grid[2].z - grid[8].z) / 2.0 + grid[8].z);
    grid[7].x = (float)(((double)grid[6].x - grid[8].x) / 2.0 + grid[8].x);
    grid[7].z = (float)(((double)grid[6].z - grid[8].z) / 2.0 + grid[8].z);
    worldZ = worldPos->z + grid[1].z;
    worldX = worldPos->x + grid[1].x;
    grid[1].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[3].z;
    worldX = worldPos->x + grid[3].x;
    grid[3].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[4].z;
    worldX = worldPos->x + grid[4].x;
    grid[4].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[5].z;
    worldX = worldPos->x + grid[5].x;
    grid[5].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
    worldZ = worldPos->z + grid[7].z;
    worldX = worldPos->x + grid[7].x;
    grid[7].y = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, NULL)
              - worldPos->y;
}

void __cdecl shadows_ApplyRampAlpha_488412(struct shadows_RampHdr *ramp, uint8_t alpha)
{
    unsigned int i;
    struct shadows_RampElem *base;

    base = ramp->base;
    for ( i = 0; i < (unsigned int)ramp->count; ++i )
    {
        base->color.a = alpha;
        ++base;
    }
}
