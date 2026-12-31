# HMT: model materials and textures

An HMT file holds the materials and textures of one model. The model loader reads it before the model's
[HOB](hob.md) file, registers every material with the renderer and keeps the renderer's material ids for the
faces of the HOB file.

| Property | Value |
|----------|-------|
| File names | `<model>_HMT` in `DATA.HDR` / `DATA.DAT` ([DAT/HDR](dat-hdr.md)), next to `<model>_HOB` |
| Byte order | little-endian |
| Read by | `src/libs/roguepc/main/object/src/object_model.c` (`object_LoadModel_46FA6C`), checked by `object_CheckHmt` (`src/libs/roguepc/main/object/src/object_model_check.c`) |
| Written by | nothing |

## Overview

The file is an image of the renderer's own records. A material entry has the layout of `hal_material` and a
texture entry the layout of `hal_tex_info` (`src/libs/engine/hal/hal/include/hal/types.h`), with every pointer
stored as a file offset. The loader adds the address of the loaded file to each offset and passes the entries
to `hal_CreateMaterial_5698B0` as they are.

| Offset | Size | Region |
|-------:|-----:|--------|
| 0x00 | 8 | [Header](#header) |
| 0x08 | 36 x `matCount` | [Material entries](#material-entry) |
| `texSectionOffset` | 4 | [Texture section header](#texture-section) |
| `texSectionOffset` + 4 | 52 x `texCount` | [Texture entries](#texture-entry) |
| after the entries | rest of the file | names, palettes and pixels the texture entries point at |

```mermaid
flowchart LR
    header[Header] --> materials[Material entries]
    header --> section[Texture section]
    materials -- texIdx --> textures[Texture entries]
    section --> textures
    textures -- nameOffset --> names[Names]
    textures -- palOffset --> palettes[Palettes]
    textures -- dataOffsets --> pixels[Pixels and alpha maps]
```

In the game files the texture section follows the material entries directly
(`texSectionOffset = 8 + 36 * matCount`), and the name, palette and pixels of each texture follow the entries in
texture order. The reader follows the offsets and does not depend on that order.

The C types are in `src/libs/roguepc/main/object/include/object/hmt.h`.

## Header

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `matCount` | Number of material entries. 0 to 68 in the game files. 0 means the model has no materials and the loader does not read its HOB file. |
| 0x02 | `u16` | `reserved_02` | 0. The count is a 32-bit field in the file's origin, but the engine reads 16 bits. |
| 0x04 | `u32` | `texSectionOffset` | File offset of the texture section; 0 = no textures. |

## Material entry

36 bytes, `struct hmt_material_entry`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `flags` | Bit 0 (`HMT_MAT_FLAG_TEXTURED`): the material samples texture `texIdx`. Bit 1 (`HMT_MAT_FLAG_UNKNOWN_02`): the renderer's own type bit, not tested by the loader. 1 or 2 in the game files. |
| 0x02 | `u16` | `texIdx` | Index of the texture entry when bit 0 is set. The renderer replaces it with its texture id. |
| 0x04 | `f32` | `ambient` | Factor on the ambient light. |
| 0x08 | `f32` | `diffuse` | Factor on the diffuse light. 1.0 in the game files. |
| 0x0C | `f32` | `specular` | Specular factor; 0 skips the specular term. 0 in the game files. |
| 0x10 | `u8` | `shininess` | Specular exponent. 10 in the game files. |
| 0x11 | `u8[3]` | `reserved_11` | 0. |
| 0x14 | `char[16]` | `name` | Material name, NUL-padded. |

## Texture section

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `texCount` | Number of texture entries that follow. 0 to 65 in the game files. |
| 0x02 | `u16` | `reserved_02` | 0; the engine reads the count as 16 bits. |

## Texture entry

52 bytes, `struct hmt_texture_entry`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32[8]` | `dataOffsets` | File offsets of the pixels of each level, 0 = none. With an alpha map flag, `dataOffsets[1]` is the alpha map. Only `dataOffsets[0]` is set in the game files. |
| 0x20 | `u32` | `palOffset` | File offset of the palette (classes 0 and 1); 0 = none. |
| 0x24 | `u32` | `nameOffset` | File offset of the NUL-terminated texture name, at most 16 characters (the renderer copies it into a fixed field). |
| 0x28 | `u16` | `width` | Width in pixels. 2 to 144 in the game files. |
| 0x2A | `u16` | `height` | Height in pixels. 2 to 155 in the game files. |
| 0x2C | `u8` | `levelCount` | Number of levels (mipmaps). 1 in the game files. |
| 0x2D | `u8` | `alphaMapScaleExp` | One alpha map value covers 2^n x 2^n pixels. 1 in the game files. |
| 0x2E | `u16` | `format` | [Pixel class](#pixel-classes) in bits 0..3 and the [format flags](#format-flags). |
| 0x30 | `u8[4]` | `colorKey` | R, G, B, A of the transparent color; used only with `HMT_TEX_FORMAT_COLOR_KEY`. |

The bytes from 0x2C to 0x2F are the renderer's `hal_texture_format`: `level`, `alphaMapScaleExp` and
`formatWord`.

### Pixel classes

Pixels are stored row by row, top row first, without padding between rows. A 4-bit row takes
`(width + 1) / 2` bytes, high nibble first.

| Class | Name | Pixel | With `HMT_TEX_FORMAT_ALPHA` | Palette |
|------:|------|-------|-----------------------------|---------|
| 0 | `HMT_TEX_CLASS_PAL16` | 4-bit index | the palette entries carry alpha | 16 entries |
| 1 | `HMT_TEX_CLASS_PAL256` | 8-bit index | the palette entries carry alpha | 256 entries |
| 2 | `HMT_TEX_CLASS_ARGB1555` | `u16`: A1 R5 G5 B5, A in bit 15 | - | none |
| 3 | `HMT_TEX_CLASS_RGB` | 3 bytes R, G, B | 4 bytes R, G, B, A | none |
| 4 | `HMT_TEX_CLASS_I4` | 4-bit intensity | 8 bits: intensity and alpha | none |
| 5 | `HMT_TEX_CLASS_I8` | 8-bit intensity | 16 bits: intensity and alpha | none |

A palette entry is 3 bytes R, G, B, or 4 bytes R, G, B, A with `HMT_TEX_FORMAT_ALPHA`. Every class occurs in the
game files; class 2 in a single texture.

### Format flags

| Bit | Name | Meaning |
|----:|------|---------|
| 0x0100 | `HMT_TEX_FORMAT_WRAP_V` | V coordinates repeat; clear = clamp. |
| 0x0200 | `HMT_TEX_FORMAT_WRAP_U` | U coordinates repeat; clear = clamp. |
| 0x0400 | `HMT_TEX_FORMAT_ALPHA_MAP8` | Classes 2, 4 and 5: an 8-bit alpha map at `dataOffsets[1]`. Not used in the models of the game, only in [texture files](texture.md). |
| 0x0800 | `HMT_TEX_FORMAT_ALPHA_MAP4` | As 0x0400 with 4-bit values, two per byte, high nibble first. Takes precedence over 0x0400. Not used in the models of the game, only in texture files. |
| 0x1000 | `HMT_TEX_FORMAT_SINGLE_LEVEL` | One level, whatever `levelCount` says. Not used in the game files. |
| 0x2000 | `HMT_TEX_FORMAT_INTENSITY_ALPHA` | Classes 4 and 5: alpha taken from the intensity. Not used in the game files. |
| 0x4000 | `HMT_TEX_FORMAT_COLOR_KEY` | Pixels of color `colorKey` are transparent. |
| 0x8000 | `HMT_TEX_FORMAT_ALPHA` | The pixels or the palette entries carry alpha (see the classes). |

In the game files the high byte of `format` is 0x01, 0x03, 0x40, 0x43 or 0x83, and most textures repeat in both
directions. An alpha map has `ceil(width / 2^n)` values per row and `ceil(height / 2^n)` rows, `n` being
`alphaMapScaleExp`; the renderer repeats each value over 2^n x 2^n pixels.

## Reading rules

These are the rules of the engine where they differ from a plain reading of the file:

- The loader turns `texSectionOffset`, and every non-zero `dataOffsets`, `palOffset` and `nameOffset` of every
  texture entry, into pointers, then registers the materials in order. Texture entries that no material uses are
  still rebased, but never read.
- `texIdx` is read only when bit 0 of `flags` is set.
- `levelCount`, `alphaMapScaleExp`, `format` and `colorKey` reach the renderer unchanged; the texture is converted
  by the Direct3D backend (`src/libs/engine/hal/d3d/src/d3d_texture.c`).
- The loader can halve RGB textures (`lodFlags` of `object_LoadModel_46FA6C`, bit 1 and bit 2); no caller of the
  game sets those bits.
- The same `colorKey` bytes differ between the language versions of the game in some textures without
  `HMT_TEX_FORMAT_COLOR_KEY`; they have no effect there.

## Constraints

- The header, the material entries and the texture section with its entries lie inside the file, and the texture
  section starts after the material entries (the loader rewrites it).
- A material with bit 0 of `flags` has `texSectionOffset != 0` and `texIdx < texCount`.
- A texture that a material uses has a name of at most 16 characters, `width` and `height` from 1 to 1024, a known pixel
  class and one level (`levelCount` 1, or the single-level flag). Its name, pixels, palette (classes 0 and 1) and
  alpha map (alpha map flags) lie after the texture entries and inside the file.
- With an alpha map, `width` and `height` are multiples of 2^`alphaMapScaleExp`. For a map of 4 bits, `width` is a multiple
  of twice that. The renderer writes the enlarged map into memory of the size of the texture.
- `width` is even for class 5 without alpha, and for class 4 with an alpha map of 8 bits. The renderer reads their pixels
  in pairs.
- Every material name is followed by a NUL inside the file.

`object_CheckHmt` checks all of these before the loader uses the file; a file that fails one is not loaded and the
log names the file and the first problem.

## Open questions

- Bit 1 of a material's `flags` (value 2 in some materials) is the renderer's own type bit; what it selects is
  not documented yet.
- Several levels per texture are supported by the renderer but used by no game file; their layout is taken from the
  renderer, not from data.

## See also

- [HOB](hob.md): the model's meshes, whose faces index the materials of this file.
- [Textures, pictures and palettes](texture.md): the textures outside the models, with the same texture entry.
- [DAT/HDR](dat-hdr.md): the resource packages that hold both files.
- [Object module](../architecture/roguepc/object.md): how models are loaded and used.
