# X-Wing Alliance: testing

## Automated checks

| Test | What it checks |
|---|---|
| `xwing.unit.detection` | An install recognised, and verified whole and damaged; the CDs told apart, and found in an install, beside it and by its settings |
| `xwing.unit.import` | Imported from copies of the CDs, from their images, from a folder of both images, and from an install; what's made compared file by file |
| `xwing.unit.flight_stick` | The game's joystick from a controller, the mouse and the arrow keys |
| `xwing.unit.flight_controls` | The controls changed in the launcher: keys, with Shift and Alt; mouse and controller; steering; nothing taken out of flight |
| `xwing.unit.widescreen` | How wide each choice of widescreen is, at each of the game's sizes; every size its options offer there to be used |
| `common.unit.scene_gpu` | What the graphics card is given to draw: places, depth, and the game's panels |
| `xwing.unit.formats` | Pictures, fonts, text, subtitles and music's map read from files made in the test, whole and cut short |
| `xwing.unit.missions`, `xwing.unit.models` | The same for a mission, a skirmish and a model |
| `xwing.unit.pilot` | A pilot's place in the campaign read and changed |
| `xwing.engine` | Made-up CDs' images imported, recognised and complete; the engine started on an install whose program isn't one, and on one without CD 2 |
| `common.unit.drives`, `common.unit.windows` | The calls added to the emulator for the game: `_hread`, `GlobalReAlloc`, `ShowWindowAsync`, `CreateDCA`, `SetTextCharacterExtra`, a timed vertical blank, DirectPlay 4 and its lobby (`directplay 4`), DirectInput's forces (`force feedback`) |

With the game's own files, `RELUVA_XWA` naming an import
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests)):

| Test | What it checks |
|---|---|
| `xwing.gamedata.release` | The release recognised, and *Verify Game Files* finding every file whole |
| `xwing.gamedata.formats` | Every file of the kinds Reluva reads, in the install and on the CDs, decoded: how many, and a checksum of each kind |
| `xwing.gamedata.movies` | Every frame and all the sound of the 24 movies decoded, a checksum each |
| `xwing.gamedata.mission` | The game's own program run for 40 seconds: a pilot made, and the campaign's first mission launched and flown; the files it loaded for it |
| `xwing.gamedata.campaign` | The same for battle 1's first mission, by a pilot standing there (`reluva-tool xwing pilot`), with its speech from CD 2 |
| `xwing.gamedata.skirmish` | The same for a skirmish |

The last three go by the machine's clock, each click at its second, so a
machine too slow to be at the right screen by then fails them.

### The launcher's checklist

Each item of [the checklist](../../../../launcher-integration.md#checklist),
where it stands for this game:

| Item | State |
|---|---|
| Game details, icon, name and window title, several games, documents | Done; the tests that list every game cover them |
| Import, Discs Needed | Done (`xwing.unit.import`, `xwing.engine`) |
| Missing content | Doesn't apply: nothing optional is left on the CDs |
| Verify Game Files | The two programs by size and hash; every model, picture, sky and mission the game's lists name is there; every file Reluva reads opens, on the CDs' copies in the install too. The speech, 10,937 sounds with the effects, only by its length |
| Saves and backups | All the game writes goes to the save folder |
| Remapping controls, joystick events | Done ([systems/controls.md](systems/controls.md#changing-the-controls)) |
| The game's own controls | *Limited*: its *Game Controller Options* set what a joystick's buttons do |
| Options | *Opening Movies*, *Fly with the Mouse*, *3D Drawing* with its size and smoothing, *Widescreen*. The game's own screens set the rest: detail, sound, difficulty |
| Players and driving devices | One player to a copy, no driving devices; others join over the network |
| Continue Game | Not offered, with the reason: a pilot is chosen in the game's own menu |
| Manual pause, pause on losing focus | Done: the program and its clock stop; not in a multiplayer game |
| Frame rate | Not offered, with the reason: the game paces itself |
| Display, mouse, sound and screenshots | The window follows the game's modes, the pointer is free outside flight, the master volume applies |

Left for a person: each control with a real controller, the pointer and
sound by hand, and play statistics after a session.

## A playthrough by hand

None yet. Fly the campaign from the prologue to battle 7, against the
original or a recording of it. What to look for, in Reluva's window:

1. *Import Game...* with both CDs or their images, then *Play*: the
   opening movies, seen and heard.
2. Make a pilot, and fly the prologue's missions with a controller, then
   with the mouse: steering, fire, roll, the throttle's keys, and speech.
3. Pause (Pause/Break) and leave the window in flight: the ship, the
   sound and the keys held all stop, and go on where they were.
4. Leave from the menus, start again: the pilot and the campaign's place
   are kept.
5. Go on into battle 1: its speech and movies come from CD 2, and the
   game never asks for a disc.
6. Two machines: one hosts a skirmish, the other joins by its address
   and by its name; both fly it to its end.
7. A pad with rumble, *Force Feedback* on in the game's options: being
   hit, firing and going into hyperspace are felt, and stop when paused.
8. A force feedback stick: it steers, its twist is the rudder and its
   trigger fires; it pulls back to its middle, in the game's screens too,
   and in flight less with the game's centring turned down; pushes come
   from where the hits do.

### Starting at a later mission

A mission can be tried without flying all before it. With the game
closed, make a copy of a pilot that stands there, in the pilot's place in
the save folder (*Open Save Folder* in the launcher opens it), keeping
the first elsewhere:

```bash
reluva-tool xwing pilot r0.plt 16 copy.plt
```

The battles' first missions are 0, 9, 16, 22, 29, 35, 42 and 49;
`MISSIONS/MISSION.LST` in the install numbers them all. A Rebel mission
starts at the *Briefing Room*, the middle door of the concourse; a
family one in the *Family Transport*, bottom left, at the droid.

Leaving a mission while more enemies than friends are near costs a
penalty, and the mission counts as failed even with its goals met: the
game's own rule (`0x503960`), and it warns first.

### What to write down

For each mission: won, lost or left; and what looked, sounded or played
otherwise than in the original, with the time and a screenshot. What
scripted flights can't show, and so matters most:

- goals met and messages said in the order they should be, to the end of
  a mission won by flying it;
- the computer pilots, how hard a mission is, and its time limits;
- speech, music and effects by ear;
- the movies between battles, and the medals and ranks earned;
- the last mission, inside the Death Star.

### Against a recording

*X-Wing Alliance - A Playthrough*, parts 1 to 10, on YouTube: the original
on a modern system, by Direct3D in a wide picture, through the campaign's
missions 0 to 9. It isn't in this repository. Reluva was run by
`reluva-tool xwing play -gpu` beside it, at 1152 by 864, with the darkest
*Brightness* and blue *HUD Color*, as the recording looks. What agrees:

- **The opening movies:** the sound matches throughout, and from half a
  minute in never drifts, in five and a half minutes.
- **The first briefing:** the same steps at the same pace, and the same
  music and speech.
- **Missions 0, 1, 5 and 8 from the hangar:** the same views, and the
  first radio messages within a second of the recording's; in mission 1
  to 37 seconds in, with the turret's view, the planets and hyperspace.
- **Missions 2, 4 and 9 from the hangar:** the same views, and the same
  radio messages in the first half minute, at the same second at the
  game's full speed. At 1 to 2 frames a second, as without a graphics
  card, some come up to 2 seconds late.
- **Missions 3, 6 and 7 from the hangar:** the same views, and the same
  first messages in the same order, their times not compared.

What differs is the recording's width, its smoother colours, and what's in
[UNCONFIRMED.md](UNCONFIRMED.md#seen-running-not-traced-in-the-code). Not
compared: the software renderer; and fights, docking, and how a mission
ends, which take a person flying.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.0 | Linux | Imported from both CDs' images: every file the game has in a retail install made, byte for byte (the installer's and the launcher's own left out), and every file of the CDs' `WAVE/` and `MOVIES/` |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing host` on that import: the front end, the campaign's first mission and a skirmish, 50 seconds each ([systems/hosting.md](systems/hosting.md#in-reluva)) |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing play`: the opening movies with sound, a pilot made and found again, the first mission by mouse, a skirmish by arrow keys, a pause, leaving from the menus and in flight |
| December 2026 | English 1.0 | Linux, a virtual display, no sound | Reluva's own window, by mouse and keyboard: a pilot's first mission launched, steered and fired in, and the game's menu in flight |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing play` with controls changed: the next target, firing, steering and the external camera by other keys, the target's own key then doing nothing, and no opening movies |
| December 2026 | English 1.0 | Linux, no window | Every file of the kinds in `formats/` read, and a page of each kind in the data viewer looked at |
| December 2026 | English 1.0 | Linux, a virtual display, the graphics card's work done by the processor (llvmpipe) | `reluva-tool xwing play -gpu`: the menus and the first mission's hangar and launch at one to four times the size, smoothed and not, at 4:3, 16:9, 16:10 and 21:9, and a skirmish at 16:9; with no driver, the game's own renderer |
| December 2026 | English 1.0 | Linux, no window | Two copies by `reluva-tool xwing play -net`: one hosted, the other joined, and both flew a skirmish of a minute to the same scores ([systems/multiplayer.md](systems/multiplayer.md#sources-and-checks)) |
| December 2026 | English 1.0 | Linux, no window | Four copies the same way: a skirmish of a minute to the same scores at all four, on a good connection and on two poor ones (`-poor`); one player and then the host stopped in flight; and three at the start of a race |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing play` at each of the campaign's 53 missions, by a pilot made to stand there: every one launched and flew for about half a minute, and its pictures were looked at |
| December 2026 | English 1.0 | Linux, no window | The same, with copies of the missions changed so that their goals are met at once: each of the 53 won, debriefed, and followed by the next, with the movies and medals between battles, to the end of the campaign. Mission 20's enemies were made friends too, to leave it without a penalty. Not checked: the real goals met by flying |
| December 2026 | English 1.0 | Linux, a virtual display, llvmpipe | Missions 0 to 9 started beside a recording of the original ([Against a recording](#against-a-recording)); the first mission's hangar or launch at all six of the game's sizes, by the software renderer and by Direct3D |
