#pragma once

/**
 * @file radar.h
 * @brief HUD radar overlay -- blip / contact tracking and the per-frame
 *        radar-display geometry emitter.
 *
 * The radar module owns a single per-session @ref radar_state block
 * (allocated by @ref radar_Init_475533, stored in the module singleton
 * @ref radar_State_64B9D8). It maintains a 32x64 heightmap-derived tile
 * bitmap, an 8-vertex overlay ring, a message-bus contact painter, and a
 * directional target-acquisition arrow, then uploads the result as a HAL
 * material each frame.
 *
 * Original source file: radar.c (D:\Scoundrel\Code\RoguePC\src\main\radar.c)
 */

#include <stdint.h>
#include <stddef.h>

#include "hal/types.h"
#include "hal/command.h"
#include "math/types.h"
#include "object/object_types.h"   /* hal_object, hob_face_chain_node, hob_face_header */
#include "object/hob.h"            /* hob_vertex */

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Radar-owned struct surface                                         */
/* ================================================================== */

struct l3d_object;   /* l3d level placement record (l3d/l3d.h) */

/**
 * @brief 4-byte RGBA colour stored inside @ref radar_face.
 *
 * Original: radar_color (typelib index 1302).
 */
struct radar_color
{
    uint8_t R;
    uint8_t G;
    uint8_t B;
    uint8_t A;
};

/**
 * @brief One hob triangle face of the radar mesh (36 bytes): face header,
 *        vertex indices, three UV pairs and a colour.
 *
 * Layout word 0x090C8005: vertex indices at dword 3, UVs at dword 5,
 * colour at dword 8, 9 dwords per face. vertexIdx[3] is never written.
 *
 * Original: radar_face (typelib index 1570).
 */
struct radar_face
{
    struct hob_face_header header;       /* +0x00 */
    int16_t                vertexIdx[4]; /* +0x0C */
    int16_t                uv[3][2];     /* +0x14 */
    struct radar_color     color;        /* +0x20 */
};

/**
 * @brief Render-list node of the radar (28 bytes); points at the radar's
 *        HAL object.
 *
 * Original: radar_geo_pool (typelib index 1298).
 */
struct radar_geo_pool
{
    unsigned int       field_00;
    unsigned int       field_04;
    unsigned int       field_08;
    unsigned int       field_0C;
    struct hal_object *halObjectBackPtr;  /* +0x10 */
    unsigned int       field_14;
    unsigned int       field_18;
};
_Static_assert(sizeof(struct radar_geo_pool) == 28, "radar_geo_pool must be 28 bytes");

/**
 * @brief Undo record capturing the 4 tile bytes overwritten by one
 *        message dot, so the next frame can restore them.
 *
 * Original: radar_dot_undo_rec (typelib index 1301).
 */
struct radar_dot_undo_rec
{
    uint16_t tileOffset;
    uint8_t  savedBytes[4];
};

/**
 * @brief One entry of the message-group table: message group index and
 *        the palette index of its radar dot. groupId 0xFF ends the table.
 *
 * Original: radar_message_group (typelib index 1572).
 */
struct radar_message_group
{
    uint8_t groupId;
    uint8_t markerNibble;
};

/**
 * @brief Mission flag/counter gate of a radar region (12 bytes).
 *
 * Same layout as l3d_object_gate (l3d/l3d.h); radar.h does not include
 * the l3d header, so the three ints are spelled out here.
 */
struct radar_gate
{
    int flagId;
    int counterId;
    int counterThreshold;
};

/**
 * @brief Radar region record (level object type 0x3A, OBJTYPE_RADAR_REGION;
 *        0x48 bytes), registered by @ref radar_RegisterBox_47798F.
 *
 * Original: radar_region (typelib index 1571).
 */
struct radar_region
{
    uint16_t           type;        /* +0x00 l3d_object_type (u16 like l3d_object.type) */
    uint16_t           kind;        /* +0x02 */
    uint16_t           index;       /* +0x04 */
    uint16_t           runtimeId;   /* +0x06 */
    uint32_t           recordSize;  /* +0x08 */
    char              *name;        /* +0x0C */
    struct math_vec3   position;    /* +0x10 */
    uint8_t            gap_1C[16];  /* +0x1C */
    struct l3d_object *target;      /* +0x2C record-relative name offset until RegisterBox resolves it */
    struct radar_gate  showGate;    /* +0x30 */
    struct radar_gate  hideGate;    /* +0x3C */
};

/**
 * @brief Per-session radar state. 0xDBC (3516) bytes.
 *
 * Original: radar_state (typelib index 1297).
 */
struct radar_state
{
    uint8_t                     tileBitmap[2048];
    struct hal_material         material;
    struct hal_tex_info         texInfo;
    uint16_t                    materialId;
    uint16_t                    overlayMaterialId;
    int16_t                     playerGridX;
    int16_t                     playerGridZ;
    struct math_matrix4x3       anchorXform;
    struct radar_geo_pool       geoPool;
    struct math_matrix4x3       projXform;
    struct hal_object           halObject;           /* +0x8DC */
    struct hob_face_chain_node  faceChain;           /* +0x920 */
    struct hob_vertex           hudVerts[11];        /* +0x930 0..7 octagon, 8..9 arrow ends, 10 centre */
    struct hob_vertex           cockpitVerts[11];    /* +0x988 same roles, from the ckp_ra mesh */
    struct radar_face           faces[16];           /* +0x9E0 0..7 target arrow, 8..15 disc */
    struct radar_dot_undo_rec   msgDotUndoTable[64]; /* +0xC20 */
    uint16_t                    msgDotCount;         /* +0xDA0 */
    char                        pad_DA2[2];
    float                       targetBearing;       /* +0xDA4 */
    float                       targetArcHalfDeg;    /* +0xDA8 */
    float                       targetIndicatorAlpha;
    int16_t                     targetIdx;
    char                        pad_DB2[2];
    float                       acquisitionTimer;
    uint8_t                     hasCockpitAnchor;    /* +0xDB8 */
    char                        pad_DB9[3];
};

/* Struct-size fidelity guards (verbatim against the binary typelib). */
_Static_assert(sizeof(struct radar_color) == 4, "radar_color must be 4 bytes");
_Static_assert(sizeof(struct radar_face) == 0x24, "radar_face must be 36 bytes");
_Static_assert(offsetof(struct radar_face, vertexIdx) == 0x0C, "radar_face.vertexIdx must be at +0x0C");
_Static_assert(offsetof(struct radar_face, uv) == 0x14, "radar_face.uv must be at +0x14");
_Static_assert(offsetof(struct radar_face, color) == 0x20, "radar_face.color must be at +0x20");
_Static_assert(sizeof(struct radar_dot_undo_rec) == 6, "radar_dot_undo_rec must be 6 bytes");
_Static_assert(sizeof(struct radar_message_group) == 2, "radar_message_group must be 2 bytes");
_Static_assert(sizeof(struct radar_gate) == 12, "radar_gate must be 12 bytes");
_Static_assert(sizeof(struct radar_region) == 0x48, "radar_region must be 0x48 bytes");
_Static_assert(offsetof(struct radar_region, recordSize) == 0x08, "radar_region.recordSize must be at +0x08");
_Static_assert(offsetof(struct radar_region, name) == 0x0C, "radar_region.name must be at +0x0C");
_Static_assert(offsetof(struct radar_region, position) == 0x10, "radar_region.position must be at +0x10");
_Static_assert(offsetof(struct radar_region, target) == 0x2C, "radar_region.target must be at +0x2C");
_Static_assert(offsetof(struct radar_region, showGate) == 0x30, "radar_region.showGate must be at +0x30");
_Static_assert(offsetof(struct radar_region, hideGate) == 0x3C, "radar_region.hideGate must be at +0x3C");
_Static_assert(sizeof(struct radar_state) == 0xDBC, "radar_state must be 0xDBC (3516) bytes");
_Static_assert(offsetof(struct radar_state, geoPool) == 0x890, "radar_state.geoPool must be at +0x890");
_Static_assert(offsetof(struct radar_state, halObject) == 0x8DC, "radar_state.halObject must be at +0x8DC");
_Static_assert(offsetof(struct radar_state, faceChain) == 0x920, "radar_state.faceChain must be at +0x920");
_Static_assert(offsetof(struct radar_state, hudVerts) == 0x930, "radar_state.hudVerts must be at +0x930");
_Static_assert(offsetof(struct radar_state, cockpitVerts) == 0x988, "radar_state.cockpitVerts must be at +0x988");
_Static_assert(offsetof(struct radar_state, faces) == 0x9E0, "radar_state.faces must be at +0x9E0");
_Static_assert(offsetof(struct radar_state, msgDotUndoTable) == 0xC20, "radar_state.msgDotUndoTable must be at +0xC20");
_Static_assert(offsetof(struct radar_state, msgDotCount) == 0xDA0, "radar_state.msgDotCount must be at +0xDA0");
_Static_assert(offsetof(struct radar_state, targetArcHalfDeg) == 0xDA8, "radar_state.targetArcHalfDeg must be at +0xDA8");
_Static_assert(offsetof(struct radar_state, hasCockpitAnchor) == 0xDB8, "radar_state.hasCockpitAnchor must be at +0xDB8");

/* ================================================================== */
/*  Module globals                                                     */
/* ================================================================== */

/** @brief Radius of the near-object count in radar_PaintMessageDots_476A58 (0.25; songMgr sets 0.7225). */
extern float radar_TrackedMessageRadius_5F9A30;

/** @brief Message groups painted on the radar with their marker palette index (0xFF-terminated, 18 bytes). */
extern struct radar_message_group radar_MessageGroups_5F9A38[9];

/** @brief Radar texture palette, 16 RGB entries (grey ramp 0..11, red, green, blue, white). */
extern uint8_t radar_Palette_5F9A50[16][3];

/** @brief Radar texture palette with the grey ramp inverted (l3d_VisibilityFlags_704D24 & 0x200). */
extern uint8_t radar_PaletteInverted_5F9A80[16][3];

/** @brief Current number of registered radar regions (0..32). */
extern int16_t radar_BoxRegistryCount_64B9C0;

/** @brief Per message-group near-object counts written by radar_PaintMessageDots_476A58. */
extern int16_t radar_CategoryDotCounts_64B9C8[8];

/** @brief The radar-state singleton set by @ref radar_Init_475533. */
extern struct radar_state *radar_State_64B9D8;

/** @brief Per-level table of registered radar regions. */
extern struct radar_region *radar_BoxRegistry_64B9E0[32];

/* ================================================================== */
/*  Public API                                                         */
/* ================================================================== */

/**
 * @brief Returns the number of message objects of a group painted near the player.
 * @param groupId Message group id.
 * @return Count for that group, or 0 when the group is not in the table.
 */
int16_t __cdecl radar_GetCategoryDotCount_4754D0(int groupId);

/**
 * @brief Allocate and initialise the radar overlay's per-session state.
 * @param outGeoPool OUT: receives &radar_state->geoPool.
 * @param outAnchorXform OUT: receives &radar_state->anchorXform.
 * @return The newly-allocated radar_state handle.
 *
 * Original: radar.c
 */
struct radar_state *__cdecl radar_Init_475533(struct radar_geo_pool **outGeoPool,
                                              struct math_matrix4x3 **outAnchorXform);

/**
 * @brief Refresh one column of the 32x64 heightmap-derived radar tile bitmap.
 * @param sv The radar state.
 * @param colIdx World-grid column index.
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_RefreshTileColumn_475FB3(struct radar_state *sv, int colIdx);

/**
 * @brief Return whether the radar has a cockpit anchor mesh bound.
 * @param sv The radar state.
 * @return 1 if a cockpit anchor mesh is bound, 0 otherwise.
 */
char __cdecl radar_HasCockpitAnchor_47616D(const struct radar_state *sv);

/**
 * @brief Per-frame radar update + draw.
 * @param sv The radar state.
 * @return (none)
 */
void __cdecl radar_Render_47617B(struct radar_state *sv);

/**
 * @brief Refresh one row of the 32x64 heightmap-derived radar tile bitmap.
 * @param sv The radar state.
 * @param rowIdx World-grid row index.
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_RefreshTileRow_4764B1(struct radar_state *sv, int rowIdx);

/**
 * @brief Lay out the 8-vertex outer ring of the radar display.
 * @param sv The radar state.
 * @param playerPos Player position vec3 (x at +0, z at +8).
 * @param dirX Player XZ-plane heading X component (normalised).
 * @param dirZ Player XZ-plane heading Z component (normalised).
 * @param alpha Per-frame alpha in [0, 1].
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_LayoutOuterRing_47666C(struct radar_state *sv, float *playerPos,
                                          float dirX, float dirZ, float alpha);

/**
 * @brief Restore the radar tile bytes overwritten by the previous frame's message-dot painting.
 * @param sv The radar state.
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_ClearMessageDots_47696A(struct radar_state *sv);

/**
 * @brief Paint the active message-bus targets onto the radar tile bitmap.
 * @param sv The radar state.
 * @param playerPos Player position vec3 (x at +0, z at +8).
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_PaintMessageDots_476A58(struct radar_state *sv, float *playerPos);

/**
 * @brief Find the closest in-range radar-tracked box and update the directional-arrow indicator state.
 * @param sv The radar state.
 * @param playerPos Player position vec3 (x at +0, z at +8).
 * @param playerAxisX Player axisX vec3 (reserved).
 * @param alpha Per-frame alpha in [0, 1].
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_TrackClosestTarget_476F4A(struct radar_state *sv, float *playerPos,
                                             struct math_vec3 *playerAxisX, float alpha);

/**
 * @brief Lay out the 8-segment directional arrow that points to the closest tracked radar box target.
 * @param sv The radar state.
 * @param playerXform Player compact xform (reserved).
 * @param dirX Player XZ-plane heading X component.
 * @param dirZ Player XZ-plane heading Z component.
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_LayoutTargetArrow_47730A(struct radar_state *sv,
                                            struct math_pose *playerXform,
                                            float dirX, float dirZ);

/**
 * @brief Advance the radar's per-frame warm-up timer.
 * @param sv The radar state.
 * @param dt Frame delta time in seconds.
 * @return (none)
 */
void __cdecl radar_Tick_477871(struct radar_state *sv, float dt);

/**
 * @brief Re-centre the radar on the player after a (re)spawn.
 * @return (none)
 */
void __cdecl radar_OnRespawn_4778B0(void);

/**
 * @brief Clear the radar's per-level box registry count.
 * @return (none)
 */
void __cdecl radar_ClearBoxRegistry_477981(void);

/**
 * @brief Register one radar region record (l3d spline record type 0x3A) and resolve its target name.
 * @param box Radar region record (level data, modified in place).
 * @return (none)
 *
 * Original: radar.c
 */
void __cdecl radar_RegisterBox_47798F(struct radar_region *box);

#ifdef __cplusplus
}
#endif
