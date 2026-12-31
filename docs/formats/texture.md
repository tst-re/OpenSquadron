# Textures, pictures and palettes

These files of `DATA.DAT` hold the textures outside the models: effects, overlay, shadows, animations, the big pictures
of the menu, and three palettes. The textures of a model are in its [HMT](hmt.md) file.

| Property | Value |
|----------|-------|
| File names | `*_TM`, `*_IMGS`, `*_ANM`, `ov/*`, `blueprints/*` and others without a suffix ([Files and what the game uses](#files-and-what-the-game-uses)); `backdrop/*` without a JPEG picture; `*_PAL`, `part_pal` |
| Byte order | little-endian |
| Read by | `src/libs/roguepc/main/halHelper/src/halHelper.c` (`halHelper_LoadTexChunks`), `src/libs/roguepc/main/data/src/data_picture.c` (`data_LoadPicture`), `src/libs/roguepc/main/data/src/data_resource.c` (`data_LoadRawDataOfSize`) |
| Written by | nothing |

## Overview

There are three kinds of files, and nothing in a file tells its kind. The game knows it from the name.

- A **texture file** is a row of chunks, one for each texture. A single texture is a file with one chunk, a list or an
  animation has several.
- A **picture** has a short header, a palette for some formats, and the pixels. The game cuts it into tiles.
- A **palette** is only colors.

```mermaid
flowchart LR
    subgraph file[Texture file]
        first[Chunk 1] --> second[Chunk 2] --> last[Chunk n]
    end
    first --> record[Texture record]
    record -- offsets --> data[Pixels, alpha map, palette, name]
```

## Texture file

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `chunkSize` | Bytes of this chunk after this field. |
| 0x04 | 52 bytes | `texInfo` | Texture record, the same as the [texture entry](hmt.md#texture-entry) of an HMT file. |
| 0x38 | `u8[]` | | Pixels, alpha map, palette and name, in any order. |

The offsets in the record count from the start of the record, offset 0x04 of the chunk. In an HMT file they count from the
start of the file. So the lowest offset of a texture file is 52.

The next chunk starts at the next multiple of 4 bytes after the end of this one. The last chunk may end without that
padding. A rest of up to 16 bytes behind it is ignored.

Pixel classes, format flags, palettes and alpha maps are described in [HMT](hmt.md#pixel-classes). The game adds flags
to the format of some files, and reads the files in `blueprints/` always as class 4 without alpha.

## Files and what the game uses

A file with fewer textures than the game uses ends the program. Of a file with more textures than there is room for, the
first ones are used, and the log says so.

| File | Used | Room |
|------|-----:|-----:|
| `explo2_IMGS` | 20 | 32 |
| `explo2hi_IMGS` | 19 | 24 |
| `ionexp_IMGS` | 6 | 16 |
| `ionex2_IMGS` | 8 | 8 |
| `smkexp_IMGS` | 1 | 8 |
| `ov/radar` | 1 | 4 |
| `part_spr` | 19 | any |
| `gnrc_stuff/tl_clouds` | 7 | any |
| `pl_crafts/shadows_TM` | 14 | any |
| All single textures | 1 | any |

`ov/ov_font` is one texture that the game cuts into slices of 20 rows, a digit each. It needs 10 slices and uses at
most 16. It cannot have an alpha map.

### Animations

An animation is a texture file with one chunk for each frame, up to 32767. It takes the place of the texture of a
material, which belongs to a model.

| File | Material | Model |
|------|----------|-------|
| `imp_stuff/trp_anm_run` | `st_run` | `imp_stuff/trooper` |
| `imp_stuff/trp_anm_sht` | `st_sht` | `imp_stuff/trooper` |
| `reb_stuff/r_pilot_anm` | `rp_run` | `reb_stuff/r_pilot` |
| `gnrc_stuff/civ_anm_run` | `civ_run` | `gnrc_stuff/civilian` |
| `imp_stuff/blk_anm_run` | `ibu_run` | `imp_stuff/bsoldier` |
| `imp_stuff/trainhatch` | `trn_eng_topmain` | `imp_stuff/train`, `reb_stuff/r_train` |
| `gnrc_stuff/wtrspray_ANM` | `waterwhite_1` | `gnrc_stuff/wtrspray` |

The renderer reads each frame with the size and format of that texture. So every frame has the same width, height,
pixel class, and the same flags for alpha, color key and alpha map. A larger texture in the model needs a larger
animation. The water spray is an exception: its material is made from the first frame of the animation.

An alpha map in a frame has one value for 2 x 2 pixels (`alphaMapScaleExp` 1).

When the model has no material of that name, the animation is not shown, and the log says so. A trooper without its
running animation does not fire.

## Picture

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `format` | Pixel class and format flags, see below. |
| 0x02 | `u16` | | Not read. |
| 0x04 | `u16` | `width` | Width in pixels. |
| 0x06 | `u16` | `height` | Height in pixels. |
| 0x08 | `u8[4]` | | Transparent color R, G, B, A in the fillings of the big texts; otherwise not read. |
| 0x0C | | | Palette for classes 0 and 1, then the pixels, row by row from the top. |

| Format | Pixels | Palette |
|--------|--------|---------|
| 0x0000 | 4-bit index | 16 x 3 bytes |
| 0x8000 | 4-bit index | 16 x 4 bytes |
| 0x0001 | 8-bit index | 256 x 3 bytes |
| 0x8001 | 8-bit index | 256 x 4 bytes |
| 0x0002, 0x8002 | 2 bytes, A1 R5 G5 B5 | none |
| 0x8003 | 4 bytes R, G, B, A | none |
| 0x8004 | 8 bits: intensity and alpha | none |
| 0x0005 | 8-bit intensity | none |

Other pixel classes, these classes with the other value of the alpha flag, and alpha maps are refused.

| Files | Tile |
|-------|------|
| `backdrop/logo`, `big_cor`, `nin_pc`, `f5` | 64 x 32 |
| `backdrop/factor`, `hilite` | 128 x 32 |
| `backdrop/ty_*`, `medal_sh`, `rebel_sh` | 64 x 64 |
| `backdrop/the_head*` | 32 x 32 |
| `fonts/tm`, `r`, `yellow_bnt`, `m_bronze`, `m_silver`, `m_gold` | the whole picture |

The six pictures in `fonts/` fill the letters of the big texts. The game reads them as A1 R5 G5 B5, whatever their header
says.

## Palettes

| File | Bytes used | Content |
|------|-----------:|---------|
| `part_pal` | 1024 | Particles: entries 0 to 127 are colors, R of the entries 128 to 255 is the alpha of these colors |
| `smkexp_PAL` | 256 | Color of the smoke of an explosion for each level: 32 over ground, 32 over water |
| `shield_PAL` | 64 | 8 pairs of colors, start and end |
| `lights_PAL` | 1024 | 256 colors of the lights |

An entry is 4 bytes R, G, B, A. A is not used in `part_pal`, `smkexp_PAL` and `shield_PAL`. A palette may be longer.

## Constraints

For every texture of a texture file, and for the textures of a model where [HMT](hmt.md#constraints) says so:

- Width and height are 1 to 1024 pixels.
- The pixel class is 0 to 5, and there is one level (`levelCount` 1, or the single-level flag).
- Pixels, palette (classes 0 and 1), alpha map (classes 2, 4 and 5 with one of the two flags) and name lie behind the
  record and inside the chunk.
- The name has at most 15 characters. A model may have 16.
- With an alpha map, width and height are multiples of its scale 2^`alphaMapScaleExp`. For a map of 4 bits the width
  is a multiple of twice the scale.
- The width is even for class 5 without alpha, and for class 4 with an alpha map of 8 bits.

For a picture: width and height are 1 to 1024 pixels and multiples of the tile, and the file is not shorter than
header, palette and pixels.

The game checks all of these. A file that fails one ends the program. The log and `ASSERT_FAIL.LOG` name the file and the
reason, for a texture file with the number of the chunk, from 1.

The game keeps all its data in 64 MB of memory. A file or model within these limits can still be too large for it,
which also ends the program.

## Open questions

- The bytes 0x02 of a picture are 0 in the game files, and nothing reads them.
- The game asks for a variant of `ov/radar` with four tiles that the data does not have. It then needs 4 textures.

## See also

- [HMT](hmt.md): the textures of models, pixel classes and format flags.
- [DAT/HDR](dat-hdr.md): the resource packages that hold the files.
- [gsys](../architecture/engine/gsys.md#whole-files): how the game loads a file, and what a failure does.
