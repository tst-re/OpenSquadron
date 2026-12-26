/**
 * @file weapons2_hud.c
 * @brief Secondary-weapon HUD overlay: projection of the reticle, target
 *        box, bomb impact marker, seeker reticle and lock-on brackets into
 *        screen space, and the sprite colour helper.
 *
 * Functions: weapons2_RenderSecondaryWeaponHud_422AC6,
 * weapons2_SetHudSpriteColor_423A32.
 *
 * Compares follow the x87 sequences of the original (see weapons2_fire.c);
 * the half field of view is computed unrounded for cos() and float-rounded
 * for sin(), as in the original.
 *
 * Original source file: weapons2.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/weapons2_internal.h"

#include "app/reference_screen.h"

void __cdecl weapons2_RenderSecondaryWeaponHud_422AC6(
        uint8_t slot,
        struct view_render_context *renderCtx,
        math_pose *craftPose)
{
    double halfFovRadExt;
    double bracketSpreadRaw;
    double cosHalfFov;
    float bracketSpreadHi;
    float bracketSpread;
    uint8_t weaponType;
    float screenScaleX;
    struct weapons2_secondary_weapon_slot *slotState;
    int vpIdx;
    unsigned int pt;
    unsigned int i;
    float cotHalfFov;
    math_vec3 viewPos;
    float bracketScaleY;
    float halfFovRad;
    float bracketScaleX;
    math_vec3 points[2];
    float screenScaleY;
    /* Uninitialised in the original (see the function comment). */
    math_matrix4x3 *camMatrix = NULL;

    if ( (l3d_VisibilityFlags_704D24 & 0x100) != 0 )
        return;
    slotState = &weapons2_SecondaryWeaponSlots_707AE0[slot];
    if ( slotState->activeFlag )
    {
        /* selected craft 4 hides the HUD while the tow cable is busy */
        if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4 && !towCable_IsIdleOrReleased_41E33C() )
            return;
    }
    screenScaleX = (float)renderCtx->camera->viewportWidth / REFERENCE_SCREEN_WIDTH;
    screenScaleY = (float)renderCtx->camera->viewportHeight / REFERENCE_SCREEN_HEIGHT;
    if ( slotState->activeFlag )
    {
        /* viewPos first holds the lift along the craft up axis */
        if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4 )
        {
            viewPos.x = craftPose->axisY.x * 0.35f;
            viewPos.y = craftPose->axisY.y * 0.35f;
            viewPos.z = craftPose->axisY.z * 0.35f;
        }
        else if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 7 )
        {
            viewPos.x = craftPose->axisY.x * 0.7f;
            viewPos.y = craftPose->axisY.y * 0.7f;
            viewPos.z = craftPose->axisY.z * 0.7f;
        }
        else
        {
            memset(&viewPos, 0, sizeof(viewPos));
        }
        if ( viewport_States_705000[0].activeCamera->subtype == 3 )
        {
            /* camMatrix = camera of the first active viewport (one viewport) */
            for ( vpIdx = 0; vpIdx < 1; ++vpIdx )
            {
                if ( viewport_States_705000[vpIdx].activeFlag )
                {
                    camMatrix = &viewport_States_705000[vpIdx].activeCamera->matrix;
                    break;
                }
            }
            /* both points = camera position (matrix row 3) + 2 * craft forward */
            if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4 )
            {
                points[1].x = craftPose->axisX.x * 2.0f + camMatrix->m[9];
                points[0].x = points[1].x;
                points[1].y = craftPose->axisX.y * 2.0f + camMatrix->m[10] + 0.2f;
            }
            else
            {
                points[1].x = craftPose->axisX.x * 2.0f + camMatrix->m[9];
                points[0].x = points[1].x;
                points[1].y = craftPose->axisX.y * 2.0f + camMatrix->m[10];
            }
            points[0].y = points[1].y;
            points[1].z = craftPose->axisX.z * 2.0f + camMatrix->m[11];
            points[0].z = points[1].z;
        }
        else
        {
            points[0].x = viewPos.x * 0.3f + craftPose->position.x + craftPose->axisX.x * 2.0f;
            points[0].y = viewPos.y * 0.3f + craftPose->position.y + craftPose->axisX.y * 2.0f;
            points[0].z = viewPos.z * 0.3f + craftPose->position.z + craftPose->axisX.z * 2.0f;
            points[1].x = craftPose->position.x + viewPos.x + craftPose->axisX.x * 6.0f;
            points[1].y = craftPose->position.y + viewPos.y + craftPose->axisX.y * 6.0f;
            points[1].z = craftPose->position.z + viewPos.z + craftPose->axisX.z * 6.0f;
        }
        /* fov in degrees -> half angle in radians (pi/360) */
        halfFovRadExt = (double)renderCtx->camera->fov * 0.0087266462f;
        halfFovRad = (float)halfFovRadExt;
        cosHalfFov = cos(halfFovRadExt);
        cotHalfFov = (float)(cosHalfFov / sin(halfFovRad));
        for ( pt = 0; pt < 2; ++pt )
        {
            /* perspective projection to NDC (x * 0.75 for 4:3); no near-plane test */
            math_TransformPoint_568950(&renderCtx->camera->matrix, &points[pt], &viewPos);
            points[pt].x = viewPos.x * cotHalfFov / viewPos.z * 0.75f;
            points[pt].y = viewPos.y * cotHalfFov / viewPos.z;
            points[pt].z = viewPos.z;
        }
        /* left/top = viewport/2 * ndc - pivot (32 px reticle, 16 px box at 640x480) */
        slotState->reticleSprite.left = (float)(renderCtx->camera->viewportWidth / 2) * points[0].x - 32.0f * screenScaleX;
        slotState->reticleSprite.top = (float)(renderCtx->camera->viewportHeight / 2) * points[0].y - 32.0f * screenScaleY;
        slotState->reticleSprite.xScale = (float)renderCtx->camera->viewportWidth * (2.0f / REFERENCE_SCREEN_WIDTH);
        slotState->reticleSprite.yScale = (float)renderCtx->camera->viewportHeight * (2.0f / REFERENCE_SCREEN_HEIGHT);
        if ( slotState->weaponType == SECWPN_BOMB && slotState->substate )
            weapons2_SetHudSpriteColor_423A32(&slotState->reticleSprite.color, slotState->rampLevel,
                                              (char)slotState->activeFlag, slotState->substate != 0, 1,
                                              slotState->fadeAlpha);
        else
            weapons2_SetHudSpriteColor_423A32(&slotState->reticleSprite.color, slotState->rampLevel,
                                              (char)slotState->activeFlag, slotState->substate != 0, 0,
                                              slotState->fadeAlpha);
        /* push onto the overlay list: +0x00 links to the old head, the old head's
         * +0x04 links back to the new node */
        slotState->reticleSprite.next = (struct layer *)renderCtx->camera->overlayPass1;
        if ( slotState->reticleSprite.next )
            renderCtx->camera->overlayPass1->prev = &slotState->reticleSprite;
        slotState->reticleSprite.prev = NULL;
        renderCtx->camera->overlayPass1 = &slotState->reticleSprite;
        slotState->targetBoxSprite.left = (float)(renderCtx->camera->viewportWidth / 2) * points[1].x - 16.0f * screenScaleX;
        slotState->targetBoxSprite.top = (float)(renderCtx->camera->viewportHeight / 2) * points[1].y - 16.0f * screenScaleY;
        slotState->targetBoxSprite.xScale = (float)renderCtx->camera->viewportWidth * (2.0f / REFERENCE_SCREEN_WIDTH);
        slotState->targetBoxSprite.yScale = (float)renderCtx->camera->viewportHeight * (2.0f / REFERENCE_SCREEN_HEIGHT);
        if ( slotState->weaponType == SECWPN_BOMB && slotState->substate )
            weapons2_SetHudSpriteColor_423A32(&slotState->targetBoxSprite.color, slotState->rampLevel,
                                              (char)slotState->activeFlag, slotState->substate != 0, 1,
                                              slotState->fadeAlpha);
        else
            weapons2_SetHudSpriteColor_423A32(&slotState->targetBoxSprite.color, slotState->rampLevel,
                                              (char)slotState->activeFlag, slotState->substate != 0, 0,
                                              slotState->fadeAlpha);
        slotState->targetBoxSprite.next = (struct layer *)renderCtx->camera->overlayPass1;
        if ( slotState->targetBoxSprite.next )
            renderCtx->camera->overlayPass1->prev = &slotState->targetBoxSprite;
        slotState->targetBoxSprite.prev = NULL;
        renderCtx->camera->overlayPass1 = &slotState->targetBoxSprite;
    }
    /* per-type overlays: BOMB impact marker, MISSILE_SEEK / TORP_HVY_SEEK seeker + brackets */
    weaponType = slotState->weaponType;
    if ( slotState->weaponType != SECWPN_MISSILE_SEEK )
    {
        if ( weaponType == SECWPN_BOMB )
        {
            if ( slotState->substate )
            {
                if ( slotState->impactPredicted )
                {
                    /* impact marker: near < z < far and |ndc| < 1.1; alpha = raw ramp level */
                    halfFovRadExt = (double)renderCtx->camera->fov * 0.0087266462f;
                    halfFovRad = (float)halfFovRadExt;
                    cosHalfFov = cos(halfFovRadExt);
                    cotHalfFov = (float)(cosHalfFov / sin(halfFovRad));
                    math_TransformPoint_568950(&renderCtx->camera->matrix, &slotState->lockTargetPos, points);
                    if ( points[0].z > renderCtx->camera->nearClip && !(points[0].z >= renderCtx->camera->farClip) )
                    {
                        points[0].x = points[0].x * cotHalfFov / points[0].z * 0.75f;
                        points[0].y = points[0].y * cotHalfFov / points[0].z;
                        if ( !(fabs(points[0].x) >= (double)1.1f) && !(fabs(points[0].y) >= (double)1.1f) )
                        {
                            slotState->extraHudA.left = (float)(renderCtx->camera->viewportWidth / 2) * points[0].x
                                                      - 20.0f * screenScaleX;
                            slotState->extraHudA.top = (float)(renderCtx->camera->viewportHeight / 2) * points[0].y
                                                     - 20.0f * screenScaleY;
                            slotState->extraHudA.xScale =
                                (float)renderCtx->camera->viewportWidth * (2.0f / REFERENCE_SCREEN_WIDTH);
                            slotState->extraHudA.yScale =
                                (float)renderCtx->camera->viewportHeight * (2.0f / REFERENCE_SCREEN_HEIGHT);
                            slotState->extraHudA.color.a = slotState->rampLevel;
                            slotState->extraHudA.next = (struct layer *)renderCtx->camera->overlayPass1;
                            if ( slotState->extraHudA.next )
                                renderCtx->camera->overlayPass1->prev = &slotState->extraHudA;
                            slotState->extraHudA.prev = NULL;
                            renderCtx->camera->overlayPass1 = &slotState->extraHudA;
                        }
                    }
                }
            }
            return;
        }
        if ( weaponType != SECWPN_TORP_HVY_SEEK )
            return;
    }
    if ( slotState->substate )
    {
        if ( viewport_States_705000[0].activeCamera->subtype == 3 )
        {
            for ( vpIdx = 0; vpIdx < 1; ++vpIdx )
            {
                if ( viewport_States_705000[vpIdx].activeFlag )
                {
                    camMatrix = &viewport_States_705000[vpIdx].activeCamera->matrix;
                    break;
                }
            }
            if ( world_GetCraftSelectedCraftIdx_4D9D56(0) == 4 )
            {
                points[1].x = craftPose->axisX.x * 2.0f + camMatrix->m[9];
                points[0].x = points[1].x;
                points[1].y = craftPose->axisX.y * 2.0f + camMatrix->m[10] + 0.2f;
            }
            else
            {
                points[1].x = craftPose->axisX.x * 2.0f + camMatrix->m[9];
                points[0].x = points[1].x;
                points[1].y = craftPose->axisX.y * 2.0f + camMatrix->m[10];
            }
            points[0].y = points[1].y;
            points[1].z = craftPose->axisX.z * 2.0f + camMatrix->m[11];
            points[0].z = points[1].z;
        }
        else
        {
            points[0].x = craftPose->axisX.x * 2.0f + craftPose->position.x;
            points[0].y = craftPose->axisX.y * 2.0f + craftPose->position.y;
            points[0].z = craftPose->axisX.z * 2.0f + craftPose->position.z;
            points[1].x = craftPose->axisX.x * 6.0f + craftPose->position.x;
            points[1].y = craftPose->axisX.y * 6.0f + craftPose->position.y;
            points[1].z = craftPose->axisX.z * 6.0f + craftPose->position.z;
        }
        halfFovRadExt = (double)renderCtx->camera->fov * 0.0087266462f;
        halfFovRad = (float)halfFovRadExt;
        cosHalfFov = cos(halfFovRadExt);
        cotHalfFov = (float)(cosHalfFov / sin(halfFovRad));
        for ( pt = 0; pt < 2; ++pt )
        {
            math_TransformPoint_568950(&renderCtx->camera->matrix, &points[pt], &viewPos);
            points[pt].x = viewPos.x * cotHalfFov / viewPos.z * 0.75f;
            points[pt].y = viewPos.y * cotHalfFov / viewPos.z;
            points[pt].z = viewPos.z;
        }
        slotState->extraHudB.left = (float)(renderCtx->camera->viewportWidth / 2) * points[0].x - 32.0f * screenScaleX;
        slotState->extraHudB.top = (float)(renderCtx->camera->viewportHeight / 2) * points[0].y - 32.0f * screenScaleY;
        slotState->extraHudB.xScale = (float)renderCtx->camera->viewportWidth * (2.0f / REFERENCE_SCREEN_WIDTH);
        slotState->extraHudB.yScale = (float)renderCtx->camera->viewportHeight * (2.0f / REFERENCE_SCREEN_HEIGHT);
        /* seeker reticle alpha = ramp level * fadeAlpha (truncated), shared by both seeker sprites */
        slotState->extraHudB.color.a = (uint8_t)(int32_t)((float)slotState->rampLevel * slotState->fadeAlpha);
        slotState->extraHudB.next = (struct layer *)renderCtx->camera->overlayPass1;
        if ( slotState->extraHudB.next )
            renderCtx->camera->overlayPass1->prev = &slotState->extraHudB;
        slotState->extraHudB.prev = NULL;
        renderCtx->camera->overlayPass1 = &slotState->extraHudB;
        slotState->extraHudC.left = (float)(renderCtx->camera->viewportWidth / 2) * points[1].x - 16.0f * screenScaleX;
        slotState->extraHudC.top = (float)(renderCtx->camera->viewportHeight / 2) * points[1].y - 16.0f * screenScaleY;
        slotState->extraHudC.xScale = (float)renderCtx->camera->viewportWidth * (2.0f / REFERENCE_SCREEN_WIDTH);
        slotState->extraHudC.yScale = (float)renderCtx->camera->viewportHeight * (2.0f / REFERENCE_SCREEN_HEIGHT);
        slotState->extraHudC.color.a = slotState->extraHudB.color.a;
        slotState->extraHudC.next = (struct layer *)renderCtx->camera->overlayPass1;
        if ( slotState->extraHudC.next )
            renderCtx->camera->overlayPass1->prev = &slotState->extraHudC;
        slotState->extraHudC.prev = NULL;
        renderCtx->camera->overlayPass1 = &slotState->extraHudC;
        if ( slotState->lockOnActive && message_GetSubscriptionTarget_46EACF(slotState->subscriptionMsgId) != 0xFFFF )
        {
            /* lock-on brackets only while the subscription still resolves to a target */
            points[0] = slotState->lockTargetPos;
            halfFovRadExt = (double)renderCtx->camera->fov * 0.0087266462f;
            halfFovRad = (float)halfFovRadExt;
            cosHalfFov = cos(halfFovRadExt);
            cotHalfFov = (float)(cosHalfFov / sin(halfFovRad));
            math_TransformPoint_568950(&renderCtx->camera->matrix, points, &viewPos);
            /* NaN ndc keeps the lock (only a strict > 1.1 drops it) */
            if ( viewPos.z >= 0.1f
              && (points[0].x = viewPos.x * cotHalfFov / viewPos.z * 0.75f,
                  points[0].y = viewPos.y * cotHalfFov / viewPos.z,
                  points[0].z = viewPos.z,
                  !(fabs(points[0].x) > (double)1.1f))
              && !(fabs(points[0].y) > (double)1.1f) )
            {
                /* spread = clamp(3 * cot / z, 1, 5); the low clamp tests the unrounded value */
                bracketSpreadRaw = 3.0 * (double)cotHalfFov / points[0].z;
                bracketScaleX = (float)bracketSpreadRaw;
                if ( bracketSpreadRaw >= 1.0 )
                {
                    if ( !(bracketScaleX > 5.0f) )
                        bracketSpreadHi = bracketScaleX;
                    else
                        bracketSpreadHi = 5.0f;
                    bracketSpread = bracketSpreadHi;
                }
                else
                {
                    bracketSpread = 1.0f;
                }
                bracketScaleX = bracketSpread;
                bracketScaleY = (float)renderCtx->camera->viewportHeight * bracketSpread / REFERENCE_SCREEN_HEIGHT;
                bracketScaleX = (float)renderCtx->camera->viewportWidth / REFERENCE_SCREEN_WIDTH * bracketSpread;
                /* centre + 4 arrows offset by 11 px * spread, minus the per-sprite pivot */
                for ( i = 0; i < 5; ++i )
                {
                    slotState->lockCornerSprites[i].left = (float)(renderCtx->camera->viewportWidth / 2) * points[0].x
                                                         + weapons2_HudCornerOffsets_5EA360[i].x * bracketScaleX
                                                         - (float)weapons2_HudCornerAnchors_5EA350[i].x * screenScaleX;
                    slotState->lockCornerSprites[i].top = (float)(renderCtx->camera->viewportHeight / 2) * points[0].y
                                                        + weapons2_HudCornerOffsets_5EA360[i].y * bracketScaleY
                                                        - (float)weapons2_HudCornerAnchors_5EA350[i].y * screenScaleY;
                    slotState->lockCornerSprites[i].xScale =
                        (float)renderCtx->camera->viewportWidth * (2.0f / REFERENCE_SCREEN_WIDTH);
                    slotState->lockCornerSprites[i].yScale =
                        (float)renderCtx->camera->viewportHeight * (2.0f / REFERENCE_SCREEN_HEIGHT);
                    slotState->lockCornerSprites[i].next = (struct layer *)renderCtx->camera->overlayPass1;
                    if ( slotState->lockCornerSprites[i].next )
                        renderCtx->camera->overlayPass1->prev = &slotState->lockCornerSprites[i];
                    slotState->lockCornerSprites[i].prev = NULL;
                    renderCtx->camera->overlayPass1 = &slotState->lockCornerSprites[i];
                }
            }
            else
            {
                /* target behind (z < 0.1) or off screen (|ndc| > 1.1): drop the lock */
                message_ReleaseSubscription_46E945(slotState->subscriptionMsgId);
                slotState->lockOnActive = 0;
                slotState->lockedTargetMsgId = 0xFFFF;
            }
        }
    }
}

void __cdecl weapons2_SetHudSpriteColor_423A32(
        struct hal_color_rgba *color,
        uint8_t rampLevel,
        char isActive,
        char isEngaged,
        char isBombAiming,
        float alphaScale)
{
    if ( isActive )
    {
        if ( isBombAiming )
        {
            color->r = 0;
            color->g = 0xFF;
            color->b = 0;
            color->a = (uint8_t)(int32_t)((1.0f - (float)rampLevel / 200.0f) * 100.0f);
        }
        else
        {
            color->r = 0;
            color->g = 0xFF;
            color->b = 0;
            if ( isEngaged )
                color->a = (uint8_t)(int32_t)((1.0f - (float)rampLevel / 190.0f) * 100.0f);
            else
                color->a = 100;
        }
    }
    color->a = (uint8_t)(int32_t)((float)color->a * alphaScale);
}
