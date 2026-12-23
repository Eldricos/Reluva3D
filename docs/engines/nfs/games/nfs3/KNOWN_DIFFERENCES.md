# Need for Speed III: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Where it writes.** The game writes its saves and settings to Reluva's
  save folder for the game, never into the install (the emulator's drive C:
  keeps what's written apart, `Win32Process::Drive::writable`). Its copy of
  a race's music off the CD (`GameData/temp.mus`, made again for each
  race) is deleted once the game ends, to keep it out of backups.
- **No pause in a race over a link.** Pause/Break and leaving the window
  don't pause a game over a modem, a serial link or the network: the
  others would wait on it, and the game would drop it.
- **The CD.** The music and movies are read from a copy of the CD's files
  (in the install, beside it, or at `cdpath=`); no disc is needed.
- **Drawn larger.** With a GPU the game is drawn at twice its 640x480
  (`renderscale=` 1 to 4), its textures filtered as its renderers ask
  (`texturefilter=point` point-samples them).
- **The renderer it's told of.** The game is told it has a Voodoo 2 and
  draws as for one, with fog; `renderer=direct3d` tells it of its Direct3D
  renderer instead, `renderer=glide` runs its own Voodoo 2 renderer on the
  Glide stand-in.
- **Movies' Black Lines** between the picture's lines are filled in
  (`movielines=keep` keeps them).
- **Fair play starts afresh.** With *Fair Play* on, the game isn't shown
  the settings, wins and saves of its own install
  ([achievements.md](systems/achievements.md#what-was-won-before)).
- **Exit Game** goes back to the launcher.
- **Network Play** uses the machine's network: TCP on port 1030, IPX on the
  local network, and serial and modem links as TCP connections between two
  machines (`serial=`, `modem=`).

## Bugs fixed

None yet.

## Not yet as the original

- **Floating point.** The emulator's x87 unit doesn't round the
  transcendental instructions (`FSIN`, `FCOS`, `FPTAN`, `FPATAN`, `F2XM1`,
  `FYL2X`...) to the precision control's 24 bits, as Intel documents.
  The game's results can differ from the original's in the last bits.
- The computer cars' model on the Tracks page (not the hosted game, which
  runs the game's own) still parts from the game's after about a minute
  ([PLAN.md](PLAN.md), Open questions).

## Additions outside the game

- The data viewer's pages, in `reluva-viewer`: the folders, tracks and
  cars in 3D, textures, strings, fonts, sounds, music and movies.
- `surround=prologic` (and `passive`, `headphones`) decodes the game's
  Dolby Surround mode with a model of a Pro Logic decoder, to a 4.0 or 5.1
  device.
- Game controllers offered to the game as a joystick (a racing wheel as a
  wheel), with force feedback to a wheel's motor or a pad's rumble.
  Player 2's controller is a second joystick, for split screen, without
  forces.
- **Added without its CD:** Add Game takes an install whose CD's files
  Reluva can't find, and doesn't say that its music and movies are
  missing. Import Game asks for the CD first.
- **Remapped controls:** Game Controls' *Keyboard* actions work from keys
  only, so far. With sync off, one bound to a mouse or controller input
  alone does nothing, and the game's own key for it is off too. A
  controller is bound under *Controller* instead, and given its use in
  the game's menu.
- `positionalupdates=on`: network races with the game's positional
  updates, meant for slow links.
- `reluva-tool nfs` commands for studying the game's files and running
  the game without a window ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md)).
