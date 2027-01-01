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
4. **The hosted game** (done): the program on a thread of its own, on
   Windows 98, with the drives, the registry settings, the save folder,
   sound, MIDI, mouse and keys it needs, and its three renderers offered,
   DirectX the default ([running.md](systems/running.md)). A quick game
   for two is saved, loaded after starting again, and played to checkmate
   by the test with the game's files, and was in the app by script.
5. **The launcher's checklist** (done)
   ([launcher-integration.md](../../launcher-integration.md#checklist)):
   the game's keys in Game Controls, for a controller too
   ([controls.md](systems/controls.md)), Pause/Break, and the music's
   instruments. *Continue Game* and a frame cap aren't offered, each with
   its reason. Importing, verifying, backing up, starting and coming back
   were tried in the launcher's window.
6. **Readers and the data viewer** (done): the archives; the models, with
   their textures, animations and changes; the captures; the puzzles, the
   opening book and the saved games, each with its page
   ([README.md](README.md#this-folder)). The viewer shows the pictures,
   films, models and boards, and plays the sounds, music and captures;
   `reluva-tool legochess check` reads every file of the game. The
   tutorial's lessons turned out to be code, and of a player's own file
   only the start is known ([lcs.md](formats/lcs.md#open-questions)).
7. **The network and printing** (done): two copies of Reluva play each
   other over TCP/IP, on the emulator's DirectPlay 3
   ([network.md](systems/network.md)); the certificates kept as pictures
   in place of printing, on a printer the emulator now has
   ([certificates.md](systems/certificates.md)).
8. **A full playthrough** (done by script), by the checklist in
   [TESTING.md](TESTING.md#a-playthrough-by-hand): both stories to the
   end, every session of the tutorial, each capture's scene on both LEGO
   sets, quick games on all three, and pictures and times compared with a
   recording of the original. Left of it: the sound compared, a
   playthrough by hand, and a slower computer.

### Risks

- **Only one release has been seen.** The installer names seven
  (English, Danish, French, German, Italian, Norwegian, Spanish); each
  may be another build of the program. Detection takes them as *unknown
  release* until seen.
- **Speed.** DirectX gives 93 frames a second from the start to the board
  on four processors, and 45 held to one of them, with each frame worked
  out by the emulated processor. A slower machine hasn't been tried.
- **What the one recording doesn't show:** DirectX and Glide as they
  were, the Traditional set, the tutorial, the films and quick games.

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
| December 2026 | DirectX the default of the three renderers | It's the fastest here (46 frames a second, against Software's 40 and Glide's 15 side by side), and smooths the textures, as Glide does ([running.md](systems/running.md#the-three-renderers-compared)) |
| December 2026 | The program told it's on Windows 98 | On NT it passes over its DirectX renderer |
| December 2026 | The game's folder given twice, as C: and as the CD in A: | The program looks for its CD only on a PC with a drive A:, and an import has the CD's files |
| December 2026 | The renderer chosen through the program's own registry values | It then needs no patch, and the program checks the choice as it always did |
| December 2026 | The game's keys listed in Game Controls, and the program given its own key for each | They're fixed in the program, which isn't changed. *Launcher only*, as its Settings hold no keys |
| December 2026 | An open text field known by the time its caret turned | Keys have to be themselves while a name is typed. The program says nothing outside that it's typing; reading that one number needs no change to it |
| December 2026 | The viewer lights the models in its own way | The program's lights are in its code, and the viewer is for looking at the files. A part drawn natively for the game would need them |
| December 2026 | Network games on the emulator's DirectPlay 3, not a fourth | The program asks for `IDirectPlay3A` and `IDirectPlayLobby2A`, which are both there; DirectPlay 4 isn't asked for |
| December 2026 | No launcher setting for the network | The game itself asks for the other computer's name or address, and a game is only open once the player hosts or joins one |
| December 2026 | The game can't be paused while a network game is open | The other player would be left waiting, and after 15 seconds told that this one resigned |
| December 2026 | A certificate kept as a picture, not sent to a real printer | It's the same on every system, needs no printer, and the player can print the picture |
