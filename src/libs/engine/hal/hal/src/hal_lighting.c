/**
 * @file hal_lighting.c
 * @brief Light pool, light transforms, per-vertex lighting and its inputs.
 *
 * The pool holds 32 @ref hal_light_node records in a LIFO free list. Lighting
 * results are cached per normal index in @c hal_LightCache_6D3258 (1024
 * entries keyed by the low 10 bits, validity in @c hal_LightCacheBitmask_6DE258).
 *
 * Compare forms follow fcomp + test ah:
 * - test ah,40h treats NaN as equal, written (x < y || x > y) for "not equal";
 * - test ah,41h treats NaN as not greater, written !(x > y);
 * - test ah,1 treats NaN as less, written !(x >= y).
 *
 * All constants are m32. An accumulator update is one x87 expression rounded
 * to float at the store, hence the (double) operands.
 */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "hal/lighting.h"
#include "hal/types.h"
#include "internal/hal_lighting_internal.h"

#include "math/matrix.h"
#include "math/vec.h"

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

struct hal_light_node   hal_LightPool_6D2758[HAL_LIGHT_POOL_CAPACITY];
struct hal_light_node  *hal_LightFreeList_6D271C;
struct hal_light_node  *hal_LightActiveList_6D2750;
struct hal_light_node  *hal_LightSecondaryList_6DE2E0;

int                          hal_LightCacheBitmask_6DE258[32];
struct hal_light_cache_entry hal_LightCache_6D3258[HAL_LIGHT_CACHE_SLOTS];
struct math_matrix4x3        hal_LightViewMatrix_6D2720;

void                *hal_LightVertices_6D270C;
void                *hal_LightNormals_6D2708;
int                  hal_LightNormalCount_6D2714;
struct hal_material *hal_LightMaterial_6D2710;
int                  hal_LightVertexCount_6DE2DC;
uint8_t              hal_LightVerticesAreFloat_6DE2D8;
uint8_t              hal_LightNormalsAreFloat_6D2718;

/* ------------------------------------------------------------------ */
/*  hal_ComputeLighting_581510                                         */
/* ------------------------------------------------------------------ */

void __fastcall hal_ComputeLighting_581510(float                         *outColors,
                                           const uint16_t                *vtxIndices,
                                           const struct hal_vertex_color *baseColors,
                                           const uint16_t                *normalIndices,
                                           char                           flags) {
    float                        *out;
    int                           lastIdxReg;
    int                           perVertexColor;
    const uint16_t               *vtxCursorReg;
    struct hal_light_node        *light;
    int                           vertexIdxReg;
    int                           colorIdx;
    int                           alpha;
    int                           normalIdxMask;
    struct hal_material          *material;
    int                           normalIdx;
    bool                          cacheBitClear;
    int                           cacheSlotReg;
    float                        *cachedDiffuse;
    float                        *cachedSpecular;
    char                         *normalsBase;
    int                           listIdxReg;
    const struct math_vec3       *dirNormal;
    int                           dirNz;
    double                        dirDot;
    double                        dirSpec;
    const struct math_vec3       *pointNormal;
    int                           pointNy;
    int                           pointNz;
    const struct math_vec3       *pointVertex;
    int                           pointVtxIdx;
    int                           pointVy;
    int                           pointVz;
    double                        pointDot;
    double                        pointFalloff;
    double                        pointDiffuse;
    double                        spec;
    const struct math_vec3       *spotNormal;
    int                           spotNy;
    int                           spotNz;
    const struct math_vec3       *spotVertex;
    int                           spotVtxIdx;
    int                           spotVy;
    int                           spotVz;
    double                        spotDotReg;
    double                        spotFalloff;
    double                        spotDiffuse;
    int                           cacheSlotW;
    struct hal_light_cache_entry *cacheEntry;
    float                        *cacheDiffuse;
    float                        *cacheSpecular;
    int                           cacheBitW;
    double                        litR;
    double                        sumR;
    double                        sumG;
    double                        sumB;
    bool                          moreVertices;
    int                           dirNy;
    int                           pointNx;
    int                           pointVyS;
    float                         pointDist;
    int                           spotNx;
    int                           spotVyS;
    float                         spotDist;
    int                           shininessInt;
    int                           listIdx;
    float                         specularR;
    float                         specularG;
    float                         specularB;
    float                         diffuseR;
    float                         diffuseG;
    float                         diffuseB;
    float                         shininess;
    float                         spotDot;
    float                         ambientR;
    float                         ambientG;
    float                         ambientB;
    struct math_vec3              v;
    int                           vertexIdx;
    float                        *outCursor;
    int                           lastVertex;
    const uint16_t               *vtxCursor;
    int                           cacheSlot;
    struct math_vec3              normalScratch;
    int                          *cacheWord;
    struct math_vec3              vertexScratch;
    int                           perVertexColorS;
    int                           perVertexNormal;
    int                           cacheBit;
    float                         litG;
    float                         litB;

    out = outColors;
    outCursor = outColors;
    if ((flags & 0x30) != 0) {
        lastIdxReg = (uint8_t)(flags & 8 | 0x10) >> 3;
        lastVertex = lastIdxReg;
    } else {
        lastVertex = 0;
        lastIdxReg = 0;
    }
    vertexIdx = 0;
    if (lastIdxReg >= 0) {
        perVertexColor = flags & 0x10;
        vtxCursorReg = vtxIndices;
        light = 0;
        perVertexColorS = perVertexColor;
        perVertexNormal = flags & 0x20;
        vtxCursor = vtxIndices;
        for (;;) {
            vertexIdxReg = vertexIdx;
            colorIdx = perVertexColor != 0 ? vertexIdx : 0;
            out[0] = (float)baseColors[colorIdx].r;
            out[1] = (float)baseColors[colorIdx].g;
            out[2] = (float)baseColors[colorIdx].b;
            alpha = baseColors[colorIdx].a;
            normalIdxMask = -(perVertexNormal != 0);
            out[3] = (float)alpha;
            material = hal_LightMaterial_6D2710;
            normalIdx = normalIndices[vertexIdxReg & normalIdxMask];
            shininessInt = (uint8_t)hal_LightMaterial_6D2710->shininess;
            cacheSlot = normalIdx & 0x3FF;
            shininess = (float)shininessInt;
            cacheBitClear = ((1 << (normalIdx & 0x1F)) & hal_LightCacheBitmask_6DE258[cacheSlot >> 5]) == 0;
            cacheBit = 1 << (normalIdx & 0x1F);
            cacheWord = &hal_LightCacheBitmask_6DE258[cacheSlot >> 5];
            if (cacheBitClear) {
                goto LABEL_12;
            }
            cacheSlotReg = cacheSlot;
            if (hal_LightCache_6D3258[cacheSlot].normalIndex == normalIdx
                && (!(hal_LightCache_6D3258[cacheSlot].shininess < shininess
                      || hal_LightCache_6D3258[cacheSlot].shininess > shininess)
                    || !(material->specular < 0.0f || material->specular > 0.0f))) {
                ambientR = hal_LightCache_6D3258[cacheSlot].ambientR;
                ambientG = hal_LightCache_6D3258[cacheSlotReg].ambientG;
                ambientB = hal_LightCache_6D3258[cacheSlotReg].ambientB;
                cachedDiffuse = &hal_LightCache_6D3258[cacheSlotReg].diffuseR;
                cachedSpecular = &hal_LightCache_6D3258[cacheSlotReg].specularR;
                diffuseR = cachedDiffuse[0];
                diffuseG = cachedDiffuse[1];
                diffuseB = cachedDiffuse[2];
                specularR = cachedSpecular[0];
                specularG = cachedSpecular[1];
                specularB = cachedSpecular[2];
            } else {
LABEL_12:
                normalsBase = (char *)hal_LightNormals_6D2708;
                listIdxReg = 0;
                diffuseB = 0.0f;
                diffuseG = 0.0f;
                diffuseR = 0.0f;
                ambientB = 0.0f;
                ambientG = 0.0f;
                ambientR = 0.0f;
                specularB = 0.0f;
                specularG = 0.0f;
                specularR = 0.0f;
                listIdx = 0;
                do {
                    if (listIdxReg) {
                        if (listIdxReg == 1) {
                            light = hal_LightSecondaryList_6DE2E0;
                        }
                    } else {
                        light = hal_LightActiveList_6D2750;
                    }
                    if (light) {
                        do {
                            switch (light->type) {
                            case HAL_LIGHT_TYPE_AMBIENT:
                                ambientR = ambientR + light->colorR;
                                ambientG = ambientG + light->colorG;
                                ambientB = ambientB + light->colorB;
                                break;
                            case HAL_LIGHT_TYPE_DIRECTIONAL:
                                if (hal_LightNormalsAreFloat_6D2718) {
                                    dirNormal = (const struct math_vec3 *)&normalsBase[12 * normalIdx];
                                } else {
                                    dirNormal = &normalScratch;
                                    dirNy = *(int16_t *)&normalsBase[8 * normalIdx + 2];
                                    dirNz = *(int16_t *)&normalsBase[8 * normalIdx + 4];
                                    normalScratch.x = (float)((double)*(int16_t *)&normalsBase[8 * normalIdx] * 0.00390625f);
                                    normalScratch.y = (float)((double)dirNy * 0.00390625f);
                                    normalScratch.z = (float)((double)dirNz * 0.00390625f);
                                }
                                dirDot = (double)light->viewDir.z * (double)dirNormal->z
                                       + (double)light->viewDir.y * (double)dirNormal->y
                                       + (double)light->viewDir.x * (double)dirNormal->x;
                                if (dirDot > 0.0) {
                                    diffuseR = (float)(dirDot * (double)light->colorR + (double)diffuseR);
                                    diffuseG = (float)(dirDot * (double)light->colorG + (double)diffuseG);
                                    diffuseB = (float)(dirDot * (double)light->colorB + (double)diffuseB);
                                    dirSpec = dirDot / ((double)shininess - dirDot * (double)shininess + dirDot);
                                    specularR = (float)(dirSpec * (double)light->colorR + (double)specularR);
                                    specularG = (float)(dirSpec * (double)light->colorG + (double)specularG);
                                    specularB = (float)(dirSpec * (double)light->colorB + (double)specularB);
                                }
                                break;
                            case HAL_LIGHT_TYPE_POINT:
                                if (hal_LightNormalsAreFloat_6D2718) {
                                    pointNormal = (const struct math_vec3 *)&normalsBase[12 * normalIdx];
                                } else {
                                    pointNy = *(int16_t *)&normalsBase[8 * normalIdx + 2];
                                    pointNx = *(int16_t *)&normalsBase[8 * normalIdx];
                                    pointNormal = &normalScratch;
                                    pointNz = *(int16_t *)&normalsBase[8 * normalIdx + 4];
                                    normalScratch.x = (float)((double)pointNx * 0.00390625f);
                                    normalScratch.y = (float)((double)pointNy * 0.00390625f);
                                    normalScratch.z = (float)((double)pointNz * 0.00390625f);
                                }
                                if (hal_LightVerticesAreFloat_6DE2D8) {
                                    pointVertex = (const struct math_vec3 *)((char *)hal_LightVertices_6D270C + 12 * *vtxCursorReg);
                                } else {
                                    pointVtxIdx = *vtxCursorReg;
                                    pointVertex = &vertexScratch;
                                    pointVy = *((int16_t *)hal_LightVertices_6D270C + 4 * pointVtxIdx + 1);
                                    pointVz = *((int16_t *)hal_LightVertices_6D270C + 4 * pointVtxIdx + 2);
                                    vertexScratch.x = (float)((double)*((int16_t *)hal_LightVertices_6D270C + 4 * pointVtxIdx) * 0.00390625f);
                                    pointVyS = pointVy;
                                    vtxCursorReg = vtxCursor;
                                    vertexScratch.y = (float)((double)pointVyS * 0.00390625f);
                                    vertexScratch.z = (float)((double)pointVz * 0.00390625f);
                                }
                                v.x = pointVertex->x - light->viewPos.x;
                                v.y = pointVertex->y - light->viewPos.y;
                                v.z = pointVertex->z - light->viewPos.z;
                                pointDist = (float)math_Vec3Normalize_568A80(&v);
                                if ((light->attenRange < 0.0f || light->attenRange > 0.0f)
                                    && (double)pointDist >= (double)light->viewRange) {
                                    goto LABEL_53;
                                }
                                pointDot = (double)v.z * (double)pointNormal->z
                                         + (double)v.y * (double)pointNormal->y
                                         + (double)v.x * (double)pointNormal->x;
                                if (!(pointDot > 0.0)) {
                                    goto LABEL_53;
                                }
                                if (!(light->attenRange < 0.0f || light->attenRange > 0.0f)) {
                                    pointFalloff = 1.0f;
                                    pointDiffuse = pointDot;
                                } else {
                                    pointFalloff = ((double)light->viewRange - (double)pointDist) / (double)light->viewRange;
                                    pointDiffuse = pointFalloff * pointDot;
                                }
                                diffuseR = (float)(pointDiffuse * (double)light->colorR + (double)diffuseR);
                                diffuseG = (float)(pointDiffuse * (double)light->colorG + (double)diffuseG);
                                diffuseB = (float)(pointDiffuse * (double)light->colorB + (double)diffuseB);
                                spec = pointDot / ((double)shininess - pointDot * (double)shininess + pointDot) * pointFalloff;
                                goto LABEL_52;
                            case HAL_LIGHT_TYPE_SPOT:
                                if (hal_LightNormalsAreFloat_6D2718) {
                                    spotNormal = (const struct math_vec3 *)&normalsBase[12 * normalIdx];
                                } else {
                                    spotNy = *(int16_t *)&normalsBase[8 * normalIdx + 2];
                                    spotNx = *(int16_t *)&normalsBase[8 * normalIdx];
                                    spotNormal = &normalScratch;
                                    spotNz = *(int16_t *)&normalsBase[8 * normalIdx + 4];
                                    normalScratch.x = (float)((double)spotNx * 0.00390625f);
                                    normalScratch.y = (float)((double)spotNy * 0.00390625f);
                                    normalScratch.z = (float)((double)spotNz * 0.00390625f);
                                }
                                if (hal_LightVerticesAreFloat_6DE2D8) {
                                    spotVertex = (const struct math_vec3 *)((char *)hal_LightVertices_6D270C + 12 * *vtxCursorReg);
                                } else {
                                    spotVtxIdx = *vtxCursorReg;
                                    spotVertex = &vertexScratch;
                                    spotVy = *((int16_t *)hal_LightVertices_6D270C + 4 * spotVtxIdx + 1);
                                    spotVz = *((int16_t *)hal_LightVertices_6D270C + 4 * spotVtxIdx + 2);
                                    vertexScratch.x = (float)((double)*((int16_t *)hal_LightVertices_6D270C + 4 * spotVtxIdx) * 0.00390625f);
                                    spotVyS = spotVy;
                                    vtxCursorReg = vtxCursor;
                                    vertexScratch.y = (float)((double)spotVyS * 0.00390625f);
                                    vertexScratch.z = (float)((double)spotVz * 0.00390625f);
                                }
                                v.x = spotVertex->x - light->viewPos.x;
                                v.y = spotVertex->y - light->viewPos.y;
                                v.z = spotVertex->z - light->viewPos.z;
                                spotDist = (float)math_Vec3Normalize_568A80(&v);
                                /* The dot is tested unrounded; the rounded float is used afterwards. */
                                if ((!(light->attenRange < 0.0f || light->attenRange > 0.0f)
                                     || !((double)spotDist >= (double)light->viewRange))
                                    && (spotDotReg = (double)v.z * (double)spotNormal->z
                                                   + (double)v.y * (double)spotNormal->y
                                                   + (double)v.x * (double)spotNormal->x,
                                        spotDot = (float)spotDotReg,
                                        spotDotReg > 0.0)
                                    && (double)v.z * (double)light->viewDir.z
                                           + (double)v.y * (double)light->viewDir.y
                                           + (double)v.x * (double)light->viewDir.x
                                       >= (double)light->cosAngle) {
                                    if (!(light->attenRange < 0.0f || light->attenRange > 0.0f)) {
                                        spotFalloff = 1.0f;
                                        spotDiffuse = (double)spotDot;
                                    } else {
                                        spotFalloff = ((double)light->viewRange - (double)spotDist) / (double)light->viewRange;
                                        spotDiffuse = spotFalloff * (double)spotDot;
                                    }
                                    diffuseR = (float)(spotDiffuse * (double)light->colorR + (double)diffuseR);
                                    diffuseG = (float)(spotDiffuse * (double)light->colorG + (double)diffuseG);
                                    diffuseB = (float)(spotDiffuse * (double)light->colorB + (double)diffuseB);
                                    spec = spotFalloff * ((double)spotDot / ((double)shininess - (double)spotDot * (double)shininess + (double)spotDot));
LABEL_52:
                                    normalsBase = (char *)hal_LightNormals_6D2708;
                                    out = outCursor;
                                    specularR = (float)(spec * (double)light->colorR + (double)specularR);
                                    specularG = (float)(spec * (double)light->colorG + (double)specularG);
                                    specularB = (float)(spec * (double)light->colorB + (double)specularB);
                                } else {
LABEL_53:
                                    normalsBase = (char *)hal_LightNormals_6D2708;
                                    out = outCursor;
                                }
                                break;
                            default:
                                break;
                            }
                            light = light->next;
                        } while (light);
                        listIdxReg = listIdx;
                    }
                    listIdx = ++listIdxReg;
                } while (listIdxReg < 2);
                cacheSlotW = cacheSlot;
                cacheEntry = &hal_LightCache_6D3258[cacheSlotW];
                hal_LightCache_6D3258[cacheSlotW].ambientR = ambientR;
                cacheEntry->ambientG = ambientG;
                cacheEntry->ambientB = ambientB;
                cacheDiffuse = &hal_LightCache_6D3258[cacheSlotW].diffuseR;
                hal_LightCache_6D3258[cacheSlotW].diffuseR = diffuseR;
                cacheDiffuse[1] = diffuseG;
                cacheDiffuse[2] = diffuseB;
                cacheSpecular = &hal_LightCache_6D3258[cacheSlotW].specularR;
                hal_LightCache_6D3258[cacheSlotW].specularR = specularR;
                cacheSpecular[1] = specularG;
                cacheSpecular[2] = specularB;
                cacheBitW = cacheBit;
                hal_LightCache_6D3258[cacheSlotW].shininess = shininess;
                hal_LightCache_6D3258[cacheSlotW].normalIndex = (uint16_t)normalIdx;
                *cacheWord |= cacheBitW;
                material = hal_LightMaterial_6D2710;
            }
            litR = (double)ambientR * (double)material->ambient + (double)diffuseR * (double)material->diffuse;
            litG = (float)((double)ambientG * (double)material->ambient + (double)diffuseG * (double)material->diffuse);
            litB = (float)((double)ambientB * (double)material->ambient + (double)diffuseB * (double)material->diffuse);
            if (!(litR >= 1.0f)) {
                out[0] = (float)(litR * (double)out[0]);
                material = hal_LightMaterial_6D2710;
            }
            if (!(litG >= 1.0f)) {
                out[1] = litG * out[1];
                material = hal_LightMaterial_6D2710;
            }
            if (!(litB >= 1.0f)) {
                out[2] = litB * out[2];
                material = hal_LightMaterial_6D2710;
            }
            if (material->specular < 0.0f || material->specular > 0.0f) {
                sumR = (double)specularR * (double)material->specular * 255.0f + (double)out[0];
                out[0] = (float)sumR;
                if (sumR > 255.0f) {
                    out[0] = 255.0f;
                }
                sumG = (double)specularG * (double)hal_LightMaterial_6D2710->specular * 255.0f + (double)out[1];
                out[1] = (float)sumG;
                if (sumG > 255.0f) {
                    out[1] = 255.0f;
                }
                sumB = (double)specularB * (double)hal_LightMaterial_6D2710->specular * 255.0f + (double)out[2];
                out[2] = (float)sumB;
                if (sumB > 255.0f) {
                    out[2] = 255.0f;
                }
            }
            out += 4;
            ++vtxCursorReg;
            moreVertices = vertexIdx + 1 <= lastVertex;
            outCursor = out;
            ++vertexIdx;
            vtxCursor = vtxCursorReg;
            if (!moreVertices) {
                break;
            }
            perVertexColor = perVertexColorS;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_SetLightGeometry_581E50                                        */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetLightGeometry_581E50(void *vertices,
                                            int   vertexCount,
                                            char  verticesAreFloat,
                                            void *normals,
                                            int   normalCount,
                                            char  normalsAreFloat) {
    hal_LightVertices_6D270C = vertices;
    hal_LightVertexCount_6DE2DC = vertexCount;
    hal_LightVerticesAreFloat_6DE2D8 = (uint8_t)verticesAreFloat;
    hal_LightNormals_6D2708 = normals;
    hal_LightNormalCount_6D2714 = normalCount;
    hal_LightNormalsAreFloat_6D2718 = (uint8_t)normalsAreFloat;
}

/* ------------------------------------------------------------------ */
/*  hal_SetLightMatrix_581E90                                          */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetLightMatrix_581E90(const struct math_matrix4x3 *matrix) {
    memcpy(&hal_LightViewMatrix_6D2720, matrix, sizeof(hal_LightViewMatrix_6D2720));
    memset(hal_LightCacheBitmask_6DE258, 0, sizeof(hal_LightCacheBitmask_6DE258));
}

/* ------------------------------------------------------------------ */
/*  hal_SetLightMaterial_581EC0                                        */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetLightMaterial_581EC0(struct hal_material *material) {
    hal_LightMaterial_6D2710 = material;
}

/* ------------------------------------------------------------------ */
/*  hal_ResetLightPool_581ED0                                          */
/* ------------------------------------------------------------------ */

void hal_ResetLightPool_581ED0(void) {
    struct hal_light_node *node;

    node = hal_LightPool_6D2758;
    hal_LightFreeList_6D271C = hal_LightPool_6D2758;
    hal_LightPool_6D2758[0].prev = 0;
    do {
        node->next = node + 1;
        node[1].prev = node;
        ++node;
    } while (node < &hal_LightPool_6D2758[31]);
    hal_LightPool_6D2758[31].next = 0;
    hal_LightActiveList_6D2750 = 0;
    hal_LightSecondaryList_6DE2E0 = 0;
}

/* ------------------------------------------------------------------ */
/*  hal_ClearSecondaryLights_581F10                                    */
/* ------------------------------------------------------------------ */

void hal_ClearSecondaryLights_581F10(void) {
    struct hal_light_node *tail;
    struct hal_light_node *next;
    struct hal_light_node *head;

    tail = hal_LightSecondaryList_6DE2E0;
    if (hal_LightSecondaryList_6DE2E0) {
        for (next = hal_LightSecondaryList_6DE2E0->next; next; next = next->next) {
            tail = next;
        }
        tail->next = hal_LightFreeList_6D271C;
        if (hal_LightFreeList_6D271C) {
            hal_LightFreeList_6D271C->prev = tail;
        }
        head = hal_LightSecondaryList_6DE2E0;
        hal_LightSecondaryList_6DE2E0 = 0;
        hal_LightFreeList_6D271C = head;
    }
}

/* ------------------------------------------------------------------ */
/*  hal_AddLight_581F60                                                */
/* ------------------------------------------------------------------ */

struct hal_light_node *__fastcall hal_AddLight_581F60(const void *lightData,
                                                      char        lightList) {
    bool                    isSecondary;
    struct hal_light_node **list;
    struct hal_light_node  *node;
    struct hal_light_node  *next;

    isSecondary = (lightList == 0);
    list = &hal_LightActiveList_6D2750;
    if (isSecondary) {
        list = &hal_LightSecondaryList_6DE2E0;
    }
    node = hal_LightFreeList_6D271C;
    if (hal_LightFreeList_6D271C) {
        next = hal_LightFreeList_6D271C->next;
        hal_LightFreeList_6D271C = hal_LightFreeList_6D271C->next;
        if (hal_LightFreeList_6D271C) {
            next->prev = 0;
        }
        memcpy(node, lightData, sizeof(struct hal_light_node));
        isSecondary = (*list == 0);
        node->next = *list;
        if (!isSecondary) {
            (*list)->prev = node;
        }
        node->prev = 0;
        *list = node;
    }
    return node;
}

/* ------------------------------------------------------------------ */
/*  hal_TransformAllLights_581FB0                                      */
/* ------------------------------------------------------------------ */

void hal_TransformAllLights_581FB0(void) {
    struct hal_light_node *i;
    struct hal_light_node *j;

    for (i = hal_LightActiveList_6D2750; i; i = i->next) {
        hal_TransformLight_581FF0(i, &hal_LightViewMatrix_6D2720);
    }
    for (j = hal_LightSecondaryList_6DE2E0; j; j = j->next) {
        hal_TransformLight_581FF0(j, &hal_LightViewMatrix_6D2720);
    }
}

/* ------------------------------------------------------------------ */
/*  hal_TransformLight_581FF0                                          */
/* ------------------------------------------------------------------ */

void __fastcall hal_TransformLight_581FF0(struct hal_light_node *light,
                                          struct math_matrix4x3 *viewMatrix) {
    struct math_vec3 src;
    struct math_vec3 dst;

    switch (light->type) {
    case HAL_LIGHT_TYPE_DIRECTIONAL:
        math_TransformVector_5689D0(viewMatrix, &light->worldDir, &light->viewDir);
        math_Vec3Normalize_568A80(&light->viewDir);
        break;
    case HAL_LIGHT_TYPE_POINT:
        math_TransformPoint_568950(viewMatrix, &light->worldPos, &light->viewPos);
        if (light->attenRange < 0.0f || light->attenRange > 0.0f) {
            src.x = light->attenRange;
            src.z = 0.0f;
            src.y = 0.0f;
            math_TransformVector_5689D0(viewMatrix, &src, &dst);
            light->viewRange = (float)math_Vec3Length_568A50(&dst);
        }
        break;
    case HAL_LIGHT_TYPE_SPOT:
        math_TransformPoint_568950(viewMatrix, &light->worldPos, &light->viewPos);
        math_TransformVector_5689D0(viewMatrix, &light->worldDir, &light->viewDir);
        math_Vec3Normalize_568A80(&light->viewDir);
        if (light->attenRange < 0.0f || light->attenRange > 0.0f) {
            src.x = light->attenRange;
            src.z = 0.0f;
            src.y = 0.0f;
            math_TransformVector_5689D0(viewMatrix, &src, &dst);
            light->viewRange = (float)math_Vec3Length_568A50(&dst);
        }
        light->cosAngle = (float)cos((double)light->coneAngleDeg * 0.008726646192371845f);
        break;
    default:
        break;
    }
}
