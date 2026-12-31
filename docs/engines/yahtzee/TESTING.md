# Ultimate Yahtzee: testing

## Automated checks

### Unit tests

| Suite | What it checks |
|---|---|
| `yahtzee.unit.detection` | Engine registration and rejection of an empty folder |
| `yahtzee.unit.content` | Mod profiles: layers on C: and D: as an import lays them out, a mod's program never loaded, writes to C:'s copy only, an empty profile the same as none, patches agreed to and applied as the program loads, scripts, the start and its settings, the layout, the release's files under an import's names and an install's |
| `yahtzee.unit.translation` | A translation pack's lines from the program's and MFC40.DLL's strings, menus, dialogs and combo boxes' lines, file names left out; each written in the pack's code page (menus as the program reads them), what's filled in kept, a dialog's labels given room where a pack's words don't fit (by alignment, beside a button, in a group box, a lone label widening its dialog) and what still doesn't fit told, the programs made from a pack folder, and the program's strings and dialog captions as the emulator gives them |
| `yahtzee.unit.rle` | Viewer registration, extended runs, delta frames, overlay transparency, and malformed records |
| `common.unit.windows` | Guest cursor moves, window timers, popup menu commands, and PCM buffer completion and reset |
| `common.unit.windows_resources` | Extended Windows dialogs, combo selection and cancellation, WinHelp title fallback, embedded DIB and WMF pictures, resources and their text written again, and a program run in another code page |

### The basic engine test

`yahtzee.engine` checks that the engine rejects an empty install
before opening a window. It compares the result with the synthetic record in
`tests/engines/yahtzee/data/engine-record.txt`.

### The game-files test

Use the English CD root or its `YAHTZEE` folder with the usual game-files
runner. The suite also picks up the game's launcher entry when
`RELUVA_YAHTZEE` is unset.

```sh
RELUVA_YAHTZEE=/path/to/disc ctest --test-dir build -R '^yahtzee\.gamedata\.' --output-on-failure
```

For a multilingual disc, open **Import Game…** and check that the
language list offers English, French and German. Import each language
into its own folder, then run detection on each destination. Each folder
should detect only the selected edition. Select an imported folder as
a new import source and check that the language list is absent. To
exercise selection from the command line, pass `--language fr` or
`--language de` to `reluva-tool import` with the disc source and a
destination.

#### Multilingual CD import

The `yahtzee-disc.gamedata.import` test uses the original mixed-mode
CUE/BIN with all three editions. Give it the folder containing the image.
It imports through `reluva-tool import --language`, checks that each
destination detects one edition and contains only its language files,
and compares the shared disc files and all six WAVs against the record
for the original disc. It also plays Classic track 03 in each edition
and verifies that the WAV reached the mixer.

On Linux or macOS:

```sh
RELUVA_YAHTZEE_DISC="/path/to/original CD" ctest --test-dir build -R '^yahtzee-disc\.gamedata\.import$' --output-on-failure
```

On Windows with the Visual Studio build:

```powershell
$env:RELUVA_YAHTZEE_DISC = 'C:\path\to\original CD'
ctest --test-dir build -C Release -R '^yahtzee-disc\.gamedata\.import$' --output-on-failure
```

The import test needs about 500 MB for the three imports under
`build/gamedata/yahtzee-disc/import/`.

The `yahtzee-disc.gamedata.fr-matches` and
`yahtzee-disc.gamedata.de-matches` tests each import one edition, then
complete Triple, Painted, Battle and Pyramid. They save the final
high-score screenshots and the game's INI files under
`build/gamedata/yahtzee-disc/`, in separate work folders per language
and mode. Use `-R '^yahtzee-disc\.gamedata\.(fr|de)-matches$'` in either
command above to run both. All three tests skip when the variable is unset.

#### Installer archives

Set `RELUVA_YAHTZEE_SETUP` to the original `SETUP` folder or the loose
disc root and use the same build configuration as the other retail checks.

```sh
ctest --test-dir build -R '^yahtzee\.gamedata\.installer$' --output-on-failure
```

The test stages just the archives, imports all three editions, and checks
each imported file against the recorded inventory.
It also rolls in Classic and checks the localized Exit prompt. The test
skips when the variable is unset.

Build Reluva first using the [Windows build instructions](../../../README.md#windows-visual-studio-2022).
Use the same PowerShell session to set all three media paths and run the
Yahtzee suite.

```powershell
$env:RELUVA_YAHTZEE = 'C:\Games\Yahtzee\English Disc'
$env:RELUVA_YAHTZEE_DISC = 'C:\Games\Yahtzee\Original CD Image'
$env:RELUVA_YAHTZEE_SETUP = 'C:\Games\Yahtzee\Original Disc\SETUP'
ctest --test-dir build -C Release -L '^yahtzee$' --output-on-failure
```

#### Launcher smoke test

Run these steps in Reluva on each desktop platform:

1. Click **Import Game...**, cancel the system folder picker, and check
   that the game list is intact. Reopen it and select the folder with
   the original CUE/BIN. A folder path with spaces exercises the
   path returned by the system picker.
2. Choose **French** and import. Repeat with **German**. Check that each
   gets a separate launcher entry and that the installed folder contains
   its own executable, language data, and `track02.wav` through
   `track07.wav`.
3. Select either installed folder in **Import Game...** and check that
   the language list is absent. Cancel this import.
4. Start each imported entry, skip the intro, and open Classic. Check
   the localized labels. In **Options → Game Settings**, select CD music
   and clear sound effects. Check that the music plays and a roll works.

#### Localized retail checks

To exercise the French or German executable, add `--language fr` or
`--language de` to `yahtzee retail-check`. Use the `YAHTZEE` folder
of that import as the game folder and a fresh work folder for each scenario.

| Localized scenario | What it checks |
|---|---|
| `classic` | Undo and matching saved score and active player after a relaunch |
| `classic-match` | All 13 score cells, the final high-score screen, and the matching entry in the retail INI |
| `classic-exit` | Cancel the localized confirmation, roll again, then confirm Exit |
| `triple`, `painted`, `pyramid` | Commit the first provisional score and accept the localized hand-off |
| `battle` | Dismiss the rule notice, score both sides of the first round, and accept the next leader's localized hand-off |
| `triple-match`, `painted-match`, `pyramid-match` | Complete all 39, 20, and 11 turns respectively, and match the displayed high score to the saved score and localized player name |
| `battle-match` | Complete 13 rounds with two human players, check the localized hand-offs and alternating lead, and match both displayed scores to the saved entries |
| `missing-disc` | Dismiss the prompt from each of the four CD modes and return to the title |
| `help` | Check localized tabs, navigation and search prompts, find topics with uppercase accented queries, verify the UTF-8 HTML and both print notices, and resume play |

Pass `-` as the disc folder for Classic, missing-disc and Help checks.
The CD-mode play checks require the imported CD root or a folder with its
`YAHTZEE.ID` marker. For example, to check the French Classic match:

```sh
reluva-tool yahtzee retail-check /path/to/french-import/YAHTZEE - /tmp/yahtzee-fr-classic classic-match --language fr
```

#### English retail fixtures

| Step | What it checks |
|---|---|
| `release` | Recognition of the English Windows release |
| `import` | The import plan copies byte-identical files and the destination is detected again |
| `classic` | A two-human game scores and undoes Chance. A separate run edits the Save filename, then double-clicks it in Load after relaunch and checks the restored score and next player. |
| `high-color` | Classic opens and completes a roll at 16-bit color |
| `windows-ui` | Closing Game Settings restores the table immediately. Switching High Scores from Classic to Triple keeps the background and controls visible. |
| `triple`, `painted`, `battle`, `pyramid` | Each CD mode reaches its own table and completes its first roll |
| `classic-match`, `triple-match`, `painted-match`, `pyramid-match` | Complete solo matches, check that first-roll face counts add up to Chance, Palette, or Hand of Fate, and compare the on-screen high score with the written entry. Triple also checks the ×2 and ×3 Chance scores. Painted checks that the five colour scores add up to Palette. |
| `battle-match` | Complete 13 rounds with two human players, verifying the prompts, alternating lead, and both persisted high scores |
| `triple-save`, `painted-save`, `battle-save`, `pyramid-save` | Save between turns, launch a fresh table, load the saved game, verify the restored totals and active player, and roll again |
| `computer`, `battle-computer` | Choose Mr. Dumb. Classic checks that he completes his turn and play returns to the human. Battle checks that he rolls the red dice after the human plays green; when the human's green click on Chance comes before the game takes the roll and is lost, the game asks Player One again once the red dice are rolled, the check answers it, and Mr. Dumb then scores his red dice at once and hands back. |
| `audio` | Sample the mixer during a Classic roll with effects enabled and with both effects and music off, then check the Short Loop Music output at an idle table |
| `movie-audio` | Sample the retail intro and credits PCM through the mixer with game music and effects disabled |
| `content` | Mod profiles over the game (`yahtzee content-check`): the files the game's Windows finds on C: and D: with no profile, an empty one and a test mod (a copy of a file Classic reads, a patch to `YAHTZEE.EXE` applied as it loads, a script), a rival's file chosen against, Classic played to a roll reading the mod's copy, safe mode, the content system, mods and game unchanged |
| `translation` | A translation pack (`translation-export`, again, and a made-up pack's), the English as a pack checked, and `yahtzee retail-check … translation` with no pack, the made-up pack and the English as a pack: the players' dialog, the Options menu, Game Settings and the File menu saved as pictures, leaving's question reaching Reluva by its caption's number. The made-up pack's pictures differ from the game's; the English's are the game's. See [translation.md](../../common/translation.md#ultimate-yahtzee) |
| `help` | F1 opens the retail Contents, the keyboard expands and collapses groups, and the scrollbar reaches the end of Classic rules. Export saves all nine Classic illustrations and keeps the scroll position. Index opens Load help, replacing a Find query opens Pyramid rules, and a failed export stays in Help. Closing Help resumes play. |

`yahtzee capture-check <release> <copy> [scratch]` checks a captured
mod against your own two copies of the game, a disc's root or an
install: the files changed or added in the copy kept as a mod, a
changed program left out, a file the release lacks named as official.

The test runner skips the CD mode and movie checks for a standalone
game folder and the Help check when the retail `YAHTZEE.HLP` is
absent. The movie check also needs both Smacker files. With no
retail folder or launcher entry, all game-files checks are skipped.
The input runs headless through the retail host. The checks use small
static screen regions such as the Roll labels and compare scores within
each run, so the recorded result is independent of the dice rolled.
The Roll label fingerprints come from the hosted English CD captures
at 640×480. If a rendering change moves those labels, check the new
frames against the reference before updating the fingerprints in
`src/engines/yahtzee/tools/retail_check.cpp`.

The records under `tests/engines/yahtzee/data/gamedata/english/` contain
checksums and summaries. Logs, temporary saves, and a last-frame PNG
when an input run fails are under `build/gamedata/yahtzee/`. See the
[shared game-files guide](../../DEVELOPMENT.md#the-game-files-test-with-your-own-copy-of-the-game)
for record updates and launcher-based selection.

### Manual coverage

The manual checks below cover Windows 95 comparisons, held dice and
rerolls, opponent behaviour through a full match, Battle's third red
roll, and variant-specific category and column restoration. Use an
original mixed-mode CUE/BIN image to check
CD music extraction, then run the [CD music scenario](systems/audio.md#in-reluva)
on the imported game to verify playback.

### Tracing RenderWare in Reluva

The interactive trace tool scripts the title, a table and its first
roll, then closes the game through its menu. Classic also scores
Chance at either display depth. Use `--full-match` to trace every
Classic turn, the high-score screen and shutdown.
[RenderWare trace commands](systems/renderware.md#repeating-a-capture)

### Tracing startup in Reluva

Run the English retail data in the headless host with an instruction budget:

```sh
build/reluva-tool yahtzee host "/path/to/disc/YAHTZEE" - "/path/to/work/yahtzee" 120000000 --frame "/path/to/work/title.png"
```

Use the `YAHTZEE` folder of the English PC disc tree. The folder
contains the executable, the `DLLS` directory, and the ancillary
libraries. The example omits the disc for a shorter title-screen
check. Pass the root of the disc tree as the second argument to play
the roughly 28-second intro. The disc run used a budget of
`2500000000` instructions. Use a separate writable folder for the third
path. It receives the game's log and any other files the hosted
program writes to its C drive.

Use `--high-color` to report a 16-bit display to the game. Use
`--trace` to log Windows API calls, their first four stack
arguments, and their return addresses. `--frame` saves the last GDI
frame, including when the host stops at its instruction budget. The
headless host also stops after two seconds without guest instructions.
Compare the capture with the Windows 95 recording when checking the
title screen.

## A playthrough by hand

Record the English build on Windows 95 with its CD mounted. Record the
executable signature, display colour depth, CD drive letter and sound
configuration with the capture.

1. Launch from the installed copy. Capture the intro and menu and note
   the time to the menu. Record the loaded renderer DLL and which files
   the game opens from the install and disc.
2. Start Classic against one computer opponent. Record the selected
   opponent and capture a full match. Include roll, hold, reroll, score
   selection, the computer's turn, the final scores and the route back
   to the menu.
3. Change an option, exit and relaunch. Compare the INI and any score
   files before and after, and note which changes the game restores.
4. Repeat startup with the disc absent. Note any prompt, which screens
   remain reachable, and whether effects, music and movies behave
   differently. Record whether the reference disc exposes audio tracks.
5. With the disc mounted, start a solo Triple game. Fill all 39 cells,
   checking each multiplier, the section totals and the high-score
   screen. In a two-player game, undo a score at hand-off and verify
   that saving and reloading restores the chosen column and next player.
6. With the disc mounted, start a solo Painted game. Check the face
   numbers and colours against the provisional scores. Fill all 20
   cells and check the three sections and the high-score screen. In a
   two-player game, keep a coloured die through a reroll and check
   Undo and save restoration at the turn hand-off.
7. With the disc mounted, start Battle with two human players. Select
   a category early with the green dice and check the rule notice.
   Use the cup to pass the turn. Roll the red dice three times to
   check that the wall lowers and the red throw can change the green
   dice. Score with the red dice, then with the green dice. Verify the
   alternating lead and disabled Undo. Save between rounds, verify
   restoration after relaunch and fill both scorecards.
8. With the disc mounted, play a solo Pyramid match. Compare the four
   face values, the Pyramid combinations and the score for Full House.
   Fill all 11 cells and check the Pyramid high scores. In a two-player
   game, keep a die through a reroll and check Undo and save restoration.
9. Check audio during the intro, at the Classic table, and during the
   credits. Switch between effects only, Short Loop Music only, and
   both off through Game Settings. If ripped tracks are available,
   check that CD Music plays the track chosen by the retail executable.
10. Repeat startup and the first Classic roll at 640×480 in High Color.
    Compare the title, setup dialog, dice and provisional scorecard
    text with the 256-colour run. In player setup, check mouse selection,
    scrolling the dropdown, cancelling and typing a name.

## Last checked

| Date | Release and platform | What was checked |
|---|---|---|
| 2026-11-24 | English CD on Windows 95, QEMU, 640×480 at 256 colours | Original installation, intro and title, a full Classic match, high scores and credits |
| 2026-11-26 | Same installation and display mode | INI change and persistence, no-disc startup and a Classic roll |
| 2026-11-26 | English CD with the disc absent, through the Reluva launcher path | Recognised the disc root and game subfolder. Opened Classic setup by clicking the pedestal, selected Player One and Mr. Dumb, and started a Classic table. Raised the cup and checked that relaunched setup restored the player choices. |
| 2026-11-26 | English CD in Reluva, Classic solo and against Mr. Dumb | Completed both matches. Checked rolling, holding a die, rerolling, scoring all categories and advancing after the opponent's turn. The two-player match saved Mr. Dumb at 189 and Player One at 69. |
| 2026-11-26 | English CD in Reluva after relaunching | Reopened the saved Classic table through **File → High Scores**. Compared two captures to verify that the dice icon animated and the score text stayed visible. Closed the high scores and exited from the File menu. |
| 2026-11-26 | English CD in Reluva, Classic with two human players | Saved a match and loaded it after exiting and relaunching. The game restored Player One's 16 points and Player Two's turn. Cancelled a save replacement and checked the written file was unchanged. Undo changed a committed Chance score of 22 back to provisional and let Player One score a different category. Verified both responses to **File → Exit**. |
| 2026-11-26 | English CD in the Reluva diagnostic host | Retail renderer and Windows UI startup, title with all five modes and Quit, same final frame after a disc intro and a no-disc startup |
| 2026-11-27 | English CD on Windows 95 and in Reluva | Completed one solo Triple match in each. Windows 95 scored 294 and Reluva scored 189 with different rolls. Checked all three columns, the end-of-match boards and the Triple high scores. With the disc absent, Reluva offered Back and returned to the title. |
| 2026-11-27 | English CD in Reluva, Triple with two human players | Undid 54 in ×3 Chance and committed 36 in ×2 Chance. Saved, quit and relaunched. Loaded Player Two's turn, scored again and checked that Player One's 36 remained in ×2 Chance. |
| 2026-11-27 | English CD on Windows 95 and in Reluva | Completed all 20 rows of a solo Painted match in each. Checked colour rows, provisional combination scores, final totals and the Painted high-score screen. Windows 95 scored 46 and Reluva scored 77 with different rolls. In Reluva, the missing-disc prompt's Back option returned to the title. |
| 2026-11-27 | English CD in Reluva, Painted with two human players | Held a green five through a reroll. Undid 11 in yellow and committed 7 in green. Saved and relaunched, restored Player Two's turn, and played another turn to check Player One's green score. |
| 2026-11-27 | English CD on Windows 95 and in Reluva, Battle with two human players | Completed 13 rounds in each, checked the alternating lead, scoring order and high scores, and separately verified that the third red roll can change the green score. Windows 95 ended 31–35 and Reluva ended 78–23 with different rolls. Verified the hosted rule prompts and disabled Undo. With the disc absent, Back returned to the title. |
| 2026-11-27 | English CD in Reluva, Battle save and reload | Saved at the start of round two. Loaded after relaunch, verified scores of 21 and 28, and rolled the green dice as Player Two. |
| 2026-11-27 | English CD in Reluva, Battle against Mr. Dumb | Mr. Dumb rolled and scored with the red dice and opened the next round with the green dice. The game then handed the red dice to Player One. |
| 2026-11-27 | English CD on Windows 95 and in Reluva, solo Pyramid | Completed all 11 turns in each. Checked four-sided dice, the live Full House value of 25, final boards and high scores. Windows 95 scored 10 and Reluva scored 50 with different rolls. Without the disc, Back returned to the title in Reluva. |
| 2026-11-27 | English CD in Reluva, Pyramid follow-up checks | Committed 15 in Lesser Pyramid. In a two-player match, held a die through a reroll, undid 15 in Hand of Fate and committed 9 in Threes. Saved and loaded after relaunch, then scored as Player Two and verified the 9 in Player One's Threes row. |
| 2026-11-27 | English CD in Reluva, audio | Captured intro and credits PCM and compared it with the Smacker audio. Verified effects only, short loop only, silence during a roll with both settings off, and settings restoration on relaunch. The game played a generated 670 Hz `track03.wav` with CD Music selected. Classic opened with no SDL audio device. |
| 2026-11-27 | English CD on Windows 95, 640×480 High Color | Sampled `RWDX6D20.DLL`, compared the title and setup dialog, selected Mr. Dumb with the dropdown and rolled in Classic. |
| 2026-11-27 | English CD in Reluva, 256 colours and High Color | Checked the title backdrop, player dropdown, portraits and Classic scorecard. In 256 colours, scrolled to Ms. Smart, selected her with the mouse, cancelled a subsequent dropdown, then selected Mr. Dumb with the keyboard. Played and scored a Classic turn in both depths. Started a new game and checked that a typed name reached the game's INI. |
| 2026-11-27 | English CD in Reluva, High Color | Opened Triple, Painted, Battle and Pyramid and checked the first roll and the provisional scorecard in each. Battle used two players selected in setup. |
| 2026-11-27 | English CD in the Reluva launcher | Imported 238 files and started the automatically added library entry. Also imported the CD and a standalone folder with `reluva-tool import` and checked detection for both. |
| 2026-11-27 | English CD on Windows 95 and in Reluva | Opened Yahtzee Rules from Classic. In Reluva, followed the help index links to all six rules topics, scrolled in Classic rules, returned to the table, reopened Help with F1 and rolled after closing it. Decoded all 51 retail picture entries and checked the Classic scoring illustrations on screen. |
| 2026-11-28 | English CD in headless Reluva on Linux | All nine game-files checks matched their records. With the game folder and launcher entry unset, the regular suite passed and all game-files checks skipped. |
| 2026-11-28 | English CD in headless Reluva on Linux | Added complete matches and persisted high-score checks for all five modes, plus Classic effects, loop and mute checks and PCM playback from the intro and credits. The 16 game-files checks passed across retail runs. All 16 skipped when the CD and launcher entry were unset. |
| 2026-11-28 | English files in headless Reluva on Linux | Checked the retail Contents, Index and Find tabs, the title fallback with only the HLP, and all nine PNGs in the exported Classic page. The Classic persistence check edited a filename before saving and double-clicked the saved game after relaunch. |
| 2026-11-28 | English files in headless Reluva on Linux | Captured RenderWare startup, the first roll, and orderly shutdown in every mode. Captured a committed Classic score at both display depths. Verified both driver probes and the selected driver in each trace. |
| 2026-11-28 | Original English CUE/BIN in headless Reluva on Linux | Imported directly from the image and compared the PCM in six WAVs with the audio sectors. Verified track 02 selection at the title and track 03 playback in Classic. Repeated Classic playback with WAV and MP3 rips in `MUSIC` and verified byte-identical copies on import. |
| 2026-11-29 | English CD data in headless Reluva on Linux at 256 colours and High Color | Recorded RenderWare transfers through all 13 Classic turns, the high-score screen and orderly shutdown at both display depths. Verified the saved high scores and the active driver. |
| 2026-11-29 | Original English CUE/BIN in Windows 95 on DOSBox-X and in the Reluva launcher on Linux | Verified track 02 at the title and track 03 at the Classic table. Matched samples from both mixer recordings with PCM from the disc at consistent track offsets. |
| 2026-11-29 | English CD data in the Reluva launcher on Linux | Compared the player setup and scorecard with the Windows 95 captures. Checked that the setup instructions fit on one line, dropdown text clears the scrollbar, and a long player name stays within its field. |
| 2026-11-29 | English retail Help in Reluva on Linux | Decoded all 51 illustrations. Used the Contents keyboard controls and the Classic scrollbar, exported the whole page from a scrolled position, and verified all nine PNGs in the HTML. Checked path feedback and a failed export, and repeated navigation with only the HLP present. |
| 2026-11-29 | English CD data in the Linux launcher and headless host | Compared the setup controls and score digits with the Windows 95 captures. Saved and resumed a turn in each CD variant. Checked Mr. Dumb's full Classic turn and his first red roll in Battle. |
| 2026-11-29 | French and German CD imports in Reluva on Linux | Completed a Classic match and checked the written high score in each edition. Verified Save, Load, Undo, and both Exit responses. Scored and handed off in each CD mode, checked the localized Battle rule notice, and returned to the title from each mode with the disc absent. |
| 2026-11-29 | French and German retail Help in Reluva on Linux | Checked the rendered accents in headings and body text, matched uppercase accented Index and Find queries, verified the UTF-8 exports, and rolled again after closing Help. |
| 2026-11-29 | Multilingual CUE/BIN in Reluva on Linux | Cancelled the GTK folder picker, reopened it, and imported French and German from a folder path with spaces. Selecting a French-only folder hid the language list. Both saved targets rolled in Classic and played audio that matched track 03. The automated check covered all three editions and verified all six extracted tracks. |
| 2026-11-29 | French and German CUE/BIN imports in Reluva on Linux | Completed 39 Triple turns, 20 Painted turns, 13 Battle rounds with two human players, and 11 Pyramid turns in each edition. Checked the localized Battle hand-offs and compared the final high-score screens with the saved player names and scores. |
| 2026-11-29 | Original InstallShield setup archives in Reluva on Linux | Imported all three editions from the archives alone, checked each file and played Classic. Imported French again with the three loose CD files beside `SETUP`, compared those copies byte for byte, and scored the first turn in all four CD modes. |
| 2026-11-30 | French and German Help controls in Reluva on Linux | Checked translated controls, search prompts and empty results. Verified the UTF-8 export, the translated confirmation and the error shown when the destination was blocked. Closed Help and rolled again. |
| 2026-11-30 | Linux release build with the original disc and setup archives | Ran the retail suite with all media enabled. Rechecked all three edition imports and all five modes. Retested folder picker cancellation and the French and German launcher entries. Both rolled in Classic and played audio that matched the extracted track 03 byte for byte. |
| 2026-12-29 | English CD data in headless Reluva on Linux, T41 | `translation-check` with made-up packs exported by the current build: of T38's 10 dialog labels too long, 4 left with the Latin and Central European packs, 1 with the Cyrillic and none with the Greek. `yahtzee retail-check … translation` with the Cyrillic, Greek and Central European packs: in Game Settings, the Greek radio button *Short Loop Music* whole, the Cyrillic and Central European ones cut at their group box, as the check says. The About box wasn't shown in a run ([translation.md](../../common/translation.md#t41-fonts-without-room-2026-12-29)) |
| 2026-12-31 | English CD data in headless Reluva on Linux, T55 | `battle-computer` 20 runs of 20 through ctest, and 12 of 12 run alone, 7 of those through the human's lost click: the check knows the human's "Player One must now choose a scoring option (using green dice)" by its words, answers it with Chance, and takes Mr. Dumb's hand-back after he scores his red dice; every Yahtzee game step passed as recorded |

The QEMU VM used a Pentium, Cirrus VGA, Sound Blaster 16 and a reconstructed
data CD mounted as `D:\`. The recording and trace sources are described
in [Classic play](systems/classic.md), [Triple play](systems/triple.md),
[Painted play](systems/painted.md), [Battle play](systems/battle.md),
[Pyramid play](systems/pyramid.md) and
[Startup, media and settings](systems/startup.md).
