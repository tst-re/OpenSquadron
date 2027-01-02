# Changelog

All notable changes to OpenSquadron are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

Categories: `Added`, `Changed`, `Fixed`, `Removed`, `Breaking` (changes of the `scoundrel_api` contract).

## [Unreleased]

### Changed

- The JPEG pictures of `DATA.DAT` (backgrounds, pilots, levels, planets) are
  shown with 8 bits for each color instead of 5, and without color errors at the
  borders of their tiles. A mod can also bring a JPEG with 4:1:1 colors or with
  very low quality.
- Full screen has 32-bit color instead of 16-bit, if the graphics card offers it.

### Fixed

- In full screen the change between the menu, the high scores, the pilots and the
  credits no longer stays black for several seconds. This happened when Windows
  refused 16-bit color.
- The text crawl before a mission no longer crashes the game when a mod gives it
  a character that its font lacks, such as `Ó` or `…`; the character leaves a
  gap.
- A word wider than a row of that text no longer makes the game hang.
- A row of that text with more than 16 spaces no longer makes the game write
  past its memory.
- A damaged font of the menu (`.BM`, also of a mod) no longer crashes the game: it
  is not loaded, and `OPENSQUADRON.LOG` names the file and the reason.
  `scoundrel_media_DecodeImage` returns `SCOUNDREL_MEDIA_ERR_DECODE` for it.
- A font or mouse pointer of the menu without lines between its letters no longer
  makes the game hang, and one with 16-bit RGB pixels no longer crashes it.

## [0.2.0] - 2026-12-31

### Added

- `osqaudio.dll`, the sound library of the game for tools, without a sound
  device. It plays the songs, effects by id and speech recordings of the game's
  files to memory, tells when a sound ends or loops, and refuses damaged files
  with a message (`docs/api/osqaudio.md`). It is built with the solution and
  not part of the release zip.
- Mods for `DATA.DAT` and the BUNDLE files: the game takes a file from
  `mods\<mod>\dat\<package>\` or `mods\<mod>\bundle\SCOUNDREL\DATA\` instead of
  the archive when an active mod has one, and a mod can add files.
  `mods\mods.txt` names the active mods, the first line has the highest
  priority. A mod can also bring `mods\<mod>\language.tab`, the string table of
  the menu, which replaces that of the game. The log names the mod of each file.
  Without `mods.txt` nothing changes. How to make a mod: `docs/MODDING.md`.

### Changed

- JPEG files (`.JPG`) are read with libjpeg-turbo 3.2.2 instead of IJG libjpeg
  6b. Run `scripts/fetch-deps.ps1` again before the next build.
- The JPEG pictures of `DATA.DAT` (backgrounds, pilots, levels) are read with it
  too and look the same. A mod can bring a color or grey JPEG with the size of the
  original as image programs save it, also progressive or with EXIF data.

### Breaking

- `scoundrel_api` no longer exports the sound functions (`scoundrel_snd_*`) and
  the capability bit `SCOUNDREL_CAP_SND`; `SCOUNDREL_API_ABI_VERSION` is 2.
  Use `osqaudio.dll` instead: `osqaudio_LoadGroups` and `osqaudio_StartSong`
  for songs, `osqaudio_LoadSpeech` and `osqaudio_StartSpeech` for speech.

### Fixed

- Sounds are heard 340 ms after they start instead of 680 ms. The game mixed
  twice as far ahead on all current versions of Windows.
- The game accepts `Rogue Squadron.EXE` as the GOG release installs it; it
  expected a different checksum, so a Release build refused to start and a
  Debug build used placeholder credits, copyright lines and fonts.
- `SHA256SUMS.txt` of a release has LF line endings, so `sha256sum -c` reads it
  on Linux too.
- A damaged `BUNDLE.nnn` file (truncated, with counts or a directory length out
  of range, entries outside the data) is skipped or read as empty instead of
  making the game read past its memory; a ZNM file shorter than 4 bytes has
  size 0.
- A damaged text table (`front_TXT`, `game_TXT`, `voice_TXT`), `language.tab`
  or `lngm.dat` is read as empty or cut at its end instead of making the game
  read past its memory; loading the subtitles no longer changes the number of
  strings the game's text lookup accepts.
- A damaged model file (`<model>_HMT` or `<model>_HOB`: offsets or counts out of
  range, a texture, material, vertex or normal index outside its table, a
  scene tree or mesh list that loops) is not loaded, and the log names it,
  instead of making the game read and write past its memory.
- A damaged texture file (effects, overlay, shadows, animations, blueprints),
  picture or palette no longer makes the game read or write past its memory. The
  game ends, and the log names the file and what is wrong: data outside the file,
  more than 1024 pixels on a side, a name over 15 characters, fewer textures than
  the game uses, or an animation that does not fit its model
  (`docs/formats/texture.md`). Textures that a list has no room for are left out.
  A model with a texture over 1024 pixels on a side, or with an alpha map that
  does not fit its size, is not loaded.
- A damaged SLB menu file or menu script (lines longer than the reader's
  buffer, names longer than their fields, counts out of range, a type index
  outside the object types, a view or script that includes itself, a file cut
  short) is cut or skipped instead of making the game read or write past its
  memory or recurse without end.
- Applying the settings no longer loses about 700 KB of memory (at 22050 Hz)
  and a system handle each time, and the mixer can no longer run on a sound
  buffer that has just been released.
- A menu script that divides by zero ends with a message in the log instead of
  crashing the game, and an error far to the right in a line no longer makes the
  game write past its memory.
- A very long menu script (more than 32 KB when compiled) no longer makes the
  game write outside its memory.
- A damaged `DATA.DAT` or `DATA.HDR` (a file or package outside the archive, a
  negative or very large size, a directory tree that loops or leaves its
  parent, the unsupported compressed form) no longer makes the game hang or
  read and write past its memory; the file or package is not loaded, and the
  log names it. The game does not start with a `DATA.HDR` that was cut inside an
  entry.
- A file of `DATA.DAT` that is missing or cannot be read is reported to the code
  that asked for it, instead of looking like a file that was read. A failed load
  no longer uses up one of the 16 files that can be open at a time.
- Files of `DATA.DAT` can be loaded with several requests at a time: a request
  no longer gets lost, crashes the game or waits forever. The game itself sends
  one at a time.
- A song that is missing in `DATA.DAT` or cannot be read is not played, instead
  of crashing the game. A menu picture that is missing or damaged ends the game
  with a message in the log. The log names the file.
- The game starts 100 ms sooner.
- Log lines of two threads no longer mix.
- A texture, animation, font or light palette in `DATA.DAT` that is missing, cut
  short or has a wrong size ends the game with a message in the log that names
  the file, instead of making the game hang, crash or show wrong pictures.
- A level whose map, texture table or textures in `DATA.DAT` are missing,
  damaged or cannot be read ends the game with a message in the log that names
  the file, instead of making the game crash or read and write past its memory.
- A model file that is empty or cannot be read is not loaded, and the log names
  it. Starting a level no longer loses a little memory each time.
- A damaged picture of the menu (`.JPG` or `.TGA`, also of a mod) is named in
  `OPENSQUADRON.LOG` with the reason, once in a run.
- A damaged JPEG file (`.JPG`) no longer ends the program: it is not loaded and
  not drawn.
  `scoundrel_media_DecodeImage` returns `SCOUNDREL_MEDIA_ERR_DECODE` for it. A
  file that is cut off counts as damaged; its missing part was grey before. JPEG
  files in CMYK are refused, and those stored as RGB have the right colors.
- A damaged JPEG picture in `DATA.DAT` or a mod no longer makes the game read or
  write past its memory. The game ends, and the log names the picture and the
  reason.
- A TGA file with run-length packets that are longer than the picture no longer
  crashes the game, and the missing part of a TGA file that is cut off is black.
- The prompt to insert the CD again, shown when a BUNDLE file cannot be opened,
  no longer crashes the game when a mod gives it a text with `%s` or one that is
  too long. At most 199 characters are shown. The prompt is also visible when the
  game runs in a window; before, the game looked frozen.

## [0.1.0] - 2026-12-13

### Added

- Numbered releases from `main` on the GitHub Releases page: a zip with
  `OpenSquadron.exe` (no game data), `README.txt`, `LICENSE` and this file.
  The version is in the file properties of `OpenSquadron.exe` and in its log;
  `build.ps1 -Version X.Y.Z` sets it.

### Changed

- The build no longer needs the game executable (`build.ps1 -GameExe` and the
  `OsqGameExe` build property are gone). The game reads the data it needs from
  `Rogue Squadron.EXE` v1.01.00 at start, from the working directory or the
  folder of `OpenSquadron.exe`. Without it a Release build shows a message and
  exits; a Debug build runs with placeholder data.
