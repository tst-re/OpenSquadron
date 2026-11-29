/**
 * @file mathUtility_spline.c
 * @brief Spline-follow position/orientation helpers.
 *
 * Thin wrappers over the @c view spline sampler that add a world offset and
 * derive a facing orientation (yaw/pitch, plus optional roll/bank) for a point
 * moving along a path spline. Shared by the frontend hangar craft animation
 * (selectCraft), AI spline-follow movement (aiMovement) and the briefing
 * fly-in (scroller).
 *
 * Original source: frontend\math_utility.c
 * (D:\Scoundrel\Code\RoguePC\src\frontend\math_utility.c; same object file and
 * constant pool as mathUtility_Vec3Lerp_43E04E).
 */

#include <math.h>

#include "math/matrix.h"
#include "math/trig.h"
#include "math/vec.h"
#include "view/view.h"

#include "mathUtility/mathUtility.h"

void __cdecl mathUtility_EvalSplineStartPoint_43D5B0(math_spline *spline, math_vec3 *positionOffset, math_vec3 *outPosition)
{
    view_SplineEvaluate_5694B0(spline, outPosition, 0.0f);
    outPosition->x = outPosition->x + positionOffset->x;
    outPosition->y = outPosition->y + positionOffset->y;
    outPosition->z = outPosition->z + positionOffset->z;
}

void __cdecl mathUtility_ComputeSplineOrientationNoBank_43D5F5(
        math_spline *spline,
        math_vec3 *positionOffset,
        math_vec3 *outPosition,
        math_vec3 *outEulerAngles,
        float t)
{
    mathUtility_ComputeSplineFollowOrientation_43D62A(spline, positionOffset, outPosition, outEulerAngles, 1.0f, 1.0f, t);
    outEulerAngles->z = 0.0f;
}

void __cdecl mathUtility_ComputeSplineFollowOrientation_43D62A(
        math_spline *spline,
        math_vec3 *positionOffset,
        math_vec3 *outPosition,
        math_vec3 *outEulerAngles,
        float bankGain,
        float unused,
        float t)
{
    double yawAsin_xNeg_zNeg;
    double yawAsin_xPos_zNeg;
    double yawAsin_xNeg_zPos;
    double yawAsin_xPos_zPos;
    double pitchAsin_yNeg_zNeg;
    double pitchAsin_yPos_zNeg;
    double pitchAsin_yNeg_zPos;
    double pitchAsin_yPos_zPos;
    double yawDeltaExt;
    float tTrail;
    float negDirX_xNeg_zNeg;
    float negDirX_xNeg_zPos;
    float negYaw;
    float negDirZ_yNeg_zNeg;
    float negDirZ_yPos_zNeg;
    float prevYaw;
    math_vec3 trailPoint;
    math_vec3 leadPoint;
    float yawDelta;
    math_vec3 dir;
    math_matrix4x3 yawRotation;
    math_vec3 tangent;
    float tLead;

    (void)unused;

    prevYaw = outEulerAngles->y;
    tLead = t * 0.99900001f + 0.001f;
    tTrail = tLead - 0.00089999998f;
    view_SplineEvaluate_5694B0(spline, &trailPoint, tTrail);
    trailPoint.x = trailPoint.x + positionOffset->x;
    trailPoint.y = trailPoint.y + positionOffset->y;
    trailPoint.z = trailPoint.z + positionOffset->z;
    view_SplineEvaluate_5694B0(spline, &leadPoint, tLead);
    leadPoint.x = leadPoint.x + positionOffset->x;
    leadPoint.y = leadPoint.y + positionOffset->y;
    leadPoint.z = leadPoint.z + positionOffset->z;
    tangent.x = leadPoint.x - trailPoint.x;
    tangent.y = leadPoint.y - trailPoint.y;
    tangent.z = leadPoint.z - trailPoint.z;
    *outPosition = leadPoint;
    dir.x = tangent.x;
    dir.z = tangent.z;
    dir.y = 0.0f;
    /* Length result discarded; no zero-length guard (0/0 -> NaN components,
     * which take the (x < 0, z < 0) branch). */
    math_Vec3Normalize_568A80(&dir);
    if ( dir.x >= 0.0f || dir.z >= 0.0f )
    {
        if ( dir.x < 0.0f || dir.z >= 0.0f )
        {
            if ( dir.x >= 0.0f || dir.z < 0.0f )
            {
                yawAsin_xPos_zPos = math_Asin_568020(dir.x);
                /* 57.29578f is a float constant (fmul m32); 180/270/90 are double. */
                outEulerAngles->y = (float)fabs(yawAsin_xPos_zPos * 57.29578f);
            }
            else
            {
                negDirX_xNeg_zPos = -dir.x;
                yawAsin_xNeg_zPos = math_Asin_568020(negDirX_xNeg_zPos);
                outEulerAngles->y = (float)-fabs(yawAsin_xNeg_zPos * 57.29578f);
            }
        }
        else
        {
            yawAsin_xPos_zNeg = math_Asin_568020(dir.x);
            outEulerAngles->y = (float)(-fabs(yawAsin_xPos_zNeg * 57.29578f) - 180.0);
        }
    }
    else
    {
        negDirX_xNeg_zNeg = -dir.x;
        yawAsin_xNeg_zNeg = math_Asin_568020(negDirX_xNeg_zNeg);
        outEulerAngles->y = (float)(fabs(yawAsin_xNeg_zNeg * 57.29578f) - 180.0);
    }
    negYaw = -outEulerAngles->y;
    math_SetRotationMatrixY_568820(&yawRotation, negYaw);
    math_TransformPoint_568950(&yawRotation, &tangent, &dir);
    dir.x = 0.0f;
    math_Vec3Normalize_568A80(&dir);
    if ( dir.y >= 0.0f || dir.z >= 0.0f )
    {
        if ( dir.y < 0.0f || dir.z >= 0.0f )
        {
            if ( dir.y >= 0.0f || dir.z < 0.0f )
            {
                pitchAsin_yPos_zPos = math_Asin_568020(dir.z);
                outEulerAngles->x = (float)(fabs(pitchAsin_yPos_zPos * 57.29578f) - 90.0);
            }
            else
            {
                pitchAsin_yNeg_zPos = math_Asin_568020(dir.z);
                outEulerAngles->x = (float)(-fabs(pitchAsin_yNeg_zPos * 57.29578f) - 270.0);
            }
        }
        else
        {
            negDirZ_yPos_zNeg = -dir.z;
            pitchAsin_yPos_zNeg = math_Asin_568020(negDirZ_yPos_zNeg);
            outEulerAngles->x = (float)(-fabs(pitchAsin_yPos_zNeg * 57.29578f) - 90.0);
        }
    }
    else
    {
        negDirZ_yNeg_zNeg = -dir.z;
        pitchAsin_yNeg_zNeg = math_Asin_568020(negDirZ_yNeg_zNeg);
        outEulerAngles->x = (float)(fabs(pitchAsin_yNeg_zNeg * 57.29578f) - 270.0);
    }
    /* yawDelta is the float-rounded copy; the > 180 test uses the unrounded value. */
    yawDeltaExt = outEulerAngles->y - prevYaw;
    yawDelta = (float)yawDeltaExt;
    if ( yawDeltaExt > 180.0 )
        yawDelta = yawDelta - 360.0f;
    /* Also taken when yawDelta is NaN. */
    if ( !(yawDelta >= -180.0f) )
        yawDelta = yawDelta + 360.0f;
    outEulerAngles->z = (float)((yawDelta * bankGain + outEulerAngles->z) * 0.9375);
}
