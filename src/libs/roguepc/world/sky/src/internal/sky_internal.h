#pragma once

/**
 * @file sky_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        sky.lib translation unit.
 *
 * sky.lib is the per-level sky dome / cloud / moon rendering subsystem: it
 * owns the L3DP message handler that builds the 16-segment dome geometry,
 * spawns and positions per-level moon/sun instances, drives the Taloraan
 * cloud-cell scroll + visibility-cull + render submission, rotates the
 * dome's doubly-linked render list to face the camera, computes moon
 * directions, and adds the screen rectangles around the horizon that the HAL
 * clears each frame.
 *
 * It uses math.lib (matrix build / rotate / translate / scale / identity /
 * orthonormalize, build-from-compact, quat build + rotate, vec3 normalize,
 * transform point/vector, atan2/asin) via math's public headers + a
 * ProjectReference. Every other callee -- object, gsys, hal, halHelper,
 * world, view, game, app, CRT helpers -- is declared @c extern here and
 * resolves at the final EXE link.
 *
 * Original source file: Sky.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"
#include "view/view.h"

#include "sky/sky.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* decompiler pseudocode bit-pun lvalue accessors. */
#define LOWORD(x)   (*((uint16_t *)&(x)))
#define LOBYTE(x)   (*((uint8_t *)&(x)))

/* ================================================================== */
/*  message_event_type values (only the ones referenced)              */
/* ================================================================== */

#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_RENDER   0x4u

/* game_level_id values: enum game_level_id (game/level_state.h). */

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct hob_face_header;

/** @brief HOB face-chain node (16 B): doubly linked list node owning a face record stream. */
struct hob_face_chain_node
{
    struct hob_face_chain_node *next;  /* +0x00 */
    struct hob_face_chain_node *prev;  /* +0x04 */
    struct hob_face_header *faceData;  /* +0x08 first face record */
    unsigned int faceCount;            /* +0x0C */
};
_Static_assert(sizeof(struct hob_face_chain_node) == 16, "hob_face_chain_node must be 16 bytes");
_Static_assert(offsetof(struct hob_face_chain_node, faceData) == 0x08, "hob_face_chain_node.faceData");
_Static_assert(offsetof(struct hob_face_chain_node, faceCount) == 0x0C, "hob_face_chain_node.faceCount");

/** @brief HOB compressed vertex/normal (8 B). Original: hob_vertex. */
struct hob_vertex
{
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t tail;
};
_Static_assert(sizeof(struct hob_vertex) == 8, "hob_vertex must be 8 bytes");

/** @brief HOB mesh definition. Original: hob_meshdef0. */
struct hob_meshdef0
{
    void    *next;
    void    *prev;
    void    *i2;
    uint32_t flags;
    void    *i4;
    uint32_t i5;
    uint32_t i6;
    uint32_t reserved1c;
    struct hob_face_chain_node *primDescriptor;   /* decompiler field "i8" */
    struct hob_vertex     *positions;        /* decompiler field "i9" */
    struct hob_vertex     *normals;
    char     body[88];
};
_Static_assert(sizeof(struct hob_meshdef0) == 132, "hob_meshdef0 must be 132 bytes");

/** @brief HOB scene-graph node. Original: hob_node. */
struct hob_node
{
    void    *next;
    void    *prev;
    void    *parent;
    void    *child;
    struct hob_meshdef0 *meshdef0;
    uint32_t unused14;
    uint32_t unused18;
    math_matrix4x3 matrix;
    uint32_t flags;
    math_vec3 translate;
    math_vec3 scale;
    math_quat quat;
    math_vec3 altTranslate;
};
_Static_assert(sizeof(struct hob_node) == 132, "hob_node must be 132 bytes");

struct raytest_shape_entry;

/** @brief HOB model definition. Original: hob_object. */
struct hob_object
{
    char     name[16];
    struct hob_node *sceneRoot;
    void    *partsHeader;
    void    *fgLOD0;
    void    *fgLOD1;
    void    *fgLOD2;
    void    *fgLOD3;
    void    *partNameTable;
    void    *meshDirectory;
    void    *anchorTable;
    float    alpha;
    uint16_t loadFlag1;
    uint16_t loadFlag2;
    uint32_t loadFrameCounter;
    uint32_t reserved40;
    float    float_44;
    float    boundingRadiusSquared;
    math_vec3 boundingSphereCenter;
    struct raytest_shape_entry *shapeTable;
    float    bbox[6];
};
_Static_assert(sizeof(struct hob_object) == 116, "hob_object must be 116 bytes");
_Static_assert(offsetof(struct hob_object, shapeTable) == 0x58, "hob_object.shapeTable at +0x58");

/** @brief Object instance header. Original: object_instance_hdr. */
struct object_instance_hdr
{
    struct hob_object *modelData;
    float *lodDepths;
    uint16_t flagWord;
    uint8_t  currentLod;
    uint8_t  poolSlotIdx;
};
_Static_assert(sizeof(struct object_instance_hdr) == 12, "object_instance_hdr must be 12 bytes");

/**
 * @brief Object part. Original: object_part.
 *
 * links[0..3] point at other object_part records: graph links inside a model,
 * [2] = parent, and for a part on a render list [0] = next and [1] = prev.
 */
struct object_part
{
    struct object_part *links[4];
    void    *extras;
    uint32_t unused14;
    float    unused18;
    math_matrix4x3 matrix;
};
_Static_assert(sizeof(struct object_part) == 76, "object_part must be 76 bytes");

/** @brief Object extra block. Original: object_extra. */
struct object_extra
{
    void    *next;
    void    *prev;
    void    *value;
    uint32_t flag;
    uint8_t  halCache[52];
};
_Static_assert(sizeof(struct object_extra) == 68, "object_extra must be 68 bytes");

/** @brief Sky/moon HOB instance. Original: object_simple_instance. */
struct object_simple_instance
{
    struct object_instance_hdr header;
    struct object_part part0;
    struct object_extra extra0;
};
_Static_assert(sizeof(struct object_simple_instance) == 156, "object_simple_instance must be 156 bytes");

/** @brief RGBA byte quad. Original: hal_color_rgba. */
struct hal_color_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");

/**
 * @brief HAL renderable mesh object (68 B). Original: hal_object.
 *
 * The first 0x44 bytes of a hob_meshdef0 have this layout. prev is the
 * previous link when the object sits on a doubly linked chain (sky segments),
 * but the HAL transparency lists use the same slot as a face pointer.
 */
struct hal_object
{
    struct hal_object *next;               /* +0x00 */
    struct hal_object *prev;               /* +0x04 */
    struct hal_object *indirectObject;     /* +0x08 */
    uint32_t           flags;              /* +0x0C */
    struct hal_light_node *lightList;      /* +0x10 */
    int                vertexCount;        /* +0x14 */
    int                normalCount;        /* +0x18 */
    float              distance;           /* +0x1C depth sort key */
    void              *meshGroupList;      /* +0x20 */
    void              *vertexBuffer;       /* +0x24 */
    void              *normalBuffer;       /* +0x28 */
    uint32_t           cacheFlags;         /* +0x2C */
    int                frameId;            /* +0x30 */
    void              *solidCmdList;       /* +0x34 */
    void              *transCmdList;       /* +0x38 */
    void              *cachedBlocks;       /* +0x3C */
    void              *cachedDrawList;     /* +0x40 */
};
_Static_assert(sizeof(struct hal_object) == 68, "hal_object must be 68 bytes");

/**
 * @brief HOB face header (12 B), common prefix of every face record.
 *        Original: hob_face_header.
 *
 * layoutWord (+4) packs block offsets in DWORDS from the face start: bits 0..5
 * UV pairs, 6..11 per-vertex normal indices, 12..17 colours, 18..23 vertex
 * indices, 24..29 face size.
 * The dword at +8 is reserved08 (always 0 in shipped models) in the low word
 * and the material index in the high word.
 */
struct hob_face_header
{
    uint32_t flags;           /* +0x00 bit 2 UV, bit 3 quad (4 verts else 3), bit 4 vertex colours */
    uint32_t layoutWord;      /* +0x04 packed block offsets (DWORDS), see above */
    uint16_t reserved08;      /* +0x08 */
    uint16_t materialIdx;     /* +0x0A */
};
_Static_assert(sizeof(struct hob_face_header) == 12, "hob_face_header must be 12 bytes");
_Static_assert(offsetof(struct hob_face_header, layoutWord) == 0x04, "hob_face_header.layoutWord at +0x04");
_Static_assert(offsetof(struct hob_face_header, materialIdx) == 0x0A, "hob_face_header.materialIdx at +0x0A");

/** @brief Screen clip rectangle. Original: hal_clip_rect. */
struct hal_clip_rect
{
    uint16_t left;
    uint16_t top;
    uint16_t right;
    uint16_t bottom;
};
_Static_assert(sizeof(struct hal_clip_rect) == 8, "hal_clip_rect must be 8 bytes");

/** @brief List of screen regions the HAL clears each frame. Original: hal_clip_region_list. */
struct hal_clip_region_list
{
    int                   count;
    struct hal_clip_rect *regions;
};
_Static_assert(sizeof(struct hal_clip_region_list) == 8, "hal_clip_region_list must be 8 bytes");

#include "hal/view.h"           /* struct hal_scene_view */

/**
 * @brief Active camera record (partial mirror; only @c matrix is read here).
 * Original: camera_state.
 */
struct camera_state
{
    uint16_t flagWord;
    uint16_t type;
    uint16_t subtype;
    uint16_t pad06;
    int      mode;
    int      viewport;
    math_vec3 pos;
    math_vec3 hpr;
    math_matrix4x3 matrix;
    uint8_t  _tail[0xF8 - 0x58];
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

/** @brief Message-object node. Original: message_object. */
struct message_object
{
    int   (__cdecl *callback)(struct message_object *, uint16_t, void *);
    void    *vars;                   /* +0x04 (sky per-instance sky_State) */
    int      unk08;
    struct object_instance_hdr *target; /* +0x0C */
    int      unk10;
    int16_t  param14;
    uint16_t Id;
    uint8_t  unk18;
    uint8_t  priority;
    uint8_t  dispatchDepth;
    uint8_t  nodeCount;
    uint16_t nodeIds[16];
};
_Static_assert(sizeof(struct message_object) == 60, "message_object must be 60 bytes");

/**
 * @brief MSG_EVENT_RENDER payload built by gameLoop_RunMissionLoop_46A3E4 (80 B).
 *        Original: game_mission_render_payload.
 *
 * The list members point at the per-viewport list head slots (a part is pushed
 * with next = *list, *list = part).
 */
struct game_mission_render_payload
{
    struct hal_scene_view          *camera;                /* +0x00 */
    void                       **renderListBackground;  /* +0x04 */
    void                       **renderListSecondary;   /* +0x08 */
    void                       **renderListCockpit;     /* +0x0C */
    void                       **renderListHud;         /* +0x10 */
    struct hal_clip_region_list *clipRegionList;        /* +0x14 */
    math_matrix4x3               cameraXform;           /* +0x18 */
    void                        *renderBucket;          /* +0x48 */
    int32_t                      field_4C;              /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 80, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, clipRegionList) == 0x14, "clipRegionList must be at +0x14");
_Static_assert(offsetof(struct game_mission_render_payload, cameraXform) == 0x18, "cameraXform must be at +0x18");

/* ================================================================== */
/*  sky-owned structures                                              */
/* ================================================================== */

/**
 * @brief Cloud tile quad: a HOB quad face with UVs and a tint (40 B).
 *        Original: sky_CloudQuadPacket.
 *
 * flags 0x8E (quad + UV + two unknown bits), layout word 0x0A0C9005 (size 40,
 * index offset 12, colour offset 36, UV offset 20).
 */
struct sky_CloudQuadPacket
{
    struct hob_face_header face;  /* +0x00 materialIdx = c_mat[template % 7] */
    uint16_t               idx[4];/* +0x0C 0, 3, 2, 1 */
    uint16_t               uv[8]; /* +0x14 Q4.12 (u, v) x 4 */
    struct hal_color_rgba  tint;  /* +0x24 */
};
_Static_assert(sizeof(struct sky_CloudQuadPacket) == 40, "sky_CloudQuadPacket must be 40 bytes");

/**
 * @brief One cloud layer (56 B). Original: sky_CloudLayer.
 */
struct sky_CloudLayer
{
    float   yOffset;          /* +0x00 5, -5, 15, -15 (Y points down) */
    float   scrollSpeed;      /* +0x04 1, 1, 0.5, 0.5 */
    float   scrollU;          /* +0x08 wrapped modulo 30 */
    float   scrollV;          /* +0x0C wrapped modulo 30 */
    float   lastCamX;         /* +0x10 */
    float   lastCamZ;         /* +0x14 */
    uint8_t tiles[16];        /* +0x18 4x4 tile types 0..6, 0xFF = not picked yet */
    uint8_t unused[16];       /* +0x28 never touched */
};
_Static_assert(sizeof(struct sky_CloudLayer) == 56, "sky_CloudLayer must be 56 bytes");

/**
 * @brief Taloraan cloud state (0x2690 = 9872 B), sky_State::cloudData.
 *        Original: sky_CloudState.
 */
struct sky_CloudState
{
    struct object_part        parts[50];          /* +0x0000 */
    struct hal_object         instMesh[50];       /* +0x0ED8 */
    struct hal_object         templMesh[14];      /* +0x1C20 */
    struct hob_face_chain_node prims[14];         /* +0x1FD8 */
    struct sky_CloudQuadPacket packets[14];       /* +0x20B8 */
    uint8_t                   unused22E8[604];    /* +0x22E8 never touched */
    uint16_t                 *c_mat;              /* +0x2544 tl_clouds material list */
    uint8_t                   slotOwner[50];      /* +0x2548 */
    uint8_t                   slotIndex[50];      /* +0x257A */
    uint8_t                   lastSlot;           /* +0x25AC */
    uint8_t                   pad25AD[3];         /* +0x25AD */
    struct sky_CloudLayer     layers[4];          /* +0x25B0 */
};
_Static_assert(sizeof(struct sky_CloudState) == 0x2690, "sky_CloudState must be 9872 bytes");
_Static_assert(offsetof(struct sky_CloudState, instMesh) == 0xED8, "instMesh must be at +0xED8");
_Static_assert(offsetof(struct sky_CloudState, templMesh) == 0x1C20, "templMesh must be at +0x1C20");
_Static_assert(offsetof(struct sky_CloudState, prims) == 0x1FD8, "prims must be at +0x1FD8");
_Static_assert(offsetof(struct sky_CloudState, packets) == 0x20B8, "packets must be at +0x20B8");
_Static_assert(offsetof(struct sky_CloudState, c_mat) == 0x2544, "c_mat must be at +0x2544");
_Static_assert(offsetof(struct sky_CloudState, slotOwner) == 0x2548, "slotOwner must be at +0x2548");
_Static_assert(offsetof(struct sky_CloudState, layers) == 0x25B0, "layers must be at +0x25B0");

/**
 * @brief Horizon skirt quad: a HOB quad face with per-vertex colours (36 B).
 *        Original: sky_HorizonQuadPacket.
 *
 * flags 0x98 (quad + vertex colours + bit 7), layout word 0x090C5000 (size 36,
 * index offset 12, colour offset 20).
 */
struct sky_HorizonQuadPacket
{
    struct hob_face_header face;           /* +0x00 */
    uint16_t               idx[4];         /* +0x0C 4n+3, 4n+2, 4n+1, 4n */
    struct hal_color_rgba  vertexColors[4];/* +0x14 v0, v1 = clear colour; v2, v3 = level sky colour */
};
_Static_assert(sizeof(struct sky_HorizonQuadPacket) == 36, "sky_HorizonQuadPacket must be 36 bytes");

/** @brief The four vertices of one horizon skirt quad (32 B). Original: sky_HorizonQuadVerts. */
struct sky_HorizonQuadVerts
{
    struct hob_vertex v[4];
};
_Static_assert(sizeof(struct sky_HorizonQuadVerts) == 32, "sky_HorizonQuadVerts must be 32 bytes");

/* ================================================================== */
/*  sky-owned per-instance state (0xD94 = 3476 B; message_object::vars) */
/* ================================================================== */

/**
 * @brief Per-level sky dome / cloud / moon state. Original: sky_State.
 *
 * segments[0..7] are the dome octants (copies of the dome model's meshdef0,
 * faces sorted by azimuth), segments[8..15] the horizon skirt of octant i - 8.
 * segPrims[i] is the primitive block of segment i; horizonPackets and
 * horizonVerts hold the generated skirt quads.
 */
struct sky_State
{
    uint32_t reserved00;               /* +0x00 zeroed on create, never read */
    float    domeScale;                /* +0x04 18.0, set every render */
    float    cameraYOffset;            /* +0x08 env skyScaleA (7.0 in the Corellia medal cutscene) */
    float    cameraYDivisor;           /* +0x0C env skyScaleB (1.5 in the Corellia medal cutscene) */
    float    horizonHeight;            /* +0x10 max dome-model Y over the quad faces / 256 */
    float    horizonRadius;            /* +0x14 max dome-model X over the quad faces / 256 */
    struct object_simple_instance *inst;       /* +0x18 */
    struct hal_object             segments[16];      /* +0x1C */
    struct hob_face_chain_node     segPrims[16];      /* +0x45C */
    struct sky_HorizonQuadPacket  horizonPackets[30];/* +0x55C */
    struct sky_HorizonQuadVerts   horizonVerts[30];  /* +0x994 */
    struct object_simple_instance *moons[2];   /* +0xD54 */
    int      moonCount;                /* +0xD5C */
    math_vec3 moonOffsets[2];          /* +0xD60 */
    float    moonScales[2];            /* +0xD78 */
    struct sky_CloudState *cloudData;  /* +0xD80 */
    math_vec3 sunDirCached;            /* +0xD84 */
    int      field868;                 /* +0xD90 */
};
_Static_assert(sizeof(struct sky_State) == 3476, "sky_State must be 3476 bytes");
_Static_assert(offsetof(struct sky_State, inst)           == 0x18,  "sky_State.inst must be at +0x18");
_Static_assert(offsetof(struct sky_State, segments)       == 0x1C,  "sky_State.segments must be at +0x1C");
_Static_assert(offsetof(struct sky_State, segPrims)       == 0x45C, "sky_State.segPrims must be at +0x45C");
_Static_assert(offsetof(struct sky_State, horizonPackets) == 0x55C, "sky_State.horizonPackets must be at +0x55C");
_Static_assert(offsetof(struct sky_State, horizonVerts)   == 0x994, "sky_State.horizonVerts must be at +0x994");
_Static_assert(offsetof(struct sky_State, moons)          == 0xD54, "sky_State.moons must be at +0xD54");
_Static_assert(offsetof(struct sky_State, cloudData)      == 0xD80, "sky_State.cloudData must be at +0xD80");
_Static_assert(offsetof(struct sky_State, sunDirCached)   == 0xD84, "sky_State.sunDirCached must be at +0xD84");

/* ================================================================== */
/*  sky-owned data globals (sky_globals.c)                            */
/* ================================================================== */

/** @brief Maximum pitch of each cloud layer in degrees (scaled by the camera pitch blend). */
extern float sky_CloudLayerTiltDeg_602230[4];

/** @brief Unit tile quad (+-0.5, Q8.8) in the XZ plane, the vertex buffer of every cloud mesh. */
extern struct hob_vertex sky_CloudTileQuad_602210[4];

/* sky-owned model/material/anchor-name literals (sky_globals.c). */
extern char SKY_602288[];
extern char SKY_6024D8[];
extern char SKY_HORIZON_6024DC[];
extern char GNRC_STUFF_TAT_SUN_PATH_602334[];
extern char TAT_SUN_602348[];
extern char TAT_SUN2_602394[];
extern char GNRC_STUFF_BARK_MOON_PATH_6023E4[];
extern char MOON_6023FC[];
extern char GNRC_STUFF_JADE_MOON_PATH_6022CC[];
extern char JADE_MOON_6022E4[];
extern char GNRC_STUFF_TL_CLOUDS_PATH_602480[];

/* sky-owned assertion source-file + condition-message constants. */
extern char SKY_C_602240[];
extern char SKY_C_60228C[];
extern char SKY_C_602350[];
extern char SKY_C_6023A0[];
extern char SKY_C_602404[];
extern char SKY_C_6022F0[];
extern char SKY_C_602448[];
extern char SKY_C_602498[];
extern char SKY_C_6024E8[];
extern char SKY_C_60252C[];
extern char SV_NEQ_NULL_60226C[];
extern char SV_INST_NEQ_NULL_6022B8[];
extern char SV_MOONS_0_NEQ_NULL_60237C[];
extern char SV_MOONS_1_NEQ_NULL_6023CC[];
extern char SV_MOONS_0_NEQ_NULL_602430[];
extern char SV_MOONS_0_NEQ_NULL_60231C[];
extern char CV_NEQ_NULL_602474[];
extern char CV_C_MAT_NEQ_NULL_6024C4[];
extern char PIE_FACES_I_NEQ_NULL_602514[];
extern char NF_NEQ_NULL_602558[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

/* Level-state block game_LevelState_704220 (game_level_state). */
#include "game/level_state.h"
extern uint8_t  game_CutsceneActive_7041CF;
extern uint8_t  game_CorelliaMedalCutscene_70426C[20];
extern int      game_levelId_704264;
/*
 * 0x703FA0..0x703FF7 is ONE 88-byte heightmap descriptor object, defined once
 * in world_globals.c as world_hmap_703FA0. The directional-light record
 * pointers live at its +0x48 (dirLights; only slot 0 is filled by the loader),
 * so 0x703FE8 is a field alias, not a separate global. sky.vcxproj carries no
 * world include path, so the layout is mirrored here and guarded by the
 * offsets below.
 */
struct world_HMapCell;
struct world_HMapTCacheEntry;

/** @brief RGB float triple. Original: world_RGBColor. */
struct world_RGBColor { float r; float g; float b; };

/**
 * @brief Heightmap light table entry (32 B). Original: world_HMapLightEntry.
 *
 * type 0 = directional light (vec is the normalised direction the light
 * TRAVELS; Y points down, so vec.y > 0), type 1 = positional light (vec is a
 * position, radius is set).
 */
struct world_HMapLightEntry
{
    struct world_RGBColor color;       /* +0x00 */
    uint8_t               type;        /* +0x0C */
    uint8_t               flipFlags;   /* +0x0D */
    uint8_t               coverageFlag;/* +0x0E */
    uint8_t               pad0F;       /* +0x0F */
    math_vec3             vec;         /* +0x10 */
    float                 radius;      /* +0x1C */
};
_Static_assert(sizeof(struct world_HMapLightEntry) == 32, "world_HMapLightEntry must be 32 bytes");
_Static_assert(offsetof(struct world_HMapLightEntry, vec) == 0x10, "world_HMapLightEntry.vec must be at +0x10");

/** @brief Terrain heightmap descriptor (88 B). Original: world_hmap. */
struct world_hmap
{
    uint16_t                     *words;             /* +0x00 */
    struct world_HMapCell        *cells;             /* +0x04 */
    uint16_t                     *omap;              /* +0x08 */
    struct world_HMapTCacheEntry *tcache;            /* +0x0C */
    float                         vScale;            /* +0x10 */
    float                         originXCached;     /* +0x14 */
    float                         vBias;             /* +0x18 */
    float                         originZCached;     /* +0x1C */
    float                         worldOriginX;      /* +0x20 */
    float                         worldMaxX;         /* +0x24 */
    float                         worldWidthM;       /* +0x28 */
    float                         worldOriginZ;      /* +0x2C */
    float                         worldMaxZ;         /* +0x30 */
    float                         worldHeightM;      /* +0x34 */
    uint16_t                      gridWidth;         /* +0x38 */
    uint16_t                      gridHeight;        /* +0x3A */
    struct world_RGBColor         ambientColor;      /* +0x3C */
    struct world_HMapLightEntry  *dirLights[4];      /* +0x48 */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, vScale)         == 0x10, "world_hmap.vScale must be at +0x10");
_Static_assert(offsetof(struct world_hmap, gridWidth)      == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, gridHeight)     == 0x3A, "world_hmap.gridHeight must be at +0x3A");
_Static_assert(offsetof(struct world_hmap, ambientColor)   == 0x3C, "world_hmap.ambientColor must be at +0x3C");
_Static_assert(offsetof(struct world_hmap, dirLights)      == 0x48, "world_hmap.dirLights must be at +0x48");

extern struct world_hmap world_hmap_703FA0;

extern struct hal_color_rgba world_ClearColor_703F88;
/**
 * @brief Viewport record (partial mirror; only @c activeCamera is read here).
 * Original: viewport_state (struct 937 owner).
 */
struct viewport_state
{
    uint8_t  activeFlag;               /* +0x00 */
    uint8_t  pad01[3];                 /* +0x01 */
    struct camera_state *activeCamera; /* +0x04 */
    uint8_t  _tail[292];             /* +0x08: opaque remainder to 300 B */             /* opaque remainder (unused here) */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

extern struct viewport_state viewport_States_705000[1];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int align);
void  __stdcall gsys_free_584960(void *p);

/* object */
void  __cdecl object_LoadModel_46FA6C(const char *name, int a2, char a3, int a4);
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
struct hob_object *__cdecl object_LookupSimpleModel_47136C(const char *name);
void  __cdecl object_SetFlags_471D89(struct object_instance_hdr *inst, int a2, unsigned int flags, int a4);
void  __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *inst);

/* hal / halHelper */
char  __fastcall hal_ClearCacheRef_56E960(struct hal_object *object);
uint16_t __fastcall hal_FindMaterialByName_569B00(const char *name);
uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName, const char *materialNamePrefix,
                                                    uint16_t *outMaterials, int16_t texFlagsOR, int groupSize,
                                                    int neededCount, int maxCount);

/* view */

/* app */
uint16_t __cdecl app_GetXResolution_46CA7A(void);
uint16_t __cdecl app_GetYResolution_46CA85(void);

/* game -- per-level sky-dome accessors (defined in game.lib, game_main.c). */
float        __cdecl game_GetLevelSkyCameraYOffset_46C9DA(void);
float        __cdecl game_GetLevelSkyCameraYDivisor_46C9EF(void);
unsigned int __cdecl game_GetLevelSkyDomeFlags_46C9B0(void);
unsigned int __cdecl game_GetLevelSkySkirtFlags_46C9C5(void);
void         __cdecl game_GetLevelHorizonColor_46CA4A(struct hal_color_rgba *color);
int          __cdecl game_GetLevelSkySkirtDepth_46CA64(void);

#ifdef __cplusplus
}
#endif
