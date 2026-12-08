/**
 * @file math_matrix.c
 * @brief 4x3 / 4x4 matrix operations: identity, translation, scale and
 *        rotation builders, 4x3 and 4x4-by-4x3 multiplication, 4x3 inversion,
 *        perspective projection, and 4x4 matrix-vector transform.
 */

#include <math.h>
#include <string.h>

#include "math/constants.h"
#include "math/matrix.h"

math_matrix4x3 math_IdentityMatrix_5F8468 = {
    { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f }
};

void __fastcall math_BuildProjectionMatrix_568270(math_matrix4x4 *matrix,
                                                  const float fov,
                                                  const float aspect,
                                                  const float nearClip,
                                                  const float farClip) {
    memset(matrix, 0, sizeof(*matrix));
    /* MATH_PI * MATH_RCP_360 = pi/360, i.e. fov converted to a half-FOV in radians. */
    const long double yScale = 1.0 / (tan(fov * MATH_PI * MATH_RCP_360) * nearClip);
    matrix->m[0] = (float)(yScale / aspect);
    matrix->m[5] = (float)yScale;
    const double depth = farClip - nearClip;
    matrix->m[10] = (float)(1.0 / depth);
    matrix->m[11] = (float)-(nearClip / depth);
    matrix->m[14] = (float)(1.0 / nearClip);
}

void __fastcall math_MultiplyMatrix4x3_5682E0(const math_matrix4x3 *a,
                                              const math_matrix4x3 *b,
                                              math_matrix4x3 *m) {
    const math_matrix4x3 la = *a;
    const math_matrix4x3 lb = *b;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            const double p0 = lb.m[col]     * la.m[3 * row];
            const double p1 = lb.m[6 + col] * la.m[3 * row + 2];
            m->m[3 * row + col] = (float)(p0 + p1 + lb.m[3 + col] * la.m[3 * row + 1]);
        }
        const double t0 = lb.m[9]  * la.m[3 * row];
        const double t1 = lb.m[11] * la.m[3 * row + 2];
        m->m[9 + row] = (float)(t0 + t1 + lb.m[10] * la.m[3 * row + 1] + la.m[9 + row]);
    }
}

void __fastcall math_InvertMatrix4x3_568400(math_matrix4x3 *result,
                                            const math_matrix4x3 *matrix) {
    const double cof0 = matrix->m[4] * matrix->m[8] - matrix->m[7] * matrix->m[5];
    const float cof1 = -(matrix->m[3] * matrix->m[8] - matrix->m[6] * matrix->m[5]);
    const double cof2 = matrix->m[7] * matrix->m[3] - matrix->m[6] * matrix->m[4];
    const float cof2f = (float)cof2;
    const double invDet = 1.0 / (cof2 * matrix->m[2] + cof1 * matrix->m[1] + cof0 * matrix->m[0]);
    const float invDetF = (float)invDet;
    const double inv0 = cof0 * invDet;
    result->m[0] = (float)inv0;
    const float inv3 = invDetF * cof1;
    result->m[3] = inv3;
    const float inv6 = invDetF * cof2f;
    result->m[6] = inv6;
    result->m[1] = -((matrix->m[1] * matrix->m[8] - matrix->m[7] * matrix->m[2]) * invDetF);
    result->m[4] = (matrix->m[0] * matrix->m[8] - matrix->m[6] * matrix->m[2]) * invDetF;
    result->m[7] = -((matrix->m[7] * matrix->m[0] - matrix->m[6] * matrix->m[1]) * invDetF);
    result->m[2] = (matrix->m[1] * matrix->m[5] - matrix->m[4] * matrix->m[2]) * invDetF;
    result->m[5] = -((matrix->m[0] * matrix->m[5] - matrix->m[3] * matrix->m[2]) * invDetF);
    result->m[8] = (matrix->m[4] * matrix->m[0] - matrix->m[3] * matrix->m[1]) * invDetF;
    result->m[9]  = (float)(-(inv0 * matrix->m[9]) - matrix->m[10] * result->m[1] - matrix->m[11] * result->m[2]);
    result->m[10] = -(inv3 * matrix->m[9]) - matrix->m[10] * result->m[4] - matrix->m[11] * result->m[5];
    result->m[11] = -(inv6 * matrix->m[9]) - matrix->m[10] * result->m[7] - result->m[8] * matrix->m[11];
}

void __fastcall math_SetIdentity_568550(math_matrix4x3 *m) {
    m->m[0] = 1.0f;
    m->m[1] = 0.0f;
    m->m[2] = 0.0f;
    m->m[3] = 0.0f;
    m->m[4] = 1.0f;
    m->m[5] = 0.0f;
    m->m[6] = 0.0f;
    m->m[7] = 0.0f;
    m->m[8] = 1.0f;
    m->m[9] = 0.0f;
    m->m[10] = 0.0f;
    m->m[11] = 0.0f;
}

void __fastcall math_MultiplyMatrix4x4by4x3_568390(const math_matrix4x4 *src,
                                                   const math_matrix4x3 *transform,
                                                   math_matrix4x4 *dst) {
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col) {
            const double p0 = transform->m[6 + col] * src->m[4 * row + 2];
            const double p1 = transform->m[col]     * src->m[4 * row];
            dst->m[4 * row + col] = (float)(p0 + p1 + transform->m[3 + col] * src->m[4 * row + 1]);
        }
        const double t0 = transform->m[10] * src->m[4 * row + 1];
        const double t1 = transform->m[9]  * src->m[4 * row];
        dst->m[4 * row + 3] = (float)(t0 + t1 + transform->m[11] * src->m[4 * row + 2] + src->m[4 * row + 3]);
    }
}

void __fastcall math_TranslateMatrix_568580(math_matrix4x3 *m, const float dx, const float dy, const float dz) {
    m->m[9]  = dx + m->m[9];
    m->m[10] = dy + m->m[10];
    m->m[11] = dz + m->m[11];
}

void __fastcall math_SetIdentityWithTranslation_5685B0(math_matrix4x3 *m, const float x, const float y, const float z) {
    m->m[0] = 1.0f;
    m->m[1] = 0.0f;
    m->m[2] = 0.0f;
    m->m[3] = 0.0f;
    m->m[4] = 1.0f;
    m->m[5] = 0.0f;
    m->m[6] = 0.0f;
    m->m[7] = 0.0f;
    m->m[8] = 1.0f;
    m->m[9]  = x;
    m->m[10] = y;
    m->m[11] = z;
}

void __fastcall math_ScaleMatrix_5685F0(math_matrix4x3 *m, const float sx, const float sy, const float sz) {
    math_matrix4x3 scale;
    scale.m[0] = sx;
    scale.m[1] = 0.0f;
    scale.m[2] = 0.0f;
    scale.m[3] = 0.0f;
    scale.m[4] = sy;
    scale.m[5] = 0.0f;
    scale.m[6] = 0.0f;
    scale.m[7] = 0.0f;
    scale.m[8] = sz;
    scale.m[9] = 0.0f;
    scale.m[10] = 0.0f;
    scale.m[11] = 0.0f;
    math_MultiplyMatrix4x3_5682E0(&scale, m, m);
}

void __fastcall math_SetScaleMatrix_568670(math_matrix4x3 *m, const float sx, const float sy, const float sz) {
    m->m[0] = sx;
    m->m[1] = 0.0f;
    m->m[2] = 0.0f;
    m->m[3] = 0.0f;
    m->m[4] = sy;
    m->m[5] = 0.0f;
    m->m[6] = 0.0f;
    m->m[7] = 0.0f;
    m->m[8] = sz;
    m->m[9] = 0.0f;
    m->m[10] = 0.0f;
    m->m[11] = 0.0f;
}

void __fastcall math_RotateMatrixX_5686B0(math_matrix4x3 *m, const float degrees) {
    const long double radians = degrees * MATH_DEG2RAD;
    const float sinVal = (float)sin((double)radians);
    const float cosVal = (float)cos((float)radians);
    math_matrix4x3 rot;
    rot.m[0] = 1.0f;
    rot.m[1] = 0.0f;
    rot.m[2] = 0.0f;
    rot.m[3] = 0.0f;
    rot.m[4] = cosVal;
    rot.m[5] = -sinVal;
    rot.m[6] = 0.0f;
    rot.m[7] = sinVal;
    rot.m[8] = cosVal;
    rot.m[9] = 0.0f;
    rot.m[10] = 0.0f;
    rot.m[11] = 0.0f;
    math_MultiplyMatrix4x3_5682E0(&rot, m, m);
}

void __fastcall math_SetRotationMatrixX_568740(math_matrix4x3 *m, const float degrees) {
    const long double radians = degrees * MATH_DEG2RAD;
    const float sinVal = (float)sin((double)radians);
    const float cosVal = (float)cos((float)radians);
    m->m[0] = 1.0f;
    m->m[1] = 0.0f;
    m->m[2] = 0.0f;
    m->m[3] = 0.0f;
    m->m[4] = cosVal;
    m->m[5] = -sinVal;
    m->m[6] = 0.0f;
    m->m[7] = sinVal;
    m->m[8] = cosVal;
    m->m[9] = 0.0f;
    m->m[10] = 0.0f;
    m->m[11] = 0.0f;
}

void __fastcall math_RotateMatrixY_568790(math_matrix4x3 *m, const float degrees) {
    const long double radians = degrees * MATH_DEG2RAD;
    const float sinVal = (float)sin((double)radians);
    const float cosVal = (float)cos((double)radians);
    math_matrix4x3 rot;
    rot.m[0] = cosVal;
    rot.m[1] = 0.0f;
    rot.m[2] = sinVal;
    rot.m[3] = 0.0f;
    rot.m[4] = 1.0f;
    rot.m[5] = 0.0f;
    rot.m[6] = -sinVal;
    rot.m[7] = 0.0f;
    rot.m[8] = cosVal;
    rot.m[9] = 0.0f;
    rot.m[10] = 0.0f;
    rot.m[11] = 0.0f;
    math_MultiplyMatrix4x3_5682E0(&rot, m, m);
}

void __fastcall math_SetRotationMatrixY_568820(math_matrix4x3 *m, const float degrees) {
    const long double radians = degrees * MATH_DEG2RAD;
    const float sinVal = (float)sin((double)radians);
    const float cosVal = (float)cos((double)radians);
    m->m[0] = cosVal;
    m->m[1] = 0.0f;
    m->m[2] = sinVal;
    m->m[3] = 0.0f;
    m->m[4] = 1.0f;
    m->m[5] = 0.0f;
    m->m[6] = -sinVal;
    m->m[7] = 0.0f;
    m->m[8] = cosVal;
    m->m[9] = 0.0f;
    m->m[10] = 0.0f;
    m->m[11] = 0.0f;
}

void __fastcall math_RotateMatrixZ_568870(math_matrix4x3 *m, const float degrees) {
    const long double radians = degrees * MATH_DEG2RAD;
    const float sinVal = (float)sin((double)radians);
    const float cosVal = (float)cos((float)radians);
    math_matrix4x3 rot;
    rot.m[0] = cosVal;
    rot.m[1] = -sinVal;
    rot.m[2] = 0.0f;
    rot.m[3] = sinVal;
    rot.m[4] = cosVal;
    rot.m[5] = 0.0f;
    rot.m[6] = 0.0f;
    rot.m[7] = 0.0f;
    rot.m[8] = 1.0f;
    rot.m[9] = 0.0f;
    rot.m[10] = 0.0f;
    rot.m[11] = 0.0f;
    math_MultiplyMatrix4x3_5682E0(&rot, m, m);
}

void __fastcall math_SetRotationMatrixZ_568900(math_matrix4x3 *m, const float degrees) {
    const long double radians = degrees * MATH_DEG2RAD;
    const float sinVal = (float)sin((double)radians);
    const float cosVal = (float)cos((float)radians);
    m->m[0] = cosVal;
    m->m[1] = -sinVal;
    m->m[2] = 0.0f;
    m->m[3] = sinVal;
    m->m[4] = cosVal;
    m->m[5] = 0.0f;
    m->m[6] = 0.0f;
    m->m[7] = 0.0f;
    m->m[8] = 1.0f;
    m->m[9] = 0.0f;
    m->m[10] = 0.0f;
    m->m[11] = 0.0f;
}

void __fastcall math_MultiplyMatrix4x4Vec4_569610(math_vec4 *dst,
                                                  const math_matrix4x4 *mat,
                                                  const math_vec4 *vec) {
    dst->x = mat->m[12] * vec->w + mat->m[8]  * vec->z + mat->m[4]  * vec->y + mat->m[0]  * vec->x;
    dst->y = mat->m[13] * vec->w + mat->m[1]  * vec->x + mat->m[9]  * vec->z + mat->m[5]  * vec->y;
    dst->z = mat->m[14] * vec->w + mat->m[2]  * vec->x + mat->m[10] * vec->z + mat->m[6]  * vec->y;
    dst->w = mat->m[15] * vec->w + mat->m[3]  * vec->x + mat->m[11] * vec->z + mat->m[7]  * vec->y;
}
