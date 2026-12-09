/**
 * @file world_query.c
 * @brief Terrain heightmap point queries + raycast.
 *
 * world_QueryHeightAndNormal_4C8BA0, world_QueryHeightAndNormalSmooth_4C8FB1,
 * world_RaycastHeightmap_4C9973, world_RaycastCellTriangles_4CA507,
 * world_IsWaterAt_4CA7E6.
 *
 * Floating-point compares follow the x87 `fcomp; fnstsw ax; test ah,N`
 * sequences of the EXE, including the unordered (NaN) outcome:
 *   test ah,1   (C0, below or unordered)       -> written as !(a >= b)
 *   test ah,41h (C0|C3, below/equal/unordered) -> written as !(a > b)
 *   test ah,40h (C3, equal or unordered)       -> written as !(a < b) && !(a > b)
 * A plain `a >= b` / `a > b` is used where the asm sends the unordered case
 * to the opposite (else) side, which C does as well.
 *
 * Original source: world.c (D:\Scoundrel\Code\RoguePC\src\world\world.c).
 */

#include "internal/world_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, world_query_result *result)
{
  double relXRaw;
  double quadPosXRaw;
  int quadX;
  double relZRaw;
  double quadPosZRaw;
  int quadZ;
  struct world_HMapCell *cell;
  float termX01;
  float termXZ01;
  float heightUnits;
  float termX10;
  float termXZ10;
  float height;
  int subZ;
  int cellZ;
  int slopeZ01;
  int slopeZ10;
  int cellX;
  int slopeX01;
  float relZ;
  float quadPosZ;
  float fracZ;
  int subX;
  int h01;
  int h10;
  float relX;
  float quadPosX;
  float fracX;
  float heightScale;
  float normalLen;

  (void)ctx;
  relXRaw = (double)worldX - world_hmap_703FA0.worldOriginX;
  relX = (float)relXRaw;
  if ( relXRaw >= 0.0 )
  {
    /* relX >= worldMaxX: fold into [0, 2). worldMaxX is absolute (origin +
     * 2 * gridWidth) but relX is origin-relative; the two agree only because
     * every shipped HMP has origin (0, 0) */
    if ( relX >= world_hmap_703FA0.worldMaxX )
      relX = (float)(relX - (double)(int32_t)(relX / 2.0) * 2.0);
  }
  else
  {
    /* relX < 0: fold into (0, 2] = fmod(relX, 2) + 2 (ftol truncates toward
     * 0). The fold is modulo ONE cell (2 m), not the map width: off-map
     * points sample the first cell column */
    relX = (float)(relX - (double)(int32_t)(relX / 2.0) * 2.0 + 2.0);
  }
  /* Quad = 0.5 m sub-square, 4 per 2 m cell. subX = stencil column 0..3,
   * cellX = grid column (signed % and / via the cdq idiom). fracX = position
   * inside the quad, 0..1 */
  quadPosXRaw = relX / 0.5;
  quadPosX = (float)quadPosXRaw;
  quadX = (int32_t)quadPosXRaw;
  fracX = (float)(quadPosX - (double)quadX);
  subX = quadX % 4;
  cellX = quadX / 4;
  relZRaw = (double)worldZ - world_hmap_703FA0.worldOriginZ;
  relZ = (float)relZRaw;
  if ( relZRaw >= 0.0 )
  {
    if ( relZ >= world_hmap_703FA0.worldMaxZ )
      relZ = (float)(relZ - (double)(int32_t)(relZ / 2.0) * 2.0);
  }
  else
  {
    relZ = (float)(relZ - (double)(int32_t)(relZ / 2.0) * 2.0 + 2.0);
  }
  quadPosZRaw = relZ / 0.5;
  quadPosZ = (float)quadPosZRaw;
  quadZ = (int32_t)quadPosZRaw;
  fracZ = (float)(quadPosZ - (double)quadZ);
  subZ = quadZ % 4;
  cellZ = quadZ / 4;
  if ( cellX >= 0 && cellX < world_hmap_703FA0.gridWidth && cellZ >= 0 && cellZ < world_hmap_703FA0.gridHeight )
  {
    cell = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * cellZ + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
    heightScale = world_hmap_703FA0.vScale / 256.0f;
    /* fcomp + test ah,1 + jnz: fracX < fracZ AND the unordered (NaN) case
     * take the h00-h10-h11 triangle */
    if ( !((double)fracX - fracZ >= 0.0) )
    {
      /* triangle h00-h10-h11 (quad diagonal h00..h11), plane anchored at
       * h10. stencil is [row = z][column = x] (signed bytes, movsx), every
       * row and column index stays inside 0..4 */
      h10 = cell->stencil[subZ + 1][subX];
      slopeZ10 = cell->stencil[subZ][subX] - h10;
      termX10 = (float)((double)(cell->stencil[subZ + 1][subX + 1] - h10) * fracX);
      termXZ10 = (float)((1.0 - fracZ) * (double)slopeZ10 + termX10);
      heightUnits = (float)((double)h10 + termXZ10);
      if ( result )
      {
        result->normal.x = (float)((double)(h10 - cell->stencil[subZ + 1][subX + 1]) * heightScale);
        result->normal.y = 1.0f;
        result->normal.z = (float)((double)slopeZ10 * heightScale);
      }
    }
    else
    {
      /* fracX >= fracZ: triangle h00-h01-h11, plane anchored at h01 */
      h01 = cell->stencil[subZ][subX + 1];
      slopeX01 = cell->stencil[subZ][subX] - h01;
      slopeZ01 = cell->stencil[subZ + 1][subX + 1] - h01;
      termX01 = (float)((1.0 - fracX) * (double)slopeX01);
      termXZ01 = (float)((double)slopeZ01 * fracZ + termX01);
      heightUnits = (float)((double)h01 + termXZ01);
      if ( result )
      {
        /* Unnormalised normal (-dh, 1, -dh) with dh taken per QUAD step, not
         * per metre: quads are 0.5 m, so the tilt is half the geometric
         * slope. Y-down: +y points into the ground */
        result->normal.x = (float)((double)slopeX01 * heightScale);
        result->normal.y = 1.0f;
        result->normal.z = (float)((double)-slopeZ01 * heightScale);
      }
    }
    /* heightScale = vScale / 256 = raw file vScale (the loader stores file
     * vScale * 256). x87: the product is stored (fst) but the vBias add uses
     * the unrounded product */
    height = (float)((double)heightUnits * heightScale + world_hmap_703FA0.vBias);
    if ( result )
    {
      /* sqrt(nx*nx + 1 + nz*nz) in double; each component is then divided
       * by the float length */
      normalLen = (float)sqrt((double)result->normal.x * result->normal.x + 1.0
                              + (double)result->normal.z * result->normal.z);
      result->normal.x = result->normal.x / normalLen;
      result->normal.y = result->normal.y / normalLen;
      result->normal.z = result->normal.z / normalLen;
      result->position.x = worldX;
      result->position.y = height;
      result->position.z = worldZ;
    }
    return height;
  }
  else
  {
    if ( result )
    {
      /* Out-of-grid branch: reachable only through NaN / huge inputs (ftol
       * overflow gives 0x80000000), the folding above keeps finite inputs
       * inside the grid */
      result->position.x = worldX;
      result->position.y = 0.0f;
      result->position.z = worldZ;
      result->normal.x = 0.0f;
      result->normal.y = 1.0f;
      result->normal.z = 0.0f;
    }
    return 0.0f;
  }
}

float __cdecl world_QueryHeightAndNormalSmooth_4C8FB1(
        float worldX,
        float worldZ,
        void *ctx,
        world_query_result *result)
{
  double relXRaw;
  double quadPosXRaw;
  int quadX;
  double relZRaw;
  double quadPosZRaw;
  int quadZ;
  struct world_HMapCell *cellNextZ;
  struct world_HMapCell *cellPrevZ;
  struct world_HMapCell *cellNextX;
  struct world_HMapCell *cellPrevX;
  char hPrevZ0;
  char hPrevZ1;
  char hPrevX0;
  char h00;
  char h01;
  char hNextX0;
  char hPrevX1;
  char h10;
  char h11;
  char hNextX1;
  char hNextZ0;
  char hNextZ1;
  float dx00;
  float dx11;
  float dx01;
  float dx10;
  struct world_HMapCell *cell;
  float n01x;
  float n10x;
  float n01y;
  float n10y;
  float n01z;
  float n10z;
  float n00x;
  float n00y;
  float n00z;
  float n11x;
  float n11y;
  float n11z;
  float termX01;
  float termXZ01;
  float heightUnits;
  float termX10;
  float termXZ10;
  float height;
  float len00;
  float len11;
  float len01;
  float invLen01;
  float len10;
  float invLen10;
  int subZ;
  int cellZ;
  int cellX;
  float relZ;
  float quadPosZ;
  float fracZ;
  int subX;
  float relX;
  float quadPosX;
  float fracX;
  float dz00;
  float dz11;
  float dz01;
  float dz10;
  float heightScale;
  float invHeightScale;

  (void)ctx;
  invHeightScale = 256.0f / world_hmap_703FA0.vScale;
  relXRaw = (double)worldX - world_hmap_703FA0.worldOriginX;
  relX = (float)relXRaw;
  if ( relXRaw >= 0.0 )
  {
    if ( relX >= world_hmap_703FA0.worldMaxX )
      relX = (float)(relX - (double)(int32_t)(relX / 2.0) * 2.0);
  }
  else
  {
    relX = (float)(relX - (double)(int32_t)(relX / 2.0) * 2.0 + 2.0);
  }
  quadPosXRaw = relX / 0.5;
  quadPosX = (float)quadPosXRaw;
  quadX = (int32_t)quadPosXRaw;
  fracX = (float)(quadPosX - (double)quadX);
  subX = quadX % 4;
  cellX = quadX / 4;
  relZRaw = (double)worldZ - world_hmap_703FA0.worldOriginZ;
  relZ = (float)relZRaw;
  if ( relZRaw >= 0.0 )
  {
    if ( relZ >= world_hmap_703FA0.worldMaxZ )
      relZ = (float)(relZ - (double)(int32_t)(relZ / 2.0) * 2.0);
  }
  else
  {
    relZ = (float)(relZ - (double)(int32_t)(relZ / 2.0) * 2.0 + 2.0);
  }
  quadPosZRaw = relZ / 0.5;
  quadPosZ = (float)quadPosZRaw;
  quadZ = (int32_t)quadPosZRaw;
  fracZ = (float)(quadPosZ - (double)quadZ);
  subZ = quadZ % 4;
  cellZ = quadZ / 4;
  if ( cellX >= 0 && cellX < world_hmap_703FA0.gridWidth && cellZ >= 0 && cellZ < world_hmap_703FA0.gridHeight )
  {
    cell = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * cellZ + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
    heightScale = world_hmap_703FA0.vScale / 256.0f;
    h00 = cell->stencil[subZ][subX];
    h01 = cell->stencil[subZ][subX + 1];
    h10 = cell->stencil[subZ + 1][subX];
    h11 = cell->stencil[subZ + 1][subX + 1];
    if ( subX )
    {
      hPrevX0 = cell->stencil[subZ][subX - 1];
      hPrevX1 = cell->stencil[subZ + 1][subX - 1];
    }
    else
    {
      if ( cellX > 0 )
        cellPrevX = &world_hmap_703FA0.cells[world_hmap_703FA0.words[cellX - 1 + world_hmap_703FA0.gridWidth * cellZ] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      else
        cellPrevX = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * cellZ + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      /* Column 2 of the -X neighbour (asm [cell + 5*subZ + 7]). The shared
       * edge is column 4, so a one-quad step would be column 3: here the
       * central difference spans 3 quads. At cellX == 0 the own cell is read */
      hPrevX0 = cellPrevX->stencil[subZ][2];
      hPrevX1 = cellPrevX->stencil[subZ + 1][2];
    }
    if ( subX == 3 )
    {
      if ( cellX < world_hmap_703FA0.gridWidth - 1 )
        cellNextX = &world_hmap_703FA0.cells[world_hmap_703FA0.words[cellX + 1 + world_hmap_703FA0.gridWidth * cellZ] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      else
        cellNextX = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * cellZ + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      /* Column 1 of the +X neighbour = one quad past the shared edge
       * (column 0 == own column 4). At the last column the own cell is read */
      hNextX0 = cellNextX->stencil[subZ][1];
      hNextX1 = cellNextX->stencil[subZ + 1][1];
    }
    else
    {
      hNextX0 = cell->stencil[subZ][subX + 2];
      hNextX1 = cell->stencil[subZ + 1][subX + 2];
    }
    if ( subZ )
    {
      /* asm [cell + 5 * (subZ - 1) + subX + 5]: the stencil byte one row up */
      hPrevZ0 = cell->stencil[subZ - 1][subX];
      hPrevZ1 = cell->stencil[subZ - 1][subX + 1];
    }
    else
    {
      if ( cellZ > 0 )
        cellPrevZ = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (cellZ - 1) + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      else
        cellPrevZ = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * cellZ + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      /* Row 2 of the -Z neighbour (asm [cell + subX + 0Fh]); a one-quad step
       * would be row 3 (same asymmetry as the -X side) */
      hPrevZ0 = cellPrevZ->stencil[2][subX];
      hPrevZ1 = cellPrevZ->stencil[2][subX + 1];
    }
    if ( subZ == 3 )
    {
      if ( cellZ < world_hmap_703FA0.gridHeight - 1 )
        cellNextZ = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (cellZ + 1) + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      else
        cellNextZ = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * cellZ + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
      /* Row 1 of the +Z neighbour = one quad past the shared edge */
      hNextZ0 = cellNextZ->stencil[1][subX];
      hNextZ1 = cellNextZ->stencil[1][subX + 1];
    }
    else
    {
      hNextZ0 = cell->stencil[subZ + 2][subX];
      hNextZ1 = cell->stencil[subZ + 2][subX + 1];
    }
    /* Vertex normals by central differences over 2 quads (1 m):
     * n ~ (h[x-1] - h[x+1], 256 / vScale, h[z-1] - h[z+1]) in stencil units,
     * i.e. the geometric slope. n00 at (subZ, subX), n11 at
     * (subZ + 1, subX + 1). The byte samples are sign-extended (movsx). */
    dx00 = (float)(hPrevX0 - h01);
    dz00 = (float)(hPrevZ0 - h10);
    len00 = (float)sqrt((double)dx00 * dx00 + (double)invHeightScale * invHeightScale + (double)dz00 * dz00);
    n00x = dx00 / len00;
    n00y = invHeightScale / len00;
    n00z = dz00 / len00;
    dx11 = (float)(h10 - hNextX1);
    dz11 = (float)(h01 - hNextZ1);
    len11 = (float)sqrt((double)dx11 * dx11 + (double)invHeightScale * invHeightScale + (double)dz11 * dz11);
    n11x = dx11 / len11;
    n11y = invHeightScale / len11;
    n11z = dz11 / len11;
    /* fcomp + test ah,1 + jnz: fracX < fracZ AND the unordered (NaN) case
     * take the h00-h10-h11 triangle */
    if ( !((double)fracX - fracZ >= 0.0) )
    {
      termX10 = (float)((double)(h11 - h10) * fracX);
      termXZ10 = (float)((1.0 - fracZ) * (double)(h00 - h10) + termX10);
      heightUnits = (float)((double)h10 + termXZ10);
      if ( result )
      {
        /* n10 at vertex (subZ + 1, subX); the three vertex normals are
         * blended barycentrically over triangle h00-h10-h11 */
        dx10 = (float)(hPrevX1 - h11);
        dz10 = (float)(h00 - hNextZ0);
        len10 = (float)sqrt((double)dx10 * dx10 + (double)invHeightScale * invHeightScale + (double)dz10 * dz10);
        n10x = dx10 / len10;
        n10y = invHeightScale / len10;
        n10z = dz10 / len10;
        result->normal.x = (float)(((double)n11x - n10x) * fracX + n10x + ((double)n00x - n10x) * (1.0 - fracZ));
        result->normal.y = (float)(((double)n11y - n10y) * fracX + n10y + ((double)n00y - n10y) * (1.0 - fracZ));
        result->normal.z = (float)(((double)n11z - n10z) * fracX + n10z + ((double)n00z - n10z) * (1.0 - fracZ));
        /* 1.0 (double constant) / sqrt, stored as float, then multiplied in
         * (the flat query divides instead) */
        invLen10 = (float)(1.0
                         / sqrt((double)result->normal.x * result->normal.x
                              + (double)result->normal.y * result->normal.y
                              + (double)result->normal.z * result->normal.z));
        result->normal.x = result->normal.x * invLen10;
        result->normal.y = result->normal.y * invLen10;
        result->normal.z = result->normal.z * invLen10;
      }
    }
    else
    {
      termX01 = (float)((1.0 - fracX) * (double)(h00 - h01));
      termXZ01 = (float)((double)(h11 - h01) * fracZ + termX01);
      heightUnits = (float)((double)h01 + termXZ01);
      if ( result )
      {
        /* n01 at vertex (subZ, subX + 1); blend over triangle h00-h01-h11 */
        dx01 = (float)(h00 - hNextX0);
        dz01 = (float)(hPrevZ1 - h11);
        len01 = (float)sqrt((double)dx01 * dx01 + (double)invHeightScale * invHeightScale + (double)dz01 * dz01);
        n01x = dx01 / len01;
        n01y = invHeightScale / len01;
        n01z = dz01 / len01;
        result->normal.x = (float)(((double)n00x - n01x) * (1.0 - fracX) + n01x + ((double)n11x - n01x) * fracZ);
        result->normal.y = (float)(((double)n00y - n01y) * (1.0 - fracX) + n01y + ((double)n11y - n01y) * fracZ);
        result->normal.z = (float)(((double)n00z - n01z) * (1.0 - fracX) + n01z + ((double)n11z - n01z) * fracZ);
        invLen01 = (float)(1.0
                         / sqrt((double)result->normal.x * result->normal.x
                              + (double)result->normal.y * result->normal.y
                              + (double)result->normal.z * result->normal.z));
        result->normal.x = result->normal.x * invLen01;
        result->normal.y = result->normal.y * invLen01;
        result->normal.z = result->normal.z * invLen01;
      }
    }
    height = (float)((double)heightUnits * heightScale + world_hmap_703FA0.vBias);
    if ( result )
    {
      result->position.x = worldX;
      result->position.y = height;
      result->position.z = worldZ;
    }
    return height;
  }
  else
  {
    if ( result )
    {
      result->position.x = worldX;
      result->position.y = 0.0f;
      result->position.z = worldZ;
      result->normal.x = 0.0f;
      result->normal.y = 1.0f;
      result->normal.z = 0.0f;
    }
    return 0.0f;
  }
}

int __cdecl world_RaycastHeightmap_4C9973(
        math_vec3 *rayOrigin,
        math_vec3 *rayDir,
        void *ctx,
        world_query_result *result)
{
  double gridXRaw;
  double gridZRaw;
  double fracTest;
  float argSubXEnd;
  float argSubXCol;
  float argSubXRow;
  float argSubZEnd;
  float argSubZCol;
  float argSubZRow;
  float argDXEnd;
  float argDXCol;
  float argDXRow;
  float hitX;
  float argDYCol;
  float argDYRow;
  float hitZ;
  float argDZEnd;
  float argDZCol;
  float argDZRow;
  int rowStep;
  float fracXRow;
  float fracZRow;
  int colStep;
  float fracXCol;
  float fracZCol;
  float fracXEnd;
  float fracZEnd;
  float tZ;
  float tX;
  float gridX;
  float dY;
  float gridDX;
  struct world_HMapCell *cellEnd;
  struct world_HMapCell *cellCol;
  struct world_HMapCell *cellRow;
  float stepZ;
  float cellHitCol;
  float cellHitEnd;
  float cellHitRow;
  uint16_t *wordCursor;
  int outsideGrid;
  float stepX;
  float hitFrac;
  float gridZ;
  float rayY;
  float gridDZ;
  hitFrac = 0.0f;
  /* Grid coordinate exactly 0.0 is nudged to 0.1 (only 0, not other
   * integers); the unrounded quotient is compared (fst + fcomp, test ah,40h:
   * equal or unordered) */
  gridXRaw = ((double)rayOrigin->x - world_hmap_703FA0.worldOriginX) / 2.0;
  gridX = (float)gridXRaw;
  if ( !(gridXRaw < 0.0) && !(gridXRaw > 0.0) )
    gridX = 0.1f;
  gridZRaw = ((double)rayOrigin->z - world_hmap_703FA0.worldOriginZ) / 2.0;
  gridZ = (float)gridZRaw;
  if ( !(gridZRaw < 0.0) && !(gridZRaw > 0.0) )
    gridZ = 0.1f;
  /* Y in stencil units: (y - vBias) / vScale * 256 (vScale holds file
   * vScale * 256). Grid X/Z = metres / 2 */
  rayY = (float)(((double)rayOrigin->y - world_hmap_703FA0.vBias) / world_hmap_703FA0.vScale * 256.0);
  gridDX = rayDir->x / 2.0f;
  gridDZ = rayDir->z / 2.0f;
  dY = (float)((double)rayDir->y / world_hmap_703FA0.vScale * 256.0);
  outsideGrid = 0;
  if ( gridX >= 0.0f )
  {
    if ( (double)world_hmap_703FA0.gridWidth > gridX )
    {
      fracTest = gridX - (double)(int32_t)gridX;
      if ( !(gridDX >= 0.0f) && !(fracTest < 0.0) && !(fracTest > 0.0) )
        wordCursor = &world_hmap_703FA0.words[(int32_t)gridX - 1];
      else
        wordCursor = &world_hmap_703FA0.words[(int32_t)gridX];
    }
    else
    {
      /* Start or end outside the grid: the cursor is clamped to a border cell
       * and is advanced only while the new index stays in (0, dim) -- index 0
       * is excluded */
      wordCursor = &world_hmap_703FA0.words[world_hmap_703FA0.gridWidth - 1];
      outsideGrid = 1;
    }
  }
  else
  {
    wordCursor = world_hmap_703FA0.words;
    outsideGrid = 1;
  }
  if ( (double)world_hmap_703FA0.gridHeight > gridZ )
  {
    if ( gridZ >= 0.0f )
    {
      fracTest = gridZ - (double)(int32_t)gridZ;
      if ( !(gridDZ >= 0.0f) && !(fracTest < 0.0) && !(fracTest > 0.0) )
        wordCursor += ((int32_t)gridZ - 1) * world_hmap_703FA0.gridWidth;
      else
        wordCursor += (int32_t)gridZ * world_hmap_703FA0.gridWidth;
    }
    else
    {
      outsideGrid = 1;
    }
  }
  else
  {
    wordCursor += (world_hmap_703FA0.gridHeight - 1) * world_hmap_703FA0.gridWidth;
    outsideGrid = 1;
  }
  if ( !((double)world_hmap_703FA0.gridWidth > (double)gridX + gridDX) || !((double)gridX + gridDX >= 0.0) )
    outsideGrid = 1;
  if ( !((double)world_hmap_703FA0.gridHeight > (double)gridZ + gridDZ) || !((double)gridZ + gridDZ >= 0.0) )
    outsideGrid = 1;
  while ( 1 )
  {
    if ( gridX >= 0.0f )
    {
      if ( gridDX >= 0.0f )
        stepX = (float)((double)((int32_t)gridX + 1) - gridX);
      else
        stepX = (float)((double)(int32_t)gridX - gridX);
      /* On an exact grid line (or NaN): step a full cell (only reachable
       * while moving -X) */
      if ( !(stepX < 0.0f) && !(stepX > 0.0f) )
        stepX = -1.0f;
    }
    else
    {
      stepX = gridDX >= 0.0f
            ? (float)(1.0 - (double)(int32_t)gridX - gridX)
            : (float)(-1.0 - (gridX - (double)(int32_t)gridX));
    }
    if ( gridZ >= 0.0f )
    {
      if ( gridDZ >= 0.0f )
        stepZ = (float)((double)((int32_t)gridZ + 1) - gridZ);
      else
        stepZ = (float)((double)(int32_t)gridZ - gridZ);
      if ( !(stepZ < 0.0f) && !(stepZ > 0.0f) )
        stepZ = -1.0f;
    }
    else
    {
      stepZ = gridDZ >= 0.0f
            ? (float)(1.0 - (double)(int32_t)gridZ - gridZ)
            : (float)(-1.0 - (gridZ - (double)(int32_t)gridZ));
    }
    /* tX / tZ = fraction of the REMAINING segment to the next X / Z grid
     * line; 1.0 when that axis does not move (delta == 0 or NaN) */
    tX = !(gridDX < 0.0f) && !(gridDX > 0.0f) ? 1.0f : stepX / gridDX;
    tZ = !(gridDZ < 0.0f) && !(gridDZ > 0.0f) ? 1.0f : stepZ / gridDZ;
    if ( tX >= 1.0 && tZ >= 1.0f )
      break;
    if ( tX >= tZ )
    {
      /* Early-out: the triangles are tested only if the ray at either end of
       * this step is deeper (larger y) than the cell top; maxHeight is the
       * smallest stencil value = the highest point (Y-down) */
      cellRow = &world_hmap_703FA0.cells[*wordCursor & WORLD_HMAPWORD_CELL_INDEX_MASK];
      if ( !((double)cellRow->maxHeight >= rayY) || !((double)cellRow->maxHeight >= (double)dY * tZ + rayY) )
      {
        /* gridZ < 0 branch is (1.0 + gridZ) - ftol(gridZ) (fld 1.0; fadd;
         * fld gridZ; call ftol pops it; fisub). Same for every frac*Row /
         * frac*Col / frac*End */
        fracZRow = gridZ >= 0.0f
                 ? (float)(gridZ - (double)(int32_t)gridZ)
                 : (float)((1.0 + gridZ) - (double)(int32_t)gridZ);
        fracXRow = gridX >= 0.0f
                 ? (float)(gridX - (double)(int32_t)gridX)
                 : (float)((1.0 + gridX) - (double)(int32_t)gridX);
        argDZRow = stepZ * 4.0f;
        argDYRow = dY * tZ;
        argDXRow = (float)((double)gridDX * tZ * 4.0);
        argSubZRow = fracZRow * 4.0f;
        argSubXRow = fracXRow * 4.0f;
        cellHitRow = world_RaycastCellTriangles_4CA507(argSubXRow, rayY, argSubZRow,
                                                       argDXRow, argDYRow, argDZRow, cellRow);
        if ( !(cellHitRow >= 1.0f) )
        {
          /* Cell hit: the cell t is relative to this step, the step to the
           * remaining segment -> hitFrac += (1 - hitFrac) * tZ * tCell */
          hitFrac = (float)((double)tZ * cellHitRow * (1.0 - hitFrac) + hitFrac);
          goto LABEL_107;
        }
      }
      /* No hit in this cell: advance to the Z grid line and shrink the
       * remaining deltas */
      hitFrac = (float)((1.0 - hitFrac) * tZ + hitFrac);
      gridX = (float)((double)gridDX * tZ + gridX);
      gridDX = (float)(gridDX - (double)gridDX * tZ);
      rayY = (float)((double)dY * tZ + rayY);
      dY = (float)(dY - (double)dY * tZ);
      gridZ = gridZ + stepZ;
      gridDZ = gridDZ - stepZ;
      if ( !outsideGrid
        || (int32_t)gridZ > 0 && (int32_t)gridZ < world_hmap_703FA0.gridHeight )
      {
        if ( !(gridDZ >= 0.0f) )
          rowStep = -world_hmap_703FA0.gridWidth;
        else
          rowStep = world_hmap_703FA0.gridWidth;
        wordCursor += rowStep;
      }
    }
    else
    {
      cellCol = &world_hmap_703FA0.cells[*wordCursor & WORLD_HMAPWORD_CELL_INDEX_MASK];
      if ( !((double)cellCol->maxHeight >= rayY) || !((double)cellCol->maxHeight >= (double)dY * tX + rayY) )
      {
        fracZCol = gridZ >= 0.0f
                 ? (float)(gridZ - (double)(int32_t)gridZ)
                 : (float)((1.0 + gridZ) - (double)(int32_t)gridZ);
        fracXCol = gridX >= 0.0f
                 ? (float)(gridX - (double)(int32_t)gridX)
                 : (float)((1.0 + gridX) - (double)(int32_t)gridX);
        argDZCol = (float)((double)gridDZ * tX * 4.0);
        argDYCol = dY * tX;
        argDXCol = stepX * 4.0f;
        argSubZCol = fracZCol * 4.0f;
        argSubXCol = fracXCol * 4.0f;
        cellHitCol = world_RaycastCellTriangles_4CA507(argSubXCol, rayY, argSubZCol,
                                                       argDXCol, argDYCol, argDZCol, cellCol);
        if ( !(cellHitCol >= 1.0f) )
        {
          hitFrac = (float)((double)tX * cellHitCol * (1.0 - hitFrac) + hitFrac);
          goto LABEL_107;
        }
      }
      hitFrac = (float)((1.0 - hitFrac) * tX + hitFrac);
      gridZ = (float)((double)gridDZ * tX + gridZ);
      gridDZ = (float)(gridDZ - (double)gridDZ * tX);
      rayY = (float)((double)dY * tX + rayY);
      dY = (float)(dY - (double)dY * tX);
      gridX = gridX + stepX;
      gridDX = gridDX - stepX;
      if ( !outsideGrid
        || (int32_t)gridX > 0 && (int32_t)gridX < world_hmap_703FA0.gridWidth )
      {
        if ( !(gridDX >= 0.0f) )
          colStep = -1;
        else
          colStep = 1;
        wordCursor += colStep;
      }
    }
  }
  /* Last partial step, skipped when neither delta is non-zero (a NaN delta
   * counts as zero: test ah,40h) */
  if ( gridDX < 0.0f || gridDX > 0.0f || gridDZ < 0.0f || gridDZ > 0.0f )
  {
    cellEnd = &world_hmap_703FA0.cells[*wordCursor & WORLD_HMAPWORD_CELL_INDEX_MASK];
    if ( (double)cellEnd->maxHeight >= rayY && (double)cellEnd->maxHeight >= (double)rayY + dY )
    {
      hitFrac = 1.0f;
    }
    else
    {
      if ( gridZ >= 0.0f )
        fracZEnd = (float)(gridZ - (double)(int32_t)gridZ);
      else
        fracZEnd = (float)((1.0 + gridZ) - (double)(int32_t)gridZ);
      if ( gridX >= 0.0f )
        fracXEnd = (float)(gridX - (double)(int32_t)gridX);
      else
        fracXEnd = (float)((1.0 + gridX) - (double)(int32_t)gridX);
      argDZEnd = gridDZ * 4.0f;
      argDXEnd = gridDX * 4.0f;
      argSubZEnd = fracZEnd * 4.0f;
      argSubXEnd = fracXEnd * 4.0f;
      cellHitEnd = world_RaycastCellTriangles_4CA507(argSubXEnd, rayY, argSubZEnd, argDXEnd, dY, argDZEnd, cellEnd);
      if ( !(cellHitEnd >= 1.0f) )
        hitFrac = (float)(cellHitEnd - (double)cellHitEnd * hitFrac + hitFrac);
      else
        hitFrac = 1.0f;
    }
  }
LABEL_107:
  if ( hitFrac >= 1.0f )
    return 0;
  if ( result )
  {
    hitZ = (float)((double)rayDir->z * hitFrac + rayOrigin->z);
    hitX = (float)((double)rayDir->x * hitFrac + rayOrigin->x);
    /* Hit: position.y is the terrain height at the hit XZ (not the ray y),
     * then fraction (+0x18) and distance (+0x1C). Bytes 0x20..0x27 of result
     * are not written */
    world_QueryHeightAndNormal_4C8BA0(hitX, hitZ, ctx, result);
    result->distance = (float)(sqrt((double)rayDir->x * rayDir->x
                                  + (double)rayDir->y * rayDir->y
                                  + (double)rayDir->z * rayDir->z)
                             * hitFrac);
    result->fraction = hitFrac;
  }
  return 1;
}

/** @brief Intersect one step of a ray with the 4x4 quads of one heightmap cell.
 *  Original: world.c */
float __cdecl world_RaycastCellTriangles_4CA507(
        float subX,
        float rayY,
        float subZ,
        float dXScaled,
        float dY,
        float dZScaled,
        struct world_HMapCell *cellPtr)
{
  double t11Raw;
  double t00Raw;
  int row;
  float t11;
  float t00;
  int col;
  float slopeZ11;
  float slopeZ00;
  float bestT;
  float slopeX11;
  float slopeX00;
  float rate11;
  float rate00;
  float gap11;
  float gap00;

  /* Segment ends left of this cell (< -0.001f quad, flt_5C1478): the start
   * lies on this cell's right edge (the caller picked the cell to the left),
   * so re-base subX 0 -> 4. Same for Z */
  if ( !((double)subX + dXScaled >= -0.001f) )
    subX = subX + 4.0f;
  if ( !((double)subZ + dZScaled >= -0.001f) )
    subZ = subZ + 4.0f;
  bestT = 1.0f;
  for ( row = 0; row < 4; ++row )
  {
    for ( col = 0; col < 4; ++col )
    {
      /* Plane 1 through h11 / h10 / h01 (diagonal h10..h01 -- the OTHER
       * diagonal than the point queries), anchored at h11. The * 1.0f is a
       * literal fmul by 1.0f */
      slopeX11 = (float)((double)(cellPtr->stencil[row + 1][col] - cellPtr->stencil[row + 1][col + 1]) * 1.0f);
      slopeZ11 = (float)((double)(cellPtr->stencil[row][col + 1] - cellPtr->stencil[row + 1][col + 1]) * 1.0f);
      /* gap = surface - rayY at the segment start (Y-down: >= 0 means the ray
       * starts above the plane). asm order:
       * ((col + 1 - subX) * slopeX + (h11 - rayY)) + (row + 1 - subZ) * slopeZ */
      gap11 = (float)(((double)col + 1.0 - subX) * slopeX11
                    + ((double)cellPtr->stencil[row + 1][col + 1] - rayY)
                    + ((double)row + 1.0 - subZ) * slopeZ11);
      /* Decrease of gap per unit t; hit t = gap / rate */
      rate11 = (float)((double)slopeX11 * dXScaled + dY + (double)slopeZ11 * dZScaled);
      if ( gap11 >= 0.0f && !(gap11 >= rate11) )
      {
        t11Raw = (double)gap11 / rate11;
        t11 = (float)t11Raw;
        /* Kept only if the hit point lies in this quad (ftol(x) == col,
         * ftol(z) == row): each plane is tested over the whole quad, not
         * just its triangle. The compare uses the unrounded quotient, the
         * stored t is float */
        if ( !(t11Raw >= bestT)
          && (int32_t)((double)dXScaled * t11 + subX) == col
          && (int32_t)((double)dZScaled * t11 + subZ) == row )
        {
          bestT = t11;
        }
      }
      /* Plane 2 through h00 / h01 / h10, anchored at h00 */
      slopeX00 = (float)((double)(cellPtr->stencil[row][col] - cellPtr->stencil[row][col + 1]) * 1.0f);
      slopeZ00 = (float)((double)(cellPtr->stencil[row][col] - cellPtr->stencil[row + 1][col]) * 1.0f);
      gap00 = (float)(((double)col - subX) * slopeX00
                    + ((double)cellPtr->stencil[row][col] - rayY)
                    + ((double)row - subZ) * slopeZ00);
      rate00 = (float)((double)slopeX00 * dXScaled + dY + (double)slopeZ00 * dZScaled);
      if ( gap00 >= 0.0f && !(gap00 >= rate00) )
      {
        t00Raw = (double)gap00 / rate00;
        t00 = (float)t00Raw;
        if ( !(t00Raw >= bestT)
          && (int32_t)((double)dXScaled * t00 + subX) == col
          && (int32_t)((double)dZScaled * t00 + subZ) == row )
        {
          bestT = t00;
        }
      }
    }
  }
  return bestT;
}

int __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ)
{
  double relXRaw;
  int quadX;
  double relZRaw;
  int quadZ;
  struct world_HMapCell *cell;
  int cellX;
  float relZ;
  int subX;
  float relX;

  relXRaw = (double)worldX - world_hmap_703FA0.worldOriginX;
  relX = (float)relXRaw;
  if ( relXRaw >= 0.0 )
  {
    if ( relX >= world_hmap_703FA0.worldMaxX )
      relX = (float)(relX - (double)(int32_t)(relX / 2.0) * 2.0);
  }
  else
  {
    relX = (float)(relX - (double)(int32_t)(relX / 2.0) * 2.0 + 2.0);
  }
  /* The EXE also stores the in-quad fraction (relX / 0.5 - quadX) into the
   * relX slot; it is never read */
  quadX = (int32_t)(relX / 0.5);
  subX = quadX % 4;
  cellX = quadX / 4;
  relZRaw = (double)worldZ - world_hmap_703FA0.worldOriginZ;
  relZ = (float)relZRaw;
  if ( relZRaw >= 0.0 )
  {
    if ( relZ >= world_hmap_703FA0.worldMaxZ )
      relZ = (float)(relZ - (double)(int32_t)(relZ / 2.0) * 2.0);
  }
  else
  {
    relZ = (float)(relZ - (double)(int32_t)(relZ / 2.0) * 2.0 + 2.0);
  }
  quadZ = (int32_t)(relZ / 0.5);
  /* No grid bounds check: relies on the folding above (off-map points read
   * cell column / row 0) */
  cell = &world_hmap_703FA0.cells[world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (quadZ / 4) + cellX] & WORLD_HMAPWORD_CELL_INDEX_MASK];
  /* flags 0x08 -> TRUE; flags 0x10 -> the corner sample stencil[subZ][subX]
   * of the quad (not cell.maxHeight) >= world_WaterLevelThreshold_703DC0,
   * signed int compare */
  return (cell->flags & WORLD_HMAPCELL_SUBMERGED) != 0
      || (cell->flags & WORLD_HMAPCELL_SHORELINE) != 0 && cell->stencil[quadZ % 4][subX] >= world_WaterLevelThreshold_703DC0;
}
