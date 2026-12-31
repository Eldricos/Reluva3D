# Quake II Test: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code,
  nor from any of Quake's engine source, which isn't used.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The test's files**, as its archive has them: `q2test.exe`,
  `ref_soft.dll`, `gamex86.dll`, `baseq2/pak0.pak`, `readme.txt` and
  `legal.txt`. The record's signatures come from `reluva --hash`.
- **Its program**, scanned with `reluva-tool windows-needs`: two
  console calls missing (`ReadConsoleInputA`,
  `GetNumberOfConsoleInputEvents`), which the windowed game doesn't
  call.
- **Its code**, disassembled with `reluva-tool pe-disasm` where a run
  stopped, and the stack read at the stop.
- **The test run in Reluva**, with `reluva-tool windows run`, its
  pictures saved as it went, and its own console log.

## Methods

Each run ended at a stop or a picture that didn't change. The stops, in
order:

- **A fault as it started.** Memory at 0x14 read from `0x42701f`. The
  program calls `WSAStartup` (`0x4195d4`); Reluva's Winsock without a
  network answered `WSASYSNOTREADY`, and the program's fatal error
  (`0x40e5c8`, "Winsock initialization failed") shuts it down. Its
  shutdown calls into its player (`0x427003`), whose setting
  (`0x46bf04`) its player's set-up (`0x4271f3`, called from `0x410146`)
  hadn't made yet. With the machine's own network it starts, connects
  to its own server, and plays.
- **"Loading plaque timed out."** The map didn't load: the plaque's
  time (`0xa262a8`) passed 30 seconds (`0x43c3e0`, checked at
  `0x41e755`). Its loop (`0x42a6e7`) takes each frame's time from the
  performance counter (`0x41b3e3`, `QueryPerformanceCounter` over
  `QueryPerformanceFrequency`). Counted in whole milliseconds, most of
  its frames took none. With the counter moving every microsecond the
  map loads and the demo plays *(seen, not traced)*: why frames of no
  time hold the load back wasn't followed further.
- **Memory at 0 read in `ref_soft.dll`** (its `0x1001c460`, the C
  library's formatter, with a format of 0). The renderer reserves 2 MB
  with `VirtualAlloc` for each model (`0x10002cb0`); when that fails it
  calls its error printer with 0 where the text should be
  (`0x10002ceb`). At 128 MB a map's models ran out; at 256 MB they
  don't.
- **"SV_SendClientMessages: msglen > MAX_MSGLEN"** after the recorded
  demo. Its reader (`0x428099`) reads each message's length
  (`0x4280f3`) and stops at the file's end. The demo ends with no
  marker, and in the pak it's followed by `sound/berserk/attack.wav`,
  whose first four bytes, `RIFF`, read as 1,179,011,410, past the most
  (`0x578`). The error is a drop (code 1), back to the console. The
  readme gives it as a known bug.

## The tools

| Command | What it does |
|---|---|
| `reluva-tool windows run` | Plays a record's game, or any program, without a window, with keys at set times, pictures saved, and `-trace` ([the engine's tools](../../README.md#tools)) |
| `reluva-tool windows-needs` | What a program needs of Windows, by its imports and instruction sets |
| `reluva-tool pe-disasm` | A program's or a library's instructions at an address |
| `reluva --hash` | A file's signature for a record |

## Working files not included

The console logs, the disassembly and the pictures saved from runs,
which hold the test's text and its pictures, stay out of the
repository.
