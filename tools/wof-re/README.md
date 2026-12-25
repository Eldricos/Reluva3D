# Wheel of Fortune reverse-engineering tools

The working tools used to find out how Wheel of Fortune (ShareData, 1987,
DOS) works, kept so the findings in
[docs/engines/wof/](../../docs/engines/wof/) can be checked again. How they
were used:
[REVERSE_ENGINEERING.md](../../docs/engines/wof/REVERSE_ENGINEERING.md).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They read and run `MENU.EXE` from a copy of the game you own;
nothing of the game is in this folder, and nothing they write belongs in
the repository.

## Setting up

- Python 3 with `unicorn`, `capstone` and `pillow`
  (`pip install unicorn capstone pillow`).
- `WOF_GAME`: the game's folder, `MENU.EXE` in it. It's only read: `pc.py`
  runs the game on a copy.
- Run them with `python3 -I`, from the repository's root.

## The tools

| Tool | What it does |
|---|---|
| `program.py <image file>` | Unpacks `MENU.EXE`; the others build on it. |
| `disasm.py [<from> <to>]` | Lists its functions, by the names in `docs/engines/wof/research/functions.txt`. |
| `pc.py <out folder> <keys> <seconds>` | Runs it on a stand-in for a PC, typing the keys: pictures, a log, what the speaker was told, and the memory at the end. |
| `screens.py <out folder> <keys> <seconds> --font <font file>` | The same, keeping what each of its drawing functions was given and every screen it showed, for `reluva-tool wof screens` to compare Reluva's with; and each round's keys, seeds and sounds, for `reluva-tool wof rounds`. |
| `wholegame.py [<game>]` | Prints the keys of a whole game by three people, for `pc.py`. |
| `randomgame.py <people> <seed> [<game>]` | Prints the keys of turns chosen at random, for `screens.py`. |

A whole game, about four minutes of the game's time:

```sh
python3 -I tools/wof-re/pc.py /tmp/wof "$(python3 -I tools/wof-re/wholegame.py)" 400
```

Reluva's screen and rounds compared with the original's:
[TESTING.md](../../docs/engines/wof/TESTING.md#comparing-it-with-the-original).

`pc.py`'s first lines say what it takes. Its letters aren't a PC's, and
it has no sound: `sound.txt` lists the speaker's divisors and when each
was set.
