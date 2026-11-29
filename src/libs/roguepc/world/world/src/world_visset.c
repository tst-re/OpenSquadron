/**
 * @file world_visset.c
 * @brief Per-frame visible heightmap-tile set (view pyramid -> tile span ->
 *        height-slab cull -> distance sort -> LOD / morph -> render chains),
 *        plus the load-time cell micro-stencil smoothing.
 *
 * world_BuildVisibleTileSet_4D5543, world_AdvanceTileLightFrame_4D57D2,
 * world_ComputeFrustumTileBounds_4D57DC, world_RasterizeTriangleToTileMask_4D5B20,
 * world_BuildScanlineLeft_4D616A, world_BuildScanlineRight_4D62B4,
 * world_QueryTileSpanInBounds_4D63FF, world_BinTileSpanByLOD_4D6A50,
 * world_BuildCellMicroStencils_4D72E8.
 *
 * Floating point: the binary is x87 code that keeps every expression chain
 * in a register (53-bit precision control) and rounds to float only where it
 * stores to a float slot. The expressions below therefore start each chain
 * with a (double) operand and assign to float where the binary stores a
 * float, so the results do not depend on how the compiler evaluates float
 * subexpressions. Comparisons use the C operators; they differ from the
 * binary's fcomp / test ah pattern only for NaN operands (degenerate input).
 *
 * Original source: world.c (D:\Scoundrel\Code\RoguePC\src\world\world.c).
 */

#include "internal/world_internal.h"

//----- (004D5543) --------------------------------------------------------
/** @brief Per-frame terrain visibility: view pyramid -> visible tiles -> LOD -> render chains. */
void *__cdecl world_BuildVisibleTileSet_4D5543(math_vec3 *outRenderOrigin, void **outNearChain, float fovDegrees)
{
  double halfFovRad; // st7
  double sinHalfFov; // [esp+10h] [ebp-54h]
  math_matrix4x3 tileMatrix; // [esp+1Ch] [ebp-48h] BYREF
  math_matrix4x3 *cameraMatrix; // [esp+4Ch] [ebp-18h]
  math_vec3 cornerDir; // [esp+50h] [ebp-14h] BYREF
  world_tile_sort_node *farthest; // [esp+5Ch] [ebp-8h]
  float fovTrig; // [esp+60h] [ebp-4h]
  float fovPadded; // [esp+74h] [ebp+10h]

  cameraMatrix = &viewport_States_705000[0].activeCamera->matrix;
  world_AdvanceTileLightFrame_4D57D2();
  tileLight_DColBufFree_704028 = tileLight_DColBufCount_704010;
  tileLight_DColBufCurrent_704030 = (uint8_t *)tileLight_DColBufs_704018[render_FrameCounter_704FE4 & 1];
  world_FrustumCornersTile_650898[0].x = (float)(((double)cameraMatrix->m[9] - world_hmap_703FA0.originXCached) / 2.0);
  world_FrustumCornersTile_650898[0].y = (float)(((double)cameraMatrix->m[10] - world_hmap_703FA0.vBias) / 2.0);
  world_FrustumCornersTile_650898[0].z = (float)(((double)cameraMatrix->m[11] - world_hmap_703FA0.originZCached) / 2.0);
  fovPadded = (float)((double)fovDegrees + 4.0);
  cornerDir.x = (float)(-4.0 * (double)world_LODVisThreshold_6507F4);
  cornerDir.y = -3.0f;
  halfFovRad = (double)fovPadded / 2.0 * 3.1415927f / 180.0;
  fovTrig = (float)halfFovRad;
  sinHalfFov = sin(halfFovRad);
  fovTrig = (float)(sinHalfFov / cos((double)fovTrig));
  cornerDir.z = (float)(3.0 / (double)fovTrig);
  fovTrig = (float)sin((90.0 - (double)fovPadded / 2.0) * 3.1415927f / 180.0);
  world_FrustumCornerDist_602714 = (float)((double)world_ActiveLODScalar_602710 * world_LODVisThreshold_6507F4 / fovTrig);
  math_Vec3Normalize_568A80(&cornerDir);
  cornerDir.x = (float)((double)cornerDir.x * world_FrustumCornerDist_602714);
  cornerDir.y = (float)((double)cornerDir.y * world_FrustumCornerDist_602714);
  cornerDir.z = (float)((double)cornerDir.z * world_FrustumCornerDist_602714);
  memcpy(&tileMatrix, cameraMatrix, 0x30u);
  tileMatrix.m[9] = world_FrustumCornersTile_650898[0].x;
  tileMatrix.m[10] = world_FrustumCornersTile_650898[0].y;
  tileMatrix.m[11] = world_FrustumCornersTile_650898[0].z;
  math_TransformPoint_568950(&tileMatrix, &cornerDir, &world_FrustumCornersTile_650898[1]);
  cornerDir.x = -cornerDir.x;
  math_TransformPoint_568950(&tileMatrix, &cornerDir, &world_FrustumCornersTile_650898[2]);
  cornerDir.y = -cornerDir.y;
  math_TransformPoint_568950(&tileMatrix, &cornerDir, &world_FrustumCornersTile_650898[3]);
  cornerDir.x = -cornerDir.x;
  math_TransformPoint_568950(&tileMatrix, &cornerDir, &world_FrustumCornersTile_650898[4]);
  outRenderOrigin->x = (float)((double)(int32_t)((double)world_hmap_703FA0.originXCached / 2.0
                                                 + world_FrustumCornersTile_650898[0].x)
                             * 2.0);
  outRenderOrigin->z = (float)((double)(int32_t)((double)world_hmap_703FA0.originZCached / 2.0
                                                 + world_FrustumCornersTile_650898[0].z)
                             * 2.0);
  outRenderOrigin->y = world_hmap_703FA0.vBias;
  world_ComputeFrustumTileBounds_4D57DC(world_FrustumCornersTile_650898);
  farthest = world_QueryTileSpanInBounds_4D63FF(world_FrustumCornersTile_650898, outRenderOrigin);
  if ( !farthest )
    return NULL;
  world_BinTileSpanByLOD_4D6A50(farthest, outNearChain);
  return &farthest->tile->draw;
}

//----- (004D57D2) --------------------------------------------------------
/** @brief Advance the tile-cache age buckets by one frame.
 *  Original: world.c */
void __cdecl world_AdvanceTileLightFrame_4D57D2(void)
{
  tileCache_AdvanceAgeBuckets_4D079B();
}

//----- (004D57DC) --------------------------------------------------------
/** @brief Tile bounding box of the view pyramid and the per-tile height slab.
 *  Original: world.c */
void __cdecl world_ComputeFrustumTileBounds_4D57DC(math_vec3 *cornersTile)
{
  int endZ; // [esp+0h] [ebp-6Ch]
  int originZ; // [esp+4h] [ebp-68h]
  int endX; // [esp+8h] [ebp-64h]
  int originX; // [esp+Ch] [ebp-60h]
  float maxZ; // [esp+10h] [ebp-5Ch]
  float maxX; // [esp+14h] [ebp-58h]
  math_vec3 rel[5]; // [esp+18h] [ebp-54h] BYREF
  int row; // [esp+54h] [ebp-18h]
  float quantizeScale; // [esp+58h] [ebp-14h]
  int i; // [esp+5Ch] [ebp-10h]
  int col; // [esp+60h] [ebp-Ch]
  float minX; // [esp+64h] [ebp-8h]
  float minZ; // [esp+68h] [ebp-4h]

  quantizeScale = (float)(512.0 / (double)world_hmap_703FA0.vScale);
  maxX = cornersTile->x;
  minX = cornersTile->x;
  maxZ = cornersTile->z;
  minZ = maxZ;
  for ( i = 1; i < 5; ++i )
  {
    if ( cornersTile[i].x >= minX )
    {
      if ( cornersTile[i].x > maxX )
        maxX = cornersTile[i].x;
    }
    else
    {
      minX = cornersTile[i].x;
    }
    if ( cornersTile[i].z >= minZ )
    {
      if ( cornersTile[i].z > maxZ )
        maxZ = cornersTile[i].z;
    }
    else
    {
      minZ = cornersTile[i].z;
    }
  }
  if ( minX >= 0.0f )
    originX = (int32_t)minX;
  else
    originX = (int32_t)minX - 1;
  world_VisTileOriginX_650738 = originX;
  if ( maxX < 0.0f )
    endX = (int32_t)maxX;
  else
    endX = (int32_t)maxX + 1;
  world_VisTileSpanX_6508D4 = endX;
  if ( minZ >= 0.0f )
    originZ = (int32_t)minZ;
  else
    originZ = (int32_t)minZ - 1;
  world_VisTileOriginZ_65073C = originZ;
  if ( maxZ < 0.0f )
    endZ = (int32_t)maxZ;
  else
    endZ = (int32_t)maxZ + 1;
  world_VisTileSpanZ_6508D8 = endZ;
  for ( i = 0; i < 5; ++i )
  {
    rel[i].x = (float)((double)cornersTile[i].x - (double)world_VisTileOriginX_650738);
    rel[i].y = cornersTile[i].y;
    rel[i].z = (float)((double)cornersTile[i].z - (double)world_VisTileOriginZ_65073C);
  }
  world_VisTileSpanX_6508D4 -= world_VisTileOriginX_650738;
  world_VisTileSpanZ_6508D8 -= world_VisTileOriginZ_65073C;
  for ( row = 0; row < world_VisTileSpanZ_6508D8; ++row )
  {
    for ( col = 0; col < world_VisTileSpanX_6508D4; ++col )
    {
      world_VisTileHeightMin_6518E0[64 * row + col] = -128;
      world_VisTileHeightMax_6508E0[64 * row + col] = -128;
    }
  }
  world_RasterizeTriangleToTileMask_4D5B20(rel, &rel[1], &rel[2], quantizeScale);
  world_RasterizeTriangleToTileMask_4D5B20(rel, &rel[2], &rel[3], quantizeScale);
  world_RasterizeTriangleToTileMask_4D5B20(rel, &rel[3], &rel[4], quantizeScale);
  world_RasterizeTriangleToTileMask_4D5B20(rel, &rel[4], &rel[1], quantizeScale);
  world_RasterizeTriangleToTileMask_4D5B20(&rel[1], &rel[4], &rel[3], quantizeScale);
  world_RasterizeTriangleToTileMask_4D5B20(&rel[3], &rel[2], &rel[1], quantizeScale);
}

//----- (004D5B20) --------------------------------------------------------
/** @brief Rasterise one pyramid face over the tile grid, storing its quantised plane height per tile.
 *  Original: world.c */
void __cdecl world_RasterizeTriangleToTileMask_4D5B20(math_vec3 *p0, math_vec3 *p1, math_vec3 *p2, float quantizeScale)
{
  double cross2d; // st7
  int row0; // eax
  double planeYMinX; // st7
  double planeYMinZ; // st7
  double quantYMin; // st7
  int rowBaseMin; // esi
  int8_t heightByteMin; // al
  double planeYMaxX; // st7
  double planeYMaxZ; // st7
  double quantYMax; // st7
  int rowBaseMax; // esi
  int8_t heightByteMax; // al
  int rightAfter02; // [esp-4h] [ebp-80h]
  int leftAfter02; // [esp-4h] [ebp-80h]
  int rightAfter01; // [esp-4h] [ebp-80h]
  int leftAfter01; // [esp-4h] [ebp-80h]
  float maxByteLow; // [esp+4h] [ebp-78h]
  float maxByteValue; // [esp+8h] [ebp-74h]
  float minByteLow; // [esp+18h] [ebp-64h]
  float minByteValue; // [esp+1Ch] [ebp-60h]
  float absCross2d; // [esp+2Ch] [ebp-50h]
  int colEndMin; // [esp+30h] [ebp-4Ch]
  int colEndMax; // [esp+30h] [ebp-4Ch]
  math_vec3 edge02; // [esp+34h] [ebp-48h] BYREF
  math_vec3 edge01; // [esp+40h] [ebp-3Ch] BYREF
  int lastRow; // [esp+4Ch] [ebp-30h]
  math_vec3 *rotateTmp; // [esp+50h] [ebp-2Ch]
  int row; // [esp+54h] [ebp-28h]
  float planeY; // [esp+58h] [ebp-24h]
  int xb; // [esp+5Ch] [ebp-20h]
  int scanRow; // [esp+60h] [ebp-1Ch]
  int xa; // [esp+64h] [ebp-18h]
  int col; // [esp+68h] [ebp-14h]
  math_vec3 normal; // [esp+6Ch] [ebp-10h] BYREF
  float planeD; // [esp+78h] [ebp-4h]

  while ( p0->z > p1->z || p0->z > p2->z )
  {
    rotateTmp = p0;
    p0 = p1;
    p1 = p2;
    p2 = rotateTmp;
  }
  edge01.x = p1->x - p0->x;
  edge01.y = p1->y - p0->y;
  edge01.z = p1->z - p0->z;
  edge02.x = p2->x - p0->x;
  edge02.y = p2->y - p0->y;
  edge02.z = p2->z - p0->z;
  math_Vec3Cross_568B20(&normal, &edge01, &edge02);
  math_Vec3Normalize_568A80(&normal);
  /* planeD's slot first holds cross2d, then |cross2d|. */
  if ( normal.y >= 0.2
    || normal.y <= -0.2
    || ((cross2d = (double)edge01.z * edge02.x - (double)edge01.x * edge02.z, planeD = (float)cross2d, cross2d >= 0.0)
      ? (absCross2d = planeD)
      : (absCross2d = -planeD),
        (planeD = absCross2d, absCross2d >= 10.0f) || planeD <= -10.0f) )
  {
    planeD = (float)(-(double)p0->x * normal.x + -(double)p0->y * normal.y + -(double)p0->z * normal.z);
    if ( p1->z <= p2->z )
    {
      if ( (double)p2->z - p0->z == 0.0
        || (double)p1->z - p0->z == 0.0
        || ((double)p2->x - p0->x) / ((double)p2->z - p0->z) - ((double)p1->x - p0->x) / ((double)p1->z - p0->z) < 0.0 )
      {
        xa = world_BuildScanlineLeft_4D616A(p0, p2, 0);
        rightAfter01 = world_BuildScanlineRight_4D62B4(p0, p1, 0);
        xb = world_BuildScanlineRight_4D62B4(p1, p2, rightAfter01);
      }
      else
      {
        leftAfter01 = world_BuildScanlineLeft_4D616A(p0, p1, 0);
        xa = world_BuildScanlineLeft_4D616A(p1, p2, leftAfter01);
        xb = world_BuildScanlineRight_4D62B4(p0, p2, 0);
      }
    }
    else if ( (double)p1->z - p0->z == 0.0
           || (double)p2->z - p0->z == 0.0
           || ((double)p1->x - p0->x) / ((double)p1->z - p0->z) - ((double)p2->x - p0->x) / ((double)p2->z - p0->z) < 0.0 )
    {
      xa = world_BuildScanlineLeft_4D616A(p0, p1, 0);
      rightAfter02 = world_BuildScanlineRight_4D62B4(p0, p2, 0);
      xb = world_BuildScanlineRight_4D62B4(p2, p1, rightAfter02);
    }
    else
    {
      leftAfter02 = world_BuildScanlineLeft_4D616A(p0, p2, 0);
      xa = world_BuildScanlineLeft_4D616A(p2, p1, leftAfter02);
      xb = world_BuildScanlineRight_4D62B4(p0, p1, 0);
    }
    if ( xa != xb )
      _assert(XA_EQ_XB_60277C, WORLD_PC_C_602750, 422);
    row0 = (int32_t)p0->z;
    lastRow = xa + row0;
    if ( normal.y <= 0.0f )
    {
      row = (int32_t)p0->z;
      scanRow = 0;
      while ( row <= lastRow )
      {
        col = world_ScanlineFirstCol_650750[scanRow];
        colEndMax = world_ScanlineLastCol_6507F8[scanRow];
        while ( col <= colEndMax )
        {
          planeY = (float)(-(double)planeD / normal.y);
          if ( normal.x <= 0.0f )
            planeYMaxX = planeY - (double)col * normal.x / normal.y;
          else
            planeYMaxX = planeY - (double)(col + 1) * normal.x / normal.y;
          planeY = (float)planeYMaxX;
          if ( normal.z <= 0.0f )
            planeYMaxZ = planeY - (double)row * normal.z / normal.y;
          else
            planeYMaxZ = planeY - (double)(row + 1) * normal.z / normal.y;
          planeY = (float)planeYMaxZ;
          quantYMax = (double)(int32_t)((double)planeY * quantizeScale);
          planeY = (float)quantYMax;
          if ( quantYMax <= 127.0 )
          {
            if ( planeY >= -128.0f )
              maxByteLow = planeY;
            else
              maxByteLow = -128.0f;
            maxByteValue = maxByteLow;
          }
          else
          {
            maxByteValue = 127.0f;
          }
          planeY = maxByteValue;
          rowBaseMax = row << 6;
          heightByteMax = (int8_t)(int32_t)maxByteValue;
          world_VisTileHeightMax_6508E0[rowBaseMax + col++] = heightByteMax;
        }
        ++row;
        ++scanRow;
      }
    }
    else
    {
      row = (int32_t)p0->z;
      scanRow = 0;
      while ( row <= lastRow )
      {
        col = world_ScanlineFirstCol_650750[scanRow];
        colEndMin = world_ScanlineLastCol_6507F8[scanRow];
        while ( col <= colEndMin )
        {
          planeY = (float)(-(double)planeD / normal.y);
          if ( normal.x <= 0.0f )
            planeYMinX = planeY - (double)col * normal.x / normal.y;
          else
            planeYMinX = planeY - (double)(col + 1) * normal.x / normal.y;
          planeY = (float)planeYMinX;
          if ( normal.z <= 0.0f )
            planeYMinZ = planeY - (double)row * normal.z / normal.y;
          else
            planeYMinZ = planeY - (double)(row + 1) * normal.z / normal.y;
          planeY = (float)planeYMinZ;
          quantYMin = (double)(int32_t)((double)planeY * quantizeScale);
          planeY = (float)quantYMin;
          if ( quantYMin <= 127.0 )
          {
            if ( planeY >= -128.0f )
              minByteLow = planeY;
            else
              minByteLow = -128.0f;
            minByteValue = minByteLow;
          }
          else
          {
            minByteValue = 127.0f;
          }
          planeY = minByteValue;
          rowBaseMin = row << 6;
          heightByteMin = (int8_t)(int32_t)minByteValue;
          world_VisTileHeightMin_6518E0[rowBaseMin + col++] = heightByteMin;
        }
        ++row;
        ++scanRow;
      }
    }
  }
}

//----- (004D616A) --------------------------------------------------------
/** @brief Left edge chain: first covered tile column per row along the edge p0 -> p1.
 *  Original: world.c */
int __cdecl world_BuildScanlineLeft_4D616A(math_vec3 *p0, math_vec3 *p1, int scanIdx)
{
  double slopeD; // st7
  int zEnd; // [esp+8h] [ebp-Ch]
  int zRow; // [esp+Ch] [ebp-8h]
  int zScan; // [esp+Ch] [ebp-8h]
  float slope; // [esp+10h] [ebp-4h]

  if ( p1->z > p0->z )
  {
    zRow = (int32_t)p0->z;
    zEnd = (int32_t)p1->z;
    slopeD = ((double)p1->x - p0->x) / ((double)p1->z - p0->z);
    slope = (float)slopeD;
    if ( slopeD >= 0.0 )
    {
      if ( !scanIdx || (double)world_ScanlineFirstCol_650750[scanIdx] > p0->x )
        world_ScanlineFirstCol_650750[scanIdx] = (int16_t)(int32_t)p0->x;
      for ( zScan = zRow + 1; zScan <= zEnd; ++zScan )
        world_ScanlineFirstCol_650750[++scanIdx] = (int16_t)(int32_t)(((double)zScan - p0->z) * slope + p0->x);
    }
    else
    {
      while ( zRow < zEnd )
        world_ScanlineFirstCol_650750[scanIdx++] = (int16_t)(int32_t)(((double)++zRow - p0->z) * slope + p0->x);
      world_ScanlineFirstCol_650750[scanIdx] = (int16_t)(int32_t)p1->x;
    }
  }
  return scanIdx;
}

//----- (004D62B4) --------------------------------------------------------
/** @brief Right edge chain: last covered tile column per row along the edge p0 -> p1.
 *  Original: world.c */
int __cdecl world_BuildScanlineRight_4D62B4(math_vec3 *p0, math_vec3 *p1, int scanIdx)
{
  double slopeD; // st7
  int zEnd; // [esp+8h] [ebp-Ch]
  int zRow; // [esp+Ch] [ebp-8h]
  int zScan; // [esp+Ch] [ebp-8h]
  float slope; // [esp+10h] [ebp-4h]

  if ( p1->z > p0->z )
  {
    zRow = (int32_t)p0->z;
    zEnd = (int32_t)p1->z;
    slopeD = ((double)p1->x - p0->x) / ((double)p1->z - p0->z);
    slope = (float)slopeD;
    if ( slopeD >= 0.0 )
    {
      while ( zRow < zEnd )
        world_ScanlineLastCol_6507F8[scanIdx++] = (int16_t)(int32_t)(((double)++zRow - p0->z) * slope + p0->x);
      world_ScanlineLastCol_6507F8[scanIdx] = (int16_t)(int32_t)p1->x;
    }
    else
    {
      if ( !scanIdx || (double)world_ScanlineLastCol_6507F8[scanIdx] < p0->x )
        world_ScanlineLastCol_6507F8[scanIdx] = (int16_t)(int32_t)p0->x;
      for ( zScan = zRow + 1; zScan <= zEnd; ++zScan )
        world_ScanlineLastCol_6507F8[++scanIdx] = (int16_t)(int32_t)(((double)zScan - p0->z) * slope + p0->x);
    }
  }
  return scanIdx;
}

//----- (004D63FF) --------------------------------------------------------
/** @brief Cull the span tiles against the height slab, acquire the visible ones and insertion-sort them
 *  by distance.
 *  Original: world.c */
world_tile_sort_node *__cdecl world_QueryTileSpanInBounds_4D63FF(math_vec3 *cameraTile, math_vec3 *renderOrigin)
{
  int spanX; // [esp+8h] [ebp-38h]
  world_HMapCell *cell; // [esp+Ch] [ebp-34h]
  tileCache_TileDrawHeader *hdr; // [esp+10h] [ebp-30h]
  int spanZ; // [esp+14h] [ebp-2Ch]
  float dz; // [esp+18h] [ebp-28h]
  world_tile_sort_node *cursor; // [esp+1Ch] [ebp-24h]
  int32_t row; // [esp+20h] [ebp-20h]
  int32_t col; // [esp+24h] [ebp-1Ch]
  uint16_t *wordCursor; // [esp+28h] [ebp-18h]
  int clampedWalk; // [esp+2Ch] [ebp-14h]
  float dx; // [esp+30h] [ebp-10h]
  world_tile_sort_node *farthestNode; // [esp+34h] [ebp-Ch]
  int poolUsed; // [esp+38h] [ebp-8h]
  world_tile_sort_node *node; // [esp+3Ch] [ebp-4h]

  spanX = world_VisTileSpanX_6508D4;
  spanZ = world_VisTileSpanZ_6508D8;
  wordCursor = &world_hmap_703FA0.words[world_VisTileOriginZ_65073C * world_hmap_703FA0.gridWidth
                                        + world_VisTileOriginX_650738];
  dz = (float)((double)world_VisTileOriginZ_65073C - cameraTile->z + 0.5);
  cursor = NULL;
  farthestNode = cursor;
  poolUsed = 0;
  clampedWalk = 0;
  if ( world_VisTileOriginX_650738 >= 0 )
  {
    if ( world_VisTileOriginX_650738 < world_hmap_703FA0.gridWidth )
    {
      wordCursor = &world_hmap_703FA0.words[world_VisTileOriginX_650738];
    }
    else
    {
      wordCursor = &world_hmap_703FA0.words[world_hmap_703FA0.gridWidth - 1];
      clampedWalk = 1;
    }
  }
  else
  {
    wordCursor = world_hmap_703FA0.words;
    clampedWalk = 1;
  }
  if ( world_VisTileOriginZ_65073C < world_hmap_703FA0.gridHeight )
  {
    if ( world_VisTileOriginZ_65073C >= 0 )
      wordCursor += world_VisTileOriginZ_65073C * world_hmap_703FA0.gridWidth;
    else
      clampedWalk = 1;
  }
  else
  {
    wordCursor += (world_hmap_703FA0.gridHeight - 1) * world_hmap_703FA0.gridWidth;
    clampedWalk = 1;
  }
  if ( world_VisTileSpanX_6508D4 + world_VisTileOriginX_650738 >= world_hmap_703FA0.gridWidth )
    clampedWalk = 1;
  if ( world_VisTileSpanZ_6508D8 + world_VisTileOriginZ_65073C >= world_hmap_703FA0.gridHeight )
    clampedWalk = 1;
  for ( row = 0; row < spanZ; ++row )
  {
    dx = (float)((double)world_VisTileOriginX_650738 - cameraTile->x + 0.5);
    for ( col = 0; col < spanX; ++col )
    {
      if ( world_VisTileHeightMax_6508E0[64 * row + col] == -128
        && world_VisTileHeightMin_6518E0[64 * row + col] == -128 )
      {
        world_VisTileNodeGrid_64C738[64 * row + col] = NULL;
      }
      else
      {
        cell = &world_hmap_703FA0.cells[*wordCursor & WORLD_HMAPWORD_CELL_INDEX_MASK];
        if ( cell->maxHeight <= world_VisTileHeightMax_6508E0[64 * row + col]
          && cell->minHeight >= world_VisTileHeightMin_6518E0[64 * row + col] )
        {
          node = &world_SortedPool_703F90[poolUsed++];
          if ( poolUsed >= world_MaxTiles_650740 )
            break;
          node->tile = tileCache_LookupOrAcquire_4CF9A6(
                         world_VisTileOriginX_650738 + col,
                         world_VisTileOriginZ_65073C + row,
                         1);
          if ( node->tile )
          {
            node->distSq = (float)((double)dx * dx + (double)dz * dz);
            node->spanX = col;
            node->spanZ = row;
            tileCache_InsertTile_4D01CA(node->tile, 1.0f);
          }
          if ( node->tile )
          {
            world_VisTileNodeGrid_64C738[64 * row + col] = node;
            hdr = &node->tile->draw;
            hdr->offsetX = (int16_t)(int32_t)(((double)(world_VisTileOriginX_650738 + col) * 2.0
                                               + world_hmap_703FA0.worldOriginX
                                               - renderOrigin->x)
                                              * 512.0
                                              / 2.0);
            hdr->offsetZ = (int16_t)(int32_t)(((double)(world_VisTileOriginZ_65073C + row) * 2.0
                                               + world_hmap_703FA0.worldOriginZ
                                               - renderOrigin->z)
                                              * 512.0
                                              / 2.0);
            hdr->offsetY = 0;
            hdr->lod[0] = 0;
            if ( cursor )
            {
              if ( node->distSq <= cursor->distSq )
              {
                while ( cursor->nearer && node->distSq < cursor->nearer->distSq )
                  cursor = cursor->nearer;
                node->nearer = cursor->nearer;
                if ( node->nearer )
                  node->nearer->farther = node;
                node->farther = cursor;
                cursor->nearer = node;
              }
              else
              {
                while ( cursor->farther && node->distSq > cursor->farther->distSq )
                  cursor = cursor->farther;
                node->farther = cursor->farther;
                if ( node->farther )
                  node->farther->nearer = node;
                else
                  farthestNode = node;
                node->nearer = cursor;
                cursor->farther = node;
              }
            }
            else
            {
              farthestNode = node;
              node->nearer = NULL;
              node->farther = NULL;
            }
            cursor = node;
          }
          else
          {
            --poolUsed;
            world_VisTileHeightMin_6518E0[64 * row + col] = 126;
            world_VisTileHeightMax_6508E0[64 * row + col] = 126;
            world_VisTileNodeGrid_64C738[64 * row + col] = NULL;
          }
        }
        else
        {
          world_VisTileHeightMin_6518E0[64 * row + col] = 127;
          world_VisTileHeightMax_6508E0[64 * row + col] = 127;
          world_VisTileNodeGrid_64C738[64 * row + col] = NULL;
        }
      }
      if ( clampedWalk )
      {
        if ( world_VisTileOriginX_650738 + col >= 0
          && col + world_VisTileOriginX_650738 + 1 < world_hmap_703FA0.gridWidth )
        {
          ++wordCursor;
        }
      }
      else
      {
        ++wordCursor;
      }
      dx = dx + 1.0f;
    }
    if ( clampedWalk )
    {
      if ( world_VisTileOriginX_650738 >= 0 )
      {
        if ( world_VisTileOriginX_650738 < world_hmap_703FA0.gridWidth )
          wordCursor = &world_hmap_703FA0.words[world_VisTileOriginX_650738];
        else
          wordCursor = &world_hmap_703FA0.words[world_hmap_703FA0.gridWidth - 1];
      }
      else
      {
        wordCursor = world_hmap_703FA0.words;
      }
      if ( world_VisTileOriginZ_65073C + row + 1 < world_hmap_703FA0.gridHeight )
      {
        if ( row + world_VisTileOriginZ_65073C >= 0 )
          wordCursor += (world_VisTileOriginZ_65073C + row + 1) * world_hmap_703FA0.gridWidth;
      }
      else
      {
        wordCursor += (world_hmap_703FA0.gridHeight - 1) * world_hmap_703FA0.gridWidth;
      }
    }
    else
    {
      wordCursor += world_hmap_703FA0.gridWidth - spanX;
    }
    dz = dz + 1.0f;
  }
  return farthestNode;
}

//----- (004D6A50) --------------------------------------------------------
/** @brief Assign LOD / morph per visible tile, shade it, link the render chains and fix LOD seams.
 *  Original: world.c */
int __cdecl world_BinTileSpanByLOD_4D6A50(world_tile_sort_node *farthest, void **outNearChain)
{
  tileCache_TileDrawHeader *hdr; // [esp+8h] [ebp-30h]
  tileCache_TileDrawHeader *hdrPass2; // [esp+8h] [ebp-30h]
  tileCache_TileDrawHeader *hdrPass3; // [esp+8h] [ebp-30h]
  world_tile_sort_node *nbrMinusZ; // [esp+Ch] [ebp-2Ch]
  world_tile_sort_node *nbrPlusZ; // [esp+Ch] [ebp-2Ch]
  world_tile_sort_node *nbrMinusX; // [esp+Ch] [ebp-2Ch]
  world_tile_sort_node *nbrPlusX; // [esp+Ch] [ebp-2Ch]
  world_tile_sort_node *edgeNbrMinusZ; // [esp+Ch] [ebp-2Ch]
  world_tile_sort_node *edgeNbrMinusX; // [esp+Ch] [ebp-2Ch]
  int lod; // [esp+10h] [ebp-28h]
  int spanZ; // [esp+10h] [ebp-28h]
  int nodeSpanZ; // [esp+10h] [ebp-28h]
  int lodIndex; // [esp+18h] [ebp-20h]
  int spanX; // [esp+18h] [ebp-20h]
  int nodeSpanX; // [esp+18h] [ebp-20h]
  tileCache_TileDrawHeader *nearChain; // [esp+1Ch] [ebp-1Ch]
  world_tile_sort_node *lod0Boundary; // [esp+20h] [ebp-18h]
  world_tile_sort_node *lod1First; // [esp+14h] [ebp-24h] written, never read
  int lodCost; // [esp+24h] [ebp-14h]
  tileCache_TileDrawHeader *nbrHdrMinusZ; // [esp+28h] [ebp-10h]
  tileCache_TileDrawHeader *nbrHdrMinusX; // [esp+28h] [ebp-10h]
  world_tile_sort_node *node; // [esp+2Ch] [ebp-Ch]
  world_tile_sort_node *edgeNode; // [esp+2Ch] [ebp-Ch]
  float morph; // [esp+30h] [ebp-8h]
  int16_t tileFlags; // [esp+34h] [ebp-4h]

  nearChain = NULL;
  if ( !farthest )
    return 0;
  lodIndex = 0;
  lod0Boundary = NULL;
  lod1First = farthest;
  while ( farthest->distSq < *(&world_ActiveLODDistances_6508DC->dist1_sq + lodIndex) )
    ++lodIndex;
  node = farthest;
  lodCost = 0;
  while ( 1 )
  {
    hdr = &node->tile->draw;
    tileFlags = node->tile->flags;
    while ( node->distSq < *(&world_ActiveLODDistances_6508DC->dist1_sq + lodIndex) )
    {
      if ( ++lodIndex == 3 )
        lod0Boundary = node->farther;
      else if ( lodIndex == 1 )
        lod1First = node;
    }
    switch ( lodIndex )
    {
      case 0:
        ++lodCost;
        lod = 2;
        morph = 0.0f;
        break;
      case 1:
        lodCost += 2;
        lod = 1;
        morph = (float)(((double)node->distSq - *(&world_ActiveLODDistances_6508DC->dist1_sq + lodIndex))
                      / ((double)*(&world_ActiveLODDistances_6508DC->dist0_sq + lodIndex)
                       - *(&world_ActiveLODDistances_6508DC->dist1_sq + lodIndex)));
        break;
      case 2:
        lodCost += 2;
        lod = 1;
        morph = 0.0f;
        break;
      case 3:
        lodCost += 3;
        lod = 0;
        morph = (float)(((double)node->distSq - *(&world_ActiveLODDistances_6508DC->dist1_sq + lodIndex))
                      / ((double)*(&world_ActiveLODDistances_6508DC->dist0_sq + lodIndex)
                       - *(&world_ActiveLODDistances_6508DC->dist1_sq + lodIndex)));
        break;
      default:
        lodCost += 3;
        lod = 0;
        morph = 0.0f;
        break;
    }
    if ( (tileFlags & 8) != 0 )
    {
      lod = 1;
      morph = 0.0f;
      if ( (loadsave_Flags_70423C[0] & 0x10000000) != 0 )
      {
        node->tile->vertexColor[24].b = 0;
        node->tile->vertexColor[24].g = 0;
        node->tile->vertexColor[20].b = 0;
        node->tile->vertexColor[20].r = 0;
        node->tile->vertexColor[4].b = 0;
        node->tile->vertexColor[4].r = 0;
        node->tile->vertexColor[0].b = 0;
        node->tile->vertexColor[0].g = 0;
      }
    }
    else if ( (tileFlags & 4) != 0 )
    {
      lod = 2;
      if ( (loadsave_Flags_70423C[0] & 0x10000000) != 0 )
      {
        node->tile->vertexColor[0].b = 0xFF;
        node->tile->vertexColor[0].g = 0xFF;
        node->tile->vertexColor[0].r = 0xFF;
        node->tile->vertexColor[4].b = 0;
        node->tile->vertexColor[4].g = 0;
        node->tile->vertexColor[4].r = 0;
        node->tile->vertexColor[20].r = 0xFF;
        node->tile->vertexColor[20].g = 0xFF;
        node->tile->vertexColor[20].b = 0;
        node->tile->vertexColor[24].r = 0xFF;
        node->tile->vertexColor[24].g = 0;
        node->tile->vertexColor[24].b = 0xFF;
      }
    }
    if ( lod == 2 )
    {
      hdr->lod[4] = 2;
      hdr->lod[3] = 2;
      hdr->lod[2] = 2;
      hdr->lod[1] = 2;
      hdr->lod[0] = 2;
      hdr->morph[4] = 0;
      hdr->morph[3] = 0;
      hdr->morph[2] = 0;
      hdr->morph[1] = 0;
      hdr->morph[0] = 0;
    }
    else
    {
      hdr->lod[4] = (uint8_t)lod;
      hdr->lod[3] = (uint8_t)lod;
      hdr->lod[2] = (uint8_t)lod;
      hdr->lod[1] = (uint8_t)lod;
      hdr->lod[0] = (uint8_t)lod;
      hdr->morph[4] = (int16_t)(int32_t)((double)morph * 65535.0f);
      hdr->morph[3] = hdr->morph[4];
      hdr->morph[2] = hdr->morph[3];
      hdr->morph[1] = hdr->morph[2];
      hdr->morph[0] = hdr->morph[1];
    }
    if ( (node->tile->flags & 0xC0) != 0 )
      worldWater_BuildTileStencil_4D9713(node->tile);
    tileLight_ShadeTile_4D3205(node->tile);
    if ( !node->nearer )
      break;
    node->nearer->tile->draw.prev = &node->tile->draw;
    node->tile->draw.next = &node->nearer->tile->draw;
    if ( !nearChain && node->distSq < world_LODCullDistanceSq_6528E4 )
    {
      node->nearer->tile->draw.prev = NULL;
      node->tile->draw.next = NULL;
      nearChain = &node->nearer->tile->draw;
      *outNearChain = nearChain;
    }
    node = node->nearer;
  }
  (void)lod1First;
  node->tile->draw.next = NULL;
  while ( node != lod0Boundary )
  {
    hdrPass2 = &node->tile->draw;
    if ( !node->tile->draw.lod[0] )
    {
      spanX = node->spanX;
      spanZ = node->spanZ;
      if ( spanZ > 0
        && (nbrMinusZ = world_VisTileNodeGrid_64C738[64 * spanZ - 64 + spanX]) != NULL
        && nbrMinusZ->tile->draw.lod[0] == 2
        || spanZ < world_VisTileSpanZ_6508D8 - 1
        && (nbrPlusZ = world_VisTileNodeGrid_64C738[64 * spanZ + 64 + spanX]) != NULL
        && nbrPlusZ->tile->draw.lod[0] == 2
        || spanX > 0
        && (nbrMinusX = world_VisTileNodeGrid_64C738[64 * spanZ + spanX - 1]) != NULL
        && nbrMinusX->tile->draw.lod[0] == 2
        || spanX < world_VisTileSpanX_6508D4 - 1
        && (nbrPlusX = world_VisTileNodeGrid_64C738[64 * spanZ + 1 + spanX]) != NULL
        && nbrPlusX->tile->draw.lod[0] == 2 )
      {
        node->tile->draw.lod[4] = 1;
        hdrPass2->lod[3] = 1;
        hdrPass2->lod[2] = 1;
        hdrPass2->lod[1] = 1;
        hdrPass2->lod[0] = 1;
        hdrPass2->morph[4] = 0;
        hdrPass2->morph[3] = 0;
        hdrPass2->morph[2] = 0;
        hdrPass2->morph[1] = 0;
        hdrPass2->morph[0] = 0;
      }
    }
    node = node->farther;
  }
  for ( edgeNode = farthest; edgeNode; edgeNode = edgeNode->nearer )
  {
    hdrPass3 = &edgeNode->tile->draw;
    nodeSpanX = edgeNode->spanX;
    nodeSpanZ = edgeNode->spanZ;
    if ( nodeSpanZ > 0 )
    {
      edgeNbrMinusZ = world_VisTileNodeGrid_64C738[64 * nodeSpanZ - 64 + nodeSpanX];
      if ( edgeNbrMinusZ )
      {
        nbrHdrMinusZ = &edgeNbrMinusZ->tile->draw;
        if ( edgeNbrMinusZ->tile->draw.lod[0] >= edgeNode->tile->draw.lod[0] )
        {
          edgeNode->tile->draw.lod[3] = edgeNbrMinusZ->tile->draw.lod[4];
          hdrPass3->morph[3] = nbrHdrMinusZ->morph[4];
        }
        else
        {
          edgeNbrMinusZ->tile->draw.lod[4] = edgeNode->tile->draw.lod[3];
          nbrHdrMinusZ->morph[4] = hdrPass3->morph[3];
        }
      }
    }
    if ( nodeSpanX > 0 )
    {
      edgeNbrMinusX = world_VisTileNodeGrid_64C738[64 * nodeSpanZ + nodeSpanX - 1];
      if ( edgeNbrMinusX )
      {
        nbrHdrMinusX = &edgeNbrMinusX->tile->draw;
        if ( edgeNbrMinusX->tile->draw.lod[0] >= hdrPass3->lod[0] )
        {
          hdrPass3->lod[1] = edgeNbrMinusX->tile->draw.lod[2];
          hdrPass3->morph[1] = nbrHdrMinusX->morph[2];
        }
        else
        {
          edgeNbrMinusX->tile->draw.lod[2] = hdrPass3->lod[1];
          nbrHdrMinusX->morph[2] = hdrPass3->morph[1];
        }
      }
    }
  }
  farthest->tile->draw.prev = NULL;
  return lodCost;
}

//----- (004D72E8) --------------------------------------------------------
/** @brief Load-time smoothing of the 5 x 5 stencils of smooth cells, edge by edge where the neighbours
 *  agree.
 *  Original: world.c */
void __cdecl world_BuildCellMicroStencils_4D72E8(void)
{
  int edgeR0End; // edx
  int edgeC4End; // edx
  int edgeC0End; // edx
  int edgeR4End; // edx
  int diagEnd; // ecx
  int row1Col4; // eax
  int row3Col3; // ecx
  world_HMapCell *cell; // [esp+0h] [ebp-24h]
  uint16_t *wordCursor; // [esp+4h] [ebp-20h]
  int row; // [esp+8h] [ebp-1Ch]
  int cellIdx; // [esp+Ch] [ebp-18h]
  int edgeR0Start; // [esp+10h] [ebp-14h]
  int edgeC4Start; // [esp+10h] [ebp-14h]
  int edgeC0Start; // [esp+10h] [ebp-14h]
  int edgeR4Start; // [esp+10h] [ebp-14h]
  int diagStart; // [esp+10h] [ebp-14h]
  int row1Col1; // [esp+10h] [ebp-14h]
  int row3Col0; // [esp+10h] [ebp-14h]
  int row2Col0; // [esp+10h] [ebp-14h]
  int col; // [esp+14h] [ebp-10h]
  uint8_t *codes; // [esp+18h] [ebp-Ch]
  uint8_t edgeMask; // [esp+20h] [ebp-4h]
  uint8_t cellEdgeMask; // [esp+20h] [ebp-4h]

  codes = (uint8_t *)gsys_Malloc_5846F0(world_HMapBuffer_703F40->cellCount, 0);
  if ( !codes )
    _assert(CODES_NEQ_NULL_6027B4, WORLD_C_602788, 2116);
  memset(codes, 255, world_HMapBuffer_703F40->cellCount);
  row = 0;
  wordCursor = world_hmap_703FA0.words;
  while ( row < world_hmap_703FA0.gridHeight )
  {
    for ( col = 0; col < world_hmap_703FA0.gridWidth; ++col )
    {
      edgeMask = codes[*wordCursor & WORLD_HMAPWORD_CELL_INDEX_MASK];
      if ( col > 0 )
      {
        if ( (world_hmap_703FA0.words[col - 1 + world_hmap_703FA0.gridWidth * row] & (WORLD_HMAPWORD_HALFSTEP | WORLD_HMAPWORD_SMOOTH)) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~0x10u);
        if ( (world_hmap_703FA0.words[col - 1 + world_hmap_703FA0.gridWidth * row] & WORLD_HMAPWORD_SMOOTH) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~1u);
      }
      if ( col < world_hmap_703FA0.gridWidth - 1 )
      {
        if ( (world_hmap_703FA0.words[col + 1 + world_hmap_703FA0.gridWidth * row] & (WORLD_HMAPWORD_HALFSTEP | WORLD_HMAPWORD_SMOOTH)) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~0x20u);
        if ( (world_hmap_703FA0.words[col + 1 + world_hmap_703FA0.gridWidth * row] & WORLD_HMAPWORD_SMOOTH) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~2u);
      }
      if ( row > 0 )
      {
        if ( (world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (row - 1) + col] & (WORLD_HMAPWORD_HALFSTEP | WORLD_HMAPWORD_SMOOTH)) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~0x40u);
        if ( (world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (row - 1) + col] & WORLD_HMAPWORD_SMOOTH) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~4u);
      }
      if ( row < world_hmap_703FA0.gridHeight - 1 )
      {
        if ( (world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (row + 1) + col] & (WORLD_HMAPWORD_HALFSTEP | WORLD_HMAPWORD_SMOOTH)) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~0x80u);
        /* The binary clears 0x80 here too (and al, 7Fh), not 0x08. */
        if ( (world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (row + 1) + col] & WORLD_HMAPWORD_SMOOTH) == 0 )
          edgeMask = (uint8_t)(edgeMask & ~0x80u);
      }
      codes[*wordCursor++ & WORLD_HMAPWORD_CELL_INDEX_MASK] = edgeMask;
    }
    ++row;
  }
  cellIdx = 0;
  cell = world_hmap_703FA0.cells;
  while ( cellIdx < world_HMapBuffer_703F40->cellCount )
  {
    cellEdgeMask = codes[cellIdx];
    if ( (cell->flags & (WORLD_HMAPCELL_SUBMERGED | WORLD_HMAPCELL_SHORELINE)) == 0 )
    {
      if ( (cell->flags & WORLD_HMAPCELL_HALFSTEP) != 0 )
      {
        if ( (cellEdgeMask & 0x40) != 0 )
        {
          cell->stencil[0][1] = (int8_t)((cell->stencil[0][2] - cell->stencil[0][0]) / 2 + cell->stencil[0][0]);
          cell->stencil[0][3] = (int8_t)((cell->stencil[0][4] - cell->stencil[0][2]) / 2 + cell->stencil[0][2]);
        }
        if ( (cellEdgeMask & 0x10) != 0 )
        {
          cell->stencil[1][0] = (int8_t)((cell->stencil[2][0] - cell->stencil[0][0]) / 2 + cell->stencil[0][0]);
          cell->stencil[3][0] = (int8_t)((cell->stencil[4][0] - cell->stencil[2][0]) / 2 + cell->stencil[2][0]);
        }
        if ( (cellEdgeMask & 0x20) != 0 )
        {
          cell->stencil[1][4] = (int8_t)((cell->stencil[2][4] - cell->stencil[0][4]) / 2 + cell->stencil[0][4]);
          cell->stencil[3][4] = (int8_t)((cell->stencil[4][4] - cell->stencil[2][4]) / 2 + cell->stencil[2][4]);
        }
        if ( (cellEdgeMask & 0x80) != 0 )
        {
          cell->stencil[4][1] = (int8_t)((cell->stencil[4][2] - cell->stencil[4][0]) / 2 + cell->stencil[4][0]);
          cell->stencil[4][3] = (int8_t)((cell->stencil[4][4] - cell->stencil[4][2]) / 2 + cell->stencil[4][2]);
        }
        cell->stencil[1][1] = (int8_t)((cell->stencil[2][2] - cell->stencil[0][0]) / 2 + cell->stencil[0][0]);
        cell->stencil[1][2] = (int8_t)((cell->stencil[2][2] - cell->stencil[0][2]) / 2 + cell->stencil[0][2]);
        cell->stencil[1][3] = (int8_t)((cell->stencil[2][4] - cell->stencil[0][2]) / 2 + cell->stencil[0][2]);
        cell->stencil[2][1] = (int8_t)((cell->stencil[2][2] - cell->stencil[2][0]) / 2 + cell->stencil[2][0]);
        cell->stencil[2][3] = (int8_t)((cell->stencil[2][4] - cell->stencil[2][2]) / 2 + cell->stencil[2][2]);
        cell->stencil[3][1] = (int8_t)((cell->stencil[4][2] - cell->stencil[2][0]) / 2 + cell->stencil[2][0]);
        cell->stencil[3][2] = (int8_t)((cell->stencil[4][2] - cell->stencil[2][2]) / 2 + cell->stencil[2][2]);
        cell->stencil[3][3] = (int8_t)((cell->stencil[4][4] - cell->stencil[2][2]) / 2 + cell->stencil[2][2]);
      }
      else if ( (cell->flags & WORLD_HMAPCELL_SMOOTH) != 0 )
      {
        if ( (cellEdgeMask & 4) != 0 )
        {
          edgeR0End = cell->stencil[0][4];
          edgeR0Start = cell->stencil[0][0];
          cell->stencil[0][1] = (int8_t)((edgeR0End - edgeR0Start) / 4 + edgeR0Start);
          cell->stencil[0][2] = (int8_t)(2 * (edgeR0End - edgeR0Start) / 4 + edgeR0Start);
          cell->stencil[0][3] = (int8_t)(3 * (edgeR0End - edgeR0Start) / 4 + edgeR0Start);
        }
        if ( (cellEdgeMask & 2) != 0 )
        {
          edgeC4End = cell->stencil[4][4];
          edgeC4Start = cell->stencil[0][4];
          cell->stencil[1][4] = (int8_t)((edgeC4End - edgeC4Start) / 4 + edgeC4Start);
          cell->stencil[2][4] = (int8_t)(2 * (edgeC4End - edgeC4Start) / 4 + edgeC4Start);
          cell->stencil[3][4] = (int8_t)(3 * (edgeC4End - edgeC4Start) / 4 + edgeC4Start);
        }
        if ( (cellEdgeMask & 1) != 0 )
        {
          edgeC0End = cell->stencil[4][0];
          edgeC0Start = cell->stencil[0][0];
          cell->stencil[1][0] = (int8_t)((edgeC0End - edgeC0Start) / 4 + edgeC0Start);
          cell->stencil[2][0] = (int8_t)(2 * (edgeC0End - edgeC0Start) / 4 + edgeC0Start);
          cell->stencil[3][0] = (int8_t)(3 * (edgeC0End - edgeC0Start) / 4 + edgeC0Start);
        }
        if ( (cellEdgeMask & 8) != 0 )
        {
          edgeR4End = cell->stencil[4][4];
          edgeR4Start = cell->stencil[4][0];
          cell->stencil[4][1] = (int8_t)((edgeR4End - edgeR4Start) / 4 + edgeR4Start);
          cell->stencil[4][2] = (int8_t)(2 * (edgeR4End - edgeR4Start) / 4 + edgeR4Start);
          cell->stencil[4][3] = (int8_t)(3 * (edgeR4End - edgeR4Start) / 4 + edgeR4Start);
        }
        diagEnd = cell->stencil[4][4];
        diagStart = cell->stencil[0][0];
        cell->stencil[1][1] = (int8_t)((diagEnd - diagStart) / 4 + diagStart);
        cell->stencil[2][2] = (int8_t)(2 * (diagEnd - diagStart) / 4 + diagStart);
        cell->stencil[3][3] = (int8_t)(3 * (diagEnd - diagStart) / 4 + diagStart);
        row1Col4 = cell->stencil[0][4] + (cell->stencil[4][4] - cell->stencil[0][4]) / 4;
        row1Col1 = cell->stencil[1][1];
        cell->stencil[1][2] = (int8_t)((row1Col4 - row1Col1) / 3 + row1Col1);
        cell->stencil[1][3] = (int8_t)(2 * (row1Col4 - row1Col1) / 3 + row1Col1);
        cell->stencil[2][3] = (int8_t)((cell->stencil[0][4]
                                        + (cell->stencil[4][4] - cell->stencil[0][4]) / 2
                                        - cell->stencil[2][2])
                                       / 2
                                       + cell->stencil[2][2]);
        row3Col3 = cell->stencil[3][3];
        row3Col0 = cell->stencil[0][0] + 3 * (cell->stencil[4][0] - cell->stencil[0][0]) / 4;
        cell->stencil[3][1] = (int8_t)((row3Col3 - row3Col0) / 3 + row3Col0);
        cell->stencil[3][2] = (int8_t)(2 * (row3Col3 - row3Col0) / 3 + row3Col0);
        row2Col0 = cell->stencil[0][0] + (cell->stencil[4][0] - cell->stencil[0][0]) / 2;
        cell->stencil[2][1] = (int8_t)((cell->stencil[2][2] - row2Col0) / 2 + row2Col0);
      }
    }
    ++cellIdx;
    ++cell;
  }
  gsys_free_584960(codes);
}
