#include "internal/raytest_internal.h"

/**
 * @file raytest.c
 * @brief Ray tests against object instances: bounding sphere, per-part
 *        collision shapes (oriented boxes, world-Y cylinders), part world
 *        matrices and the per-pool-slot bounding-sphere cache.
 *
 * Floating point follows the original x87 code: values the original keeps
 * unrounded on the FPU stack live in double locals (or double-typed
 * expressions), values it stores to a float slot live in float locals.
 * sqrt is the CRT double sqrt. 1.0 / -1.0 in the inverse column lengths are
 * double constants; every other constant is a float. Compares that the
 * original branches on with test ah,01h / 40h / 41h are written with the
 * RAYTEST_X87_* macros wherever a NaN operand changes the outcome; each such
 * site names the address of its fcomp.
 *
 * Original file: unnamed object file between camera.c and controller.c
 * (no assert strings).
 */

/* ================================================================== */
/*  Globals                                                           */
/* ================================================================== */

/** Shared bounding sphere returned when the instance pool is exhausted (0x64AEB0). */
raytest_bsphere raytest_BSphereFallback_64AEB0;

/** World bounding spheres, indexed by instance poolSlotIdx - 1 (0x7071E0). */
raytest_bsphere raytest_BoundingSphereCache_7071E0[128];

/* ================================================================== */
/*  Functions                                                         */
/* ================================================================== */

int __cdecl raytest_TestSphereVsRay_464840(
        struct object_simple_instance *target,
        math_vec3 *sourcePos,
        math_vec3 *rayDir,
        world_query_result *outResult)
{
  double discriminantRaw;
  double rayLengthRaw;
  double projOverLength;
  double hitDistanceRaw;
  double sphereVolumeFactor;
  float toCenterY;
  float toCenterX;
  float rayLength;
  float proj;
  float hitDistance;
  raytest_bsphere *sphere;
  float centerDistSq;
  float discriminant;
  float toCenterZ;

  sphere = raytest_GetCachedBoundingSphere_465E74(target);
  toCenterX = sphere->center.x - sourcePos->x;
  toCenterY = sphere->center.y - sourcePos->y;
  toCenterZ = sphere->center.z - sourcePos->z;
  proj = toCenterX * rayDir->x + toCenterY * rayDir->y + toCenterZ * rayDir->z;
  centerDistSq = toCenterX * toCenterX + toCenterY * toCenterY + toCenterZ * toCenterZ;
  /* 0x4648C0: centerDistSq > radiusSq, test ah,41h (ordered, NaN does not reject);
   * 0x4648CD: proj < 0.0f, test ah,1 -- a NaN proj rejects */
  if ( centerDistSq > sphere->radiusSquared && RAYTEST_X87_LT_OR_UNORD(proj, 0.0f) )
    return 0;
  discriminantRaw = (double)sphere->radiusSquared
                  - centerDistSq
                  + (double)proj * proj
                  / ((double)rayDir->x * rayDir->x + (double)rayDir->y * rayDir->y + (double)rayDir->z * rayDir->z);
  discriminant = (float)discriminantRaw;
  /* 0x46491A: test ah,41h -- miss when discriminant <= 0.0f or NaN; the compare reads the
   * unrounded value, sqrt below reads the float copy */
  if ( RAYTEST_X87_LE_OR_UNORD(discriminantRaw, 0.0f) )
    return 0;
  rayLengthRaw = sqrt((double)rayDir->x * rayDir->x + (double)rayDir->y * rayDir->y + (double)rayDir->z * rayDir->z);
  rayLength = (float)rayLengthRaw;
  projOverLength = proj / rayLengthRaw;          /* double temp ([ebp-20h]) */
  hitDistanceRaw = projOverLength - sqrt(discriminant);
  /* 0x46497F: test ah,41h + jz -- miss only when hitDistance > rayLength ordered (NaN passes);
   * unrounded hitDistance against the float rayLength */
  if ( hitDistanceRaw > rayLength )
    return 0;
  if ( RAYTEST_HOB_SHAPE_TABLE(target->header.modelData) )
    return raytest_TestRayVsShapes_464AE4(target, sourcePos, rayDir, outResult) != 0;
  if ( outResult )
  {
    hitDistance = (float)hitDistanceRaw;
    outResult->fraction = hitDistance / rayLength;
    outResult->position.x = rayDir->x * outResult->fraction + sourcePos->x;
    outResult->position.y = rayDir->y * outResult->fraction + sourcePos->y;
    outResult->position.z = rayDir->z * outResult->fraction + sourcePos->z;
    /* normal = centre - hit point (points into the sphere) */
    outResult->normal.x = sphere->center.x - outResult->position.x;
    outResult->normal.y = sphere->center.y - outResult->position.y;
    outResult->normal.z = sphere->center.z - outResult->position.z;
    math_Vec3Normalize_568A80(&outResult->normal);
    outResult->distance = (float)sqrt(
                            ((double)rayDir->x * rayDir->x + (double)rayDir->y * rayDir->y + (double)rayDir->z * rayDir->z)
                          * outResult->fraction
                          * outResult->fraction);
    /* 4.1887903f = 4*pi/3 (flt_5C02CC); volume = 4*pi/3 * r^2 * sqrt(r^2), the product a double temp */
    sphereVolumeFactor = (double)4.1887903f * sphere->radiusSquared;
    outResult->targetVolume = (float)(sqrt(sphere->radiusSquared) * sphereVolumeFactor);
    outResult->hitPartRecord = NULL;
  }
  return 1;
}

int __cdecl raytest_TestRayVsShapes_464AE4(
        struct object_simple_instance *target,
        math_vec3 *sourcePos,
        math_vec3 *rayDir,
        world_query_result *outResult)
{
  double axisXInvLen;
  double denomXRaw;
  double axisYInvLen;
  double denomYRaw;
  double tMinPosY;
  double tMaxPosY;
  double tMinNegY;
  double tMaxNegY;
  double axisZInvLen;
  double denomZRaw;
  double tMinPosZ;
  double tMaxPosZ;
  double tMinNegZ;
  double tMaxNegZ;
  double capDxRaw;
  double capDzRaw;
  double capDistSqRaw;
  double radialDistSqRaw;
  double rayXZLenSqRaw;
  double sideDiscRaw;
  double sideTRaw;
  double sideVolumeFactor;
  double sideFractionD;
  double capVolumeFactor;
  double boxFractionD;
  double capFractionD;
  float capNormalY;
  double boxExtentZ;
  double boxExtentY;
  double boxExtentX;
  int parallelAxis;
  const char *nameEntry;
  int hitAxis = 0;
  float tNear = 0.0f;
  float cylTNear;
  raytest_shape_entry *shape;
  int partIdx;
  float denomX;
  float projMaxX;
  float denomY;
  float tFarCandY;
  float tNearCandY;
  float projMaxY;
  float denomZ;
  float tFarCandZ;
  float tNearCandZ;
  float projMaxZ;
  float tTop;
  float radialDistSq;
  float sideDisc;
  math_matrix4x3 *boneMatrix;
  math_vec3 pointB;
  float projOrT;
  float axisZOrRadSq;
  math_vec3 relA;
  float axisYOrTop;
  float axisXOrScratch;
  float tFar = 0.0f;
  math_matrix4x3 matrixScratch[2];

  partIdx = 0;
  boneMatrix = &target->part0.matrix;
  for ( shape = RAYTEST_HOB_SHAPE_TABLE(target->header.modelData); ; ++shape )
  {
    /* partIdx 0xFF (byte, movzx) ends the table. The walk returns on the FIRST shape in
     * table order that hits, not the nearest */
    if ( shape->partIdx == 255 )
      return 0;
    if ( shape->partIdx != partIdx )
    {
      partIdx = shape->partIdx;
      /* part stride 0x4C (object_part at target+0x0C); part 0 starts with part0.matrix and
       * never walks its parents */
      boneMatrix = raytest_GetPartWorldMatrix_465E03(&target->part0 + partIdx, matrixScratch);
    }
    if ( shape->shapeType )
      break;
    math_TransformPoint_568950(boneMatrix, &shape->boxMin, &relA);
    relA.x = relA.x - sourcePos->x;
    relA.y = relA.y - sourcePos->y;
    relA.z = relA.z - sourcePos->z;
    math_TransformPoint_568950(boneMatrix, &shape->boxMax, &pointB);
    pointB.x = pointB.x - sourcePos->x;
    pointB.y = pointB.y - sourcePos->y;
    pointB.z = pointB.z - sourcePos->z;

    /* ---- slab along column 0 ---- */
    /* 1.0 (dbl_5C02D0) is a double; axis.x uses the unrounded inverse length, axis.y / axis.z
     * its float copy */
    axisXInvLen = 1.0
                / sqrt((double)boneMatrix->m[0] * boneMatrix->m[0]
                     + (double)boneMatrix->m[3] * boneMatrix->m[3]
                     + (double)boneMatrix->m[6] * boneMatrix->m[6]);
    axisZOrRadSq = (float)axisXInvLen;
    axisXOrScratch = (float)(axisXInvLen * boneMatrix->m[0]);
    axisYOrTop = boneMatrix->m[3] * axisZOrRadSq;
    axisZOrRadSq = axisZOrRadSq * boneMatrix->m[6];
    denomXRaw = (double)axisXOrScratch * rayDir->x + (double)axisYOrTop * rayDir->y + (double)axisZOrRadSq * rayDir->z;
    denomX = (float)denomXRaw;
    /* 0x464CB9: test ah,40h -- parallel slab when the unrounded denom == 0.0f or NaN */
    if ( RAYTEST_X87_EQ_OR_UNORD(denomXRaw, 0.0f) )
    {
      projOrT = axisXOrScratch * relA.x + axisYOrTop * relA.y + axisZOrRadSq * relA.z;
      projMaxX = axisXOrScratch * pointB.x + axisYOrTop * pointB.y + axisZOrRadSq * pointB.z;
      /* 0x464DCD..0x464E03: test ah,1 on each -- miss when both projections >= 0.0f, or both
       * are < 0.0f or NaN */
      if ( (projOrT >= 0.0f && projMaxX >= 0.0f)
        || (RAYTEST_X87_LT_OR_UNORD(projOrT, 0.0f) && RAYTEST_X87_LT_OR_UNORD(projMaxX, 0.0f)) )
        continue;
      /* 10000.0f (0x461C4000) / -10000.0f (0xC61C4000): slab interval unbounded */
      tFar = 10000.0f;
      tNear = -10000.0f;
      /* 0x464E2C: test ah,40h -- hit axis 2 when rayDir.y == 0.0f or NaN, else 1 (the
       * parallel slab reports a Y or Z face) */
      if ( RAYTEST_X87_EQ_OR_UNORD(rayDir->y, 0.0f) )
        parallelAxis = 2;
      else
        parallelAxis = 1;
      hitAxis = parallelAxis;
    }
    else if ( denomX < 0.0f )   /* 0x464CD0: float copy; NaN already took the parallel path */
    {
      tFar = (axisXOrScratch * relA.x + axisYOrTop * relA.y + axisZOrRadSq * relA.z) / denomX;
      tNear = (axisXOrScratch * pointB.x + axisYOrTop * pointB.y + axisZOrRadSq * pointB.z) / denomX;
      hitAxis = 3;
    }
    else
    {
      tNear = (axisXOrScratch * relA.x + axisYOrTop * relA.y + axisZOrRadSq * relA.z) / denomX;
      tFar = (axisXOrScratch * pointB.x + axisYOrTop * pointB.y + axisZOrRadSq * pointB.z) / denomX;
      hitAxis = 0;
    }

    /* ---- slab along column 1 ---- */
    axisYInvLen = 1.0
                / sqrt((double)boneMatrix->m[1] * boneMatrix->m[1]
                     + (double)boneMatrix->m[4] * boneMatrix->m[4]
                     + (double)boneMatrix->m[7] * boneMatrix->m[7]);
    axisZOrRadSq = (float)axisYInvLen;
    axisXOrScratch = (float)(axisYInvLen * boneMatrix->m[1]);
    axisYOrTop = boneMatrix->m[4] * axisZOrRadSq;
    axisZOrRadSq = axisZOrRadSq * boneMatrix->m[7];
    denomYRaw = (double)axisXOrScratch * rayDir->x + (double)axisYOrTop * rayDir->y + (double)axisZOrRadSq * rayDir->z;
    denomY = (float)denomYRaw;
    /* 0x464EFA: test ah,40h -- parallel slab when the unrounded denom == 0.0f or NaN */
    if ( RAYTEST_X87_EQ_OR_UNORD(denomYRaw, 0.0f) )
    {
      projOrT = axisXOrScratch * relA.x + axisYOrTop * relA.y + axisZOrRadSq * relA.z;
      projMaxY = axisXOrScratch * pointB.x + axisYOrTop * pointB.y + axisZOrRadSq * pointB.z;
      /* 0x465075..0x4650AB: test ah,1 on each -- miss when both >= 0.0f, or both < 0.0f or NaN */
      if ( (projOrT >= 0.0f && projMaxY >= 0.0f)
        || (RAYTEST_X87_LT_OR_UNORD(projOrT, 0.0f) && RAYTEST_X87_LT_OR_UNORD(projMaxY, 0.0f)) )
        continue;
    }
    else
    {
      if ( denomY < 0.0f )      /* 0x464F11: float copy */
      {
        tMinNegY = ((double)axisXOrScratch * relA.x + (double)axisYOrTop * relA.y + (double)axisZOrRadSq * relA.z) / denomY;
        projOrT = (float)tMinNegY;
        /* 0x464FBC: test ah,1 -- tFar updated when the unrounded t < tFar or NaN */
        if ( RAYTEST_X87_LT_OR_UNORD(tMinNegY, tFar) )
          tFar = projOrT;
        tMaxNegY = ((double)axisXOrScratch * pointB.x + (double)axisYOrTop * pointB.y + (double)axisZOrRadSq * pointB.z) / denomY;
        /* 0x464FF7: test ah,41h -- tNear updated when t > tNear ordered (NaN keeps tNear) */
        if ( tMaxNegY > tNear )
        {
          tNearCandY = (float)tMaxNegY;
          tNear = tNearCandY;
          hitAxis = 4;
        }
      }
      else
      {
        tMinPosY = ((double)axisXOrScratch * relA.x + (double)axisYOrTop * relA.y + (double)axisZOrRadSq * relA.z) / denomY;
        projOrT = (float)tMinPosY;
        /* 0x464F3D: test ah,41h -- tNear updated when the unrounded t > tNear ordered (NaN keeps
         * tNear); the float copy is stored */
        if ( tMinPosY > tNear )
        {
          tNear = projOrT;
          hitAxis = 1;
        }
        tMaxPosY = ((double)axisXOrScratch * pointB.x + (double)axisYOrTop * pointB.y + (double)axisZOrRadSq * pointB.z) / denomY;
        /* 0x464F88: test ah,1 -- tFar updated when t < tFar or NaN */
        if ( RAYTEST_X87_LT_OR_UNORD(tMaxPosY, tFar) )
        {
          tFarCandY = (float)tMaxPosY;
          tFar = tFarCandY;
        }
      }
      /* 0x46501D: test ah,1 -- miss when tFar < tNear or NaN */
      if ( RAYTEST_X87_LT_OR_UNORD(tFar, tNear) )
        continue;
    }

    /* ---- slab along column 2 ---- */
    axisZInvLen = 1.0
                / sqrt((double)boneMatrix->m[2] * boneMatrix->m[2]
                     + (double)boneMatrix->m[5] * boneMatrix->m[5]
                     + (double)boneMatrix->m[8] * boneMatrix->m[8]);
    axisZOrRadSq = (float)axisZInvLen;
    axisXOrScratch = (float)(axisZInvLen * boneMatrix->m[2]);
    axisYOrTop = boneMatrix->m[5] * axisZOrRadSq;
    axisZOrRadSq = axisZOrRadSq * boneMatrix->m[8];
    denomZRaw = (double)axisXOrScratch * rayDir->x + (double)axisYOrTop * rayDir->y + (double)axisZOrRadSq * rayDir->z;
    denomZ = (float)denomZRaw;
    /* 0x46515C: test ah,40h -- parallel slab when the unrounded denom == 0.0f or NaN */
    if ( RAYTEST_X87_EQ_OR_UNORD(denomZRaw, 0.0f) )
    {
      projOrT = axisXOrScratch * relA.x + axisYOrTop * relA.y + axisZOrRadSq * relA.z;
      projMaxZ = axisXOrScratch * pointB.x + axisYOrTop * pointB.y + axisZOrRadSq * pointB.z;
      /* 0x4652C2..0x4652F8: test ah,1 on each -- miss when both >= 0.0f, or both < 0.0f or NaN */
      if ( (projOrT >= 0.0f && projMaxZ >= 0.0f)
        || (RAYTEST_X87_LT_OR_UNORD(projOrT, 0.0f) && RAYTEST_X87_LT_OR_UNORD(projMaxZ, 0.0f)) )
        continue;
    }
    else if ( denomZ < 0.0f )   /* 0x465173: float copy */
    {
      tMinNegZ = ((double)axisXOrScratch * relA.x + (double)axisYOrTop * relA.y + (double)axisZOrRadSq * relA.z) / denomZ;
      projOrT = (float)tMinNegZ;
      /* 0x46521E: test ah,1 -- tFar updated when t < tFar or NaN */
      if ( RAYTEST_X87_LT_OR_UNORD(tMinNegZ, tFar) )
        tFar = projOrT;
      tMaxNegZ = ((double)axisXOrScratch * pointB.x + (double)axisYOrTop * pointB.y + (double)axisZOrRadSq * pointB.z) / denomZ;
      /* 0x465259: test ah,41h -- tNear updated when t > tNear ordered (NaN keeps tNear) */
      if ( tMaxNegZ > tNear )
      {
        tNearCandZ = (float)tMaxNegZ;
        tNear = tNearCandZ;
        hitAxis = 5;
      }
    }
    else
    {
      tMinPosZ = ((double)axisXOrScratch * relA.x + (double)axisYOrTop * relA.y + (double)axisZOrRadSq * relA.z) / denomZ;
      projOrT = (float)tMinPosZ;
      /* 0x46519F: test ah,41h -- tNear updated when t > tNear ordered (NaN keeps tNear) */
      if ( tMinPosZ > tNear )
      {
        tNear = projOrT;
        hitAxis = 2;
      }
      tMaxPosZ = ((double)axisXOrScratch * pointB.x + (double)axisYOrTop * pointB.y + (double)axisZOrRadSq * pointB.z) / denomZ;
      /* 0x4651EA: test ah,1 -- tFar updated when t < tFar or NaN */
      if ( RAYTEST_X87_LT_OR_UNORD(tMaxPosZ, tFar) )
      {
        tFarCandZ = (float)tMaxPosZ;
        tFar = tFarCandZ;
      }
    }

    /* 0x46530D: tFar > tNear, test ah,41h (ordered);
     * 0x465324: tNear <= 1.0f (flt_5C02D8), test ah,41h + jz -- NaN passes;
     * 0x465338: tFar >= 0.0f, test ah,1 -- NaN misses */
    if ( tFar > tNear && RAYTEST_X87_LE_OR_UNORD(tNear, 1.0f) && tFar >= 0.0f )
    {
      if ( outResult )
      {
        /* 0x465359: test ah,1 -- tNear >= 0.0f is a face hit; < 0.0f or NaN means the ray starts
         * inside the box (fraction 0, normal = normalized rayDir) */
        if ( tNear >= 0.0f )
        {
          /* signed jl: hitAxis 3..5 -> column hitAxis-3 scaled by -1.0 (dbl_5C02E0), 0..2 ->
           * +1.0 (dbl_5C02D0); the normal points along the ray (into the box) */
          if ( hitAxis < 3 )
          {
            axisZOrRadSq = (float)(1.0
                                 / sqrt((double)boneMatrix->m[hitAxis] * boneMatrix->m[hitAxis]
                                      + (double)boneMatrix->m[hitAxis + 3] * boneMatrix->m[hitAxis + 3]
                                      + (double)boneMatrix->m[hitAxis + 6] * boneMatrix->m[hitAxis + 6]));
          }
          else
          {
            hitAxis -= 3;
            axisZOrRadSq = (float)(-1.0
                                 / sqrt((double)boneMatrix->m[hitAxis] * boneMatrix->m[hitAxis]
                                      + (double)boneMatrix->m[hitAxis + 3] * boneMatrix->m[hitAxis + 3]
                                      + (double)boneMatrix->m[hitAxis + 6] * boneMatrix->m[hitAxis + 6]));
          }
          outResult->normal.x = boneMatrix->m[hitAxis] * axisZOrRadSq;
          outResult->normal.y = boneMatrix->m[hitAxis + 3] * axisZOrRadSq;
          outResult->normal.z = boneMatrix->m[hitAxis + 6] * axisZOrRadSq;
          outResult->fraction = tNear;
          outResult->position.x = rayDir->x * tNear + sourcePos->x;
          outResult->position.y = rayDir->y * tNear + sourcePos->y;
          outResult->position.z = rayDir->z * tNear + sourcePos->z;
        }
        else
        {
          tNear = 0.0f;
          math_Vec3NormalizeTo_568AC0(&outResult->normal, rayDir);
          outResult->position = *sourcePos;
          outResult->distance = 0.0f;   /* dead store: distance is rewritten below as rayLength * 0 */
          outResult->fraction = 0.0f;
        }
        boxFractionD = tNear;           /* double temp ([ebp-B4h]) */
        outResult->distance = (float)(sqrt((double)rayDir->x * rayDir->x
                                         + (double)rayDir->y * rayDir->y
                                         + (double)rayDir->z * rayDir->z)
                                    * boxFractionD);
        /* targetVolume = product of the box extents scaled by the matrix column lengths; each
         * extent is an unrounded difference held as a double */
        boxExtentX = (double)shape->boxMax.x - shape->boxMin.x;
        relA.x = (float)(sqrt((double)boneMatrix->m[0] * boneMatrix->m[0]
                            + (double)boneMatrix->m[3] * boneMatrix->m[3]
                            + (double)boneMatrix->m[6] * boneMatrix->m[6])
                       * boxExtentX);
        boxExtentY = (double)shape->boxMax.y - shape->boxMin.y;
        relA.y = (float)(sqrt((double)boneMatrix->m[1] * boneMatrix->m[1]
                            + (double)boneMatrix->m[4] * boneMatrix->m[4]
                            + (double)boneMatrix->m[7] * boneMatrix->m[7])
                       * boxExtentY);
        boxExtentZ = (double)shape->boxMax.z - shape->boxMin.z;
        relA.z = (float)(sqrt((double)boneMatrix->m[2] * boneMatrix->m[2]
                            + (double)boneMatrix->m[5] * boneMatrix->m[5]
                            + (double)boneMatrix->m[8] * boneMatrix->m[8])
                       * boxExtentZ);
        outResult->targetVolume = relA.x * relA.y * relA.z;
        goto LABEL_66;
      }
      return 1;
    }
LABEL_2:
    ;
  }

  /* shapeType 1 = Y-axis cylinder: boxMin = base centre (part space), boxMax.x = height,
   * boxMax.y = radius^2, boxMax.z unused; any other type ends the walk with 0 */
  if ( shape->shapeType != 1 )
    return 0;
  math_TransformPoint_568950(boneMatrix, &shape->boxMin, &pointB);
  relA.x = pointB.x - sourcePos->x;
  relA.y = pointB.y - sourcePos->y;
  relA.z = pointB.z - sourcePos->z;
  axisYOrTop = (float)sqrt((double)boneMatrix->m[1] * boneMatrix->m[1]
                         + (double)boneMatrix->m[4] * boneMatrix->m[4]
                         + (double)boneMatrix->m[7] * boneMatrix->m[7]);
  /* top = height * |column 1| + relA.y (relative Y of the far cap); pointB holds the absolute
   * world base point here */
  axisYOrTop = shape->boxMax.x * axisYOrTop + relA.y;
  /* world radius^2 = local radius^2 * |column 0|^2 (X-axis scale) */
  axisZOrRadSq = (boneMatrix->m[0] * boneMatrix->m[0]
                + boneMatrix->m[3] * boneMatrix->m[3]
                + boneMatrix->m[6] * boneMatrix->m[6])
               * shape->boxMax.y;
  /* 0x46585E: test ah,40h -- rayDir.y == 0.0f or NaN: ray parallel to the caps */
  if ( RAYTEST_X87_EQ_OR_UNORD(rayDir->y, 0.0f) )
  {
    /* 0x465A9A: relA.y > 0.0f, test ah,41h (ordered); 0x465AAA: top < 0.0f or NaN, test ah,1 */
    if ( relA.y > 0.0f || RAYTEST_X87_LT_OR_UNORD(axisYOrTop, 0.0f) )
      goto LABEL_2;
    /* -1000.0f (0xC47A0000) / 1000.0f (0x447A0000): cap interval unbounded */
    cylTNear = -1000.0f;
    tFar = 1000.0f;
LABEL_92:
    /* side test. Reached from the cap path, axisYOrTop then holds the cap Z delta, not top */
    projOrT = relA.x * rayDir->x + relA.z * rayDir->z;
    radialDistSqRaw = (double)relA.x * relA.x + (double)relA.z * relA.z;
    radialDistSq = (float)radialDistSqRaw;
    /* inside when radialDistSq < r^2 (0x465AF7, unrounded; NaN counts), relA.y < 0.0f
     * (0x465B08; NaN counts) and top >= 0.0f (0x465B1C, test ah,1: NaN -> outside) */
    if ( radialDistSqRaw >= axisZOrRadSq || relA.y >= 0.0f || RAYTEST_X87_LT_OR_UNORD(axisYOrTop, 0.0f) )
    {
      /* 0x465BAE: radialDistSq > r^2, test ah,41h (ordered); 0x465BBB: b < 0.0f or NaN, test ah,1 */
      if ( radialDistSq > axisZOrRadSq && RAYTEST_X87_LT_OR_UNORD(projOrT, 0.0f) )
        goto LABEL_2;
      rayXZLenSqRaw = (double)rayDir->x * rayDir->x + (double)rayDir->z * rayDir->z;
      axisXOrScratch = (float)rayXZLenSqRaw;
      /* 0x465BE8: test ah,40h -- miss when the unrounded XZ length^2 == 0.0f or NaN */
      if ( RAYTEST_X87_EQ_OR_UNORD(rayXZLenSqRaw, 0.0f) )
        goto LABEL_2;
      sideDiscRaw = (double)axisZOrRadSq - radialDistSq + (double)projOrT * projOrT / axisXOrScratch;
      sideDisc = (float)sideDiscRaw;
      /* 0x465C14: test ah,41h -- miss when the unrounded disc <= 0.0f or NaN */
      if ( RAYTEST_X87_LE_OR_UNORD(sideDiscRaw, 0.0f) )
        goto LABEL_2;
      axisXOrScratch = (float)sqrt(axisXOrScratch);
      axisYOrTop = (float)sqrt(sideDisc);
      sideTRaw = ((double)projOrT / axisXOrScratch - axisYOrTop) / axisXOrScratch;
      projOrT = (float)sideTRaw;
      /* 0x465C5F: unrounded t < 0.0f or NaN (test ah,1); 0x465C73: t >= 1.0f (flt_5C02D8,
       * ordered); 0x465C87: t <= tNear or NaN (test ah,41h); 0x465C9B: t >= tFar (ordered) */
      if ( RAYTEST_X87_LT_OR_UNORD(sideTRaw, 0.0f)
        || projOrT >= 1.0f
        || RAYTEST_X87_LE_OR_UNORD(projOrT, cylTNear)
        || projOrT >= tFar )
        goto LABEL_2;
      if ( !outResult )
        return 1;
      outResult->fraction = projOrT;
      outResult->position.x = rayDir->x * projOrT + sourcePos->x;
      outResult->position.y = rayDir->y * projOrT + sourcePos->y;
      outResult->position.z = rayDir->z * projOrT + sourcePos->z;
      /* normal = (base - hit) in XZ, y = 0 (points into the cylinder) */
      outResult->normal.x = pointB.x - outResult->position.x;
      outResult->normal.y = 0.0f;
      outResult->normal.z = pointB.z - outResult->position.z;
      math_Vec3Normalize_568A80(&outResult->normal);
      sideFractionD = projOrT;
      outResult->distance = (float)(sqrt((double)rayDir->x * rayDir->x
                                       + (double)rayDir->y * rayDir->y
                                       + (double)rayDir->z * rayDir->z)
                                  * sideFractionD);
      /* 3.1415927f (flt_5C02E8): volume = pi * r^2 * height * |column 1|, the product a double temp */
      sideVolumeFactor = (double)3.1415927f * axisZOrRadSq * shape->boxMax.x;
      outResult->targetVolume = (float)(sqrt((double)boneMatrix->m[1] * boneMatrix->m[1]
                                           + (double)boneMatrix->m[4] * boneMatrix->m[4]
                                           + (double)boneMatrix->m[7] * boneMatrix->m[7])
                                      * sideVolumeFactor);
    }
    else
    {
      if ( !outResult )
        return 1;
      outResult->distance = 0.0f;
      outResult->fraction = 0.0f;
      outResult->position = *sourcePos;
      outResult->normal.x = relA.x;
      outResult->normal.z = relA.z;
      outResult->normal.y = 0.0f;
      math_Vec3Normalize_568A80(&outResult->normal);
      /* 3.1415927f (flt_5C02E8): volume = pi * r^2 * (top - relA.y), world-space height */
      outResult->targetVolume = (float)((double)3.1415927f * axisZOrRadSq * ((double)axisYOrTop - relA.y));
    }
LABEL_66:
    outResult->hitPartRecord = NULL;
    /* hob_object +0x28 part-name records, 10 bytes: name[9], partIdx at +9 (movzx, unsigned);
     * the table ends at name[0] == 0 (movsx). hitPartRecord = the hit part's record, else NULL */
    nameEntry = (const char *)target->header.modelData->partNameTable;
    if ( nameEntry )
    {
      while ( *nameEntry )
      {
        if ( (uint8_t)nameEntry[9] == partIdx )
        {
          outResult->hitPartRecord = nameEntry;
          return 1;
        }
        nameEntry += 10;
      }
    }
    return 1;
  }

  /* caps: ray crosses the base plane (t0) and the top plane (t1) */
  projOrT = relA.y / rayDir->y;
  tTop = axisYOrTop / rayDir->y;
  /* 0x46588D: test ah,1 -- t0 >= t1 ordered -> (t1, t0); t0 < t1 or NaN -> (t0, t1) */
  if ( projOrT >= tTop )
  {
    cylTNear = tTop;
    tFar = projOrT;
  }
  else
  {
    cylTNear = projOrT;
    tFar = tTop;
  }
  /* 0x4658C6: test ah,41h -- side test when tNear <= 0.0f or NaN */
  if ( RAYTEST_X87_LE_OR_UNORD(cylTNear, 0.0f) )
    goto LABEL_92;
  /* 0x4658DD: test ah,1 + jz -- side test when tNear >= 1.0f ordered */
  if ( cylTNear >= 1.0f )
    goto LABEL_92;
  /* each cap delta is kept unrounded and multiplied by its own float copy */
  capDxRaw = (double)relA.x - (double)rayDir->x * cylTNear;
  axisXOrScratch = (float)capDxRaw;
  capDzRaw = (double)relA.z - (double)rayDir->z * cylTNear;
  axisYOrTop = (float)capDzRaw;
  capDistSqRaw = capDxRaw * axisXOrScratch + capDzRaw * axisYOrTop;
  axisXOrScratch = (float)capDistSqRaw;
  /* 0x46591C: test ah,1 -- cap hit when the unrounded distSq < radius^2 or NaN */
  if ( !RAYTEST_X87_LT_OR_UNORD(capDistSqRaw, axisZOrRadSq) )
    goto LABEL_92;
  if ( outResult )
  {
    outResult->fraction = cylTNear;
    outResult->position.x = rayDir->x * cylTNear + sourcePos->x;
    outResult->position.y = rayDir->y * cylTNear + sourcePos->y;
    outResult->position.z = rayDir->z * cylTNear + sourcePos->z;
    outResult->normal.x = 0.0f;
    outResult->normal.z = 0.0f;
    /* 0x46599F: test ah,1 -- -1.0f when rayDir.y < 0.0f or NaN, else +1.0f (the normal points
     * along the ray) */
    if ( RAYTEST_X87_LT_OR_UNORD(rayDir->y, 0.0f) )
      capNormalY = -1.0f;
    else
      capNormalY = 1.0f;
    outResult->normal.y = capNormalY;
    capFractionD = cylTNear;            /* double temp ([ebp-D8h]) */
    outResult->distance = (float)(sqrt((double)rayDir->x * rayDir->x
                                     + (double)rayDir->y * rayDir->y
                                     + (double)rayDir->z * rayDir->z)
                                * capFractionD);
    /* 3.1415927f (flt_5C02E8, 0x40490FDB): volume = pi * r^2 * height * |column 1|, the product
     * a double temp */
    capVolumeFactor = (double)3.1415927f * axisZOrRadSq * shape->boxMax.x;
    outResult->targetVolume = (float)(sqrt((double)boneMatrix->m[1] * boneMatrix->m[1]
                                         + (double)boneMatrix->m[4] * boneMatrix->m[4]
                                         + (double)boneMatrix->m[7] * boneMatrix->m[7])
                                    * capVolumeFactor);
    goto LABEL_66;
  }
  return 1;
}

math_matrix4x3 *__cdecl raytest_GetPartWorldMatrix_465E03(struct object_part *part, math_matrix4x3 *scratch)
{
  int pingPong;
  math_matrix4x3 *accum;
  math_matrix4x3 *product = NULL;   /* always set: the loop runs at least once past the root check */

  pingPong = 0;
  /* root part (links[2] == NULL): its own matrix is the world matrix */
  if ( !part->links[2] )
    return &part->matrix;
  for ( accum = &part->matrix; ; accum = product )
  {
    part = RAYTEST_PART_PARENT(part);
    if ( !part )
      break;
    product = &scratch[++pingPong & 1];
    /* product = parent.matrix x accum; the destination alternates scratch[1], scratch[0], ...
     * so it never aliases accum */
    math_MultiplyMatrix4x3_5682E0(&part->matrix, accum, product);
  }
  return product;
}

raytest_bsphere *__cdecl raytest_GetCachedBoundingSphere_465E74(struct object_simple_instance *instance)
{
  float fallbackLocalRadiusSq;
  float slotLocalRadiusSq;
  raytest_bsphere *entry;

  /* poolSlotIdx (byte +0x0B) is 1-based; nonzero -> entry already computed since the slot was taken */
  if ( instance->header.poolSlotIdx )
    return &raytest_BoundingSphereCache_7071E0[instance->header.poolSlotIdx - 1];
  /* free-list head is a u16 read zero-extended, jle -> pool empty at head == 0: entry [0]
   * (slot 1) is never popped, 127 of 128 entries usable */
  if ( object_InstancePoolFreeListHead_7079E0 )
  {
    instance->header.poolSlotIdx = (uint8_t)object_InstancePoolFreeList_707A00[object_InstancePoolFreeListHead_7079E0--];
    entry = &raytest_BoundingSphereCache_7071E0[instance->header.poolSlotIdx - 1];
    math_TransformPoint_568950(
      &instance->part0.matrix,
      &instance->header.modelData->boundingSphereCenter,
      &entry->center);
    /* 4.0f (flt_5C02EC): flagWord bit 0x40 doubles the radius (r^2 * 4) */
    if ( (instance->header.flagWord & 0x40) != 0 )
      slotLocalRadiusSq = instance->header.modelData->boundingRadiusSquared * 4.0f;
    else
      slotLocalRadiusSq = instance->header.modelData->boundingRadiusSquared;
    /* world r^2 = |matrix column 1|^2 * local r^2 (Y-axis scale only) */
    entry->radiusSquared = (instance->part0.matrix.m[1] * instance->part0.matrix.m[1]
                          + instance->part0.matrix.m[4] * instance->part0.matrix.m[4]
                          + instance->part0.matrix.m[7] * instance->part0.matrix.m[7])
                         * slotLocalRadiusSq;
    return entry;
  }
  else
  {
    math_TransformPoint_568950(
      &instance->part0.matrix,
      &instance->header.modelData->boundingSphereCenter,
      &raytest_BSphereFallback_64AEB0.center);
    if ( (instance->header.flagWord & 0x40) != 0 )
      fallbackLocalRadiusSq = instance->header.modelData->boundingRadiusSquared * 4.0f;
    else
      fallbackLocalRadiusSq = instance->header.modelData->boundingRadiusSquared;
    /* pool exhausted: one static fallback entry, overwritten by every call */
    raytest_BSphereFallback_64AEB0.radiusSquared = (instance->part0.matrix.m[1] * instance->part0.matrix.m[1]
                                                  + instance->part0.matrix.m[4] * instance->part0.matrix.m[4]
                                                  + instance->part0.matrix.m[7] * instance->part0.matrix.m[7])
                                                 * fallbackLocalRadiusSq;
    return &raytest_BSphereFallback_64AEB0;
  }
}

float __cdecl raytest_GetSphereRayHitFraction_465FEB(
        struct object_simple_instance *target,
        math_vec3 *sourcePos,
        math_vec3 *rayDir)
{
  double discriminantRaw;
  double rayLengthRaw;
  double projOverLength;
  double hitDistanceRaw;
  float toCenterY;
  float toCenterX;
  float rayLength;
  float proj;
  float hitDistance;
  raytest_bsphere *sphere;
  float centerDistSq;
  float discriminant;
  float toCenterZ;

  sphere = raytest_GetCachedBoundingSphere_465E74(target);
  toCenterX = sphere->center.x - sourcePos->x;
  toCenterY = sphere->center.y - sourcePos->y;
  toCenterZ = sphere->center.z - sourcePos->z;
  proj = toCenterX * rayDir->x + toCenterY * rayDir->y + toCenterZ * rayDir->z;
  centerDistSq = toCenterX * toCenterX + toCenterY * toCenterY + toCenterZ * toCenterZ;
  /* 0x46606B: centerDistSq > radiusSq, test ah,41h (ordered, NaN does not reject);
   * 0x466078: proj < 0.0f, test ah,1 -- a NaN proj rejects */
  if ( centerDistSq > sphere->radiusSquared && RAYTEST_X87_LT_OR_UNORD(proj, 0.0f) )
    return -1.0f;
  discriminantRaw = (double)sphere->radiusSquared
                  - centerDistSq
                  + (double)proj * proj
                  / ((double)rayDir->x * rayDir->x + (double)rayDir->y * rayDir->y + (double)rayDir->z * rayDir->z);
  discriminant = (float)discriminantRaw;
  /* 0x4660C5: test ah,41h -- miss when the unrounded discriminant <= 0.0f or NaN */
  if ( RAYTEST_X87_LE_OR_UNORD(discriminantRaw, 0.0f) )
    return -1.0f;
  rayLengthRaw = sqrt((double)rayDir->x * rayDir->x + (double)rayDir->y * rayDir->y + (double)rayDir->z * rayDir->z);
  rayLength = (float)rayLengthRaw;
  projOverLength = proj / rayLengthRaw;          /* double temp ([ebp-20h]) */
  hitDistanceRaw = projOverLength - sqrt(discriminant);
  /* 0x466126: test ah,41h + jz -- miss only when hitDistance > rayLength ordered (NaN passes) */
  if ( hitDistanceRaw > rayLength )
    return -1.0f;                                /* -1.0f (flt_5C02F0) = miss */
  hitDistance = (float)hitDistanceRaw;
  /* the original returns float hitDistance / float rayLength unrounded in st0 */
  return hitDistance / rayLength;
}

void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter)
{
  math_TransformPoint_568950(&instance->part0.matrix, &instance->header.modelData->boundingSphereCenter, outCenter);
}
