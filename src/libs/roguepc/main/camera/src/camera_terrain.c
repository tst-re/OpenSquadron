#include "internal/camera_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>


/**
 * @file camera_terrain.c
 * @brief Terrain clearance and line-of-sight passes of the camera module:
 *        near-plane corner raycasts, the altitude floor, the line-of-sight
 *        correction and its occluder search.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

void __cdecl camera_ConstrainToTerrain_45EB30(camera_state *cam)
{
    double             halfFovRad;
    double             sinHalfFov;
    int                corner;
    math_vec3          ray;
    float              pushBack;
    viewport_state    *vp;
    world_query_result hit;
    /* One array: the corner loop indexes it (separate locals broke under
     * Debug /RTC1 padding). */
    math_vec3          corners[4];
    float              tanHalfFov;

    vp = &viewport_States_705000[cam->viewport];
    if ( game_levelId_704264 != GAME_LV_TALORAAN && viewport_States_705000[cam->viewport].activeCamera->subtype != 3 )
    {
        if ( (cam->flagWord & CAM_FLAG_CYCLE_TIMER) != 0 || (cam->flagWord & CAM_FLAG_BANKED_ORBIT) != 0 )
        {
            camera_ClampToTerrainAltitude_45EDF0(cam);
        }
        else
        {
            if ( cam == viewport_States_705000[cam->viewport].activeCamera )
            {
                /* ints negated then fild; constants double 2.0 / 240.0 (dbl_5C0228 / 5C0230). */
                ray.x = (float)((double)-vp->viewCamera.viewportWidth / 2.0 * (240.0 / (double)vp->viewCamera.viewportHeight));
                ray.y = (float)((double)-vp->viewCamera.viewportHeight / 2.0 * (240.0 / (double)vp->viewCamera.viewportHeight));
                /* 0x45EC17: (fov + 2.0f) / 2.0f * 3.1415927f / 180.0f (float constants, st0);
                 * sin() gets the value rounded to double, cos() the float copy. */
                halfFovRad = ((double)vp->viewCamera.fov + (double)2.0f) / (double)2.0f * (double)3.1415927f / (double)180.0f;
                tanHalfFov = (float)halfFovRad;
                sinHalfFov = sin(halfFovRad);
                tanHalfFov = (float)(sinHalfFov / cos((double)tanHalfFov));
                ray.z = 120.0f / tanHalfFov;  /* flt_5C0244 */
                pushBack = vp->viewCamera.nearClip * 2.0f;
                (void)math_Vec3Normalize_568A80(&ray);
                ray.x = ray.x * pushBack;
                ray.y = ray.y * pushBack;
                ray.z = ray.z * pushBack;
                math_TransformPoint_568950(&cam->matrix, &ray, &corners[0]);
                ray.x = -ray.x;
                math_TransformPoint_568950(&cam->matrix, &ray, &corners[1]);
                ray.y = -ray.y;
                math_TransformPoint_568950(&cam->matrix, &ray, &corners[2]);
                ray.x = -ray.x;
                math_TransformPoint_568950(&cam->matrix, &ray, &corners[3]);
                for ( corner = 0; corner < 3; ++corner )  /* corners[3] is never raycast */
                {
                    ray.x = corners[corner].x - cam->pos.x;
                    ray.y = corners[corner].y - cam->pos.y;
                    ray.z = corners[corner].z - cam->pos.z;
                    if ( world_RaycastHeightmap_4C9973(&cam->pos, &ray, &camera_QueryHeightAndNormalContext_7064A4, &hit) )
                    {
                        math_Vec3Normalize_477A20(&ray);
                        ray.x = -ray.x;
                        ray.y = -ray.y;
                        ray.z = -ray.z;
                        math_Vec3ScaledAdd_477A9B(&cam->pos, &hit.position, pushBack, &ray);
                        *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                    }
                }
            }
            camera_ClampToTerrainAltitude_45EDF0(cam);
        }
    }
}

void __cdecl camera_ClampToTerrainAltitude_45EDF0(camera_state *cam)
{
    float              heightAboveGround;
    math_vec3          toGround;
    world_query_result ground;

    if ( game_levelId_704264 != GAME_LV_TALORAAN && cam->subtype != 3 )
    {
        heightAboveGround = world_QueryHeightAndNormal_4C8BA0(
                                cam->matrix.m[9],
                                cam->matrix.m[11],
                                &camera_QueryHeightAndNormalContext_7064A4,
                                &ground)
                          - cam->matrix.m[10];
        toGround.x = cam->pos.x - ground.position.x;
        toGround.y = cam->pos.y - ground.position.y;
        toGround.z = cam->pos.z - ground.position.z;
        (void)math_Vec3Length_568A50(&toGround);  /* stored to an unused float */
        /* 0x45EE74: height < clearance or NaN (test ah,1) -> clamp. */
        if ( CAM_X87_LT_OR_UNORD(heightAboveGround, cam->minTerrainClearance) )
        {
            cam->matrix.m[10] = ground.position.y - cam->minTerrainClearance;
            cam->pos.y = cam->matrix.m[10];
        }
    }
}

void __cdecl camera_AdjustForLineOfSight_4604C6(camera_state *cam, float dt)
{
    math_vec3          anchorPos;
    math_vec3          rayDir;
    math_vec3          unusedDelta;
    world_query_result outResult;
    uint16_t           hitId;
    math_pose         *targetPose;

    if ( game_levelId_704264 != GAME_LV_TALORAAN && mission_PauseFlag_704D28 != 5 && cam->targetMatrix )
    {
        rayDir = cam->targetVec;
        math_TransformPoint_568950(cam->targetMatrix, &rayDir, &anchorPos);
        rayDir.x = cam->pos.x - anchorPos.x;
        rayDir.y = cam->pos.y - anchorPos.y;
        rayDir.z = cam->pos.z - anchorPos.z;
        if ( world_RaycastHeightmap_4C9973(&anchorPos, &rayDir, &camera_QueryHeightAndNormalContext_7064A4, &outResult) )
        {
            cam->losDebounceTimer = cam->losDebounceTimer + dt;
            if ( cam->losDebounceTimer > 0.5f )  /* test ah,41h: NaN -> no snap */
            {
                cam->pos = outResult.position;
                *(math_vec3 *)&cam->matrix.m[9] = cam->pos;
                camera_ConstrainToTerrain_45EB30(cam);
                audio_PublishEyePosition_45D89B();
                cam->losDebounceTimer = 0.0f;
            }
        }
        else
        {
            hitId = camera_FindNextTargetInRange_4606CB(
                        &anchorPos,
                        &rayDir,
                        cam->viewport,
                        message_GroupIds_7071A0[14],
                        &outResult);
            if ( hitId == 0xFFFF )
            {
                cam->losDebounceTimer = 0.0f;
            }
            else
            {
                cam->losDebounceTimer = cam->losDebounceTimer + dt;
                if ( cam->losDebounceTimer > 0.5f )
                {
                    targetPose = message_GetPositionById_46E438(hitId);
                    unusedDelta.x = anchorPos.x - targetPose->position.x;  /* never read */
                    unusedDelta.y = anchorPos.y - targetPose->position.y;
                    unusedDelta.z = anchorPos.z - targetPose->position.z;
                    (void)unusedDelta;
                    cam->pos.y = cam->pos.y - 1.0f * dt;  /* Y-down: the camera rises */
                    cam->matrix.m[10] = cam->pos.y;
                    camera_ConstrainToTerrain_45EB30(cam);
                    audio_PublishEyePosition_45D89B();
                }
            }
        }
    }
}

uint16_t __cdecl camera_FindNextTargetInRange_4606CB(
        math_vec3 *sourcePos,
        math_vec3 *rayDir,
        int viewport,
        uint16_t categoryFilter,
        world_query_result *outResult)
{
    uint16_t               playerCraftMsgId;
    struct message_object *message;
    uint16_t               id;
    uint16_t               iterState[4];

    if ( mission_PauseFlag_704D28 == 5 )
        return 0xFFFF;
    playerCraftMsgId = world_CraftSlots_704D40[viewport].playerCraftMsgId;
    for ( id = message_FirstByCategory_46E464(categoryFilter, iterState);
          id != 0xFFFF;
          id = message_NextByCategory_46E537(iterState) )
    {
        message = message_GetById_46E422(id);
        if ( message->target
          && id != playerCraftMsgId
          && raytest_TestSphereVsRay_464840(message->target, sourcePos, rayDir, outResult) )
        {
            return id;
        }
    }
    return 0xFFFF;
}
