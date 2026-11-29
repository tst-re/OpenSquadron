/**
 * @file math_vec.c
 * @brief 3D vector primitives: affine point/vector transforms, length,
 *        normalization, dot product, and 2D/3D cross products.
 */

#include <math.h>

#include "math/vec.h"

void __fastcall math_TransformPoint_568950(const math_matrix4x3 *m, const math_vec3 *src, math_vec3 *dst) {
    const math_vec3 s = *src;
    dst->x = s.z * m->m[2] + s.y * m->m[1] + s.x * m->m[0] + m->m[9];
    dst->y = s.z * m->m[5] + s.y * m->m[4] + s.x * m->m[3] + m->m[10];
    dst->z = s.z * m->m[8] + s.y * m->m[7] + s.x * m->m[6] + m->m[11];
}

void __fastcall math_TransformVector_5689D0(const math_matrix4x3 *m, const math_vec3 *src, math_vec3 *dst) {
    const math_vec3 s = *src;
    dst->x = s.z * m->m[2] + s.y * m->m[1] + s.x * m->m[0];
    dst->y = s.z * m->m[5] + s.y * m->m[4] + s.x * m->m[3];
    dst->z = s.z * m->m[8] + s.y * m->m[7] + s.x * m->m[6];
}

long double __fastcall math_Vec3Length_568A50(const math_vec3 *v) {
    return sqrt(v->x * v->x + v->y * v->y + v->z * v->z);
}

long double __fastcall math_Vec3Normalize_568A80(math_vec3 *v) {
    const long double length = sqrt(v->x * v->x + v->y * v->y + v->z * v->z);
    v->x = (float)(v->x / length);
    v->y = (float)(v->y / length);
    v->z = (float)(v->z / length);
    return length;
}

long double __fastcall math_Vec3NormalizeTo_568AC0(math_vec3 *dst, const math_vec3 *src) {
    const long double length = sqrt(src->x * src->x + src->y * src->y + src->z * src->z);
    dst->x = (float)(src->x / length);
    dst->y = (float)(src->y / length);
    dst->z = (float)(src->z / length);
    return length;
}

double __fastcall math_Vec3Dot_568B00(const math_vec3 *a, const math_vec3 *b) {
    return a->z * b->z + a->y * b->y + a->x * b->x;
}

void __fastcall math_Vec3Cross_568B20(math_vec3 *dst, const math_vec3 *a, const math_vec3 *b) {
    const math_vec3 av = *a;
    const math_vec3 bv = *b;
    dst->x = b->z * a->y - b->y * a->z;
    dst->y = bv.x * av.z - av.x * bv.z;
    dst->z = av.x * bv.y - bv.x * av.y;
}

double __fastcall math_Vec2Cross_568BA0(const math_vec3 *a, const math_vec3 *b) {
    return b->y * a->x - a->y * b->x;
}

void __cdecl math_Vec3Normalize_477A20(math_vec3 *v) {
    const long double length = math_Vec3Length_568A50(v);
    const float len = (float)length;
    if (length >= 0.000099999997) {
        v->x = v->x / len;
        v->y = v->y / len;
        v->z = v->z / len;
    }
}

void __cdecl math_Vec3Scale_477A6B(math_vec3 *out, float scalar, math_vec3 *vec) {
    out->x = vec->x * scalar;
    out->y = vec->y * scalar;
    out->z = vec->z * scalar;
}

void __cdecl math_Vec3ScaledAdd_477A9B(math_vec3 *out, math_vec3 *base, float scalar, math_vec3 *vec) {
    out->x = vec->x * scalar + base->x;
    out->y = vec->y * scalar + base->y;
    out->z = vec->z * scalar + base->z;
}
