#pragma once

/**
 * @file craftFx_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        craftFx.lib translation unit.
 *
 * craftFx.lib is the per-craft engine-glow / vapor-trail billboard emitter: it
 * owns the child message-object handler that, per craft model, identifies the
 * engine + cockpit mesh anchors, rewrites their face materials to an additive
 * glow material, and every frame re-projects the glow / vapor billboard vertex
 * directions relative to the camera.
 *
 * It uses math.lib (TransformPoint / TransformVector / Vec3Normalize /
 * Vec3NormalizeTo) via math's public headers + a ProjectReference. Every
 * other callee -- gsys, hal, halHelper, object, message -- is declared @c extern
 * here and resolves at the final EXE link.
 *
 * Original source file: craft_fx.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

#include "math/types.h"
#include "math/vec.h"

#include "craftFx/craftFx.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  decompiler pseudocode byte/word accessors (little-endian, size-aware)    */
/* ================================================================== */

#define LOBYTE(x)  (*((uint8_t  *)&(x)))
#define HIBYTE(x)  (*((uint8_t  *)&(x) + sizeof(x) - 1))
#define LOWORD(x)  (*((uint16_t *)&(x)))
#define HIWORD(x)  (*((uint16_t *)&(x) + 1))

/**
 * @brief Engine assertion reporter (gsys.lib, gsys/log.h). Stands in for the
 *        CRT _assert(msg, file, line) calls of craft_fx.c and is not compiled
 *        out in Release.
 */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_RENDER   0x4u

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

/** @brief HAL texture-format descriptor. Original: hal_texture_format. */
struct hal_texture_format
{
    uint8_t  fmtVersion;    /**< +0x00. */
    uint8_t  alphaMapScaleExp;  /**< +0x01. */
    int16_t  formatWord;    /**< +0x02. */
};

/** @brief HAL material descriptor. Original: hal_material. */
#pragma pack(push, 1)
struct hal_material
{
    int16_t  type;          /**< +0x00: 0 = free, low bit = has texture. */
    uint16_t index;         /**< +0x02: texture slot index if textured.  */
    float    ambient;       /**< +0x04. */
    float    diffuse;       /**< +0x08. */
    float    specular;      /**< +0x0C. */
    uint8_t  shininess;     /**< +0x10. */
    int16_t  field_11;      /**< +0x11: unaligned 2-byte. */
    char     field_13;      /**< +0x13. */
    char     name[16];      /**< +0x14..+0x23. */
};
#pragma pack(pop)

/** @brief HAL texture info block (craftFx reads texture_format only). Original: hal_tex_info. */
struct hal_tex_info
{
    uint8_t *data;
    void    *extraDataPtr1;
    int      extraDataPtr2;
    int      extraDataPtr3;
    int      extraDataPtr4;
    int      extraDataPtr5;
    int      extraDataPtr6;
    int      extraDataPtr7;
    int      palette_offset;
    char    *name;
    int16_t  width;
    int16_t  height;
    struct hal_texture_format texture_format;
    uint8_t  transparentColorR;
    uint8_t  transparentColorG;
    uint8_t  transparentColorB;
    uint8_t  transparentColorA;
};

/** @brief Texture-record resource layout (record size + tex_info). Original: craftFx_material. */
struct craftFx_material
{
    uint32_t recordSize;            /**< +0x00: record size in bytes. */
    struct hal_tex_info texInfo;    /**< +0x04. */
};
_Static_assert(sizeof(struct craftFx_material) == 56, "craftFx_material must be 56 bytes");
_Static_assert(offsetof(struct craftFx_material, texInfo) == 0x04, "craftFx_material.texInfo must be at +0x04");

_Static_assert(sizeof(struct hal_material) == 36, "hal_material must be 36 bytes");
_Static_assert(offsetof(struct hal_material, field_11) == 0x11, "hal_material.field_11 must be at +0x11");
_Static_assert(offsetof(struct hal_material, name) == 0x14, "hal_material.name must be at +0x14");
_Static_assert(sizeof(struct hal_texture_format) == 4, "hal_texture_format must be 4 bytes");
_Static_assert(offsetof(struct hal_texture_format, formatWord) == 2,
               "hal_texture_format.formatWord must be at +0x02");
_Static_assert(sizeof(struct hal_tex_info) == 52, "hal_tex_info must be 52 bytes");
_Static_assert(offsetof(struct hal_tex_info, texture_format) == 0x2C,
               "hal_tex_info.texture_format must be at +0x2C");
_Static_assert(offsetof(struct hal_tex_info, transparentColorR) == 0x30,
               "hal_tex_info.transparentColorR must be at +0x30");

/** @brief HOB vertex (packed 16-bit position / normal). Original: hob_vertex. */
struct hob_vertex
{
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t tail;
};
_Static_assert(sizeof(struct hob_vertex) == 8, "hob_vertex must be 8 bytes");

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

/** @brief HOB mesh definition (craftFx walks primDescriptor / positions / normals). Original: hob_meshdef0. */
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
    struct hob_vertex     *positions;
    struct hob_vertex     *normals;
    char     body[88];
};
_Static_assert(sizeof(struct hob_meshdef0) == 132, "hob_meshdef0 must be 132 bytes");

/** @brief HOB model definition (craftFx reads name only). Original: hob_object. */
struct hob_object
{
    char     name[16];
    uint8_t  tail[100];
};
_Static_assert(sizeof(struct hob_object) == 116, "hob_object must be 116 bytes");

/** @brief Object instance header. Original: object_instance_hdr. */
struct object_instance_hdr
{
    struct hob_object *modelData;
    float   *lodDepths;             /**< +0x04: float[4] LOD switch depths; NULL selects the object default table. */
    uint16_t flagWord;
    uint8_t  currentLod;
    uint8_t  poolSlotIdx;
};
_Static_assert(sizeof(struct object_instance_hdr) == 12, "object_instance_hdr must be 12 bytes");
_Static_assert(offsetof(struct object_instance_hdr, lodDepths) == 0x04, "object_instance_hdr.lodDepths must be at +0x04");

/** @brief Object part (craftFx reads part0.matrix). Original: object_part. */
struct object_part
{
    void    *links[4];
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

/** @brief HOB instance (craftFx reads part0.matrix). Original: object_simple_instance. */
struct object_simple_instance
{
    struct object_instance_hdr header;
    struct object_part part0;
    struct object_extra extra0;
};
_Static_assert(sizeof(struct object_simple_instance) == 156, "object_simple_instance must be 156 bytes");

/** @brief Mesh directory lookup entry. Original: object_mesh_dir_entry. */
struct object_mesh_dir_entry
{
    struct hob_meshdef0 *meshPtr;   /**< +0x00. */
    char     name[7];               /**< +0x04. */
    char     _pad;                  /**< +0x0B. */
};
_Static_assert(sizeof(struct object_mesh_dir_entry) == 12, "object_mesh_dir_entry must be 12 bytes");
_Static_assert(offsetof(struct object_mesh_dir_entry, name) == 0x04, "object_mesh_dir_entry.name must be at +0x04");

/** @brief Message-object node (craftFx reads vars / Id / target). Original: message_object. */
struct message_object
{
    int   (__cdecl *callback)(struct message_object *, uint16_t, void *);
    void  *vars;
    math_vec3 *positionPtr;
    struct object_simple_instance *target;
    int    unk10;
    uint16_t flagWord;
    uint16_t Id;
    uint8_t  omemSlotIdx;
    uint8_t  priority;
    uint8_t  dispatchDepth;
    uint8_t  nodeCount;
    uint16_t nodeIds[16];
};
_Static_assert(sizeof(struct message_object) == 60, "message_object must be 60 bytes");

/** @brief Camera pose record (craftFx reads matrix translation). Original: camera_state. */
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

    uint8_t  _guardpad[160];        /* +0x58: opaque remainder to the real 248 B record */
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

/** @brief Per-viewport render record (craftFx reads activeCamera). Original: viewport_state. */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;

    uint8_t  _guardpad[292];        /* +0x8: opaque remainder to the real 300 B record */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

/** @brief LOD depth thresholds installed on the craft instance header. Original: craftFx_lod_depths. */
struct craftFx_lod_depths
{
    float lodMinDepth[4];           /**< +0x00: per-LOD switch depths. */
};
_Static_assert(sizeof(struct craftFx_lod_depths) == 16, "craftFx_lod_depths must be 16 bytes");

/** @brief Per-craft FX state (0x34 B; vars of the child message-object). Original: craftFx_state. */
struct craftFx_state
{
    uint16_t msgObjId;                          /**< +0x00: Id of the parent craft message object. */
    int16_t  craftType;                         /**< +0x02: model index 0..8, -1 = unknown model. */
    struct object_simple_instance *instance;    /**< +0x04: craft model instance. */
    struct object_mesh_dir_entry *wndMesh;      /**< +0x08: "wnd_a" entry. */
    struct object_mesh_dir_entry *crmAMesh;     /**< +0x0C: "crm_a" entry (koelsch only). */
    struct object_mesh_dir_entry *crmBMesh;     /**< +0x10: "crm_b" entry (koelsch only). */
    struct object_mesh_dir_entry *eng[2];       /**< +0x14: "eng_a" / "eng_b" entries. */
    struct hob_vertex *eng_vert[2];             /**< +0x1C: 0x80-byte copies of the eng mesh positions. */
    uint16_t eng_24[2];                         /**< +0x24: written 0, never read. */
    uint8_t  field_28[4];                       /**< +0x28: no accessor. */
    float    glowRampStart;                     /**< +0x2C. */
    float    glowRampEnd;                       /**< +0x30. */
};
_Static_assert(sizeof(struct craftFx_state) == 0x34, "craftFx_state must be 0x34 bytes");
_Static_assert(offsetof(struct craftFx_state, msgObjId) == 0x00, "craftFx_state.msgObjId must be at +0x00");
_Static_assert(offsetof(struct craftFx_state, craftType) == 0x02, "craftFx_state.craftType must be at +0x02");
_Static_assert(offsetof(struct craftFx_state, instance) == 0x04, "craftFx_state.instance must be at +0x04");
_Static_assert(offsetof(struct craftFx_state, wndMesh) == 0x08, "craftFx_state.wndMesh must be at +0x08");
_Static_assert(offsetof(struct craftFx_state, crmAMesh) == 0x0C, "craftFx_state.crmAMesh must be at +0x0C");
_Static_assert(offsetof(struct craftFx_state, crmBMesh) == 0x10, "craftFx_state.crmBMesh must be at +0x10");
_Static_assert(offsetof(struct craftFx_state, eng) == 0x14, "craftFx_state.eng must be at +0x14");
_Static_assert(offsetof(struct craftFx_state, eng_vert) == 0x1C, "craftFx_state.eng_vert must be at +0x1C");
_Static_assert(offsetof(struct craftFx_state, eng_24) == 0x24, "craftFx_state.eng_24 must be at +0x24");
_Static_assert(offsetof(struct craftFx_state, field_28) == 0x28, "craftFx_state.field_28 must be at +0x28");
_Static_assert(offsetof(struct craftFx_state, glowRampStart) == 0x2C, "craftFx_state.glowRampStart must be at +0x2C");
_Static_assert(offsetof(struct craftFx_state, glowRampEnd) == 0x30, "craftFx_state.glowRampEnd must be at +0x30");

/* ================================================================== */
/*  craftFx-owned data globals (craftFx_globals.c)                    */
/* ================================================================== */

extern struct craftFx_lod_depths  craftFx_LodDepths_5E95D0;
extern struct craftFx_lod_depths *craftFx_LodDepthsTable_5E95E0[9];
extern uint16_t  craftFx_NewMatIdx_70815C;
extern math_vec3 craftFx_GlowNormalCache_645F80[16];
extern uint16_t  craftFx_GlowNormalCacheIdx_646040[16];
extern uint16_t  craftFx_GlowViewDirCacheIdx_646060[16];
extern math_vec3 craftFx_GlowViewDirCache_646080[16];

/* craftFx-owned string / rodata constants (craftFx_globals.c). */
extern char CRAFT_FX_X_5E9604[48];
extern char DATA_NEQ_NULL_5E9634[16];
extern char AWING_5E9644[8];
extern char VWING_5E964C[8];
extern char XWING_5E9654[8];
extern char YWING_5E965C[8];
extern char SNOWSPEEDER_5E9664[12];
extern char FALCON_5E9670[8];
extern char TIE_INTER_5E9678[12];
extern char KOELSCH_5E9684[8];
extern char T16_5E968C[4];
extern char WND_A_5E9690[8];
extern char CRAFT_FX_X_5E9698[48];
extern char VAR_ENG_VERT_I_NEQ_NULL_5E96C8[28];
extern char ENG_C_5E96E4[8];
extern char CRM_A_5E96EC[8];
extern char CRM_B_5E96F4[6];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern int      game_DataResourceId_7051F0;
extern int      game_ThreadIndex_704FF0;
extern uint8_t  l3d_PrecacheModeFlag_7041E0;
extern uint32_t render_FrameCounter_704FE4;
extern uint16_t message_GroupIds_7071A0[32];
extern struct viewport_state viewport_States_705000[1];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* gsys */
int   __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path);
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
int   __stdcall gsys_LoadResource_586E60(int threadId, uint16_t *asyncStatus, int resourceIndex,
                                         const char *resourceName, int16_t loadFlags);
char  __stdcall gsys_GetData_587500(int threadId, void *syncStatus, unsigned int handleIndex,
                                    int resourceIndex, int size, void *destBuffer);
char  __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);
void  __stdcall gsys_free_584960(void *ptr);

/* hal / halHelper */
void   __cdecl  halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo, struct hal_tex_info *relocBase);
int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo, char useDefaults);

/* object */
struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(struct object_instance_hdr *instance,
                                                                      const char *name);
void  __cdecl object_RemapFaceMaterials_471DCC(struct hob_meshdef0 *mesh, uint16_t matchMatIdx, uint16_t newMatIdx);

/* message */
struct message_object *__cdecl message_GetById_46E422(uint16_t id);
math_pose    *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void     __cdecl message_DestroyObject_46E051(uint16_t msgId);

#ifdef __cplusplus
}
#endif
