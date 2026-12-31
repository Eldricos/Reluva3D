# Galaxy Angel: plan

## Goal

The Japanese Windows release, version 1.00 (Broccoli, four CDs,
[August 2002](https://game.watch.impress.co.jp/docs/20020823/ga.htm)),
imported once from its CDs and played on a PC set to any language, with
no Japanese Windows, no CD swaps and no DirectShow codecs: the title
screen, the conversations with their voices and choices, the battles, the
movies, saving and loading, the endings and the appendix.

It's Reluva's first game that isn't in a Western language, so what it
needs for that is built as shared code, for the next one too.

### What the files show

From a first look at the four CDs' images, and at the files its installer
holds. Each fact moves to its own page, with its source, as its phase
comes.

- **The program is compiled, on a library of its own.** `GA.exe` (1.0 MB,
  Visual C++ 6, July 2002) stands on `IksBase.dll`, `IksApp.dll`,
  `Iks2DGrp.dll`, `Iks3DGrp.dll` and `IksSnd.dll`, "(c) 2002
  Ikusabune". They use Direct3D 8, DirectSound 8, DirectShow, the Audio
  Compression Manager and GDI's fonts *(from the code)*.
- **The files are in archives**, `Dat\gadat*.pak` with volumes `.p00`,
  `.p01`...: an index of name hashes, places and sizes, with some entries
  deflated and checked by CRC-32. A prototype reads all 22,940 entries of
  the 12 archives *(confirmed)*. All 9,926 file names found in the tables
  and scripts are plain ASCII.
- **The story is plain text.** 318 scripts in Shift-JIS hold 36,774 lines
  of text and 24 different commands *(confirmed)*. For the battles only
  tables and models have been found, so how they play is in `GA.exe`
  *(inferred)*.
- **The tables** (`IIDX`) are compiled lists of sections, keys and text.
  Their layout is partly known *(seen, not traced)*.
- **The sound** is WAV: 43 pieces of music (IMA ADPCM, 72 minutes), 159
  effects (mostly Microsoft ADPCM) and 12,728 voice lines (nearly all IMA
  ADPCM, about 16 hours). Reluva has the codecs.
- **The movies** are MPEG-1 films in two sets of the same names, 640 x 480
  and 320 x 240. The first 1,024 bytes are scrambled with the bytes that
  follow them. The game unscrambles the file on the disk, has DirectShow
  play it, and scrambles it again *(from the code; the rule restores all
  59 files)*.
- **The installer** is InstallShield 6, its files split over the CDs. A
  prototype takes out all 92, each matching its MD5 *(confirmed)*. It has
  the layout of version 7, which Reluva reads.
- **No CD check** has been found in what the program imports or its text
  *(seen, not traced)*.

### What a trial run shows

`GA.exe` was run in Reluva's x86 emulator by a throwaway host, which stood
in roughly for the calls Reluva lacks. No sound device or DirectShow was
given to it.

- It shows its title screen about two seconds after starting. A new game
  plays its prologue and reaches the first conversation, with its
  portrait, and it writes its save files *(confirmed)*.
- It ran at 60 to 160 frames a second on four processors *(confirmed)*.
- With the code page set to Japanese and a free Japanese font, the text is
  right and at its size. With the Western code page Reluva has now, each
  character is taken as two, and the text is nonsense *(confirmed)*.
- Not tried yet: sound, movies and the battles.

What it lacked:

| Part | Missing |
|---|---|
| Text | A Japanese code page: `GetACP`, `IsDBCSLeadByte` and `IsDBCSLeadByteEx`, `CharNextExA`, `CharPrevExA`, `CharLowerBuffA` |
| Fonts | `GetGlyphOutlineA`, with the font's size, its `GetObjectA` and its `GetTextMetricsA` in agreement |
| Files | `mmioInstallIOProcA` and `mmioSendMessage`: the archives are opened through a procedure of the game's own |
| Timers | `timeSetEvent` setting an event (`TIME_CALLBACK_EVENT_SET`): the event's handle is called as a function now, so the program stops or faults |
| Models | `DirectXFileCreate` (`d3dxof.dll`), not called as far as the trial went |
| Small calls | `UuidCreate`, `UuidCompare`, `PtInRect`, `UnionRect`, `SetFileAttributesA`, `CreateDirectoryA`, `GetTempPathA` and a few more |
| Movies | MPEG-1 in the DirectShow stand-in; Reluva has no MPEG-1 decoder |

### What a Japanese game brings

| Issue | What it means here | What to do |
|---|---|---|
| **The PC's language** | The game asks for no language: every text call uses the PC's own code page. That's why it needed a Japanese PC | The code page, locale and language become a setting of the emulated PC. Western stays the default, so no other game changes |
| **Two-byte characters** | The second byte can be `\`, `@`, `[`, `{` or a lower-case letter: 502 characters in the scripts end in `\`. Code that looks for those bytes one at a time breaks the text | Shift-JIS is read a character at a time, in the emulator's calls and Reluva's own readers. Unit tests on such characters (`ソ`, `表`, `能`) |
| **The font** | The game asks Windows for MS Gothic by name, which can't be given away. Liberation has no Japanese | A free font built in, as Liberation is for Arial (see [Decisions](#decisions)). The letters' shapes differ from the original's: a known difference |
| **Names in Shift-JIS** | On CD 1 and in the installer's cabinets. Reluva reads both as Western text | The reader is told the code page. Names are kept as UTF-8, so an import is the same on every system |
| **Reluva's own windows** | The launcher's font has no Japanese, so a Japanese title, message or path can't be shown | The built-in Japanese font added to the launcher's. The list shows "Galaxy Angel", with the Japanese title beside it |
| **The installer** | Players report, on a download site, that it fails on a PC that isn't set to Japanese *(published)* | It's never run: the import reads the cabinets itself |
| **Typing** | The game switches the Japanese input method off (`ImmDisableIME`). Whether any screen takes typed text isn't known | Accept the call; look for text entry in the playthrough |
| **Checking it** | Wrong text is easy to miss for someone who can't read it | Screens compared with recordings of the original, and a tool that finds characters the font lacks. A reader of Japanese for the last playthrough, if one can be found |
| **Tests** | The game's text can't go in the repository | Made-up Shift-JIS text, built in code |
| **Translations** | Unofficial English, Spanish and Chinese patches [are listed](https://vndb.org/v860) *(published)*. They change the game's files | Not recognised at first, and said so. A player's own patched copy could be supported later |

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template (`cmake/NewEngine.cmake`,
   engine `ikusa`, "Ikusa"), in the family layout with this game as
   `galaxyangel`; the standard pages; the rows in the READMEs' tables; the
   facts above on their own pages. The template refuses a docs folder that
   exists, so this page is set aside while it runs.
2. **Japanese text**, shared, on a `common/` branch of its own: Shift-JIS
   (code page 932) to and from UTF-8 in `src/common/`; the code page,
   locale and language of the emulated PC as a setting; the font;
   names in the ISO 9660 and InstallShield readers by code page. Gate: every
   existing test's record is unchanged.
3. **Detection and import**: InstallShield 6; `kVariants` for version
   1.00, language `ja`; *Import Game...* from the four CDs, asking for
   those not added yet; the voices always copied, and the 640 x 480 movies
   unless the smaller are chosen. About 2 GB.
4. **The program in the engine**: the calls the trial lacked, written
   properly, each with its page and test; the engine's host, its frames
   shown and mouse and keys passed on; `reluva-tool` running it with
   clicks by frame, as LEGO Island's does. Gate: from the title screen
   through the first conversation, text right, in Reluva's window.
5. **The archives, scripts and tables**: readers and a data viewer, which
   also list every scene, movie and battle, for the later phases to be
   checked against.
6. **Sound**: music, effects and voices, through DirectSound 8 and the
   Audio Compression Manager.
7. **Movies**: a shared MPEG-1 decoder in `src/video/`, from the published
   standard (ISO/IEC 11172), and DirectShow playing its files by content,
   not by name. Gate: all 59 decode to the pictures FFmpeg's program gives,
   and the opening plays in the game.
8. **The battles**: `d3dxof.dll` if they need it, what else
   Direct3D 8 lacks, and speed with everything on screen. Gate: the first
   battle won.
9. **The whole game**: saves and settings, a scripted route for the
   game-files test (`RELUVA_GALAXYANGEL`), every chapter, every ending.
10. **The launcher checklist and a playthrough**: every item of the
    [launcher checklist](../../../../launcher-integration.md#checklist);
    a whole playthrough by a person, compared with the original.
11. **Other releases**, as copies are available to check: the DVD edition,
    the 1.10 update, and the sequels, Moonlit Lovers (2003) and Eternal
    Lovers (2004) *(published)*. None of these has been seen.

### Risks

- **The battles are untried.** They're where most of the 3D is expected
  *(inferred)*, so it's there that Direct3D 8's stand-in may fall short.
  Trying a battle early, from a save, is worth it once phase 4 is done.
- **MPEG-1 is the largest new piece**, and the only one nothing in Reluva
  can stand in for. Until it's there a movie is skipped, so the later
  phases don't wait for it.
- **The game rewrites its movies' files.** An imported file must not be
  changed, and copying up to 104 MB aside for each movie is wasteful. The
  host keeps only the changed bytes in the player's folder, or answers the
  game's two calls itself.
- **The original has to be seen running**, for the text's look, the
  movies' timing and the battles' speed. Recordings of this release are
  the first thing to look for; a Japanese Windows XP machine would settle
  the rest.
- **The shared emulator changes** reach every hosted game. Western
  behaviour stays the default, and the other games' tests are run on each
  change.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for a family of games, `ikusa`, with this game as `galaxyangel` | The five libraries are a general engine of their maker's, Ikusabune, apart from the game's program. As with `phoenixvr` and `ishell`, the engine is named for it. Whether the two sequels use it hasn't been checked, so pages stay in this game's folder |
| December 2026 | Run the game's own program in the x86 emulator, not a native engine | The trial run reaches the first conversation with a short list of calls to add. A native engine could play the scripts, but the battles are compiled code, with nothing to read their rules from but `GA.exe` |
| December 2026 | The language is a setting of the emulated PC, shared by all engines, not something the `ikusa` engine works around | Any other Japanese game needs the same. It also keeps the game's own text code running unchanged |
| December 2026 | BIZ UDGothic (Morisawa, SIL Open Font License 1.1) for MS Gothic; to be confirmed in phase 2 | Measured against the scripts, it has every character. Its half-width letters are exactly half its full width, and its height is one em, as the game's fixed grid needs. IPA Gothic's licence asks more of anyone who changes it. The file is 4.7 MB, over the commit check's 1 MB, so it's either listed there or fetched by the build as SDL is |
| December 2026 | MPEG-1 from the published standard; FFmpeg used only as a program, to check output | [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) |
| December 2026 | The official Japanese release first; no translation patch | It's the copy at hand. The patches are other people's work on the game's files, with no licence seen |
