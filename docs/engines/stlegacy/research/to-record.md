# Star Trek: Legacy: what to record on the original

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

A list for a person with the game on Windows and a Direct3D 9 card, of
what only the original running can show: the effects' look, timings, the
cameras, sound, and the files the game writes. Reluva rewrites the effects
by hand and doesn't draw the game yet, so these are what its pages will be
checked against. Highest value first; an item done in part is still worth
sending.

**Have running:** a screen recorder with game sound, at the game's
resolution and 30 frames a second or more, that can show the frame rate
(OBS or the like; on Windows XP, Fraps); and lossless screenshots (PNG)
from the recorder, as Print Screen can give a black picture of a
full-screen game. One resolution for everything, 1024x768 if the card
offers it. Nothing else changed: no mods, no `myconfig.cfg` of your own,
no anti-aliasing or filtering forced in the card's driver.

**Conventions:** **[shot]** = a screenshot is enough; **[rec]** = needs a
recording (timing, motion or sound); **[file]** = a file to send. An
item's number is its section's, then its place in the section, then,
where it lists several things, the place of the one shown. Name each file
by that number, the level and, where an item asks for both, `hidden` or
`shown` for the interface (`<number>-<level>[-hidden|-shown].png`, as
`2.1.3-high-hidden.png` for view 3 of section 2's first item at High with
the interface hidden), and note the recording time of what each item asks
for. Addresses are `Legacy.exe` 1.0's, as in the other notes: they say
where a question comes from, and needn't be read to do the item. Send
everything to whoever asked for it, with a line on what each file is.
None of it goes into the repository: it is the game's pictures, sound
and data ([CONTRIBUTING.md](../../../../CONTRIBUTING.md)); what it shows
is written into these pages.

## 1. The machine and the release

- **The release** [file]: before the game is first started, a listing of
  the install with sizes, `dir /s /a-d "<install folder>" > before.txt`.
  `Legacy.exe` of 3,592,192 bytes is 1.0; of 3,584,000 bytes, 1.2 if
  `STLegacy_1.2_Notes.txt` is beside it (and `NetworkManager.dll` is
  278,528 bytes, not 335,872), else 1.1. Say which edition it is if
  not the English DVD (the German one, Direct2Drive's download).
  ([game-files.md](../systems/game-files.md#telling-releases-apart);
  a patched install also settles
  [UNCONFIRMED.md](../UNCONFIRMED.md#inferred))
- **The machine** [file]: `dxdiag /t dxdiag.txt`: Windows and its
  service pack, the processor, memory, the card, its driver and DirectX's
  version. Some effects fall back on cards without `ps_2_b` (shader model
  2.0b), and more on cards without shader model 2.0, so the card matters
  to every shot.
  ([graphics.md](graphics.md#effects))
- **The registry** [file]:
  `reg export "HKLM\SOFTWARE\Bethesda Softworks\Legacy" legacy.reg`
  (on 64-bit Windows,
  `HKLM\SOFTWARE\WOW6432Node\Bethesda Softworks\Legacy`): the key the
  program reads its language from, and makes if it's missing (0x478a40).
  On Windows Vista and later, also
  `HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\Bethesda Softworks\Legacy`
  (with `WOW6432Node\` after `SOFTWARE\` on 64-bit Windows) if it exists,
  as `virtualstore.reg`: where Windows puts what a program without a
  manifest writes under `HKLM` when it may not.
  ([game-files.md](../systems/game-files.md#where-the-game-looks))
- **The player's folder** [file]: whether `STLSave` exists in My
  Documents (Documents on Windows Vista and later) before the first
  start, and its listing if it does.
- **After the session** [file]: the listings again (`after.txt`), of the
  install, of `STLSave`, and on Windows Vista and later of
  `%LOCALAPPDATA%\VirtualStore`, where a game installed under
  `Program Files` writes what it puts beside itself: `Legacy.exe` has no
  manifest *(inferred)*. The registry again, as `legacy-after.reg` and
  `virtualstore-after.reg`.

## 2. The effects

Each effect picks a technique by Graphics Detail, under OPTIONS, VIDEO:
Low allows qualities up to 2, Medium and High 3, Very High 5 (0x567104).
Read from the effects, on a card that runs every technique *(inferred)*
([graphics.md](graphics.md#what-each-graphics-detail-picks)):

| Graphics Detail | What changes |
|---|---|
| Low against Medium | 17 effects: the hulls (no shadows, simpler bump and specular), `Cloaking`, `Corona`, `NebulaPrelight`, `planet_lava`, `SelfIllumination`, `TranswarpPortal`, `flatDiffuse`; `BinkConversion` (the movies) and `ScreenZoomMotionBlur` have nothing to draw at Low |
| Medium against High | no effect: what differs is elsewhere |
| High against Very High | `PlanetCapture` alone |

Shields, warp, nebulae, glow and bloom, the stars, damage and the
interface are the same at every level. A change takes effect at once
(0x56edc3) *(from the code)*; if the game asks for a restart, say so.

- **Four views at four levels** [shot]: each at Low, Medium, High and
  Very High, everything else at its default; views 2 to 4 once with the
  interface hidden (Alt+A) and once shown, the menu once:
  1. the main menu;
  2. the campaign's first mission, *Those in Need* (`STL12`), at the
     first moment you have control;
  3. a skirmish on Klothos, if offered, as it starts: its map,
     `sol/dmklothos.sol`, has a nebula and a sun;
  4. a skirmish on Cestus, if offered, as it starts: its map,
     `sol/pccestus.sol`, has a lava planet (`classd_lava`). Its file
     begins `pc`, as nine maps' do, against eight `dm` and 22 `mp`: say
     first which game types the skirmish screen offers, and which maps
     each lists, as `pc` may be planet capture's *(guessed)*. If Cestus
     isn't offered, Ikalia (`sol/dmikalia.sol`) has a lava planet too.

  A mission's start is the same each time, so start it again for each
  level if the view can't be held. ([graphics.md](graphics.md#effects))
- **Each effect at Low and at Very High** [rec, then a shot of its
  clearest frame]:
  - a Romulan or Klingon ship cloaking and decloaking (`Cloaking`);
  - shields hit by beams and by torpedoes (`ShieldBeam`, `ShieldBullet`);
  - a ship going to warp and arriving (`Warp`);
  - a Borg transwarp portal (`TranswarpPortal`);
  - a sun close up (`Corona`);
  - a nebula from outside and from inside (`Nebula`, `NebulaPrelight`);
  - a lava planet (`planet_lava`);
  - a ship badly damaged: fire, sparks and scorch marks (`Damaged`,
    `Decal`);
  - lit windows and engines against the dark, and bright lights' glow
    (`SelfIllumination`, `Glow`, and the five post-process effects of
    `Shaders/PostProcess/`: `ColorBrightPass`, `ColorBloomH`,
    `ColorBloomV`, `ColorGlowH`, `ColorGlowV`);
  - in planet capture, anything that changes between High and Very High
    (`PlanetCapture`; what it draws is *(guessed)*);
  - if the screen ever blurs as the camera zooms, when
    (`ScreenZoomMotionBlur`).
- **The menu's movie at Low** [rec]: the main menu at Low and at Medium.
  At Low the movies' colour conversion has no technique that draws
  (`BinkConversion`) *(inferred)*: whether the movie shows, and how.
- **The other VIDEO settings** [shot]: in view 2 at Very High, Self
  Shadowing on and off; Full Scene Anti-Aliasing 1X and 4X; Brightness at
  its lowest, its default and its highest.
- **The VIDEO screen** [shot]: each of its lists open, so the Display
  Modes offered on the card show.

## 3. Starting, the menu and the movies

- **From the shortcut to the menu** [rec]: the splash, the opening movies
  (legal, Zenimax, Paramount, GameSpy, Mad Doc) untouched, then the main
  menu with its movie and music for two minutes untouched: if a movie
  starts by itself (`cfg_AttractModeBinkName`, 0x6e3e28), after how long.
  ([sound-and-movies.md](sound-and-movies.md))
- **Skipping** [rec]: again, pressing Esc, then a mouse click, early in
  each movie: which can be skipped, and how soon (`IntroMovies.xml`'s
  `noSkipTime`).
- **Without the disc** [rec]: the game started with no disc in the drive.
  ([UNCONFIRMED.md](../UNCONFIRMED.md#read-from-the-code-not-seen-running))
- **A second copy** [rec]: the game started again while it runs: the
  first should be brought back and the second end (0x4678ee)
  *(from the code)*.
- **The menus** [rec]: each screen of the main menu and back, with its
  sounds.

## 4. The first mission, the cameras and the speed

- **Into Those in Need** [rec]: from the main menu: making the admiral's
  profile if it asks, the briefing, the loading screen, and the first ten
  minutes as a player meets them, with the frame rate shown. Note when
  the mission was chosen and when it could first be played.
  ([missions.md](missions.md))
- **The cameras** [rec]: each camera (battle, padlock, free, target lock):
  the key that chooses it, and moving it with the mouse and keys.
  ([public-sources.md](public-sources.md))
- **The speed** [rec]: the frame rate, as the recorder shows it, for a
  minute each: in the main menu, in Those in Need, and in a skirmish
  with as many fleets as the screen offers (say how many) on the largest
  map offered, after five minutes of fighting.
  These are the gate's measures, taken on the original.
  ([PLAN.md](../PLAN.md#the-gate))
- **Pause** [rec]: the Pause key, and what shows while paused.

## 5. Saves and the files the game writes

- **Saves** [file]: in Those in Need, whether the game offers a save at
  all (players report none in a mission, and the button shows only with a
  setting that is off by default); after it, the save the game makes
  between missions. Load the latest and record what it shows. After the
  session, the whole `STLSave` folder: saves,
  `Autosave.sav`, the picture each save may keep *(inferred)*, the
  profiles. ([missions.md](missions.md))
- **Settings** [file]: after a change in VIDEO and in SOUND, whichever
  of `myconfig.cfg`, `Settings.prf`, `Admiral.PRF`, `VOICE.PRF`,
  `shell.set` and `user.map` the listings of
  [section 1](#1-the-machine-and-the-release) show made or changed, from
  wherever they are. The program names all six; where it writes them
  isn't traced.
- **The game's own screenshot** [file]: if you have a game pad: pause
  and press the pad's first button. The game should say "Took screen shot" and
  write `Snapshot000.bmp` in the current folder (0x4d1b50, through pause's
  `UI_TAKE_SCREENSHOT` in `ui/controls.xml`) *(inferred)*. Alt+P, which
  `Input.map` binds for it, does nothing in this build (0x4d377a)
  *(from the code)*: try it once anyway.
  ([program.md](program.md#screenshots))

## 6. Network play, with two PCs

Only if two PCs with the game are at hand; one copy can't run twice on
one PC.

- **A LAN game** [rec]: a two-player skirmish to its end, from the
  multiplayer menu: the lobby, the start, the fighting, the end. One
  screen is enough.
- **The sync log** [file]: the program keeps a log of each network
  game's lockstep and writes it only when the game goes out of sync, as
  `Logs\SYNC_LOG_<n>_<user name>_(<month>_<day>)_(<hour>_<minute>)<second>.txt`
  and `Logs\SYNC_DUMP_….txt` (0x5bb070, 0x5bac80, 0x473660)
  *(from the code)*, in the current folder, which the shortcut makes the
  install *(inferred)*. Make an empty `Logs` folder there on both PCs
  first: the game doesn't make it *(inferred)*. If "This network game
  is out of sync" ever shows, send both PCs' `Logs` folders. Starting
  both with `-SYNC_LOG_TO_FILE` on the shortcut makes
  `logs\syncresults.txt` too, which 1.0 leaves empty (0x5bab72)
  *(from the code)*: send it if it isn't.
  ([program.md](program.md#the-sync-log))
- **Replay chapters** [file]: in the LAN game, Ctrl+R once. The game
  should say "Replay Chapter Created." (0x5b2432); send `STLSave`
  afterwards, and say whether its Load list shows anything as "Replay of
  -" (0x610031) *(from the code)*. How a replay is made isn't traced.
  ([program.md](program.md#replays))

## 7. The patches

- **On 1.2** [rec, file]: if you have 1.0 and 1.2, sections 3 and 4
  again on the other, with its listings: what the patches change is
  known by function, not by behaviour.
  ([program.md](program.md#what-the-patches-change))
