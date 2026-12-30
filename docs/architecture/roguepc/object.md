# object: models and their instances

The object module loads the game's models from their HMT and HOB files, keeps them in a model directory and
creates the instances that the game places, transforms and draws.

Source: `src/libs/roguepc/main/object/` (main header: `src/libs/roguepc/main/object/include/object/object.h`).

This document covers loading and the model directory. Instances, anchors, LOD selection and drawing are still to
be written.

## Boundaries

- Uses: GSYS resource manager and memory (`gsys_LoadFile`, `gsys_GetResourceType_587390`), HAL materials and object cache (`hal_CreateMaterial_5698B0`, `hal_CacheObject_56B4B0`),
  math (node transforms), downscale (texture halving).
- Used by: the level loader (`l3d_LoadLevelData_4CAB56`), the front end (craft selection, title, briefing,
  cutscenes), craft, weapons, sky, effects and world objects, which load models by name and create instances.
- Not responsible for: texture conversion and material state (HAL), mesh drawing (HAL command lists), collision
  (raytest reads the collision shapes of a model).

## Data flow

```mermaid
flowchart LR
    caller[Caller] -- name, tint, flags --> load[object_LoadModel_46FA6C]
    load --> hmt[name_HMT]
    hmt --> checkHmt[object_CheckHmt]
    checkHmt --> mats[hal_CreateMaterial_5698B0 per material]
    mats --> idmap[material id table]
    load --> hob[name_HOB]
    hob --> checkHob[object_CheckHob]
    checkHob --> rebase[rebase offsets, build node matrices, remap face materials]
    idmap --> rebase
    rebase --> dir[model directory]
    dir --> alloc[object_LookupAndAllocInstance_4706D7]
```

`object_LoadModel_46FA6C` reads `<name>_HMT`, checks it, registers its materials with the renderer and keeps the
returned material ids in a table. It then reads `<name>_HOB`, checks it, and turns the file's offsets into
pointers in place: object tables, scene nodes, meshes, face chains and vertex arrays. While it walks the meshes it
replaces each face's HMT material index with the renderer's id, builds each scene node's matrix from its transform
fields, and applies the caller's color tint and mesh flags. Every object of the HOB file is then entered in the
model directory under its name. The HMT image and the material id table are freed; the HOB image stays as the
model's data until the directory is cleared. File layouts: [HMT](../../formats/hmt.md), [HOB](../../formats/hob.md).

### When a file cannot be used

| | `<name>_HMT` | `<name>_HOB` |
|---|---|---|
| Missing | Nothing is loaded. This is no error: every level asks for `<level>/opkg` and `<level>/opkg2`. | Logged, not loaded |
| Empty or cannot be read | Logged, not loaded | Logged, not loaded |
| Damaged | Logged, not loaded | Logged, not loaded |
| Too little memory | The program ends | The program ends |

`gsys_LoadFile` writes a "not found" line to the log for a missing HMT file, too; the loader adds none of its own.
The game goes on without the model, and `object_HasModel_4705EB` does not find it. When only the HOB file fails, the
materials of the HMT file stay registered. On every way out the loader frees the memory it does not keep and
sets `game_DataResourceId_7051F0` back, which it changes for the model `koelsch`.

## Key types

| Type | Purpose |
|------|---------|
| `hob_object` | One model: the object record of a HOB file, rebased in place; `modelData` of every instance points at it. |
| `hob_node` | A scene node of a model, with its transform and mesh chain. |
| `hob_meshdef0` | A mesh: the file image of the renderer's `hal_object`. |
| `object_hash_slot` | An entry of the model directory: the model and, for the first object of a file, the file's buffer. |
| `object_instance_hdr` | Header of an instance: its model, LOD depths, flags, current LOD. |

## Entry points

| Function | Purpose |
|----------|---------|
| `object_InitDirectory_46F820` | Empties the model directory and the instance pools. |
| `object_LoadModel_46FA6C` | Loads the HMT and HOB files of a model and registers its objects. |
| `object_HasModel_4705EB` | Tells whether a model name is in the directory. |
| `object_LookupAndAllocInstance_4706D7` | Creates an instance of a model by name. |
| `object_LookupAndDeepCopy_470C63` | Creates an instance with its own copy of a mesh. |
| `object_DisposeInstance_4710E0` | Releases an instance. |
| `object_FreeAllModels_46F942` | Frees every loaded model. |

## Lifecycle

- Init: `object_InitDirectory_46F820` before the front end or a level loads models.
- Load: each module loads the models it needs when its screen or level starts. A level loads `<level>/opkg` and
  `<level>/opkg2`. Loading a name twice registers it twice.
- Shutdown: `object_FreeAllModels_46F942` frees the HOB buffers kept in the directory.

## Model directory

The directory has 25 hash buckets and 96 slots. The hash of a name is the sum of its bytes, modulo 25. The loader
registers every object of a HOB file; a full directory stops the game with an assertion, as in the original.
Each slot points at the object record; the slot of the file's first object also keeps the HOB buffer, which
`object_FreeAllModels_46F942` frees.

## Threading

Single-threaded: models are loaded on the game thread. The file reads go through the GSYS resource manager,
which the loader waits for.

## Invariants and pitfalls

- A model with no materials (`matCount` 0) loads nothing, not even its HOB file.
- The faces of a loaded model hold renderer material ids, not HMT indices.
- The mesh links of LOD tables 1 to 3 are cleared at load; those meshes stand alone.
- The loader also has a reallocating path that keeps a smaller copy of the HOB buffer; no caller enables it.
- Bits 1 and 2 of `lodFlags` halve RGB textures; no caller sets them.
- Instance creation trusts the part links and the LOD 0 table more than the load checks cover
  ([DEFERRED D6](../../DEFERRED.md#d6-model-readers-after-loading)).

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| A model whose HMT file is missing loads nothing instead of failing an assertion and reading through a null pointer. | Guard | `src/libs/roguepc/main/object/src/object_model.c` (`object_LoadModel_46FA6C`) |
| An HMT or HOB file that is empty or cannot be read is not loaded; the log names the file and the reason. The original uses the memory without the content of the file. | Guard | `src/libs/roguepc/main/object/src/object_model.c` |
| The memory of an HMT file without materials is freed. | Guard | `src/libs/roguepc/main/object/src/object_model.c` |
| `gsys_LoadFile` loads each file with one lookup, instead of asking for the length and loading it in separate calls. | Port change | `src/libs/roguepc/main/object/src/object_model.c` |
| A damaged HMT file (see [HMT constraints](../../formats/hmt.md#constraints)) is not loaded; the log names the file and the problem. | Guard | `src/libs/roguepc/main/object/src/object_model.c`, `src/libs/roguepc/main/object/src/object_model_check.c` (`object_CheckHmt`) |
| A missing or damaged HOB file (see [HOB constraints](../../formats/hob.md#constraints)) is not loaded; the log names the file and the problem. The materials of its HMT file stay registered. | Guard | `src/libs/roguepc/main/object/src/object_model.c`, `src/libs/roguepc/main/object/src/object_model_check.c` (`object_CheckHob`) |

## See also

- [HMT](../../formats/hmt.md), [HOB](../../formats/hob.md): the model files.
- [DAT/HDR](../../formats/dat-hdr.md): the resource packages that hold them.
- [roguepc index](README.md)
