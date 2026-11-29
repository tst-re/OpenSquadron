#pragma once

/**
 * @file object_types.h
 * @brief Binary-faithful struct + enum definitions for the object
 *        module (instance pool, model directory, scene tree).
 *
 * Field offsets are binary-significant; @c _Static_assert checks at
 * the bottom guard against layout drift. The decompiler pseudocode scalar
 * types (@c __int16, @c _DWORD, ...) that appear in some public
 * signatures are mapped to @c <stdint.h> equivalents by the compat
 * shim below so the ported bodies stay 1:1 with the decompilation.
 *
 * The scene-tree file structs (@c hob_object, @c hob_node,
 * @c hob_meshdef0, ...) are declared here for the object module's
 * consumers; the on-disk HOB / HMT file formats live in @c hob.h /
 * @c hmt.h.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include <stdint.h>
#include <stddef.h>

#include "math/types.h"    /* math_matrix4x3, math_vec3, math_quat, math_pose */
#include "hal/types.h"     /* hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  decompiler pseudocode scalar compat (public-signature spellings)         */
/* ------------------------------------------------------------------ */

#ifndef _DWORD
typedef uint32_t _DWORD;
#endif
#ifndef _BYTE
typedef uint8_t _BYTE;
#endif

#ifndef BOOL
typedef int BOOL;
#endif

/* __int16 / unsigned __int16 / unsigned __int8 are MSVC builtins on
 * the toolchain that builds this lib; no typedef needed. */

/* ------------------------------------------------------------------ */
/*  Forward decls of shared engine structs                            */
/* ------------------------------------------------------------------ */

struct hal_object;        /* hal (scene-node HAL cache handle) */
struct hob_object;
struct hob_node;
struct hob_meshdef0;
struct hob_face_chain_node;
struct hob_face_header;
struct hob_vertex;
struct object_instance_hdr;
struct object_simple_instance;
struct layer;

/* ------------------------------------------------------------------ */
/*  hal_object (68 B) -- HAL scene-node cache handle                   */
/*                                                                     */
/*  The object module walks meshdef0 chains as hal_object* to reach    */
/*  the shared +0x00 next-link and the +0x0C flags word (uncache /     */
/*  cache-bit tests). Only those two fields are touched here; the rest */
/*  mirror the binary layout for offset fidelity. This is a private    */
/*  copy of hal.lib's internal hal_object (never cross-included).      */
/* ------------------------------------------------------------------ */

#ifndef OBJECT_HAL_OBJECT_DEFINED
#define OBJECT_HAL_OBJECT_DEFINED 1
struct hal_object
{
    struct hal_object *next;          /* +0x00 */
    struct hal_object *prev;          /* +0x04 chain back-link; HAL transparency lists reuse it as a face pointer */
    struct hal_object *indirectObject;/* +0x08 */
    unsigned int flags;               /* +0x0C */
    struct hal_light_node *lightList; /* +0x10 */
    int vertexCount;                  /* +0x14 */
    int normalCount;                  /* +0x18 */
    float distance;                   /* +0x1C */
    void *meshGroupList;              /* +0x20 */
    void *vertexBuffer;               /* +0x24 */
    void *normalBuffer;               /* +0x28 */
    unsigned int cacheFlags;          /* +0x2C */
    int frameId;                      /* +0x30 */
    void *solidCmdList;               /* +0x34 */
    void *transCmdList;               /* +0x38 */
    void *cachedBlocks;               /* +0x3C */
    void *cachedDrawList;             /* +0x40 */
};
_Static_assert(sizeof(struct hal_object) == 68, "hal_object must be 68 bytes");
#endif

/* ------------------------------------------------------------------ */
/*  hal_scene_view (visibility list head + frustum params)               */
/* ------------------------------------------------------------------ */

#include "hal/view.h"           /* struct hal_scene_view */

/* ------------------------------------------------------------------ */
/*  hob_object flag enums                                             */
/* ------------------------------------------------------------------ */

/** @c hob_object.loadFlag1 bit flags (u16 storage). */
enum object_LoadFlag1Bits
{
    OBJ_LOAD1_SIMPLE_ELIGIBLE = 0x1,
    OBJ_LOAD1_REALLOC_TAKEN   = 0x2,
    OBJ_LOAD1_ANIM_TOGGLE     = 0x10,
};

/** @c object_instance_hdr.flagWord alloc-mode / state bits (u16). */
enum object_InstanceFlagWord
{
    OBJ_INST_CALLER_BUFFER    = 0x1,
    OBJ_INST_FROM_SIMPLE_POOL = 0x4,
    OBJ_INST_RETENTION_LOCK   = 0x20,
    OBJ_INST_TRACKED_BIT7     = 0x80,
    OBJ_INST_TRACKED_BIT8     = 0x100,
    OBJ_INST_QUEUED_VISIBLE   = 0x200,
    OBJ_INST_OWNS_MESH_DATA   = 0x1000,
};

/** @c hob_node.flags TRS-composition bits (u32). */
enum hob_node_flag
{
    HOB_NODE_FLAG_TRANSLATE_E        = 0x1,
    HOB_NODE_FLAG_SCALE_E            = 0x2,
    HOB_NODE_FLAG_ROTATE_QUAT_E      = 0x4,
    HOB_NODE_FLAG_DOUBLE_TRANSLATE_E = 0x8,
};

/* ------------------------------------------------------------------ */
/*  hob_object (116 B) -- one loaded model record                     */
/* ------------------------------------------------------------------ */

/** One entry of a part table: packed parent / child / sibling indices plus the scene node. */
struct hob_part_def
{
    unsigned int graphLinkBits;          /* +0x00 four 6-bit part indices (1-based, 0 = none) */
    struct hob_node *node;               /* +0x04 */
};

/** Count-prefixed part table of a model (hob_object.partsHeader). */
struct hob_parts_header
{
    unsigned __int16 partCount;          /* +0x00 */
    unsigned __int16 extraCount;         /* +0x02 mesh bindings to allocate per instance */
    struct hob_part_def parts[1];        /* +0x04 partCount entries */
};

/** Per-LOD mesh group table (hob_object.fgLOD0..3): groups of mesh pointers, each group NULL-terminated. */
struct hob_fg_header
{
    unsigned __int16 groupCount;         /* +0x00 */
    unsigned __int16 _pad02;             /* +0x02 */
    struct hob_meshdef0 *slots[1];       /* +0x04 meshes, a NULL entry ends each group */
};

struct raytest_shape_entry;

struct hob_object
{
    char name[16];                       /* +0x00 NUL-padded model name */
    struct hob_node *sceneRoot;          /* +0x10 LOD0 scene-tree root */
    struct hob_parts_header *partsHeader; /* +0x14 count-prefixed part table */
    struct hob_fg_header *fgLOD0;         /* +0x18 facegroup header, LOD 0 */
    struct hob_fg_header *fgLOD1;         /* +0x1C facegroup header, LOD 1 */
    struct hob_fg_header *fgLOD2;         /* +0x20 facegroup header, LOD 2 */
    struct hob_fg_header *fgLOD3;         /* +0x24 facegroup header, LOD 3 */
    void *partNameTable;                 /* +0x28 10 B/entry part-name index */
    struct object_mesh_dir_entry *meshDirectory; /* +0x2C 12 B/entry mesh directory */
    struct object_anchor_header *anchorTable; /* +0x30 variable named-anchor table */
    float alpha;                         /* +0x34 */
    unsigned __int16 loadFlag1;          /* +0x38 object_LoadFlag1Bits */
    unsigned __int16 instanceCount;      /* +0x3A live-instance refcount */
    unsigned int loadFrameCounter;       /* +0x3C */
    unsigned int reserved40;             /* +0x40 */
    float boundingRadius;                /* +0x44 */
    float boundingRadiusSquared;         /* +0x48 */
    struct math_vec3 boundingSphereCenter; /* +0x4C */
    struct raytest_shape_entry *shapeTable;    /* +0x58 */
    float bbox[6];                       /* +0x5C */
};
_Static_assert(offsetof(struct hob_object, shapeTable) == 0x58, "hob_object.shapeTable at +0x58");

/** Image of a .HOB file: 8-byte header followed by objectCount hob_object records. */
struct hob_file
{
    unsigned int objectCount;            /* +0x00 read as a 16-bit value */
    unsigned int simpleOffset;           /* +0x04 data size without this word; the loaded image is simpleOffset + 4 bytes */
    struct hob_object objects[1];        /* +0x08 */
};

/* ------------------------------------------------------------------ */
/*  hob_node (132 B) -- LOD0 scene-tree node                          */
/* ------------------------------------------------------------------ */

struct hob_node
{
    void *next;                    /* +0x00 sibling */
    void *prev;                    /* +0x04 */
    void *parent;                  /* +0x08 */
    void *child;                   /* +0x0C */
    struct hob_meshdef0 *meshdef0; /* +0x10 mesh chain */
    unsigned int unused14;         /* +0x14 */
    unsigned int unused18;         /* +0x18 */
    struct math_matrix4x3 matrix;  /* +0x1C 12 floats */
    unsigned int flags;            /* +0x4C hob_node_flag */
    struct math_vec3 translate;    /* +0x50 */
    struct math_vec3 scale;        /* +0x5C */
    struct math_quat quat;         /* +0x68 */
    struct math_vec3 altTranslate; /* +0x78 */
};

/* ------------------------------------------------------------------ */
/*  hob_meshdef0 (128 B) -- a mesh in the LOD chain                   */
/* ------------------------------------------------------------------ */

struct hob_meshdef0
{
    void *next;                             /* +0x00 */
    void *prev;                             /* +0x04 */
    void *i2;                               /* +0x08 */
    unsigned int flags;                     /* +0x0C */
    void *i4;                               /* +0x10 */
    unsigned int i5;                        /* +0x14 */
    unsigned int i6;                        /* +0x18 */
    unsigned int reserved1c;                /* +0x1C */
    struct hob_face_chain_node *primDescriptor; /* +0x20 face-chain head */
    struct hob_vertex *positions;           /* +0x24 */
    struct hob_vertex *normals;             /* +0x28 */
    char body[88];                          /* +0x2C */
};

/* ------------------------------------------------------------------ */
/*  hob_face_chain_node (16 B)                                        */
/* ------------------------------------------------------------------ */

struct hob_face_chain_node
{
    struct hob_face_chain_node *next; /* +0x00 */
    struct hob_face_chain_node *prev; /* +0x04 */
    struct hob_face_header *faceData; /* +0x08 face record stream (variable-size records) */
    unsigned int faceCount;   /* +0x0C */
};

/* ------------------------------------------------------------------ */
/*  hob_face_header (12 B)                                            */
/* ------------------------------------------------------------------ */

struct hob_face_header
{
    unsigned int flags;             /* +0x00 bit 2 UV, bit 3 quad (4 verts else 3), bit 4 vertex colours, ... */
    unsigned int layoutWord;        /* +0x04 packed block offsets in DWORDS from the face start:
                                       bits 0..5 UV pairs, 6..11 per-vertex normal indices,
                                       12..17 colours, 18..23 vertex indices, 24..29 face size */
    unsigned __int16 reserved08;    /* +0x08 (LOWORD zero) */
    unsigned __int16 materialIdx;   /* +0x0A HIWORD material index */
};
_Static_assert(sizeof(struct hob_face_header) == 12, "hob_face_header must be 12 bytes");
_Static_assert(offsetof(struct hob_face_header, layoutWord) == 0x04, "hob_face_header.layoutWord at +0x04");
_Static_assert(offsetof(struct hob_face_header, materialIdx) == 0x0A, "hob_face_header.materialIdx at +0x0A");

/* ------------------------------------------------------------------ */
/*  object_hash_slot (12 B) -- one directory bucket record            */
/* ------------------------------------------------------------------ */

struct object_hash_slot
{
    unsigned __int16 next;      /* +0x00 free-list / chain link (0xFFFF = end) */
    unsigned __int16 _pad;      /* +0x02 */
    struct hob_object *modelData; /* +0x04 -> Object[i].name region */
    void *modelBase;            /* +0x08 HOB buffer base (i==0 slot only) */
};

/* ------------------------------------------------------------------ */
/*  object_part (76 B) -- a per-part scene-graph node in an instance  */
/* ------------------------------------------------------------------ */

struct object_part
{
    void *links[4];               /* +0x00 parent/child/next/prev by index */
    struct hal_object *extras;    /* +0x10 head of the mesh-binding chain */
    unsigned int unused14;        /* +0x14 */
    float unused18;               /* +0x18 */
    struct math_matrix4x3 matrix; /* +0x1C 12 floats */
};

/* ------------------------------------------------------------------ */
/*  object_instance_hdr (12 B) -- render-instance header              */
/* ------------------------------------------------------------------ */

struct object_instance_hdr
{
    struct hob_object *modelData;   /* +0x00 back-link to model */
    float *lodDepths;               /* +0x04 float[4] LOD switch depths; NULL selects the default table object_DefaultLodDepths_5F9570 */
    unsigned __int16 flagWord;      /* +0x08 object_InstanceFlagWord */
    unsigned __int8 currentLod;     /* +0x0A */
    unsigned __int8 poolSlotIdx;    /* +0x0B */
};

/* ------------------------------------------------------------------ */
/*  object_simple_instance (156 B) -- hdr + 1 part + 1 extra          */
/* ------------------------------------------------------------------ */

struct object_simple_instance
{
    struct object_instance_hdr header; /* +0x00 (12 B) */
    struct object_part part0;          /* +0x0C (76 B) */
    struct hal_object extra0;          /* +0x58 (68 B) mesh binding + HAL cache state */
};

/* ------------------------------------------------------------------ */
/*  object_deepcopy_instance (88 B header portion; mesh copy follows) */
/* ------------------------------------------------------------------ */

struct object_deepcopy_instance
{
    struct object_instance_hdr header; /* +0x00 (12 B) */
    struct object_part part0;          /* +0x0C (76 B) */
};
_Static_assert(sizeof(struct object_deepcopy_instance) == 88, "object_deepcopy_instance must be 88 bytes");

/* ------------------------------------------------------------------ */
/*  object_mesh_dir_entry (12 B) -- named-mesh directory record       */
/* ------------------------------------------------------------------ */

struct object_mesh_dir_entry
{
    void *meshPtr;      /* +0x00 hob_meshdef0 ptr (0 = end-of-table) */
    char name[7];       /* +0x04 7-char name */
    char _pad;          /* +0x0B */
};

/* ------------------------------------------------------------------ */
/*  object_anchor_header (8 B) -- named-anchor table entry header      */
/* ------------------------------------------------------------------ */

struct object_anchor_header
{
    char name[6];              /* +0x00 6-char anchor name */
    unsigned __int8 partIdx;    /* +0x06 owning part index */
    unsigned __int8 itemCount;  /* +0x07 number of 36 B items */
};

/* ------------------------------------------------------------------ */
/*  object_anchor_item (36 B) -- one anchor frame inside an entry      */
/* ------------------------------------------------------------------ */

struct object_anchor_item
{
    struct math_vec3 position;  /* +0x00 */
    struct math_vec3 axis1;     /* +0x0C */
    struct math_vec3 axis2;     /* +0x18 */
};

/* ------------------------------------------------------------------ */
/*  object_anchor_iter (12 B) -- Begin/Next anchor iterator state      */
/* ------------------------------------------------------------------ */

struct object_anchor_iter
{
    char name[6];               /* +0x00 */
    unsigned __int16 itemCount; /* +0x06 */
    void *nextEntry;            /* +0x08 -> next object_anchor_header */
};

/* ------------------------------------------------------------------ */
/*  Layout assertions                                                 */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct hob_object)             == 116, "hob_object must be 116 bytes");
_Static_assert(sizeof(struct hob_node)               == 132, "hob_node must be 132 bytes");
_Static_assert(sizeof(struct hob_meshdef0)           == 132, "hob_meshdef0 must be 132 bytes");
_Static_assert(sizeof(struct hob_face_chain_node)    ==  16, "hob_face_chain_node must be 16 bytes");
_Static_assert(sizeof(struct object_hash_slot)       ==  12, "object_hash_slot must be 12 bytes");
_Static_assert(sizeof(struct object_part)            ==  76, "object_part must be 76 bytes");
_Static_assert(sizeof(struct object_instance_hdr)    ==  12, "object_instance_hdr must be 12 bytes");
_Static_assert(sizeof(struct object_simple_instance) == 156, "object_simple_instance must be 156 bytes");
_Static_assert(sizeof(struct object_mesh_dir_entry)  ==  12, "object_mesh_dir_entry must be 12 bytes");
_Static_assert(sizeof(struct object_anchor_header)   ==   8, "object_anchor_header must be 8 bytes");
_Static_assert(sizeof(struct object_anchor_item)     ==  36, "object_anchor_item must be 36 bytes");
_Static_assert(sizeof(struct object_anchor_iter)     ==  12, "object_anchor_iter must be 12 bytes");

#ifdef __cplusplus
}
#endif
