# LEGO Loco: plan

## Goal

The CD's release (version 1.0.18.2) played from the player's own copy,
in English first and then in the CD's other eight languages: the board
and building on it, the trains, cars and minifigures, the date-based
surprises, saving and loading, the screen saver's layouts, the movies,
and postcards and network play between copies.

## Phases

The readers and a data viewer first, as they're needed whichever way the
game is run; then `loco.exe` run in the x86 emulator, with what it calls
of Windows and DirectX stood in for. What the CD and the executable hold
is in [the first survey](research/first-survey.md).

1. **Start** (done): the engine from the template, detection of
   the CD and of an install, and this plan.
2. **Formats** (done): [the resource file](formats/resource.md),
   [object definitions](formats/dat.md), [boards](formats/sav.md),
   [`EE.INI`](formats/ee-ini.md) and [area arrangements](formats/lay.md),
   each with `reluva-tool legoloco` commands. The `.but` files are BMPs
   and the `.wav` files standard; the postcards
   ([formats/crd.md](formats/crd.md)) followed with network play, and
   the animated cursors (`.ani`) with Windows' pointer, by a shared
   reader ([common/graphics/cursors.md](../../common/graphics/cursors.md)).
3. **Data viewer** (done; [systems/data-viewer.md](systems/data-viewer.md)):
   the boards drawn with their pieces, the pictures cut into frames with
   their frame sets played, the definitions and the sounds; on the way,
   how the game draws ([systems/drawing.md](systems/drawing.md)) and
   names its resources ([formats/resource-numbers.md](formats/resource-numbers.md)).
4. **Running `loco.exe`** (done;
   [systems/running.md](systems/running.md)): the program loaded in the
   emulator and followed with `reluva-tool legoloco run`, with the shared
   stand-ins in `src/emulation/x86/`, since no engine may rely on
   another's code: DirectSound and `PlaySoundA`, DirectPlay, the movie
   window and MCI on the shared Cinepak decoder, dialogs from the
   program's own templates, GDI's text and shapes, the INI files, the
   windows' frames and scroll bars, Windows' pointer where the game
   shows it, and the Open and Save dialogs and `ShellExecuteA`, as the
   system's own ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)).
5. **Playable** (largely: the movies, the front screen, the layouts,
   the Toybox, laying track, starting and building trains, the post
   office and postcards, saving and loading play, with the mouse and
   keys; [systems/running.md](systems/running.md)): the basic engine
   test taken through them.
6. **Network play** (steps 1 to 4 done; [a first look](research/network.md),
   [what's followed](systems/running.md#network-play)):
   the game's own DirectPlay network code run as it is, with DirectPlay
   stood in for over Reluva's networking. In steps:
   1. *Watching it:* two copies of `loco.exe` in one Reluva process,
      their DirectPlay objects joined by an in-memory network, so the
      game's own network screens, sessions, players, groups and
      messages can be followed and stood in for one call at a time,
      with no real network in the way. Done: `reluva-tool legoloco
      pair` takes one copy hosting and one joining through the network
      screens into a game.
   2. *DirectPlay's model, in the shared stand-in* (`x86::DirectPlay`,
      for any program that uses it): sessions with a host, players and
      groups, the system messages (players and groups made, gone,
      joined; the session lost), guaranteed messages in order and
      others as they come, the message queue, `SendEx` and
      `CancelMessage`, and a new host taking over when the host leaves
      in a session that allows it; tested with two objects in one test.
      Done.
   3. *Over the network:* one service provider (the game's TCP/IP)
      over UDP (`net::UdpSocket`), Reluva to Reluva, with a small
      protocol of its own (a guaranteed, ordered channel for DirectPlay's
      guaranteed messages): sessions found on the local network by
      broadcast, a host's address typed in reaching it directly, and the
      meeting server listing sessions and introducing players across
      routers; port mapping for a host on the Internet. Done: the
      engine plays over the system's UDP, `run -udp` and `pair -udp`
      in the tool; tested across a lossy network and walled-off routers;
      seen with two processes on one computer, a joiner finding the host
      by the address typed into the game. Not yet tried between two
      computers.
   4. *Played:* two copies over the loopback and over a network: the
      session screens, the players' boards joined, trains crossing,
      postcards sent and received; `reluva-tool legoloco run` able to
      host and join, and an engine test with two copies over the
      in-memory network. Done, on the in-memory network (the postcard
      over the system's UDP too): the boards
      scrolled (scroll bars made to work), a train crossing into the
      other player's board, and a postcard sent to the other player by
      mail train and arriving; and the game-files test's `network`
      step, two copies into their boards
      ([TESTING.md](TESTING.md#the-game-files-test)).
   5. *Later, if wanted:* playing with the original game on Windows,
      over DirectPlay's own protocol as Microsoft has published it
      ([MC-DPL4CS], [MC-DPL4R]). Done, but for trying it against
      Windows: each finds, joins and hosts the other's games (the "Find
      games of the original on Windows" setting, `run -original`):
      joining, players and messages, and the reliable protocol LEGO
      Loco's sessions ask for, checked against the specification's
      layouts and Reluva against itself, and a new host taking over
      when the host leaves (`DPSP_MSG_IAMNAMESERVER`), checked among
      three of Reluva's. Left: a game against the original on Windows.
7. **Checking against the original:** recordings of the game running,
   [TESTING.md](TESTING.md)'s playthrough,
   [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md), and speed. Done so
   far, against four published recordings (one on Windows XP at 1024 by
   768, three on a recent machine at 1280 by 1024): the screens they
   show, the bigger board at 1280 by 1024, and speed by their frames
   (the 28 ms tick agrees; the station master's talking, the first
   recording's machine being the slower; the balloon crossing; the
   frame sets' ticks and seconds; a train's speed). Left: a
   recording of play on Windows 98 and of a network game; one copy
   leaving a network game.

## Decisions

| Date | Decision | Why |
|---|---|---|
| November 2026 | Engine id `legoloco`, an engine for one game | `loco` alone could be taken for OpenLoco, which is Chris Sawyer's Locomotion, an unrelated game. Intelligent Games' engine isn't known to have run another game |
| November 2026 | Run `loco.exe` in the x86 emulator rather than reimplement the game natively | The executable is small (1.1 MB), 2D only (DirectDraw, no Direct3D), not protected, and links its C runtime in, so it needs no C++ library stood in for. Its trains', cars' and minifigures' behaviour and its surprises then come out as the original's. What it calls is publicly documented (Windows, DirectX 5). A native engine stays the fallback; the readers and viewer of phases 2 and 3 serve both |
| November 2026 | One detection entry for the CD, whichever language it was installed in | The installer copies the same files for every language and writes the choice into `Exe/LEGO.INI` (`[Locale] Language=`); English first, the others later |
| November 2026 | Community write-ups of the resource file's layout and compression may be read as documentation; no code from them is used | They're published notes of the format; every fact taken from one is checked against the CD's files and the page says so ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md)) |
| November 2026 | Network play Reluva to Reluva first; the original game on Windows later, if wanted | Reluva's own protocol under DirectPlay's interfaces is far smaller than DirectPlay's own wire protocol, and needs no copy of Windows to test against |
| November 2026 | IPX is offered as the local network: the same network as TCP/IP | No computer has IPX now; the game offers it, and a player picking it should still find the others |
