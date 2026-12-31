# Star Wars: Knights of the Old Republic

Game id `kotor`, on the [Odyssey engine](../../README.md). Its own code,
in `src/engines/odyssey/kotor/`, so far recognises it, imports it from
its CDs, checks its files, and finds a resource as its program does.

## Releases

| Release | Recognised by | State |
|---|---|---|
| US 1.0, Windows, four CDs (BioWare, LucasArts, 2003) | `swkotor.exe`, `chitin.key` and `dialog.tlk`, each by its size and the MD5 of its first 5,000 bytes ([files.md](formats/files.md#which-files-tell-the-release-apart)) | Recognised, imported from its CDs' files, its files verified; not playable yet. The release these pages were worked out from |
| The 1.03 patch, the digital releases (GOG, Steam), other languages' | The same three files by their names alone, as an unknown release, of no version or language | No copy checked; the patch can't be added |

## Where it stands

Recognised and imported, not played yet: Start plays the logos and shows the main menu, whose New Game (character creation, to the Endar Spire's loading screen), Options and Quit work.
Its archives, tables, strings and GFF structures are read, and a
resource is found in the order the program finds it, with its aliases,
texture packs and modules; each was checked over every file of the
install ([resources.md](formats/resources.md#in-reluva)). Its textures,
models, walkmeshes, layouts, sounds and films are read too, and the data
viewer shows them, every module's area among them
([the engine's page](../../README.md#using-it)). An import from
the four CDs' files gives the install, file for file
([files.md](formats/files.md#in-reluva)). The plan is in
[PLAN.md](PLAN.md).

## Using it

- **Add Game** takes a folder the game's setup installed it to.
- **Import Game...** takes disc 1, the CD or a copy of its files: pick
  the folder holding `data1.hdr`. It then waits for discs 2 to 4, each
  added with *Add Other Disc...*, and copies the 15,459 files setup
  installs, 3.7 GB. A CD's image isn't read yet: copy its files out
  first. Each file is unpacked whole before it's written, so the import
  needs about 1.3 GB of memory for `data/models.bif` (954 MB).
- **In the library** it has its details, the program's icon, and under
  *Manual and Documents* the manual, the readme and the troubleshooting
  guide from the install's `docs` folder. *Verify Game Files* checks the
  release's three files, each BIF the key names, what start-up opens,
  both RIMs of each module, and every archive in `modules`, `rims`,
  `lips` and `TexturePacks`, each resource read back; for the US 1.0,
  that none of those folders has fewer archives than the release.
- **Not offered yet:** Continue Game, pause, the frame cap and Game
  Controls, as there's nothing to play; the 1.03 patch. Reluva writes
  nothing of the game's yet, so it has no saves to back up.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [formats/files.md](formats/files.md) | What the CDs and the install hold, and what the game would write |
| [formats/resources.md](formats/resources.md) | Resources: their names, types and where they lie |
| [formats/key.md](formats/key.md) | The key and its BIF archives |
| [formats/erf.md](formats/erf.md) | ERF and MOD archives: the texture packs and the lip-sync |
| [formats/rim.md](formats/rim.md) | RIM archives: the modules and what every area shares |
| [formats/tlk.md](formats/tlk.md) | The string table, `dialog.tlk` |
| [formats/gff.md](formats/gff.md) | GFF structures: areas, objects, creatures, conversations, the menus' layouts |
| [formats/2da.md](formats/2da.md) | The rules' tables |
| [formats/ncs.md](formats/ncs.md) | Compiled scripts, and the sources beside them |
| [formats/lip.md](formats/lip.md) | Lip-sync |
| [formats/ssf.md](formats/ssf.md) | Sound sets: each creature's cries |
| [formats/dlg.md](formats/dlg.md) | Conversations: their lines, the links between them with their scripts, and where they start |
| [formats/jrl.md](formats/jrl.md) | The journal: the quests and the states each may be at |
| [formats/ltr.md](formats/ltr.md) | The letter tables random names are made from |
| [formats/tpc.md](formats/tpc.md) | Textures, the world's three packs, and the TGA pictures |
| [formats/txi.md](formats/txi.md) | Texture settings, and the fonts' glyphs |
| [formats/gui.md](formats/gui.md) | Menu layouts: their controls, borders and text, which the main menu takes for a window's size, and where a panel goes |
| [formats/mdl.md](formats/mdl.md) | Models and their animations |
| [formats/bwm.md](formats/bwm.md) | Walkmeshes, for areas, doors and placeables |
| [formats/lyt.md](formats/lyt.md) | Room layouts |
| [formats/vis.md](formats/vis.md) | Which rooms can be seen from which |
| [formats/sounds.md](formats/sounds.md) | Voices, music and sounds, and the three forms their files take |
| [formats/movies.md](formats/movies.md) | The Bink films |
| [systems/drawing.md](systems/drawing.md) | How the game draws: its GPU programs, cube maps, fog and shadows |
| [systems/scripts.md](systems/scripts.md) | The script machine, and how a save holds a script's held code |
| [systems/objects.md](systems/objects.md) | A module's objects: what its IFO, ARE and GIT place, and the scripts they name |
| [systems/controls.md](systems/controls.md) | The controls: `keymap.2da`'s actions, their keys in `swkotor.ini`, and how they meet the launcher's Game Controls |
| [systems/tutorials.md](systems/tutorials.md) | Tutorial windows, and the message box they're drawn in |
| [systems/names.md](systems/names.md) | Random names, a letter at a time from the LTR files |
| [systems/loading.md](systems/loading.md) | The loading screen: its area's picture, its hints, and the new game's first module |
| [systems/chargen.md](systems/chargen.md) | Character creation: the classes, the abilities' points, the skills, the feats, and the screens from New Game to Play |
| [systems/options.md](systems/options.md) | The options: what `swkotor.ini` keeps, and the Options menu's screens that set them |
| [systems/menus.md](systems/menus.md) | The start: the window's size, the logos, and the main menu with its model, music and pointer |
| [systems/creatures.md](systems/creatures.md) | How creatures look: their body, texture and head from `appearance.2da`, and the player's from their portrait and class |
| [systems/sounds.md](systems/sounds.md) | An area's sounds: its music, its ambient loop, and the sounds its GIT places |
| [systems/triggers.md](systems/triggers.md) | Triggers: outlines whose scripts run as a creature crosses them |
| [systems/conversations.md](systems/conversations.md) | Conversations: how one starts, the lines and replies its scripts let through, and its end |
| [systems/journal.md](systems/journal.md) | The journal: the quests' states, set by scripts and conversations |
| [systems/doors.md](systems/doors.md) | Doors: clicked, run to and opened, their animations and walkmeshes |
| [systems/moving.md](systems/moving.md) | Moving in an area: the move rates, the path points, and the player kept on the walkmesh |
| [systems/camera.md](systems/camera.md) | The camera in an area: the camera styles, and where it stands behind the player |
| [systems/party.md](systems/party.md) | The party: who can join, the members chosen, and their following the player |
| [systems/interface.md](systems/interface.md) | The main interface: its layout by the window, the party's portraits, the menus' buttons and the actions |
| [systems/items.md](systems/items.md) | Items' icons by their base item, containers and the container screen |
| [systems/menus.md](systems/menus.md) | The in-game menus: their row of tabs, the map with its notes, and the inventory |
| [systems/equipment.md](systems/equipment.md) | Equipment: the slots, which items go in them, the screen, and body armour's look |
| [systems/animations.md](systems/animations.md) | Animations scripts play: the numbers' names for creatures and placeables, and how long each plays |
| [systems/placeables.md](systems/placeables.md) | Placeables' animations: their rests, the changes between them, and containers opening |
| [systems/modules.md](systems/modules.md) | Modules kept as they were left, by `modulesave.2da`, and save groups dropped |
| [systems/routines.md](systems/routines.md) | The routines scripts call, objects' variables and actions, and a module's start |
| [PLAN.md](PLAN.md) | The plan, its phases and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, the program and its protection, and the tools |
| [research/](research/) | Working notes: [how the program finds a resource](research/search-order.md) |

## Terms

- **Resref:** a resource's name, up to 16 characters, which with its
  type finds it in the key, an archive or a folder
  ([resources.md](formats/resources.md)).
- **Strref:** a string's number in `dialog.tlk`
  ([tlk.md](formats/tlk.md)).
- **Module:** an area and what's in it, a pair of RIM archives in
  `modules/` ([rim.md](formats/rim.md)).
- **Routine:** a function of the program's that scripts call by its
  number ([ncs.md](formats/ncs.md)).
