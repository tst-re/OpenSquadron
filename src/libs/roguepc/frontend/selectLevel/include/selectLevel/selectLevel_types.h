#pragma once

/**
 * @file selectLevel_types.h
 * @brief Struct / enum surface for the mission-select frontend screen.
 *
 * Shared engine types come from their owning libraries:
 * - hal/types.h: @c hal_color_rgba, @c hal_material, @c hal_tex_info.
 * - hal/view.h: @c hal_scene_view.
 * - hal/lighting.h: @c hal_light_node.
 * - math/types.h: @c math_matrix4x3, @c math_vec3, @c math_quat.
 * - object/object_types.h: @c hal_object, @c hob_face_chain_node,
 *   @c hob_face_header, @c object_simple_instance.
 * - shadows/shadows_types.h: @c hal_scene_node.
 * - layers/types.h: @c layer, @c layers_pool, @c layer_tile_offset.
 * - fonts/types.h: @c font_instance, @c font_glyph_layer.
 * - speech/queue.h: @c speech_voice_queue.
 *
 * Kept here: @c math_point16 and @c halHelper_texBlob (no public header
 * defines them), the l3d records (l3d/l3d.h pulls in the message headers and
 * declares the lookup functions with @c void* returns; only the fields read
 * by this screen are needed), and the @c selectLevel_* aggregates.
 *
 * Original source: D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"              /* hal_color_rgba, hal_material, hal_tex_info */
#include "hal/view.h"               /* hal_scene_view */
#include "hal/lighting.h"           /* hal_light_node */
#include "math/types.h"             /* math_matrix4x3, math_vec3, math_quat */
#include "object/object_types.h"    /* hal_object, hob_face_chain_node, hob_face_header, object_simple_instance */
#include "shadows/shadows_types.h"  /* hal_scene_node */
#include "l3d/l3d.h"                /* l3d_LevelData, l3d_object */
#include "layers/types.h"           /* layer, layers_pool, layer_tile_offset */
#include "fonts/types.h"            /* font_instance, font_glyph_layer */
#include "speech/queue.h"           /* speech_voice_queue */

#ifdef __cplusplus
extern "C" {
#endif

/* Typedef names for canonical struct tags used by this screen. */
typedef struct hal_scene_node     hal_scene_node;
typedef struct hal_object         hal_object;
typedef struct hal_scene_view     hal_scene_view;
typedef struct hal_light_node     hal_light_node;
typedef struct font_instance      font_instance;
typedef struct font_glyph_layer   font_glyph_layer;
typedef struct speech_voice_queue speech_voice_queue;
typedef struct l3d_LevelData      l3d_LevelData;
typedef struct l3d_object         l3d_object;

/* ------------------------------------------------------------------ */
/*  math_point16 (4 B)                                                */
/* ------------------------------------------------------------------ */
typedef struct math_point16 {
    int16_t x;  /**< +0x00. */
    int16_t y;  /**< +0x02. */
} math_point16;

/* ------------------------------------------------------------------ */
/*  halHelper_texBlob (raw image resource: header + tex-info)         */
/* ------------------------------------------------------------------ */
typedef struct halHelper_texBlob {
    unsigned int         header;  /**< +0x00. */
    struct hal_tex_info  texInfo; /**< +0x04. */
} halHelper_texBlob;

/* ------------------------------------------------------------------ */
/*  selectLevel_Objects (0x20 B) -- one bridge diorama object         */
/* ------------------------------------------------------------------ */
typedef struct selectLevel_Objects {
    char                           *name;         /**< +0x00: "+bridge" / "-console" / "-steps" / "-lights". */
    struct object_simple_instance  *inst;         /**< +0x04. */
    l3d_object                     *def;          /**< +0x08: l3d record looked up by name + 1. */
    struct math_vec3                cachedPos;    /**< +0x0C: spawn position. */
    struct math_vec3               *cachedEuler;  /**< +0x18: points at def->spawnEulerXYZ. */
    float                           cachedScaleX; /**< +0x1C: def->scaleXYZ.x. */
} selectLevel_Objects;

/* ------------------------------------------------------------------ */
/*  selectLevel_SceneElement (0xE4 B) -- one single-triangle node     */
/* ------------------------------------------------------------------ */
/**
 * @brief Self-contained scene node drawing one triangle with per-vertex
 *        colours: scene node, HAL object, face chain, one face record with
 *        its vertex-index and colour blocks, and three vertices.
 */
typedef struct selectLevel_SceneElement {
    struct hal_scene_node      node;           /**< +0x00 (0x4C): renderList -> draw. */
    struct hal_object          draw;           /**< +0x4C (0x44): meshGroupList -> faceChain, vertexBuffer -> verts. */
    struct hob_face_chain_node faceChain;      /**< +0x90 (0x10): faceData -> face, faceCount 1. */
    struct hob_face_header     face;           /**< +0xA0 (0x0C): flags 0x92, layoutWord 0x080C5000. */
    uint16_t                   vertIdx[3];     /**< +0xAC: vertex indices {0, 1, 2}. */
    int16_t                    pad_B2;         /**< +0xB2. */
    struct hal_color_rgba      vertexColor[3]; /**< +0xB4: per-vertex RGBA; [2] is the apex. */
    struct math_vec3           verts[3];       /**< +0xC0: (1,-2,0) (-1,-2,0) (0,0,0). */
} selectLevel_SceneElement;

_Static_assert(sizeof(selectLevel_SceneElement) == 0xE4, "selectLevel_SceneElement must be 0xE4 bytes");
_Static_assert(offsetof(selectLevel_SceneElement, draw) == 0x4C, "selectLevel_SceneElement.draw at +0x4C");
_Static_assert(offsetof(selectLevel_SceneElement, faceChain) == 0x90, "selectLevel_SceneElement.faceChain at +0x90");
_Static_assert(offsetof(selectLevel_SceneElement, face) == 0xA0, "selectLevel_SceneElement.face at +0xA0");
_Static_assert(offsetof(selectLevel_SceneElement, vertIdx) == 0xAC, "selectLevel_SceneElement.vertIdx at +0xAC");
_Static_assert(offsetof(selectLevel_SceneElement, vertexColor) == 0xB4, "selectLevel_SceneElement.vertexColor at +0xB4");
_Static_assert(offsetof(selectLevel_SceneElement, verts) == 0xC0, "selectLevel_SceneElement.verts at +0xC0");

/* ------------------------------------------------------------------ */
/*  selectLevel_IconLayout (0x3C B) -- icon-element placement table   */
/* ------------------------------------------------------------------ */
typedef struct selectLevel_IconLayout {
    struct math_vec3 pos[3]; /**< +0x00: positions of scene elements 4..6. */
    struct math_vec3 up;     /**< +0x24: (0, 1, 0). */
    float            yaw[3]; /**< +0x30: Y rotation in degrees. */
} selectLevel_IconLayout;

/* ------------------------------------------------------------------ */
/*  Screen state machines (stored in u8 globals)                      */
/* ------------------------------------------------------------------ */
enum {
    SELECTLEVEL_PHASE_ENTER   = 0x0,
    SELECTLEVEL_PHASE_INTRO   = 0x1,
    SELECTLEVEL_PHASE_BROWSE  = 0x2,
    SELECTLEVEL_PHASE_CONFIRM = 0x3,
    SELECTLEVEL_PHASE_COMMIT  = 0x4,
};

enum {
    SELECTLEVEL_PREVIEW_IDLE     = 0x0,
    SELECTLEVEL_PREVIEW_FADEOUT  = 0x1,
    SELECTLEVEL_PREVIEW_LOADWAIT = 0x2,
    SELECTLEVEL_PREVIEW_FADEIN   = 0x3,
};

#ifdef __cplusplus
}
#endif
