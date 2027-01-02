# Making mods

This guide shows how to change the game with files of your own: an example step by step, what a mod can change, and
what to do when it does not work.

A mod is a folder with files. While the mod is on, the game takes these files instead of the ones in its archives. The
archives stay as they are, so you can switch a mod off at any time.

## What you need

- The game: `Rogue Squadron.EXE` v1.01.00 with its data ([Requirements](../README.md#requirements)).
- `OpenSquadron.exe` from the release 0.2.0 or a later one. The release 0.1.0 does not support mods.
- `osq`, the command-line tool of [OpenSquadron Tools](https://github.com/tst-re/OpenSquadron-Tools), to take files
  out of the archives.
- An image editor that can save TGA files, for example [GIMP](https://www.gimp.org/). Windows Paint cannot.

This guide uses these folders. Put your own in their place, and keep the quotation marks: a path with a space needs
them.

| Folder | Content |
|--------|---------|
| `C:\Game` | The game folder: the one with `Rogue Squadron.EXE`. In the GOG release it is the folder `ROGUE` inside the folder of the game. |
| `C:\Work` | Your work: the downloaded release, the repository of the tools and the unpacked files. |

All commands are for PowerShell. Use the same window for all of them, because some commands set something for that
window only.

### Get the game program

1. Create the folder for your work:

   ```powershell
   New-Item -ItemType Directory -Force C:\Work
   ```

2. Download `OpenSquadron-v0.2.0-win32.zip` from the [Releases](https://github.com/tst-re/OpenSquadron/releases) page
   and save it in `C:\Work`. The zip with `pdb` in its name is only for debugging. If you take a later release, change
   the version in the commands below.

3. Unpack it and copy the program into the game folder:

   ```powershell
   Expand-Archive C:\Work\OpenSquadron-v0.2.0-win32.zip C:\Work\OpenSquadron-v0.2.0
   Copy-Item C:\Work\OpenSquadron-v0.2.0\OpenSquadron.exe "C:\Game"
   ```

### Build osq

You need Git and the .NET 10 SDK. `osq` is a 32-bit program, so you also need the x86 version of the .NET 10 runtime,
which the usual 64-bit SDK does not bring:

```powershell
winget install --id Microsoft.DotNet.SDK.10 -e
winget install --id Microsoft.DotNet.Runtime.10 -e --architecture x86
```

If the command `dotnet` is not found after that, open a new PowerShell window.

```powershell
cd C:\Work
git clone https://github.com/tst-re/OpenSquadron-Tools.git
cd C:\Work\OpenSquadron-Tools
dotnet build src\OpenSquadron.Cli -c Release
Set-Alias osq C:\Work\OpenSquadron-Tools\src\OpenSquadron.Cli\bin\Release\net10.0\osq.exe
osq --help
```

`Set-Alias` makes the short name `osq` work in this window. Repeat that line in every new window.

The examples below need nothing else. Only `osq audio export` needs more: for effects, songs and speech it uses
`osqaudio.dll`, which is not in the release. To get it, clone OpenSquadron to `C:\Work\OpenSquadron`,
[build it](../README.md#build-and-run) and then build `osq` again.

## Example

This mod gives the "bios" button on the first screen of the menu a picture of your own.

1. **Unpack the pictures of the menu.** The output folder must be empty or missing.

   ```powershell
   osq bundle unpack "C:\Game\DATA\BUNDLE.001" C:\Work\menu
   ```

   There is also a `BUNDLE.001` directly in the game folder. It is only a list of the files, and nothing but that list
   comes out of it ([Which archive](#which-archive)).

2. **Copy the three pictures of the button into a new mod.** The mod is called `my-button` here. Below `bundle`, the
   folders are the same as in the unpacked archive.

   ```powershell
   $images = 'SCOUNDREL\DATA\FETT\ROGUE\IMAGES'
   New-Item -ItemType Directory -Force "C:\Game\mods\my-button\bundle\$images"
   Copy-Item "C:\Work\menu\$images\BIOS000*.TGA" "C:\Game\mods\my-button\bundle\$images"
   ```

   | File | When the game shows it |
   |------|------------------------|
   | `BIOS0004.TGA` | normally |
   | `BIOS0005.TGA` | while the mouse is over the button |
   | `BIOS0006.TGA` | while the button is pressed |

3. **Change the pictures.** Open the three files in `C:\Game\mods\my-button\bundle\SCOUNDREL\DATA\FETT\ROGUE\IMAGES` in
   your image editor and paint over them. Keep the size of 99 x 49 pixels and save each as TGA under the same name, in
   upper case. The original has 16 bits for each pixel; 24 and 32 bits work too, with or without RLE compression. In
   GIMP, use **File > Export As**.

4. **Switch the mod on.** The file `mods\mods.txt` holds the names of the active mods.

   ```powershell
   Set-Content "C:\Game\mods\mods.txt" 'my-button'
   ```

5. **Start the game** in a window:

   ```powershell
   cd "C:\Game"
   $env:OPENSQUADRON_WINDOWED = '1'
   .\OpenSquadron.exe
   ```

   Press Esc to skip the opening. On the right side of the first screen, the "bios" button has your picture. Move the
   mouse over it to see the second one.

6. **Look into the log.** The game writes `OPENSQUADRON.LOG` into its folder, anew at each start.

   ```powershell
   Select-String -Path "C:\Game\OPENSQUADRON.LOG" -Pattern '[mods]' -SimpleMatch | ForEach-Object Line
   ```

   ```text
   [mods] Mod 1 of 1: "my-button", 3 files (0 in dat, 3 in bundle).
   [mods] "my-button", bundle "\SCOUNDREL\DATA\FETT\ROGUE\IMAGES\BIOS0004.TGA": opened.
   [mods] "my-button", bundle "\SCOUNDREL\DATA\FETT\ROGUE\IMAGES\BIOS0005.TGA": opened.
   [mods] "my-button", bundle "\SCOUNDREL\DATA\FETT\ROGUE\IMAGES\BIOS0006.TGA": opened.
   ```

   The first line says that the mod is on, the others that the game took your files.

To switch the mod off, take its name out of `mods.txt` or put a `#` in front of it.

## More examples

Both examples change files of the other archive, `DATA.DAT`. Unpack it once:

```powershell
osq dat unpack "C:\Game\DATA\OUT" C:\Work\dat
```

### A background

The pages of the menu have seven backgrounds, `backdrop/back1` to `backdrop/back7`, and the game picks one of them each
time. They are JPEG files without an extension, 640 x 480 pixels.

Save a picture of your own in this size as a JPEG in color, here `C:\Work\my-picture.jpg`. Then copy it under all seven
names and switch both mods on:

```powershell
New-Item -ItemType Directory -Force "C:\Game\mods\my-background\dat\data\backdrop"
1..7 | ForEach-Object { Copy-Item C:\Work\my-picture.jpg "C:\Game\mods\my-background\dat\data\backdrop\back$_" }
Set-Content "C:\Game\mods\mods.txt" 'my-button', 'my-background'
```

Start the game and open "high scores". For files of `DATA.DAT` the line in the log looks different:

```text
gsys_LoadResource(): "backdrop/back7" (0) comes from source "mods", "my-background".
```

### A text

The texts of the game are in three encrypted tables. `osq text` writes a table as a PO file, which you can change in a
text editor or in a PO editor such as Poedit, and makes a table of it again ([text][osq-text]).

```powershell
osq text export C:\Work\dat\data\front_TXT C:\Work\text
notepad C:\Work\text\txt-en.po
```

Find `msgid "SELECT LEVEL"`. Leave this line as it is, change the line below it and save the file:

```text
msgid "SELECT LEVEL"
msgstr "CHOOSE A MISSION"
```

Write the changed table into a mod and switch it on:

```powershell
New-Item -ItemType Directory -Force "C:\Game\mods\my-text\dat\data"
osq text import C:\Work\text\txt-en.po C:\Work\dat\data\front_TXT "C:\Game\mods\my-text\dat\data\front_TXT"
Set-Content "C:\Game\mods\mods.txt" 'my-button', 'my-background', 'my-text'
```

Start the game, create a player if there is none, and press "start". The new text is at the top of the next screen.

This example is for the English game. In the German, French, Italian and Spanish versions the file `LNGM.DAT` replaces
these texts, and a mod cannot change that file.

## How the game finds mods

```text
C:\Game\
  OpenSquadron.exe
  mods\
    mods.txt                             the active mods, one name per line
    my-button\
      bundle\SCOUNDREL\DATA\...          files of the BUNDLE files
    my-text\
      dat\data\front_TXT                 files of DATA.DAT: dat\<package>\<path>
      readme.txt                         other files are ignored
```

- **Same path, same name.** A file has to lie where it lies in the unpacked archive. Upper and lower case count, in
  `mods.txt` too. Below `bundle` everything is in upper case.
- **Priority.** When several mods have the same file, the game takes that of the mod that is named first in `mods.txt`.
- **New files.** A mod can hold files that the archives do not have. The game uses them only when something asks for
  them by name, for example a menu script that you changed.
- **Restart.** The game looks at the folders once, at its start.

The files `bundle.json` and `dat-hdr.json` that `osq` writes are not needed in a mod. All rules are in
[mods](architecture/engine/mods.md#folders).

### Which archive

| Archive | Command | Content |
|---------|---------|---------|
| `C:\Game\DATA\BUNDLE.001` | `osq bundle unpack` | Pictures, scripts and some views of the menu |
| `C:\Game\BUNDLE.000` | `osq bundle unpack` | Fonts, films, sounds and cursors of the menu |
| `C:\Game\BUNDLE.002` | `osq bundle unpack` | The views whose names end in `_P`. The game uses these, not the ones of the same name without `_P`. |
| `C:\Game\DATA\OUT` (`DATA.HDR`, `DATA.DAT`) | `osq dat unpack` | Everything else: models, textures, levels, songs, sounds, speech, texts, big pictures |

This is how the English GOG release is laid out. In another one, `osq bundle list <file>` prints `directory-only bundle`
for a file without data; the data is then in the file of the same name in the other folder. Unpack every archive into a
folder of its own.

## What you can change

"Your own program" means that no tool in this project writes the format yet. The format document has what such a program
needs.

| What | Where in the mod | What makes the file | Size and format |
|------|------------------|---------------------|-----------------|
| Pictures of the menu | `bundle\SCOUNDREL\DATA\FETT\ROGUE\IMAGES\*.TGA` | image editor | TGA in the size of the original. If the original has 32 bits, it has transparent parts: keep the alpha channel. |
| Backgrounds, pictures of pilots and levels | `dat\data\backdrop\` | image editor | JPEG in the size of the original, color or grey, no CMYK, without an extension. Some files there are not JPEG: see the next row |
| Logos, medals and other pictures with a header of their own | `dat\data\backdrop\`, `dat\data\fonts\` | your own program | [Picture](formats/texture.md#picture) |
| Texts of missions and menus, subtitles | `dat\data\front_TXT`, `game_TXT`, `voice_TXT` | [`osq text`][osq-text] | [TXT](formats/txt.md) |
| Help line and messages of the menu | `language.tab`, next to `dat` and `bundle` | text editor | [TAB](formats/tab.md), [what it covers](architecture/engine/mods.md#languagetab) |
| Views and scripts of the menu | `bundle\SCOUNDREL\DATA\FETT\ROGUE\*_P.SLB`, `OVERLAY.SLB`, `CONFIG\*_P.SLB` and `SCRIPTS\*.S` in the same folder | text editor | [SLB](formats/slb.md) |
| Models with their textures | `dat\data\...\<model>_HOB`, `<model>_HMT` | your own program; [`osq model`][osq-model] exports only | [HOB](formats/hob.md), [HMT](formats/hmt.md) |
| Textures of effects, overlay, shadows; animations; palettes | `dat\data\...` | your own program | [Textures](formats/texture.md) |
| Songs | `dat\data\sound\<song>_SNG` | your own program; [`osq audio`][osq-audio] exports only | [SNG](formats/sng.md) |
| Instruments and sound effects | `dat\data\sound\*_SND` | your own program; `osq audio` exports only | [SND](formats/snd.md) |
| Speech | `dat\data\speech` | your own program; `osq audio` exports only | [Speech](formats/speech.md) |
| Fonts of the menu | `bundle\SCOUNDREL\DATA\FETT\GENERAL\FONTS\*.BM` | your own program | [BM](formats/bm.md) |
| Levels, cutscenes, other fonts, films, and all files not named above | `dat\data\level\`, `dat\data\cuts\`, `dat\data\fonts\`; `*.SNM` and `*.SAD` below `bundle`; others | your own program | not described yet |

## When it does not work

Three questions, each answered by `OPENSQUADRON.LOG`:

1. **Is the mod on?** Look for `Mod 1 of 1: "my-button"`. The number of files tells whether the game found all of them.
2. **Did the game take the file?** Look for the name of the file, with `opened.` for the BUNDLE files or
   `comes from source "mods"` for `DATA.DAT`. Without such a line the path or the name is wrong, or the game has not
   asked for the file yet: many files are read only when a page or a mission opens.
3. **Did it refuse the file?** If the game closes by itself, the reason is in a line that starts with `[assert]`, and in
   `ASSERT_FAIL.LOG`. For a model or a picture of the menu the game goes on: look for `is damaged:`, `is not loaded:` or
   a line that starts with `[pictures]`.

If there is no `OPENSQUADRON.LOG`, the game did not start from the game folder.

### The mod is not on

| Message, after `[mods]` | What to do |
|-------------------------|------------|
| `No mods: there is no "mods\mods.txt".` | Create the file in the folder `mods` of the game folder. Check that it is not called `mods.txt.txt`: Windows can hide the extension. |
| `No mods: "mods\mods.txt" is UTF-16 or no text. Save it as UTF-8 or ANSI.` | Save it again in this encoding. `>` in Windows PowerShell writes UTF-16; use `Set-Content`. |
| `No mods: none is active.` | No line of `mods.txt` names a mod that can be used. The lines above this one say why. |
| `mods.txt: there is no folder "<name>"; skipped.` | Correct the name in `mods.txt`. |
| `mods.txt: "<name>" differs from the folder "<folder>" only in case; skipped.` | Write the name as the folder has it. |
| `"<mod>" is off: mods.txt does not name it.` | Add the name to `mods.txt` if you want the mod. |

### A file is not used

| Message, after `[mods]` | What to do |
|-------------------------|------------|
| The number of files is right, but no line says that the game took one, although you opened the page or mission | Compare the path with the unpacked archive. A missing `data` in `dat\data` and an extension such as `.jpg` that the original does not have give no message. |
| `Mod 1 of 1: "<mod>", 0 files (0 in dat, 0 in bundle).` | The folders `dat` and `bundle` have to lie directly in the folder of the mod. |
| `"<mod>", bundle "<path>": names in the BUNDLE files have no lower case letters; skipped.` | Rename the file or folder to upper case. |
| `"<mod>", bundle "<path>": the game asks only for files below \SCOUNDREL\DATA; skipped.` | Put `SCOUNDREL\DATA` between `bundle` and the rest of the path. |
| `"<mod>", dat "<path>": it is in no package; skipped.` | Put the file into the folder of its package, usually `dat\data`. |
| `"<mod>", dat "<path>": differs from "<path>" only in case; skipped.` | Rename the file as the second path says. |
| `dat "<path>": taken from "<mod>", skipped in "<mod>".` | Two mods have the file. Change their order in `mods.txt` if you want the other one. |

All messages: [mods](architecture/engine/mods.md#messages).

### A picture of the menu is black or missing

The line starts with `[pictures]` and the path of the picture. It is there once, also when the menu loads the picture
several times.

| Reason | What to do |
|--------|------------|
| `The file is too short` | The `.TGA` or `.BM` file is empty or has no whole header. Save or copy it again. |
| `The file ends too early, the rest of the picture is black` | The TGA file is cut short. Save or copy it again. |
| `The file ends too early`, `Not a BM file`, `Its kind of color is not supported`, `Its kind of compression is not supported`, `Its number of frames is wrong`, `The picture has no pixels`, `The picture has no palette, it is black` | The `.BM` file is damaged or has another format. What the game reads: [BM](formats/bm.md). |
| `The picture is too large` | Use the size of the original. If the size is right, a `.TGA` file has another format, for example PNG. Renaming does not convert it: save it as TGA. |
| `Not a JPEG file: starts with ...` | The `.JPG` file has another format or is damaged. Save it as JPEG. |
| `Only pictures in color (YCbCr or RGB) or grey are supported` | The `.JPG` file is in CMYK. Convert it to RGB and save it again. |
| `Premature end of JPEG file`, `Empty input file` | The `.JPG` file is cut short or empty. Save or copy it again. |
| Any other reason | Save the `.JPG` file again as a usual JPEG in color with 8 bits for each channel. |

If there is no such line and the picture is missing or looks like noise, a `.TGA` file can have another format, too.

### The game closes

The line starts with `[assert]`. For a JPEG picture it goes on with `backdrop_LoadResource: "backdrop/<name>":` and one
of these reasons:

| Reason | What to do |
|--------|------------|
| `Not a JPEG file: starts with ...` | The file has another format, for example PNG. Renaming does not convert it: save it as JPEG. |
| `<w> x <h> pixels do not divide into whole tiles` | Use the size of the original. |
| `<w> x <h> pixels, at most 1024 x 1024 are supported` | Use the size of the original. |
| `only pictures in color (YCbCr or RGB) or grey are supported` | The picture is in CMYK. Convert it to RGB and save it again. |
| `Premature end of JPEG file` | The file is cut short. Copy or save it again. |
| Any other reason | Save the picture again as a usual JPEG in color with 8 bits for each channel. |

For a texture, a picture with a header or a palette, the line names the file and the reason. What the game checks is in
[Textures, pictures and palettes](formats/texture.md#constraints).

## What a damaged file does

The game does not go back to the original when the file of a mod is damaged.

| File | Effect |
|------|--------|
| JPEG picture, texture, picture with a header, palette, font of `DATA.DAT`, map of a level | The game closes and names the file and the reason in the log. |
| Model | It is not loaded, and the log says `is damaged:` with the reason. The game goes on, but can crash where it needs the model. |
| Song | A song that is empty or cannot be read is not played. Its content is not checked: a damaged one can sound wrong or crash the game. |
| Instruments, sound effects, speech | The game closes when the file is empty or cannot be read. Its content is not checked: a damaged one can sound wrong or crash the game. |
| Cutscenes, medal and weapon data | The game closes when the file is empty or cannot be read. The content is not checked. |
| Film | It plays up to the damage. |
| View or script of the menu | Buttons, texts or the background are missing or broken. |
| Font of the menu | Its texts have the first font. When the first or the last font of the list is damaged, all texts have small built-in letters. The log names the file and the reason. |
| Text table | Texts are missing. |
| Picture of the menu | What a `.TGA` file that is cut short leaves out is black. A `.TGA` file that is empty or too large and any damaged `.JPG` file are not shown. The log names the file and the reason. |
| Picture of the menu in another size | It does not fit its place. There is no message. |

## Limits

- A picture or texture has at most 1024 pixels on a side. Pictures of the menu (TGA) are the exception, but the menu
  does not scale them.
- Textures have one level, no mipmaps. Fine detail in a large texture flickers at a distance.
- The game keeps all its data in 64 MB of memory. Many large textures can pass this limit, and then the game closes.
- A list of textures needs a fixed number of them, and an animation the size and format of the texture of its model
  ([Files and what the game uses](formats/texture.md#files-and-what-the-game-uses)).

A mod cannot change:

- the logic of the missions, which is C code in OpenSquadron;
- what the game reads from `Rogue Squadron.EXE`: the end credits, the lines of the copyright screen and some font
  sheets (the fonts in the archives can be changed);
- `LNGM.DAT`, the texts of the German, French, Italian and Spanish versions;
- settings and saved games.

## See also

- [mods](architecture/engine/mods.md): all rules and messages, and how the game reads mods.
- [Runtime options](RUNTIME-OPTIONS.md): window mode, log files and switches.
- [Data formats](formats/README.md)
- [OpenSquadron Tools](https://github.com/tst-re/OpenSquadron-Tools/blob/main/docs/README.md): all commands of `osq`.

[osq-text]: https://github.com/tst-re/OpenSquadron-Tools/blob/main/docs/tools/text.md
[osq-model]: https://github.com/tst-re/OpenSquadron-Tools/blob/main/docs/tools/model.md
[osq-audio]: https://github.com/tst-re/OpenSquadron-Tools/blob/main/docs/tools/audio.md
