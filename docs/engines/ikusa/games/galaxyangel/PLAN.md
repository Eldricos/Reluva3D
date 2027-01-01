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

### What it starts from

- **The files:** the archives, tables, pictures and animations are worked
  out, the way the movies are scrambled, and the scripts' layout. A page for each is in
  [formats/](README.md#this-folder).
- **The program** runs in Reluva's x86 emulator, from its title screen to
  the first conversation. What it asks for and how far it gets are in
  [running.md](systems/running.md).
- **The text** needs a Japanese code page and font
  ([text.md](systems/text.md)).

### What a Japanese game brings

| Issue | What it means here | What to do |
|---|---|---|
| **The PC's language** | The game asks for no language: every text call uses the PC's own code page. That's why it needed a Japanese PC | The code page, locale and language become a setting of the emulated PC. Western stays the default, so no other game changes |
| **Two-byte characters** | The second byte can be `\`, `@`, `[`, `{` or a lower-case letter: 502 characters in the scripts end in `\`. Code that looks for those bytes one at a time breaks the text | Shift-JIS is read a character at a time, in the emulator's calls and Reluva's own readers. Unit tests on such characters (`ソ`, `表`, `能`) |
| **The font** | The game asks Windows for MS Gothic by name, which can't be given away. Liberation has no Japanese | A free font built in, as Liberation is for Arial (see [Decisions](#decisions)). The letters' shapes differ from the original's: a known difference |
| **Names in Shift-JIS** | On CD 1 and in the installer's cabinets. Read as Western text they come out wrong | The reader is told the code page. Names are kept as UTF-8, so an import is the same on every system |
| **Reluva's own windows** | The launcher's font has no Japanese, so by itself it can't show a Japanese title, message or path | The built-in Japanese font added to the launcher's. The list shows "Galaxy Angel", with the Japanese title beside it |
| **The installer** | Players report, on a download site, that it fails on a PC that isn't set to Japanese *(published)* | It's never run: the import reads the cabinets itself |
| **Typing** | The game switches the Japanese input method off (`ImmDisableIME`). Whether any screen takes typed text isn't known | Accept the call; look for text entry in the playthrough |
| **Checking it** | Wrong text is easy to miss for someone who can't read it | Screens compared with recordings of the original, and a tool that finds characters the font lacks. A reader of Japanese for the last playthrough, if one can be found |
| **Tests** | The game's text can't go in the repository | Made-up Shift-JIS text, built in code |
| **Translations** | Unofficial English, Spanish and Chinese patches [are listed](https://vndb.org/v860) *(published)*. They change the game's files | Not recognised at first, and said so. A player's own patched copy could be supported later |

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the engine from the template, in the
   family layout, recognising nothing yet; its pages, and one for each
   part of the game worked out so far
   ([README.md](README.md#this-folder)).
2. **Japanese text** (done), shared by every engine:
   [Shift-JIS](../../../../common/code-pages.md) (code page 932) to and
   from UTF-8; the code page, locale and language of the emulated PC
   [as a setting](../../../../common/x86/windows.md#a-japanese-pc-setlanguage);
   [the font](../../../../common/truetype.md); names in the ISO 9660 and
   InstallShield readers by code page; Japanese in the launcher.
3. **Detection and import** (done): version 1.00 recognised, and
   [imported from its four CDs](formats/files.md#in-reluva), asking for
   those not added yet, with either set of movies; its files verified.
4. **The program in the engine** (done): the Windows calls it lacked, each
   with its page and test; [the engine's host](systems/running.md#in-reluva),
   its frames shown and mouse and keys passed on; `reluva-tool ikusa run`,
   with clicks by frame. It plays from the title screen through the first
   conversation, text right, in Reluva's window.
5. **The archives, scripts and tables** (done): readers of
   [each format](README.md#this-folder), the pictures and animations too,
   and [a data viewer](TESTING.md#the-data-viewer). They list all 786
   scenes, 30 movies and 22 battles, for the later phases to be checked
   against.
6. **Sound** (done): [music, effects and voices](systems/sound.md), through
   DirectSound 8 and the Audio Compression Manager, compared with the
   files' own sound.
7. **Movies** (done): [a shared MPEG-1 decoder](../../../../common/video/mpeg1.md),
   from the published standard, and
   [DirectShow](../../../../common/x86/directshow.md) playing its files by
   content, not by name. All 59 decode to the pictures FFmpeg's program
   gives, within rounding, and the logo and the opening play in the game.
8. **The battles** (done): [`d3dxof.dll`](../../../../common/x86/dxfile.md),
   which reads their models, and quicker drawing of light, smoke and lines.
   The first battle is won, by a scripted route that's now a step of
   the [game-files test](TESTING.md#the-game-files-test).
9. **The whole game** (done): [orders in the battles](systems/battles.md),
   [saves and settings](formats/saves.md), and a tool that
   [plays the game by itself](systems/running.md#in-reluva), from a new game
   through every chapter and battle to an ending, and then to each of the
   others. A lost battle won by orders, the saves and the endings are steps of
   the [game-files test](TESTING.md#the-game-files-test).
10. **The launcher checklist and a playthrough** (the playthrough is next):
    every item of the
    [launcher checklist](../../../../launcher-integration.md#checklist) is
    done, with [controls](systems/controls.md) of the player's choice, a
    controller, Continue Game and pausing. What's left is a whole playthrough
    by a person, compared with the original
    ([how](TESTING.md#the-whole-game)).
11. **Other releases**, as copies are available to check: the DVD edition,
    the 1.10 update, and the sequels, Moonlit Lovers (2003) and Eternal
    Lovers (2004) *(published)*. None of these has been seen.

### Risks

- **The battles' speed.** [They fall](systems/running.md#speed) below 60
  frames a second in their thick. The graphics card could draw them instead,
  as it does for LEGO Island.
- **No person has played past the first battle.** What a tool can't judge, such
  as whether a voice fits its line, is still to be seen.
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
| December 2026 | BIZ UDGothic (Morisawa, SIL Open Font License 1.1) for MS Gothic | Measured against the scripts, it has every character. Its half-width letters are exactly half its full width, and its height is one em, as the game's fixed grid needs. IPA Gothic's licence asks more of anyone who changes it. The file is 4.7 MB, over the commit check's 1 MB, so the build fetches it, as it does SDL |
| December 2026 | MPEG-1 from the published standard; FFmpeg used only as a program, to check output | [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) |
| January 2027 | The game isn't let write to its movies' files; the host restores each as DirectShow reads it | An imported file must not be changed, and a copy of up to 104 MB for each movie is wasteful. Refused the file, the game plays it as it is |
| December 2026 | The import copies one set of movies, 640 x 480 unless the player picks the smaller, and always the voices | The two sets have the same names, so an install can hold only one. The game looks for the voices beside them, and asks for no CD *(seen, not traced)*, so they have to be there |
| December 2026 | The official Japanese release first; no translation patch | It's the copy at hand. The patches are other people's work on the game's files, with no licence seen |
