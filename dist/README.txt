OpenSquadron
============

A reimplementation of the engine of Star Wars: Rogue Squadron 3D (PC, 1998).

Requirements
------------
- Your own, legally obtained copy of Star Wars: Rogue Squadron 3D, version 1.01.00,
  installed (for example the GOG release).
  OpenSquadron contains no game data: it reads what it needs from the game's own
  files, including Rogue Squadron.EXE (2492928 bytes).
- Windows 10 or 11.

Installation
------------
1. Copy OpenSquadron.exe into the game folder, next to Rogue Squadron.EXE
   (the folder that also holds the BUNDLE files and the DATA folder).
2. Start OpenSquadron.exe from that folder.

Without a matching Rogue Squadron.EXE, OpenSquadron shows a message naming the
file it needs and exits. A 640x480 window instead of full screen: set the
environment variable OPENSQUADRON_WINDOWED=1. The log is written to
OPENSQUADRON.LOG in the game folder.

Mods
----
OpenSquadron can take files from mods instead of the game's own. How to make a
mod and switch it on:
https://github.com/tst-re/OpenSquadron/blob/main/docs/MODDING.md

No warranty
-----------
OpenSquadron is provided "as is", without warranty of any kind, to the extent
permitted by law; you use it at your own risk. See sections 15 and 16 of the
GNU General Public License v3.0 in LICENSE.

Star Wars, Rogue Squadron and related names belong to their owners. This
project is not affiliated with LucasArts, Lucasfilm, Disney or Factor 5.

License
-------
Copyright (c) 2026 the OpenSquadron contributors. Licensed under the GNU
General Public License v3.0; see LICENSE. Changes: see CHANGELOG.md.
This software is based in part on the work of the Independent JPEG Group
(libjpeg-turbo, https://libjpeg-turbo.org).
Source code: https://github.com/tst-re/OpenSquadron
