/**
 * @file world_lod.c
 * @brief Terrain LOD parameter setters + per-frame LOD scalar compute, plus
 *        the base map-node budget constant.
 *
 * world_GetBaseMapNodeBudget_46CB62, world_SetLODVisThreshold_4D8A7F,
 * world_SetLODDistancePair_4D8A8C, world_SetActiveLODDistances_4D8AA2,
 * world_ComputeLODFromCamera_4D8AAF.
 *
 * Original source: world.c (D:\Scoundrel\Code\RoguePC\src\world\world.c).
 */

#include "internal/world_internal.h"

//----- (0046CB62) --------------------------------------------------------
int __cdecl world_GetBaseMapNodeBudget_46CB62(void)
{
  return 2000;                                  // constant-true test (mov eax,1; test eax,eax): the per-level switch is unreachable
}

//----- (004D8A7F) --------------------------------------------------------
void __cdecl world_SetLODVisThreshold_4D8A7F(float threshold)
{
  world_LODVisThreshold_6507F4 = threshold;
}

//----- (004D8A8C) --------------------------------------------------------
void __cdecl world_SetLODDistancePair_4D8A8C(float dist0, float dist1)
{
  world_LODDist0_650744 = dist0;
  world_LODDist1_650748 = dist1;
}

//----- (004D8AA2) --------------------------------------------------------
void __cdecl world_SetActiveLODDistances_4D8AA2(app_lod_distances *distances)
{
  world_ActiveLODDistances_6508DC = distances;
}

//----- (004D8AAF) --------------------------------------------------------
void __cdecl world_ComputeLODFromCamera_4D8AAF(struct hal_scene_view *viewCamera)
{
  double cullBase; // st7
  float cameraY; // [esp+0h] [ebp-4h]

  /* matrix.m[10] = translation Y = camera position y */
  cameraY = viewport_States_705000[0].activeCamera->matrix.m[10];
  /* fcomp + test ah,41h: y <= low, or unordered, passes the first test;
   * the band test needs low > high (ordered) */
  if ( !(cameraY > world_LODLowHeight_6507F0) && world_LODLowHeight_6507F0 > world_LODHighHeight_65074C )
  {
    if ( cameraY >= world_LODHighHeight_65074C )
      world_ActiveLODScalar_602710 = (float)(((double)world_LODDist1_650748 - world_LODDist0_650744)
                                           * ((double)cameraY - world_LODLowHeight_6507F0)
                                           / ((double)world_LODHighHeight_65074C - world_LODLowHeight_6507F0)
                                           + world_LODDist0_650744);
    else
      world_ActiveLODScalar_602710 = world_LODDist1_650748;
  }
  else
  {
    world_ActiveLODScalar_602710 = world_LODDist0_650744;
  }
  if ( game_levelId_704264 == 10 )              /* GAME_LV_TALORAAN, 32-bit compare */
    world_ActiveLODScalar_602710 = 22.0f;
  if ( game_levelId_704264 == 2 || game_levelId_704264 == 19 ) /* GAME_LV_NONNAH, GAME_LV_LEC_LOGO */
  {
    world_LODCullDistanceSq_6528E4 = 0.0f;
  }
  else
  {
    /* fst rounds fogStart * 0.7f (flt_5C1594) to float; the next fmul uses
     * that rounded value with the unrounded st value */
    cullBase = (double)world_FogStartFraction_703F44 * 0.7f;
    world_LODCullDistanceSq_6528E4 = (float)cullBase;
    world_LODCullDistanceSq_6528E4 = (float)(cullBase
                                           * world_LODCullDistanceSq_6528E4
                                           * world_ActiveLODScalar_602710
                                           * world_ActiveLODScalar_602710);
  }
  /* viewCamera->farClip = (scalar - scalar/4 + 1) * 2 */
  viewCamera->farClip = (float)(((double)world_ActiveLODScalar_602710 - world_ActiveLODScalar_602710 / 4.0f + 1.0f)
                              * 2.0f);
}
