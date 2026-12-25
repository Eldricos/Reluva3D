# Carmen Sandiego: plan

## Goal

*Where in Time is Carmen Sandiego*, the English DOS release for IBM and
Tandy computers, version 1.1 (Brøderbund, copyright 1989 and 1990), added
from a folder of its files and played as the original in its 256-colour
(MCGA/VGA) mode: the title and credits, Acme's building and its staff, the
agents' roster, cases from the first alert to the arrest or the failure,
promotions, the Hall of Fame, and saved cases, with its digitised, AdLib
and PC speaker sound.

### What the files show

Worked out in phase 1, each on its page:

- **There is nothing to unpack.** The installer only copies the files, so
  an installed folder and the floppies' files are the same.
- **All the game's data can be read:** 927 resources in eight files of one
  layout ([dat.md](formats/dat.md)), with every
  [picture](formats/pictures.md), [text](formats/text.md),
  [place](formats/places.md) and [sound](formats/sounds.md) in them.
- **The tunes use the game's own 12 instruments,** not General MIDI's.
- **Part of the data is only in `CARMEN.EXE`,** which is packed: about 175
  texts, its tables and its font ([program.md](formats/program.md)). All of
  it has to be read from the player's own copy, and none of it can go in
  the repository.
- **The game's own rules and screens are about 34 KB** of compiled C
  ([its modules](REVERSE_ENGINEERING.md#the-programs-modules)). The
  library under them is larger, but most of it draws the same thing for
  each of five displays, and only its results have to be matched.
- **Three files change with play** ([saves.md](formats/saves.md)), so a
  release can't be recognised by them.

### How a game goes

Seen in the original, from a new agent to the last rank.

1. The title over a moving starfield, with credits, then Acme's building
   at night, and the lift: a lobby, a basement and floors 2 to 5
   (Personnel, Lab, Lounge, Hall of Fame).
2. A new agent signs Personnel's form with a name, and is sent to Agent
   Brassey for a Chronoskimmer, the main screen from then on. It has the
   place's name and year, its picture, a text panel with six buttons, the
   hours left, and Travel, Search, Data and Abort.
3. The Chief's alert says what was stolen, where and when, whether by a
   man or a woman, and how many hours there are (33 in the case seen).
4. Travel shows the places to go, with the years each covers on a chart.
   Search asks a witness, an informant or the scanner. Data has the
   evidence computer (sex, hair, eyes, favourite artist and author) and
   the dossiers. Abort saves the case, gets a new one, or quits. In the
   case seen, the first trip took three hours, and a search or a
   computation one.
5. With warrant data for one suspect, the Capture Robot makes the arrest.
   A wrong warrant, none, or no time left loses the case.
6. After enough cases comes a promotion, with a question on the
   encyclopedia the game was sold with, up to the Hall of Fame. The ranks
   go up at 1, 6, 15, 25, 35, 50 and 80 cases.

The mouse, a joystick and the keyboard all work. The arrow keys jump the
pointer from one hot spot to the next, Return presses, and Esc goes back.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done). The engine made from the template, laid
   out as an engine for one game; its standard pages; its row in the
   README's table; and a page for each of the game's formats. It builds
   and its tests pass, but it recognises nothing yet.
2. **The player's program, and detection** (done). A shared
   [reader for DOS programs](../../common/mz.md), unpacking EXEPACK.
   Version 1.1 recognised by its program and data files, never by the
   three files the game writes; Verify Game Files over every file the game
   needs. The font, and the texts by offsets kept for each release: each
   text and table gets its place with the part of the game that uses it.
   The [launcher checklist](#the-launcher-checklist-for-this-game)'s first
   items.
3. **Readers, tools and the data viewer** (done). The container, pictures,
   palettes, texts, places, speaker sounds, digitised sounds and
   instruments, with `reluva-tool` commands to list, extract and check
   them, and viewer pages for places, pictures, texts and sounds.
   *Gate:* the check command passes all 927 resources, and every picture
   and place can be seen in the viewer.
4. **The screen and its controls** (done). Pictures in palette banks, the
   font, speech bubbles, buttons, dialogs, the pointer by mouse, controller
   and arrow keys, and the palette's moving colours
   ([screen.md](systems/screen.md)), and on them the
   [title](systems/title.md) and the [lift](systems/lift.md). The text that
   seemed to type itself turned out to be the player's own typing, so that
   comes with the form at Personnel.
   *Gate:* the title, the credits and the lift, each still screen equal
   pixel for pixel to one taken from the original in DOSBox.
5. **Sound** (done). Digitised sounds; the PC speaker's square wave; tunes
   on the shared FM chip (`src/audio/opl_chip.h`) by the game's own
   [driver](systems/sound.md#the-fm-chips-driver). The *Sound Device*
   option, for a Sound Blaster, an AdLib or the speaker. The title's and the
   lift's sounds, and Ctrl-S. The other rooms' come with them.
   *Gate:* each kind compared with a recording of the original
   ([how](systems/sound.md#sources-and-checks)).
6. **Acme's building** (done). [Personnel, the desks, the Lab, the Lounge and
   the Hall of Fame](systems/building.md); the roster, in the original's
   [own formats](formats/saves.md) under the player's saves folder; and
   typing a name. With them, how the
   [Chronoskimmer](systems/chronoskimmer.md) opens.
   *Gate:* a new agent signs in, is still there after a restart, and gets
   the Chronoskimmer.
7. **A case** (done). [Its rules](systems/case.md): how the thief, the
   treasure, the trail and the hours are chosen, clues, and wrong places.
   [The Chronoskimmer](systems/chronoskimmer.md): the alert; travel and its
   chart; witnesses, informants and the scanner; the clock; the evidence
   computer, dossiers and warrants; the Capture Robot.
   *Gate:* a case won, and one lost for each reason there is, by a
   [scripted test](TESTING.md#the-game-files-test) and by hand.
8. **A career** (done). [Ranks](systems/career.md) and how many cases each
   takes, promotion letters, the encyclopedia question, the leader's case,
   the Hall of Fame and retiring; [saving a case and going on with
   it](systems/case.md#saving-a-case-and-going-on-with-it).
   *Gate:* an agent taken from the first rank to the last, by a
   [scripted test](TESTING.md#the-game-files-test).
9. **The launcher checklist and a playthrough** (next: the playthrough).
   Each item of the
   [launcher checklist](../../launcher-integration.md#checklist) is done or
   explained, [as below](#the-launcher-checklist-for-this-game). To come: a
   whole career [by a person](TESTING.md#a-playthrough-by-hand), with a real
   mouse, controller and ears, after which the game can be called complete.

Once that's done, and only if wanted: the EGA, Tandy, CGA and Hercules
displays, which the same pictures already hold; the Tandy, Game Blaster
and Covox sound; and other releases, as copies are found.

### The launcher checklist, for this game

| Item | What it is |
|---|---|
| Game details, name, icon | `carmentime`'s metadata record, each fact with its source. A DOS program has no icon, so the launcher draws one. Its compatibility stays *Partial* until a person has played it through |
| Import, Discs Needed, Missing content | None: Add Game on the folder is enough. A folder without a file the game needs isn't taken for the game: *Discs Needed*, which would name the file, needs an import to go on to |
| Verify Game Files | Sizes and hashes, to the last byte, of the nine files the game reads. The three it writes aren't looked at, as Reluva keeps its own in the saves folder |
| Saves | The roster, the Hall of Fame and the cases, under `GameTarget::savePath`; the game's folder is never written to. Backup and Restore takes them |
| Controls | The original's keys, the pointer, choosing and going back, each an action for any input. The original has no controls menu: `kLauncherOnly` |
| Options | *Sound Device* and *Show Encyclopedia Answers*. Not *MIDI Instruments*: General MIDI's would be the wrong ones |
| Documents | None in the files |
| Continue Game | Not offered, and the launcher says why. Going on with a case uses it up, by the game's own rule ([case.md](systems/case.md#saving-a-case-and-going-on-with-it)), while Continue Game may not write to a save. Nor do the files say when each agent's case was saved, so with two agents it could go on with the wrong one |
| Manual pause | Offered everywhere: every wait and sound goes by the system's time, which a pause stops |
| Frame rate | Not offered, and the launcher says why: the game draws only when its picture changes |
| Two players, driving devices, several games | None |

### Risks

- **Only one release has been seen.** The program's texts are at offsets
  that hold for this one only. Each other version needs its copy and its
  own offsets, and isn't recognised until then.
- **Timing.** The original has been seen only in DOSBox, whose speed is a
  setting. All that has been traced so far waits for the timer; what waits
  only for the processor or the disk has no one right speed.
- **The year at Acme is the computer's own** (it showed 2026), and cases
  are drawn at random. Tests fix both, by the `year=` and the seed of
  `reluva-tool carmen play`.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | The game reimplemented natively; the original program is never run by Reluva | Its own logic is about 34 KB of C and its data is all readable. Running it would need an emulated DOS computer, with its displays and sound cards, which Reluva doesn't have and this game doesn't justify |
| December 2026 | Engine `carmen`, game `carmentime`, laid out as an engine for one game | A name another Carmen Sandiego game could join, if one is found to share this library; none has been checked. Until then the [standard's](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one) one-game layout applies |
| December 2026 | No import | The game came on floppies and its installer only copies files, so there's nothing to unpack or merge |
| December 2026 | The 256-colour display first, the others later if at all | It's the best the game has, and the others show the same pictures with fewer colours |
| December 2026 | Texts, tables and font read from the player's `CARMEN.EXE` | They're the game's own content, which the repository can't hold ([CONTRIBUTING.md](../../../CONTRIBUTING.md)) |
| December 2026 | Saves in the original's formats, in the player's saves folder | A roster can go between the original and Reluva, and Backup and Restore takes it. Agents already in a copy's folder aren't taken over without the player asking |
| December 2026 | Facts from the game's files, its program and watching it run; articles only for the metadata. No other project's code is read | [CONTRIBUTING.md](../../../CONTRIBUTING.md) |
| December 2026 | The encyclopedia question is asked as in the original, with its answer shown below it unless the player turns that off | It's a scene in the game, but also its copy check: five wrong answers end the program. Few copies still come with the book, and Reluva leaves out other games' CD checks ([Birth of the Federation](../botf/KNOWN_DIFFERENCES.md), [New Worlds](../newworlds/KNOWN_DIFFERENCES.md)). Who has the book can still use it |
