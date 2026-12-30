# Mysteries of the Sith: testing

## Automated checks

### Unit tests

The engine's, shared with Jedi Knight ([../jk/TESTING.md](../jk/TESTING.md)),
check this game too:

| Suite | What it checks |
|---|---|
| `sith.unit.detection` | Its install recognised by its program and archives |
| `sith.unit.folders` | Its CD and Jedi Knight's CD 2 told apart by their markers, as its CDs 1 and 2; found for its install |
| `sith.unit.import` | Imported from its CD's image (a cue sheet, a raw data track and an audio track built in the test), Jedi Knight's CD 2 added with *Add Other Disc...*; what's made recognised, its CDs and music found |
| `common.unit.files` | Disc images read: ISO 9660 on a raw track through a cue sheet and on an `.iso` |
| `common.unit.video` (smush) | A SMUSH file built in the test: runs and a table of averages, blocks moved, filled and averaged, a palette fade, sound split across chunks, a subtitle |
| `sith.unit.levels` (coloured light) | Surfaces with four lights a corner |
| `sith.unit.render` (coloured light) | A polygon lit by colour: each channel of the texel times the corners', made a byte, held at 1 |
| `sith.unit.formats`, `sith.unit.models` | Sound class numbers as the game reads them; an animation's lines after its nodes left alone |

### The basic engine test

The engine's, `sith.engine`, on Jedi Knight's files.

### The game-files test

`sith.mots.gamedata.*` (`tests/engines/sith/gamedata_mots.cmake`), with
`RELUVA_MOTS` naming an install as *Import Game...* makes it; records in
`tests/engines/sith/data/gamedata/mots-us-1.0/`:

| Step | What it checks |
|---|---|
| `release` | The release recognised, its CD and Jedi Knight's CD 2 found, its 13 music tracks and the 11 of Jedi Knight's CD 2 (both from the CDs' images; a CD 2 that is only its files has none) |
| `formats` | Every file in the archives decoded, each kind as a checksum; the two materials the game can't load either failing |
| `movies` | Every cut scene's frames, palettes, sound and subtitle numbers, as a checksum |
| `start` | The retail `JKM.EXE` run in the emulator from a new state for 30 seconds, the opening skipped, until it waits at *New Player*: its checks of Jedi Knight's CD 2 and its own (its `InstallData` written), the files it opens, its registry writes and debug output, as a checksum |
| `level` | The same with a player made (`mara`), *Single Player* and *New Game* clicked at set seconds, and `-skim`: the opening and the first level's cut scenes reached, the level ended by its cheat, and every file opened up to the second level, `s1l2_astcrust.jkl` |
| `wide` | The same into the first level in widescreen, 16:9, 854 by 480 (`-wide 854`, 50 seconds): the files opened up to it, that the view was widened, and the frames' sizes, 640 by 480 and 854 by 480 |
| `wide1610` | The same at 16:10, 768 by 480 (`-wide 768`) |
| `wide219` | The same at 21:9, 1120 by 480 (`-wide 1120`) |
| `widesw` | The same at 16:9 drawn by the game's own renderer in 8-bit colour; the three above through Direct3D (`-d3d`) |
| `content` | Mod profiles over the install (`sith content-check`): the files the game's Windows finds on C: with none, an empty profile and a test mod, against none; the mod's copy of a file the game reads from its archives, its patch to `JKM.EXE` applied as it loads and its script; a rival's file taken back from the release; the game run for 30 seconds as it starts, reading the mod's copy; safe mode as no profile; the install and mods unchanged |
| `translation` | The game's text exported for a pack (`translation-export -language fr`): its tables' checksums; exported again into the same pack; checked, and its English held up as its own translation: 0 problems |
| `translation-play` | A made-up pack's export and check (its letters the fonts lack, its lines too long), and the game run to New Player three times (`sith host -translation -png`): with no pack, the made-up pack and the English as its translation; the made-up screen must differ from the game's, the English's must be the game's |

Like Jedi Knight's, the host steps record only what a run decides
itself: past the level a step stops at, neither the levels and cut
scenes reached nor the debug output count, so a faster or slower machine
gives the same record (the four host steps, Jedi Knight's and these,
passed run side by side on four cores).

### What the automated checks don't cover

Beyond the first level, running the game: its cut scenes, levels and
music, saves, the graphics card and multiplayer, by hand with
`reluva-tool sith host`, and the whole episode skimmed with `-skim`
([Last checked](#last-checked)).

## A playthrough by hand

Not yet by a person. To skim the single-player episode unattended, from
an imported install whose save folder has a player:

```bash
reluva-tool sith host <install> -write <save folder> -seconds 1500 -skim -keys "25:esc,28:enter,31:click318x217,34:click295x108,38:enter,41:enter"
```

It skips the opening, picks the player, *Single Player*, *New Game* and
its *Ok*s; then in each level types `boinga` and, every half minute,
`gameover` ([README.md](README.md#its-cheats)), and skips each cut scene
after four seconds.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | US retail | Linux | The `content` step made and passed twice, from an install and the CD with Jedi Knight's CD 2 beside them (data tracks only, so `release` lists no music): 0 problems. `sith capture-check` with a copy of the install changed outside Reluva (its readme changed, a material added, an episode taken away, a cut scene copied from the CD): the readme and the material kept as a mod, the cut scene the game's own. The `start` step passed with that install too |
| November 2026 | US retail | Linux | *Widescreen* 16:10 and 21:9 with *3D Drawing* in software through `reluva`, from a new player: the menus 4:3 in the middle, then the first level drawn by the game's own renderer across the window, both gauges in its corners; `host -wide 768` and `-wide 1120` said the game's renderer drew, at 768 and 1120 by 480 |
| November 2026 | US retail | Linux | *Widescreen* 16:9 with *3D Drawing* in software through `reluva`, from a new player: the menus 4:3 in the middle, then the first level drawn by the game's own renderer across the window, both gauges in its corners. The `widesw` step made and passed again with the other widescreen steps |
| November 2026 | US retail | Linux | The cheats left: `freebird` (*Fly mode on*), `morelife` (*Heal*), `cartograph` (*All Map*) typed in the first level; `youarehere 0 0 0` moved Mara outside it, `quickzap 1` back to its start after walking; `makeitwork 1` and `40` ran, the game going on |
| November 2026 | US retail | Linux | *Level Select* through `reluva`: *Cutscenes* on the main menu, "(Debug)" on *Single Player*, opening *Choose Episode* with the game's four episodes; from a new player, the third level chosen through it by mouse clicks, *Asteroid Core*, started with its opening scene and played, its autosave written (`_JKAUTO_s1l3_astcore.jks`). Off, neither button |
| November 2026 | US retail | Linux | The scope's sight in widescreen: at 16:10, 16:9 and 21:9 (`-wide 768`, `854`, `1120`, the scope up through `diediedie` and `3` twice) 126 by 30 pixels in the screen's middle, as at 4:3; before, 167 by 30 at 16:9. The `wide` steps record the sight kept |
| November 2026 | US retail | Linux | Widescreen's loose ends. The whole episode at 16:9 (`host -wide 854 -skim`), its 14 levels to the finale, the 3D across the width and the gauges in their corners. The scope (`diediedie`, then `3` twice): at 16:9 and 4:3 the same field of view, 28.07°, and focal length, the 16:9 wider; its sight drawn wider. `-` and `=` change the view's size. *16:9* on the graphics card through `reluva`, as the other shapes. The cheats' messages: `gimmestuff`, `trixie`, `trainme`, `iamagod`, `diediedie`; `makeitwork` stops the game at 4:3 too |
| November 2026 | US retail | Linux | *Widescreen* in each of its shapes, 16:10, 16:9 and 21:9, through `reluva` on a virtual display (Xvfb, 1280x1024, llvmpipe), driven by `xdotool` from a new state: *New Player* typed and clicked through the menus at their place in each shape's window, into the first level. Jedi Knight and Mysteries of the Sith alike, in software in all three, on the graphics card at 16:10 and 21:9: the menus 4:3 in the middle, black beside them; in the level, at the view's size of 9, the 3D across the whole width and height of the window, both gauges whole and readable in its bottom corners, 21:9's too |
| November 2026 | US retail | Linux | Widescreen: `reluva-tool sith host -wide 854` into the first level: the view widened, the corridor at the start as tall as at 4:3 and wider; the registry file as before the run, but for widescreen's own view size. From the player's 5, the view at 9: the whole screen, the gauges in its corners. |
| November 2026 | US retail | Linux, the emulator by hand (`reluva-tool sith host`, changed for `JKM.EXE`) | The CD checks, the opening, the menus and the first level's start ([README.md](README.md#where-it-stands)) |
| November 2026 | US retail, from its CD's image | Linux, `reluva-tool import` with Jedi Knight's CD 2, then `reluva-tool sith host` on the import, its save folder new | Files the same as the install's; 13 music tracks found; on its first start both CD checks passed without a request, the opening, a new game's cut scene, and play in the first level with its music asked for |
| November 2026 | US retail, from its CD's image | Linux, `reluva-tool sith host` | A game saved from the in-game menu, listed and loaded; *Setup*'s settings saved when stopped; `-everyframe -fps 100`, the world moved about twice as often; `-d3d -gpu`, 154 scenes matching; two copies with `-net`, one hosting *Kill The Fool With The Ysalamiri*, the other joining with its own character, each seeing the other in the level |
| November 2026 | US retail, from its CD's image | Linux, `reluva-tool sith host -skim` from *New Game*, in software at the game's own rate | The whole single-player episode in 25 minutes: its 14 levels in order (`s1l1_rebelbase.jkl` to `s5l4_lowersith.jkl`, both halves of Katraasii), each loaded, drawn and played a few seconds; all 23 of the CD's cut scenes started where the game plays them (the opening, each level's opening and closing scenes from inside the level, the finale); the credits run to their end; nothing stopped, no message box, no Windows call without a stand-in |
| November 2026 | US retail, from its CD's image | Linux, `sith host` with a player's `fullsubtitles 1`, `takemeto 12` and `gameover` typed | The subtitles of `S1L1ECS.SAN` and `S5L3ECS.SAN` as the game shows them, against the viewer's: the same pixels below the picture, one line and two |
| November 2026 | US retail, from its CD's image | Linux, `reluva-tool sith movies -all`, `sith page`, and frames from `sith host` | Every cut scene decoded with its sound; the opening's frames against the game's own, the same pixels ([smush.md](../../../../common/video/smush.md#sources-and-checks)); a frame on the Cut Scenes page the same as the prototype's, with its subtitle; the first level drawn from the player's start |
| November 2026 | US retail, from its CD's image | Linux, `sith host -d3d -gpu` and `sith page` | A Direct3D scene of the first level captured from the game: its corners' vertex colours the level's red, green and blue times 255; the viewer's Levels page drawing the level so, beside the game's frame |
| December 2026 | US retail | Linux | The `translation` and `translation-play` steps made and passed (T19), on the install with the CD and Jedi Knight's CD 2 beside it: 2,243 lines in 7 tables; its English as its own translation with one problem, the `~` its large fonts lack; the New Player screen with a made-up pack not the game's, with the English the game's |
