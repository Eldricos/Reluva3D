# Comparing an observed Classic board

`classic-board-compare` renders an externally supplied board into an 800x600
native artwork frame in memory, then compares it with a supplied reference image.
It removes the need to reproduce the VM's shuffle with a native random seed.
The tool reads files and prints metadata/metrics; it writes no images, saves,
dictionaries, profiles or game files and starts no window or audio device.

## Board description

Save the observed top faces outside every Git worktree. Use four rows of four
faces for Original or five rows of five faces for Master. Separate cubes with
whitespace; write Qu as one token. Upper/lowercase, UTF-8 BOM, CRLF, blank lines
and whole-line comments beginning with # are accepted.

This example is independently invented, not a retail board or VM result:

```text
# Invented Original board
A B C D
E F G H
I J K L
M N O Qu
```

The file contains only the board. Unlike `classic-replay`, it has no timed word
submissions. Extra rows/tokens, inline comments, non-English bytes and multiletter
faces other than Qu fail. Files are bounded to 64 KiB and lines to 256 bytes.
Errors identify a line or input category without echoing observed faces.

The text supplies only upward letters. The renderer uses its existing manual-board
pose and leaves unobserved side lettering unspecified. It does not infer original
die identity, physical side letters, source-face orientation or random quarter
turns. Use Auto Orient On in the VM and compare upward-face regions. Unobserved
physical poses/sides limit conclusions about body/side differences.

## Command

Specify the variant and all three graphics settings explicitly:

```text
reluva-tool boggle classic-board-compare <game folder> <board file> <reference image> <original|master> <rounded|angular> <high|low> <on|off>
```

The final four arguments mean variant, cube style, rendering quality and lighting.
In the original Graphics page, Cube Quality High corresponds to rounded and Low
to angular. The native Automatic style is deliberately unavailable in this
research command so reports identify the mesh actually selected.

For example, substitute actual paths on Windows:

```powershell
& 'C:\ReluvaBuild\Release\reluva-tool.exe' boggle classic-board-compare 'C:\Games\Boggle' 'C:\BoggleResearch\board.txt' 'C:\BoggleResearch\vm.png' original rounded high on
```

The full-image form scales the supplied image to the native artwork canvas with
the [existing pixel-centre nearest-neighbour convention](scaled-frame-comparison.md).
For actual comparisons, append independently measured reference and native crops:

```text
... original rounded high on rx ry rw rh nx ny nw nh
```

The first rectangle is in reference-image pixels; the second is in the native
800x600 artwork canvas. Coordinates start at the top-left corner, and right/bottom
are exclusive. Exclude window borders, letterboxes and unrelated overlays.
Reference images remain bounded to 32 MiB encoded and 4096x4096 decoded, and must
have valid comparison rectangles. The tool reports both rectangles and graphics
choices before RGB pixel counts, changed pixels, maximum delta, mean absolute
channel error and RMS error. Alpha is ignored. No images or observed word lists
are printed or exported.

Exit 0 means measurement completed, including when differences are nonzero;
there is no automatic matching threshold. Exit 2 means invalid command, board
or numeric syntax; exit 1 means a resource, image, render or rectangle failed.

## Rendered state and limits

The native reference is the existing Classic artwork layer at round start:
settled, unselected, upright top faces; zero score; three minutes remaining;
empty word list; default PLAYER 1 caption. The command reuses the existing
artwork, cube renderer, camera, timer and atlas readers. It requires complete
installed artwork, the explicitly selected valid mesh, both 512x512 letter
atlases and the English dictionary used by the round's existing start validation.
Missing or malformed resources fail instead of using prototype/automatic fallback.

This is an artwork-layer comparison, not a complete interactive game capture.
The game loop's buttons, dialogs, live score/roster overlays, cursor and submitted
words are outside this reference. Choose regions matching the supplied state;
upward-face crops isolate known observations. The renderer does not submit words,
shuffle dice, read user dictionaries/high scores or update any persistent state.
Existing gameplay, artwork records, import lists and defaults are unchanged.

Generated native baselines validate command wiring and reproducibility; they
are not original VM screenshots. Original lighting/filtering, exact Windows
fonts, physical die poses, OS-pointer ownership and device latency still require
appropriate observations. A low transformed error does not establish full
original-driver pixel parity.

## Authored validation

Four new cases exercise both board sizes, BOM/CRLF/comments/case, Qu normalization,
strict row/face limits, malformed and oversized input, non-echoing diagnostics,
and clearing stale boards/frames on failure. Rendering covers all 16 combinations
of board size, style, quality and lighting. Frames are deterministic, match the
independently invoked existing artwork/round pipeline, preserve the input board,
and respond to a changed observed face. Unsupported options, generated physical
dice, missing meshes/atlases/dictionaries and bad atlas dimensions fail explicitly.
All committed geometry, text and images used by tests are independently invented.

An external command audit checks 51 cases, including all 16 graphics combinations
against independently rendered supplied-data native baselines. Explicit crops
match, and scaled-reference metrics agree with `frame-compare`. Parser/resource
failures retain their documented exit classes. Original reference images, board
observations, generated baselines, scripts and raw reports remain outside Git.

The production build emits no compiler warnings. All 73 applicable CTest checks
pass, including all 50 Boggle checks against the complete installation; ten
unrelated optional id Tech 3 data checks skip. The four focused reference-frame
cases and all 51 command cases pass ASan/UBSan, with leak detection disabled
for the execution tracer. Existing artwork and other game-data records are
unchanged. All 737 original installation files retain their manifest sizes and
SHA-256 values, and no files were added to the supplied installation. Windows
command validation of this new observed-board workflow remains pending; no
re-import is needed.
