# Jedi Outcast: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **It starts in a window**: `r_fullscreen` defaults to 0, where
  `jk2mp.exe` starts fullscreen. Every Reluva game starts in a window;
  the Video page's Full Screen line changes it.
- **Light styles in the viewer**: the World and Maps pages hold every
  style full, showing a level's light as compiled. In a match they change
  as the client game sets them, as the original's do
  ([rbsp.md](../../formats/rbsp.md), In Reluva).
- **The Internet list** asks the community's masters after Raven's,
  which has long been gone: the masters are `sv_master1` to `sv_master5`,
  Raven's first ([systems/network.md](systems/network.md)).
- **The single-player menus' renderer description** (owner draw 249)
  says Reluva's renderer's GPU, driver and version; it isn't OpenGL, so
  there's no vendor, pixel format or extensions to show
  ([systems/sp-menus.md](systems/sp-menus.md)).
- **No CD key check**: a server lets every player in, and a client sends
  no key to be checked. The original's server asks Raven's authorize
  server about each player's key, but that server has long been gone,
  so there's nothing left to ask, and every server has let everyone in
  since ([systems/network.md](systems/network.md)).
- **Recorded demos** (`record`) are written from what the client game is
  given, not copied from the server's messages as they came. They play
  the same, and a recording works on a server of one's own, where no
  messages go over the network. `g_synchronousClients 1` is still asked
  for, as the original asks, but Reluva's server doesn't run its players
  in step with their commands for it
  ([systems/network.md](systems/network.md), Demos).
- **EAX's reverb is Reluva's own**, with `s_UseOpenAL` set: built from
  EAX 3.0's documented parameters, not a Creative card's, so a room
  sounds like it but not the same, and its echo, modulation, pans and
  air absorption are left out. It needs no EAX card
  ([systems/eax.md](systems/eax.md)).
- **With `s_UseOpenAL` set, sounds are still placed by Reluva's mixer**,
  faded and panned as without it, not by OpenAL's rolloff from 250
  units; what goes into the reverb is faded the same way
  ([systems/eax.md](systems/eax.md)).

- **Where the player's files go.** The original writes into its install
  folder: `base/saves/`, `jk2config.cfg` and `jk2mpconfig.cfg`. Reluva
  writes into its own save folder for the game, so Backup and Restore
  takes them: saved games in `saves/`, single player's settings in
  `reluva-sp.cfg`, multiplayer's in `reluva.cfg`, and recordings and
  screenshots ([systems/sp-interface.md](systems/sp-interface.md)).

## Bugs fixed

- **Pasting a ^V** (Ctrl+V's character) into the console is dropped;
  the original's paste pastes again for it, within itself, without end
  ([systems/console.md](systems/console.md)).

- **A bolted effect** (the client game's call 261) starts at the origin
  it's given, where the original starts its parts at, and culls them by,
  a place it never sets ([efx.md](../../formats/efx.md), Bolted effects).
- **A wind from `r_we snow wind`** blows on the snow here. The original
  never makes its list of counts and would read one that isn't there
  once the eye came within 300 of it *(inferred)*
  ([systems/weather.md](systems/weather.md)).

- **Shadow volumes count to 63**, not 255: where more than 63 overlap
  in front of a point, Reluva's count stops there and may come back to
  0 early, leaving it unshadowed; the stencil's top bits hold its mirror
  and sky marks ([formats/shader.md](../../formats/shader.md)).

## Not yet as the original

Left for after the rest is done and tested (its phase 11):

- **Force feedback** goes to the one controller SDL finds, not a FEELit
  mouse; a pad that only rumbles feels the effects' strength. With
  nothing running, `ff_restart` starts force feedback alone rather than
  restarting the video ([force-feedback.md](systems/force-feedback.md)).

## Additions outside the game

### The launcher

- **Game Controls** has the held controls (moving, looking, attacking,
  and Raven's: use, using the Force, grip, lightning, drain, block, walk
  and taunt) and those run once: the weapons, the next and previous
  Force power, the saber's style, multiplayer's Force powers and items
  by name, and single player's quick save and load. Each mode takes
  those it has. The scores, chat and the datapad are left to the game's
  own keys.
- **The game's own Controls menus** keep their keys, single player's and
  multiplayer's apart; Reluva's bindings win for the controls set in it.
  The two aren't synced.
- **F12 takes a screenshot** by default, the launcher's key, where single
  player's `default.cfg` binds it to a quick save (`save quik*`,
  [systems/sp-saves.md](systems/sp-saves.md)). Choose another
  screenshot key in Settings, or bind the quick save to another key.
- **Patches:** 1.03 and 1.04 are recognised once installed, but Reluva
  can't apply them: their installers keep their files in LucasArts' own
  container, which it doesn't read ([README.md](README.md)). There's no
  expansion.
- **Pause and the frame limit, in single player only.** Pause/Break,
  pausing when the window loses focus and the launcher's frame limit work
  on the start screen and in single player; multiplayer, which may be
  hosting or joining a match, and its menus go on.
- **Continue Game** lists single player's saves, newest first, those
  with a level after their header (one cut short won't load).
- **The mouse is free** on the start screen, in multiplayer's menus and
  the tools; the window holds it in play.
- **No Discs Needed or Missing Content.** The game's folder holds the
  whole game in its paks, and Reluva takes nothing from the CD as it
  runs, so a folder it recognises is complete *(inferred: from what
  Reluva itself reads, not from the original's setup)*.
