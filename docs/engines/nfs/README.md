# The Need for Speed engine

Engine id `nfs`, in `src/engines/nfs/`. It's meant for the family of
Electronic Arts' Need for Speed games that share NFS III's files (VIV
archives, FSH pictures, EA's audio): Need for Speed III: Hot Pursuit and
Need for Speed II SE. Each game's own code is in a folder of its own
(`nfs3/`, `nfs2se/`), the rest shared. It runs the retail game's own
executable in Reluva's x86 emulator, with
stand-ins for Windows, DirectX and the game's renderer and sound
interfaces; `reluva-viewer` has a data viewer of the games' files.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Need for Speed III: Hot Pursuit](games/nfs3/README.md) | `nfs3` | Electronic Arts, 1998 | Windows | US "Classics" CD (English) | Plays: the retail game hosted, every race type, single player and network; a data viewer of its files |
| [Need for Speed II SE](games/nfs2se/README.md) | `nfs2se` | Electronic Arts, 1997 | Windows | US CD (English and Spanish set-up) | Partial: the retail game hosted, its software and 3dfx programs, every race type, single player and two players over IPX, a serial link or a modem; no playthrough by hand recorded; a data viewer of its files |

## Where it stands

NFS III plays from its menus through every race type, single player and
over a network, its own executable run in the emulator; the data viewer
(`reluva-viewer`) shows every file kind it has. See the game's
[README](games/nfs3/README.md) and [PLAN.md](games/nfs3/PLAN.md).
NFS II SE plays the same way, its software program or its 3dfx one on
Reluva's Glide, single player and over a network, serial link or modem;
the data viewer shows its files. See its
[README](games/nfs2se/README.md) and [PLAN.md](games/nfs2se/PLAN.md).

## Using it

Add the game's install in the launcher (*Add Game...*), with a copy of
its CD's files in a folder beside it, of any name (NFS III's for the
music and movies; NFS II SE's for its tracks too): NFS III starts
straight into the game, NFS II SE too (or shows what was found of it,
without either of its programs). The data viewer is `reluva-viewer` (`reluva-viewer
<its name in the launcher>` or `reluva-viewer <the install>`); Esc leaves
it. The game's
[README](games/nfs3/README.md#using-it) has its keys, the viewer's pages
and the settings; NFS II SE's [README](games/nfs2se/README.md#using-it)
has what it needs.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [games/nfs3/](games/nfs3/README.md) | Need for Speed III: its formats, systems, plan, tests and how it was worked out |
| [games/nfs2se/](games/nfs2se/README.md) | Need for Speed II SE: its formats, plan, tests and how it was worked out |
| [formats/](formats/) | The formats both games read, a page each: [viv.md](formats/viv.md), [refpack.md](../../common/refpack.md), [fsh.md](formats/fsh.md), [text.md](formats/text.md), [ffn.md](formats/ffn.md), [bnk.md](formats/bnk.md), [mus.md](formats/mus.md) |

A page worked out from one game stays in its folder until the other is
found to share its format, then comes here
(docs/DOCUMENTATION_STANDARD.md).

## Code

| Path | What |
|---|---|
| `nfs.cpp` | The `MetaEngine` (detection, making an `Engine`) and the `Engine`: the Play page alone |
| `games.cpp`, `folders.cpp`, `game_files.cpp` | The games and their releases (and what tells each game's folders apart, `checkFolders`), finding the install's and the CD's files, a file in an archive |
| `formats/` | The files the games share: `.viv`, RefPack, `.fsh`, text, `.ffn`, `.col`, `.bnk`, `.mus` |
| `ui/` | The window's pages and running them (`runPages`), and the Play page, which shows the game and passes it the input |
| `pages/` | The data viewer, in `reluva-viewer` only: the folders found, pictures, text, sounds, movies, with the Play page and each game's own pages among them |
| `host/` | The retail games hosted: `GameHost` (Windows, DirectX, sound, input, the network, serial links), on which `nfs3.exe`, `nfs2sen.exe` and (on Reluva's Glide) `nfs2sea.exe` play; NFS III's THRASH calls and sound mixer stood in for in its own methods (`thrash.cpp`, `native_sound.cpp`), where its code is as expected |
| `nfs2se/` | NFS II SE's own, in `reluva::nfs::nfs2se`: its tracks, car models and programs found (`files.cpp`), its keys read from its `config.dat` (`controls.cpp`), its formats (`formats/`: `.trk`, `.col`, `.hrz`, `.can`, `.geo`, `.dct`), the host tool's road driver (`host/`), the viewer's Tracks, Cars and Movies pages (`pages/`), and the Status page, what was found of it (`status_page.cpp`), shown when neither of its programs is found |
| `nfs3/` | NFS III's own, in `reluva::nfs::nfs3`: its formats (`formats/`: `.fce`, `.frd`, `.hrz`, `.mad`), its tracks' particles and THRASH's frames on the GPU (`render/`), THRASH drawn natively (`host/`), and the viewer's Tracks and Cars pages (`pages/`) |
| `tools/` | `reluva-tool nfs` commands (`reluva-tool help nfs` lists them) |

## Tests

- `reluva-tests nfs` runs its unit tests and its engine test
  (`tests/engines/nfs/`).
- The game-files tests: `RELUVA_NFS3=<the install> ctest -L gamedata`,
  and `RELUVA_NFS2SE=<the install>` for NFS II SE's; see each game's
  TESTING.md ([NFS III](games/nfs3/TESTING.md),
  [NFS II SE](games/nfs2se/TESTING.md)) and
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).

## Terms

- **EA's formats:** RefPack (compression), SHPI (`.fsh` picture banks),
  BIGF (`.viv` archives), PT headers (`.bnk`), SCHl streams (`.mus`), MAD
  movies; this folder's [formats/](formats/) describes those both games
  read, NFS III's pages the MAD movies
  ([games/nfs3/formats/mad.md](games/nfs3/formats/mad.md)).
