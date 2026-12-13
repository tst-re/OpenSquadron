# Glossary

This page defines the terms used in the OpenSquadron documentation and the prefixes of the engine's modules.
Terms and prefixes are added with the documents that introduce them.

## Terms

| Term | Meaning | See |
|------|---------|-----|
| Bundle | A `BUNDLE.nnn` file: an archive of game files under their paths, read by the bundle layer of the FILIO chain. | [BUNDLE](formats/bundle.md) |
| Data bundle | A bundle with a `BNDT` chunk, which holds the file data. | [BUNDLE](formats/bundle.md#variants) |
| Directory entry | One 32-byte record of a package directory: a file or a directory, with its name, offset, size and flags. | [DAT/HDR](formats/dat-hdr.md#directory-entry) |
| Directory-only bundle | A bundle with only the directory (`BNHD`); the file data is in a data bundle of the same name in the installation source. | [BUNDLE](formats/bundle.md#variants) |
| FILIO chain | The layers of the INSANE file I/O service: each layer handles an open or passes it to the next one (for example cache, bundle, stdio). | [FILIO](architecture/insane/filio.md) |
| Package | A named directory tree of files stored in `DATA.DAT` and registered with the resource manager by name. | [DAT/HDR](formats/dat-hdr.md) |
| Package dictionary | The table in `DATA.HDR` that maps package names to their offsets in `DATA.DAT`. | [DAT/HDR](formats/dat-hdr.md#package-dictionary-datahdr) |
| Package directory | The flat array of directory entries inside a package; it stores the package's tree in pre-order. | [DAT/HDR](formats/dat-hdr.md#directory-tree) |
| Resource | A file inside a package, found by its slash-separated path. | [DAT/HDR](formats/dat-hdr.md#path-lookup) |
| Resource manager | The part of GSYS that registers packages, looks up resources and loads them into its cache on a worker thread. | [DAT/HDR](formats/dat-hdr.md) |
| Subtree span | The number of directory entries in a directory's subtree, the directory entry included (`subtree_bytes / 32`). | [DAT/HDR](formats/dat-hdr.md#directory-tree) |
| ZFilio | The FILIO layer that decompresses gzip files (`.znm`, `.gz`) while they are read. | [ZNM](formats/znm.md), [FILIO](architecture/insane/filio.md) |

## Module prefixes

Each function, type and global of the engine starts with the prefix of its module.

| Prefix | Module | Source |
|--------|--------|--------|
| `bundle_` | Bundle layer of the FILIO chain | `src/libs/insane/file/insane/` |
| `gsys_` | Platform services: memory, threads, files, cache, resource manager | `src/libs/engine/platform/gsys/` |
| `rect_` | Rectangle helpers ([rect](architecture/engine/rect.md)) | `src/libs/engine/core/rect/` |
| `zfilio_` | ZFilio layer of the FILIO chain | `src/libs/insane/file/insane/` |
| `zlib_` | gzip file reader of the ZFilio layer (zlib 1.0.9 `gzio.c`) | `src/libs/insane/file/insane/` |
