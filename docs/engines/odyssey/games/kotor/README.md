# Star Wars: Knights of the Old Republic

Game id `kotor`, on the [Odyssey engine](../../README.md). Its own code
so far is how it finds a resource, in `src/engines/odyssey/kotor/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| US 1.0, Windows, four CDs (BioWare, LucasArts, 2003) | Nothing yet | The release these pages were worked out from ([files.md](formats/files.md)) |
| The 1.03 patch, and the digital releases (GOG, Steam) | Nothing yet | No copy checked |

## Where it stands

Not recognised or played yet. Its archives, tables, strings and GFF
structures are read, and a resource is found in the order the program
finds it, with its aliases, texture packs and modules; each was checked
over every file of the install
([resources.md](formats/resources.md#in-reluva)). The plan is in
[PLAN.md](PLAN.md).

## Using it

It can't be added to the launcher yet.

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
| [formats/ltr.md](formats/ltr.md) | The letter tables random names are made from |
| [formats/tpc.md](formats/tpc.md) | Textures, the world's three packs, and the TGA pictures |
| [formats/txi.md](formats/txi.md) | Texture settings, and the fonts' glyphs |
| [formats/mdl.md](formats/mdl.md) | Models and their animations |
| [formats/bwm.md](formats/bwm.md) | Walkmeshes, for areas, doors and placeables |
| [formats/lyt.md](formats/lyt.md) | Room layouts |
| [formats/vis.md](formats/vis.md) | Which rooms can be seen from which |
| [formats/sounds.md](formats/sounds.md) | Voices, music and sounds, and the three forms their files take |
| [formats/movies.md](formats/movies.md) | The Bink films |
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
