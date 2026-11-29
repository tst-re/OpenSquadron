/**
 * @file weapons_bomb.c
 * @brief Bomb projectile message handler and its splash damage.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

#include "math/vec.h"
#include "object/object.h"

/** @brief Message handler of the bomb projectile (weapon types WPN_TYPE_BOMB_FAST / WPN_TYPE_BOMB_HEAVY
 *  spawned by weapons_SpawnProjectile_4C3D33).
 *  Original: weapons.c */
int __cdecl weapons_BombHandler_4C56D3(struct message_object *self, enum message_event_type eventType, void *data)
{
  uint16_t nearestId;
  int sourceMsgId;
  double groundHeight;
  double scaledHp;
  int command;
  float clampedHp;
  int i;
  struct damage_event hitEvent;
  math_pose rayPose;
  float groundY;
  float *dtPtr;
  float deltaX;
  float deltaY;
  float deltaZ;
  float dt;
  math_vec3 zeroVelocity;
  struct weapons_ProjectileSpawnData *initArgs;
  struct game_mission_render_payload *renderArgs;
  struct weapons_ProjectileCommand *cmdArgs;
  uint16_t targetId;
  struct weapons_BombInstance *wv;
  struct world_query_result outResult;

  wv = (struct weapons_BombInstance *)self->vars;
  switch ( eventType )
  {
    case MSG_EVENT_INIT:
      initArgs = (struct weapons_ProjectileSpawnData *)data;
      self->vars = gsys_Malloc_5846F0(0xDCu, 0);
      wv = (struct weapons_BombInstance *)self->vars;
      if ( !wv )
        gsys_ReportFatalAssert(WV_NEQ_NULL_601EDC, WEAPONS_C_601EAC, 881);
      wv->segments[0].posZ = 0;
      wv->segments[0].posY = 0;
      wv->segments[0].posX = 0;
      wv->segments[0].anchorY = 0;
      wv->segments[0].anchorX = 0;
      wv->segments[0].flags = HAL_SPRITE_TRANSLUCENT | HAL_SPRITE_VERTEX_COLOR;
      wv->segments[0].color.r = 0xFF;
      wv->segments[0].color.g = 0xFF;
      wv->segments[0].color.b = 0xFF;
      wv->segments[0].color.a = 0xFF;
      wv->segments[0].materialIdx = (uint16_t)weapons_TieBombSpriteId_64C5F8;
      /* Sprite width = height = spawn scale.x. */
      wv->segments[0].height = initArgs->scale.x;
      wv->segments[0].width = wv->segments[0].height;
      /* The spawn pose carries the projectile velocity in velocity. */
      wv->velocity = initArgs->xform->velocity;
      /* spawnScale is written here and never read. */
      wv->spawnScale.x = initArgs->scale.x;
      /* headPos = xform->position + velocity / 30 (one 30 Hz frame ahead). */
      wv->headPos.x = wv->velocity.x * 1.0f / 30.0f + initArgs->xform->position.x;
      wv->headPos.y = wv->velocity.y * 1.0f / 30.0f + initArgs->xform->position.y;
      wv->headPos.z = wv->velocity.z * 1.0f / 30.0f + initArgs->xform->position.z;
      /* segments[1] and [2] start as copies of segments[0]. */
      memcpy(&wv->segments[1], wv, sizeof(wv->segments[1]));
      memcpy(&wv->segments[2], wv, sizeof(wv->segments[2]));
      wv->trailPos[0] = wv->headPos;
      wv->trailPos[1] = wv->headPos;
      wv->spawnScale.y = wv->spawnScale.x;
      wv->spawnScale.z = wv->spawnScale.x;
      wv->segments[1].color.a = 0xC0;
      wv->segments[2].color.a = 0x60;
      wv->segments[1].width = wv->segments[0].width * 1.1f;
      wv->segments[1].height = wv->segments[0].height * 1.1f;
      wv->segments[2].width = wv->segments[0].width * 1.2f;
      wv->segments[2].height = wv->segments[0].height * 1.2f;
      wv->hp = initArgs->power;
      wv->sourceMsgId = initArgs->sourceMsgId;
      /* ageTimer is never advanced: the >= 1.0 test in TICK is always false
       * (original behaviour). */
      wv->ageTimer = 0.0f;
      wv->weaponType = (uint8_t)initArgs->weaponType;
      wv->splashRadius = 2.5f;
      wv->hitFlag = 0;
      message_AddToGroupSorted_46D459(message_GroupIds_7071A0[4], self);
      return 1;
    case MSG_EVENT_DESTROY:
      if ( wv->hitFlag )
      {
        memset(&zeroVelocity, 0, sizeof(zeroVelocity));
        sfxJens_SpawnGroundImpactBurst_484EA2(&wv->headPos, 1.0f);
        if ( wv->weaponType == WPN_TYPE_BOMB_FAST )
          snd_PlayOneShot3D_58A6E3(0, &wv->headPos, &zeroVelocity, 24.0f, 0.40000001f, 0, 33, 0x78u, 0x50u);
        else
          snd_PlayOneShot3D_58A6E3(0, &wv->headPos, &zeroVelocity, 24.0f, 0.40000001f, 0, 110, 0x78u, 0x50u);
      }
      return 1;
    case MSG_EVENT_TICK:
      dtPtr = (float *)data;
      dt = *dtPtr;
      wv->headPos.x = wv->velocity.x * dt + wv->headPos.x;
      wv->headPos.y = wv->velocity.y * dt + wv->headPos.y;
      wv->headPos.z = wv->velocity.z * dt + wv->headPos.z;
      deltaX = wv->trailPos[0].x - wv->headPos.x;
      deltaY = wv->trailPos[0].y - wv->headPos.y;
      deltaZ = wv->trailPos[0].z - wv->headPos.z;
      wv->trailPos[0].x = deltaX * 0.1f + wv->headPos.x;
      wv->trailPos[0].y = deltaY * 0.1f + wv->headPos.y;
      wv->trailPos[0].z = deltaZ * 0.1f + wv->headPos.z;
      deltaX = wv->trailPos[1].x - wv->trailPos[0].x;
      deltaY = wv->trailPos[1].y - wv->trailPos[0].y;
      deltaZ = wv->trailPos[1].z - wv->trailPos[0].z;
      wv->trailPos[1].x = deltaX * 0.1f + wv->trailPos[0].x;
      wv->trailPos[1].y = deltaY * 0.1f + wv->trailPos[0].y;
      wv->trailPos[1].z = deltaZ * 0.1f + wv->trailPos[0].z;
      /* Gravity: velocity.y += 12 * dt (world is Y-down, the bomb falls). */
      wv->velocity.y = 12.0f * dt + wv->velocity.y;
      /* Ray pose {headPos, axisX (0,0,1), axisY 0, velocity = velocity}: the
       * finder casts position -> position + velocity * dt. */
      rayPose.position = wv->headPos;
      rayPose.velocity = wv->velocity;
      memset(&rayPose.axisY, 0, sizeof(rayPose.axisY));
      rayPose.axisX.x = 0.0f;
      rayPose.axisX.y = 0.0f;
      rayPose.axisX.z = 1.0f;
      if ( wv->ageTimer >= 1.0f )
        nearestId = weapons_FindNearestTargetHit_4C3A70(
                      &rayPose,
                      *dtPtr,
                      0xFFFFu,
                      message_GroupIds_7071A0[14],
                      &outResult);
      else
        nearestId = weapons_FindNearestTargetHit_4C3A70(
                      &rayPose,
                      *dtPtr,
                      wv->sourceMsgId,
                      message_GroupIds_7071A0[14],
                      &outResult);
      targetId = nearestId;
      if ( nearestId == 0xFFFF )
      {
        groundHeight = world_QueryHeightAndNormal_4C8BA0(
                         wv->headPos.x,
                         wv->headPos.z,
                         camera_QueryHeightAndNormalContext_7064A4,
                         0);
        groundY = (float)groundHeight;
        /* Ground height > headPos.y: still above ground, keep flying; equal,
         * below or NaN: impact. */
        if ( groundHeight > wv->headPos.y )
          return 1;
        wv->headPos.y = groundY;
        if ( world_IsWaterAt_4CA7E6(wv->headPos.x, wv->headPos.z) == 1 )
          sfxJens_SpawnWaterImpact_4830A1(&wv->headPos, 0.60000002f, 1.2f, 1.0f, 2.0f, 0.5f);
      }
      else
      {
        if ( !game_CutsceneActive_7041CF )
        {
          sourceMsgId = wv->sourceMsgId;
          if ( sourceMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) )
            ++mission_RunStats_7041D0.shotsHit;
        }
        /* MSG_EVENT_HIT payload: struct damage_event (weaponClass = the
         * zero-extended weaponType byte, impactOrigin = &outResult). */
        hitEvent.projectileMsgId = self->Id;
        hitEvent.senderTargetMsgId = wv->sourceMsgId;
        hitEvent.weaponClass = wv->weaponType;
        hitEvent.damageAmount = wv->hp;
        hitEvent.impactOrigin = &outResult;
        message_PingTarget_46D80A(targetId, MSG_EVENT_HIT, &hitEvent);
        wv->hitFlag = 1;
      }
      /* Splash only when splashRadius > 0 (NaN skips); targetId is 0xFFFF
       * after a terrain impact. */
      if ( wv->splashRadius > 0.0f )
        weapons_BombSplashDamage_4C619B(wv, targetId);
      /* Set on every impact, so DESTROY always plays burst + sound. */
      wv->hitFlag = 1;
      message_DestroyObject_46E051(self->Id);
      return 1;
    case MSG_EVENT_RENDER:
      renderArgs = (struct game_mission_render_payload *)data;
      if ( view_IsVisibleInFrustum_569100(renderArgs->camera, 0, &wv->headPos, 0.5f, 0) )
      {
        /* Sprite position = (world - camera) * 256, low 16 bits of ftol of
         * the x87 value: camera-relative 8.8 fixed point. */
        wv->segments[0].posX = (int16_t)(int32_t)(((double)wv->headPos.x - (double)renderArgs->cameraXform.position.x) * 256.0);
        wv->segments[0].posY = (int16_t)(int32_t)(((double)wv->headPos.y - (double)renderArgs->cameraXform.position.y) * 256.0);
        wv->segments[0].posZ = (int16_t)(int32_t)(((double)wv->headPos.z - (double)renderArgs->cameraXform.position.z) * 256.0);
        /* Push-front onto renderBucket->meshGroupList, the HAL sprite list. */
        wv->segments[0].next = (struct hal_sprite_node *)renderArgs->renderBucket->meshGroupList;
        if ( wv->segments[0].next )
          wv->segments[0].next->prev = &wv->segments[0];
        wv->segments[0].prev = 0;
        renderArgs->renderBucket->meshGroupList = &wv->segments[0];
        /* segments[1..2] are placed at trailPos[0..1]. */
        for ( i = 0; i < 2; ++i )
        {
          wv->segments[i + 1].posX = (int16_t)(int32_t)(((double)wv->trailPos[i].x - (double)renderArgs->cameraXform.position.x) * 256.0);
          wv->segments[i + 1].posY = (int16_t)(int32_t)(((double)wv->trailPos[i].y - (double)renderArgs->cameraXform.position.y) * 256.0);
          wv->segments[i + 1].posZ = (int16_t)(int32_t)(((double)wv->trailPos[i].z - (double)renderArgs->cameraXform.position.z) * 256.0);
          wv->segments[i + 1].next = (struct hal_sprite_node *)renderArgs->renderBucket->meshGroupList;
          if ( wv->segments[i + 1].next )
            wv->segments[i + 1].next->prev = &wv->segments[i + 1];
          wv->segments[i + 1].prev = 0;
          renderArgs->renderBucket->meshGroupList = &wv->segments[i + 1];
        }
      }
      return 1;
    case MSG_EVENT_PROJECTILE_COMMAND:
      cmdArgs = (struct weapons_ProjectileCommand *)data;
      command = cmdArgs->command;
      if ( command == 1 )
      {
        /* hp * value: the 65535 clamp tests the unrounded product, ftol reads
         * the float-rounded value. */
        scaledHp = (double)wv->hp * (double)cmdArgs->value;
        clampedHp = (float)scaledHp;
        if ( scaledHp > 65535.0 )
          clampedHp = 65535.0f;
        wv->hp = (uint16_t)(int32_t)clampedHp;
      }
      else if ( command == 6 )
      {
        wv->splashRadius = cmdArgs->value;
      }
      return 1;
    case MSG_EVENT_QUERY_HP:
      /* data[1] = kind code 0x1005. */
      ((uint16_t *)data)[1] = 0x1005;
      return 1;
    default:
      return 1;
  }
}

/** @brief Apply bomb splash damage around the projectile head.
 *  Original: weapons.c */
void __cdecl weapons_BombSplashDamage_4C619B(struct weapons_BombInstance *inst, uint16_t directHitId)
{
  double distSqWide;
  double dist;
  double falloff;
  double splashRadius;
  double hp;
  uint16_t targetId;
  uint16_t iterState[4];
  float distSq;
  math_vec3 delta;
  struct object_simple_instance *target;
  /* MSG_EVENT_HIT payload: struct damage_event. */
  struct damage_event splashHit;

  splashHit.projectileMsgId = 0xFFFF;
  splashHit.senderTargetMsgId = 0xFFFF;
  splashHit.weaponClass = WPN_TYPE_BOMB_HEAVY;
  splashHit.impactOrigin = 0;
  for ( targetId = message_FirstByCategory_46E464(message_GroupIds_7071A0[14], iterState);
        targetId != 0xFFFF;
        targetId = message_NextByCategory_46E537(iterState) )
  {
    if ( targetId != directHitId )
    {
      target = message_GetById_46E422(targetId)->target;
      if ( target )
      {
        raytest_GetWorldBoundingCenter_466142(target, &delta);
        delta.x = delta.x - inst->headPos.x;
        delta.y = delta.y - inst->headPos.y;
        delta.z = delta.z - inst->headPos.z;
        distSqWide = (double)delta.x * delta.x + (double)delta.y * delta.y + (double)delta.z * delta.z;
        distSq = (float)distSqWide;
        /* Skip when r * r < distSq (NaN skips). */
        if ( (double)inst->splashRadius * inst->splashRadius >= distSqWide )
        {
          hp = (double)inst->hp;
          splashRadius = inst->splashRadius;
          dist = sqrt(distSq);
          falloff = sqrt((splashRadius - dist) / inst->splashRadius);
          splashHit.damageAmount = (uint16_t)(int32_t)(falloff * hp);
          message_PingTarget_46D80A(targetId, MSG_EVENT_HIT, &splashHit);
        }
      }
    }
  }
}
