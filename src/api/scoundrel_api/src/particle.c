/**
 * @file particle.c
 * @brief scoundrel_api particle group exports: a headless host for the
 *        particle module, driven from an external tool's particle preview.
 *
 * Bring-up mirrors the game: message node pool, message object pool, the 32
 * message groups (as message_InitGroupIds_466160 allocates them),
 * then particle_Init_4731E0. Emitters are created with
 * particle_SpawnEmitter_473344 and join message group 10; @ref scoundrel_particle_Step sends
 * that group one MSG_EVENT_TICK (payload: float dt in an 8-byte block, as
 * gameLoop_RunMissionLoop_46A3E4 builds it) and one MSG_EVENT_RENDER whose
 * game_mission_render_payload.camera points at a local block whose first
 * pointer is the camera's scene-node visibility list. The list is cleared
 * before every RENDER; emitters with sprites link their scene node into it.
 *
 * Sprite readback walks the emitter's hal_object.meshGroupList (the
 * hal_sprite_node list TickList built during the last RENDER) and resolves
 * each sprite to world space the way hal_EmitBillboardQuad_56C7E0 does:
 *   local = (posX, posY, posZ) * (1/256)      (int16 8.8 fixed point)
 *   world = sceneNode.localTransform * local  (identity + init.pos)
 * TickList stores posX = ftol(pos.x * 1024), so a particle with simulated
 * offset p is drawn at init.pos + 4p (quarter-scale simulation). width and
 * height are world-unit billboard extents, centred on the point.
 *
 * A synthetic message object (pb_TargetHandler) serves as the target an
 * emitter can follow (particle_BindTarget_473404); its pose lives in this
 * file and is moved with @ref scoundrel_particle_MoveTarget.
 *
 * Besides part_spr, scoundrel_particle_Init loads the explo2_IMGS frames into a bridge-owned
 * stand-in for explosions_Explo2Mats_704120 with the call explosions_Init
 * makes, and the bridge owns the storage of the custom palette ramps that
 * stand in for the run-time palettes (see scoundrel_api_particle.h).
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "scoundrel_api.h"
#include "particle_bridge_internal.h"
#include "scoundrel_internal.h"

#include "internal/particle_internal.h"

/* ------------------------------------------------------------------ */
/*  State                                                              */
/* ------------------------------------------------------------------ */

#define PB_MAX_IDS        2048   /* message node pool size */
#define PB_EMITTER_GROUP  10     /* message group the emitters join */
#define PB_NIL            0xFFFFu

/** @brief Bridge-owned storage of one emitter's action blocks. */
typedef struct pb_emitter_record
{
    particle_action_block actions[2]; /* referenced by pointer from vars->actionList */
    uint8_t               bound[2];   /* actions[i] has been passed to particle_BindAction */
} pb_emitter_record;

#define PB_MAX_VISIBLE 192   /* message object pool size */

/** @brief Emitter linked into the camera list by the last scoundrel_particle_Step. */
typedef struct pb_visible_entry
{
    uint16_t                     id;
    const particle_emitter_vars *vars;
} pb_visible_entry;

/** @brief One frame array producers point spriteFrameArray at. */
typedef struct pb_material_set
{
    uint16_t *frames; /* frame array (material handles) */
    int       base;   /* material index of frames[0] */
    int       count;  /* loaded entries */
} pb_material_set;

/** Resource and name prefix explosions_Init passes for the explo2 frames. */
#define PB_EXPLO2_RESOURCE "explo2_IMGS"
#define PB_EXPLO2_PREFIX   "explo_tex"

/** @brief Stand-in for the hal_scene_view: +0x00 is the visibility list head. */
typedef struct pb_fake_camera
{
    struct hal_scene_node *sceneRoot;
    uint8_t                rest[252];
} pb_fake_camera;

pb_fault_trap pb_Trap;
char          pb_DataDir[PB_PATH_MAX];

static char               pb_LastErrorText[512];
static int                pb_Initialised;
static int                pb_Faulted;
static int                pb_MaterialCount;
static int32_t            pb_FrameCount;
static pb_emitter_record  pb_Records[PB_MAX_IDS];
static pb_fake_camera     pb_Camera;
static void              *pb_RenderLists[4];
static uint8_t            pb_ClipRegionList[16];
static math_pose          pb_TargetPose;
static uint16_t           pb_TargetId = PB_NIL;
static pb_visible_entry   pb_Visible[PB_MAX_VISIBLE];
static int                pb_VisibleCount;
static uint16_t           pb_Explo2Mats[PB_EXPLO2_CAPACITY];
static pb_material_set    pb_MaterialSets[PB_MATERIAL_SET_COUNT];
static particle_color     pb_CustomPalettes[PB_CUSTOM_PALETTE_SLOTS * PB_CUSTOM_PALETTE_STRIDE];
static int                pb_CustomPaletteCount[PB_CUSTOM_PALETTE_SLOTS];

/* ------------------------------------------------------------------ */
/*  Fault trap                                                         */
/* ------------------------------------------------------------------ */

/**
 * Arms the fault trap for the rest of the calling export. A fatal engine
 * assert longjmps back here; the export then returns PB_ERR_FATAL and the
 * bridge refuses further engine calls until the next scoundrel_particle_Init.
 */
#define PB_TRAP(failValue)                         \
    do {                                           \
        if (setjmp(pb_Trap.jmp))                   \
        {                                          \
            pb_Trap.armed = 0;                     \
            pb_Faulted = 1;                        \
            return (failValue);                    \
        }                                          \
        pb_ArmHook();                              \
        pb_Trap.armed = 1;                         \
    } while (0)

#define PB_UNTRAP() (pb_Trap.armed = 0)

void pb_SetError(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(pb_LastErrorText, sizeof(pb_LastErrorText), fmt, ap);
    va_end(ap);
}

/** @brief Fail with PB_ERR_STATE unless the bridge is initialised and healthy. */
static int pb_RequireReady(void)
{
    if (!pb_Initialised)
    {
        pb_SetError("scoundrel_particle_Init has not been called");
        return PB_ERR_STATE;
    }
    if (pb_Faulted)
    {
        pb_SetError("bridge faulted by an earlier engine assert; call scoundrel_particle_Init again");
        return PB_ERR_STATE;
    }
    return PB_OK;
}

/* ------------------------------------------------------------------ */
/*  Object helpers                                                     */
/* ------------------------------------------------------------------ */

/** @brief True when @p obj sits on the message system's free-object stack. */
static int pb_IsFreeObject(const struct message_object *obj)
{
    int i;

    for (i = 0; i <= message_FreeObjectsTop_704CD0 && i < 192; ++i)
    {
        if (message_FreeObjects_64B22C->items[i] == obj)
            return 1;
    }
    return 0;
}

/**
 * @brief Return the live message object with id @p id running @p callback.
 *
 * message_DestroyObject_46E051 leaves nodes[id].message pointing at the freed
 * object, so a node's object only counts as live when it still carries that
 * id and is not on the free stack.
 */
static struct message_object *pb_LiveObject(int id,
                                            int (__cdecl *callback)(struct message_object *,
                                                                    enum message_event_type, void *))
{
    struct message_object *obj;

    if (id < 0 || id >= PB_MAX_IDS || !message_NodePool_64B234)
        return NULL;
    obj = message_NodePool_64B234->nodes[id].message;
    if (!obj || obj->Id != (uint16_t)id || obj->callback != callback || pb_IsFreeObject(obj))
        return NULL;
    return obj;
}

/** @brief Vars of the live emitter @p id, or NULL. */
static particle_emitter_vars *pb_LiveEmitter(int id)
{
    if (!pb_LiveObject(id, particle_HandleEmitterMessage_473545))
        return NULL;
    return particle_GetEmitterVars_473504((uint16_t)id);
}

/** @brief Number of slots in a particle list starting at @p head. */
static int pb_CountList(uint16_t head)
{
    int n = 0;

    while (head != PB_NIL && n <= PB_POOL_SIZE)
    {
        ++n;
        head = particle_Pool_64B79C[head].linkNext;
    }
    return n;
}

/** @brief True when @p vars was linked into the camera list by the last scoundrel_particle_Step. */
static int pb_IsVisible(const particle_emitter_vars *vars)
{
    int i;

    for (i = 0; i < pb_VisibleCount; ++i)
    {
        if (pb_Visible[i].vars == vars)
            return 1;
    }
    return 0;
}

/**
 * @brief Snapshot the camera list built by the last MSG_EVENT_RENDER.
 *
 * The list links scene nodes embedded in emitter vars, which an emitter's
 * destruction frees; later exports therefore use this (id, vars) snapshot and
 * re-check liveness instead of walking the list.
 */
static void pb_SnapshotVisible(void)
{
    const struct hal_scene_node *node;
    const particle_emitter_vars *vars;
    const struct message_object *obj;
    int i;

    pb_VisibleCount = 0;
    for (node = pb_Camera.sceneRoot; node && pb_VisibleCount < PB_MAX_VISIBLE; node = node->nextSibling)
    {
        vars = (const particle_emitter_vars *)((const uint8_t *)node - offsetof(particle_emitter_vars, sceneNode));
        for (i = 0; i < 192; ++i)
        {
            obj = &message_ObjectPool_64B238[i];
            if (obj->vars == vars && pb_LiveObject(obj->Id, particle_HandleEmitterMessage_473545))
            {
                pb_Visible[pb_VisibleCount].id = obj->Id;
                pb_Visible[pb_VisibleCount].vars = vars;
                ++pb_VisibleCount;
                break;
            }
        }
    }
}

/**
 * @brief Synthetic target object: publishes @ref pb_TargetPose as its pose.
 */
static int __cdecl pb_TargetHandler(struct message_object *self, enum message_event_type eventType, void *data)
{
    (void)data;
    if ((uint16_t)eventType == MSG_EVENT_INIT)
        self->positionPtr = (math_vec3 *)&pb_TargetPose;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Conversions                                                        */
/* ------------------------------------------------------------------ */

static void pb_ToVec3(math_vec3 *dst, const PbVec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static void pb_FromVec3(PbVec3 *dst, const math_vec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static void pb_ToPose(math_pose *dst, const PbPose *src)
{
    pb_ToVec3(&dst->position, &src->position);
    pb_ToVec3(&dst->axisX, &src->axisX);
    pb_ToVec3(&dst->axisY, &src->axisY);
    pb_ToVec3(&dst->velocity, &src->velocity);
}

/** @brief Copy the scalar fields of @p p into @p init (pointers untouched). */
static void pb_ParamsToInitScalars(particle_emitter_init *init, const PbEmitterParams *p)
{
    init->visRadius = p->visRadius;
    pb_ToVec3(&init->pos, &p->pos);
    pb_ToVec3(&init->baseVel, &p->baseVel);
    init->velRandomness = p->velRandomness;
    pb_ToVec3(&init->axisX, &p->axisX);
    pb_ToVec3(&init->axisSide, &p->axisSide);
    init->spawnDiscRadius = p->spawnDiscRadius;
    init->axisXSpreadDeg = p->axisXSpreadDeg;
    init->axisSideSpreadDeg = p->axisSideSpreadDeg;
    init->spawnRate = p->spawnRate;
    init->spawnRateRandom = p->spawnRateRandom;
    init->spawnRateDecay = p->spawnRateDecay;
    init->particleLifetime = p->particleLifetime;
    init->particleLifetimeRand = p->particleLifetimeRand;
    init->drag = p->drag;
    init->reserved58 = p->reserved58;
    init->reserved5C = p->reserved5C;
    init->spriteFrameCount = p->spriteFrameCount;
    init->colorAnimFrameCount = p->colorAnimFrameCount;
    init->spriteFrameRate = p->spriteFrameRate;
    init->baseSize = p->baseSize;
    init->endSize = p->endSize;
    init->particleCountdown = p->particleCountdown;
    init->halObjectFlags = p->halObjectFlags;
    init->flags = p->flags;
}

/** @brief The loaded material set whose index range holds @p index, or NULL. */
static const pb_material_set *pb_FindMaterialSet(int index)
{
    int i;

    for (i = 0; i < PB_MATERIAL_SET_COUNT; ++i)
    {
        const pb_material_set *set = &pb_MaterialSets[i];
        if (set->frames && set->count > 0 && index >= set->base && index < set->base + set->count)
            return set;
    }
    return NULL;
}

/** @brief Material index of the frame-array element @p frames points at, or -1. */
static int32_t pb_FrameIndexOf(const uint16_t *frames)
{
    int i;

    if (!frames)
        return -1;
    for (i = 0; i < PB_MATERIAL_SET_COUNT; ++i)
    {
        const pb_material_set *set = &pb_MaterialSets[i];
        if (set->frames && frames >= set->frames && frames <= set->frames + set->count)
            return (int32_t)(set->base + (frames - set->frames));
    }
    return -1;
}

/** @brief Palette index of the entry @p colors points at (part_pal or a custom slot), or -1. */
static int32_t pb_PaletteIndexOf(const particle_color *colors)
{
    if (!colors)
        return -1;
    if (particle_ColorPalette_704CC8 && colors >= particle_ColorPalette_704CC8
        && colors <= particle_ColorPalette_704CC8 + PB_PALETTE_SIZE)
        return (int32_t)(colors - particle_ColorPalette_704CC8);
    if (colors >= pb_CustomPalettes && colors < pb_CustomPalettes + PB_CUSTOM_PALETTE_SLOTS * PB_CUSTOM_PALETTE_STRIDE)
        return (int32_t)(PB_CUSTOM_PALETTE_BASE + (colors - pb_CustomPalettes));
    return -1;
}

/** @brief Flatten @p init into @p p, turning the array pointers into indices. */
static void pb_InitToParams(PbEmitterParams *p, const particle_emitter_init *init)
{
    memset(p, 0, sizeof(*p));
    p->visRadius = init->visRadius;
    pb_FromVec3(&p->pos, &init->pos);
    pb_FromVec3(&p->baseVel, &init->baseVel);
    p->velRandomness = init->velRandomness;
    pb_FromVec3(&p->axisX, &init->axisX);
    pb_FromVec3(&p->axisSide, &init->axisSide);
    p->spawnDiscRadius = init->spawnDiscRadius;
    p->axisXSpreadDeg = init->axisXSpreadDeg;
    p->axisSideSpreadDeg = init->axisSideSpreadDeg;
    p->spawnRate = init->spawnRate;
    p->spawnRateRandom = init->spawnRateRandom;
    p->spawnRateDecay = init->spawnRateDecay;
    p->particleLifetime = init->particleLifetime;
    p->particleLifetimeRand = init->particleLifetimeRand;
    p->drag = init->drag;
    p->reserved58 = init->reserved58;
    p->reserved5C = init->reserved5C;
    p->spriteFrameFirst = pb_FrameIndexOf(init->spriteFrameArray);
    p->colorPaletteFirst = pb_PaletteIndexOf(init->colorPaletteArray);
    p->spriteFrameCount = init->spriteFrameCount;
    p->colorAnimFrameCount = init->colorAnimFrameCount;
    p->spriteFrameRate = init->spriteFrameRate;
    p->baseSize = init->baseSize;
    p->endSize = init->endSize;
    p->particleCountdown = init->particleCountdown;
    p->flags = init->flags;
    p->halObjectFlags = init->halObjectFlags;
}

/**
 * @brief Resolve a colour range to the entry the engine reads first.
 *
 * part_pal ranges may end at the palette end (the entry read one past it is
 * the zeroed load padding); a custom range must lie inside a slot that has
 * been set, leaving the slot's last entry (always zero) for the read past
 * the ramp.
 */
static int pb_ResolvePalette(int first, int count, particle_color **out)
{
    int rel;
    int slot;
    int entry;

    *out = NULL;
    if (first < PB_PALETTE_SIZE)
    {
        if (first + count > PB_PALETTE_SIZE)
        {
            pb_SetError("palette entries %d..%d outside the %d-entry palette",
                        first, first + count - 1, PB_PALETTE_SIZE);
            return PB_ERR_RANGE;
        }
        *out = particle_ColorPalette_704CC8 + first;
        return PB_OK;
    }
    rel = first - PB_CUSTOM_PALETTE_BASE;
    slot = rel / PB_CUSTOM_PALETTE_STRIDE;
    entry = rel % PB_CUSTOM_PALETTE_STRIDE;
    if (slot >= PB_CUSTOM_PALETTE_SLOTS)
    {
        pb_SetError("palette index %d lies beyond the last custom slot", first);
        return PB_ERR_RANGE;
    }
    if (pb_CustomPaletteCount[slot] == 0)
    {
        pb_SetError("custom palette slot %d has not been set (scoundrel_particle_SetCustomPalette)", slot);
        return PB_ERR_RANGE;
    }
    if (entry + count > PB_CUSTOM_PALETTE_MAX)
    {
        pb_SetError("custom palette entries %d..%d outside slot %d (at most %d entries)",
                    entry, entry + count - 1, slot, PB_CUSTOM_PALETTE_MAX);
        return PB_ERR_RANGE;
    }
    *out = pb_CustomPalettes + rel;
    return PB_OK;
}

/**
 * @brief Build a complete particle_emitter_init from @p p, resolving the
 *        sprite-frame and palette indices against the loaded resources.
 */
static int pb_ParamsToInit(particle_emitter_init *init, const PbEmitterParams *p)
{
    const pb_material_set *set;
    particle_color *colors = NULL;
    int frames;
    int rc;

    if ((p->flags & PARTICLE_FLAG_CHILD_OBJECTS) != 0)
    {
        pb_SetError("PARTICLE_FLAG_CHILD_OBJECTS needs a native child handler and is not supported");
        return PB_ERR_UNSUPPORTED;
    }
    /* Non-child particles always read spriteFrameArray[0], and frame
     * spriteFramePos >> 8 < max(spriteFrameCount, 1). */
    frames = p->spriteFrameCount > 1 ? p->spriteFrameCount : 1;
    set = pb_FindMaterialSet(p->spriteFrameFirst);
    if (!set || p->spriteFrameFirst + frames > set->base + set->count)
    {
        pb_SetError("sprite frames %d..%d do not lie inside one loaded material set",
                    p->spriteFrameFirst, p->spriteFrameFirst + frames - 1);
        return PB_ERR_RANGE;
    }
    if (p->colorPaletteFirst < 0)
    {
        if (p->colorAnimFrameCount)
        {
            pb_SetError("colorAnimFrameCount %u without a palette range", (unsigned)p->colorAnimFrameCount);
            return PB_ERR_RANGE;
        }
    }
    else
    {
        rc = pb_ResolvePalette(p->colorPaletteFirst, p->colorAnimFrameCount, &colors);
        if (rc != PB_OK)
            return rc;
    }

    memset(init, 0, sizeof(*init));
    pb_ParamsToInitScalars(init, p);
    init->childHandler = NULL;
    init->spriteFrameArray = set->frames + (p->spriteFrameFirst - set->base);
    init->colorPaletteArray = colors;
    return PB_OK;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Free whatever the engine allocated without running engine code
 *        (used after a fault, when the message pools may be inconsistent).
 */
static void pb_ReleaseRaw(void)
{
    struct message_omem *omem;

    while ((omem = message_OmemPool128_64B23C) != NULL)
    {
        message_OmemPool128_64B23C = omem->next;
        gsys_free_584960(omem);
    }
    while ((omem = message_OmemPool256_64B230) != NULL)
    {
        message_OmemPool256_64B230 = omem->next;
        gsys_free_584960(omem);
    }
    gsys_free_584960(message_FreeObjects_64B22C);
    gsys_free_584960(message_ObjectPool_64B238);
    gsys_free_584960(message_NodePool_64B234);
    message_FreeObjects_64B22C = NULL;
    message_ObjectPool_64B238 = NULL;
    message_NodePool_64B234 = NULL;
    gsys_free_584960(particle_Pool_64B79C);
    gsys_free_584960(particle_MaterialList_704CC4);
    gsys_free_584960(particle_ColorPalette_704CC8);
}

/** @brief Clear every particle / message global the bridge brought up. */
static void pb_ResetGlobals(void)
{
    particle_Pool_64B79C = NULL;
    particle_MaterialList_704CC4 = NULL;
    particle_ColorPalette_704CC8 = NULL;
    particle_FreeListHead_64B770 = PB_NIL;
    memset(pb_Records, 0, sizeof(pb_Records));
    memset(&pb_Camera, 0, sizeof(pb_Camera));
    pb_VisibleCount = 0;
    pb_TargetId = PB_NIL;
    pb_MaterialCount = 0;
    pb_NextMaterialHandle = 0;
    memset(pb_Explo2Mats, 0, sizeof(pb_Explo2Mats));
    memset(pb_MaterialSets, 0, sizeof(pb_MaterialSets));
    memset(pb_CustomPalettes, 0, sizeof(pb_CustomPalettes));
    memset(pb_CustomPaletteCount, 0, sizeof(pb_CustomPaletteCount));
    pb_FrameCount = 0;
    pb_Initialised = 0;
    pb_Faulted = 0;
}

/**
 * @brief Tear the engine state down: destroys every emitter (their
 *        MSG_EVENT_DESTROY returns the particles to the pool) and the target,
 *        then releases the particle and message pools.
 */
PB_API void __cdecl scoundrel_particle_Shutdown(void)
{
    int id;

    if (!pb_Initialised)
        return;
    if (pb_Faulted)
    {
        pb_ReleaseRaw();
        pb_ResetGlobals();
        return;
    }
    if (setjmp(pb_Trap.jmp))
    {
        pb_Trap.armed = 0;
        pb_ReleaseRaw();
        pb_ResetGlobals();
        return;
    }
    pb_ArmHook();
    pb_Trap.armed = 1;
    for (id = 0; id < PB_MAX_IDS; ++id)
    {
        if (pb_LiveObject(id, particle_HandleEmitterMessage_473545))
            particle_KillEmitter_473369((uint16_t)id);
    }
    if (pb_LiveObject(pb_TargetId, pb_TargetHandler))
        message_DestroyObject_46E051(pb_TargetId);
    message_FreeObjectPool_46DA88();
    particle_Cleanup_47331C();
    message_FreeNodePool_46D342();
    PB_UNTRAP();
    pb_ResetGlobals();
}

/**
 * @brief Bring up the message system and the particle module, then load the
 *        explo2 frames.
 *
 * The explo2_IMGS frames are loaded with the call explosions_Init makes
 * (prefix "explo_tex", caller buffer of PB_EXPLO2_CAPACITY entries, so no
 * terminator) and numbered after the part_spr materials. They are optional:
 * when explo2.IMGS (or explo2_IMGS) is missing, or holds more frames than the
 * engine's 32-entry array, the set stays empty and scoundrel_particle_Init still succeeds.
 *
 * @param dataDir Directory holding part.spr / part.pal (or part_spr / part_pal)
 *                and optionally explo2.IMGS.
 * @return PB_OK, PB_ERR_ARG, or PB_ERR_FATAL when a required resource is missing.
 */
PB_API int __cdecl scoundrel_particle_Init(const char *dataDir)
{
    int explo2Count;
    int i;

    scoundrel_particle_Shutdown();
    scoundrel_internal_AcquireHeap();
    pb_ResetGlobals();
    pb_LastErrorText[0] = '\0';
    if (!dataDir || strlen(dataDir) >= sizeof(pb_DataDir))
    {
        pb_SetError("bad data directory");
        return PB_ERR_ARG;
    }
    strcpy(pb_DataDir, dataDir);

    /* Mark the state live first so a failed bring-up is released by the
     * faulted path of scoundrel_particle_Shutdown. */
    pb_Initialised = 1;
    PB_TRAP(PB_ERR_FATAL);
    message_InitNodePool_46D250();
    message_InitObjectPool_46D9C8();
    for (i = 0; i < 32; ++i)
        message_GroupIds_7071A0[i] = message_AllocNode_46D35C(NULL);
    pb_MaterialSets[PB_MATERIAL_SET_PART_SPR].base = (int)pb_NextMaterialHandle;
    particle_Init_4731E0();
    for (pb_MaterialCount = 0; particle_MaterialList_704CC4[pb_MaterialCount] != 0xFFFF; ++pb_MaterialCount)
    {
    }
    pb_MaterialSets[PB_MATERIAL_SET_PART_SPR].frames = particle_MaterialList_704CC4;
    pb_MaterialSets[PB_MATERIAL_SET_PART_SPR].count = pb_MaterialCount;

    explo2Count = pb_CountMaterialChunks(PB_EXPLO2_RESOURCE);
    pb_MaterialSets[PB_MATERIAL_SET_EXPLO2].base = (int)pb_NextMaterialHandle;
    if (explo2Count > 0 && explo2Count <= PB_EXPLO2_CAPACITY)
    {
        halHelper_LoadMaterialList_46C416(PB_EXPLO2_RESOURCE, PB_EXPLO2_PREFIX, pb_Explo2Mats, 0, 0, 1,
                                          PB_EXPLO2_CAPACITY);
        pb_MaterialSets[PB_MATERIAL_SET_EXPLO2].frames = pb_Explo2Mats;
        pb_MaterialSets[PB_MATERIAL_SET_EXPLO2].count = explo2Count;
    }
    PB_UNTRAP();
    return PB_OK;
}

/**
 * @brief Material index of the first element of a material set.
 * @param set PB_MATERIAL_SET_*.
 * @return The base (>= 0; also for an empty set), or a negative error.
 */
PB_API int __cdecl scoundrel_particle_GetMaterialSetBase(int set)
{
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (set < 0 || set >= PB_MATERIAL_SET_COUNT)
        return PB_ERR_ARG;
    return pb_MaterialSets[set].base;
}

/**
 * @brief Number of loaded entries of a material set.
 * @param set PB_MATERIAL_SET_*.
 * @return The count (0 when the set's resource was not found), or a negative error.
 */
PB_API int __cdecl scoundrel_particle_GetMaterialSetCount(int set)
{
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (set < 0 || set >= PB_MATERIAL_SET_COUNT)
        return PB_ERR_ARG;
    return pb_MaterialSets[set].count;
}

/**
 * @brief Set the ramp of a custom palette slot.
 *
 * Copies @p count RGBA entries (4 bytes each, r g b a) to palette indices
 * PB_CUSTOM_PALETTE_BASE + slot * PB_CUSTOM_PALETTE_STRIDE + 0..count-1 and
 * zeroes the rest of the slot, so the entry the colour cursor can read one
 * past the ramp is transparent black. Emitters already pointing into the
 * slot see the new colours on their next step. scoundrel_particle_Init clears every slot.
 *
 * @param slot  0..PB_CUSTOM_PALETTE_SLOTS-1.
 * @param rgba  count * 4 bytes (may be NULL when count is 0).
 * @param count 0..PB_CUSTOM_PALETTE_MAX; 0 clears the slot.
 * @return PB_OK or an error.
 */
PB_API int __cdecl scoundrel_particle_SetCustomPalette(int slot, const uint8_t *rgba, int count)
{
    particle_color *dst;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (slot < 0 || slot >= PB_CUSTOM_PALETTE_SLOTS || count < 0 || count > PB_CUSTOM_PALETTE_MAX
        || (count > 0 && !rgba))
    {
        pb_SetError("bad custom palette slot %d / count %d", slot, count);
        return PB_ERR_ARG;
    }
    dst = pb_CustomPalettes + slot * PB_CUSTOM_PALETTE_STRIDE;
    memset(dst, 0, PB_CUSTOM_PALETTE_STRIDE * sizeof(particle_color));
    if (count > 0)
        memcpy(dst, rgba, (size_t)count * sizeof(particle_color));
    pb_CustomPaletteCount[slot] = count;
    return PB_OK;
}

/**
 * @brief Read back the ramp of a custom palette slot.
 * @param slot       0..PB_CUSTOM_PALETTE_SLOTS-1.
 * @param rgba       Receives min(count, maxEntries) entries, or NULL to only count.
 * @param maxEntries Capacity of @p rgba in entries.
 * @return The slot's entry count (0 = not set), or a negative error.
 */
PB_API int __cdecl scoundrel_particle_GetCustomPalette(int slot, uint8_t *rgba, int maxEntries)
{
    int n;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (slot < 0 || slot >= PB_CUSTOM_PALETTE_SLOTS || maxEntries < 0 || (maxEntries > 0 && !rgba))
        return PB_ERR_ARG;
    n = pb_CustomPaletteCount[slot] < maxEntries ? pb_CustomPaletteCount[slot] : maxEntries;
    if (n > 0)
        memcpy(rgba, pb_CustomPalettes + slot * PB_CUSTOM_PALETTE_STRIDE, (size_t)n * sizeof(particle_color));
    return pb_CustomPaletteCount[slot];
}

PB_API const char *__cdecl scoundrel_particle_LastError(void)
{
    return pb_LastErrorText;
}

PB_API void __cdecl scoundrel_particle_Seed(unsigned int seed)
{
    srand(seed);
}

/** @return Entries in the part_spr material list, or a negative error. */
PB_API int __cdecl scoundrel_particle_GetMaterialCount(void)
{
    int rc = pb_RequireReady();
    return rc != PB_OK ? rc : pb_MaterialCount;
}

/**
 * @brief Copy the 256-entry palette (RGBA, after particle_Init's alpha fix-up)
 *        into a 1024-byte buffer.
 */
PB_API int __cdecl scoundrel_particle_GetPalette(uint8_t *rgba1024)
{
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!rgba1024)
        return PB_ERR_ARG;
    memcpy(rgba1024, particle_ColorPalette_704CC8, PB_PALETTE_SIZE * sizeof(particle_color));
    return PB_OK;
}

/* ------------------------------------------------------------------ */
/*  Emitters                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Apply particle_SetupForSpawn_474B52 to @p inOut.
 *
 * The scalar fields of @p inOut are copied into an init block first, so the
 * engine's "position kept without a pose" behaviour is visible. On return
 * spriteFrameFirst is 0 (the start of the part_spr material list) and
 * colorPaletteFirst is -1.
 */
PB_API int __cdecl scoundrel_particle_DefaultInit(PbEmitterParams *inOut, const PbPose *poseOrNull)
{
    particle_emitter_init init;
    math_pose pose;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!inOut)
        return PB_ERR_ARG;
    memset(&init, 0, sizeof(init));
    pb_ParamsToInitScalars(&init, inOut);
    if (poseOrNull)
        pb_ToPose(&pose, poseOrNull);
    PB_TRAP(PB_ERR_FATAL);
    particle_SetupForSpawn_474B52(&init, poseOrNull ? &pose : NULL, 0);
    PB_UNTRAP();
    pb_InitToParams(inOut, &init);
    return PB_OK;
}

/** @return The new emitter's message object id, or a negative error. */
PB_API int __cdecl scoundrel_particle_Spawn(const PbEmitterParams *params)
{
    particle_emitter_init init;
    uint16_t id;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!params)
        return PB_ERR_ARG;
    rc = pb_ParamsToInit(&init, params);
    if (rc != PB_OK)
        return rc;
    PB_TRAP(PB_ERR_FATAL);
    id = particle_SpawnEmitter_473344(&init);
    PB_UNTRAP();
    if (id >= PB_MAX_IDS)
    {
        pb_SetError("particle_SpawnEmitter returned id %u", (unsigned)id);
        return PB_ERR_FATAL;
    }
    memset(&pb_Records[id], 0, sizeof(pb_Records[id]));
    return (int)id;
}

/** @brief particle_KillEmitter_473369 on a live emitter. */
PB_API int __cdecl scoundrel_particle_Kill(int emitterId)
{
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!pb_LiveEmitter(emitterId))
        return PB_ERR_DEAD;
    PB_TRAP(PB_ERR_FATAL);
    particle_KillEmitter_473369((uint16_t)emitterId);
    PB_UNTRAP();
    return PB_OK;
}

/**
 * @brief Set the contents of one of the emitter's two action blocks.
 *
 * The bridge owns the block storage; the first call for a slot hands its
 * address to particle_BindAction_47337B, later calls only rewrite the
 * contents. The engine fills actionList in call order, so slot numbers are
 * bridge-side names, not actionList indices.
 */
PB_API int __cdecl scoundrel_particle_BindAction(int emitterId, int slot, const PbActionBlock *action)
{
    pb_emitter_record *rec;
    particle_action_block *block;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!action || slot < 0 || slot > 1)
        return PB_ERR_ARG;
    if (!pb_LiveEmitter(emitterId))
        return PB_ERR_DEAD;
    rec = &pb_Records[emitterId];
    block = &rec->actions[slot];
    memset(block, 0, sizeof(*block));
    pb_ToVec3(&block->center, &action->center);
    pb_ToVec3(&block->accel, &action->accel);
    block->radiusSq = action->radiusSq;
    block->pullStrength = action->pullStrength;
    block->isLocal = (uint8_t)(action->isLocal != 0);
    if (!rec->bound[slot])
    {
        PB_TRAP(PB_ERR_FATAL);
        particle_BindAction_47337B((uint16_t)emitterId, block);
        PB_UNTRAP();
        rec->bound[slot] = 1;
    }
    return PB_OK;
}

/**
 * @brief Make an emitter follow the synthetic target.
 *
 * Creates the target object on first use, sets its pose to @p pose and calls
 * particle_BindTarget_473404 (offset in the target's frame, NULL keeps the
 * emitter's current offset).
 */
PB_API int __cdecl scoundrel_particle_SetTarget(int emitterId, const PbPose *pose, const PbVec3 *offsetOrNull, float velocityScale)
{
    struct message_object *target;
    const particle_emitter_vars *vars;
    math_vec3 offset;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!pose)
        return PB_ERR_ARG;
    vars = pb_LiveEmitter(emitterId);
    if (!vars)
        return PB_ERR_DEAD;
    pb_ToPose(&pb_TargetPose, pose);
    if (offsetOrNull)
        pb_ToVec3(&offset, offsetOrNull);
    PB_TRAP(PB_ERR_FATAL);
    target = pb_LiveObject(pb_TargetId, pb_TargetHandler);
    if (!target)
    {
        pb_TargetId = message_NewObject_46DB96(pb_TargetHandler, NULL, MSG_OMEM_SKIP, 0);
        target = pb_LiveObject(pb_TargetId, pb_TargetHandler);
    }
    /* A new subscription adds a node to the target; message_AddToGroupSorted
     * refuses a 17th membership and would leave an empty subscription. */
    if (!target || (vars->targetSubId == PB_NIL && target->nodeCount >= 16))
    {
        PB_UNTRAP();
        pb_SetError("target object cannot take another subscriber");
        return PB_ERR_FULL;
    }
    particle_BindTarget_473404((uint16_t)emitterId, pb_TargetId, offsetOrNull ? &offset : NULL, velocityScale);
    PB_UNTRAP();
    return PB_OK;
}

/** @brief Move the synthetic target; bound emitters follow on the next scoundrel_particle_Step. */
PB_API int __cdecl scoundrel_particle_MoveTarget(const PbPose *pose)
{
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!pose)
        return PB_ERR_ARG;
    if (!pb_LiveObject(pb_TargetId, pb_TargetHandler))
    {
        pb_SetError("no target object; call scoundrel_particle_SetTarget first");
        return PB_ERR_STATE;
    }
    pb_ToPose(&pb_TargetPose, pose);
    return PB_OK;
}

/**
 * @brief Destroy the synthetic target. Emitters bound to it burn out on their
 *        next MSG_EVENT_RENDER, as they do when a followed object dies.
 */
PB_API int __cdecl scoundrel_particle_ClearTarget(void)
{
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (pb_LiveObject(pb_TargetId, pb_TargetHandler))
    {
        PB_TRAP(PB_ERR_FATAL);
        message_DestroyObject_46E051(pb_TargetId);
        PB_UNTRAP();
    }
    pb_TargetId = PB_NIL;
    return PB_OK;
}

/** @brief particle_SetEmitterPos_4734B1 on a live emitter. */
PB_API int __cdecl scoundrel_particle_SetEmitterPos(int emitterId, const PbVec3 *pos)
{
    math_vec3 p;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!pos)
        return PB_ERR_ARG;
    if (!pb_LiveEmitter(emitterId))
        return PB_ERR_DEAD;
    pb_ToVec3(&p, pos);
    PB_TRAP(PB_ERR_FATAL);
    particle_SetEmitterPos_4734B1((uint16_t)emitterId, &p);
    PB_UNTRAP();
    return PB_OK;
}

/* ------------------------------------------------------------------ */
/*  Frame                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief One mission-loop frame for the emitter group: MSG_EVENT_TICK with
 *        @p dt, then MSG_EVENT_RENDER against an empty visibility list.
 * @return PB_OK or an error.
 */
PB_API int __cdecl scoundrel_particle_Step(float dt)
{
    int tickPayload[2];
    struct game_mission_render_payload payload;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;

    /* The mission loop passes the frame time as a float in the first dword of
     * an 8-byte block. */
    memcpy(&tickPayload[0], &dt, sizeof(float));
    tickPayload[1] = 0;

    memset(&payload, 0, sizeof(payload));
    payload.camera = (struct hal_scene_view *)&pb_Camera;
    payload.renderListBackground = &pb_RenderLists[0];
    payload.renderListSecondary = &pb_RenderLists[1];
    payload.renderListCockpit = &pb_RenderLists[2];
    payload.renderListHud = &pb_RenderLists[3];
    payload.clipRegionList = pb_ClipRegionList;
    payload.cameraXform.axisX.z = 1.0f;
    payload.cameraXform.axisY.y = 1.0f;

    PB_TRAP(PB_ERR_FATAL);
    message_PingTarget_46D80A(message_GroupIds_7071A0[PB_EMITTER_GROUP], MSG_EVENT_TICK, tickPayload);
    pb_Camera.sceneRoot = NULL;
    message_PingTarget_46D80A(message_GroupIds_7071A0[PB_EMITTER_GROUP], MSG_EVENT_RENDER, &payload);
    pb_SnapshotVisible();
    PB_UNTRAP();
    ++pb_FrameCount;
    return PB_OK;
}

/** @brief Append the sprites of one visible emitter; returns the new count. */
static int pb_CollectSprites(int emitterId, const particle_emitter_vars *vars, PbSprite *buf, int max, int count)
{
    const struct hal_sprite_node *sprite;
    const particle_slot *slot;
    math_vec3 local;
    math_vec3 world;
    int guard = 0;

    for (sprite = (const struct hal_sprite_node *)vars->halObject.meshGroupList;
         sprite && guard <= PB_POOL_SIZE;
         sprite = sprite->next, ++guard)
    {
        if (buf && count < max)
        {
            PbSprite *out = &buf[count];

            slot = (const particle_slot *)((const uint8_t *)sprite - offsetof(particle_slot, sprite));
            /* hal_EmitBillboardQuad_56C7E0: 8.8 position through the node matrix. */
            local.x = (float)((double)sprite->posX * 0.00390625);
            local.y = (float)((double)sprite->posY * 0.00390625);
            local.z = (float)((double)sprite->posZ * 0.00390625);
            math_TransformPoint_568950(&vars->sceneNode.localTransform, &local, &world);
            out->worldX = world.x;
            out->worldY = world.y;
            out->worldZ = world.z;
            out->width = sprite->width;
            out->height = sprite->height;
            /* The engine writes sprite.color only for particles with a colour animation (HAL_SPRITE_VERTEX_COLOR); without the
             * flag the bytes are unwritten pool memory, so they are reported as 0 instead of whatever the heap held. */
            if (sprite->flags & HAL_SPRITE_VERTEX_COLOR)
            {
                out->r = sprite->color.r;
                out->g = sprite->color.g;
                out->b = sprite->color.b;
                out->a = sprite->color.a;
            }
            else
            {
                out->r = 0;
                out->g = 0;
                out->b = 0;
                out->a = 0;
            }
            out->materialIndex = sprite->materialIdx;
            out->flags = sprite->flags;
            out->rawPosX = sprite->posX;
            out->rawPosY = sprite->posY;
            out->rawPosZ = sprite->posZ;
            out->emitterId = (uint16_t)emitterId;
            out->slotIndex = (uint16_t)(slot - particle_Pool_64B79C);
            out->vertexColor = (uint8_t)((sprite->flags & HAL_SPRITE_VERTEX_COLOR) != 0);
            out->translucent = (uint8_t)((sprite->flags & HAL_SPRITE_TRANSLUCENT) != 0);
            out->lifetime = slot->lifetime;
        }
        ++count;
    }
    return count;
}

/**
 * @brief Read back the sprites drawn by the last scoundrel_particle_Step.
 *
 * @param emitterId Emitter id, or a negative value for every visible emitter
 *                  (in camera-list order: most recently rendered first).
 * @param buf       Output array, or NULL to only count.
 * @param max       Capacity of @p buf.
 * @return Number of sprites available (may exceed @p max; only @p max are
 *         written), or a negative error.
 */
PB_API int __cdecl scoundrel_particle_GetSprites(int emitterId, PbSprite *buf, int max)
{
    const particle_emitter_vars *vars;
    int count = 0;
    int i;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (max < 0 || (max > 0 && !buf))
        return PB_ERR_ARG;
    PB_TRAP(PB_ERR_FATAL);
    if (emitterId >= 0)
    {
        vars = pb_LiveEmitter(emitterId);
        if (!vars)
        {
            PB_UNTRAP();
            return PB_ERR_DEAD;
        }
        if (pb_IsVisible(vars))
            count = pb_CollectSprites(emitterId, vars, buf, max, 0);
    }
    else
    {
        for (i = 0; i < pb_VisibleCount; ++i)
        {
            if (pb_LiveEmitter(pb_Visible[i].id) == pb_Visible[i].vars)
                count = pb_CollectSprites(pb_Visible[i].id, pb_Visible[i].vars, buf, max, count);
        }
    }
    PB_UNTRAP();
    return count;
}

/** @brief Global pool / emitter counters. */
PB_API int __cdecl scoundrel_particle_GetStats(PbStats *out)
{
    const particle_emitter_vars *vars;
    int id;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!out)
        return PB_ERR_ARG;
    memset(out, 0, sizeof(*out));
    out->poolSize = PB_POOL_SIZE;
    out->freeSlots = pb_CountList(particle_FreeListHead_64B770);
    PB_TRAP(PB_ERR_FATAL);
    for (id = 0; id < PB_MAX_IDS; ++id)
    {
        vars = pb_LiveEmitter(id);
        if (vars)
        {
            ++out->liveEmitters;
            out->liveParticles += pb_CountList(vars->particleListHead);
        }
    }
    PB_UNTRAP();
    out->freeMessageObjects = message_FreeObjectsTop_704CD0 + 1;
    out->materialCount = pb_MaterialCount;
    out->paletteCount = PB_PALETTE_SIZE;
    out->frame = pb_FrameCount;
    return PB_OK;
}

/**
 * @brief Runtime state of one emitter. A dead emitter returns PB_OK with
 *        alive = 0 and every other field zero.
 */
PB_API int __cdecl scoundrel_particle_GetEmitterState(int emitterId, PbEmitterState *out)
{
    const particle_emitter_vars *vars;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!out)
        return PB_ERR_ARG;
    memset(out, 0, sizeof(*out));
    PB_TRAP(PB_ERR_FATAL);
    vars = pb_LiveEmitter(emitterId);
    PB_UNTRAP();
    if (!vars)
        return PB_OK;
    out->alive = 1;
    out->burnedOut = vars->burnoutFlag != 0;
    out->particleCount = pb_CountList(vars->particleListHead);
    out->visible = pb_IsVisible(vars);
    out->targetBound = vars->targetSubId != PB_NIL;
    out->particleCountdown = vars->init.particleCountdown;
    out->spawnRate = vars->init.spawnRate;
    out->spawnAccum = vars->spawnAccum;
    out->elapsedTime = vars->elapsedTime;
    pb_FromVec3(&out->pos, &vars->init.pos);
    pb_FromVec3(&out->velocityFromTarget, &vars->velocityFromTarget);
    return PB_OK;
}

/** @brief The emitter's current init block (decayed spawnRate, moved pos, countdown left). */
PB_API int __cdecl scoundrel_particle_GetEmitterParams(int emitterId, PbEmitterParams *out)
{
    const particle_emitter_vars *vars;
    int rc = pb_RequireReady();

    if (rc != PB_OK)
        return rc;
    if (!out)
        return PB_ERR_ARG;
    PB_TRAP(PB_ERR_FATAL);
    vars = pb_LiveEmitter(emitterId);
    PB_UNTRAP();
    if (!vars)
        return PB_ERR_DEAD;
    pb_InitToParams(out, &vars->init);
    return PB_OK;
}
