# Drafting a Windows game's record

## What it is

`reluva-tool windows draft` takes a Windows game Reluva doesn't list and
makes a developer's start on adding it to the `windows` engine: what its
programs are, which one is likely the game, what the
[windows-needs scan](../../common/x86/windows-needs.md) says of it, the
files that would tell its release, what a short run showed, and the
[record](records.md)'s parts to finish. It is to the `windows` engine
what [`dos draft`](../dos/drafting.md) is to the `dos` engine.

It's a developer's tool only. Players see listed games, each detected,
documented and tested as the
[launcher checklist](../../launcher-integration.md#checklist) asks; a
program Reluva doesn't list isn't offered to run, as the plan's
[Decisions](../../expansion-plan.md#decisions) have it.

## Using it

```bash
reluva-tool windows draft <game folder> <out folder> [--program <path>] [--seconds <n>]
```

The game folder is an install, as the game's installer leaves it. The
out folder gets:

| File | What's in it |
|---|---|
| `DRAFT.md` | The programs and whether each is hosted, the scan's findings, the disc images, the run, and what's left to do |
| `record.cpp` | A `GameRecord` function, as `records.cpp` has them, with the drafted signatures, program, parts and processor |
| `<id>.ini` | The game's details, every fact still to find and source |
| `screen.png` | The last frame the run showed, if it showed one |
| `writes/` | What the game wrote as it ran; the game's folder is never written |

- **The programs**: each .EXE file, scanned. One Reluva doesn't host (a
  DOS, 16-bit Windows, 64-bit or .NET program) is listed with the scan's
  reason.
- **The game's program**: `--program`, or the hosted one that isn't
  named as an installer, an uninstaller, DirectX's setup or an autorun
  is; then one with nothing missing before one with gaps; then at the
  top before in a folder; then the largest. The id and title come from
  its name, to be put right.
- **What it needs**: the scan's verdict, the game's DLLs it loads, the
  parts a host turns on (drafted as the record's `parts`; a part the scan
  names that no `Part` turns on is noted in a comment), its renderers,
  and every import that's missing or a stub.
- **The processor**: the most a processor must have of the instruction
  sets its code reaches from where it's entered, as the scan finds them:
  `pentium-mmx` for MMX, `k6-2` for 3DNow!, `athlon` for its additions,
  `pentium-iii` for SSE, `pentium-4` for SSE2, `pentium-4-prescott` for
  SSE3; none for less. Instructions found only by sweeping the code are
  left out, as a program takes those paths after checking CPUID.
- **The signatures**: the program's, and the install's three largest
  other files, the game's DLLs among them, by detection's MD5 of their
  first 5000 bytes and their size. The other programs are listed, not
  signed.
- **The run** (`--seconds`, 10 by default; 0 for none): the program
  hosted as the engine runs a record's, with the drafted parts and
  processor, drive C: the folder and drive D: the first disc image if
  there is one, for that much real time; how it ended, the frames it
  showed, and what it wrote to the debugger's output, its message boxes
  and their answers among it.

Not supported:

- **Parts the scan can't see:** `kPalettized` (the 8-bit modes first),
  `kLocalNetwork` and `kFineCounter` aren't a question of imports, so
  they're never drafted. Flight Unlimited's demo, drafted, shows its
  8-bit pictures in the wrong colours without the first: the run's
  picture is where such a part shows.
- **The release of Windows**, the memory and the room for natives: left
  at Reluva's usual, for a developer to try.
- **Choosing among releases**: a draft is one release; a second is
  drafted from its own folder and the two put together by hand.
- **The same draft every run:** the programs, the scan and the
  signatures are; the run is timed by the clock, so its frames differ.

## Sources and checks

- **Where the facts come from:** Reluva's own: the record's form is the
  `windows` engine's (`records.cpp`), detection's hash is
  `kDetectionHashBytes`'s, the parts are the scan's, and the names taken
  not to be the game's are common ones of the time's installers.
- **Confidence:** the choice of program, the drafted title and the
  processor are *(guessed)*, for a developer to check; the rest is what
  the files, the scan and the run show.

`windows.unit.draft` checks it on a game made in the test: the game's
program chosen over a larger setup program, a DOS program listed as not
hosted, the signatures in order, the parts as the scan names them, a
Pentium III for the SSE its code reaches, a program named for it and one
named that isn't there, a short run to its end, the three files'
contents, and a folder with no program Reluva hosts. Drafting Flight
Unlimited's demo gives its record's program, its first signature, and
three of its four parts, the fourth being `kPalettized`.

## Used by

- Developers adding a game to the [`windows` engine](README.md), before
  its record and its pages.
