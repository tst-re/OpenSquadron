/**
 * @file title_splash.c
 * @brief Faithful 1:1 ports of the title module's medal-material
 *        specular-light installer and the object-part TRS transform
 *        builder used by the craft-flyby setup.
 *
 * Covers:
 *   - title_InstallMedalLight_45AF08    (medal-mesh specular light install)
 *   - title_BuildCraftTransforms_447483 (two-part HOB-node TRS builder)
 *
 * The intro-splash / copyright-screen cluster (0x45B1F2 / 0x45B612 /
 * 0x45B6F9) that also lived here was a duplicate of the live game.lib port
 * (src/libs/game/src/title_copyright.c); the game.lib copies now carry the
 * canonical title_* names and this dead copy was removed.
 *
 * Original source file: title.c (binary).
 */

#include <stdint.h>

#include "title_internal.h"
#include "internal/title_splash_internal.h"
#include "title/title_splash.h"

#include "fonts/fonts.h"
#include "layers/layers.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "hal/view.h"
#include "hal/scene.h"
#include "hal/command.h"
#include "hal/state.h"
#include "hal/surface.h"
#include "game/game.h"
#include "input/device.h"
#include "snd/snd.h"

/* _ftol: truncating double -> int (standard CRT). Local per
 * TU, matching the convention already used across title.lib's other
 * translation units (title_menu.c, title_medals.c, title_scene.c, ...). */

/* ------------------------------------------------------------------ */
/*  title_InstallMedalLight_45AF08 scratch state (binary @ 0x649710 /   */
/*  0x649408). Both are decompiler placeholder names (title_MedalNormalTags_649710 / a gap at   */
/*  0x649408 that was never given a data item) -- exclusively referenced*/
/*  by this one function anywhere in the whole binary (verified against */
/*  the master pseudocode export), so they are kept file-static rather  */
/*  than promoted to a title_-prefixed public global.                   */
/*                                                                       */
/*  title_MedalNormalTags_649710[64]: per-vertex "already transformed this call" cache   */
/*  (index = vertex id & 0x3F, value = the vertex id once cached, -1 =  */
/*  empty). title_MedalNormalCache_649408: the matching 64-entry math_vec3 normal cache --  */
/*  the 12-byte (sizeof(math_vec3)) stride over a 0x3F index mask plus  */
/*  the fact it sits directly before title_MedalNormalTags_649710 (0x649408 + 64*12 =    */
/*  0x649708, 8 B short of 0x649710 for alignment) confirms the stride/ */
/*  count (typedef-refinement rule: stride pattern -> sub-typedef array).*/
/* ------------------------------------------------------------------ */

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
static int16_t   title_MedalNormalTags_649710[64] = { 0 };
static math_vec3 title_MedalNormalCache_649408[64];

/* ------------------------------------------------------------------ */
/*  title_InstallMedalLight_45AF08 (0x45AF08)                          */
/* ------------------------------------------------------------------ */

void title_InstallMedalLight_45AF08(struct hal_object *medalLayer, math_matrix4x3 *xform,
                                    float *lightPos, float intensity)
{
    int16_t    v5, v6, v7;
    math_vec3 *dst;
    int        remainingFaces;
    int        k;
    math_vec3  src;
    int        i;
    float      v13;
    uint16_t  *v14;
    int16_t   *v15;
    uint8_t   *facePtr;
    uint16_t  *v17;
    uint16_t  *v18;
    int16_t   *v19;
    math_vec3  v;

    for (i = 0; i < 64; ++i)
        title_MedalNormalTags_649710[i] = -1;

    /* meshGroupList (+0x20) holds the face block (face list at +8, face
     * count at +12); vertexBuffer (+0x24) / normalBuffer (+0x28) hold
     * 8-byte int16 vertex / normal records. */
    facePtr        = *(uint8_t **)((uint8_t *)medalLayer->meshGroupList + 8);
    v19            = (int16_t *)medalLayer->normalBuffer;
    remainingFaces = *(int32_t *)((uint8_t *)medalLayer->meshGroupList + 12);

    for (; remainingFaces > 0; --remainingFaces) {
        /* facePtr is a BYTE cursor. The three sub-table offsets packed into
         * the face word at +4 are already scaled to bytes by their shift
         * (bits 6..11 >> 4, bits 18..23 >> 16 and bits 24..29 >> 22 each
         * leave the field pre-multiplied by 4), so the binary adds them to
         * the raw cursor: `add ecx, eax` at 0x45AF7C / 0x45AF92 / 0x45B1CE.
         * Only the v14 offset is element-scaled -- `lea edx, [ecx + eax*4]`
         * at 0x45AFA3. Typing facePtr as uint32_t* silently multiplied all
         * three byte offsets by 4 and walked the face list 4x too fast. */
        v17 = (uint16_t *)(facePtr + ((((uint32_t *)facePtr)[1] & 0xFC0u) >> 4));
        v18 = (uint16_t *)(facePtr + ((((uint32_t *)facePtr)[1] & 0xFC0000u) >> 16));
        v14 = (uint16_t *)(facePtr + 4 * (((uint32_t *)facePtr)[1] & 0x3Fu));
        if ((*(uint32_t *)facePtr & 4) != 0) {
            for (k = ((*(uint32_t *)facePtr & 8) != 0) + 2; k >= 0; --k) {
                v5 = (int16_t)*v17;
                i  = *v17++;
                dst = &title_MedalNormalCache_649408[v5 & 0x3F];
                if (title_MedalNormalTags_649710[v5 & 0x3F] != (int16_t)i) {
                    title_MedalNormalTags_649710[i & 0x3F] = (int16_t)i;
                    v19 = (int16_t *)((uint8_t *)medalLayer->normalBuffer + 8 * i);
                    src.x = *v19;
                    src.y = v19[1];
                    src.z = v19[2];
                    math_TransformVector_5689D0(xform, &src, dst);
                    math_Vec3Normalize_568A80(dst);
                }
                v15 = (int16_t *)((uint8_t *)medalLayer->vertexBuffer + 8 * (*v18++));
                src.x = *v15 / 256.0f;
                src.y = v15[1] / 256.0f;
                src.z = v15[2] / 256.0f;
                math_TransformPoint_568950(xform, &src, &v);
                v.x = v.x - *lightPos;
                v.y = v.y - lightPos[1];
                v.z = v.z - lightPos[2];
                math_Vec3Normalize_568A80(&v);
                v13 = (dst->x * v.x + dst->y * v.y + dst->z * v.z) * 2.0f;
                v.x = v.x - v13 * dst->x;
                v.y = v.y - v13 * dst->y;
                v.z = v.z - v13 * dst->z;
                v6 = (int16_t)(int32_t)((1.0 - v.x) * intensity * 4096.0);
                *v14 = (uint16_t)v6;
                v7 = (int16_t)(int32_t)((1.0 - v.z) * intensity * 4096.0);
                v14[1] = (uint16_t)v7;
                v14 += 2;
            }
        }
        facePtr = facePtr + ((((uint32_t *)facePtr)[1] & 0x3F000000u) >> 22);
    }
}

/* ------------------------------------------------------------------ */
/*  title_BuildCraftTransforms_447483 (0x447483)                       */
/* ------------------------------------------------------------------ */

void title_BuildCraftTransforms_447483(struct object_part *partA, struct object_part *partB,
                                       struct hob_node *srcNodeA, struct hob_node *srcNodeB,
                                       float zRotationDegrees)
{
    float             tx, ty, tz;
    struct hob_node  *v12;
    math_matrix4x3   *p_matrix;
    uint16_t          i;
    float             degrees;

    if (partA && partB) {
        for (i = 0; i < 2u; ++i) {
            if (i)
                p_matrix = &partB->matrix;
            else
                p_matrix = &partA->matrix;
            if (i)
                v12 = srcNodeB;
            else
                v12 = srcNodeA;
            math_SetIdentity_568550(p_matrix);
            if ((v12->flags & HOB_NODE_FLAG_TRANSLATE_E) != 0) {
                tz = -v12->translate.z;
                ty = -v12->translate.y;
                tx = -v12->translate.x;
                math_TranslateMatrix_568580(p_matrix, tx, ty, tz);
            }
            if ((v12->flags & HOB_NODE_FLAG_SCALE_E) != 0)
                math_ScaleMatrix_5685F0(p_matrix, v12->scale.x, v12->scale.y, v12->scale.z);
            if ((v12->flags & HOB_NODE_FLAG_ROTATE_QUAT_E) != 0)
                math_RotateMatrixByQuat_5690D0(p_matrix, &v12->quat);
            if (i)
                degrees = -zRotationDegrees;
            else
                degrees = zRotationDegrees;
            math_RotateMatrixZ_568870(p_matrix, degrees);
            if ((v12->flags & HOB_NODE_FLAG_DOUBLE_TRANSLATE_E) != 0
                && (v12->flags & HOB_NODE_FLAG_TRANSLATE_E) != 0) {
                tz = v12->altTranslate.z + v12->translate.z;
                ty = v12->altTranslate.y + v12->translate.y;
                tx = v12->altTranslate.x + v12->translate.x;
                math_TranslateMatrix_568580(p_matrix, tx, ty, tz);
            } else if ((v12->flags & HOB_NODE_FLAG_DOUBLE_TRANSLATE_E) == 0
                       || (v12->flags & HOB_NODE_FLAG_TRANSLATE_E) != 0) {
                if ((v12->flags & HOB_NODE_FLAG_TRANSLATE_E) != 0)
                    math_TranslateMatrix_568580(p_matrix, v12->translate.x, v12->translate.y,
                                                v12->translate.z);
            } else {
                math_TranslateMatrix_568580(p_matrix, v12->altTranslate.x, v12->altTranslate.y,
                                            v12->altTranslate.z);
            }
        }
    }
}
