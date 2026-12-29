# The Ultimate Yahtzee engine

The engine is for the Windows release of Ultimate Yahtzee. Its id is
`yahtzee`, in `src/engines/yahtzee/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Ultimate Yahtzee | `yahtzee` | Hasbro Interactive, 1996 | Windows | English, French and German CD editions | Classic, Triple, Painted, Battle and Pyramid play |

## Where it stands

The launcher recognises the three CD builds
described in [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources).
The Windows 95 reference covers startup, full matches in all five
modes, settings persistence and running with the disc absent.
French and German imports have also been checked in Reluva through a
full match and the saved high scores in each of the five modes.
Reluva starts the selected edition's executable with its bundled RenderWare
drivers. Triple has three scoring columns with different
multipliers. Painted adds scores for die colours and colour combinations.
In Battle, both players roll before the first roller can score.
Pyramid uses four-sided dice and two Pyramid combinations.

## Using it

For **Import Game…**, select either the folder containing the
CUE and BIN image or the extracted disc root containing `YAHTZEE.ID`
and the `YAHTZEE` directory. Reluva imports the game and disc data
into its library and adds a launcher entry. When the source contains
multiple editions, choose **Language** in the import dialog. The original
disc offers English, French and German, with English selected by default.
Each import includes the chosen edition and shared disc data. Import the
disc again to keep another language as a separate launcher entry. For a
CUE/BIN image Reluva also extracts the numbered CD audio tracks. Use
**Add Game** to play directly from an existing game folder.

**Import Game…** also accepts the original `SETUP` folder or its parent
when the loose game folder is missing. Reluva extracts `DATA.Z`, the
selected language archive, `RWWIN.Z` and `WIN95.Z` directly. The archives
alone supply Classic. Import the disc image for the other modes, movies
and original CD audio. Until the CD's files are beside the game, the
launcher's details say so, under *Missing Content*. [InstallShield .Z archives](../../common/installshield-z.md)

Triple, Painted, Battle and Pyramid use the CD data. Effects, short-loop
music, and movie audio play from the retail files. CD Music recognizes
numbered WAV or MP3 tracks beside the game executable or in `MUSIC`.
[Audio](systems/audio.md)

Open **This game's settings** for Ultimate Yahtzee in the launcher.
Set **Display Colors** to **High Color (16-bit)** for the next launch.
The default is **256 Colors**. In player setup, click the arrow beside a
name to choose a human or computer player, or click the name to type one.

From a table, choose **Help → Yahtzee Rules** or press **F1** to open the
retail help topics. [Windows Help](systems/help.md)

Mods play through a mod profile, their folders read over the game's
([content system, P7.8a](../../common/content-system.md)), laid out
as an import is: the game's files in `YAHTZEE/`
(`YAHTZEE/SCRIPTS/PAINTED2.RWX`, `YAHTZEE/MUSIC/track02.wav`), the
disc's movies at the top. A mod's program or DLL is never run, but a
mod may patch the edition's program, `MSS32.DLL` and `SMACKW32.DLL`,
and the DLLs in `DLLS/RWWIN` and `DLLS/WIN95` by their own names
(`rwdx8d20.dll.rpatch`), and have a script, once agreed to. A profile keeps its own saves and
settings, its first start taking the game's.

A translation pack is a language beside the game's own three: a
profile's pack runs the English edition with the pack's strings, menus,
dialogs and combo boxes' lines, in its code page, Reluva drawing the
letters its font lacks from the pack's `font.ttf`
([translation.md](../../common/translation.md#ultimate-yahtzee)).

To inspect a copy of the game's files, run `reluva-tool yahtzee files <game folder>`.
See [TESTING.md](TESTING.md) for the retail startup trace command.

### Asset viewer

Open Ultimate Yahtzee in `reluva-viewer` or run
`reluva-viewer <game folder>` with an installed or imported copy. The
viewer previews BMP and RLE images, WAV and MP3 audio, Smacker movies,
and illustrations in the retail Help files. Select a category and asset
with the mouse or use Tab and Up and Down. Use Left and Right for RLE
frames and Space for media playback. [RLE artwork](formats/rle.md)

**In the launcher:** its details, icon, window title, readme and rules
for each edition, and Verify Game Files, which checks the edition's
files by size and hash. Continue Game, manual pause and the shared frame
cap aren't offered yet, each with its reason in the details panel
([gameplay-integration.md](../../gameplay-integration.md#lego-island-and-ultimate-yahtzee-in-the-launcher)).

## This folder

| Page | What's in it |
|---|---|
| This page | The releases, engine status and how to use it |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Gaps in Reluva's support |
| [UNCONFIRMED.md](UNCONFIRMED.md) | Questions to check against the original |
| [TESTING.md](TESTING.md) | Automated tests and reference captures |
| [Classic play](systems/classic.md) | Rolling, scoring, and the end of a match |
| [Triple play](systems/triple.md) | Disc check, scoring columns and multipliers |
| [Painted play](systems/painted.md) | Coloured dice and the three scorecard sections |
| [Battle play](systems/battle.md) | Alternating rolls and delayed scoring |
| [Pyramid play](systems/pyramid.md) | Four-sided dice and the two Pyramid combinations |
| [Audio](systems/audio.md) | Sound effects, music settings, movies and CD tracks |
| [Windows Help](systems/help.md) | Rules, menu help, and in-game help navigation |
| [RenderWare calls](systems/renderware.md) | Device selection, table rendering and trace commands |
| [Startup, media and settings](systems/startup.md) | Loaded modules, CD reads, and option persistence |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | Sources and methods |
| [RLE artwork](formats/rle.md) | Palettes and image frames |

## Code

| Path | What |
|---|---|
| `yahtzee.cpp` | Launcher detection and game startup |
| `host.cpp` | Retail executable and DLL loading, drive mappings and startup diagnostics |
| `content.*` | Mod profiles: the layers on the drives, patches, scripts' limits, the layout, the start under one |
| `release_files.cpp` | The release's files, for telling a captured mod's from the game's |
| `gdi.cpp` | Windows drawing contexts, bitmaps, palettes, dialogs and frame capture |
| `tools/` | Game file inventory, retail host commands, and the content and capture checks |

## Tests

`reluva-tests yahtzee` runs the registration, detection, content and engine tests
in `tests/engines/yahtzee/`. See [TESTING.md](TESTING.md) for what they
cover.
