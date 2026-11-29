/**
 * @file view_frustum.c
 * @brief Camera-frustum visibility test for the @c view module.
 *
 * Ports view_IsVisibleInFrustum_569100 (view.c), the shared point/sphere
 * frustum cull used by the whole mission-object render path
 * (object_QueueIfVisible / object_IsVisible / object_QueuePartIfVisible),
 * by particles / explosions / weapons / sound boxes / SFX billboards, and
 * by the frontend hangar diorama (selectCraft) and cutscene playback.
 *
 * The decompiler pseudocode for this function is incomplete: the sphere
 * branch collapses a nine-region sphere-vs-rectangle overlap test into
 * `!v13 && !v14` returns with several condition-code temporaries flagged
 * "possibly undefined". This port is transcribed from the x87
 * disassembly at 0x569100 instead, which recovers the full region logic;
 * every region was checked against the instruction stream (0x569277 ..
 * 0x56947B).
 *
 * Original source: view.c (RoguePC engine).
 */

#include <math.h>

#include "internal/view_internal.h"

/**
 * @brief Unit diagonal axis (1/sqrt(3) on each component, 0x63AF60,
 *        .rdata const).
 *
 * Transformed by the camera rotation to obtain a conservative scale for
 * the bounding-sphere radius under an arbitrary (possibly non-uniform)
 * view transform.
 */
static const math_vec3 view_refAxis_63AF60 = {
    0.5773502588272095f, 0.5773502588272095f, 0.5773502588272095f
};

/*
 * cot(fov / 2) cache. camera->fov is in degrees; the value is recomputed when
 * the fov differs from the one it was computed for. Only
 * view_IsVisibleInFrustum_569100 touches these two globals.
 *
 * Both sit at 0x6D01D0 / 0x6D01D4, past the loaded bytes of .data, so the
 * loader zero-fills them: the initial value is 0.0 (the 0xFFFFFFFF the decompiler
 * export shows there is an export artefact, not a NaN sentinel).
 */
float view_cachedFov_6D01D0       = 0.0f;
float view_cachedCotHalfFov_6D01D4 = 0.0f;

bool __fastcall view_IsVisibleInFrustum_569100(
        struct hal_scene_view *camera,
        math_matrix4x3 *viewMatrix,
        math_vec3 *point,
        float radius,
        float *outDepth)
{
    math_matrix4x3 *mat;
    math_vec3       viewPos;
    math_vec3       scaledAxis;
    double          cotHalfFov;
    double          projScale;
    double          aspectScale;
    float           projX;
    float           projY;
    float           screenX;
    float           screenY;
    float           viewRadius;
    double          projRadius;
    double          gapMaxX;
    float           gapMinX;
    float           gapMinY;
    float           gapMaxY;

    mat = viewMatrix;
    if ( !viewMatrix )
        mat = &camera->matrix;
    math_TransformPoint_568950(mat, point, &viewPos);
    if ( outDepth )
        *outDepth = viewPos.z;

    if ( radius == 0.0 )
    {
        /* Point test: project and clip against the [-1, 1] screen box. */
        if ( viewPos.z > 0.0 && viewPos.z < (double)camera->farClip )
        {
            if ( camera->fov == view_cachedFov_6D01D0 )
            {
                cotHalfFov = view_cachedCotHalfFov_6D01D4;
            }
            else
            {
                view_cachedFov_6D01D0 = camera->fov;
                cotHalfFov = cos(camera->fov * 0.0087266462) / sin(camera->fov * 0.0087266462);
                view_cachedCotHalfFov_6D01D4 = (float)cotHalfFov;
            }
            projScale = cotHalfFov / viewPos.z;
            aspectScale = (double)camera->viewportWidth
                        / (double)camera->viewportHeight
                        * ((double)hal_DisplayState_7907E0.totalHeight
                         / (double)hal_DisplayState_7907E0.width)
                        * hal_DisplayState_7907E0.aspectRatio;
            screenX = (float)(viewPos.x * projScale / aspectScale);
            screenY = (float)(viewPos.y * projScale);
            if ( screenX > -1.0 && screenX < 1.0
              && screenY > -1.0 && screenY < 1.0 )
                return true;
        }
        return false;
    }

    /* Sphere test. Scale the radius into view space, then test the
     * projected disc against the [-aspectScale, aspectScale] x [-1, 1]
     * screen rectangle. */
    math_TransformVector_5689D0(mat, &view_refAxis_63AF60, &scaledAxis);
    viewRadius = (float)(sqrt(scaledAxis.z * scaledAxis.z
                            + scaledAxis.y * scaledAxis.y
                            + scaledAxis.x * scaledAxis.x) * radius);
    if ( !(viewPos.z + viewRadius > 0.0) )
        return false;
    if ( viewPos.z < (double)camera->nearClip )
        viewPos.z = camera->nearClip;
    if ( !(viewPos.z - viewRadius < camera->farClip) )
        return false;

    if ( camera->fov == view_cachedFov_6D01D0 )
    {
        cotHalfFov = view_cachedCotHalfFov_6D01D4;
    }
    else
    {
        view_cachedFov_6D01D0 = camera->fov;
        cotHalfFov = cos(camera->fov * 0.0087266462) / sin(camera->fov * 0.0087266462);
        view_cachedCotHalfFov_6D01D4 = (float)cotHalfFov;
    }
    projScale  = cotHalfFov / viewPos.z;
    projX      = (float)(viewPos.x * projScale);
    projY      = (float)(viewPos.y * projScale);
    projRadius = projScale * viewRadius;
    aspectScale = (double)camera->viewportWidth
                / (double)camera->viewportHeight
                * ((double)hal_DisplayState_7907E0.totalHeight
                 / (double)hal_DisplayState_7907E0.width)
                * hal_DisplayState_7907E0.aspectRatio;

    /* Signed gaps from the projected centre to each screen edge. gapMin*
     * is positive when the centre lies beyond the min edge (-aspectScale
     * or -1), gapMax* is negative when it lies beyond the max edge
     * (+aspectScale or +1). */
    gapMinX = (float)(-aspectScale - projX);
    gapMinY = (float)(-1.0 - projY);
    gapMaxX = aspectScale - projX;
    gapMaxY = (float)(1.0 - projY);

    if ( gapMaxX < 0.0 )
    {
        /* Centre is beyond the max-x edge. */
        if ( gapMaxY < 0.0 )
            /* also beyond max-y: corner test. */
            return projRadius * projRadius > gapMaxX * gapMaxX + gapMaxY * gapMaxY;
        if ( gapMinY <= 0.0 )
            /* inside in y: edge test against max-x. */
            return projRadius > fabs(gapMaxX);
        /* beyond min-y: corner test with the min-y edge. */
        return projRadius * projRadius > gapMaxX * gapMaxX + gapMinY * gapMinY;
    }

    if ( gapMinX <= 0.0 )
    {
        /* Centre is inside the x band. */
        if ( gapMaxY < 0.0 )
            /* beyond max-y: edge test. */
            return projRadius > fabs((double)gapMaxY);
        if ( gapMinY <= 0.0 )
            /* inside in y as well: fully inside the frustum. */
            return true;
        /* beyond min-y: edge test against the min-y edge. */
        return gapMinY < projRadius;
    }

    /* Centre is beyond the min-x edge. */
    if ( gapMaxY < 0.0 )
        /* also beyond max-y: corner test. */
        return projRadius * projRadius > gapMinX * gapMinX + gapMaxY * gapMaxY;
    if ( gapMinY <= 0.0 )
        /* inside in y: edge test against min-x. */
        return gapMinX < projRadius;
    /* beyond min-y: corner test with the min-y edge. */
    return projRadius * projRadius > gapMinX * gapMinX + gapMinY * gapMinY;
}
