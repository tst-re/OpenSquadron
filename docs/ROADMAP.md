# Roadmap

## Missing

- OpenGL renderer (instead of porting the original Glide renderer).
- Floating-point sound mixer and the lower sound quality levels, force
  feedback, level editor.
  Details: [DEFERRED.md](DEFERRED.md).
- Menu layout editor (SWE): only the interfaces and stubs are included; the
  menu runtime is complete.

## Documentation

To be added:

- Engine architecture and module overview (layers, libraries, frame loop).
- Data formats: bundles, levels, objects, SLB menu views, fonts, sound.
- Menu system (SWE): views, object types, scripts.

## Modified levels

OpenSquadron already runs modified levels:

![Village](images/modded-village-explosion.png)
![Bunker and AT-AT](images/modded-bunker-atat.png)
![AT-AT up close](images/modded-atat-close.png)
![Dunes](images/modded-dunes.png)

## Tools

Editing and viewing tools from the development repository (C#, not part of
this repository yet). They will be built on `scoundrel_api`.

Level viewer (Rendezvous on Barkhesh, Battle Above Taloraan, The Battle of Hoth): heightmap, objects, paths and
entities of a level.

![Level viewer, Rendezvous on Barkhesh](images/tool-level-viewer-level01.png)
![Level viewer, Battle Above Taloraan](images/tool-level-viewer-level10.png)
![Level viewer, The Battle of Hoth](images/tool-level-viewer-level18.png)

Particle preview: the game's particle emitters with editable parameters.

![Particle preview](images/tool-particle-preview.png)

Model viewer: game models (HOB) with materials and textures.

![Model viewer, X-wing](images/tool-model-viewer-xwing.png)
![Model viewer, probe droid](images/tool-model-viewer-probedroid.png)

## Easier modding

A mod is a folder with files that the game takes instead of those in its
archives (`BUNDLE.*`, `DATA.DAT`): pictures, texts, models, sounds, levels and
others. How to make one: [Making mods](MODDING.md).

Mission logic is C code (`game_level1.c` ... `game_level19.c`), so a mission
change needs a rebuild.

Ideas (not decided):

- Data-driven missions: goals, triggers and cues read from a file.
- A tool interface in `scoundrel_api` so tools use the engine's readers.
