# Boggle (1997)

The `boggle` engine recognizes the supplied multilingual Windows file set
and offers early local **Classic Original and Master** in U.S. English.
Original uses 4x4 dice with a three-letter minimum; Master uses 5x5 with a
four-letter minimum. Both have dictionary validation, scoring and results.
[Traditional Play](traditional.md) and [Chess Timer](chess.md) support one to four
local humans and computers on the same board, with shared-word cancellation and per-player results.
Classic installed scenes, word panels, animated hourglasses, lid/roll animation, sound effects and WAV background music are available. Other modes,
the full original frontend and networking are unfinished. Classic AI selection,
nominal cadence and retirement now follow the [completed AI behavior milestone](ai-milestone.md),
with native randomness/geometry and documented presentation differences.
See [scope and rule evidence](classic.md) and the
[original/native comparison procedure](comparison.md).

The default game-selection screen opens Classic with Enter. Choose Original
or Master and a duration, advance to Players, then Play / Enter to start.
With installed artwork enabled, Original/Master buttons follow the supplied
[version dialog layout](frontend.md#installed-version-selection); duration
controls remain below them. When present, `Bitmaps/GS1CS.bmp` supplies the
[version panel background](frontend.md#installed-version-selection-background).
Change Name / N on Players edits the human name, remembered for this game.
Dictionary / D on Players opens the [personal dictionary editor](dictionary-editor.md).
Words / W cycles end-of-round review, immediate review, automatic addition and
rejection for unknown words; the launcher also exposes this setting.
Click the player-name dropdown or press P to recall a previous human name.
Local Players / M assigns up to four humans or computer opponents;
press C on Players to choose Traditional or Chess Timer. With a human and
computer assigned, B / Computer Background Play runs computers alongside the
humans, showing current scores while keeping computer words hidden; see [background controls and timing limits](background.md). See
[Traditional controls](traditional.md) and [Chess Timer clocks/turns](chess.md).
Mr. Boggle uses the full English board vocabulary, tries longest words first and
ends its visible turn when exhausted; the first three levels use
the auxiliary AI dictionary with the verified Classic search boundary. See
[computer setup, native selection/pacing and verified vocabulary](computers.md) and
[player naming and persistence](players.md). For visible computer turns,
V / Computer Cursor on Players enables an animated cube trace; see
[cursor controls and native presentation limits](cursor.md). Human play also
uses the [installed raised/pressed hand](human-cursor.md) with installed artwork enabled.
The [completed Classic AI behavior milestone](ai-milestone.md) covers difficulty
gates, suffix/ending/prefix recognition, stable Mr. Boggle ties, measured movement
and hold schedules, and retirement. Exact seeded-round/idle-pointer presentation
matching remains outside that claim.
Escape returns to selection from version/setup or Players; it does nothing
on selection or in-game. Use Menu / F3 in-game or Launcher / L on selection. See
[frontend scope and controls](frontend.md). Disable **Game selection menu** in
launcher options to use the previous direct Ready screen.

Click **Pause** during a round and **Resume** to continue. Installed artwork now
closes the lid while manually paused and reopens it on Resume. Switching away
covers the whole screen and suspends music; manual pause keeps music playing. See [pause presentation and scope](pause-presentation.md).

During play, type a word and press Enter to submit. Alternatively,
click or drag through touching cubes, then press Enter or click the word list. Backspace undoes input;
right click clears it. F1 ends a round, Enter replays the same board, F2 creates
a new board between rounds. After dictionary review, click a counted word or
use Up/Down to inspect its numbered cube path and points. Right-click restores
the final summary. All Words / A reveals available and missed words with
potential points, while retaining the final score. See [completed-round review](results.md)
and [all-word discovery](all-words.md). High Scores / H opens the shared Classic
[high-score table](highscores.md) after results are finalized. Its rows and Close
button now follow the installed dialog layout when available. With the menu disabled, Escape returns directly
to the launcher. Normal launches and New Board now use fresh native seeds;
Replay keeps the current board. The shuffle differs from the original game.
See [board variety and reproducible checks](randomization.md).

**Cube style** in game options selects Automatic (default), Rounded or Angular.
Automatic keeps the previous available-style preference. See [cube styles](cube-style.md).

**Auto-orient cubes** keeps letters upright by default. Disable it in the
launcher's game options for individual quarter-turn orientations, including Qu.
Replay retains orientations; New Board changes them. Complete mesh mode now
rotates the whole cube and uses the [six supplied die faces](die-orientation.md).
See [orientation settings](options.md#cube-orientation).

Classic's round animation and WAV effects are enabled by default. The timer
starts after opening finishes. Round end shows results/review directly, without
a lid animation.
The launcher can disable **Classic round animations** or **Classic sound
effects** independently. **Intro and menu animations** plays the publisher/game intros with
their soundtracks and available animated mode buttons; Escape skips the intro.
See [movie playback and scope](movies.md). **Classic music** offers no music (default), a selected
installed track, or a random track chosen per launch. See [music](music.md) and [presentation behavior and evidence](presentation.md).

In the launcher's game options, choose Original or Master and a round duration:
1–5 minutes in 30-second steps, or Not Timed. Three minutes is the default.
End an untimed round with F1 or End Round. See
[settings and reference evidence](options.md).

Unknown words with a valid path stay in red and carry provisional points. At
round end, review them with Yes / No / Yes to all / No to all (buttons or keys
1 / 2 / 3 / 4). Approved words persist in the launcher's per-game save folder.
With installed artwork enabled, the review panel now uses the installed
[dialog control placement](dialogs.md); its four choices retain the printed
native keyboard shortcuts. The minimum-length notice also uses its installed
message area and OK placement, with the existing clock/input guards.
Use the word-panel arrows, Page Up / Page Down, or the wheel over the panel
to browse a long word list. See [history controls](history.md). See the
[user-dictionary behavior and evidence](user-dictionary.md).

## Detection

Game ID: `boggle1997`. Add the installed folder containing `Boggle.exe`, or
its equivalent expanded `Boggle/` directory on the supplied CD. The CD root
and compressed-only installers are not recognized as runnable directories.
**Import Game** accepts the install, the expanded CD folder, or the CD root
containing it, and copies the English Classic set (63 files with Classic/menu artwork, clips, fonts, computer vocabulary and definitions) into your external
library. See [import scope and validation](import.md).

Detection requires measured prefix-MD5/size signatures for `Boggle.exe`,
`Language/English.dll` and `Dicts/English.dic`, plus representative resources
from the other folders. Paths are case-insensitive. It does not require the
bundled Windows/MFC/INSO libraries or run any original code. Fingerprints
identify this file set; they do not establish a pressing/patch label, prove
all files are intact, or imply English-only support.

Provenance and full SHA-256 manifests are in the
[inspection report](../../plans/boggle-1997/inspection.md). Both supplied
expanded copies match the detection table. All game files must remain
outside the repository and other Git worktrees.

## Readers and tools

`Resources` (`src/engines/boggle/resources.h`) provides case-insensitive
access to palettes, dice sets, meshes, PE language resources/UTF-8 strings,
images, sounds and binary word dictionaries. `resource-check` visits every supported file in the known
resource directories and produces a checksum of decoded values, with fixed
byte order and stable path sorting. It does not write assets or print retail
text, face lists or geometry.

```sh
reluva-tool boggle resource-check /external/Boggle
```

For the supplied install and expanded CD, both runs report:

```
images 600, sounds 35, palettes 14, dice sets 12, meshes 4, languages 5
vertices 712, faces 222, dice 246, strings 1976
decoded resources: 38b73816bcda5859e6a414202dddc001
```

`reluva-tool help boggle` lists all commands. `files` lists source filenames
and sizes for local research; keep any redirected output outside Git.

Supported formats:

- [JASC palettes and dice-set text](formats/text-resources.md).
- [The observed DirectX text mesh subset](formats/mesh.md).
- [Shared PE resource and string-table reader](../../common/pe-resources.md).
- [Binary word dictionaries](formats/dictionary.md).
- [Single-stream 8/16-bit AVI / Microsoft Video 1](../../common/avi-video1.md)
  for the Classic lid and hourglass clips.
- [AVI / Cinepak with optional PCM soundtrack](../../common/avi-cinepak.md)
  for the intro and mode buttons.
- [Printable ASCII TrueType outlines](../../common/font-truetype.md), used for
  the [Classic handwriting font](fonts.md).
- BMP and PCM WAV through the existing shared readers.

The English INSO `.DAT` entry/index and rich definition text are decoded; see
[word definitions](definitions.md). Broader language gameplay remains separate.
Dedicated dialog and presentation checks cover supported resources, while the
resource checker does not validate every asset the original program may request. Some bitmap paths
in the EXE are absent from the supplied copies; see the
[remaining research questions](../../plans/boggle-1997/unconfirmed.md).

See [Classic artwork and layout](layout.md) for scope, resource selection and fallback.

## Tests

`competition-check <folder>` verifies final shared-word scoring for one-, two-
and four-player reference cases on both Classic boards. This exercises the
[multiplayer scoring model](competition.md) used by live Traditional human
turns and computer opponents.

`background-check <folder>` verifies 256 hidden schedules with coarse/fine
service intervals, timed deadlines and canonical word validation. It reports
metadata only; see [background validation](background.md).

`computer-check <folder>` validates 64 native computer plans and all their
submissions against the supplied vocabulary, both boards and all four levels.
It reports counts/checksums only; see [computer scope and evidence](computers.md).

`all-words-check <folder>` verifies complete vocabulary on both initial boards
against independent dictionary lookups, reporting only counts/checksums.

`font-check <folder>` validates the optional handwriting font and reports
ASCII coverage/advance checksums without exporting glyphs.

`artwork-check <folder>` validates both optional Classic artwork bundles and
reports checksums of native rendered states without exporting images.

`movie-check <folder>` decodes available intro/menu clips and their PCM,
reporting only counts and checksums.

`frontend-check <folder>` validates the optional game-selection background and
reports a decoded checksum.

`import-check <source folder>` validates and fingerprints the Classic import
plan without copying files.

`music-check <folder>` validates all fifteen installed WAV loop tracks and
reports counts/checksums without exporting samples.

`presentation-check` decodes both Classic lid clips and eight sound cues,
reporting only counts and checksums.

`dictionary-check` decodes all eight binary dictionaries and reports only
counts and checksums. `dictionary-query` checks an ASCII English word.
`classic-check <folder> [original|master]` validates every dictionary word
against the deterministic initial board, checks submissions, duplicates, scoring and expiration, and
reports only counts and a checksum. `classic-replay` uses an externally
recorded board and timed submissions to help compare VM observations; its
numbered output omits faces and words. No tool exports word lists.

`reluva-tests boggle` runs synthetic detection/resource/dictionary/round tests and the
`boggle.engine` record. `common.unit.pe_resources` tests the shared binary
reader. All fixtures are assembled from original code; no retail bytes or
face/word lists are embedded. Tests cover UTF-16 surrogate pairs, language
selection, invalid offsets/counts, truncation, topology, finite numbers,
partial-result clearing and case-insensitive file access. Scripted engine tests
exercise keyboard and mouse input, timeout, results, replay and text-input
cleanup using synthetic assets; rendered states have checksum records. A decoded palette
change must change the resource checksum even when counts remain the same.

Optional local game-data tests check positive detection and the complete
supported resource survey, dictionary decoding, deterministic Original/Master rounds,
and a complete external import/copy check. Without a game path they skip. When running them,
explicitly select an analysis output directory outside all Git worktrees:

```sh
RELUVA_BOGGLE1997=/external/Boggle \
RELUVA_BOGGLE_ANALYSIS=/external/analysis/boggle \
ctest --test-dir build -L boggle --output-on-failure
```

The committed game-data records contain only checksums and counts. Raw output
is redirected outside the build tree. A relative analysis path or a path
inside a Git worktree is rejected. Record updates use the shared
`RELUVA_GAMEDATA_UPDATE=1` workflow, followed by diff review. See
[DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).

The [complete cube geometry preparation](cube-geometry.md) adds optional script
imports and `cube-check` for the next rendering stage. The subsequent [complete cube renderer](cube-renderer.md) now draws body and
lettering together with native Gouraud shading. Generated dice retain their [six faces and settled poses](die-orientation.md),
with the measured [rounded-face texture corrections](cube-textures.md). Exact
original lighting, seeded shuffle and whole-screen parity remain comparison work.
The [graphics controls](graphics-options.md) now provide Lighting On/Off and
Rendering Quality High/Low, preserving the preceding High/default-lit frames.
The native Players screen also offers **Graphics (G)** with these settings and
Cube Quality Low/High (Angular/Rounded); Done applies for the session and Cancel
discards changes. Launcher game options retain persistent defaults.

The [Classic completion tracker](../../plans/boggle-1997/classic-completion.md)
distinguishes implemented features from remaining original-reference work.
[Frame comparisons](presentation-comparison.md) now have a metadata-only tool;
nine supplied clips match FFmpeg decoding exactly. During play, double-click
a recorded word with the input empty; after a round, **D** opens the selected
[word definition](definitions.md). The viewer provides Unicode pronunciation,
rich formatting, scrolling, literal/root references and return history while
holding gameplay time. Authored forms and ordering are verified against all
successful multi-article ASCII queries. Players’ personal dictionary includes
transactional Add, Remove and confirmed Clear. All four unknown-word policies
use corroborated original defaults/labels; immediate refusal permits retry
and keeps the Chess turn. Item 2 is complete for the supported English scope.


The [cube representation/normal audit](cube-visual-scope.md) supports the normal
full-mesh view and corrects rounded-cube lighting by normalizing private lighting
normals. Angular/unlit rendering and picking are unchanged; exact original
driver lighting remains comparison work. No new files or re-import are needed.


[Native material highlights](specular-lighting.md) now use the cube meshes'
specular RGB/shininess with Lighting On. The independently authored highlight
model respects High/Low quality and preserves unlit output; exact original
specular-model and driver matching remain comparison work.


[Consistent shared-edge coverage](raster-edge-coverage.md) now applies the
native top-left fill convention to complete cube drawing and picking. This
removes adjacent-triangle order dependence at shared seams while preserving
non-edge pixels, geometry and cube centres. No re-import is needed.

[Fractional atlas coordinates](fractional-uv-precision.md) now retain Q16
precision through interpolation until texel sampling. Analytical A/Qu centre
checks cover both variants, styles and quality levels. Coverage, lighting and
picking are unchanged; no re-import is needed.

[Exact atlas placement](atlas-addressing.md) now uses the original normalized
sixths and five-column letter/Qu layout. The native renderer retains fractional
coordinates without shrinking each tile. Both variants/styles/qualities and
outer-atlas endpoint sampling have authored checks. No re-import is needed.

[Scaled capture comparisons](scaled-frame-comparison.md) let `frame-compare`
compare 640x480 VM and 800x600 native captures with explicit nearest-neighbour
scaling and separate crop rectangles. Strict comparisons keep their existing
syntax. This is a research tool; game rendering and imports are unchanged.

[Observed-board comparisons](observed-board-comparison.md) now render an external
4x4/5x5 letter layout in memory and compare it with a VM capture. Variant, mesh,
quality and lighting are explicit; original shuffle reproduction is unnecessary.
The command exports no images and leaves unobserved side letters unspecified.
