#ifndef SCOUNDREL_API_PARTICLE_H
#define SCOUNDREL_API_PARTICLE_H

/**
 * @file scoundrel_api_particle.h
 * @brief scoundrel_api particle group (ported from the obsolete particle_bridge.dll): a headless host for the ported
 *        particle module (src/libs/particle) driven from the C# editor.
 *
 * The DLL compiles particle_core.c and particle_emitter.c unchanged, links the
 * real message, math and diag libraries and replaces the HAL / resource /
 * frustum / gsys dependencies with local definitions
 * (particle_bridge_stubs.c). Every emitter is a real message object running
 * particle_HandleEmitterMessage_473545; @ref scoundrel_particle_Step sends it the same
 * MSG_EVENT_TICK and MSG_EVENT_RENDER pings the mission loop sends to message
 * group 10.
 *
 * All structs below are packed (1-byte alignment) plain data so the managed
 * side can mirror them with LayoutKind.Sequential, Pack = 1. Pointers never
 * cross the boundary: sprite frames and palette entries are addressed by
 * index.
 *
 * Sprite frames: one material index space covers every loaded material set,
 * in load order, as the HAL numbers its materials. Set PB_MATERIAL_SET_PART_SPR
 * (particle_MaterialList_704CC4, loaded by particle_Init) starts at 0; set
 * PB_MATERIAL_SET_EXPLO2 (the explo2_IMGS frames explosions_Init loads into
 * explosions_Explo2Mats_704120) follows it, see @ref scoundrel_particle_GetMaterialSetBase.
 * Material handles equal their index, so PbEmitterParams.spriteFrameFirst =
 * base + k selects element k of that set's frame array, and
 * PbSprite.materialIndex names the drawn material in the same space. A frame
 * range must lie inside one set.
 *
 * Palette entries: 0..255 address part_pal (particle_ColorPalette_704CC8).
 * Index PB_CUSTOM_PALETTE_BASE + slot * PB_CUSTOM_PALETTE_STRIDE + k addresses
 * entry k of a caller-supplied ramp (@ref scoundrel_particle_SetCustomPalette), standing in
 * for the run-time palettes some producers pass (cutscene_FireColors_646800,
 * explosions_PaletteWater_704080, explosions_PaletteGround_7040E0).
 *
 * Every function returns PB_OK (0) or a negative PB_ERR_* code unless
 * documented otherwise; @ref scoundrel_particle_LastError describes the most recent failure.
 * The bridge keeps global state and is not thread-safe. The particle code uses
 * the CRT rand(), whose state is per thread in the MSVC CRT: seed and step on
 * the same thread for reproducible runs.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PB_API SCOUNDREL_API_EXPORT

/* ------------------------------------------------------------------ */
/*  Result codes                                                       */
/* ------------------------------------------------------------------ */

#define PB_OK               0
#define PB_ERR_ARG        (-1)  /**< NULL pointer or malformed argument. */
#define PB_ERR_STATE      (-2)  /**< Bridge not initialised, or faulted by an engine assert. */
#define PB_ERR_FATAL      (-3)  /**< An engine invariant (gsys_ReportFatalAssert) fired during this call. */
#define PB_ERR_IO         (-4)  /**< A resource file could not be read. */
#define PB_ERR_RANGE      (-5)  /**< Sprite-frame / palette index range outside the loaded data. */
#define PB_ERR_DEAD       (-6)  /**< The emitter id does not name a live emitter. */
#define PB_ERR_UNSUPPORTED (-7) /**< PARTICLE_FLAG_CHILD_OBJECTS (0x40): child handlers cannot cross the ABI. */
#define PB_ERR_FULL       (-8)  /**< The target object cannot take another subscriber. */

/** Number of slots in the engine's particle pool. */
#define PB_POOL_SIZE 128
/** Number of entries in part_pal. */
#define PB_PALETTE_SIZE 256

/** Material set: the part_spr list (particle_MaterialList_704CC4). */
#define PB_MATERIAL_SET_PART_SPR 0
/** Material set: the explo2_IMGS frames (explosions_Explo2Mats_704120). */
#define PB_MATERIAL_SET_EXPLO2   1
/** Number of material sets. */
#define PB_MATERIAL_SET_COUNT    2
/** Entries of explosions_Explo2Mats_704120 (the caller buffer explosions_Init passes). */
#define PB_EXPLO2_CAPACITY       32

/** Palette index of custom slot 0, entry 0 (first index past part_pal). */
#define PB_CUSTOM_PALETTE_BASE   PB_PALETTE_SIZE
/** Number of custom palette slots. */
#define PB_CUSTOM_PALETTE_SLOTS  8
/** Palette indices reserved per custom slot. */
#define PB_CUSTOM_PALETTE_STRIDE 64
/**
 * Largest custom ramp. The last entry of a slot is never written, so the read
 * one past a full-length ramp (the colour cursor is not clamped) stays inside
 * the slot and sees zero.
 */
#define PB_CUSTOM_PALETTE_MAX    (PB_CUSTOM_PALETTE_STRIDE - 1)

#pragma pack(push, 1)

/** @brief 3-component float vector (12 bytes). */
typedef struct PbVec3
{
    float x; /**< +0. */
    float y; /**< +4. */
    float z; /**< +8. */
} PbVec3;

/**
 * @brief Pose of the synthetic target or of a spawn origin (48 bytes).
 *        Same layout as the engine's math_pose.
 */
typedef struct PbPose
{
    PbVec3 position; /**< +0x00: world position. */
    PbVec3 axisX;    /**< +0x0C: forward axis. */
    PbVec3 axisY;    /**< +0x18: up axis (the world is Y-down). */
    PbVec3 velocity; /**< +0x24: not read by the particle code. */
} PbPose;

/**
 * @brief Emitter configuration (120 bytes): every particle_emitter_init field
 *        except childHandler, with the two array pointers replaced by indices.
 */
typedef struct PbEmitterParams
{
    float    visRadius;            /**< +0x00: frustum-test radius (the bridge treats everything as visible). */
    PbVec3   pos;                  /**< +0x04: emitter world position. */
    PbVec3   baseVel;              /**< +0x10: particle velocity before spread (quarter scale). */
    float    velRandomness;        /**< +0x1C: speed scale 1 +- velRandomness/2. */
    PbVec3   axisX;                /**< +0x20: forward axis. */
    PbVec3   axisSide;             /**< +0x2C: cross(forward, up). */
    float    spawnDiscRadius;      /**< +0x38: radial spawn scatter (quarter scale). */
    int16_t  axisXSpreadDeg;       /**< +0x3C: spread about axisX in degrees. */
    int16_t  axisSideSpreadDeg;    /**< +0x3E: spread about axisSide in degrees. */
    float    spawnRate;            /**< +0x40: particles per second. */
    float    spawnRateRandom;      /**< +0x44: extra rate, up to this value. */
    float    spawnRateDecay;       /**< +0x48: rate decrease per second. */
    float    particleLifetime;     /**< +0x4C: seconds. */
    float    particleLifetimeRand; /**< +0x50: extra lifetime, up to this value. */
    float    drag;                 /**< +0x54: fraction removed from each frame's displacement. */
    float    reserved58;           /**< +0x58: copied, never read by the engine. */
    float    reserved5C;           /**< +0x5C: copied, never read by the engine. */
    int32_t  spriteFrameFirst;     /**< +0x60: material index of frame 0 (set base + element of that set's frame array). */
    int32_t  colorPaletteFirst;    /**< +0x64: palette index of colour frame 0 (part_pal or a custom slot), -1 = none. */
    uint8_t  spriteFrameCount;     /**< +0x68: sprite frames (0 or 1 = static). */
    uint8_t  colorAnimFrameCount;  /**< +0x69: colour frames (0 = no vertex colour). */
    uint16_t spriteFrameRate;      /**< +0x6A: 8.8 frames per second (flags 0x10 / 0x20). */
    uint16_t baseSize;             /**< +0x6C: 8.8 start size. */
    uint16_t endSize;              /**< +0x6E: 8.8 end size (0 = constant). */
    uint16_t particleCountdown;    /**< +0x70: particles before burn-out (0 = unlimited). */
    uint16_t flags;                /**< +0x72: particle_emitter_flags. */
    uint32_t halObjectFlags;       /**< +0x74: HAL object flags (the engine ORs 0x40000000). */
} PbEmitterParams;

/** @brief Force applied to an emitter's particles (36 bytes); see particle_action_block. */
typedef struct PbActionBlock
{
    PbVec3  center;       /**< +0x00: attractor centre (world). */
    PbVec3  accel;        /**< +0x0C: acceleration. */
    float   radiusSq;     /**< +0x18: squared radius of a local block. */
    float   pullStrength; /**< +0x1C: pull toward the centre. */
    int32_t isLocal;      /**< +0x20: 0 = uniform acceleration, else local attractor. */
} PbActionBlock;

/**
 * @brief One sprite exactly as the HAL would draw it (44 bytes).
 *
 * world = sceneNode.localTransform * (posX / 256, posY / 256, posZ / 256),
 * where localTransform is the identity with translation init.pos (written by
 * the emitter's MSG_EVENT_RENDER after any target move) and posX/Y/Z are the
 * packed int16 values TickList wrote (ftol(pos * 1024)). The particle
 * simulation runs at quarter scale, so a particle is drawn four times its
 * simulated offset from the emitter. width / height are the billboard
 * extents in world units, centred on the point (the HAL quad builder applies
 * no matrix scale to them).
 */
typedef struct PbSprite
{
    float    worldX;        /**< +0x00. */
    float    worldY;        /**< +0x04. */
    float    worldZ;        /**< +0x08. */
    float    width;         /**< +0x0C. */
    float    height;        /**< +0x10. */
    uint8_t  r;             /**< +0x14: hal_sprite_node.color (0 when vertexColor is 0). */
    uint8_t  g;             /**< +0x15. */
    uint8_t  b;             /**< +0x16. */
    uint8_t  a;             /**< +0x17. */
    uint16_t materialIndex; /**< +0x18: material index (part_spr from 0, explo2 from its set base). */
    uint16_t flags;         /**< +0x1A: hal_sprite_flags (0x100 translucent, 0x200 vertex colour, 0x1C00 UV bits). */
    int16_t  rawPosX;       /**< +0x1C: packed 8.8 position as stored in the sprite node. */
    int16_t  rawPosY;       /**< +0x1E. */
    int16_t  rawPosZ;       /**< +0x20. */
    uint16_t emitterId;     /**< +0x22: owning emitter's message object id. */
    uint16_t slotIndex;     /**< +0x24: particle pool slot. */
    uint8_t  vertexColor;   /**< +0x26: 1 when flags has HAL_SPRITE_VERTEX_COLOR. */
    uint8_t  translucent;   /**< +0x27: 1 when flags has HAL_SPRITE_TRANSLUCENT. */
    float    lifetime;      /**< +0x28: seconds left. */
} PbSprite;

/** @brief Global counters (32 bytes). */
typedef struct PbStats
{
    int32_t poolSize;           /**< +0x00: 128. */
    int32_t freeSlots;          /**< +0x04: length of the particle free list. */
    int32_t liveParticles;      /**< +0x08: particles linked into live emitters. */
    int32_t liveEmitters;       /**< +0x0C. */
    int32_t freeMessageObjects; /**< +0x10: free message_object slots (of 192). */
    int32_t materialCount;      /**< +0x14: entries in the part_spr material list (set 0 only). */
    int32_t paletteCount;       /**< +0x18: 256. */
    int32_t frame;              /**< +0x1C: scoundrel_particle_Step calls since scoundrel_particle_Init. */
} PbStats;

/** @brief Runtime state of one emitter (60 bytes). */
typedef struct PbEmitterState
{
    int32_t alive;              /**< +0x00: 1 while the message object exists. */
    int32_t burnedOut;          /**< +0x04: no more spawning; destroyed once empty. */
    int32_t particleCount;      /**< +0x08: live particles in its list. */
    int32_t visible;            /**< +0x0C: linked into the camera list by the last scoundrel_particle_Step. */
    int32_t targetBound;        /**< +0x10: has a target subscription. */
    int32_t particleCountdown;  /**< +0x14: particles left before burn-out (0 = unlimited). */
    float   spawnRate;          /**< +0x18: current rate (after decay). */
    float   spawnAccum;         /**< +0x1C: particles due. */
    float   elapsedTime;        /**< +0x20: time since the last render. */
    PbVec3  pos;                /**< +0x24: current emitter position. */
    PbVec3  velocityFromTarget; /**< +0x30: target velocity * velocityScale. */
} PbEmitterState;

#pragma pack(pop)

/* ------------------------------------------------------------------ */
/*  Exports (cdecl)                                                    */
/* ------------------------------------------------------------------ */

PB_API int         __cdecl scoundrel_particle_Init(const char *dataDir);
PB_API void        __cdecl scoundrel_particle_Shutdown(void);
PB_API const char *__cdecl scoundrel_particle_LastError(void);
PB_API void        __cdecl scoundrel_particle_Seed(unsigned int seed);
PB_API int         __cdecl scoundrel_particle_GetMaterialCount(void);
PB_API int         __cdecl scoundrel_particle_GetPalette(uint8_t *rgba1024);
PB_API int         __cdecl scoundrel_particle_GetMaterialSetBase(int set);
PB_API int         __cdecl scoundrel_particle_GetMaterialSetCount(int set);
PB_API int         __cdecl scoundrel_particle_SetCustomPalette(int slot, const uint8_t *rgba, int count);
PB_API int         __cdecl scoundrel_particle_GetCustomPalette(int slot, uint8_t *rgba, int maxEntries);
PB_API int         __cdecl scoundrel_particle_DefaultInit(PbEmitterParams *inOut, const PbPose *poseOrNull);
PB_API int         __cdecl scoundrel_particle_Spawn(const PbEmitterParams *params);
PB_API int         __cdecl scoundrel_particle_Kill(int emitterId);
PB_API int         __cdecl scoundrel_particle_BindAction(int emitterId, int slot, const PbActionBlock *action);
PB_API int         __cdecl scoundrel_particle_SetTarget(int emitterId, const PbPose *pose, const PbVec3 *offsetOrNull, float velocityScale);
PB_API int         __cdecl scoundrel_particle_MoveTarget(const PbPose *pose);
PB_API int         __cdecl scoundrel_particle_ClearTarget(void);
PB_API int         __cdecl scoundrel_particle_SetEmitterPos(int emitterId, const PbVec3 *pos);
PB_API int         __cdecl scoundrel_particle_Step(float dt);
PB_API int         __cdecl scoundrel_particle_GetSprites(int emitterId, PbSprite *buf, int max);
PB_API int         __cdecl scoundrel_particle_GetStats(PbStats *out);
PB_API int         __cdecl scoundrel_particle_GetEmitterState(int emitterId, PbEmitterState *out);
PB_API int         __cdecl scoundrel_particle_GetEmitterParams(int emitterId, PbEmitterParams *out);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_PARTICLE_H */
