# OpenSquadron runtime options

This document lists every runtime option of the OpenSquadron executable:
command-line switches, the environment variables, the one registry value read
at startup, the folder for mods and the keyboard hooks. The only parts specific
to this reimplementation are `OPENSQUADRON_WINDOWED` (run in a window instead of
fullscreen), the lookup of the original `Rogue Squadron.EXE` at start and the
folder `mods`; everything else is inherited from the original game.

Each option is classified as one of:

- **User** - a normal option intended for players.
- **Test/diag** - a diagnostic option; it changes what is logged but does not
  alter game content.
- **Developer-only** - an internal option that is not meant to be set by hand.

General notes:

- All environment variables are read from the process environment of
  OpenSquadron.exe. Windows does not distinguish "set to an empty string" from
  "unset", so an empty value always counts as unset.
- Log files are written to the process working directory.
- `<name>` below is the executable's base name in upper case (without path or
  extension). For `OpenSquadron.exe` it is `OPENSQUADRON`. It is also the
  window title.

## Quick start

| Goal | How |
| --- | --- |
| Run fullscreen (default) | Nothing to do |
| Run in a window (640x480) | `set OPENSQUADRON_WINDOWED=1` |
| Read the engine log | `OPENSQUADRON.LOG` (written by default, see section 2) |
| Turn sound off | `-s 0` |
| Take a screenshot | F12 (writes `snap_NNN.bmp`) |
| Use mods | Folders in `mods\`, their names in `mods\mods.txt` (see section 2.1) |

## 1. Command-line switches

Switches are separated by spaces or tabs. A switch starts with `-`. Switches
that take a value read the next token as the value. Unknown switches are
ignored and logged as "Illegal option" in the engine log. Switch letters are
case-sensitive (lower case). The parser lives in the application's command-line
module.

### 1.1 Original switches

These switches are inherited from the original game and are parsed in
`src/app/OpenSquadron/app_cmdline.c`.

| Switch | Values | Default | Effect | Class |
| --- | --- | --- | --- | --- |
| `-a` | none | off | Forces all effects on and skips the performance check. Without it the game selects a "low effects" mode when the calibrated CPU speed is 210 MHz or less. | User |
| `-c` | none | off | Suppresses the short on-screen messages shown by the in-mission hotkeys (joystick/mouse toggles, see section 3). | User |
| `-d N` | integer. `0` or more: renderer device index N. Negative: select the first software/"Glide"-type device. | not set (value -2): the device stored in the registry/settings is used | Selects an entry of the renderer device list. Logged as "D3D device # N" or "GLIDE has been selected". A missing value leaves the setting unchanged. | Test/diag |
| `-f N` | `1` = 11.025 kHz, `2` = 22.05 kHz, `4` = 44.1 kHz | not set: 22.05 kHz or 11.025 kHz depending on the in-game "hi-res sound" option | Sets the sound playback frequency. Any other value, or a missing value, logs a usage line and changes nothing. | User |
| `-i` | none | IDF on | Turns off the force-feedback (IDF) effect path. | User |
| `-l N` | `0` to `5` | not set: chosen automatically from the calibrated CPU speed; the level then adapts to the frame rate | Sets the level-of-detail distance table (0 = lowest detail range, 5 = a separate preset). Out-of-range values log "LOD switch level out of range". | User |
| `-o N` | `0` or `1` (other values are clamped to that range) | not set: `0` if the renderer offers a true-colour texture format (24 bpp or more), otherwise `1` | Selects the object-model package variant (a digit appended to model paths). Logged as "OPKG type is N". | Test/diag |
| `-s N` | `0` = silence, `1` = poor, `2` = fair, `3` = good, `4` or more = best (4 channels, interpolated). A missing value logs a usage line. | not set: best quality, subject to the in-game sound options | Selects the sound quality level. `0` sets the channel and voice limits to zero (no sound). `1` to `3` sound the same as `4`: the lower levels of the original (2 channels, no interpolation) are not implemented ([DEFERRED](DEFERRED.md), D2). | User |

Notes:

- `-o` default: the game probes the renderer for a true-colour texture format.
  If one exists the variant is `0`, otherwise `1`. Passing `-o` skips the probe.
- `-s N` and `-f N` also stop the in-game sound options from overriding the
  respective value at start.
- Turning the 3D sound option of the game off selects level 3, so it does not
  change the sound either.

## 2. Display mode, logging and startup configuration

| Name | Kind | Values | Default | Effect | Class |
| --- | --- | --- | --- | --- | --- |
| `OPENSQUADRON_WINDOWED` | env (`<name>_WINDOWED`) | first character `0` = fullscreen; any other non-empty value (up to 7 characters) = windowed | fullscreen | Forces windowed mode (a captioned window with a close button) or fullscreen (borderless popup covering the screen, exclusive display). The choice is logged as `[display] OPENSQUADRON_WINDOWED=...`. If the executable is renamed the variable name changes with it (`<name>_WINDOWED`). In windowed mode the frame rate is limited to 60 frames per second and the window client area equals the 640x480 render size. | User |
| `Rogue Squadron.EXE` | file | the original game executable v1.01.00 (2492928 bytes, checked by size and CRC-32) | required | Read once at start, from the working directory or else from the folder of `OpenSquadron.exe`: the end credits, the copyright screen lines and the GUI font sheets come from it. Without a matching file a Release build shows a message and exits; a Debug build runs with placeholder data. The result is logged as a line starting with `[exedata]`. | User |
| `OPENSQUADRON.LOG` | file | n/a | written by default | Engine log, in the working directory; truncated at every start and appended to during the run. Its name is `<name>.LOG`. Written when the on-screen log console is enabled or when `<name>_ENABLE_LOGFILE` is set. | Test/diag |
| `<name>_ENABLE_LOG` | env | any non-empty value | unset | Enables the on-screen log console (a text window named `MAIN_LOG` that mirrors the log) and, with it, the log file. This build enables the console by default, so the variable has no further effect. | Test/diag |
| `<name>_ENABLE_LOGFILE` | env | any non-empty value | unset | Enables only the log file `<name>.LOG`, without the on-screen console. Redundant while the console is enabled (the default). | Test/diag |
| `SoundCard` | registry value of the game's application key | the text `FALSE` (case-insensitive) | not present | Read after the command line is parsed. If it equals `FALSE`, sound is forced off (sound level 0, no channels or voices) and "NO SOUND CARD DETECTED" is logged. | User |
| `FX_GLIDE_NO_SPLASH` | env (renderer internal) | any | managed by the program | Used internally by the Glide-type renderer path: the program saves the current value, sets it to `1` while that driver initialises, and restores it afterwards. Not intended to be set by hand. | Developer-only |

Fault reports that are written independent of any option: `ASSERT_FAIL.LOG` (a
failed internal invariant: expression, file and line). In a Debug build
`RTC_DIAG.LOG` records runtime-check failures with a stack trace.

### 2.1 Mods

| Name | Kind | Values | Default | Effect | Class |
| --- | --- | --- | --- | --- | --- |
| `mods\mods.txt` | file | one folder name per line; `#` as the first character makes the line a comment | not present: no mods | Names the active mods, in the working directory. The first line has the highest priority. A folder that is not named is off. | User |
| `mods\<mod>\dat\<package>\<path>` | files | files of `DATA.DAT` | none | Used instead of the file of `DATA.DAT` with that package and path, or added to it. Most files of the game are in the package `data`. Names match exactly, upper and lower case included. | User |
| `mods\<mod>\bundle\SCOUNDREL\DATA\...` | files | files of the BUNDLE files, such as the pictures, sounds, films and scripts of the menu | none | Used instead of the file of the BUNDLE files with that path, or added to it. All names below `bundle` are upper case. Files outside `SCOUNDREL\DATA` are skipped. | User |
| `mods\<mod>\language.tab` | file | string table of the menu ([TAB](formats/tab.md)) | none | Used instead of `language.tab` in the working directory, as a whole: a text that is not in it is shown in English. Only texts with a key are looked up, which many texts in the views of the English version do not have ([mods](architecture/engine/mods.md#languagetab)). The name is lower case. | User |

Example with a made-up mod:

```text
mods\
  mods.txt                         one line: better-tie
  better-tie\
    dat\data\imp_stuff\tieinter_HOB
    bundle\SCOUNDREL\DATA\FETT\ROGUE\IMAGES\TITLE.TGA
    language.tab
```

- The folders are read once at the start. A change counts from the next start.
- Lines in the engine log that start with `[mods]` tell which mods are active,
  how many files they have and what was skipped. Without `mods.txt` there is one
  such line, `[mods] No mods: there is no "mods\mods.txt".`
- Each load of a file of `DATA.DAT` from a mod gives a line that ends with
  `comes from source "mods", "<mod>".` The first time a file of the BUNDLE files
  is taken from a mod, there is a line
  `[mods] "<mod>", bundle "<path>": opened.`, and for the string table
  `[mods] "<mod>", file "language.tab": opened.` Without such a line the game
  did not use the file of the mod.
- A damaged file of a mod has the same effect as a damaged file of the game. The
  game does not go back to the original file.

All rules and messages: [mods](architecture/engine/mods.md).

## 3. Keyboard hooks

| Key | Where | Effect | Class |
| --- | --- | --- | --- |
| F12 | front-end menus and in missions | Screenshot. Writes `snap_NNN.bmp` (24-bit BMP, size of the composed frame) in the working directory. `NNN` is the first unused number from `000` to `099`. | User |
| Ctrl + J | in missions | Toggles joystick input on or off, with a short on-screen message and a click sound. The message is suppressed by `-c`. | User |
| Ctrl + M | in missions | Toggles mouse input on or off, with a short on-screen message and a click sound. The message is suppressed by `-c`. | User |

## 4. Cheats

Cheats are unlocked by entering passcodes in the game (the same mechanism as in
the original game); each passcode matches one of 35 slots whose state is stored
in a pair of 32-bit flag words. Some slots are saved with the player settings
(concert hall, at the movies, low-resolution display modes, force-feedback
control and enable); the others last for the session. This reimplementation
adds no extra cheat keys. The unlock bits defined in
`src/libs/roguepc/game/game/include/game/cheats.h` are:

| Bit | Name | Meaning |
| --- | --- | --- |
| 0x1 | `CHEATF_BONUS_MISSION_A` | Bonus mission A unlocked. |
| 0x2 | `CHEATF_SECRET_CRAFT` | Secret craft (V-wing) unlocked. |
| 0x4 | `CHEATF_FALCON` | Millennium Falcon unlocked. |
| 0x8 | `CHEATF_TIE_INTERCEPTOR` | TIE interceptor unlocked. |
| 0x20 | `CHEATF_DEV_TEAM_PIC` | Development-team picture unlocked. |
| 0x40 | `CHEATF_EXPERT` | Expert mode (reduced craft health). |
| 0x800 | `CHEATF_CREDITS` | Credits access. |
| 0x8000 | `CHEATF_AT_ST` | AT-ST playable. |
| 0x80000 | `CHEATF_CONCERT_HALL` | Music room ("concert hall") unlocked. Saved. |
| 0x100000 | `CHEATF_AT_THE_MOVIES` | Cutscene player ("at the movies") unlocked. Saved. |
| 0x400000 | `CHEATF_INFINITE_LIVES` | Infinite lives. |
| 0x1000000 | `CHEATF_ALL_POWERUPS` | All power-ups. |
| 0x4000000 / 0x8000000 / 0x10000000 | `CHEATF_BONUS_MISSION_16` / `_17` / `_18` | Bonus missions 16, 17 and 18 unlocked. |
| 0x40000000 | `CHEATF_LOWRES_MODES` | Low-resolution display modes unlocked. Saved. |

The remaining bits (`CHEATF_SILENT_4`, `CHEATF_HEAD_*`, `CHEATF_UNK_*`) are
reserved slots whose effect is not described in the header (the `HEAD_*` slots
are the biography "head" unlocks).

## 5. Alphabetical index

| Name | Section |
| --- | --- |
| `-a` | 1.1 |
| `-c` | 1.1 |
| `-d N` | 1.1 |
| `-f N` | 1.1 |
| `-i` | 1.1 |
| `-l N` | 1.1 |
| `-o N` | 1.1 |
| `-s N` | 1.1 |
| `<name>_ENABLE_LOG` | 2 |
| `<name>_ENABLE_LOGFILE` | 2 |
| `<name>_WINDOWED` (`OPENSQUADRON_WINDOWED`) | 2 |
| `ASSERT_FAIL.LOG` | 2 |
| `Ctrl + J`, `Ctrl + M` | 3 |
| `F12`, `snap_NNN.bmp` | 3 |
| `FX_GLIDE_NO_SPLASH` | 2 |
| `mods\mods.txt`, folder `mods` | 2.1 |
| `OPENSQUADRON.LOG` | 2 |
| `Rogue Squadron.EXE` | 2 |
| `OPENSQUADRON_WINDOWED` | 2 |
| `SoundCard` (registry value) | 2 |
