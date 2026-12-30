#pragma once

/**
 * @file object.h
 * @brief Public API for the object module -- the object-instance /
 *        model-directory / scene-tree system of the Scoundrel engine.
 *
 * The object module owns:
 *   - a 25-bucket hash-chained model directory (loaded HOB/HMT models),
 *   - a 96-slot "simple instance" pool (156 B blocks) + a 128-entry
 *     instance-pool free list,
 *   - LOD-mesh caching / uncaching against the HAL,
 *   - named-anchor iteration,
 *   - per-instance colour tinting,
 *   - visibility-queued scene submission.
 *
 * All struct layouts are binary-faithful (see @c object_types.h). The
 * per-model file formats live in @c hob.h (HOB mesh) and @c hmt.h
 * (HMT material table).
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include <stdint.h>

#include "object/object_types.h"
#include "object/entity.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- */
/*  Directory lifecycle                                              */
/* ---------------------------------------------------------------- */

/**
 * @brief Test whether a point lies inside an axis-aligned box.
 * @param point Point as {x, y, z} floats.
 * @param box Box record with the layout above.
 * @param ignoreY Non-zero to skip the y test.
 * @return 1 when the point is inside, 0 otherwise.
 */
int __cdecl object_IsPointInBox_46F76E(const float *point, const float *box, int ignoreY);
/**
 * @brief Initialise the model directory subsystem.
 * @return void
 * @details One-shot init: zeros the 25-bucket hash table, builds the 96-slot hash-pool + 128-entry
 *          instance-pool free lists, and allocates the 156 B x 96 simple-blocks workspace.
 *
 * Original: object.c
 */
void __cdecl object_InitDirectory_46F820(void);
/**
 * @brief Free every loaded model's HOB buffer (shutdown teardown).
 * @return void
 * @details Walks all 25 hash buckets; for each occupied slot frees the slot's modelBase (the HOB
 *          allocation) then pops it from the bucket chain.
 */
void __cdecl object_FreeAllModels_46F942(void);

/* ---------------------------------------------------------------- */
/*  Model loading + directory query                                  */
/* ---------------------------------------------------------------- */

/**
 * @brief Load a model: <base>_HMT (omat) + <base>_HOB (opkg), parse, register in the 25-bucket model
 *        directory.
 * @param path Model base name (e.g. "box", "awing").
 * @param tint Optional 3-float RGB tint (NULL = none).
 * @param lodFlags HMT texture LOD-reduction flags (16-bit; only bits 0x2 / 0x4 are tested).
 * @param meshFlagsOrMask Optional OR-mask applied to every meshdef0.
 * @details A model whose HMT file does not exist or has no materials loads nothing and is no error.
 *          An HMT file that is empty, cannot be read or is damaged, and a HOB file that is missing or has one of these
 *          faults, is not loaded and logged with the reason; the game goes on, and object_HasModel_4705EB does not find
 *          the model. Too little memory ends the program.
 *
 * Original: object.c
 */
void __cdecl object_LoadModel_46FA6C(const char *path, float *tint, uint16_t lodFlags, int meshFlagsOrMask);
/**
 * @brief Test whether a model with the given name is in the directory.
 * @param name NUL-terminated model name (first 16 bytes significant).
 * @return TRUE if the model is loaded, FALSE otherwise.
 * @details Hash + chain-walk + 16-char name-match; boolean result only.
 */
BOOL __cdecl object_HasModel_4705EB(const char *name);
/**
 * @brief Look up a model by name, returning it only if it is 'simple'.
 * @param name NUL-terminated model name.
 * @return hob_object pointer if found AND simple; NULL otherwise.
 * @details Same hash + chain-walk + name-match preamble as HasModel, with an additional filter by
 *          loadFlag1 bit 0 (OBJ_LOAD1_SIMPLE_ELIGIBLE).
 */
struct hob_object *__cdecl object_LookupSimpleModel_47136C(const char *name);

/* ---------------------------------------------------------------- */
/*  Instance allocation / disposal                                   */
/* ---------------------------------------------------------------- */

/**
 * @brief Look up a model by name and allocate a render-instance.
 * @param name NUL-terminated model name (first 16 bytes significant).
 * @return Allocated render-instance pointer; NULL if not found.
 * @details Hash + chain-walk + name-match; on hit, allocate the per-instance struct (simple-pool fast
 *          path or general gsys_Malloc) and populate it from the model's partsHeader + fgLOD0 metadata.
 *
 * Original: object.c
 */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
/**
 * @brief Allocate (or re-init) a 156 B simple instance for a single-mesh / single-part model.
 * @param modelData Pre-resolved hob_object pointer.
 * @param instanceOrNull Optional 156 B scratch buffer to re-use; NULL triggers a fresh
 *       gsys_Malloc(0x9C).
 * @return Initialised 156 B instance header pointer.
 *
 * Original: object.c
 */
struct object_instance_hdr *__cdecl object_AllocSimpleInstance_470B6F(struct hob_object *modelData, void *instanceOrNull);
/**
 * @brief Look up a simple-mesh model by name and deep-copy its mesh data into a fresh standalone
 *        instance.
 * @param name NUL-terminated model name.
 * @return Standalone instance pointer; NULL if not found.
 *
 * Original: object.c
 */
struct object_deepcopy_instance *__cdecl object_LookupAndDeepCopy_470C63(const char *name);
/**
 * @brief Dispose of an instance: decrement refcount, return pool slots, and release the buffer per its
 *        alloc-mode flagWord.
 * @param instance Instance pointer to dispose.
 *
 * Original: object.c
 */
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
/**
 * @brief Release the instance's pool slot back to the free-list unless retention-locked (flagWord bit
 *        5).
 * @param instance Instance whose pool slot may be released.
 */
void __cdecl object_ReleasePoolSlot_471C01(struct object_instance_hdr *instance);

/* ---------------------------------------------------------------- */
/*  Instance mutation (tint / flags / LOD / materials)               */
/* ---------------------------------------------------------------- */

/**
 * @brief Modulate an instance's colour data by combining the model's original colours with a
 *        byte-precision RGBA tint.
 * @param instance Instance header. Only @c header.modelData and @c part0.extras are read, so a
 *       deep-copy instance (same header + part0 prefix) is accepted too.
 * @param tintRGBA 4-byte RGBA tint multiplier (0..255 -> Q8.8).
 * @details Source colours come from the first face chain of the model's LOD0 mesh
 *          (modelData->sceneRoot->meshdef0->primDescriptor); the tinted result is written into the
 *          instance's own face chain (part0.extras->meshGroupList).
 */
void __cdecl object_RetintInstance_470E81(struct object_simple_instance *instance, const struct hal_color_rgba *tintRGBA);
/**
 * @brief Switch an instance's bound LOD level by rebuilding its extras-chains to reference the target
 *        LOD's meshdef0 ptrs.
 * @param instance Render-instance to rebind (not deep-copy).
 * @param lodIdx Target LOD level, 0..3.
 */
void __cdecl object_SetInstanceLod_47147E(struct object_instance_hdr *instance, int lodIdx);
/**
 * @brief Return the model's alpha (hob_object.alpha).
 * @param instance Instance header; only modelData is read.
 * @return The model's alpha value. No call site exists in the binary.
 */
float __cdecl object_GetAlpha_471D73(struct object_instance_hdr *instance);
/**
 * @brief Polymorphic flag-mask write -- dispatch to LOD0-tree or single-mesh-chain flag setter based on
 *        which target is given.
 * @param instance Optional instance (NULL = single-chain mode).
 * @param mesh Single meshdef0 chain head (used when instance NULL).
 * @param setMask Bits to force ON.
 * @param clearMask Bits to force OFF.
 */
void __cdecl object_SetFlags_471D89(struct object_instance_hdr *instance, struct hob_meshdef0 *mesh, unsigned int setMask, unsigned int clearMask);
/**
 * @brief Remap face material indices within a meshdef0's face chain.
 * @param mesh Meshdef0 whose faces to remap. NULL is a no-op.
 * @param matchMatIdx Material index to match; 0xFFFF = wildcard.
 * @param newMatIdx Replacement material index.
 */
void __cdecl object_RemapFaceMaterials_471DCC(struct hob_meshdef0 *mesh, unsigned __int16 matchMatIdx, unsigned __int16 newMatIdx);

/* ---------------------------------------------------------------- */
/*  Part / mesh lookup                                               */
/* ---------------------------------------------------------------- */

/**
 * @brief Look up a part by name within an instance, optionally returning the part's scene-tree root
 *        pointer.
 * @param instance Render instance to look up the part in.
 * @param name NUL-terminated part name (effective max 9 chars).
 * @param outScenePtr Optional out-param; receives the part's scene-tree root (hob_node *) on match.
 *       NULL skips.
 * @return Pointer to parts[partIdx] on match; NULL on no match.
 */
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance, const char *name, struct hob_node **outScenePtr);
/**
 * @brief Look up a named mesh in the model's mesh-directory table by its 7-char name; return the
 *        matching entry pointer.
 * @param instance Render instance (used to reach modelData).
 * @param name NUL-terminated mesh name (effective max 7 chars).
 * @return Pointer to the matching directory entry on match; NULL otherwise.
 */
struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(struct object_instance_hdr *instance, const char *name);

/* ---------------------------------------------------------------- */
/*  Named-anchor query / iteration                                   */
/* ---------------------------------------------------------------- */

/**
 * @brief Look up an anchor by name; return its itemCount, optionally returning its 0-based position in
 *        the table.
 * @param instance Render instance whose model's anchor table.
 * @param name 6-char anchor name.
 * @param outAnchorIdx Optional out-param: matched anchor's 0-based index. NULL skips.
 * @return itemCount of the matched anchor; 0 on no match.
 */
int  __cdecl object_GetAnchorItemCount_471E76(struct object_instance_hdr *instance, const char *name, _DWORD *outAnchorIdx);
/**
 * @brief Look up a named anchor, compute the part's cumulative scene-graph transform, and write the
 *        transformed anchor frame.
 * @param instance Render instance to look up against.
 * @param name 6-char anchor name.
 * @param itemIdx Item index; clamped to last item if OOB.
 * @param dst Output array of 3 math_vec3s.
 * @param outMatrix Optional caller-supplied matrix buffer.
 * @param useCallerMatrix Non-zero + outMatrix -> use it directly.
 * @return 1 on success; 0 on no match.
 */
int  __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name, int itemIdx, struct math_vec3 *dst, struct math_matrix4x3 *outMatrix, int useCallerMatrix);
/**
 * @brief Generalised anchor transform lookup -- by name (returns matched index) or by index (skips name
 *        search).
 * @param instance Render instance to look up against.
 * @param name 6-char anchor name (NUL-terminated within 6 chars, or exactly 6); NULL = index mode.
 * @param itemIdx Item index; clamped to last if OOB.
 * @param anchorIdxRef Anchor index reference -- OUTPUT in name mode, INPUT in index mode. Non-NULL in
 *       both.
 * @param dst Output array of 3 math_vec3s: [position, axis1, axis2] in world space.
 * @param outMatrix Optional matrix buffer (same in/out semantics as in GetAnchorTransform).
 * @param useCallerMatrix Non-zero + outMatrix -> skip the chain walk and use outMatrix as the
 *       cumulative transform.
 * @return 1 on successful transform; 0 on no name match (name mode only -- index mode never returns 0
 *         here).
 * @details The 'Ex' variant of object_GetAnchorTransform_471F3F. The extra anchorIdxRef parameter is
 *          in/out depending on mode:
 *
 * Original: object.c
 */
int  __cdecl object_GetAnchorTransformEx_47213F(struct object_instance_hdr *instance, const char *name, int itemIdx, int *anchorIdxRef, struct math_vec3 *dst, struct math_matrix4x3 *outMatrix, int useCallerMatrix);
/**
 * @brief Find a named anchor in the model's anchor table and return one of its items.
 * @param instance Instance header whose model's anchor table is searched.
 * @param name Anchor name.
 * @param itemIdx Index of the item to return.
 * @return Pointer to the item, or NULL when no anchor has that name.
 */
struct object_anchor_item *__cdecl object_FindAnchorItem_472398(struct object_instance_hdr *instance, const char *name, int itemIdx);
/**
 * @brief Initialise an anchor iterator with the model's first anchor.
 * @param instance Render instance whose model's anchor table.
 * @param iter Output iterator state (12 bytes, overwritten).
 * @return 1 on success; 0 when no anchors.
 */
char __cdecl object_FirstAnchor_47244E(struct object_instance_hdr *instance, struct object_anchor_iter *iter);
/**
 * @brief Advance an anchor iterator to the next entry.
 * @param iter Iterator state to advance.
 * @return 1 on successful advance; 0 at end of table.
 */
char __cdecl object_NextAnchor_4724C7(struct object_anchor_iter *iter);

/* ---------------------------------------------------------------- */
/*  Visibility submission                                            */
/* ---------------------------------------------------------------- */

/**
 * @brief Per-frame visibility test + render-queue prepend.
 * @param camera View descriptor (sceneRoot is read+written).
 * @param header Instance to test/queue.
 * @param point World-space test point (sphere centre).
 * @param radius Bounding-sphere radius.
 * @return 1 if visible and queued; 0 if culled.
 */
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header, struct math_vec3 *point, float radius);
/**
 * @brief Frustum visibility check (no queue side-effect).
 * @param camera View descriptor.
 * @param unused Caller-supplied; passed as viewMatrix=NULL downstream.
 * @param point World-space test point.
 * @param radius Bounding-sphere radius.
 * @return TRUE if visible.
 */
BOOL __cdecl object_IsVisible_4719A6(struct hal_scene_view *camera, int unused, struct math_vec3 *point, float radius);
/**
 * @brief Variant of QueueIfVisible for sub-parts (header followed in-place by its per-part matrix +
 *        queue links).
 * @param camera View descriptor.
 * @param part Sub-part instance header.
 * @param point World-space compact transform (sphere centre).
 * @param radius_base Base bounding radius.
 * @param radius_lod_scale Per-LOD radius scale / mix-back coefficient.
 * @return 1 if visible and queued; 0 if culled.
 */
int  __cdecl object_QueuePartIfVisible_4719C9(struct hal_scene_view *camera, struct object_instance_hdr *part, struct math_pose *point, float radius_base, float radius_lod_scale);

/* ---------------------------------------------------------------- */
/*  HAL uncache                                                      */
/* ---------------------------------------------------------------- */

/**
 * @brief Release HAL state for every mesh in all 4 LOD facegroup chains of a model.
 * @param model The model whose HAL state to release.
 * @return Not meaningful (callers ignore it).
 *
 * Original: object.c
 */
int  __cdecl object_UncacheAllLodMeshes_47121D(struct hob_object *model);
/**
 * @brief Release HAL state for a specific model, or for every eligible model in the directory when
 *        modelRef is NULL.
 * @param modelRef Address of a hob_object*; or NULL for bulk-all.
 */
void __cdecl object_UncacheModel_4712D5(struct hob_object **modelRef);
/**
 * @brief Uncache HAL state for every meshdef0 in an instance's scene tree (entry-point wrapper).
 * @param instance Render instance whose scene-tree to uncache.
 */
void __cdecl object_UncacheInstance_473139(struct object_instance_hdr *instance);
/**
 * @brief Recursively walk a scene-tree and uncache HAL state on every currently-cached meshdef0 (flags
 *        bit 4 set).
 * @param node Scene-tree subtree root; NULL is a no-op.
 *
 * Original: object.c
 */
void __cdecl object_UncacheSceneTree_47314F(struct hob_node *node);

/* ---------------------------------------------------------------- */
/*  Internal scene-fixup helpers (exported for the loader)           */
/* ---------------------------------------------------------------- */

/**
 * @brief Walk the scene tree and cache (precompile) every mesh that is NOT in the model's mesh
 *        directory.
 * @param sceneNode Scene-tree root.
 * @param keptList hob_object.meshDirectory: 12-byte entries, a NULL mesh pointer ends the list.
 * @details Each such mesh goes through hal_CacheObject_56B4B0(mesh, NULL, NULL), which builds its
 *          persistent command lists. Listed meshes are skipped; nothing is uncached.
 */
void __cdecl object_CacheUnlistedMeshes_46F9BA(struct hob_node *sceneNode, struct object_mesh_dir_entry *keptList);
/**
 * @brief Masked flag-bit write across a meshdef0 chain.
 * @param mesh Head of meshdef0 chain (linked via .next). NULL no-op.
 * @param setMask Bits to force ON.
 * @param clearMask Bits to force OFF.
 */
void __cdecl object_SetMeshFlagBits_47253E(struct hob_meshdef0 *mesh, unsigned int setMask, unsigned int clearMask);
/**
 * @brief Recursive scene-tree walker applying a flag-mask update to every meshdef0 chain hanging off
 *        the tree.
 * @param sceneNode Root of the subtree to walk; NULL is a no-op.
 * @param setMask Bits to force ON.
 * @param clearMask Bits to force OFF.
 */
void __cdecl object_ApplyFlagsToLod0_472574(struct hob_node *sceneNode, unsigned int setMask, unsigned int clearMask);
/**
 * @brief Walk a meshdef0 chain; rebase pointer fields and translate face material indices through the
 *        HMT-side material map.
 * @param mesh Head of meshdef0 chain. NULL is a no-op.
 * @param bufferBase Primary rebase delta (post-realloc buffer base).
 * @param origBase Secondary rebase delta (original buffer base).
 * @param matIdMap HMT-to-HAL material translation table; NULL skips.
 * @param keptList Address of a 12 B-stride kept-alive list (0-term).
 */
void __cdecl object_FixupMeshChain_4725D4(struct hob_meshdef0 *mesh, int bufferBase, int origBase, unsigned __int16 *matIdMap, struct object_mesh_dir_entry *keptList);
/**
 * @brief LOD0 scene-tree fixup + per-node transform-matrix builder.
 * @param sceneNode LOD0 subtree root; NULL is a no-op.
 * @param bufferBase Primary rebase delta; forwarded unchanged.
 * @param origBase Secondary rebase delta; forwarded.
 * @param matIdMap HMT-to-HAL material map; forwarded.
 * @param keptList Kept-alive list address; forwarded.
 */
void __cdecl object_SetupLod0Mesh_4727A4(struct hob_node *sceneNode, int bufferBase, int origBase, unsigned __int16 *matIdMap, struct object_mesh_dir_entry *keptList);
/**
 * @brief Multiply per-vertex / per-face RGB byte channels in a meshdef0 chain by a 3-float tint vector,
 *        clamping to [0,255].
 * @param mesh Head of meshdef0 chain. NULL is a no-op.
 * @param tintRGB 3-element float array [tintR, tintG, tintB].
 */
void __cdecl object_ApplyColorTint_4729D4(struct hob_meshdef0 *mesh, const float *tintRGB);
/**
 * @brief Recursive scene-tree walker applying an RGB tint to every meshdef0 chain hanging off the tree.
 * @param sceneNode Root of the subtree to walk; NULL is a no-op.
 * @param tintRGB 3-element float array; forwarded unchanged.
 * @return Not meaningful (callers ignore it).
 */
int *__cdecl object_ApplyTintToLod0_4730EC(struct hob_node *sceneNode, const float *tintRGB);

#ifdef __cplusplus
}
#endif
