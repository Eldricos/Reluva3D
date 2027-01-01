# The hosted program's runner

## What it is

`src/emulation/x86/hosted_program.h`, `hosted_program.cpp`:
`x86::HostedProgram` runs a hosted Windows program on a thread of its own,
as a game's main loop never hands back control, and is what the engine's
thread talks to. The engine gives it a body that makes the program, hosts
it and runs it. It then passes the player's input on, keeps the frames the
program shows and what it writes, pauses it and stops it. Each hosting
engine wrote this for itself before. LEGO Island's, LEGO Alpha Team's and
Sith's players are now made on it, each keeping its own setup, sound and
calls.

## What Reluva supports

- **The program's thread:** `start(body)` runs the body, which makes the
  program's process, calls `host()` and runs the program, returning why
  it stopped. `host()` returns a `Hosting`, which is destroyed before the
  process. While it lives, that process is the one given input, paused
  and stopped. As it ends it notes whether the program exited
  (`ExitProcess`). One made while another lives, for a program the first
  started and waits for, gives the first back as it ends, and stops it
  too if the player stopped the program meanwhile. The program *ended* if the body succeeded or it
  exited. Otherwise it failed, and its error is kept, unless the player
  stopped it.
- **Input**, queued from the engine's thread (`input`), is taken on the
  program's thread at each frame, whenever the program finds no message,
  and before it's suspended:
  - the pointer, one of three ways (`Options::pointer`):
    - where it is in the picture, which fills the main window's client
      area (LEGO Island);
    - where it is in the picture, at the frame's place on the screen;
    - by how far it moved, in whole pixels, the fractions kept (LEGO
      Alpha Team).

    The second goes over to movement while `pointerShown` says the
    pointer is hidden, as Jedi Knight reads the movement in play and the
    pointer in its menus;
  - buttons, at the pointer's place, and the wheel, a notch as
    `WHEEL_DELTA`;
  - keys, by `windowsKey`;
  - with the joysticks given to `host()`, the joystick events move the
    first: axes, buttons, the hat as hundredths of a degree, and a
    removed one centred.
- **Focus:** keys, buttons and the joystick held as the window lost or
  got back focus are let go of in the program, as it couldn't see them
  let go (`Options::releaseOnFocus`; LEGO Alpha Team's player turns it
  off, as its own didn't).
- **Frames:** each frame `DirectX` shows (`DirectX::presented`), or one
  given by `show()`, is kept for the engine (`frame`, `waitForFrame`,
  `framesShown`), with its place on the screen and its scene. Frames are
  paced to at most `Options::framesPerSecond` by the shared `FramePacer`
  (LEGO Alpha Team at 60, Sith at its setting), or by the engine's own
  `Options::pace` (LEGO Island's pacer).
- **Output:** what the program writes for a debugger, up to 1 MB between
  `takeOutput` calls, each a line.
- **Pause:** `pause` is `System::setPauseHandshake`'s: it stops the
  program, its clock with it, at its next safe point, waiting at most
  half a second, and lets it go on. A program not running counts as gone
  on, never as stopped.
- **Stopping:** on destruction, at once (`Cpu::requestStop`, the
  suspension closed so a paused program can stop). With
  `Options::closeWait`, the main window is asked to close first
  (`WM_CLOSE`), as Windows would when the player closes it, and the
  program is stopped only if it hasn't ended by then. A thread waiting
  for a message is then ended too, and `forced()` tells the body so (Jedi
  Knight saves its settings only as it ends, so its player saves them
  then).
- **Hooks** on the program's thread: `beforeInput`, each time the input
  is taken (Sith offers its game controllers then), and `afterIdle`,
  when the program finds no message (Sith answers the network then).
- **Not moved onto it yet:**
  - Scooby-Doo's player: it puts the program's windows' pictures
    together itself, gives a button or key change only once the program
    can have polled the last, by the program's own clock, and runs a hook
    each turn;
  - Need for Speed's play page and the other engines' tools, which run
    their programs in their own ways.

  Each would need a hook the runner doesn't have yet.

- **Game Speed** (`setSpeed`, from `System::gameSpeed`): the program's
  clock at a share of real time, for slow motion and fast-forward.
  `Win32Process::setSpeed` runs its default clock (`GetTickCount`,
  `timeGetTime`, `QueryPerformanceCounter` with `useFineCounter`) through
  a `RateClock` under its pause clock, so the time goes on from where it
  was when the speed changes, never back. Sleeps, waits, timers and
  DirectSound's play position are due by that clock, so they follow it.
  `Options::framesPerSecond`'s cap is scaled by it too, for a game whose
  pace is its frames. The speed is kept for the next program hosted, and
  given back to the one before as a `Hosting` ends. The system plays the
  sound at it (SDL's audio frequency ratio), so the mixer is asked for
  the game's sound as fast as the game makes it; its pitch moves with it.
  A game that paces itself by the display's refresh alone (vertical
  sync), or a host that gives its own `milliseconds`, isn't changed.

## How it works

One mutex guards what both threads touch: the queued events, the newest
frame, the output, and the hosted process's pointer. The program's thread
takes the queue whole and applies it outside the lock, so the engine's
thread never waits on the program. The held keys, buttons, joystick and
the movement's fractions are the program thread's alone. A frame is
copied into the runner as it's shown; `frame` copies it out once per frame
shown, and `waitForFrame` waits on a condition the program's thread
signals at each frame and as it ends.

## Sources and checks

- **Where the facts come from:** Reluva's own players, each worked out
  for its game (LEGO Island's, LEGO Alpha Team's and Jedi Knight's pages
  say why each does what it does); `WM_CLOSE` and `WHEEL_DELTA` from
  Microsoft's documentation.
- **Confidence:** from the code.
- `tests/common/hosted_program.cpp` (`common.unit.hosted_program`), with a
  process made in the body as an engine makes one:
  - a frame shown and taken once, and its place;
  - the pointer at the frame's place, and by movement with its fractions;
  - a key held as focus went, let go or not as the options say;
  - output, and a program that ended, and one that failed with its error;
  - pausing a program not running;
  - a loop that never ends, stopped at once, or after its close has had
    its time and then forced.

  `legoisland`'s engine test runs its player on made-up files, its
  records the same as before. LEGO Island, LEGO Alpha Team and Jedi Knight
  were each played through their players on their own files for
  25 to 40 seconds by a check not kept in the tests. Each showed frames,
  took clicks and keys, paused, and stopped; Jedi Knight ended on its
  close in 11 ms.
- `tests/common/game_speed.cpp` (`common.unit.game_speed`): the rate
  clock from a change on, never back; a process's tick count at twice and
  a quarter of real time; a hosted program's clock at the speed set before
  it was hosted and while it ran, and its frame cap at half speed taking
  twice as long; the setting's range, the steps and the shortcuts.
  Not checked: a game run at another speed, by eye and ear.

## Used by

- `src/engines/legoisland/host/player.cpp`,
  `src/engines/netimmerse/alphateam/player.cpp`,
  `src/engines/sith/host/player.cpp`; the generic Windows engine
  (`src/engines/windows/windows.cpp`), the only one that follows Game
  Speed.
