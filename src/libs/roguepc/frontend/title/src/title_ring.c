/**
 * @file title_ring.c
 * @brief Faithful port of the title-screen 3D rotating-text "ring" menu
 *        (the sub-page glyph selector / name-entry wheel) -- C4 slice.
 *
 * The ring is a 29-glyph dual-winding text mesh
 * (title_text_mesh_primary). This slice ports the full 2D-adjacent logic:
 * glyph placement on the ring circle (math lib), the input / friction /
 * snap-to-letter animation, the per-frame world-transform build, the
 * scene-node aliasing chain insertion, and the per-vertex alpha fade.
 *
 * The CRT helpers helpers map to the standard C library (ftol = truncating
 * cast, sin/cos/fabs/fmod = <math.h>, memcpy = libc). The only genuinely
 * stubbed sub-part is the layered-overlay 3D model-part lookup in
 * title_RenderLayeredOverlay_455693, which pulls object_FindPartByName
 * from the not-yet-ported object lib (the wobble-matrix build + HAL pass
 * sequencing are ported faithfully).
 *
 * Original source file: title.c (binary).
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/misc.h"
#include "hal/view.h"
#include "hal/command.h"     /* hal_BuildViewportCommands_56D110 */
#include "game/game.h"       /* title_ScreenElapsed_64A978 */
#include "input/menu.h"      /* input_GetMenuButtons_43E4D2 */
#include "snd/snd.h"
#include "gsys/memory.h"     /* gsys_Malloc_5846F0 */

/* ================================================================== */
/*  Ring primary-mesh allocation + glyph placement                     */
/* ================================================================== */

/** @brief Place one glyph quad on the 3D rotating-text ring. */
void title_PlaceRingGlyph_454D04(struct title_text_mesh_primary *tl, uint8_t glyphIdx, float scale)
{
    int frontFlags;
    float v4;
    float sx;
    int idx;
    int i;
    int j;
    float charWidth;
    struct math_vec3 dir;
    struct math_vec3 up;
    struct math_vec3 tangent;
    float cx;
    float cz;
    float angle;

    angle = glyphIdx * 6.2831855f / 29.0f - 0.10833079f;
    charWidth = fonts_GetCharWidth_4360DC(5u, title_RingChars_5F2D00[glyphIdx]);
    cx = (float)(cos(angle) * 2.0);
    cz = (float)(sin(angle) * 2.0);
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    dir.x = cx;
    dir.y = 0.0f;
    dir.z = cz;
    math_Vec3Normalize_568A80((math_vec3 *)&dir);
    math_Vec3Cross_568B20((math_vec3 *)&tangent, (math_vec3 *)&dir, (math_vec3 *)&up);
    tangent.x = charWidth / 80.0f * tangent.x;
    tangent.y = charWidth / 80.0f * tangent.y;
    tangent.z = charWidth / 80.0f * tangent.z;
    idx = 4 * glyphIdx;
    for (i = 0; i < 2; ++i) {
        for (j = 0; j < 2; ++j) {
            if (j)
                sx = 1.0f;
            else
                sx = -1.0f;
            tl->vertexPositions[idx].x = sx * tangent.x * scale + cx;
            tl->vertexPositions[idx].y = (i + -0.5f) * 0.5f * scale;
            if (j)
                v4 = 1.0f;
            else
                v4 = -1.0f;
            tl->vertexPositions[idx++].z = v4 * tangent.z * scale + cz;
        }
    }
    tl->glyphNormals[glyphIdx].x = -cx;
    tl->glyphNormals[glyphIdx].y = 0.0f;
    tl->glyphNormals[glyphIdx].z = -cz;
    math_Vec3Normalize_568A80((math_vec3 *)&tl->glyphNormals[glyphIdx]);
    frontFlags = (int)tl->frontObject.flags;
    frontFlags = (frontFlags & ~0xFF) | ((frontFlags | 0x40) & 0xFF);
    tl->frontObject.flags = (unsigned int)frontFlags;
}

/** @brief Set the rotating-text ring's animation parameters. */
void title_SetRingAnim_454F5B(struct title_text_mesh_primary *tl, float scale, float tz)
{
    tl->ringAngle = 86.899696f;
    tl->angVelocity = 0.0f;
    tl->scale = scale;
    tl->tz = tz;
}

/** @brief Allocate the primary 3D-text ring/logo mesh.
 *  Original: title.c */
struct title_text_mesh_primary *title_AllocPrimaryMesh_454944(void)
{
    uint16_t mat_id;
    struct title_glyph_quad_primary *v2;
    int i;
    struct title_text_mesh_primary *tl;
    struct title_glyph_quad_primary *v5;

    tl = gsys_Malloc_5846F0(0x14D4u, 0);
    if (!tl)
        /* assert(tl != NULL) -- TL_5F4278 / TITLE_C_5F4248 : 4541. */
        return tl;
    memset(tl, 0, 0x14D4u);
    math_SetIdentity_568550(&tl->frontNode.localTransform);
    math_SetIdentity_568550(&tl->backNode.localTransform);
    tl->frontNode.renderList = &tl->frontObject;
    tl->backNode.renderList = &tl->backObject;
    tl->frontObject.meshGroupList = tl->_unk_120;
    tl->frontObject.vertexBuffer = tl->vertexPositions;
    tl->frontObject.vertexCount = 116;
    tl->frontObject.normalBuffer = tl->glyphNormals;
    tl->frontObject.normalCount = 29;
    tl->frontObject.flags = 113639435u;
    tl->backObject.meshGroupList = tl->_unk_130;
    tl->backObject.vertexBuffer = tl->vertexPositions;
    tl->backObject.vertexCount = 116;
    tl->backObject.normalBuffer = tl->glyphNormals;
    tl->backObject.normalCount = 29;
    tl->backObject.flags = 114688011u;
    tl->frontEntriesMirror = tl->entriesFront;
    tl->frontCountMirror = 29;
    tl->backEntriesMirror = tl->entriesBack;
    tl->backCountMirror = 29;
    for (i = 0; i < 29; ++i) {
        v2 = &tl->entriesFront[i];
        v5 = &tl->entriesBack[i];
        v2->materialId = 94;
        v2->packedFlags = 235705157;
        v2->packedAttr = 0;
        v5->materialId = 94;
        v5->packedFlags = 235705157;
        v5->packedAttr = 0;
        mat_id = fonts_GetAlphaMatId_435FE9(5u, title_RingChars_5F2D00[i]);
        if (mat_id == 0xFFFF) {
            /* assert(mat_id != HAL_MATERR) -- MAT_ID_NEQ_HAL_MATERR_5F42AC : 4583. */
        }
        tl->entriesFront[i].packedAttr = (unsigned int)mat_id << 16;
        tl->entriesBack[i].packedAttr = (unsigned int)mat_id << 16;
        tl->entriesFront[i].vertIndex[0] = (int16_t)(4 * i);
        tl->entriesFront[i].vertIndex[1] = (int16_t)(4 * i + 2);
        tl->entriesFront[i].vertIndex[2] = (int16_t)(4 * i + 3);
        tl->entriesFront[i].vertIndex[3] = (int16_t)(4 * i + 1);
        tl->entriesBack[i].vertIndex[0] = (int16_t)(4 * i);
        tl->entriesBack[i].vertIndex[1] = (int16_t)(4 * i + 1);
        tl->entriesBack[i].vertIndex[2] = (int16_t)(4 * i + 3);
        tl->entriesBack[i].vertIndex[3] = (int16_t)(4 * i + 2);
        tl->entriesBack[i].glyphIndex = (int16_t)i;
        tl->entriesFront[i].glyphIndex = (int16_t)i;
        tl->entriesFront[i].uv[3][0] = 4096;
        tl->entriesFront[i].uv[2][1] = 4096;
        tl->entriesFront[i].uv[2][0] = 4096;
        tl->entriesFront[i].uv[1][1] = 4096;
        tl->entriesBack[i].uv[1][0] = 4096;
        tl->entriesBack[i].uv[2][1] = 4096;
        tl->entriesBack[i].uv[2][0] = 4096;
        tl->entriesBack[i].uv[3][1] = 4096;
        tl->entriesFront[i].colors[3] = title_FrontColor0_5F29CC;
        tl->entriesFront[i].colors[0] = title_FrontColor0_5F29CC;
        tl->entriesFront[i].colors[2] = title_FrontColor1_5F29D0;
        tl->entriesFront[i].colors[1] = title_FrontColor1_5F29D0;
        tl->entriesBack[i].colors[3] = title_Color_5F29B8;
        tl->entriesBack[i].colors[2] = title_Color_5F29B8;
        tl->entriesBack[i].colors[1] = title_Color_5F29B8;
        tl->entriesBack[i].colors[0] = title_Color_5F29B8;
        title_PlaceRingGlyph_454D04(tl, (uint8_t)i, 1.0f);
    }
    title_SetRingAnim_454F5B(tl, 0.64999998f, -14.0f);
    return tl;
}

/* ================================================================== */
/*  Per-frame ring driver + per-vertex alpha fade                      */
/* ================================================================== */

/** @brief Fade the rotating-text ring's per-vertex alpha. */
void title_SetRingAlpha_455909(struct title_text_mesh_primary *tl, float alpha)
{
    uint8_t v2;
    struct title_glyph_quad_primary *v3;
    int i;
    struct title_glyph_quad_primary *v5;

    if (alpha < 1.0f) {
        for (i = 0; i < 29; ++i) {
            v5 = &tl->entriesFront[i];
            v5->colors[3].a = (uint8_t)(int)(alpha * 255.0f);
            v5->colors[2].a = v5->colors[3].a;
            v5->colors[1].a = v5->colors[2].a;
            v5->colors[0].a = v5->colors[1].a;
            v2 = (uint8_t)(int)(alpha * 255.0f);
            v3 = &tl->entriesBack[i];
            v3->colors[3].a = v2;
            v3->colors[2].a = v3->colors[3].a;
            v3->colors[1].a = v3->colors[2].a;
            v3->colors[0].a = v3->colors[1].a;
        }
        tl->frontObject.flags |= 0x20u;
        tl->backObject.flags |= 0x20u;
    }
}

/** @brief Per-frame driver for the 3D rotating-text ring. */
uint8_t title_StepRing_454F92(struct hal_scene_view *view, struct title_text_mesh_primary *tl,
                              char controllerIndex, float alpha, float deltaTime,
                              char inputEnabled, int16_t pageFamily, char pulseEnabled)
{
    double v8;
    int frontFlags;
    double v10;
    uint8_t v11;
    float X_4;
    float X_4a;
    float v15;
    double v16;
    float v17;
    double ringAngle;
    double angVelocity;
    double X;
    float v21;
    uint8_t j;
    float v23;

    if (inputEnabled && (input_GetMenuButtons_43E4D2((uint8_t)controllerIndex) & 0x400100) != 0) {
        tl->angVelocity = tl->angVelocity + 7.5f;
        if (tl->angVelocity > 150.0f)
            tl->angVelocity = 150.0f;
    } else if (inputEnabled && (input_GetMenuButtons_43E4D2((uint8_t)controllerIndex) & 0x800200) != 0) {
        tl->angVelocity = tl->angVelocity - 7.5f;
        if (tl->angVelocity < -150.0f)
            tl->angVelocity = -150.0f;
    } else if (tl->angVelocity != 0.0f) {
        if (tl->angVelocity >= 0.0f) {
            if (tl->angVelocity > 0.0f) {
                angVelocity = tl->angVelocity;
                tl->angVelocity = (float)(angVelocity - fabs(angVelocity) * 5.0 / 25.0);
                if (tl->angVelocity < 20.0f)
                    tl->angVelocity = 20.0f;
            }
        } else {
            X = tl->angVelocity;
            tl->angVelocity = (float)(fabs(X) * 5.0 / 25.0 + X);
            if (tl->angVelocity > -20.0f)
                tl->angVelocity = -20.0f;
        }
        ringAngle = tl->ringAngle;
        v23 = (float)(ringAngle - fmod(ringAngle, 12.41379356384277) + 10.0);
        if (fabs(tl->angVelocity) < 25.0) {
            v8 = tl->ringAngle >= v23 ? tl->ringAngle - v23 : v23 - tl->ringAngle;
            v17 = (float)v8;
            if (v17 < 0.5f) {
                tl->ringAngle = v23;
                tl->angVelocity = 0.0f;
            }
        }
    }
    tl->ringAngle = deltaTime * tl->angVelocity + tl->ringAngle;
    if (tl->ringAngle < 0.0f)
        tl->ringAngle = tl->ringAngle + 360.0f;
    if (tl->ringAngle >= 360.0f)
        tl->ringAngle = tl->ringAngle - 360.0f;
    if (alpha <= 0.050000001f) {
        tl->selectedGlyph = (uint8_t)-1;
        tl->highlightPhase = 0.0f;
    } else {
        v21 = title_ScreenElapsed_64A978 / 30.0f * 3.2f;
        math_SetScaleMatrix_568670(&tl->frontNode.localTransform, 0.34f, 0.34f, 0.34f);
        X_4 = (1.0f - alpha) * 69.690002f + tl->ringAngle;
        math_RotateMatrixY_568790(&tl->frontNode.localTransform, X_4);
        math_RotateMatrixX_5686B0(&tl->frontNode.localTransform, tl->tz);
        X_4a = 2.4142101f - (1.0f - alpha) * 0.81720001f;
        math_TranslateMatrix_568580(&tl->frontNode.localTransform, 0.0f, tl->scale, X_4a);
        memcpy(&tl->backNode.localTransform, &tl->frontNode.localTransform, 0x30u);
        tl->frontObject.flags &= 0xFFFFFF9F;
        tl->backObject.flags &= 0xFFFFFF9F;
        view->lightList = &title_RingLight_5F2D08;
        title_RingLight_5F2D08.worldPos.x = 0.0f;
        title_RingLight_5F2D08.worldPos.y = tl->scale;
        title_RingLight_5F2D08.worldPos.z = 0.41421008f;
        title_RingLight_5F2D08.colorR =
            (float)(sin(v21) * 0.3499999940395355 + 1.100000023841858);
        title_RingLight_5F2D08.colorG =
            (float)(sin(v21) * 0.300000011920929 + 1.100000023841858);
        title_RingLight_5F2D08.colorB =
            (float)(sin(v21) * 0.25 + 1.100000023841858);
        title_RingLight_5F2D08.attenRange =
            (float)(sin(title_ScreenElapsed_64A978 / 30.0f * 7.1999998f) * 7.5 + 20.0);
        frontFlags = (int)tl->frontObject.flags;
        frontFlags = (frontFlags & ~0xFF) | ((frontFlags | 0x20) & 0xFF);
        tl->frontObject.flags = (unsigned int)frontFlags;
        title_SetRingAlpha_455909(tl, alpha);
        /* Push the back node, then (after the optional overlay pass) the
         * front node on the head of view->sceneRoot; the old head's back
         * link is set to the pushed node itself. */
        tl->backNode.nextSibling = view->sceneRoot;
        if (tl->backNode.nextSibling)
            tl->backNode.nextSibling->prev_scene_node = (struct hal_scene_node **)&tl->backNode;
        tl->backNode.prev_scene_node = NULL;
        view->sceneRoot = &tl->backNode;
        if (pageFamily == 13 || pageFamily == 14)
            title_RenderLayeredOverlay_455693(view, alpha);
        tl->frontNode.nextSibling = view->sceneRoot;
        if (tl->frontNode.nextSibling)
            tl->frontNode.nextSibling->prev_scene_node = (struct hal_scene_node **)&tl->frontNode;
        tl->frontNode.prev_scene_node = NULL;
        view->sceneRoot = &tl->frontNode;
    }
    v10 = fmod(tl->ringAngle + 270.0f + 0.040277779, 360.0);
    v11 = (uint8_t)(int)(v10 / 360.0 * 29.0 + 0.75);
    j = v11;
    if (v11 >= 0x1Du)
        j = v11 - 29;
    if (j >= 0x1Du) {
        /* assert(j < TITLE_NUM_LETTERS) -- J_LT_TITLE_NUM_LETTERS_5F42F4 : 4766. */
    }
    if (j != tl->selectedGlyph) {
        if (tl->selectedGlyph != 255) {
            title_PlaceRingGlyph_454D04(tl, tl->selectedGlyph, 1.0f);
            snd_KeyOnPageLocked_58EE59(122, 110, 0x40u);
        }
        tl->selectedGlyph = j;
        tl->highlightPhase = 0.0f;
    }
    if (pulseEnabled)
        v16 = (sin(tl->highlightPhase * 6.1999998f) * 0.2000000029802322 + 0.1000000014901161)
                  * alpha + 1.0;
    else
        v16 = 1.0;
    v15 = (float)v16;
    title_PlaceRingGlyph_454D04(tl, j, v15);
    tl->highlightPhase = tl->highlightPhase + deltaTime;
    return j;
}

/* ================================================================== */
/*  Layered-overlay 3D sub-render                                      */
/* ================================================================== */

/** @brief Render a 4-sub-node overlay model with a sin-wobble transform.
 *  Original: title.c */
void title_RenderLayeredOverlay_455693(struct hal_scene_view *view, float alpha)
{
    float X;
    float X_4;
    float v4;
    float v5;
    char Buffer[12];
    uint8_t i;
    struct hal_scene_node *tn;
    struct math_matrix4x3 m;

    hal_BuildViewportCommands_56D110(view);
    hal_FlushPass_56E330();
    view->sceneRoot = NULL;
    if (alpha > 0.050000001f) {
        X_4 = alpha * 0.12f;
        X = alpha * 0.11f;
        math_SetScaleMatrix_568670(&m, X_4, X, X_4);
        v5 = (float)(sin((double)title_ScreenElapsed_64A978 / 45.0) * 2.0 + 2.5);
        math_RotateMatrixX_5686B0(&m, v5);
        v4 = (float)(sin((double)title_ScreenElapsed_64A978 / 35.0) * 4.5);
        math_RotateMatrixY_568790(&m, v4);
        math_TranslateMatrix_568580(&m, 0.0f, 0.1f, 2.4142101f);
        for (i = 0; i < 2u; ++i) {
            sprintf(Buffer, "layer_%d", 1 - i);
            tn = (struct hal_scene_node *)object_FindPartByName_471C50(title_OverlayModel_64A96C, Buffer, NULL);
            /* assert(tn != NULL) -- title.c:3148. */
            memcpy(&tn->localTransform, &m, sizeof(m));
            tn->nextSibling = view->sceneRoot;
            if (tn->nextSibling)
                tn->nextSibling->prev_scene_node = (struct hal_scene_node **)tn;
            tn->prev_scene_node = NULL;
            view->sceneRoot = tn;
        }
        hal_BuildViewportCommands_56D110(view);
        hal_FlushPass_56E330();
        view->sceneRoot = NULL;
        for (i = 0; i < 2u; ++i) {
            sprintf(Buffer, "layer_%d", 3 - i);
            tn = (struct hal_scene_node *)object_FindPartByName_471C50(title_OverlayModel_64A96C, Buffer, NULL);
            /* assert(tn != NULL) -- title.c:3160. */
            memcpy(&tn->localTransform, &m, sizeof(m));
            tn->nextSibling = view->sceneRoot;
            if (tn->nextSibling)
                tn->nextSibling->prev_scene_node = (struct hal_scene_node **)tn;
            tn->prev_scene_node = NULL;
            view->sceneRoot = tn;
        }
    }
}
