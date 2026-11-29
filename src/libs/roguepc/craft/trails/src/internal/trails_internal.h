#pragma once

/**
 * @file trails_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        trails.lib translation unit.
 *
 * trails.lib is the craft-cluster contrail / engine-glow FX spawner. It binds
 * a per-craft trail descriptor to a slot, spawns primary + secondary trail
 * particles via the sfxHolger neighbour, and per-frame deforms the craft's
 * glow-mesh vertices around their centroids by a velocity-driven scale factor.
 *
 * It uses math.lib (Vec3 dot/cross, quaternion build + rotate) via math's
 * public headers + a ProjectReference. Every other callee -- craft (MUTUAL:
 * craft calls trails, so no reverse ProjectReference), message, gsys, object,
 * sfxHolger, game -- is declared @c extern here and resolves at the final EXE
 * link.
 *
 * Original source file: trails.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include <stdbool.h>
#include "math/types.h"
#include "math/vec.h"
#include "math/quat.h"

#include "trails/trails.h"
#include "craft/craft.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  HOB scene-graph mirrors (layout-faithful; not owned here)         */
/* ================================================================== */

/* struct hob_vertex is fully defined in trails/trails.h (embedded by-value in
 * trails_glow_state). */

/** @brief HOB face record header (12 B). Original: hob_face_header. */
struct hob_face_header
{
    uint32_t flags;           /* +0x00 bit 2 UV, bit 3 quad (4 verts else 3), bit 4 vertex colours */
    uint32_t layoutWord;      /* +0x04 packed block offsets in DWORDS from the face start:
                                 bits 0..5 UV pairs, 6..11 per-vertex normal indices,
                                 12..17 colours, 18..23 vertex indices, 24..29 face size */
    uint16_t reserved08;      /* +0x08 */
    uint16_t materialIdx;     /* +0x0A */
};
_Static_assert(sizeof(struct hob_face_header) == 12, "hob_face_header must be 12 bytes");
_Static_assert(offsetof(struct hob_face_header, layoutWord) == 0x04, "hob_face_header.layoutWord at +0x04");
_Static_assert(offsetof(struct hob_face_header, materialIdx) == 0x0A, "hob_face_header.materialIdx at +0x0A");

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

/** @brief HOB mesh definition (glow-mesh polygons). Original: hob_meshdef0 (struct 919). */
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
    struct hob_face_chain_node *primDescriptor;
    struct hob_vertex *positions;
    struct hob_vertex *normals;
    char     body[88];
};
_Static_assert(sizeof(struct hob_meshdef0) == 132, "hob_meshdef0 must be 132 bytes");
_Static_assert(offsetof(struct hob_meshdef0, flags) == 0x0C, "hob_meshdef0.flags");
_Static_assert(offsetof(struct hob_meshdef0, primDescriptor) == 0x20, "hob_meshdef0.primDescriptor");
_Static_assert(offsetof(struct hob_meshdef0, positions) == 0x24, "hob_meshdef0.positions");

/** @brief Mesh-directory entry returned by object_LookupMeshByName. Original: object_mesh_dir_entry (struct 699). */
struct object_mesh_dir_entry
{
    void *meshPtr;                   /* hob_meshdef0* */
    char  name[7];
    char  _pad;
};
_Static_assert(sizeof(struct object_mesh_dir_entry) == 12, "object_mesh_dir_entry must be 12 bytes");

/** @brief Object instance header (opaque; trails only takes its address). Original: object_instance_hdr. */
struct object_instance_hdr
{
    uint8_t opaque[12];
};
_Static_assert(sizeof(struct object_instance_hdr) == 12, "object_instance_hdr must be 12 bytes");

/** @brief Object part (unused by trails beyond layout). Original: object_part. */
struct object_part
{
    void    *links[4];
    void    *extras;
    uint32_t unused14;
    float    unused18;
    math_matrix4x3 matrix;
};
_Static_assert(sizeof(struct object_part) == 76, "object_part must be 76 bytes");

/** @brief Craft HOB instance (trails reads &inst->header). Original: object_simple_instance. */
struct object_simple_instance
{
    struct object_instance_hdr header;
    struct object_part part0;
    uint8_t extra0[68];              /* object_extra (68 B, opaque here) */
};
_Static_assert(sizeof(struct object_simple_instance) == 156, "object_simple_instance must be 156 bytes");

/* ================================================================== */
/*  craft-cluster craftType enum values (only the ones referenced)    */
/* ================================================================== */

#define CRAFT_XWING   0u
#define CRAFT_YWING   1u
#define CRAFT_AWING   2u
#define CRAFT_VWING   3u
#define CRAFT_T16     7u

/* ================================================================== */
/*  Cross-module data globals (owning module unported / elsewhere;    */
/*  link-resolved at final EXE link).                                 */
/* ================================================================== */

/* game.lib level id (levels 5 and 17 spawn only coloured primaries and no secondaries). */
extern int     game_levelId_704264;

/* trails-owned rodata assertion-message constants (trails_globals.c). */
extern char TRAILS_C_5EA0F4[];
extern char TRAILS_C_5EA13C[];
extern char TRAIL_TN_LOC_0_NEQ_NULL_5EA124[];
extern char TRAIL_TN_LOC_1_NEQ_NULL_5EA16C[];

/* trails-owned glow-mesh node-name constants (trails_globals.c). */
extern char GLW_A_5EA184[];
extern char GLW_B_5EA18C[];
extern char GLW_A_5EA194[];

/* trails-owned colour palettes, glow tuning and the (0,1,0) reference axis (trails_globals.c). */
extern struct trails_rgba trails_SecondaryColor_5E9F78;
extern struct trails_rgba trails_PrimaryMode1Colors_5E9F80[4];
extern struct trails_rgba trails_PrimaryMode2Colors_5E9F90[4];
extern struct trails_glow_tuning trails_GlowTuning_5E9FA0[9];
extern math_vec3 trails_vec_5EA0E8;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* message */
void __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

/* object */
struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(
        struct object_instance_hdr *instance, const char *name);

/* craft -- MUTUAL cluster peer (craft calls trails); extern only. */
bool __cdecl xwing_AreSFoilsNotClosed_424410(uint8_t craftSlot);

/* sfxHolger -- trail particles; resolved at the final EXE link. */
uint16_t __cdecl sfxHolger_SpawnTrail_481277(uint16_t parentMsgId, float halfWidth, int16_t segmentPeriod,
                                             const char *anchorName, uint8_t anchorItemIdx,
                                             struct trails_rgba *color, uint8_t orphan);
void     __cdecl sfxHolger_DestroyTrail_481352(uint16_t trailMsgId);

/** @brief gsys.lib: report a failed assertion (the original _assert continues). */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

#ifdef __cplusplus
}
#endif
