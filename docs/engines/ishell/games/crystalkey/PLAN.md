# The Crystal Key: plan

## Goal

The English Windows release, version 1.1 (Earthlight Productions,
DreamCatcher Interactive, 1999, two CDs), imported once and played from
its own files with no CD swaps and no QuickTime: the logos and the intro,
the main menu, the five worlds with their puzzles and inventory, saving
and loading, the deaths, the ending and the credits.

### What the files show

From a first look at both CDs' images and an installed folder. Each fact
moves to its own page, with its source, in phase 1.

- **The game is an iShell title.** `The Crystal Key v11.exe` is Tribeworks'
  general runtime, with `Nutshell.dll`, `KERNEL.dll` and 15 plugins. The
  game itself is data: nothing in it is compiled for this game alone, as
  far as has been seen *(inferred)*.
- **The game's logic is plain text.** `Content/MEDIADB.DBB` holds 68 `.k`
  documents (1.9 MB), not encrypted, with random bytes between them.
  `MEDIADB.IN1` is their index, big-endian; `MEDIADB.IN2` is the same,
  little-endian. A prototype reads all 68.
- **The documents are declarative.** They are trees of elements (boxes,
  pictures, movies, sounds, fields, a panorama), each with events that run
  lists of commands on named variables ("cookies") and messages
  ("tokens"). They use about 80 classes, and no assignments or code of
  their own. The runtime's language (KEY) needn't be implemented.
- **The worlds are QuickTime VR 2 movies.** Five `.scene` files hold 273
  nodes, most of them cylindrical panoramas (JPEG, 768 x 2496, stored on
  their side, 88 degrees tall) with a hot spot picture of the same size
  (`smc` codec). World 1 and world 2 also have 26 object nodes. One
  panorama and its hot spots have been decoded and match.
- **Moves between nodes are in text tables** (`JUNG.TXT`, `PLATNEW.TXT`
  and others): from, to, the angles to leave and arrive at, and the movie.
- **Movies are QuickTime files:** Cinepak mostly; 125 files with Sorenson
  Video 1; a few of QuickTime RLE and one of Apple Video (`rpza`). Sound
  is IMA 4:1 or 16-bit PCM, and AIFF files. Pictures are PICT, some with
  JPEG, Cinepak, Sorenson, RLE or raw QuickTime data inside.
- **Saves are one text table,** `Content/gmsv.tab`: 10 slots of 75 named
  columns.
- **The files are split three ways.** The media is on the CDs, some of it
  copied to the install. The program, its cursors (`Scripts/`) and plugins
  are only in the install and inside `SETUP.EXE` (Setup Factory 5).
- **The CDs' names matter.** The documents use long names, which are in
  the CDs' Joliet volume; the ISO 9660 names are cut to 8.3. By the long
  names, 799 of the 826 files the documents and tables name are found. The
  other 27 look like the authors' leftovers *(inferred)*.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template
   (`cmake/NewEngine.cmake`, engine `ishell`, "iShell"), in the family
   layout with this game as `crystalkey`; the standard pages; the rows in
   the READMEs' tables; the facts above on their own pages.
2. **Shared readers,** each in `src/` with a page in `docs/common/` and
   unit tests on data made in code: Joliet names in the ISO 9660 reader;
   QuickTime files (plain and compressed headers, edit lists, chunk
   tables); `smc`, `rpza` and QuickTime RLE pictures; IMA 4:1 and AIFF
   sound; PICT pictures. The Cinepak, JPEG and inflate code is there
   already. These go first, as separate `common/` branches if wanted.
3. **Sorenson Video 1, with a gate:** a decoder of our own. Its code
   tables are the hard part (see Risks). Gate: every one of the 125 files
   decodes and looks right. Until it's met, such a movie is skipped to its
   end, so the later phases don't wait for it.
4. **Detection and import:** `kVariants` for version 1.1. *Import Game...*
   takes the installed folder and both CDs, as discs, folders or images,
   into one folder under their long names. `missingParts` asks for the CDs
   when only the install is added. Then `SETUP.EXE` unpacked, so that the
   CDs alone are enough.
5. **Documents and the data viewer:** the `MEDIADB` reader, the document
   parser, and `reluva-tool ishell` commands that list and extract
   documents, print a parsed one, check that every document parses and
   every command is known, and check every scene, movie and picture.
   Viewer pages for documents, panoramas with their hot spots, movies and
   pictures.
6. **The runtime:** elements drawn in order with their regions, cursors
   and alignment; events, cookies and tokens; browsing from document to
   document; movies, sounds, ambient loops and QuickTime's transitions.
   Gate: from the logos to the main menu, the intro and the credits, with
   the game's own documents.
7. **Panoramas:** cylindrical drawing with the pan, tilt and zoom limits
   from the file; hot spots; object nodes; the move tables, with the view
   swung to its start angle before each movie. Gate: World 1 walked end to
   end.
8. **The whole game:** the inventory, the books, each puzzle and portal,
   the disc changes answered without asking, saving (the `s` key and the
   menu) and loading, with the table kept under the player's saves folder.
   Every command the documents use is then done or explained.
9. **The launcher checklist and a playthrough:** every item of the
   [launcher checklist](../../../../launcher-integration.md#checklist);
   the basic engine test on a small made-up title; the game-files test
   (`RELUVA_CRYSTALKEY`) with a scripted route; a whole playthrough by a
   person, compared with the original.

### Risks

- **Sorenson Video 1's code tables.** No published source for them has
  been chosen yet. The choices, in order: a written description of the
  format; reading them from QuickTime 4's own codec, on the player's CD 1,
  which means unpacking its installer; or running that codec in the x86
  emulator. FFmpeg's and ScummVM's code isn't read.
- **iShell has no reference manual we could find.** What each command does
  comes from its name and use, the runtime's plugins where that isn't
  enough, and the original running. Order of events, token delivery and
  the numbered options of the panorama commands (`Kind`, `DataTarget`,
  `DataType`) are the likeliest to be subtle.
- **The original has to be seen running.** Timing, transitions and the
  panorama's feel need recordings, or a Windows machine with QuickTime 4
  to 6. Without them those facts stay in `UNCONFIRMED.md`.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `ishell`, in the family layout, with this game as `crystalkey` | The runtime is a general one and the game is its data. As with `phoenixvr`, the engine is named for the middleware. No other iShell game has been checked yet, so pages stay in this game's folder |
| December 2026 | Reimplement the runtime natively, rather than host the original program | Everything it shows goes through QuickTime and QuickTime VR. Hosting would mean reimplementing their programming interface as well as their formats, or running Apple's own code. The documents are readable text, with a small set of commands |
| December 2026 | Interpret the game's own documents, with no puzzle written in C++ | The documents hold all the rules, so playing them gives the original's behaviour, and another iShell title could use the same code |
| December 2026 | QuickTime, its codecs, PICT, AIFF and Joliet go in the shared folders | Any QuickTime game of the time needs them |
| December 2026 | FFmpeg is used only as a program, to check output; its code, ScummVM's and any other reimplementation's isn't read | [CONTRIBUTING.md](../../../../../CONTRIBUTING.md); Apple's published QuickTime File Format documents are the sources for the container and QuickTime VR |
