# FILIO: file I/O chain of the INSANE library

The FILIO chain is the INSANE library's file service: a stack of layers (streamer, ZFilio, bundle, stdio and others)
in which each layer handles a file operation or passes it to the next one.

Source: `src/libs/insane/file/insane/`.

To be written (with the reader cleanup of the bundle and ZFilio layers).

## Boundaries

## Data flow

## Key types

## Entry points

## Lifecycle

## Threading

## Invariants and pitfalls

## Differences from the original

## See also

- [BUNDLE](../../formats/bundle.md): the format of the bundle layer.
- [ZNM](../../formats/znm.md): the format of the ZFilio layer.
