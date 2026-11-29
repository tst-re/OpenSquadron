/**
 * @file math_misc.c
 * @brief Miscellaneous math helpers: smoothstep, pose orthonormalization and
 *        Euler-angle conversion, pose <-> matrix conversion, and heading /
 *        pitch / roll transform builders.
 */

#include <math.h>

#include "math/constants.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "math/trig.h"
#include "math/types.h"
#include "math/vec.h"

/* Orthonormalization snap threshold: axis components with a smaller magnitude
 * are forced to zero. */
#define MATH_ORTHO_EPSILON 0.0000001000000011686097

float __cdecl math_SmoothStep_43D9C4(float t) {
    if (t >= 0.0f) {
        if (t > 1.0f) {
            t = 1.0f;
        }
    } else {
        t = 0.0f;
    }
    if (t > 0.5f) {
        return (float)(1.0 - (1.0 - (double)t) * 2.0 * (1.0 - (double)t));
    } else {
        return (float)(2.0 * (double)t * (double)t);
    }
}

void __cdecl math_MatrixOrthonormalize_46F4C8(math_pose *pose) {
    math_vec3 third;

    math_Vec3Normalize_568A80(&pose->axisX);
    math_Vec3Cross_568B20(&third, &pose->axisY, &pose->axisX);
    math_Vec3Normalize_568A80(&third);
    math_Vec3Cross_568B20(&pose->axisY, &pose->axisX, &third);
}

void __cdecl math_MatrixOrthonormalizeClean_46F513(math_pose *pose) {
    math_MatrixOrthonormalize_46F4C8(pose);
    /* Snap axis components with magnitude below 1e-7 exactly to zero. */
    if (fabs(pose->axisX.x) < MATH_ORTHO_EPSILON) pose->axisX.x = 0.0f;
    if (fabs(pose->axisX.y) < MATH_ORTHO_EPSILON) pose->axisX.y = 0.0f;
    if (fabs(pose->axisX.z) < MATH_ORTHO_EPSILON) pose->axisX.z = 0.0f;
    if (fabs(pose->axisY.x) < MATH_ORTHO_EPSILON) pose->axisY.x = 0.0f;
    if (fabs(pose->axisY.y) < MATH_ORTHO_EPSILON) pose->axisY.y = 0.0f;
    if (fabs(pose->axisY.z) < MATH_ORTHO_EPSILON) pose->axisY.z = 0.0f;
}

void __cdecl math_SetRotationAxesFromAngles_46F626(math_pose *pose,
                                                   const float rotX, const float rotY, const float rotZ) {
    math_matrix4x3 rot;

    math_SetRotationMatrixX_568740(&rot, rotX);
    math_RotateMatrixY_568790(&rot, rotY);
    math_RotateMatrixZ_568870(&rot, rotZ);
    pose->axisX.x = rot.m[2];
    pose->axisX.y = rot.m[5];
    pose->axisX.z = rot.m[8];
    pose->axisY.x = rot.m[1];
    pose->axisY.y = rot.m[4];
    pose->axisY.z = rot.m[7];
}

void __cdecl math_ExtractPitchYawAndFlip_46F68A(math_pose *pose, math_vec3 *v) {
    math_matrix4x3 rot;
    math_vec3 fwdYawed;     /* Ry(-yaw) * axisX; reused for the final up vector */
    math_vec3 upYawed;      /* Ry(-yaw) * axisY */

    v->y = (float)(math_Atan2_568130(pose->axisX.x, pose->axisX.z) * MATH_RAD2DEG);
    const float yawNeg = -v->y;
    math_SetRotationMatrixY_568820(&rot, yawNeg);
    math_TransformPoint_568950(&rot, &pose->axisX, &fwdYawed);
    math_TransformPoint_568950(&rot, &pose->axisY, &upYawed);
    fwdYawed.x = 0.0f;
    v->x = (float)(-math_Atan2_568130(fwdYawed.y, fwdYawed.z) * MATH_RAD2DEG);
    const float pitchNeg = -v->x;
    math_SetRotationMatrixX_568740(&rot, pitchNeg);
    math_TransformPoint_568950(&rot, &upYawed, &fwdYawed);
    if (fwdYawed.y < 0.0f) {
        v->z = 180.0f;
        v->x = -v->x;
        v->y = -v->y;
    } else {
        v->z = 0.0f;
    }
}

math_matrix4x3 *__cdecl math_BuildMatrix4x3FromPose_46F260(math_matrix4x3 *out,
                                                           const math_pose *xform,
                                                           float scale) {
    out->m[0] = (xform->axisY.y * xform->axisX.z - xform->axisY.z * xform->axisX.y) * scale;
    out->m[3] = (xform->axisY.z * xform->axisX.x - xform->axisY.x * xform->axisX.z) * scale;
    out->m[6] = (xform->axisY.x * xform->axisX.y - xform->axisY.y * xform->axisX.x) * scale;
    out->m[1] = xform->axisY.x * scale;
    out->m[4] = xform->axisY.y * scale;
    out->m[7] = xform->axisY.z * scale;
    out->m[2] = xform->axisX.x * scale;
    out->m[5] = xform->axisX.y * scale;
    out->m[8] = xform->axisX.z * scale;
    out->m[9] = xform->position.x;
    out->m[10] = xform->position.y;
    out->m[11] = xform->position.z;
    return out;
}

void __cdecl math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(math_matrix4x3 *out,
                                                         const math_pose *xform,
                                                         const math_vec3 *scaleXYZ) {
    out->m[0] = (xform->axisY.y * xform->axisX.z - xform->axisY.z * xform->axisX.y) * scaleXYZ->x;
    out->m[3] = (xform->axisY.z * xform->axisX.x - xform->axisY.x * xform->axisX.z) * scaleXYZ->x;
    out->m[6] = (xform->axisY.x * xform->axisX.y - xform->axisY.y * xform->axisX.x) * scaleXYZ->x;
    out->m[1] = xform->axisY.x * scaleXYZ->y;
    out->m[4] = xform->axisY.y * scaleXYZ->y;
    out->m[7] = xform->axisY.z * scaleXYZ->y;
    out->m[2] = xform->axisX.x * scaleXYZ->z;
    out->m[5] = xform->axisX.y * scaleXYZ->z;
    out->m[8] = xform->axisX.z * scaleXYZ->z;
    out->m[9] = xform->position.x;
    out->m[10] = xform->position.y;
    out->m[11] = xform->position.z;
}

void __cdecl math_BuildPoseFromMatrix4x3_46F44C(math_pose *out, math_matrix4x3 *src) {
    out->position.x = src->m[9];
    out->position.y = src->m[10];
    out->position.z = src->m[11];
    out->axisX.x = src->m[2];
    out->axisX.y = src->m[5];
    out->axisX.z = src->m[8];
    out->axisY.x = src->m[1];
    out->axisY.y = src->m[4];
    out->axisY.z = src->m[7];
    math_MatrixOrthonormalize_46F4C8(out);
}

void __cdecl math_DecomposeTransform_477ADC(math_matrix4x3 *matrix, math_vec3 *outPos, math_vec3 *outHpr) {
    outPos->x = matrix->m[9];
    outPos->y = matrix->m[10];
    outPos->z = matrix->m[11];

    math_vec3 colZ;                 /* forward axis (m[2], m[5], m[8]) */
    colZ.x = matrix->m[2];
    colZ.y = matrix->m[5];
    colZ.z = matrix->m[8];
    math_vec3 colX;                 /* column 0 (m[0], m[3], m[6]) */
    colX.x = matrix->m[0];
    colX.y = matrix->m[3];
    colX.z = matrix->m[6];

    math_vec3 colZxz;               /* colZ projected onto the XZ plane */
    colZxz.x = colZ.x;
    colZxz.y = 0.0f;
    colZxz.z = colZ.z;
    const long double xzLenL = math_Vec3Length_568A50(&colZxz);
    const float xzLen = (float)xzLenL;

    float angle;
    if (xzLenL >= 0.001) {
        angle = (float)(90.0 - math_Asin_568020(colZxz.z / xzLen) * MATH_RAD2DEG);
        if (colZ.x > 0.0f) {
            angle = -angle;
        }
        outHpr->x = angle;
    } else {
        /* Gimbal lock: heading is undefined, fold the rotation into roll. */
        angle = (float)(90.0 - math_Asin_568020(-colX.x) * MATH_RAD2DEG);
        if ((colX.z > 0.0f) == (colZ.y > 0.0f)) {
            angle = -angle;
        }
        outHpr->z = angle;
        outHpr->x = 0.0f;
    }

    if (xzLen >= 0.001) {
        const double pitchProj = math_Vec3Dot_568B00(&colZxz, &colZ) / xzLen;
        if (pitchProj < 1.0) {
            outHpr->y = (float)(90.0 - math_Asin_568020((float)pitchProj) * MATH_RAD2DEG);
        } else {
            outHpr->y = 0.0f;
        }
    } else {
        outHpr->y = 90.0f;
    }
    if (colZ.y < 0.0f) {
        outHpr->y = -outHpr->y;
    }

    math_vec3 perp;                 /* perpendicular to colZ within the XZ plane */
    perp.x = colZxz.z;
    perp.y = 0.0f;
    perp.z = -colZxz.x;
    const float perpLen = (float)math_Vec3Length_568A50(&perp);
    if (xzLen >= 0.001) {
        const double rollProj = math_Vec3Dot_568B00(&perp, &colX) / perpLen;
        if (rollProj < 1.0) {
            if ((float)rollProj > -1.0f) {
                outHpr->z = (float)(90.0 - math_Asin_568020((float)rollProj) * MATH_RAD2DEG);
            } else {
                outHpr->z = 180.0f;
            }
        } else {
            outHpr->z = 0.0f;
        }
        if (colX.y > 0.0f) {
            outHpr->z = -outHpr->z;
        }
    }
}

void __cdecl math_BuildRotationFromHpr_477D7B(math_matrix4x3 *out, float heading, float pitch, float roll) {
    float sinH, cosH, sinP, cosP, sinR, cosR;
    math_SinCosDeg_477E5A(heading, &sinH, &cosH);
    math_SinCosDeg_477E5A(pitch, &sinP, &cosP);
    math_SinCosDeg_477E5A(roll, &sinR, &cosR);
    const float cosHcosR = cosH * cosR;
    const float cosHsinR = cosH * sinR;
    const float sinHcosR = sinH * cosR;
    /* sinH * sinR is kept at x87 precision for m[0] and rounded to float for m[7]. */
    const double sinHsinRWide = (double)sinH * sinR;
    const float sinHsinR = (float)sinHsinRWide;
    out->m[0] = (float)(cosHcosR - sinHsinRWide * sinP);
    out->m[3] = -sinR * cosP;
    out->m[6] = cosHsinR * sinP + sinHcosR;
    out->m[2] = -sinH * cosP;
    out->m[5] = sinP;
    out->m[8] = cosH * cosP;
    out->m[1] = sinHcosR * sinP + cosHsinR;
    out->m[4] = cosR * cosP;
    out->m[7] = sinHsinR - cosHcosR * sinP;
}

void __cdecl math_BuildPureRotation_477E97(math_matrix4x3 *out, float heading, float pitch, float roll) {
    out->m[9] = 0.0f;
    out->m[10] = 0.0f;
    out->m[11] = 0.0f;
    math_BuildRotationFromHpr_477D7B(out, heading, pitch, roll);
}

void __cdecl math_BuildTransform_477ED2(math_matrix4x3 *out, math_vec3 *pos, math_vec3 *hpr) {
    out->m[9] = pos->x;
    out->m[10] = pos->y;
    out->m[11] = pos->z;
    math_BuildRotationFromHpr_477D7B(out, hpr->x, hpr->y, hpr->z);
}

void __cdecl math_LerpHpr_477F1A(math_vec3 *hprA, math_vec3 *hprB, float t, math_vec3 *outHpr) {
    outHpr->x = math_LerpAngleDeg_477F7C(hprA->x, hprB->x, t);
    outHpr->y = math_LerpAngleDeg_477F7C(hprA->y, hprB->y, t);
    outHpr->z = math_LerpAngleDeg_477F7C(hprA->z, hprB->z, t);
}
