# Star Trek: Legacy: public sources

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, published: read on the web in December 2026, from the page each fact gives by its
URL. ModDB, GameSpot, PCGamingWiki, MobyGames, TrueAchievements, GameRevolution and Nexus Mods
refused automated reading, so what comes from them is from search engines' summaries, to be read
again by a person; the Internet Archive, and with it Bethesda's old pages, couldn't be reached.
Marked *(confirmed)*: read from the game's files, the patches, or the Mission Editor's listing
and licence, by a reader written for this look, run over every file concerned; *(from the
code)*: what `Legacy.exe` or `NetworkManager.dll` of 1.0 holds.

## Releases and publishers

Developed by Mad Doc Software; published by Bethesda Softworks, and in Europe by Ubisoft
([Worthplaying](https://worthplaying.com/article/2006/10/24/news/37254-ubisoft-brings-bethesdas-star-trek-titles-to-europe)).

| Platform and region | Date | Source |
|---|---|---|
| PC, North America | 5 December 2006; TrekCore's FAQ says 8 December | [Wikipedia](https://en.wikipedia.org/wiki/Star_Trek:_Legacy), [TrekCore FAQ](https://gaming.trekcore.com/legacy/faq.html) |
| PC, Australasia | 14 December 2006 | Wikipedia |
| PC, Europe | 22 December 2006; the UK 20 December; Germany 21 December, by Ubisoft | Wikipedia, [TrekCore](https://gaming.trekcore.com/legacy/), [PC Games](https://www.pcgames.de/Star-Trek-Legacy-Spiel-34883/) |
| Xbox 360 | North America 15 December, Europe 22 December 2006 | Wikipedia, TrekCore |

It asks for XP SP2, DirectX 9.0c, a 2.66 GHz Pentium 4, 512 MB and pixel shader 1.4 (TrekCore
FAQ; `Readme.txt`, which calls the copy studied retail release 1.0) *(confirmed)*.

## The patches

Both are on [TrekCore's downloads page](https://gaming.trekcore.com/legacy/downloads.html);
their files and cabinets are in [disc-and-install.md](disc-and-install.md#the-patches).

- **1.1**, 8 December 2006, fixing GameSpy multiplayer problems
  ([Shacknews](https://shacknews.com/article/44950/star-trek-legacy-11-patch)); no fuller list
  was found, and it doesn't fit the Direct2Drive install
  ([PC Games](https://www.pcgames.de/Star-Trek-Legacy-Spiel-34883/Downloads/Zweiter-Patch-zu-Star-Trek-Legacy-online-557022/)).
  `STL_patch_v1.1.exe` (SHA-1 2525867c6d3c028f95cc9d3d3fdcad231eeeafb5) replaces `Legacy.exe`,
  `Input.map` and five interface files *(confirmed)*.
- **1.2**, announced on 10 and 11 February 2007
  ([Worthplaying](https://worthplaying.com/article/2007/2/10/news/39692-star-trek-legacy-v12-patch-available-now/),
  [Shacknews](https://www.shacknews.com/article/45698/star-trek-legacy-patch-12)).
  `STLegacyv1.2.exe` (SHA-1 d0957e6013970a996d6833d4cafa09d3c025fc43) holds 1.1's files,
  `NetworkManager.dll` and six effects. Its notes, dated 9 February 2007, list 15 multiplayer
  and 8 general fixes: networking, losses of sync (one from repairs ordered on the strategic
  map), GameSpy's screens, `Input.map`, cameras, mouse lag, sticking keys, crashes
  *(confirmed)*.
- The version resource reads 1.0 and 43.0.0.0 in all three releases, and 1.1's and 1.2's
  `Legacy.exe` are the same size: only a hash tells them apart *(confirmed)*.
- A 62.6 MB "game update" 1.2 of 23 February 2007
  ([gamepressure](https://www.gamepressure.com/download/star-trek-legacy-v12-download-patch/z4396b))
  is perhaps the download edition's *(guessed)*. A "1.3" is unofficial, in user comments only
  ([MyAbandonware](https://www.myabandonware.com/game/star-trek-legacy-cot)).

## Editions

- **No store sells it.** Never on Steam or GOG (only a
  [wish-list entry](https://www.gog.com/dreamlist/game/star-trek-legacy)); Direct2Drive sold a
  download edition (PC Games, in [The patches](#the-patches)).
- **German**, by Ubisoft: not at hand, and no other language was found
  ([disc-and-install.md](disc-and-install.md#editions-not-seen)).
- **Xbox 360**: a demo only for it, and no mods (TrekCore FAQ); played with the pad, its
  collisions turn a ship aside where the PC's bounce it (Wikipedia); it doesn't run on later
  Xboxes ([TrueAchievements](https://www.trueachievements.com/game/Star-Trek-Legacy)). The PC
  install carries its compiled effects ([graphics.md](graphics.md#effects)).

## Engine lineage and middleware

| Fact | Source | Confidence |
|---|---|---|
| The 3D engine is Mad3D: an error string names it, 33 source paths run under `Mad3D`, the models' magic is `Mad3D_SW` | Legacy.exe 0x6b5b40, 0x6d5108; [graphics.md](graphics.md#models) | from the code |
| Empire Earth II's engine had the Mad3D name too; GameSpot reported a new engine for Legacy | [ModDB](https://www.moddb.com/company/rockstar-new-england-mad-doc-software), [GameSpot](https://gamespot.com/articles/star-trek-legacy-e3-2006-preshow-report/1100-6150759/) | published |
| Mad Doc's Empire Earth II library is linked in: a string names EE2; 35 paths run under `lib` (`core`, `database`, `dstruct`, `filesys`, `input`, `LDb`, `parser`, `profile`, `System`); strings name `LConfig`, `LDatabase`, `LFileSystem` | Legacy.exe 0x6edf74, 0x6ec334, 0x6eca94 | from the code |
| Mad Doc was founded in 1999 by Ian Lane Davis, from Activision (Dark Reign, Battlezone, Armada); its first game was Armada II (2001), on Activision's Storm3D | [GameSpot](https://www.gamespot.com/reviews/star-trek-armada-ii-review/1900-2827165/), [TrekCore](https://gaming.trekcore.com/armada/developmentdiary.html) | published |
| Armada's SOD models start with the 10 bytes `Storm3D_SW` and a float version, 1.6 to 1.93; u16 node types, 3 x 4 transforms, u16-length strings | [stau](https://github.com/elenterius/stau) (MIT) | published |
| Of 1,203 `.m3d` files, 1,155 are `Mad3D_SW` (1.93 to 2.06), 33 `Storm3D_SW` (1.6 to 1.93, SOD's range), 15 `StarTrekDB` (1.0 to 1.4); `Legacy.exe` holds the three magics side by side (0x6d94fc) *(from the code)*; so M3D descends from SOD *(inferred)* | the install's `M3D` | confirmed |
| ODF object files with parents and `.aip` AI plans come from Battlezone and Armada | stau's ODF parser; [data-files.md](data-files.md) | published for Armada, inferred for Legacy |
| `gamespy.cfg` (852 bytes) lists GameSpy's hosts, and Activision's Armada II hosts as an alternative | the install | confirmed |
| GameSpy's SDK is in `NetworkManager.dll`: a path `InterfaceGameSpy.cpp`, GameSpy's host names, its version check | NetworkManager.dll 0x100427b0, 0x10042c8c, 0x10042e5c | from the code |
| Middleware: Bink, Direct3D 9 and `d3dx9_27.dll`, DirectInput 8, DirectSound, zlib 1.2.1, minizip 1.01, an Ogg Vorbis decoder, the Visual C++ 7.1 runtime; no Havok, PhysX, Miles, FMOD, Gamebryo or Lua; `xinput9_1_0.dll` ships, but `Legacy.exe` never names XInput, in ASCII or UTF-16 | imports; Legacy.exe 0x6f37f8, 0x6f0c48 ([program.md](program.md)) | from the code |

## The mission editor

Bethesda released the Legacy Mission Editor on 13 August 2007
([Worthplaying](https://worthplaying.com/article/2007/8/13/news/44207)); TrekCore mirrors it as
`LegacyMissionEditor.zip` ([downloads](https://gaming.trekcore.com/legacy/downloads.html)):
885,978 bytes, SHA-1 7f77dfcd4e6ac67417e274c6fcd007ab4005ba31.

### What the package holds

By its listing: the C++ headers the missions were built against, among them one for the
`ScriptInterface` class; the sources of most of the shipped missions, with their projects and the
tools that turn them into C++; the C# source of the editor; and the licence *(confirmed)*.

### Its licence

In short, from the package's licence *(confirmed)*: the editor and what is made with it are for
personal, non-commercial use with the game; they, and Bethesda's other downloads, remain the
copyrighted property of Bethesda and its licensors; nothing may be sold or distributed
commercially without consent; what is made may be given away free only to others who bought the
game, with CBS's trademark notice; and the game's own licence applies as well. Modders call it
open source (Muldrf's readme,
[ModDB](https://www.moddb.com/mods/the-ultimate-universe/downloads/muldrfs-modified-legacy-mission-editor-105)),
but no right to copy or pass it on is given. Nor is it leaked: the rights holder published it.

The game's licence (`license-enus.rtf`) forbids reverse engineering, and its section 12 gives
the same terms to a level editor it says is on the DVD *(confirmed)*. No such program is on the
DVD or in the install: the map editor is inside `Legacy.exe` (`ui/editor.xml`; the string
`unsupportedextension_mapedit` at Legacy.exe 0x6b5330) *(seen, not traced)*. Reluva reverse
engineers where local law allows it for interoperability
([CONTRIBUTING.md](../../../../CONTRIBUTING.md)).

### What Reluva does with it

Nothing: it isn't read, neither its headers nor its missions' sources, as Elite Force's plan
does with Raven's published game source, whose licence also restricts it
([PLAN.md](../PLAN.md#decisions)). Whether its headers could be read as published documentation
of the missions' interface, as Microsoft's SDK headers are for DirectX, is the project owner's
decision. The interface is worked out from `Legacy.exe` and the mission DLLs
([missions.md](missions.md)).

### What was opened

Before that was decided: the package's file listing (names and sizes), one mission's two project
files, the licence, and a count of the leading keyword of each line of that mission's script and
rules sources. The headers weren't opened, and no source was read past that count. Nothing from
inside the package is used in these notes, and no copy of it was kept.

## Community tools

| Tool | What it is | Licence | Use under Reluva |
|---|---|---|---|
| Muldrf's Modified Legacy Mission Editor ([1.04b](https://www.moddb.com/company/chris-jones-gaming/downloads/muldrfs-modified-legacy-mission-editor-104b), [1.05](https://www.moddb.com/mods/the-ultimate-universe/downloads/muldrfs-modified-legacy-mission-editor-105)) | Bethesda's editor changed, with its C# source; missions built with Visual C++ 2008 Express | Bethesda's, being derived | Not read, as Bethesda's package isn't |
| Muldrf's Legacy Mod Tools Suite ([2k](https://www.moddb.com/company/chris-jones-gaming/downloads/muldrfs-legacy-mod-tools-suite-release-2k), [2l](https://www.moddb.com/mods/the-ultimate-universe/downloads/muldrfs-legacy-mod-tools-suite-release-2l)) | A hardpoint and joint tool, ODF lookup and bulk edits, a mod packager, the editor 1.05; text from Bethesda's former editor wiki | Not stated; free programs | Readmes as published descriptions; the tools aren't studied |
| The Hierarchy, Joint and Hardpoint Tool ([ModDB](https://www.moddb.com/games/star-trek-armada-i/downloads/hierarchy-tool-for-armada-1-2-fleetops-legacy)); an M3D exporter ([2021 guide](https://www.moddb.com/features/a-guide-to-owning-modding-and-enjoying-star-trek-legacy-in-2021)) | MilkShape 3D plugins, the first for Armada, Armada II, Fleet Ops and Legacy | Not stated | Description only: Armada's and Legacy's models share a tree of hardpoints and joints *(inferred)* |
| The Aftermath's map editor tutorials ([ModDB](https://www.moddb.com/mods/star-trek-legacy-the-aftermath/downloads/stl-the-aftermath-map-editor-tutorial-pre-releas)); Battalia Requiem's mission tools | Maps and missions, in the editor built into the game | Not stated | Description only |
| [stau](https://github.com/elenterius/stau) | Python: Armada's SOD read and written (1.6 to 1.93), Armada's ODFs merged with their parents; cites a Storm3D SOD specification 1.8 by Steve Williams | MIT | A guide to the SOD family ([PLAN.md](../PLAN.md#decisions)); each fact checked on Legacy's files; no code taken |

No M3D viewer with source, `db.pak` extractor, QuickBMS script or open reimplementation was
found.

## Mods

Ultimate Universe (Chris Jones Gaming: over 450 ships, a "Historical Battles" mode), The
Aftermath, Legendary Generations and Battalia Requiem
([UU](https://www.moddb.com/mods/the-ultimate-universe),
[UU 2.2](https://www.moddb.com/features/ultimate-universe-22-build-2-readme),
[The Aftermath](https://www.moddb.com/mods/star-trek-legacy-the-aftermath)) ship their own ODFs
(ships as `f_<class>.odf`, the 2021 guide), models, maps and compiled mission DLLs.

## Mechanics as published

### The campaign

15 missions, five to an era, by `campaign/Legacy/Legacy.xml` and `LabelMap_EN.xml`
*(confirmed)*; eras and captains from TrekCore's
[synopsis](https://gaming.trekcore.com/legacy/storysynopsis.html) and a
[walkthrough](https://www.cyberly.org/game-cheats/pc-walkthroughs/star-trek-legacy.html).

| Era | Missions |
|---|---|
| Enterprise (Archer; Romulans) | `STL12` Those in Need, `STL13` Breakwater, `STL14` Be My Shepherd, `STL15` Poisoned Well, `STL16` Stirring the Hive |
| The original series and films (Kirk; Klingons) | `STL21TheSqueeze` The Squeeze, `STL22` Behind Enemy Lines, `STL23` Firestorm, `STL24` At the Gates, `STL25Fulg` Omega |
| The Next Generation (Picard, Sisko; the Borg) | `STL31` Revelations, `STL32` Ambush, `STL33` Anger and Mercy, `STL34` Generals, `STL35` Logical Conclusions |

Seven missions an era were planned, and cut when the game was hurried (TrekCore's synopsis);
`sol/` has four `STL` maps with no mission DLL (`STL11`, `STL17`, `STL24Nowhere`, `STL27`)
*(confirmed)*, perhaps cut ones *(guessed)*. The story is told in still-picture cinematics
([TrekCore interview](https://gaming.trekcore.com/specials/bethesdainterview.html)). There's no
saving inside a mission; a saved game starts one over (Wikipedia;
[Hexus](https://hexus.net/gaming/reviews/xbox-360/7511-star-trek-legacy-review-xbox-360/?page=3)).

### Play

- Federation, Klingon, Romulan and Borg: the campaign is the Federation's; skirmish and
  multiplayer allow any faction in any era (Wikipedia, TrekCore FAQ). Over 60 ships
  ([GameSpot](https://www.gamespot.com/articles/e3-06-star-trek-legacy-impressions/1100-6150762/),
  [GamesFirst](https://gamesfirst.com/articles/2006/e3-preview-of-star-trek-legacy/)).
- A fleet of one to four ships, flown one at a time (Wikipedia). Command points won in a mission
  buy ships and upgrades; a lost ship is gone (TrekCore FAQ, GamesFirst, the walkthrough).
- `Readme.txt` section 1.6 corrects the manual: ship groups on Shift and a number, energy held
  on E, subsystem targeting on Shift+T, the scoreboard on B, two pad buttons unsupported
  *(confirmed)*. Cameras: battle, padlock, free, target lock (the 1.2 notes) *(confirmed)*; a 2D
  tactical map for orders and warps; ships pitch, yaw and thrust in a flattened space
  (Wikipedia), with controls made for the pad (TrekCore FAQ).
- One pool of power feeds shields, engines and weapons (GameSpot, GamesFirst). Phasers do more
  to shields, torpedoes to hulls; where a ship is hit matters (GamesFirst, before release, and
  the walkthrough). Each system takes damage and is repaired by hand
  ([Worthplaying](https://worthplaying.com/article/2007/6/21/reviews/42913-xbox-360-review-star-trek-legacy/)).
  Nebulae drop shields and blind sensors; destroyers tow, scouts scan and rescue, some ships
  cloak (the walkthrough, GamesFirst).

### Modes and multiplayer limits

- Skirmish: deathmatch, alone or in teams, and co-op wave, where players and up to six other
  fleets hold a station against waves (Wikipedia;
  [Giant Bomb](https://giantbomb.com/wiki/Games/Star_Trek_Legacy)); `missions/CoopWaveS.dsl` in
  1.0 *(confirmed)*. `Legacy.exe` names `DeathMatch`, `CoopWave`, `PLANET_CAPTURE` and
  `GameTypeCaptureTheFlag` *(from the code)*. `sol/` holds 19 `STL`, 22 `mp`, 9 `pc` (planet
  capture *(guessed)*), 8 `dm` and 8 other maps *(confirmed)*.
- Online: four players and 16 ships at most, eight players planned (TrekCore FAQ;
  [LAN gaming list](https://lan-gaming.codeberg.page/games/star-trek-legacy)); no co-op story
  (the 360 review). 13 server-list keys such as `stl_era`, `stl_commandpoints`, `stl_fleetsize`
  and `stl_crc` (NetworkManager.dll from 0x100429c4) *(from the code)*.

## Multiplayer services

GameSpy's hosted services ended on 31 May 2014
([Tom's Hardware](https://www.tomshardware.com/news/gamespy-software-pc-gaming-multiplayer-closing,26458.html)).
OpenSpy, which stood in for it, closed its public servers around 10 December 2026 and goes on as
code to run oneself ([Outsider Gaming](https://outsidergaming.com/openspy-shutdown/), one
source); whether it served Legacy wasn't found. Such services take a game's GameSpy host names
([a guide](https://t3r6.github.io/pkdocs/guides/multiplayer/gamespy-openspy)); Legacy's are in
`gamespy.cfg`. The [plan](../PLAN.md#phases) has copies of Reluva play each other over its own
protocol and [meeting server](../../../common/meeting-server.md), speaking neither GameSpy nor
DirectPlay 8; Reluva's DirectPlay stand-in is DirectPlay 3
([dplay.md](../../../common/x86/dplay.md)).

## Leaks to avoid

None was found for Legacy, Mad3D, Storm3D or Empire Earth II, searching for each one's source
and a leak; the only source-like material is the Mission Editor's package, published by the
rights holder ([The mission editor](#the-mission-editor)). Dark Reign 2's "open source" release
of 2012 (Pandemic's) was called an unauthorised leak by commenters: nothing of it is used.

## Other public documentation

The printed manual, scanned in TrekCore's
[gallery](https://gaming.trekcore.com/gallery/thumbnails.php?album=176), and TrekCore's videos
(E3 2006, trailers, four gameplay clips), to compare with what Reluva shows. Not found: the SOD
specification stau cites, and Bethesda's former editor wiki.

## Cases to document and test

- The Direct2Drive and German editions, as unknown releases; 1.1 doesn't fit Direct2Drive's.
- Mods' mission DLLs built by other compilers than the stock ones' Visual C++ 7.1 (the modified
  editor's is 2008) *(inferred)*.
- Mods' ODFs beside `db.pak`, which wins over loose files ([data-files.md](data-files.md)).
- The built-in map editor: unsupported at first.
- The Xbox 360's files (`.fxo`), which the PC never reads.
