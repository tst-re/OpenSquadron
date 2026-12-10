/**
 * @file audio_listener.c
 * @brief 3D sound listener driven by viewport 0's active camera: register /
 *        unregister the snd_ listener, per-frame pose + velocity update and
 *        the eye-position snapshot taken after a camera switch.
 *
 * Original source file: audio.c (the listener functions sit between the
 * song-cache functions in the same object file).
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "audio/audio.h"

#include "math/types.h"
#include "math/vec.h"            /* math_Vec3Length_568A50 */
#include "camera/camera_types.h" /* camera_state */

/* ------------------------------------------------------------------ */
/*  Cross-module mirrors and callees (resolved at the exe).            */
/* ------------------------------------------------------------------ */

/* snd_Listener and the listener calls. math/types.h comes first: it defines
 * the math_vec3 / math_matrix4x3 types snd_3d.h would otherwise declare. */
#include "snd/snd_3d.h"

/*
 * viewport_state (viewport module, no public header; storage in camera.lib). Only
 * viewport 0's activeCamera at +0x04 is read here, so the mirror stops there.
 */
struct audio_viewport_state_head
{
    uint8_t       activeFlag;    /* +0x00 */
    uint8_t       pad01[3];      /* +0x01 */
    camera_state *activeCamera;  /* +0x04 */
};
_Static_assert(offsetof(struct audio_viewport_state_head, activeCamera) == 0x04,
               "viewport_state.activeCamera at +0x04");
extern struct audio_viewport_state_head viewport_States_705000[1];

/* The original moves these floats with integer mov; copy the raw bits. */
#define AUDIO_COPY_F32(dst, src)  memcpy(&(dst), &(src), sizeof(uint32_t))
#define AUDIO_COPY_VEC3(dst, src) memcpy(&(dst), &(src), 3 * sizeof(uint32_t))

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

struct snd_Listener audio_SndListenerSlot_64AD58;
math_vec3           audio_ListenerPrevPos_64ADE0;
math_vec3           audio_ListenerPos_707A80;
math_vec3           audio_ListenerForward_707AA0;
math_vec3           audio_ListenerUp_707AB0;
math_vec3           audio_ListenerVelocity_707AC0;

/* ------------------------------------------------------------------ */
/*  Functions                                                          */
/* ------------------------------------------------------------------ */

void __cdecl audio_AddSndListener_45D380(void)
{
    AUDIO_COPY_VEC3(audio_ListenerPos_707A80, viewport_States_705000[0].activeCamera->matrix.m[9]);
    AUDIO_COPY_F32(audio_ListenerForward_707AA0.x, viewport_States_705000[0].activeCamera->matrix.m[2]);
    AUDIO_COPY_F32(audio_ListenerForward_707AA0.y, viewport_States_705000[0].activeCamera->matrix.m[5]);
    AUDIO_COPY_F32(audio_ListenerForward_707AA0.z, viewport_States_705000[0].activeCamera->matrix.m[8]);
    audio_ListenerUp_707AB0.x = -viewport_States_705000[0].activeCamera->matrix.m[1];
    audio_ListenerUp_707AB0.y = -viewport_States_705000[0].activeCamera->matrix.m[4];
    audio_ListenerUp_707AB0.z = -viewport_States_705000[0].activeCamera->matrix.m[7];
    snd_AddListener_58B021(
        &audio_SndListenerSlot_64AD58,
        &audio_ListenerPos_707A80,
        &audio_ListenerForward_707AA0,  /* vel: same pointer as heading */
        &audio_ListenerForward_707AA0,
        &audio_ListenerUp_707AB0,
        2.0f,
        2.0f,
        50.0f,
        0,
        0x7Fu);
}

void __cdecl audio_RemoveSndListener_45D431(void)
{
    snd_RemoveListener_58B143(&audio_SndListenerSlot_64AD58);
}

void __cdecl audio_PublishListener_45D6FF(float dt)
{
    double        length;
    float         speed;
    float         speedOver075;
    camera_state *activeCamera;

    activeCamera = viewport_States_705000[0].activeCamera;
    AUDIO_COPY_VEC3(audio_ListenerPos_707A80, viewport_States_705000[0].activeCamera->matrix.m[9]);
    /* 0x45D733: fcomp 0.0f (flt_5C01E4) + test ah,41h -- velocity only when
     * dt > 0; dt <= 0 or NaN zeroes it. */
    if ( dt > 0.0f )
    {
        audio_ListenerVelocity_707AC0.x = (audio_ListenerPos_707A80.x - audio_ListenerPrevPos_64ADE0.x) / dt;
        audio_ListenerVelocity_707AC0.y = (audio_ListenerPos_707A80.y - audio_ListenerPrevPos_64ADE0.y) / dt;
        audio_ListenerVelocity_707AC0.z = (audio_ListenerPos_707A80.z - audio_ListenerPrevPos_64ADE0.z) / dt;
    }
    else
    {
        /* integer stores of 0 */
        memset(&audio_ListenerVelocity_707AC0, 0, sizeof(audio_ListenerVelocity_707AC0));
    }
    length = (double)math_Vec3Length_568A50(&audio_ListenerVelocity_707AC0);
    /* 0x45D7B0: compared on the unrounded return against 37.5f (flt_5C01E8);
     * NaN -> no clamp. */
    if ( length > (double)37.5f )
    {
        speed = (float)length;
        speedOver075 = speed / 0.75f;  /* flt_5C01EC, stored to float */
        audio_ListenerVelocity_707AC0.x = 50.0f / speedOver075 * audio_ListenerVelocity_707AC0.x; /* flt_5C01F0 */
        audio_ListenerVelocity_707AC0.y = 50.0f / speedOver075 * audio_ListenerVelocity_707AC0.y;
        audio_ListenerVelocity_707AC0.z = 50.0f / speedOver075 * audio_ListenerVelocity_707AC0.z;
    }
    AUDIO_COPY_VEC3(audio_ListenerPrevPos_64ADE0, audio_ListenerPos_707A80);
    AUDIO_COPY_F32(audio_ListenerForward_707AA0.x, activeCamera->matrix.m[2]);
    AUDIO_COPY_F32(audio_ListenerForward_707AA0.y, activeCamera->matrix.m[5]);
    AUDIO_COPY_F32(audio_ListenerForward_707AA0.z, activeCamera->matrix.m[8]);
    audio_ListenerUp_707AB0.x = -activeCamera->matrix.m[1];
    audio_ListenerUp_707AB0.y = -activeCamera->matrix.m[4];
    audio_ListenerUp_707AB0.z = -activeCamera->matrix.m[7];
    snd_UpdateListener_58AEB7(
        &audio_SndListenerSlot_64AD58,
        &audio_ListenerPos_707A80,
        &audio_ListenerVelocity_707AC0,
        &audio_ListenerForward_707AA0,
        &audio_ListenerUp_707AB0,
        0x7Fu);
}

void __cdecl audio_PublishEyePosition_45D89B(void)
{
    AUDIO_COPY_F32(audio_ListenerPrevPos_64ADE0.x, viewport_States_705000[0].activeCamera->matrix.m[9]);
    AUDIO_COPY_F32(audio_ListenerPos_707A80.x, audio_ListenerPrevPos_64ADE0.x);
    AUDIO_COPY_F32(audio_ListenerPrevPos_64ADE0.y, viewport_States_705000[0].activeCamera->matrix.m[10]);
    AUDIO_COPY_F32(audio_ListenerPos_707A80.y, audio_ListenerPrevPos_64ADE0.y);
    AUDIO_COPY_F32(audio_ListenerPrevPos_64ADE0.z, viewport_States_705000[0].activeCamera->matrix.m[11]);
    AUDIO_COPY_F32(audio_ListenerPos_707A80.z, audio_ListenerPrevPos_64ADE0.z);
}
