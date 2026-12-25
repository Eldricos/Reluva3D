# Elite Force: testing

What still needs trying in the real game, by a person, with the retail
files.

## Automated checks

What can be checked by a program is checked automatically:

- **Without the game:** the unit tests, the basic engine test and the
  render check, run by CI on every push.
- **With your copy of the game:** the game-files test runs every map,
  model and shader, the game's code on several maps (Holomatch, single
  player and the Expansion Pack, with saving and loading), what the
  achievements are judged by, the menus and the videos, and compares the
  results with records. Run it after any change:

  ```sh
  RELUVA_STVEF=/path/to/EliteForce ctest --test-dir build -L gamedata
  ```

See [DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests) for both, and
[REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) for the rest of the
checking.

**A baseline of your own in `reluva-viewer`'s Tests window**
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#the-tests-window)) is kept in a folder
per engine, this engine's in `<the window's folder>/idtech3/`
(`RELUVA_GAMEDATA_RECORDS_ROOT`). One made from the command line with
`RELUVA_GAMEDATA_RECORDS` isn't found there: make it again in the window,
with **Make my baseline**, before making the changes it's to check.

## A playthrough by hand

Each item names what to do and what should happen. When something differs
from the original game, note:

- the release (1.0, 1.2 or 1.2 + Expansion Pack) and the system;
- the map, or the menu screen;
- what the original does, and what Reluva does.

Reluva's console messages and the `menus-stopped.txt` file in the game's
save folder help.

### Getting the game in

1. **Import Game...** from the English Windows CD alone: gives 1.0.
2. **Import Game...** from the CD with **Add patch...** (the 1.2 patch
   installer): gives 1.2. The description says so.
3. **Import Game...** from the CD with the patch and **Add expansion...**
   (the Expansion Pack's CD): gives "1.2 + Expansion Pack".
4. **Add Game...** on an existing install made by the game's own setup, with
   and without the Expansion Pack.
5. **Apply Patch...** on a 1.0 game already added: it becomes 1.2.
6. **Add Expansion...** on a 1.2 game already added: it becomes
   "1.2 + Expansion Pack".
7. **The same folder added twice,** with *Use the Expansion Pack* off on one
   entry. The list tells them apart (`[Use the Expansion Pack: off]`).

### Single player: the story (1.0 or 1.2)

1. Start a new game from the main menu. The intro cinematic plays, then
   the first level loads, with its loading screen.
2. Play through each level, and the cinematics between them. Watch for:
   - scripted scenes that stall, such as a door that doesn't open or a
     character who doesn't move;
   - wrong or missing sounds and music;
   - effects drawn wrong.
3. Every weapon, including alternate fire.
4. The turbolift menu on the Voyager decks, and the holodeck.
5. Saving from the in-game menu, and loading:
   - the save's picture and description appear in the Load menu;
   - loading returns to the same place, with the same health, ammo and
     weapons;
   - F9 saves without the menu, and F10 loads that save.
6. Autosaves when a level starts. Dying then reloads the autosave
   (`load *respawn`), even with a later save of that level.
7. Changing level keeps health, ammo, weapons, Borg adaptation and the
   objectives: with Foster saved at the end of the first level, they are
   there in the later ones.
8. The settings menus: video, sound, controls (rebinding keys) and
   brightness. They should still apply after quitting and starting again.

### Single player: the Expansion Pack

1. With *Use the Expansion Pack* on: the main menu shows the Expansion's
   additions.
2. **Virtual Voyager** (the tour): walk the decks, the turbolift between
   them, the computer terminals, and the new screens (astrometrics,
   library, logs, PADDs).
   - Dischler should appear on deck 15. He comes from the Expansion's extra
     NPC file.
   - A deck come back to is as it was left, and the objectives found
     so far stay in the list.
3. **The holodeck missions** (the `_holodeck_*` maps).
   - Boothby should appear in the garden.
   - The Warlord mission (`_holodeck_warlord`): its seven chairs should be
     there. Their model, `k_chair1.md3`, has an empty second
     surface that Reluva once refused ([md3.md](../../formats/md3.md)).
4. **Saving and loading with the Expansion,** in the tour and in a
   mission, including autosaves.
5. **The two kinds of save kept apart.** The Expansion's single player
   can't read 1.2's saves, nor 1.2's the Expansion's.
   - With the setting on, the Load menu lists only Expansion saves. With it
     off, only 1.2 saves.
   - Expansion saves found among 1.2's (in the game's save folder's
     `saves/`) move to its `expansion/saves/` the first time single player
     starts, and 1.2's found there move back.
6. With the setting off: the game is plain 1.2, with no Expansion maps or
   menus.

### Holomatch (multiplayer)

1. A solo match against bots, in each game mode.
2. The Expansion Pack's new maps (with its `xpack.arena` list), alone and
   with bots.
3. Hosting a LAN game that another machine joins, and joining another's
   server from the server list (Local and Internet).
4. Joining a server that uses paks the player doesn't have, with
   `cl_allowDownload 1`: they download, and the level loads.
5. A pure server (`sv_pure 1`, which allows only its own paks): the retail game joins Reluva's, and Reluva
   joins a retail one.
6. Chat, team chat, votes, and the in-game menu.

### Mods

1. A mod folder beside `baseEF`, with a `.pk3` and a `description.txt`:
   - the launcher's **Mod** setting lists it;
   - the game's **Mods** screens (single player and Holomatch) list it, with
     its description.
2. Choosing it in the launcher: the game starts with the mod. The window
   title names it.
3. **Load Mod** in Holomatch's Mods screen: the menus start over with the
   mod. Do the same in single player's Mods screen.
4. A mod's saved games and settings are its own (the save folder's
   `mods/<mod>/`). The base game's are untouched.
5. A real Holomatch mod that brings its own game code (`vm/*.qvm`): its
   rules and menus are used.
6. Joining a server running a mod. Reluva should switch to the mod and join
   again. If the player doesn't have the mod, it should download its paks
   (with `cl_allowDownload 1`).

### Achievements

With *Fair Play* on, and with it off:

1. Playing a mission earns its achievements as it ends, once.
2. Loading a saved game earns nothing by itself.
3. With *Fair Play* on, a key bound to `god` in `efconfig.cfg` answers
   *Cheats are not enabled on this server.*
4. The holodeck's programs, and Virtual Voyager's: what each needs is on
   [their page](systems/achievements.md).

### Input

1. A joystick or gamepad, with `in_joystick 1`: movement, looking, the
   buttons, and binding them in Controls.
2. Mouse settings: sensitivity, invert, smoothing, free look.

### Other systems

1. **Linux:** import from the CD (or a disc image), then play single player
   and Holomatch.
2. **macOS (on a real Mac):** the same. The Metal renderer passes the
   render check on GitHub's Mac runners, but hasn't been played on.
3. **High refresh rates and fullscreen,** at the desktop's resolution.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| October 2026 | | Windows | The list below |

### Already confirmed (October 2026, Windows)

- Turbolift and moving machinery collision.
- Autosave pictures.
- Leaving a match returns to the main menu.
- Setup changes made in-game: resolution, textures.
- Demos: recording and playback.
- Holomatch game modes, from the menus' mode buttons.
- The scoreboard (TAB) during a match and at its end, and moving on to the
  next map after a match.
- Network play against the retail game, Reluva as server and as client.
