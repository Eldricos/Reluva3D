# Star Trek: Starfleet Command II: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

<!-- Deliberate: conveniences, and what the original can't do on today's
systems (a CD check, a mode the hardware no longer has). -->
- **What the game writes goes to a folder of Reluva's.** The original
  writes its logs, its settings and its campaigns' saves in its own
  folder; hosted, those go to a save folder, read before the install,
  and the install is left as it is
  ([systems/hosting.md](systems/hosting.md#what-it-writes)).
- **What the game writes to the registry goes to a file.** The original
  keeps its CD key in Windows' registry; hosted, the values it writes
  are kept in `registry.txt` in its save folder, so they're kept on
  every system Reluva runs on, and nothing is written to Windows' own
  registry ([systems/hosting.md](systems/hosting.md#what-it-writes)).
- **Imported, the script kit is left out.** The CDs' setup installs
  Taldren's mission-script kit (`API\`) with the game; an import from
  the CDs doesn't, as Reluva doesn't use it
  ([PLAN.md](PLAN.md#decisions)), nor setup's uninstall log
  (`sfc2.isu`). The game is otherwise as setup installs it
  ([README.md](README.md#using-it)).
- **The opening movie is played by Reluva.** The original's launcher
  runs `SFC2Intro.exe`, a small player with the movie inside; Reluva
  takes the movie out of it and plays it itself before the game, a key
  or click skipping it ([formats/intro.md](formats/intro.md)).
- **Multiplayer is between copies of Reluva.** The original's DirectPlay
  speaks Microsoft's protocol; Reluva's speaks its own, on port 28541,
  so it plays other copies of Reluva, not the game running on Windows
  ([dplay.md](../../../../common/x86/dplay.md#the-network)).
- **The machine is named RELUVA.** Hosting or joining a multiplayer
  game, the original names its player by the computer's name; hosted,
  it's told the name Reluva gives every program, and the machine's own
  address, 127.0.0.1 ([systems/hosting.md](systems/hosting.md#its-multiplayer)).

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
- **Not everything has been played.** The front end, skirmishes, the
  tutorials, the campaigns with their saves and shipyards, the Film
  Room, and multiplayer (against AI players, and between copies of
  Reluva to a game's end) run. The six tutorials are passed, and on 1.0
  every campaign story mission (the `Uni_`, `Mir_` and `ISC_` scripts)
  has been won from at least one of its sides, most of them headless
  with the pilot and battle snapshots, and some reached by editing a
  campaign's save rather than by playing up to them. Some missions
  haven't been won from every side, and some generic missions were
  lost to larger fleets. No campaign has been played the whole way
  through, its economy and ranks over a long war, and only one
  recording has been played in the Film Room
  ([systems/hosting.md](systems/hosting.md#its-missions)).
- **Multiplayer's groups aren't there,** nor DirectPlay's own chat
  messages, which the game doesn't use; a new host, across machines,
  needs the first to join to be on another machine than the host
  ([dplay.md](../../../../common/x86/dplay.md)).
- **The 2.0.3.6 patch's own changes are partly played.** A skirmish,
  its new Scan mission and a multiplayer battle are won, a 1.0
  campaign's save loaded, and its four Sulu skirmishes played to their
  debriefings but not won; its other new campaign missions haven't been
  played ([systems/patching.md](systems/patching.md)).
- **Online play isn't there,** as it isn't on Windows now: Dynaverse
  II's login can't find WON's directory servers, which have closed, and
  says so; MPlayer's button opens a site that's gone, and ends the game.
  A server of the time's protocol would be reached as on Windows, its
  address set in `WONServerSetup.gf`
  ([systems/hosting.md](systems/hosting.md#its-multiplayer)).

## Additions outside the game

<!-- What Reluva adds around the game: viewers, tools, settings. -->
- **The data viewer** (`reluva-viewer`): pages of the game's pictures,
  fonts, models, tables and sounds, which the game has no way to show.
- **`reluva-tool sfc` commands** that read every file of a kind
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
