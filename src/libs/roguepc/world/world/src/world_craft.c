/**
 * @file world_craft.c
 * @brief Per-craft-slot accessors.
 *
 * world_GetCraftPositionVec_4D9D30, world_GetCraftXform_4D9D43,
 * world_GetCraftSelectedCraftIdx_4D9D56, world_GetCraftSplineSlot_4D9D6A,
 * world_GetPlayerCraftMsgId_4D9D7D.
 *
 * Each indexes world_CraftSlots_704D40 with the 0x2A0-byte slot stride; the
 * array has one element, so only index 0 is a valid slot.
 *
 * Original source: world.c (D:\Scoundrel\Code\RoguePC\src\world\world.c).
 */

#include "internal/world_internal.h"

//----- (004D9D30) --------------------------------------------------------
math_vec3 *__cdecl world_GetCraftPositionVec_4D9D30(int craftIndex)
{
  return &world_CraftSlots_704D40[craftIndex].cv.pose.position;
}

//----- (004D9D43) --------------------------------------------------------
math_pose *__cdecl world_GetCraftXform_4D9D43(int craftIndex)
{
  return &world_CraftSlots_704D40[craftIndex].cv.pose;
}

//----- (004D9D56) --------------------------------------------------------
int __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex)
{
  return world_CraftSlots_704D40[craftIndex].cv.selectedCraftIdx;
}

//----- (004D9D6A) --------------------------------------------------------
uint16_t *__cdecl world_GetCraftSplineSlot_4D9D6A(int craftIndex)
{
  return world_CraftSlots_704D40[craftIndex].cv.playerSplineIds;
}

//----- (004D9D7D) --------------------------------------------------------
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx)
{
  return world_CraftSlots_704D40[viewportIdx].playerCraftMsgId; // 16-bit load: only AX is the result
}
