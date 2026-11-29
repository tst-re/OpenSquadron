/**
 * @file weapons_query.c
 * @brief Ray queries against the bounding spheres of a message category:
 *        nearest hit, first hit and the craft forward probe.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

uint16_t __cdecl weapons_FindNearestTargetHit_4C3A70(
        const math_pose *sourcePos,
        float maxDistance,
        uint16_t selfId,
        uint16_t targetCategory,
        struct world_query_result *outResult)
{
  uint16_t nearestId;
  struct message_object *msg;
  uint16_t id;
  math_vec3 rayDir;
  float nearestFraction;
  uint16_t iterState[4];

  rayDir.x = sourcePos->velocity.x * maxDistance;
  rayDir.y = sourcePos->velocity.y * maxDistance;
  rayDir.z = sourcePos->velocity.z * maxDistance;
  nearestFraction = 2.0f;
  nearestId = 0xFFFF;
  for ( id = message_FirstByCategory_46E464(targetCategory, iterState);
        id != 0xFFFF;
        id = message_NextByCategory_46E537(iterState) )
  {
    if ( selfId == 0xFFFF || selfId != id )
    {
      msg = message_GetById_46E422(id);
      if ( msg->target
        && raytest_TestSphereVsRay_464840(msg->target, &sourcePos->position, &rayDir, outResult)
        /* x87 test ah,1 / jz: NaN takes the < (accept) branch. */
        && !(outResult->fraction >= nearestFraction) )
      {
        nearestFraction = outResult->fraction;
        nearestId = id;
      }
    }
  }
  return nearestId;
}

uint16_t __cdecl weapons_FindFirstTargetHit_4C3B73(
        const math_pose *sourcePos,
        uint16_t selfId,
        float maxDistance,
        uint16_t alsoSkipId,
        uint16_t targetCategory,
        struct world_query_result *outResult)
{
  struct message_object *msg;
  uint16_t id;
  math_vec3 rayDir;
  uint16_t iterState[4];

  rayDir.x = sourcePos->velocity.x * maxDistance;
  rayDir.y = sourcePos->velocity.y * maxDistance;
  rayDir.z = sourcePos->velocity.z * maxDistance;
  for ( id = message_FirstByCategory_46E464(targetCategory, iterState);
        id != 0xFFFF;
        id = message_NextByCategory_46E537(iterState) )
  {
    if ( id != selfId && (alsoSkipId == 0xFFFF || alsoSkipId != id) )
    {
      msg = message_GetById_46E422(id);
      if ( msg->target )
      {
        if ( raytest_TestSphereVsRay_464840(msg->target, &sourcePos->position, &rayDir, outResult) )
          return id;
      }
    }
  }
  return 0xFFFF;
}

/** @brief Cast a short ray along a craft's forward axis and return the normal of the first object hit. */
int __cdecl weapons_TestCraftForwardRay_4C64E4(
        struct craft_state *craft,
        int unusedArg,
        math_vec3 *outNormal,
        uint16_t category)
{
  struct message_object *msg;
  uint16_t candidateId;
  uint16_t iterState[4];

  (void)unusedArg;
  weapons_ProbeRayDir_64C468.x = craft->pose.axisX.x * 0.5f;
  weapons_ProbeRayDir_64C468.y = craft->pose.axisX.y * 0.5f;
  weapons_ProbeRayDir_64C468.z = craft->pose.axisX.z * 0.5f;
  /* fcomp + test ah,40h tests C3, which an unordered compare also sets:
   * a NaN component counts as zero. */
  if ( (weapons_ProbeRayDir_64C468.x == 0.0f || isnan(weapons_ProbeRayDir_64C468.x))
    && (weapons_ProbeRayDir_64C468.y == 0.0f || isnan(weapons_ProbeRayDir_64C468.y))
    && (weapons_ProbeRayDir_64C468.z == 0.0f || isnan(weapons_ProbeRayDir_64C468.z)) )
    return 0;
  for ( candidateId = message_FirstByCategory_46E464(category, iterState);
        candidateId != 0xFFFF;
        candidateId = message_NextByCategory_46E537(iterState) )
  {
    if ( craft->msgObjectId != candidateId )
    {
      msg = message_GetById_46E422(candidateId);
      if ( msg->target )
      {
        if ( raytest_TestSphereVsRay_464840(
               msg->target,
               &craft->pose.position,
               &weapons_ProbeRayDir_64C468,
               &weapons_ProbeHitResult_64C480) )
        {
          *outNormal = weapons_ProbeHitResult_64C480.normal;
          return 1;
        }
      }
    }
  }
  return 0;
}
