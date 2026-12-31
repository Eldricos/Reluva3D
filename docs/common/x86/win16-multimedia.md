# Sound for 16-bit programs

## What it is

Windows 3.1's multimedia functions, `MMSYSTEM`, for a program on
[Windows for 16-bit programs](win16.md): `x86::Win16Multimedia`
(`src/emulation/x86/win16_multimedia.h`), which plays through Reluva's
mixer. [The host](win16-host.md) makes one, before the program is loaded, for
an engine that gives it a mixer; without it `LoadLibrary` finds no such
library.

## What Reluva supports

- **Wave output:** the `waveOut` functions, on one device, for PCM of 8 or
  16 bits: buffers one after another, loops, pausing, the position, and the
  volume. The program is told through a window, its message queue or a
  function.
- **MCI:** [the same devices and commands](mci.md) as for 32-bit programs,
  by `mciSendCommand` and `mciSendString`, but only `waveaudio` and
  `sequencer`: sounds, and MIDI music on the synthesizer the engine gives,
  else the [FM one](../audio/fm.md).
- **`sndPlaySound`:** a WAV file, one in the program's memory, or an event's
  from `WIN.INI`'s `[sounds]`. Without `SND_ASYNC` it returns at the sound's
  end.
- **The rest:** `timeGetTime`, `mmsystemGetVersion`, how many devices
  there are of each kind, and what the MIDI one can do
  (`midiOutGetDevCaps`).
- **Not supported:** MIDI messages a program sends one by one, though it's
  told there's a MIDI device; timers (`timeSetEvent`); movies and CDs;
  recording, joysticks and `mmio`. `GetProcAddress` doesn't find these.
- **Importing by number:** six functions, those that SimFarm imports so:
  `sndPlaySound` is 2, `midiOutGetNumDevs` 201, `midiOutGetDevCaps` 202,
  `waveOutGetNumDevs` 401, `mciSendCommand` 701 and `mciGetErrorString` 706.
  The others are known by name alone, as `GetProcAddress` asks for them, and
  a program that imports them by ordinal ends with a message that names the
  number: no source that may be used lists them.

Differences from Windows:

- What has been played is told only when the program asks for a message or
  the time, not between any two instructions. A program that waits for a
  buffer's `WHDR_DONE` and does neither waits for ever.
- The volume is one for every wave device.

`SOUND`, which plays notes on the PC's speaker, says that there's no
speaker (`src/emulation/x86/win16.cpp`).

## How it works

What's the same for 32- and 16-bit programs is written once: MCI's core
over an `mci::Host` (`src/emulation/x86/mci_device.h`), and a wave device's
buffers in `x86::WavePlayback` (`src/emulation/x86/wave_playback.h`). Both
take a far pointer where a 32-bit program has a linear address, and the
parameter structures have the same layout in both.

`Win16User::watch` is called as the program asks for a message, and posts
what has ended. While something plays, a program that waits is woken every
10 milliseconds for that.

Some programs look for `C:\WINDOWS\SYSTEM\MMSYSTEM.DLL` before they load it.
DOS's function for a file's attributes says it's there, as for any library
of Windows' whose functions are given in C++.

## Sources and checks

- **Where the facts come from:** Microsoft's multimedia documentation;
  arguments, structures and numbers are those of Open Watcom 1.9's
  `mmsystem.h`.
- The six numbers are *(inferred)* from SimFarm's own calls: how many
  arguments each has and of what sizes, what they hold, such as the path of
  a sound with `SND_ASYNC` or an MCI command with its structure, and what's
  done with the answer.
- `common.unit.win16_multimedia` calls the functions as a program does, and
  checks what's heard, sample by sample for waves, and what a window, the
  queue and a function are told.
- **Checked by hand** with SimAnt for Windows (1.34, 1992): its music starts
  and stops with its menu, and the two effects tried, which the game
  unpacks to 8-bit sound at 4096 Hz itself, are what its files hold. How the music sounds hasn't
  been compared with a sound card of the time.
- **Checked by hand** with SimFarm for Windows (Maxis, 1.0c): that its music
  and sounds play. They haven't been compared with anything.
- **Confidence:** published, unless marked.

## Used by

- **`simant`**: SimAnt's music and sound effects
  ([running.md](../../engines/simant/systems/running.md#sound)).
- **`simfarm`**: SimFarm's music and sound effects
  ([running.md](../../engines/simfarm/systems/running.md#sound)).
