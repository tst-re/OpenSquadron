/**
 * @file math_quat.c
 * @brief Quaternion algebra (Hamilton convention): construction from axis +
 *        angle, Hamilton product, vector rotation, slerp, and conversion to a
 *        4x3 rotation matrix. Half-angle factor 0.0087266462 (~pi/360, kept as
 *        this exact literal).
 */

#include <math.h>

#include "math/matrix.h"
#include "math/quat.h"
#include "math/vec.h"

void __fastcall math_QuatFromAxisIndex_568BB0(math_quat *q, const uint8_t axisIndex, const float degrees) {
    const long double halfAngle = degrees * 0.0087266462;   /* ~pi/360 as a double literal; keep it exact, not MATH_PI / 360 */
    q->z = 0.0f;
    q->y = 0.0f;
    q->x = 0.0f;
    switch (axisIndex) {
        case 0: q->x =  1.0f; break;
        case 1: q->y =  1.0f; break;
        case 2: q->z =  1.0f; break;
        case 3: q->x = -1.0f; break;
        case 4: q->y = -1.0f; break;
        case 5: q->z = -1.0f; break;
        default:              break;
    }
    q->w = (float)cos((double)halfAngle);
    const long double sinHalf = sin((double)halfAngle);
    q->x = (float)(sinHalf * (double)q->x);
    q->y = (float)(sinHalf * (double)q->y);
    q->z = (float)(sinHalf * (double)q->z);
}

void __fastcall math_QuatFromAxisAngle_568C50(math_quat *q, const math_vec3 *axis, const float degrees) {
    const float halfAngle = (float)(degrees * 0.0087266462);   /* ~pi/360 as a double literal; keep it exact, not MATH_PI / 360 */
    const float axisLen = (float)math_Vec3Length_568A50(axis);
    if (halfAngle == 0.0f || axisLen == 0.0f) {
        q->w = 1.0f;
        q->z = 0.0f;
        q->y = 0.0f;
        q->x = 0.0f;
    } else {
        q->w = (float)cos(halfAngle);
        const double sinOverLen = sin(halfAngle) / (double)axisLen;
        q->x = (float)(sinOverLen * (double)axis->x);
        q->y = (float)(sinOverLen * (double)axis->y);
        q->z = (float)(sinOverLen * (double)axis->z);
    }
}

void __fastcall math_QuatFromUnitAxisAngle_568CE0(math_quat *q, const math_vec3 *axis, const float degrees) {
    const long double halfAngle = degrees * 0.0087266462;   /* ~pi/360 as a double literal; keep it exact, not MATH_PI / 360 */
    q->w = (float)cos((double)halfAngle);
    const long double sinHalf = sin((double)halfAngle);
    q->x = (float)(sinHalf * (double)axis->x);
    q->y = (float)(sinHalf * (double)axis->y);
    q->z = (float)(sinHalf * (double)axis->z);
}

void __fastcall math_QuatMultiply_568D10(const math_quat *a, const math_quat *b, math_quat *dst) {
    const float scalarProduct = a->w * b->w;
    math_vec3 cross;
    dst->w = (float)(scalarProduct - math_Vec3Dot_568B00((const math_vec3 *)&a->x, (const math_vec3 *)&b->x));
    math_Vec3Cross_568B20(&cross, (const math_vec3 *)&a->x, (const math_vec3 *)&b->x);
    dst->x = a->w * b->x + a->x * b->w + cross.x;
    dst->y = b->y * a->w + a->y * b->w + cross.y;
    dst->z = b->z * a->w + a->z * b->w + cross.z;
}

math_vec3 *__fastcall math_QuatRotateVector_568D90(const math_quat *q, const math_vec3 *src, math_vec3 *dst) {
    const double t0 = -((double)q->y * (double)src->y + (double)src->z * (double)q->z + (double)q->x * (double)src->x);
    const double t1 = (double)q->w * (double)src->x + (double)q->y * (double)src->z - (double)q->z * (double)src->y;
    const double t2 = (double)q->w * (double)src->y + (double)src->x * (double)q->z - (double)q->x * (double)src->z;
    const double t3 = (double)q->w * (double)src->z + (double)q->x * (double)src->y - (double)q->y * (double)src->x;
    dst->x = (float)(t1 * (double)q->w - t0 * (double)q->x + t3 * (double)q->y - t2 * (double)q->z);
    dst->y = (float)(t2 * (double)q->w - t0 * (double)q->y + t1 * (double)q->z - t3 * (double)q->x);
    dst->z = (float)(t3 * (double)q->w - t0 * (double)q->z + t2 * (double)q->x - t1 * (double)q->y);
    return dst;
}

void __fastcall math_QuatToMatrix_568E40(const math_quat *q, math_matrix4x3 *m) {
    const double s = 2.0 / ((double)q->w * (double)q->w + (double)q->x * (double)q->x
                            + (double)q->y * (double)q->y + (double)q->z * (double)q->z);
    const float sx = (float)(s * (double)q->x);
    const float sy = (float)(s * (double)q->y);
    const double sz = s * (double)q->z;
    const float wx = sx * q->w;
    const float wy = sy * q->w;
    const float wz = (float)(sz * (double)q->w);
    const float xx = sx * q->x;
    const float xy = sy * q->x;
    const float xz = (float)(sz * (double)q->x);
    const float yy = sy * q->y;
    const float yz = (float)(sz * (double)q->y);
    const double zz = sz * (double)q->z;
    m->m[0] = (float)(1.0 - (zz + yy));
    m->m[3] = xy + wz;
    m->m[6] = xz - wy;
    m->m[1] = xy - wz;
    m->m[4] = (float)(1.0 - (zz + xx));
    m->m[7] = yz + wx;
    m->m[2] = xz + wy;
    m->m[5] = yz - wx;
    m->m[11] = 0.0f;
    m->m[10] = 0.0f;
    m->m[9]  = 0.0f;
    m->m[8]  = (float)(1.0 - (yy + xx));
}

void __fastcall math_QuatSlerp_568F60(const math_quat *a, const math_quat *b, const float t, math_quat *dst) {
    double wA;
    long double wB;

    const double dot = (double)a->y * (double)b->y + (double)a->x * (double)b->x
                     + (double)b->z * (double)a->z + (double)a->w * (double)b->w;
    if (dot + 1.0 <= 0.00001) {
        dst->x = -a->y;
        dst->y =  a->x;
        dst->z = -a->w;
        dst->w =  a->z;
        const long double sA = sin((1.0 - (double)t) * 1.570796327);
        const long double sB = sin((double)t * 1.570796327);
        dst->x = (float)((double)a->x * (double)sA + (double)dst->x * (double)sB);
        dst->y = (float)((double)a->y * (double)sA + (double)dst->y * (double)sB);
        dst->z = (float)((double)dst->z * (double)sB + (double)a->z * (double)sA);
    } else {
        if (1.0 - dot <= 0.00001) {
            wA = 1.0 - (double)t;
            wB = (long double)t;
        } else {
            const long double omega = acos(dot);
            const long double sinOmega = sqrt(1.0 - dot * dot);
            wA = sin((1.0 - (double)t) * (double)omega / (double)sinOmega);
            wB = sin((double)t * (double)omega / (double)sinOmega);
        }
        dst->x = (float)((double)a->x * wA + (double)b->x * (double)wB);
        dst->y = (float)((double)a->y * wA + (double)b->y * (double)wB);
        dst->z = (float)((double)b->z * (double)wB + (double)a->z * wA);
        dst->w = (float)((double)a->w * wA + (double)b->w * (double)wB);
    }
}

void __fastcall math_RotateMatrixByQuat_5690D0(math_matrix4x3 *m, const math_quat *q) {
    math_matrix4x3 qMat;
    math_QuatToMatrix_568E40(q, &qMat);
    math_MultiplyMatrix4x3_5682E0(&qMat, m, m);
}
