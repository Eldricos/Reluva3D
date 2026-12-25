# Mixed-Up Mother Goose

Roberta Williams's game for young children, published by Sierra On-Line in
1987: a child walks about Mother Goose Land, and gives each nursery
rhyme's people back what they've lost. Game id `mumg`, run by
[the AGI engine](../../README.md).

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, DOS, interpreter 2.915 | the nine files the game itself is in, by size and MD5 (`motherGooseFiles`, `src/engines/agi/detection.cpp`) | Playable from a new child to the ending: every rhyme, with its keys, menus, sound, saving and loading; played through by a script, not yet by a person; a data viewer of its files |

A game that calls itself `MG` in its first script, as this one does
([logic.md](formats/logic.md#behaviour)), but whose files are others, is
taken for an unknown release. The versions for other computers, and the
later remakes on Sierra's next engine, haven't been looked at.

## Where it stands

It can be added to the launcher, which shows its details and checks its
files. `reluva-tool agi` reads everything in them: scripts, pictures, views,
sounds, words, items and saved games. The data viewer shows them, the
pictures and views as the original draws them.

The game can be played from its title to its ending: choosing and naming a
new child, the dream and Mother Goose's welcome, all eighteen rhymes, saving
and loading, and starting again. What was compared, each rhyme and the
ending among it, looks the same as the original, frame for frame, and every
sound is played note for note
([TESTING.md](TESTING.md#against-the-original)). A script has played whole
games; a person hasn't yet. What comes next is in [PLAN.md](PLAN.md).

## Using it

Copy the game's files from its floppy disks into one folder, or use the
folder it was installed to, and choose that folder with *Add Game...*.
These nine files are needed, the names in capitals or not: `logdir`,
`picdir`, `viewdir`, `snddir`, `vol.0`, `vol.1`, `vol.2`, `object` and
`words.tok`. The original's program isn't used, nor its original disk.

The arrow keys or a controller walk the child. *Esc*, or a controller's
*Start*, opens the menu, and *F1* tells of the game's other keys. Each can be
changed in *Game Controls*. A new child's name has to be typed on a keyboard.

Each child's game is saved by itself when the child is new, and with *F5*
after that. It is kept with Reluva's other saves, not in the game's folder.
Saves already in that folder are copied the first time the game is started.
The game asks at its start whose to go on with. *Continue Game* goes straight
to the last one saved, and *Saved Games...* to any other.

The game stops while its window isn't the one in use, and with *Pause/Break*
where *Manual Pause* is on in its settings.

*Sound*, in the game's settings, is what it plays on: a Tandy 1000, in three
voices and a noise as the music was written, or a PC's speaker, which plays
one.

There's nothing to import: the game has no CD, and its files are on the
floppies as they're used.

## This folder

| Page | What's in it |
|---|---|
| This page | The game's releases, where it stands, how to add it |
| `formats/` | The game's own files, a page each: [where everything is](formats/resources.md), [scripts](formats/logic.md) and [their commands](formats/commands.md), [pictures](formats/picture.md), [views](formats/view.md), [sounds](formats/sound.md), [words](formats/words.md), [inventory](formats/objects.md), [saved games](formats/save.md) |
| `systems/` | How the game behaves as it runs, a page each: [the rhymes](systems/rhymes.md), [running the scripts](systems/scripts.md), [saving and loading](systems/saving.md), [figures](systems/figures.md), [sounds](systems/sound.md), [keys and typing](systems/input.md), [menus](systems/menus.md), [drawing](systems/drawing.md) and [text](systems/text.md) |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
