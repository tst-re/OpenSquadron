#pragma once

/**
 * @file l3d.h
 * @brief Public API for l3d.lib -- level-3D geometry: level-data load,
 *        named-box hash lookup, spline-node raycast, spatial-hash grid,
 *        and camera-range visibility culling.
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include <stdint.h>

#include "math/types.h"
#include "message/message.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Level-object class/type code (l3d_object record field 0).
 *
 * 16-bit field width in the binary.
 *
 * @details
 * This is a single type-code space shared by all five `dat` entity arrays
 * (objects, auxObjects, groups, boxes, splines), not just the object array --
 * `OBJTYPE_SOUND_BOX`, `OBJTYPE_TRIGGER` and `OBJTYPE_GENERATOR` were always
 * codes for non-object kinds.
 *
 * Every code below was observed in the 20 shipped `dat` files. The census
 * walked 5698 of 5700 records (the two skipped carry an inconsistent header
 * index and are tracked separately). Codes recovered from that census carry
 * their evidence in a trailing comment; codes whose records are anonymous
 * keep a `_UNK_` placeholder rather than a guessed role, per the project
 * naming rule.
 */
enum l3d_object_type
{
    OBJTYPE_NONE             = 0x0,
    /* Player spawn + play-area bounds. Exactly one per level, always named
       "player_StartPosition"; read by craft_PlaceAtSpawnPoint via
       l3d_FindBoxByName_4CBA48, which also derives craft_PlayArea{Min,Max}
       {X,Y,Z} from its spawnXZMargin / spawnYFloor / spawnYCeiling. */
    OBJTYPE_PLAYER_START     = 0x1,
    /* Gated respawn point. 247 records, all named "Restart_NN"; selected by
       craft_FindNearestStartPosBox_40EAEA, which scans for type == 2 and
       honours the record's mission flag/counter gate. */
    OBJTYPE_RESTART_POINT    = 0x2,
    /* Spline path group (kind 3). 695 records named "convoy<N>",
       "*_Spline_NN", "Wingman_Spline_NN". */
    OBJTYPE_SPLINE_GROUP     = 0x3,
    /* Terrain LOD regions (kind 6), consumed at load by
       world_MarkRegionHalfStep_4D4E2B / _MarkRegionSmooth_4D4C90. Names are
       "LOD_box*" / "LOD_High_*" and "LOD_Low_*" respectively. */
    OBJTYPE_LOD_HIGH_REGION  = 0x4,
    OBJTYPE_LOD_LOW_REGION   = 0x5,
    OBJTYPE_TIE_FIGHTER      = 0xC,
    OBJTYPE_GUN_TURRET       = 0xD,
    OBJTYPE_PROBE_DROID      = 0xE,
    OBJTYPE_ATAT             = 0xF,
    OBJTYPE_SOUND_BOX        = 0x10,
    /* Spline-kind spawn/formation marker. 30 records named
       "For_<slot>_<unit>", e.g. "For_A1_Probe_Droid". Role inferred from
       naming only -- LIKELY, not verified against a consumer. */
    OBJTYPE_FORMATION_POINT  = 0x11,
    OBJTYPE_TIE_INTERCEPTOR  = 0x12,
    OBJTYPE_TIE_BOMBER       = 0x13,
    OBJTYPE_DEST_BUILDING    = 0x14,
    /* Named zone volumes. 0x16 is a kind-6 corner-anchored volume (names end
       in "_BOX"); 0x17 is a kind-7 sphere (names end in "_SPHERE"). Role
       inferred from naming + record shape -- LIKELY. */
    OBJTYPE_ZONE_VOLUME      = 0x16,
    OBJTYPE_ZONE_SPHERE      = 0x17,
    OBJTYPE_TRIGGER          = 0x18,
    OBJTYPE_GENERATOR        = 0x19,
    /* Anonymous kind-7 spline-node payloads. 630 records across these codes,
       none named, none yet attributed to a consumer. Placeholder names on
       purpose -- do not guess a role. */
    OBJTYPE_UNK_NODE_1A      = 0x1A,
    OBJTYPE_UNK_NODE_1B      = 0x1B,
    OBJTYPE_UNK_NODE_1C      = 0x1C,
    OBJTYPE_MISSILE_TURRET   = 0x1E,
    OBJTYPE_ATST             = 0x1F,
    OBJTYPE_UNK_NODE_20      = 0x20,
    OBJTYPE_YACHT            = 0x21,
    OBJTYPE_UNK_NODE_22      = 0x22,
    OBJTYPE_UNK_NODE_23      = 0x23,
    OBJTYPE_SHUTTLE          = 0x24,
    OBJTYPE_TANK_DROID       = 0x25,
    /* Camera placement marker. 47 records named "Camera_NN" /
       "CameraPosition_NN". */
    OBJTYPE_CAMERA_POINT     = 0x26,
    OBJTYPE_WINGMAN          = 0x27,
    OBJTYPE_MEGA_TURRET      = 0x28,
    OBJTYPE_TIE_D            = 0x29,
    OBJTYPE_RADAR_DISH       = 0x2A,
    OBJTYPE_REBEL_TRANSPORT  = 0x2B,
    OBJTYPE_HEAVY_SHUTTLE    = 0x2C,
    OBJTYPE_CARGO            = 0x2D,
    OBJTYPE_REBEL_COMBAT     = 0x2E,
    OBJTYPE_TRAIN_CAR_A      = 0x2F,
    OBJTYPE_TRAIN_CAR_B      = 0x30,
    OBJTYPE_TRAIN_CAR_C      = 0x31,
    OBJTYPE_SHIELD           = 0x32,
    OBJTYPE_TRAIN_PILOT      = 0x33,
    OBJTYPE_REBEL_TRAIN_A    = 0x34,
    OBJTYPE_REBEL_TRAIN_B    = 0x35,
    OBJTYPE_REBEL_TRAIN_PILOT= 0x36,
    OBJTYPE_WORLD_DEVASTATOR = 0x37,
    /* Anonymous kind-6 spawned volume. 35 records, nameOffset == 0, all
       carrying flags bit 0x80 ("instantiate as a live object"). */
    OBJTYPE_UNK_VOLUME_39    = 0x39,
    /* Kind-7 radar registration volume, consumed by radar_RegisterBox_47798F.
       109 records, all anonymous. LIKELY. */
    OBJTYPE_RADAR_REGION     = 0x3A,
    OBJTYPE_STORM_TROOPER    = 0x3B,
    OBJTYPE_REBEL_PILOT      = 0x3C,
    OBJTYPE_CIVILIAN         = 0x3D,
    OBJTYPE_ASSAULT_BOAT     = 0x3E,
    OBJTYPE_SKIMMER          = 0x40,
    OBJTYPE_REBEL_TURRET     = 0x41,
    OBJTYPE_TALORAAN_TURRET  = 0x42,
    OBJTYPE_CLOUD_CAR        = 0x43,
    OBJTYPE_LANDING_PLATFORM = 0x44,
    OBJTYPE_INVALID_45       = 0x45,
    OBJTYPE_GENERIC_VEHICLE  = 0x46,
    OBJTYPE_ATPT             = 0x47,
    OBJTYPE_BOSS_SHUTTLE     = 0x48,
    /* World Devastator weapon mount. 5 records named
       "world_devastator_gun_instance*" / "world_devastator_turret". */
    OBJTYPE_WD_GUN_MOUNT     = 0x49,
    OBJTYPE_POWER_GENERATOR  = 0x4A,
    OBJTYPE_NONDESTRUCT_4B   = 0x4B,
    OBJTYPE_TECH_ITEM        = 0x4C,
    OBJTYPE_RAPTOR           = 0x4D,
    OBJTYPE_UNK_NODE_4E      = 0x4E,
    OBJTYPE_NONDESTRUCT_4F   = 0x4F,
    OBJTYPE_BLACKGUARD       = 0x50,
    /* Kind-2 auxiliary ambient emitter. 40 records, all in lv.d (Sullust),
       all named "LavaFart<NN>". 44 B fixed record. */
    OBJTYPE_AMBIENT_EMITTER  = 0x51,
    OBJTYPE_MARKER_52        = 0x52,
};

/** @brief Wingman craft type (l3d_object trailing field). */
enum l3d_wingman_type
{
    WINGMAN_XWING   = 0x0,
    WINGMAN_YWING   = 0x1,
    WINGMAN_AWING   = 0x2,
    WINGMAN_VWING   = 0x3,
    WINGMAN_SPEEDER = 0x4,
    WINGMAN_FALCON  = 0x5,
    WINGMAN_TIE     = 0x6,
    WINGMAN_T16     = 0x7,
};

/** @brief Level-object flag/counter gate (script event trigger). 12 bytes. */
struct l3d_object_gate
{
    int flagId;
    int counterId;
    int counterThreshold;
};
_Static_assert(sizeof(struct l3d_object_gate) == 12, "l3d_object_gate must be 12 bytes");

/** @brief Spline-node event effect (counter/flag mutation). 16 bytes. */
struct l3d_node_effect
{
    int     counterId;
    int     counterDelta;
    int     flagId;
    uint32_t flagValue;   /* +0xC: assert reads the dword, the store writes the low byte */
};
_Static_assert(sizeof(struct l3d_node_effect) == 16, "l3d_node_effect must be 16 bytes");

/** @brief Bucket entry of the level name hash: 8 bytes. */
struct l3d_hash_entry
{
    void       *record;   /* entity record; -1 ends a bucket's run */
    const char *name;     /* the record's name (absolute pointer) */
};
_Static_assert(sizeof(struct l3d_hash_entry) == 8, "l3d_hash_entry must be 8 bytes");

/**
 * @brief Box / trigger-volume record, common part (60 bytes).
 *
 * The box occupies [minCorner, minCorner + size] in world space. Sound boxes
 * (type 0x10) and generators carry a longer type payload behind it.
 */
struct l3d_box_record
{
    uint16_t          typeCode;
    uint16_t          kind;           /* 6 */
    uint16_t          index;
    uint16_t          spawnedMsgId;   /* runtime; 0xFFFF when named and not spawned */
    unsigned int      recordSize;
    char             *name;           /* absolute after load; NULL = unnamed */
    struct math_vec3  minCorner;
    struct math_vec3  eulerXYZ;
    struct math_vec3  size;
    unsigned int      flags;          /* bit 7: spawn as a live object */
    unsigned int      reserved;
};
_Static_assert(sizeof(struct l3d_box_record) == 60, "l3d_box_record must be 60 bytes");

/** @brief Ambient emitter record (kind 2), 32 bytes before the name string. */
struct l3d_aux_object
{
    uint16_t          type;
    uint16_t          kind;           /* 2 */
    uint16_t          index;
    uint16_t          runtimeId;
    unsigned int      recordSize;
    char             *name;
    struct math_vec3  position;
    unsigned int      kindParam;
};
_Static_assert(sizeof(struct l3d_aux_object) == 32, "l3d_aux_object must be 32 bytes");

/** @brief Closed control-point path (kind 3), fixed part (52 bytes). */
struct l3d_group
{
    uint16_t          type;
    uint16_t          kind;           /* 3 */
    uint16_t          index;
    uint16_t          runtimeId;
    unsigned int      recordSize;
    char             *name;
    struct math_vec3  origin;
    unsigned int      numPoints;
    struct math_vec3 *points;         /* absolute after load */
    float             pathLength;
    unsigned int      numAttachments;
    void             *attachments;    /* absolute after load */
    unsigned int      flags;
};
_Static_assert(sizeof(struct l3d_group) == 52, "l3d_group must be 52 bytes");

/**
 * @brief Parsed level placement payload (L3DP). Head of the level data.
 *
 * All *offsets* in the on-disk payload are relocated to absolute pointers
 * at load time by @ref l3d_LoadLevelData_4CAB56.
 */
struct l3d_LevelData
{
    int                      numObjects;
    struct l3d_object      **objects;
    uint8_t                  reserved08[8];
    int                      numAuxObjects;
    struct l3d_aux_object  **auxObjects;
    int                      numGroups;
    struct l3d_group       **groups;
    uint8_t                  reserved20[16];
    int                      numBoxes;
    struct l3d_box_record  **boxes;
    int                      numSplines;
    struct l3d_spline_node **splines;
    unsigned int             hashRegionSize;
    struct l3d_hash_entry  **hashBuckets;   /* 256 buckets */
};
_Static_assert(sizeof(struct l3d_LevelData) == 72, "l3d_LevelData must be 72 bytes");

/** @brief Level placement object record. */
struct l3d_object
{
    uint16_t                type;          /* enum l3d_object_type width */
    uint16_t                kind;          /* 0 */
    uint16_t                index;
    uint16_t                objectId;      /* runtime; 0xFFFF when named */
    unsigned int            recordSize;
    char                   *name;          /* absolute after load; NULL = unnamed */
    struct math_vec3        spawnPosition;
    struct math_vec3        spawnEulerXYZ;
    struct math_vec3        scaleXYZ;
    /* +0x34: for a record that carries the eventTriggerNodes list (u16[12],
     * ends at 0xFFFF) these 24 bytes are that list; type 0x19 reads its spawn
     * gate here. */
    struct l3d_object_gate  genGate;
    void                   *genSpawnExt;
    unsigned int            unk44;
    unsigned int            unk48;
    unsigned int            flags;         /* bit 1: instanceName is a key (no relocation), bit 2: keep out of the grid */
    unsigned int            runtimeData;
    unsigned int            aiInitParamCache;
    unsigned int            ionShieldMax;
    char                   *instanceName;  /* model name; absolute after load unless flags bit 1 */
    struct l3d_object_gate  gate;
    void                   *staticPlacementExt;
    int                     shieldHardened;
    uint8_t                 gap_74[20];
    void                   *dynamicPlacementExt;
    uint32_t                wingmanType;   /* enum l3d_wingman_type width */
};
_Static_assert(sizeof(struct l3d_object) == 144, "l3d_object must be 144 bytes");

/** @brief Spline node record (waypoint / event / generator point). */
struct l3d_spline_node
{
    uint16_t                type;
    uint16_t                kind;          /* 7 */
    uint16_t                index;
    uint16_t                runtimeId;
    unsigned int            recordSize;
    char                   *name;
    struct math_vec3        position;
    float                   radius;        /* trigger sphere radius */
    unsigned int            flags;         /* bit 2: keep out of the grid */
    unsigned int            reserved24;
    struct l3d_object_gate  gate;
    unsigned int            xzOnlyMetric;
    struct l3d_node_effect  effects[3];
};
_Static_assert(sizeof(struct l3d_spline_node) == 104, "l3d_spline_node must be 104 bytes");

/**
 * @brief Vars block (128-byte message slot) of l3d_ObjectMessageHandler_4CC0FC.
 *
 * glow is the sfxHolger glow-anchor record (56 bytes); its first byte is
 * typeAndFlags, 0xFF meaning "no glow".
 */
struct l3d_object_vars
{
    struct object_simple_instance *instance;
    struct l3d_object             *def;
    struct math_vec3               position;
    uint8_t                        reserved14[36];
    int                            offscreenTicks;
    float                          cullRadius;
    uint8_t                        glow[56];
};
_Static_assert(sizeof(struct l3d_object_vars) == 120, "l3d_object_vars must be 120 bytes");

/** @brief Named route/control box record (hash-table entity). */
struct l3d_routeBox
{
    char                header[16];
    struct math_vec3    origin;     /* +0x10 route origin (offset added to spline points) */
    int                 gridWidth;
    int                 gridHeight;
    char                reserved24[28];
    float               scalar40;
    float               scalar44;
};
_Static_assert(sizeof(struct l3d_routeBox) == 72, "l3d_routeBox must be 72 bytes");

/* ------------------------------------------------------------------ */
/*  API                                                               */
/* ------------------------------------------------------------------ */

/** @brief Set while an EXTRP (extro) cutscene plays. Original: l3d_CutsceneExtrpFlag_704200 (l3d_state.c). */
extern uint8_t l3d_CutsceneExtrpFlag_704200;

/**
 * @brief Map a level-object type code to its default model (HOB) key name.
 * @param typeCode Level-object type/class code.
 * @return Pointer to a static model-key string, or NULL if the type has no default model.
 */
char *__cdecl l3d_GetDefaultModelKeyForType_432C4B(char typeCode);
/**
 * @brief Insert an object into the l3d spatial-hash grid at its world XZ.
 * @param object Entity pointer stored in node.value.
 * @param position World-space XZ position; .y is ignored.
 * @details Quantises (position->x, position->z) to a 4-unit grid cell using l3d_GridOriginX_704044 /
 *          l3d_GridOriginZ_704048; clamps to [0, GridWidth) x [0, GridHeight). Pops a free node from
 *          the shared map-node pool (world_CurrentMapNode_703DCC freelist), tags kind = 3 (l3d object
 *          kind), records the cell index in cellIndex, stores the entity pointer, and links the node at
 *          the head of the cell chain. On free-list exhaustion, panics via hal_DrawDebugString_56F5C0.
 */
void  __cdecl l3d_InsertObjectIntoGrid_4CA9D0(void *object, struct math_vec3 *position);
/**
 * @brief Load a level's entity placement file (`<path>/dat`), relocate it, build the spatial grid and
 *        load the level's model packages.
 * @param path Level resource directory.
 * @return The relocated data in precache mode; otherwise 0.
 *
 * Original: l3d.c
 */
void *__cdecl l3d_LoadLevelData_4CAB56(const char *path);
/**
 * @brief Release the currently-loaded level placement data.
 * @details Frees the non-grid object pool, the parsed l3d_LevelData_704040 payload, and the per-cell
 *          head index. Pairs with @ref l3d_LoadLevelData_4CAB56.
 */
void  __cdecl l3d_FreeLevelData_4CBA16(void);
/**
 * @brief Look up a named L3DP entity in the active level's hash table.
 * @param name Null-terminated entity name.
 * @return Entity pointer, or 0 if not found.
 * @details Thin wrapper over @ref l3d_HashTableLookup_4CBA60 that supplies l3d_LevelData_704040 as the
 *          level handle. The underlying hash bucket can resolve to any of the 5 entity arrays (objects
 *          / auxObjects / groups / boxes / splines) per its entry-type code.
 */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
/**
 * @brief Resolve a name to an entity record through the level's 256-bucket name hash.
 * @param level Level data (l3d_LevelData_704040).
 * @param name Entity name.
 * @return The entity record (absolute pointer), or 0 on a miss.
 * @details Hash: h = 0xFF; for each char c: h = (uint8)(c + 33 * h). The bucket level->hashBuckets[h]
 *          is NULL or a run of l3d_hash_entry {record, name} terminated by record == -1; the entries
 *          are compared linearly with a case-sensitive character compare (the characters are read as
 *          signed char); the first match wins. Unnamed records are not in the hash.
 */
void *__cdecl l3d_HashTableLookup_4CBA60(struct l3d_LevelData *level, const char *name);
/**
 * @brief Look up a named box and read its w/h/area-scalar fields.
 * @param level Active level data.
 * @param outDims Output triple (w, h, 12*w+h); may be NULL.
 * @param name Box name.
 * @return Box pointer on hit, 0 on miss.
 * @details On hit, writes outDims[0] = box.gridWidth, outDims[1] = box.gridHeight, outDims[2] = 12*w +
 *          h (a packed cell-area scalar). outDims may be NULL to probe existence only.
 */
struct l3d_routeBox *__cdecl l3d_QueryBoxDimensions_4CBB36(struct l3d_LevelData *level, int *outDims, const char *name);
/**
 * @brief Run the per-frame spatial cull from the active camera position.
 * @details Picks the cull origin based on the l3d_VisibilityFlags_704D24 bit 3: set -> use
 *          l3d_AltCameraPos_704060 (debug / fallback view) clear -> use
 *          world_GetCraftPositionVec_4D9D30(0) (live game camera) then delegates to @ref
 *          l3d_CullObjectsForView_4CBBCC.
 */
void  __cdecl l3d_CullForActiveCamera_4CBB8E(void);
/**
 * @brief Per-frame spatial cull of grid + non-grid objects against viewPos.
 * @param viewPos World-space cull origin (only x and z used).
 * @details Walks an up-to-21x21 cell window of the spatial grid centered on viewPos (in 4-unit cell
 *          units, +/-10 cells, clamped to grid bounds). For each grid-linked object (map_node.kind ==
 *          3) that passes @ref l3d_IsWithin12CellRadius_4CC0A3 (and
 *          worldObjects_ShouldSpawnObject_4C1435 outside cutscene-mode), the node is unlinked, the
 *          object is spawned/hidden via worldObjects_SpawnObject_4C0CB6, and the node is returned to
 *          the world_CurrentMapNode_703DCC free list. Then sweeps the non-grid pool with the same
 *          predicate.
 */
void  __cdecl l3d_CullObjectsForView_4CBBCC(const struct math_vec3 *viewPos);
/**
 * @brief Test whether worldPos is within proximity of the active camera.
 * @param worldPos World-space target position.
 * @return TRUE if within radius.
 * @details Under game_CutsceneActive_7041CF, uses cutscene_GetActiveViewPos_42A0A8; otherwise picks
 *          l3d_AltCameraPos_704060 when visibility bit 3 is set, else the live craft position. Final
 *          test is @ref l3d_IsWithin12CellRadius_4CC0A3.
 */
int   __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(struct math_vec3 *worldPos);
/**
 * @brief Test (cameraPos, targetPos) within a 48-world-unit XZ radius.
 * @param cameraPos World-space camera position.
 * @param targetPos World-space target position.
 * @return TRUE if within radius.
 * @details Computes (dx/4)^2 + (dz/4)^2 <= 144.00002 (12^2 grid cells of 4 world units each). Y
 *          component ignored.
 */
int   __cdecl l3d_IsWithin12CellRadius_4CC0A3(const struct math_vec3 *cameraPos, const struct math_vec3 *targetPos);
/**
 * @brief Default message handler for level objects spawned from a placement record.
 * @param self Owning message object.
 * @param eventType Event code.
 * @param data Event payload, see the file comment.
 * @return 1, or 0 when INIT cannot allocate the model.
 * @details INIT allocates the render instance for the record's model, locks it, copies the position,
 *          builds the instance matrix (rotation X, Y, Z, scale, translation) and joins message group
 *          10. The largest scale component sets bit 0x400 (Y largest) or 0x800 (Z largest) of the
 *          instance flag word and, times the model's bounding radius, gives the cull radius. DESTROY
 *          puts the placement record back into the spatial grid so it can respawn. TICK counts ticks
 *          outside the camera range and destroys the object after 20.
 */
int   __cdecl l3d_ObjectMessageHandler_4CC0FC(struct message_object *self, enum message_event_type eventType, void *data);
/**
 * @brief T-parameterized walk over a -1-terminated spline-node ref list, toggling each ref's cached
 *        inside/outside bit (0x8000) when the advanced point crosses the node's radius boundary.
 * @param origin 12-float spline origin record (pos +0..+8, dir +9..+11).
 * @param t Parameter for the position advance.
 * @param splineNodeRefs In/out array; terminator 0xFFFF.
 * @return Always 0.
 * @details For each ref (terminated by 0xFFFF): looks up the spline node at splines[ref & 0xFFF],
 *          computes the squared distance from the advanced point (origin + t * origin->dir) to the node
 *          center, using an XZ-only metric when ref bit 0x4000 is set, else full XYZ; compares against
 *          radius^2 with a 0.01 hysteresis band. Node types 0x18/0x19 additionally fire
 *          worldObjects_ApplySplineNodeEvent_4C17FD on transitions.
 */
int   __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);
/**
 * @brief Build the lists that link event / generator spline nodes to the boxes they trigger, at level
 *        load.
 * @param splineList Spline nodes of the level.
 * @param splineCount Number of nodes.
 *
 * Original: l3d.c
 */
void  __cdecl l3d_LinkSplinesToBoxes_4CC6F5(struct l3d_spline_node **splineList, int splineCount);

#ifdef __cplusplus
}
#endif
