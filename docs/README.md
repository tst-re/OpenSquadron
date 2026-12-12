# OpenSquadron documentation

This is the index of the OpenSquadron documentation: how the engine is built, the formats of the game data it reads,
and the runtime options.

Status: **complete** = covers the whole topic; **started** = useful, sections still missing; **stub** = headings
only; **planned** = not written yet.

## Getting started

| Document | Covers | Status |
|----------|--------|--------|
| [README](../README.md) | Requirements, dependencies, build and run, repository layout | complete |
| [Runtime options](RUNTIME-OPTIONS.md) | Command-line switches, environment variables, registry value, keyboard hooks | complete |

## Architecture

| Document | Covers | Status |
|----------|--------|--------|
| Overview | Layers, libraries, startup, frame loop, threads | planned |
| [rect](architecture/rect.md) | Rectangle helpers: bounding box, intersection, point test | complete |
| [exedata](architecture/exedata.md) | Data from the original game executable, placeholders for Debug builds | complete |
| gsys | Platform services and the resource manager | planned |

## Data formats

| Document | Covers | Status |
|----------|--------|--------|
| [Formats index](formats/README.md) | All data formats with their status | started |
| [DAT/HDR](formats/dat-hdr.md) | Resource packages in `DATA.HDR` and `DATA.DAT` | complete |

## scoundrel_api

| Document | Covers | Status |
|----------|--------|--------|
| scoundrel_api | Contract of the C interface for tools: versioning, ABI, memory, threading, errors | planned |

## Project status

| Document | Covers | Status |
|----------|--------|--------|
| [Roadmap](ROADMAP.md) | Missing parts and plans | complete |
| [Deferred](DEFERRED.md) | Work deferred or skipped, as checked in the source | complete |

## Reference

| Document | Covers | Status |
|----------|--------|--------|
| [Glossary](glossary.md) | Terms and module prefixes | started |
| [Changelog](../CHANGELOG.md) | Changes per release | started |
