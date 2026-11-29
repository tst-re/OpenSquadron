/**
 * @file weapons_light.c
 * @brief Tile-light flash spawners.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

uint16_t __cdecl weapons_SpawnDeathLight_4C3C64(const math_vec3 *worldPos)
{
  struct tileLight_SpawnInit initData;

  initData.position[0] = worldPos->x;
  initData.position[1] = worldPos->y - 1.0f;
  initData.position[2] = worldPos->z;
  initData.radius = 6.0f;
  initData.palette = weapons_LightsPalette_704070;
  initData.animFrameStart = 0;
  initData.animFrameEnd = 16;
  initData.animSpeed = 20.0f;
  initData.updateFlags = 0x300;
  /* MSG_EVENT_INIT payload: struct tileLight_SpawnInit. */
  return message_NewObject_46DB96(tileLight_HandleMessage_4D40E1, &initData, (enum message_FlagWord)2, 0xFu);
}

uint16_t __cdecl weapons_SpawnTileLightColored_4C3CC8(const math_vec3 *worldPos, uint8_t colorBaseIdx)
{
  struct tileLight_SpawnInit initData;

  initData.position[0] = worldPos->x;
  initData.position[1] = worldPos->y - 1.0f;
  initData.position[2] = worldPos->z;
  initData.radius = 6.0f;
  initData.palette = weapons_LightsPalette_704070;
  initData.animFrameStart = colorBaseIdx;
  initData.animFrameEnd = (uint8_t)(colorBaseIdx + 16);
  initData.animSpeed = 20.0f;
  initData.updateFlags = 0x300;
  /* MSG_EVENT_INIT payload: struct tileLight_SpawnInit. */
  return message_NewObject_46DB96(tileLight_HandleMessage_4D40E1, &initData, (enum message_FlagWord)2, 0xFu);
}
