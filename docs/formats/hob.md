# HOB: models

A HOB file holds the meshes of one model or of a set of models: their scene trees, levels of detail, named parts,
anchors and collision shapes. The model loader reads it after the model's [HMT](hmt.md) file, turns its offsets
into pointers in place and registers every object of the file in the model directory.

| Property | Value |
|----------|-------|
| File names | `<model>_HOB` in `DATA.HDR` / `DATA.DAT` ([DAT/HDR](dat-hdr.md)), next to `<model>_HMT` |
| Byte order | little-endian |
| Read by | `src/libs/roguepc/main/object/src/object_model.c` (`object_LoadModel_46FA6C`), `src/libs/roguepc/main/object/src/object_scene.c` (`object_SetupLod0Mesh_4727A4`, `object_FixupMeshChain_4725D4`), checked by `object_CheckHob` (`src/libs/roguepc/main/object/src/object_model_check.c`) |
| Written by | nothing |

## Overview

The file starts with an 8-byte header and an array of object records. Everything else is reached through file
offsets (0 = none): the loader adds the address of the loaded file to each offset, so the records become the
engine's runtime structures without copying. The order of the records after the object array is not fixed;
the reader follows the offsets.

```mermaid
flowchart TB
    header[Header] --> objects[Object records]
    objects --> parts[Part table] --> nodes
    objects -- sceneRoot --> nodes[Scene nodes]
    objects --> lod[LOD tables 0..3] --> meshes
    objects --> dir[Mesh directory] --> meshes
    objects --> names[Part names]
    objects --> anchors[Anchors]
    objects --> shapes[Collision shapes]
    nodes -- mesh chain --> meshes[Meshes]
    meshes --> chains[Face chain] --> faces[Faces]
    meshes --> positions[Positions]
    meshes --> normals[Normals]
    faces -. material index .-> hmt[HMT materials]
```

One object is one model the game can place: the name in its record is the name `object_LookupAndAllocInstance_4706D7`
looks up. A model is a tree of **parts**; each part is a scene node with its transform and a chain of meshes. A
mesh is a vertex array, a normal array and a list of faces. Each face names a material of the HMT file.

The C types are in `src/libs/roguepc/main/object/include/object/hob.h` and `object_types.h`.

## Header

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `objectCount` | Number of object records. 1 to 19 in the game files. |
| 0x02 | `u16` | `reserved_02` | 0; the engine reads the count as 16 bits. |
| 0x04 | `u32` | `unk_04` | Read only by a reallocating load path that the game never takes; see [Open questions](#open-questions). |

The object records follow at offset 8.

## Object record

116 bytes, `struct hob_object`. Offsets are file offsets on disk and pointers after loading.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[16]` | `name` | Model name, NUL-padded. |
| 0x10 | `u32` | `sceneRoot` | Root [scene node](#scene-node) (part 0); 0 = none. |
| 0x14 | `u32` | `partsHeader` | [Part table](#part-table); 0 = none. |
| 0x18 | `u32[4]` | `fgLOD0`..`fgLOD3` | [LOD tables](#lod-tables) for levels 0 to 3; 0 = the level is missing. Level 0 is present in every object of the game files. |
| 0x28 | `u32` | `partNameTable` | [Part names](#part-names). |
| 0x2C | `u32` | `meshDirectory` | [Mesh directory](#mesh-directory). |
| 0x30 | `u32` | `anchorTable` | [Anchors](#anchors). |
| 0x34 | `f32` | `alpha` | Returned by `object_GetAlpha_471D73`. 0.05 to 5.0 in the game files. |
| 0x38 | `u16` | `loadFlag1` | Runtime: set by the loader. 0 on disk. |
| 0x3A | `u16` | `instanceCount` | Runtime: number of live instances. 0 on disk. |
| 0x3C | `u32` | `loadFrameCounter` | Runtime: frame of the load. 0 on disk. |
| 0x40 | `u32` | `reserved40` | 0. |
| 0x44 | `f32` | `boundingRadius` | Radius of the model, used to cull frontend models. |
| 0x48 | `f32` | `boundingRadiusSquared` | Radius value of the collision sphere (`raytest_GetCachedBoundingSphere_465E74`). |
| 0x4C | `f32[3]` | `boundingSphereCenter` | Center of the bounding sphere in model space. |
| 0x58 | `u32` | `shapeTable` | [Collision shapes](#collision-shapes). |
| 0x5C | `f32[6]` | `bbox` | Bounding box: minimum X, Y, Z, then maximum X, Y, Z. |

`partNameTable`, `meshDirectory`, `anchorTable` and `shapeTable` are rebased without a test for 0: every object
of the game files has all four.

## Part table

The part table lists the scene nodes that make up the model and how they link. `struct hob_parts_header`:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `partCount` | Number of parts. 1 to 35 in the game files. |
| 0x02 | `u16` | `extraCount` | Number of meshes of all parts at level 0 (the slots of the LOD 0 table). An instance allocates one mesh binding per mesh. |
| 0x04 | part entry [`partCount`] | `parts` | 8 bytes each. |

Part entry (`struct hob_part_def`):

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `graphLinkBits` | Four 6-bit part numbers (1-based, 0 = none): bits 24..29 next sibling, bits 18..23 previous sibling, bits 12..17 parent, bits 6..11 first child. Bits 0..5 are set in the game files but not read. |
| 0x04 | `u32` | `node` | Scene node of the part. |

Part `i` is the `i`-th scene node in depth-first order, part 0 is `sceneRoot`, and the links repeat the links of
the scene nodes. A model with one part and one mesh is drawn from a smaller instance (`loadFlag1` bit 0).

## Scene node

132 bytes, `struct hob_node`. The nodes of an object form a tree through `next`, `prev`, `parent` and `child`;
each node carries a transform and a chain of meshes.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `next` | Next sibling; 0 = none. |
| 0x04 | `u32` | `prev` | Previous sibling; 0 = none. |
| 0x08 | `u32` | `parent` | Parent; 0 at the root. |
| 0x0C | `u32` | `child` | First child; 0 = none. |
| 0x10 | `u32` | `meshdef0` | First [mesh](#mesh) of the node; meshes chain through their `next`. 0 = none. |
| 0x14 | `u32` | `unused14` | 0. Copied into each instance part. |
| 0x18 | `u32` | `unused18` | 0. Copied into each instance part. |
| 0x1C | `f32[12]` | `matrix` | Built by the loader from the fields below; identity in the game files and not read. |
| 0x4C | `u32` | `flags` | Transform bits, see below. |
| 0x50 | `f32[3]` | `translate` | Pivot. |
| 0x5C | `f32[3]` | `scale` | Scale. (1, 1, 1) in all but two nodes of the game files. |
| 0x68 | `f32[4]` | `quat` | Rotation quaternion, in the order W, X, Y, Z. |
| 0x78 | `f32[3]` | `altTranslate` | Offset. |

### Node transform

The loader builds `matrix` from `flags` (`object_SetupLod0Mesh_4727A4`). A point `p` of the node maps to
`matrix(p) = R * S * (p - t) + o`, where:

| Bit | Name | Effect |
|----:|------|--------|
| 0x01 | `HOB_NODE_FLAG_TRANSLATE_E` | `t = translate` (pivot); without it `t = 0`. |
| 0x02 | `HOB_NODE_FLAG_SCALE_E` | `S` = scale by `scale`; without it identity. |
| 0x04 | `HOB_NODE_FLAG_ROTATE_QUAT_E` | `R` = rotation by `quat`; without it identity. |
| 0x08 | `HOB_NODE_FLAG_DOUBLE_TRANSLATE_E` | `o = translate + altTranslate` with bit 0, `o = altTranslate` without it. |

Without bit 3, `o = translate` when bit 0 is set and 0 otherwise. The quaternion need not be normalized: the
rotation is built with `2 / |q|^2`. The rotation matrix is the usual one for column vectors,
`R = [[1-2(y²+z²), 2(xy-wz), 2(xz+wy)], [2(xy+wz), 1-2(x²+z²), 2(yz-wx)], [2(xz-wy), 2(yz+wx), 1-2(x²+y²)]]`.

The transform of a part relative to the model is the product of the node matrices from the root down:
`world = matrix(root) * ... * matrix(parent) * matrix(node)` (`raytest_GetPartWorldMatrix_465E03`).

## Mesh

A mesh record has the layout of the renderer's `hal_object` (68 bytes): the renderer keeps its cache state in the
same record after loading. A 4-byte word precedes it. `struct hob_meshdef0` in the engine is longer; only the
fields below belong to the file. In the game files mesh records are 96 bytes apart (the word, 68 bytes and 24
zero bytes) or further.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| -0x04 | `u32` | (end word) | File offset just past the mesh's last face. The loader turns it into the size from the mesh to that point (`hob_mesh_block.sizeBytes`), which `object_LookupAndDeepCopy_470C63` copies. |
| 0x00 | `u32` | `next` | Next mesh of the node; 0 = none. Cleared by the loader for meshes of LOD tables 1 to 3. |
| 0x04 | `u32` | `prev` | Previous mesh; 0 = none. |
| 0x08 | `u32` | `indirectObject` | 0. The renderer uses it in a mesh binding (`flags` bit 2) to point at the mesh it stands for. |
| 0x0C | `u32` | `flags` | 0 on disk. Bit 0 would select float vertices (3 x `f32`); the loader sets 0x100008 on every mesh. |
| 0x10 | `u32` | `lightList` | 0. The renderer's list of the lights on the mesh. |
| 0x14 | `u32` | `vertexCount` | Entries of `positions`. 4 to 537 in the game files. |
| 0x18 | `u32` | `normalCount` | Entries of `normals`. 0 to 913 in the game files. |
| 0x1C | `u32` | `reserved1c` | 0. |
| 0x20 | `u32` | `primDescriptor` | First [face chain](#face-chain) node. |
| 0x24 | `u32` | `positions` | Position array. |
| 0x28 | `u32` | `normals` | Normal array. |
| 0x2C | `u8[24]` | | Renderer cache; 0 on disk. |

### Positions and normals

Both arrays hold 8-byte records (`struct hob_vertex`):

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `s16` | `x` | X. |
| 0x02 | `s16` | `y` | Y. |
| 0x04 | `s16` | `z` | Z. |
| 0x06 | `s16` | `tail` | 0. |

A position is fixed point with 8 fraction bits: model units are `value / 256` (`hal_command_build.c` reads them
with the factor 1/256). Positions in the game files reach about 118 units. A normal uses the same scale: most
normals have the length 256, that is 1.0.

A normal points to the back of its face, away from the side the renderer draws (see [Face](#face)). The lighting
(`hal_ComputeLighting_581510`) lights a vertex when the normal points along the light's travel: a directional
light when `viewDir . N > 0`, `viewDir` being the direction the light travels (the same vector bounds a spot
light's cone), a point light when `(vertex - lightPos) . N > 0`.

## Face chain

`struct hob_face_chain_node`, 16 bytes; the renderer draws a mesh by walking its chain.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `next` | Next chain node; 0 = none. |
| 0x04 | `u32` | `prev` | Previous chain node; 0 = none. |
| 0x08 | `u32` | `faceData` | First face; the faces follow each other. |
| 0x0C | `u32` | `faceCount` | Number of faces. Up to 524 in the game files. |

## Face

A face is a triangle or a quad of variable size. The 12-byte header (`struct hob_face_header`) gives the
position of every block of the face; the engine reads the blocks through `layoutWord`, never from the flags.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `flags` | Face flags, see below. |
| 0x04 | `u32` | `layoutWord` | Five 6-bit fields, each a position in 4-byte units from the start of the face: bits 0..5 UV pairs, 6..11 normal indices, 12..17 colors, 18..23 vertex indices, 24..29 size of the face. |
| 0x08 | `u16` | `reserved08` | 0. |
| 0x0A | `u16` | `materialIdx` | Index of the material in the HMT file. The loader replaces it with the renderer's material id. |

The size of the face is `((layoutWord >> 24) & 0x3F) * 4` bytes; the next face follows. `HOB_FACE_BLOCK` in
`hob.h` extracts any field.

Face flags (`HOB_FACE_FLAG_*`):

| Bit | Name | Meaning |
|----:|------|---------|
| 0x02 | `HOB_FACE_FLAG_TRANSLUCENT` | Drawn in the depth-sorted translucent pass. |
| 0x04 | `HOB_FACE_FLAG_UV` | The face has UV pairs. |
| 0x08 | `HOB_FACE_FLAG_QUAD` | Four corners; clear = three. |
| 0x10 | `HOB_FACE_FLAG_VERTEX_COLORS` | One color per corner; clear = one color for the face. |
| 0x20 | `HOB_FACE_FLAG_VERTEX_NORMALS` | One normal per corner; clear = one normal for the face. |
| 0x40 | `HOB_FACE_FLAG_LIT` | Lit by the scene's lights through its normals; clear = the colors are drawn as stored. |
| 0x80 | `HOB_FACE_FLAG_TWO_SIDED` | Not culled. |
| 0x100 | `HOB_FACE_FLAG_HIDDEN` | Not drawn. Not set in the game files. |
| 0x200 | `HOB_FACE_FLAG_UNKNOWN_200` | Set in the game files; the renderer does not test it. |
| 0x400 | `HOB_FACE_FLAG_UNKNOWN_400` | Set in the game files; the renderer does not test it. |

Blocks, with `n` corners (3 or 4):

| Block | Content | Count |
|-------|---------|-------|
| Vertex indices | `u16` indices into `positions` | `n` (corner order, see below) |
| Normal indices | `u16` indices into `normals` | `n` with 0x20, else 1 for the whole face |
| Colors | R, G, B, A bytes | `n` with 0x10, else 1 |
| UV pairs | `s16` U, `s16` V, fixed point with 12 fraction bits (`value / 4096`) | `n`, only with 0x04 |

The renderer reads one color and one normal value for every face, also when the color bits are clear, and `n`
normal values when 0x20 is set together with 0x10 or 0x40. The normal values are indices only in lit faces
(0x40); in other faces they are not used and need not be below `normalCount`. A block that the flags do not use
may have any position, also one past the end of the face: in the game files the UV field is set in faces without
UV pairs.

A quad is drawn as the triangles (0, 1, 2) and (0, 2, 3). UV `(0, 0)` is the top left corner of the texture, V
grows downwards; the renderer does not flip V. The renderer culls triangles that appear clockwise on the screen
(`D3DCULL_CW`) unless the face is two-sided.

The front of a face is therefore the side from which its corners are seen counter-clockwise:
`(p1 - p0) x (p2 - p0)` points to the front in the right-handed model frame. The screen does not mirror the
game's axes: the renderer transforms the vertices itself and gives Direct3D identity world and view matrices and
a projection that changes only depth (`d3d_SetProjection_5789B0`); its own projection scales X and Y by positive
factors (`math_BuildProjectionMatrix_568270`), and `d3d_ProjectVertex_5798D0` maps them to the screen as
`sx = ndcX * halfWidth + centerX`, `sy = ndcY * halfHeight + centerY`, so screen Y grows with the game's +Y,
downwards.

## LOD tables

An object has up to four tables, one per level of detail. A table lists, for each part, the meshes drawn at that
level. `struct hob_fg_header`:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `groupCount` | Number of groups: `partCount` in the game files. |
| 0x02 | `u16` | `meshCount` | Number of meshes in all groups; not read. |
| 0x04 | `u32[]` | `slots` | `groupCount` groups, each a list of mesh offsets ended by 0. |

Group `i` of the level 0 table is the mesh chain of part `i`'s scene node, so level 0 is loaded through the scene
tree and the table is only rebased. The meshes of levels 1 to 3 stand alone: the loader clears their `next` and
loads each one by itself. An instance switches to level `k + 1` when its depth reaches the `k`-th entry of its LOD
depth table (default `object_DefaultLodDepths_5F9570`: 19.5, 32, 100, 200) and the table exists.

## Mesh directory

Named meshes that game code looks up (`object_LookupMeshByName_471CFC`). 12-byte entries, ended by an entry with
`meshPtr` 0:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `meshPtr` | The mesh. |
| 0x04 | `char[7]` | `name` | Mesh name, NUL-padded. |
| 0x0B | `u8` | `_pad` | 0. |

The meshes of the directory keep their data in the same buffer after a reallocating load (`object_FixupMeshChain_4725D4`).

## Part names

Named parts that game code looks up (`object_FindPartByName_471C50`). 10-byte entries, ended by an entry whose
first byte is 0:

| Offset | Type | Meaning |
|-------:|------|---------|
| 0x00 | `char[9]` | Part name, NUL-padded. |
| 0x09 | `u8` | Part number (0-based). |

## Anchors

Named frames on parts, such as weapon hard points (`object_GetAnchorTransform_471F3F`, `object_FirstAnchor_47244E`).
Each entry is an 8-byte header and `itemCount` items; the table ends with an entry whose first byte is 0.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[6]` | `name` | Anchor name, NUL-padded. |
| 0x06 | `u8` | `partIdx` | Part number of the anchor. |
| 0x07 | `u8` | `itemCount` | Number of 36-byte items that follow. |

Item (`struct object_anchor_item`): `position`, `axis1` and `axis2`, three `f32[3]` in part space. The third axis
is the cross product of the two; the game normalizes the axes after transforming them.

## Collision shapes

Boxes and cylinders tested by rays (`raytest_TestRayVsShapes_464AE4`). 28-byte entries (`raytest_shape_entry`),
ended by an entry whose `partIdx` is 0xFF:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u8` | `shapeType` | 0 = box, 1 = cylinder along Y; any other value ends the walk. |
| 0x01 | `u8` | `partIdx` | Part number; 0xFF ends the table. |
| 0x02 | `u8[2]` | `pad02` | 0. |
| 0x04 | `f32[3]` | `boxMin` | Minimum corner in part space. |
| 0x10 | `f32[3]` | `boxMax` | Maximum corner in part space. |

## Coordinates and units

- Positions are model units, `s16 / 256`; the game's world uses the same units.
- +Y points down: the game computes a craft's altitude as `-position.y`.
- +Z is the forward direction of a model (`math_pose`: forward is the image of local +Z).
- X completes a right-handed frame: `X = Y x Z`.
- The front of a face is the side from which its corners are seen counter-clockwise; its stored normals point
  to the back ([Face](#face), [Positions and normals](#positions-and-normals)).
- Points transform as column vectors, `p' = M * p` (`math_TransformPoint_568950`).

## Variants

- Each level has a model package `<level>/opkg` and a second one `<level>/opkg2`, loaded with the level
  (`l3d_LoadLevelData_4CAB56`). The mission select level has neither; the loader then loads nothing.
- When `game_opkgType_704FF4` is above 0, the loader first tries a variant whose last path element starts with
  that digit instead of its first letter (made-up example: `lv_1/sky` becomes `lv_1/1ky`) and falls back to the
  normal name when the variant does not exist.
- Models whose name contains `koelsch` or `kolsch` come from the resource package 1 (`data2`) instead of the
  current one.

## Reading rules

These are the rules of the engine where they differ from a plain reading of the file:

- Counts are read as 16 bits (`objectCount`, and `matCount` of the HMT file).
- Only level 0 meshes are reached through the scene tree; the level 0 table is rebased, not walked.
- The `next` link of a mesh of levels 1 to 3 is ignored.
- `matrix` of a node is rebuilt from `flags`; the stored values are not read.
- Face blocks are located through `layoutWord`; the flags only say which blocks are read.
- `materialIdx` is replaced by the renderer's material id; the faces of a loaded model no longer hold HMT indices.
- The four tables of an object are rebased also when their offset is 0.

## Constraints

- The header and the object records lie inside the file; so does every record that an offset leads to, with its
  full size (scene node 132 bytes, mesh 68 bytes after its end word, face chain node 16 bytes, part entries,
  table entries up to their end marker).
- The mesh directory, part names, anchors and collision shapes have an offset other than 0 and end inside the file.
- Part numbers in part names, anchors and collision shapes are below `partCount`.
- No byte that the loader or the renderer rewrites is rewritten twice or is also read: the rewritten bytes are the
  object records, every link and table slot that is not 0 (the part nodes always), the matrix of each scene node,
  each mesh with its end word, and each face. The bytes read are the counts and headers, the end markers and links
  that are 0, the other fields of the scene nodes and parts, the mesh directory names, and the tables of part
  names, anchors and collision shapes. So nothing is rebased twice and no list loops; a zero end marker may be the
  zero link of the next record, as in two game files.
- The nodes of the part table are scene nodes of the tree; the meshes of the LOD 0 table and of the mesh directory
  are meshes that the loader loads.
- Scene nodes nest at most 64 levels (`OBJECT_MODEL_MAX_NODE_DEPTH`); the game files go to 9.
- A mesh's end word lies between the mesh and the end of the file; its position and normal arrays lie inside the
  file.
- A face is at least 12 bytes and lies inside the file; the blocks its flags use lie inside the face; its
  material index is below the HMT file's `matCount`, its vertex indices below `vertexCount` and, in a lit face,
  its normal indices below `normalCount`.

`object_CheckHob` checks all of these before the loader rebases the file; a file that fails one is not loaded,
and the log names the file and the first problem. The materials of its HMT file stay registered. What instance
creation further needs from the part links and the LOD 0 table is not checked yet ([DEFERRED D6](../DEFERRED.md#d6-model-readers-after-loading)).

## Open questions

- `unk_04` of the header: the reallocating load keeps the first `unk_04 + 4` bytes of the file, but in the game
  files the value is neither the file size nor the end of the records the load would need; that path is never
  taken.
- Bits 0..5 of `graphLinkBits` and the face flags 0x200 and 0x400 are set in the game files and not read.
- `boundingRadiusSquared` is not the square of `boundingRadius` in the game files; the names follow the code that
  reads them.

## See also

- [HMT](hmt.md): the materials and textures the faces refer to.
- [DAT/HDR](dat-hdr.md): the resource packages that hold both files.
- [Object module](../architecture/roguepc/object.md): loading, the model directory, instances.
