# LEGO Chess: plan

## Goal

The English Windows CD (LEGO Media and Krisalis Software, 1998) played
from the player's own copy, as the original plays: the logos and movies,
the players and their profiles, the tutorial and its puzzles, quick games
on the three sets (Pirates, Western and Traditional) against the computer
or another person, the two stories, saving and loading, the printed
certificates, and network games. Then the releases in the other languages,
once a copy of one is found.

What the CD, the install and the program hold, and what a trial of the
program in the emulator showed, is in
[the first survey](research/first-survey.md).

## Phases

The game's own program is run in the x86 emulator ([Decisions](#decisions)).
[LEGO Island's plan](../legoisland/PLAN.md#phases) made hosting wait on a
trial reaching the intro's first frame. A trial here has gone further: the
program starts, makes a player, and plays a move of chess with the
computer answering it, in 3D, at 40 to 50 frames a second. So hosting
comes first, and the readers after it.

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the engine from the template as
   `legochess`, an engine for one game; its five pages filled in from the
   survey; its row in the main README.
2. **Detection and import** (done): the English release recognised by
   `Lego Chess.exe` and `Text.txt`; *Import Game...* from the CD, its
   image, or an install with the CD, the CD's `main.z` and `_setup.lib`
   unpacked by the shared reader
   ([installshield-z.md](../../common/installshield-z.md)); *Discs Needed*
   for an install without the three archives, *Missing Content* for one
   without the films; *Verify Game Files...*, and the game's details, icon
   and readme ([game-files.md](systems/game-files.md)).
3. **What the emulator lacks** (done), as shared code with unit tests, each a
   commit of its own. All of it is small, and found by the trial:
   - Films whose stream header has 64 bytes, its frame in four 32-bit
     numbers ([avi-file.md](../../common/x86/avi-file.md#how-it-works)).
     Without it the logo and the intro stay black, and the advisors'
     films stop the game as it starts.
   - `DrawDibDraw` given no picture data, which follows the header
     ([video-compression.md](../../common/x86/video-compression.md#how-it-works)).
   - `GetClipCursor`, `GetNextDlgGroupItem` and `timeGetSystemTime`, and
     for printing `EnumPrintersA`, `CreateDCA`, `StartDocA`, `StartPage`,
     `EndPage` and `EndDoc`, as on a PC with no printer
     ([windows.md](../../common/x86/windows.md)); and
     `DirectPlayEnumerateA`, which lists TCP/IP once the game is given a
     network ([dplay.md](../../common/x86/dplay.md)).
4. **The hosted game** (next): a player and a process, as LEGO Island's, on a
   thread of its own. The drives as the program looks for them (its CD
   check only works on a PC with a drive A:), the registry settings the
   configuration program writes given from Reluva's, saves under the
   launcher's save folder, sound and MIDI on the mixer, the mouse and
   keys. The original's three renderers tried against each other
   (Software, 3dfx Glide, DirectX), and one chosen as the default. Ends
   with a quick game played to checkmate from the launcher, saved and
   loaded on the way.
5. **The launcher's checklist**
   ([launcher-integration.md](../../launcher-integration.md#checklist)):
   saves, controls, options, pausing, *Continue Game* if the program allows
   it, and the details' compatibility. What's already there from phase 2 is
   checked again in the launcher.
6. **Readers and the data viewer:** the archives first (their layout is
   known and checked), then the pictures and sounds, which are ordinary
   files, then the models: meshes, faces, animations, texture changes
   and cameras, drawn and played in 3D; then the tutorials, puzzles, the
   opening book and the saves. Each format gets its page, and
   `reluva-tool` commands to list and check it.
7. **The network and printing:** network games over Reluva's
   networking, on the DirectPlay 4 that LEGO Loco's branch adds, once
   that's in `main`; the certificates kept as pictures in place of
   printing.
8. **A full playthrough,** by a checklist in `TESTING.md`: every
   mode, both stories to the end, every tutorial, each kind of capture
   animation, on each set, against recordings of the original; then
   speed, on a slower machine than the one tried.

### Risks

- **Only one release has been seen.** The installer names seven
  (English, Danish, French, German, Italian, Norwegian, Spanish); each
  may be another build of the program. Detection takes them as *unknown
  release* until seen.
- **Speed.** Drawing by the original's Software renderer takes most of
  the emulated processor. If a slower machine can't keep up, the Glide or
  DirectX renderer on Reluva's own drawing is the way out.
- **What the trial didn't reach:** a capture, a story, the tutorial past
  its first room, loading a saved game, MIDI music, the DirectX renderer
  and the network.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for this one game, `legochess` | No other game is known to run on its program. If one is found, the engine moves to the family layout ([DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)) |
| December 2026 | Run the game's own program in the x86 emulator, rather than write the game anew | The trial plays with only the small gaps of phase 3 filled. The computer's play, the tutorial's checks and the timing are then the original's by construction. A native engine is possible (the program is 467 KB and most of the game is in its data files), but its chess player has to be worked out from the code, move for move, before a game plays as the original's |
| December 2026 | The game hosted first, the readers after | LEGO Island needed its readers to know whether hosting would work; here the trial has answered that. The readers then serve the viewer, and any part drawn natively later |
| December 2026 | The CD's movies, bumpers and archives copied into the game's folder on import | It then runs with no CD. The whole is about 370 MB |
| December 2026 | Missing films are *Missing Content*, missing `.res` archives *Discs Needed* | The program can't start without the archives, but passes over a film that isn't there, so an install without the films can still be played ([game-files.md](systems/game-files.md#without-the-cd)) |
| December 2026 | The release recognised by the program and its text, not by an archive | An install without the archives has to be recognised to be told it needs the CD, and the text tells the language |
| December 2026 | `CreateFontIndirectA` and `CreateDIBitmap` come from `Win32Process::useEraGdi()`, which the host is to turn on | Only the certificate's printing calls them, and only with a printer there (0x423530). They're written there already, in GDI's fuller form, which the program runs on as well |
| December 2026 | The published QuickBMS script for the `.res` archives isn't used | The layout is worked out from the files themselves, every byte accounted for, so nothing of the script's is needed |
