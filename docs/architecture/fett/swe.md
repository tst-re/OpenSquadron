# SWE: view loading of the menu system

SWE (SweetView engine) runs the menu screens of the game: it loads a view from an SLB file, keeps its objects in
a list, runs their scripts and draws them each frame. This document covers how a view is loaded; the frame loop,
input and drawing are not described yet.

Source: `src/libs/fett/swe/` (headers: `include/swe/view.h`, `include/swe/sobj.h`, `include/swe/loop.h`). The
object types are separate modules of the `fett` library (`sgfx`, `stxt`, `sanim`, ...), compiled into the same
library. File format: [SLB](../../formats/slb.md).

## Boundaries

- Uses: the INSANE file service (`insane_File_708644`) to read lines, the script service (`insane_Script_70865C`,
  CLAMI) to load and run script blocks, the symbol table service for the scope of the view's scripts, the object
  type modules through their `scrobject_vtable`, and Polyglot through the TEXT type.
- Used by: the game's front end (`FettMain.c`, `game_QueueFileOpen_4EBDCA`), the script builtin `ViewGoto`, and the
  navigation map type, which loads a view as an overlay.

## Data flow

```mermaid
flowchart TB
    goto["ViewGoto / game_QueueFileOpen"] --> pending["pending path and name"]
    pending --> load["swe_LoadView_506620<br/>Exit scripts of the old view"]
    load --> parse["swe_ParseSLBFile_506B4F"]
    parse --> under["underlay: swe_ParseSLBFile (layer)"]
    parse --> objlist["sobj_ParseObjList_4ED304"]
    objlist --> create["sobj_CreateInstance_4ECAC2"]
    objlist --> script["script_LoadFromText_50E0B5<br/>script_FinalizeCode_50F5D2"]
    objlist --> typeload["type Load (sgfx, stxt, sanim, ...)"]
    parse --> viewscripts["3 view scripts"]
    parse --> over["overlay: swe_ParseSLBFile (layer)"]
    parse --> finalize["sobj_FinalizeLoad_4EEC5D"]
    finalize --> enter["Enter scripts (event 101)"]
```

A request to open a view (`ViewGoto` in a script, or the front end) stores the path and file name. At the end of
the next frame `swe_FrameAndLoadPending_4EB0AC` takes them and calls `swe_LoadView_506620`. It runs the Exit
scripts of the current view and its layers (event 103) and waits until they end, then parses the new file. After
the parse it runs the Enter scripts of the layers and of the view (event 101). Each frame afterwards runs the Loop
scripts (event 102).

## Key types

| Type | Purpose |
|------|---------|
| `struct sobj_instance_base` | The common part of every object: name, rectangle, corners, colours, timing, state flags, script handle, link target and the type's vtable. |
| `struct sobj_instance` | An object: the base and 152 bytes of type data. Types with more data (TEXT, GRAPHIC, ANIM) allocate larger records that start with the base. |
| `struct scrobject_vtable` | The functions of an object type: Query, Create, Destroy, Load, Save, PostLoad, Refresh, Render, SetProperty and more. |
| `struct sobj_entry` | One registered type: its vtable, its name and its four-character tag. |

## Entry points

| Function | Purpose |
|----------|---------|
| `swe_LoadView_506620` | Leave the current view (Exit scripts) and load a new one (Enter scripts). |
| `swe_ParseSLBFile_506B4F` | Read an SLB file: header, underlay, objects, view scripts, overlay. |
| `swe_LoadViewOverlay_506607` | Read an SLB file as a layer of the current view. |
| `sobj_ParseObjList_4ED304` | Read the object list of an SLB file and create its objects. |
| `sobj_CreateInstance_4ECAC2` | Create an object of a registered type and put it in the object list. |
| `sobj_FinalizeLoad_4EEC5D` | After a load: each type's Cleanup, each object's PostLoad, each type's Finalize, each object's Refresh. |
| `script_LoadFromText_50E0B5` | Read one script block (CLAMI). |
| `script_FinalizeCode_50F5D2` | Expand `#define` and `#include` in a loaded script. |
| `stdfile_ReadLine_51D467` | Read one line of the file (INSANE file service). |

## Lifecycle

- Init: the object types register as `SCROBJECT=...` services; `sobj_InitObjects_4EC7E6` builds the type registry
  in registration order, which gives the type indices of the SLB files.
- Load: as in "Data flow". A view that is not a layer clears the previous view first. The underlay is parsed
  before the object list, so its objects come first in file order; the overlay last. Layers keep their three
  scripts in a table of 10; the scripts of further layers are loaded and released at once.
- Per frame: the Loop scripts run, then the objects are interpolated and drawn (not described yet).
- Shutdown: `swe_ShutdownView_4EAC5E` releases the scripts, the databases and the menu bar.

## Threading

Single-threaded: the game thread loads and runs the views.

## Invariants and pitfalls

- The reader takes lines by position. A record with one line too many or too few shifts every later line: the
  file is still read to its end, with wrong values, and no error is reported.
- An unknown type tag ends the object list early; the lines that follow are then read as the view scripts.
- Objects are inserted at the head of the list: the newest object is first. File order is the reverse.
- A TEXT object's text is looked up in Polyglot each time it is refreshed, so a `/KEY/fallback` text follows the
  loaded `language.tab`.
- The `_P` views of `BUNDLE.002` are the ones the game opens; the views of the same name without `_P` in the data
  bundle link only to each other.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| A line of `maxLen` bytes or more is cut to `maxLen` - 1 bytes and terminated, and the rest of it is skipped; the original filled the buffer without a terminator and read the rest as the next line. | Guard | `stdfile_ReadLine_51D467` |
| Underlay and overlay names are read with field widths; the stored paths are cut to their buffers. | Guard | `swe_ParseSLBFile_506B4F` |
| A chain of underlay and overlay references stops after `SWE_MAX_VIEW_NESTING` files; the original recurses without end on a file that refers to itself. | Guard | `swe_ParseSLBFile_506B4F` |
| A missing or negative object count reads no objects, and the end of the file ends the list. | Guard | `sobj_ParseObjList_4ED304` |
| A type index outside the registry is looked up by name; the original indexed outside it. | Guard | `sobj_ParseObjList_4ED304` |
| Object name, `slaveName` and `gotoFileName` are cut to their fields. | Guard | `sobj_CreateInstance_4ECAC2`, `sobj_ParseObjList_4ED304` |
| `imagePath`, `textFile` and `animFileName` are cut to their fields. | Guard | `sgfx_Load_4FF501`, `stxt_Load_4FC91D`, `sanim_Load_4F2E21` |
| A script block at the end of the file reads as an empty line; the original scanned an uninitialised buffer. | Guard | `script_LoadFromText_50E0B5` |
| A `CODE` count below 0 or above `SCRIPT_MAX_CODE_LINES` loads no code. | Guard | `script_LoadFromText_50E0B5` |
| A script name is cut to its field; an empty name is not trimmed. | Guard | `script_AllocCodeEntryInternal_50F4C9`, `script_ExtractName_5116CC` |
| An include path longer than its buffer, an include beyond `SCRIPT_MAX_INCLUDES`, and a path without its closing quote are not opened. | Guard | `script_FinalizeCode_50F5D2` |
| A failed reallocation keeps the script; the original lost it and went on in the old buffer. The code ends with 0 after an include. | Guard | `script_FinalizeCode_50F5D2` |
| A `#define` at the end of the code stops the scan at its end. | Guard | `script_FinalizeCode_50F5D2` |

## See also

- [SLB](../../formats/slb.md): the file format, its script blocks and the `/KEY/fallback` strings.
- [CLAMI](../insane/clami.md): the language of the scripts and how they run.
- [Polyglot](../insane/polyglot.md): the lookup of localized texts.
- [FILIO](../insane/filio.md): how the view files are found in the bundles.
