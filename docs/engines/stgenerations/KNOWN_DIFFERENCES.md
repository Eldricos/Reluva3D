# Star Trek: Generations: known differences from the original

Where this engine knowingly behaves differently from `sgens.exe`, and why.
Everything else is meant to match the original; a difference not listed
here is a bug. (Where the engine differs from STG-Engine, which it came
from, see [PORTING.md](PORTING.md).)

## By choice

| Difference | Original | Where |
|---|---|---|
| The captain's menu comes after the title, before a game starts, so a saved game can be loaded | The title goes straight into a new game | `game/frontend.cpp` (`startFrontEnd`) |
| 1-9 use the item in that inventory slot (as well as the inventory, clicked) | The inventory only | `game/generations.cpp` (`handleWalkKey`) |
| The 3D view is drawn with a depth buffer | Sorted spans: the same picture for the game's levels | `game/render3d.h` |
| Stored files in the archives whose CRC doesn't match are used as they are, with a warning (a copy may have a few bits wrong in its music) | Not checked | `formats/resources.cpp` (`open`) |
| A save in an away mission keeps the moment: loading carries on from where it was saved. Space combat saves as the original does, and loading starts the fight again from its briefing | Saves only where the story is ("Save game at start of current mission"): loading starts the mission again | `game/generations.cpp` (`saveGameState`), `game/campaign.cpp` (`restartSection`) |
| Escape gives up choosing a key on the Controls screen, so it can't be bound | Takes the next key whatever it is, Escape included (shown as `?!?`) | `game/optionsmenu.cpp` (`keyDown`) |
| Keys the key map leaves free keep this engine's own uses: WASD, End, X, C, Space, B, H, O, `[`, `]` and 1-9 in missions; Q, E, F, G, = and -, Tab, T and V in space combat. A key bound on the Controls screen always does its bound action instead | Loading the key map replaces the game's whole built-in key table, so only the keys on the Controls screen do anything | `game/generations.cpp` (`handleWalkKey`), `game/combat.cpp` (`keyDown`) |
| A mission can't be saved while its briefing waits for PROCEED | Not known | `game/generations.cpp` (`saveGameState`) |
| Mouse Look's speed is scaled by the same ratio as the turn and look keys', so the two stay in step | Turns the view a fifth of the way to the mouse's heading each frame | `game/generations.cpp` (`mouseLookRates`) |

## Bugs fixed

| Difference | Original | Where |
|---|---|---|
| A new game clears the bridge panel's transport or tactical button. It makes no difference in play, since each section of the story arms the button again | Nothing sets it back, even a new game: it keeps whatever the last `OnTransport` or `OnTactical` armed ([formats/bridge.md](formats/bridge.md#behaviour)) | `game/bridge.cpp` (`Bridge::reset`) |

## Not yet as the original

| Difference | Original | Where |
|---|---|---|
| No small window: the view is always 640 wide, so Settings shows the window size dimmed at LARGE, and a click on it gets the menu's refusal sound | The small window's view is 504 wide, within the same 640 x 480 screen | `game/optionsmenu.cpp` |
| Arriving waves (SC9 only) appear at once ([UNCONFIRMED.md](UNCONFIRMED.md)) | They may fade in as they uncloak | `game/combat.cpp` |
| Away missions are drawn in 256 colours, one palette at a time: in the briefing's crossfade into the game, the briefing picture is remapped into the level's palette, so its colours shift slightly for that second | Drawn to a 16-bit screen, both pictures in their own colours | `game/generations.cpp` (`drawTransition`) |
| The teleport transition moves the player at the start of its crossfade. It looks the same | Moves the player at once, but keeps showing the old view until then | `game/mission.cpp` |
| The held weapon isn't raised as the player looks down: the amount isn't known, and a playthrough video shows no visible change | Raises it | `game/helditem.cpp` |
| Saved games are STG-Engine's, not the original's: a game saved by `sgens.exe` can't be loaded | The original's own format | `game/generations.cpp` (`saveGameState`, `loadGameState`) |

## Additions outside the game

- Reluva's settings ([README.md](README.md#settings)): the music, effects
  and speech volumes, the difficulty and subtitles to start with (the
  game's menu still sets them), the master volume and the display (full
  screen, window size, whole-multiple scaling, smoothing, vsync).
- The game's pointer is the system's pointer, scaled with the picture.
- Alt+Enter switches between a window and full screen; Ctrl+F5 goes back
  to the launcher. The game pauses while its window isn't in front.
- The developer settings (console output, a section of the story or a
  space combat to start in, the CDs' folders) are off unless set
  ([README.md](README.md#developer-settings)). The resource viewer is
  `reluva-viewer`'s, not the game's
  ([PORTING.md](PORTING.md#the-resource-viewer)).
- The saves and the menu's settings live in the game's own folder of
  Reluva's (`games/<entry>/`) instead of the game's install folder.
- Achievements ([systems/achievements.md](systems/achievements.md)).
- No CD is needed in a drive, and none is swapped: both CDs' files are
  used at once, from an import or the folders given.

### Not offered by the launcher

- **The frame cap:** the game paces itself at 60 frames a second, and its
  punch moves on at most one picture a frame, so a lower cap would slow
  it.
- **Patches and expansions:** none is known
  ([README.md](README.md#releases)).
- **Two players or driving devices:** the game is for one player.
- **Verify Game Files on CDs kept elsewhere:** it checks the CDs' files
  only where an import keeps them, in the game's own `disc1/` and
  `disc2/`. CDs given by `cd1=` and `cd2=`
  ([README.md](README.md#developer-settings)) aren't checked, as Verify
  isn't given the entry's settings (`MetaEngine::verifyGameFiles`); the
  game still reads them.
