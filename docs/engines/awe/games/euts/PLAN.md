# Evil Under the Sun: plan

Written from a survey of the retail English release (three CDs and the
installed game), before any code. Where the survey ran Reluva's own
readers over the files, it says so; the rest is read from the files'
first bytes and the executable's strings, and is to be confirmed as each
phase reaches it. The installed copy was still arriving when this was
written: the scenes, text and executable were all surveyed, the models,
sounds and movies in part (counts below say how many).

## Goal

Agatha Christie: Evil Under the Sun playable in `reluva` from a new game
to its end, on the AWE engine that runs Murder on the Orient Express and
And Then There Were None: one engine, what differs between the games in
its table (`games.h`), this game's own systems in a folder of its own
under `src/engines/awe/`,
and a data viewer in `reluva-viewer` as the other two have.

### What the install holds

The CDs hold an InstallShield 7 setup, as the other two games' do:
`data1.hdr`, `data1.cab`, `data2.cab` and `engine32.cab` on disc 1,
`data3.cab` on disc 2, `data4.cab` on disc 3. The installed game is 9,611
loose files.

| Where | What | Format, as surveyed |
|---|---|---|
| `euts.exe` (679,936 bytes, built 27 September 2007) | the game; "9.24.07 - Beta 5 Build" in its strings | PE, Visual C++, Direct3D 8 (the readme says DirectX 9: only for its installer); wide-character Windows calls through `unicows.dll` |
| `granny2.dll` | Granny | 2.7.0.15 (Orient Express 2.6.0.14, And Then There Were None 2.5.0.10) |
| `binkw32.dll`, `mss32.dll`, `mssmp3.asi` | Bink 1.8s; Miles Sound System 7.0r | |
| `Locations/<Area>.<Place>/` (44 areas) | 355 scenes, act variants beside their base (`Hotel.Lobby_Frontdesk01_05.ac3`), 290 backgrounds, cutouts | `.ac3`; JPEG, PNG, TGA |
| `Models/<Character>/` | 1,877 Granny files: models and animations | Granny 2 |
| `Movies/` (54), `Elements/` (20), `Locations/` (11) | movies and video loops | Bink |
| `Sound/` | 4,198 sounds and 16 pieces of music | WAV (IMA ADPCM and PCM so far); music `.mp3` |
| `Inventory/` | items' pictures | JPEG, PNG |
| `Text/` | `acts.txt`, `itemlist`, `uselist`, `combinelist`, `interface`, `navigation`, `fonts.txt`, `Timeline.txt`, the dialogue tables, the scripts | UTF-16 text, tab-separated |
| `Interface/` | the interface bar, cursors, five fonts | TGA, PNG, TrueType |

### What the survey found

- **It's Orient Express's code, grown on.** The executable reads
  `text\fonts.txt`, `text\interface.txt` and `text\navigation.txt`, builds
  the dialogue windows from `interface\dialoguewin%02d.png`, keeps the
  scrapbook (`text\scrapbook\`), the movies' subtitles
  (`Text\Movies\%s.txt`) and the loading screens, and still carries
  Orient Express's leftovers: `musica motoetheme`, `baggage_safe.dial`,
  the countess's and Hubbard's generic lines. And Then There Were None's
  8-bit text, renamed files and chapters aren't here.
- **The frame is 1024×768** (the backgrounds), as Orient Express's; the
  text is UTF-16, as Orient Express's.
- **Scenes and saves are `.ac3`:** `Saved.Games\slot%d.ac3` with a
  `slot%d.bmp`, `saved.games\quick.ac3`, and `locations\global\%s.ac3`
  for scenes shared between places.
- **The scene files** are `.ac2`'s records with the tags stored the same
  way and every tag one Orient Express has, plus a `LOAD` record in each.
  Orient Express's reader takes the header, `LOAD` (read as empty) and
  the camera, and loses its place in the first object after its
  rectangle: 354 of the 355 scenes misread. The objects' fields have
  changed there.
- **The models** have a Granny header with another 16-byte magic
  (`29 de 6c c0 ...`), the rest of its fields where Orient Express's are
  (the format version 6 at 0x20, the file's size at 0x24). Phase 1 found
  more of Granny 2.7's changes behind it (below).
- **Movies and sounds already read:** `files-check -bik` decodes the 31
  movies so far (2,577 frames), `files-check -sound` the 46 sounds so
  far.
- **The script language is Orient Express's.** `script-check` over the
  text finds 9,362 commands of 34 verbs, every one Orient Express's
  runner knows. The conversations' event files add face and body
  commands it doesn't: `face` (1,296), `head` (1,230), `pose` (858),
  `eyes` (615), `home` (125). New conditions are `fosvalid` and
  `notevalid`. The scenes' own scripts aren't counted until the scenes
  read (phase 2).
- **Systems Orient Express doesn't have**, from the executable's strings
  and the files:
  - the frame story: Hastings, at Poirot's flat in 1940, replays
    Poirot's case as Poirot (`models\hastings\`, `poirot_model_gray.gr2`,
    `poirot.flat`);
  - an interface bar of six buttons (`interface\interface.poirot.tga`,
    `.hastings`, `.notebook`, `.inventory`, `.stopwatch`, `.menu`) and a
    drop-down menu;
  - the stopwatch: timed walks between places (`tag %s_timing`,
    `talk gen_timing %d`);
  - the timeline: where each suspect was from 8:00 to 13:00, pins on a
    map with a clock's hands (`Text/Timeline.txt`, `map_time`);
  - the suspects' cards, spun on magnets on a board
    (`text\fos\act%d.txt`, `card_<name>`, the condition `fosvalid`);
  - the chemist's tests (`chemtest%02d`, test tubes);
  - Poirot's actions: observe, eavesdrop, search, assist;
  - puzzles: the telephone dial, the rings, the puzzle box, the safe, the
    torn letter, the sea tractor;
  - footprints in the sand and snow (`footprint_model.gr2`,
    `snowprint_model.gr2`).
  Some of these may be another game's leftovers in the code, as Orient
  Express's are; the data decides (phase 4).
- **The window's settings** are under
  `HKCU\Software\DreamCatcher\Agatha Christie\<title>\Settings`, as the
  other games'.

## Phases

Each phase ends with its tests and its pages, as the other two games'
did.

1. **Recognised, and its files read** (small; done).
   - Detection: `euts.exe` and a table, the first `kDetectionHashBytes`
     of each as `reluva --hash` gives them, and a fallback for other
     releases.
   - Granny's new magic, once the whole install's models are checked to
     share the layout: `files-check -gr2` over all 1,877, and
     `-oodle` against the game's own `granny2.dll` 2.7 in the x86
     interpreter.
   - `files-check` over every kind of file; the data viewer's Models,
     Movies, Pictures, Text and Sounds pages on this game.
   - The CD import: the game's groups out of four cabinets on three
     CDs, as setup would install them.

   Done (12 December 2026):

   - **Detection:** `euts.exe` and `Text/itemlist.txt`, with a fallback
     for other releases; the window's size (1024×768) and title
     (`interface.txt`'s, as Orient Express's: `0x4017c0`, `0x401a13`), in
     the game's table (`src/engines/awe/euts/`), not yet playable then.
   - **Granny 2.7:** another magic, three new curve formats, identity
     curves with no dimension, the quaternions' sum rounded otherwise,
     curves that end short of their animation, `PixelBytes`
     ([../../formats/gr2.md](../../formats/gr2.md#granny-27-evil-under-the-sun)).
     All 1,877 files read; against the game's own DLL every compressed
     section, curve and texture the same, and every curve's values
     within 1.5 of a float's epsilon. Which DLL's arithmetic a game
     follows is in its table (`GrannyVersion`), so Orient Express's and
     And Then There Were None's are as they were.
   - **Every kind of file:** all 85 movies (32,384 frames), 4,365 sounds
     (MP3 music among them), 1,690 text files read; the data viewer's
     Pictures, Text, Sounds and Movies pages show them.
   - **The import** from all three CDs (each one after the first added
     with "Add other disc...", or `-patch` on the command line): 9,611
     files, byte for byte the installed game's
     ([installshield.md](../../../../common/installshield.md)).
   - **Found on the way:** the movies' `binkw32.dll` 1.8s decodes to the
     same planes as Reluva but converts them to RGB otherwise, off by up
     to 7. Phase 3 works its conversion out.
2. **Scenes** (medium; done).
   - The objects' fields as `euts.exe`'s loader reads them, and `LOAD`.
   - Sweep all 355 scenes (`ac2-dump`, `files-check -ac2`): no record
     unread, no field past an end; then `script-check` with the scenes'
     scripts in.
   - `locations\global\`, `Menu.*`; the Scenes page drawing every scene
     at 1024×768 with its characters, against the game's camera
     (`camera-check`).
   Done (12 December 2026): all 355 scenes read
   ([formats/ac3.md](formats/ac3.md)): `.ac2`'s records with scripts 512
   characters long, and a field more in a light and in a movie object.
   Every camera the same as the game's `granny2.dll` builds it. Act
   variants (`_01` to `_08`) found and merged over their bases as
   `euts.exe` does; the Scenes page draws them all with their characters.
   `script-check` with the scenes in: 13,484 commands of 47 verbs.
   Found for phase 3: the animations are named `idle01`, `talkidle01`
   (`idle%02d`, `talkidle%02d`), not `idle1`, so the characters find no
   idle and stand in their modelling pose; commands run on a condition in
   brackets (`(!tag seatractor02), movie seatractor02, ..., (1)`);
   `topmenu` and `shuffle`; the conditions `fosvalid`, `notevalid` and
   `eventsleft`; the light's and the movie object's new fields.
3. **What differs from Orient Express, in the table** (medium; done).
   - `euts.exe` read against Orient Express's pages, function by
     function: the dialogue manager, the path-finder (`path-check`),
     lighting, shadows, the interface, saves. Where it does the same,
     nothing to do; where not, a field in `games.h`.
   - The event files' face and body commands (`face`, `head`, `eyes`,
     `pose`, `home`) on the characters, and the animations' names
     (`idle01`).
   - The script language's new forms (above, under phase 2).
   - The file names, the fonts, the dialogue tables' columns.
   - The movies' colour conversion, as `binkw32.dll` 1.8s does it
     ([bink.md](../../../../common/video/bink.md)).
   Done (13 December 2026):
   - The idles found by their two-digit names; the path-finder the
     game's own, every search the same (`path-check`: 212 scenes,
     84,800 searches).
   - The dialogue tables without their Act column, the recordings by
     Name01 and Name02, the three-word `talk` condition, acts compared
     as numbers, `shuffle` ([systems/dialogue.md](systems/dialogue.md)).
   - `head`, `eyes`, `face`, `pose`, `home` on layers of their own,
     `anim`'s options ([systems/characters.md](systems/characters.md)).
   - Scenes and saves named `.ac3` throughout; the saved act row's
     three completion conditions ([systems/saves.md](systems/saves.md)).
   - The light's and the movie object's new fields worked out
     ([formats/ac3.md](formats/ac3.md)); the night lights used.
   - The fonts by name from `Interface/Fonts`
     ([systems/interface.md](systems/interface.md)).
   - The dialogue manager's changes: two players, the goodbyes kept, the
     act 8 finale, `interrupt` ([systems/dialogue.md](systems/dialogue.md)).
   - The movies' colours, as `binkw32.dll` 1.8s's MMX path, every pixel
     the same (`bink-check`).
   - The dialogue box's choices in columns, and a line not skipped
     while its events walk someone.
   - The gestures' and talking idles' eases; the layers over the body
     summed, in fifteen slots.
   - The movie objects shown every so many seconds; the movies'
     subtitles coloured by the game's rules, apart from the
     conversation.
   `fosvalid`, `notevalid`, `eventsleft` and `topmenu` need phase 4's
   cards, notebook and menu.
4. **The game's own systems** (large; done). In this order, each
   with what the ones before it give:
   1. **The acts** (done): their names by number (`2`, `01A`), `acts.txt`'s
      columns, an act over once its Completion Conditions all hold,
      act 4's own step, `eventsleft`, `acthintcount`; the loading screens
      (`interface\loading\`), the start from the main menu.
   2. **The frame story** (done; no code of its own): Hastings, the grey Poirot and Poirot as the
      player (`models\hastings\`, `poirot_model_gray.gr2`), `setchar`;
      Poirot's flat and its hints (`com_flatfinger`).
   3. **The drop-down** (done): five slots shown by `interface_*` tags,
      `topmenu`, the stopwatch's slot
      ([systems/dropdown.md](systems/dropdown.md)).
   4. **The inventory, notebook and scrapbook** (done:
      [systems/inventory.md](systems/inventory.md); `inventory\interface\`,
      `text\scrapbook\`), examining, `notevalid`.
   5. **Poirot's actions** (done, with step 8): not a system of their own.
      Talk, observe, eavesdrop, search and assist are where a suspect's
      card points on the board in the flat (`text\fos\act%d.txt`'s Action,
      `euts.exe` `0x40f740`). There are no cursors of their own.
   6. **The stopwatch** (done with the drop-down:
      [systems/dropdown.md](systems/dropdown.md)): the timed walks are the
      slot's script (`<place>_timing`, `gen_timing`, `euts.exe`
      `0x41ac30`); nothing else in the game times them.
   7. **The timeline** (done: [systems/timeline.md](systems/timeline.md)):
      `Text/Timeline.txt`, the pins and the clock's hands (`map_time`).
   8. **The suspects' cards** (done:
      [systems/fingerboard.md](systems/fingerboard.md)):
      `text\fos\act%d.txt`, the magnet, `fosvalid`.
   9. **The chemist's tests** (done:
      [systems/chemistry.md](systems/chemistry.md)): `chemtest%02d`, the
      tubes, the book's chapters.
   10. **The puzzles** (done: [systems/puzzles.md](systems/puzzles.md)):
       the game's `PUZZ` kinds `phone`, `seatractor`, `letter` and
       `puzzlebox` (Linda's rings). The safe, the gramophone,
       the radios, the projector and the apple press have no puzzle object
       of their own: they are scene scripts.
   11. **Footprints** (done: [systems/footprints.md](systems/footprints.md)):
       Orient Express's prints are left in `euts.exe` but no character
       turns them on and the models aren't installed; the tracks at
       Smuggler's End are scene pictures.
   12. **The menus** (done: [systems/menus.md](systems/menus.md),
       [systems/saves.md](systems/saves.md)), saves and loads with their
       pictures, the options.

5. **From a new game to the end** (large; done).
   - A route found by `awe game-run -solve`, then `game-check`: by the
     mouse, by the hand, saved and loaded after every action (done:
     1,639 actions, every way to the credits).
   - The game-files test: `awe.euts.gamedata` steps and records for the
     English release (done: `route-search` and `route`,
     [TESTING.md](TESTING.md)).
   - Compared with footage of the original (done): a longplay of the
     English release, one file an act. Act 4's garage (where Will comes
     back, [systems/characters.md](systems/characters.md)), the length
     of act 8's summation, the opening to the second, and every movie in
     the footage played by the route in the same act
     ([TESTING.md](TESTING.md#against-a-longplay-of-the-original)).
   - Played in a window, every frame drawn, to the credits; then made
     playable in the launcher (done, 16 December 2026).

## Decisions

| Date | Decision | Why |
|---|---|---|
| 12 December 2026 | `euts` is a game of `awe`, its id the executable's name | One engine for the family, as decided for And Then There Were None; the code shows this game is Orient Express's grown on |
| 12 December 2026 | Orient Express's behaviour stays as it is, And Then There Were None's too | Every phase runs `awe.engine` and both games' game-files steps |
| 12 December 2026 | `euts.exe` is read afresh, with Orient Express's pages as the guide | It's a later build: no address carries over, but most of its functions should be Orient Express's, so they're found and compared rather than worked out anew |
| 12 December 2026 | The installed game is what Reluva reads | As for the other two: setup installs it, or the import takes it out of the CDs |
| 16 December 2026 | Act 6's Finger of Suspicion reads `act6.txt`'s conditions as written, not with the stray characters the game keeps on them | The game's board then never changes in act 6 and never deals Linda; listed as a bug fixed ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)) |
