#pragma once

/**
 * @file selectCraft_types.h
 * @brief Struct + typedef surface for the selectCraft (craft-selection
 *        hangar) frontend screen.
 *
 * Shared engine types come from their owning libraries' public headers
 * (hal/types.h, hal/view.h, object/object_types.h, shadows/shadows_types.h,
 * l3d/l3d.h, snd/snd_3d.h). The
 * remaining local definitions are either selectCraft-owned layouts or
 * mirrors of types whose owning header cannot be included here (reason
 * given at each mirror). Field offsets / order / widths match the binary.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <stdint.h>
#include <stddef.h>

/* math_matrix4x3 / math_vec3 / math_spline come from math/types.h and
 * view/view.h. */
#include "view/view.h"
#include "hal/types.h"            /* hal_color_rgba, hal_material, hal_cache_ref */
#include "hal/view.h"             /* hal_scene_view */
#include "object/object_types.h"  /* hob_object, object_instance_hdr, object_part, object_simple_instance, hal_object */
#include "shadows/shadows_types.h" /* hal_scene_node */
#include "l3d/l3d.h"              /* l3d_LevelData, l3d_object, l3d_routeBox */
#include "snd/snd_3d.h"           /* snd_3dSource, snd_Listener */
#include "snd/snd_songpage.h"     /* snd_PageTransitionRequest + song-page API */
#include "speech/queue.h"         /* speech_voice_queue */

#ifdef __cplusplus
extern "C" {
#endif

/* Typedef aliases for the canonical struct tags. */
typedef struct hal_color_rgba         hal_color_rgba;
typedef struct hal_material           hal_material;
typedef struct hal_cache_ref          hal_cache_ref;
typedef struct hal_scene_view         hal_scene_view;
typedef struct hal_object             hal_object;
typedef struct hob_object             hob_object;
typedef struct hob_meshdef0           hob_meshdef0;
typedef struct object_instance_hdr    object_instance_hdr;
typedef struct object_part            object_part;
typedef struct object_simple_instance object_simple_instance;
typedef struct speech_voice_queue     speech_voice_queue;
typedef struct hal_scene_node         hal_scene_node;
typedef struct l3d_LevelData          l3d_LevelData;
typedef struct l3d_object             l3d_object;
typedef struct l3d_routeBox           l3d_routeBox;

/* Original: layers_pool (typelib index 491) -- opaque body here. */
typedef struct layers_pool layers_pool;

/* l3d level data / placement / route box: l3d/l3d.h. Offsets this
 * module reads. */
_Static_assert(sizeof(l3d_object) == 144, "l3d_object must be 144 bytes");
_Static_assert(sizeof(l3d_routeBox) == 72, "l3d_routeBox must be 72 bytes");
_Static_assert(offsetof(l3d_object, spawnPosition) == 0x10, "l3d_object.spawnPosition at +0x10");
_Static_assert(offsetof(l3d_object, spawnEulerXYZ) == 0x1C, "l3d_object.spawnEulerXYZ at +0x1C");
_Static_assert(offsetof(l3d_object, scaleXYZ) == 0x28, "l3d_object.scaleXYZ at +0x28");
_Static_assert(offsetof(l3d_routeBox, origin) == 0x10, "l3d_routeBox.origin at +0x10");

/* ------------------------------------------------------------------ */
/*  craftFx runtime state (craftFx.lib) -- opaque.                      */
/* ------------------------------------------------------------------ */

typedef struct craftFx_state craftFx_state;

/* fonts instance (fonts.lib) -- opaque.                               */
typedef struct font_instance font_instance;

/* ------------------------------------------------------------------ */
/*  selectCraft-local shadow mesh structures.                          */
/* ------------------------------------------------------------------ */

/* Original: selectCraft_shadow_uv -- one texture coordinate, 4.12 fixed point. */
typedef struct selectCraft_shadow_uv
{
    uint16_t u;
    uint16_t v;
} selectCraft_shadow_uv;

/* Original: selectCraft_shadow_record (typelib index 1291) -- one quad
 * face record of the shadow mesh group (40 B). */
typedef struct selectCraft_shadow_record
{
    unsigned int command;               /* +0x00 0x8E in the template */
    unsigned int faceFlags;             /* +0x04 0x0A0C9005 in the template */
    uint16_t field_8;                   /* +0x08 */
    uint16_t material;                  /* +0x0A material handle (dword +8 = handle << 16) */
    uint16_t vertexIdx[4];              /* +0x0C indices into the 3x3 grid */
    selectCraft_shadow_uv uv[4];        /* +0x14 */
    hal_color_rgba color;               /* +0x24 RGB 0, alpha = tint */
} selectCraft_shadow_record;
_Static_assert(sizeof(selectCraft_shadow_record) == 40, "selectCraft_shadow_record must be 40 bytes");
_Static_assert(offsetof(selectCraft_shadow_record, uv) == 0x14, "selectCraft_shadow_record.uv at +0x14");
_Static_assert(offsetof(selectCraft_shadow_record, color) == 0x24, "selectCraft_shadow_record.color at +0x24");

/* Original: selectCraft_shadow_records (typelib index 1367) -- mesh group. */
typedef struct selectCraft_shadow_records
{
    int field_0;
    int field_4;
    selectCraft_shadow_record *records;
    int count;
    math_vec3 grid[9];
    selectCraft_shadow_record recordsArr[4];
} selectCraft_shadow_records;
_Static_assert(sizeof(selectCraft_shadow_records) == 284, "selectCraft_shadow_records must be 284 bytes");

/* Original: selectCraft_shadow_material (typelib index 1289) -- scene
 * node + hal_object + mesh group of one projected shadow. */
typedef struct selectCraft_shadow_material
{
    hal_scene_node sceneNode;                   /* +0x00 */
    hal_object halObject;                       /* +0x4C */
    selectCraft_shadow_records recordsSection;  /* +0x90 */
} selectCraft_shadow_material;
_Static_assert(sizeof(selectCraft_shadow_material) == 428, "selectCraft_shadow_material must be 428 bytes");
_Static_assert(offsetof(selectCraft_shadow_material, halObject) == 0x4C, "shadow_material.halObject at +0x4C");
_Static_assert(offsetof(selectCraft_shadow_material, recordsSection) == 0x90, "shadow_material.recordsSection at +0x90");

/* Original: selectCraft_HangarObj (typelib index 1290), 0x260 B. */
typedef struct selectCraft_HangarObj
{
    const char *path;                   /* +0x000 */
    object_simple_instance *Inst;       /* +0x004 */
    l3d_object *placement;              /* +0x008 */
    math_vec3 translate;                /* +0x00C */
    math_vec3 rotation;                 /* +0x018 */
    math_vec3 velocity;                 /* +0x024 translate - prev_translate (3D audio) */
    math_vec3 prev_translate;           /* +0x030 */
    float scale;                        /* +0x03C */
    uint16_t flags;                     /* +0x040 */
    char unknown_66[6];                 /* +0x042 */
    selectCraft_shadow_material shadow; /* +0x048 */
    craftFx_state *fxState;             /* +0x1F4 */
    math_spline route;                  /* +0x1F8 */
    float spline_elapsed;               /* +0x204 */
    float spline_duration;              /* +0x208 > 0 means the route is active */
    float spline_bankGain;              /* +0x20C */
    snd_3dSource audio;                 /* +0x210 */
    int16_t pitchWheel;                 /* +0x254 */
    int16_t sweepReverse;               /* +0x256 roof sweep direction (toggled with ~) */
    uint8_t groupMemberFlag;            /* +0x258 */
    uint8_t sceneAttached;              /* +0x259 */
    uint8_t gap_25A;                    /* +0x25A */
    uint8_t audioVolume;                /* +0x25B */
    uint8_t groupLeaderIdx;             /* +0x25C */
    uint8_t gap_25D[3];                 /* +0x25D */
} selectCraft_HangarObj;
_Static_assert(sizeof(selectCraft_HangarObj) == 0x260, "selectCraft_HangarObj must be 0x260 bytes");
_Static_assert(offsetof(selectCraft_HangarObj, placement) == 0x08, "HangarObj.placement at +0x08");
_Static_assert(offsetof(selectCraft_HangarObj, velocity) == 0x24, "HangarObj.velocity at +0x24");
_Static_assert(offsetof(selectCraft_HangarObj, flags) == 0x40, "HangarObj.flags at +0x40");
_Static_assert(offsetof(selectCraft_HangarObj, shadow) == 0x48, "HangarObj.shadow at +0x48");
_Static_assert(offsetof(selectCraft_HangarObj, fxState) == 0x1F4, "HangarObj.fxState at +0x1F4");
_Static_assert(offsetof(selectCraft_HangarObj, route) == 0x1F8, "HangarObj.route at +0x1F8");
_Static_assert(offsetof(selectCraft_HangarObj, spline_duration) == 0x208, "HangarObj.spline_duration at +0x208");
_Static_assert(offsetof(selectCraft_HangarObj, audio) == 0x210, "HangarObj.audio at +0x210");
_Static_assert(offsetof(selectCraft_HangarObj, pitchWheel) == 0x254, "HangarObj.pitchWheel at +0x254");
_Static_assert(offsetof(selectCraft_HangarObj, sweepReverse) == 0x256, "HangarObj.sweepReverse at +0x256");
_Static_assert(offsetof(selectCraft_HangarObj, sceneAttached) == 0x259, "HangarObj.sceneAttached at +0x259");
_Static_assert(offsetof(selectCraft_HangarObj, audioVolume) == 0x25B, "HangarObj.audioVolume at +0x25B");

/* Original: selectCraft_camRoute (typelib index 1366). */
typedef struct selectCraft_camRoute
{
    math_spline spline;         /* +0x00 */
    math_vec3 *origin;          /* +0x0C -> l3d_routeBox.origin */
    math_vec3 startPoint;       /* +0x10 */
    float scalar40;             /* +0x1C */
    float scalar44;             /* +0x20 */
} selectCraft_camRoute;
_Static_assert(sizeof(selectCraft_camRoute) == 36, "selectCraft_camRoute must be 36 bytes");

#ifdef __cplusplus
}
#endif
