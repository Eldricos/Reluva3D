# Galaxy Angel

A story told in voiced conversations, with choices, and battles between,
all in Japanese. Broccoli released it for Windows in
[August 2002](https://game.watch.impress.co.jp/docs/20020823/ga.htm) on
four CDs, the first of a series. Game id `galaxyangel`, on the
[Ikusa engine](../../README.md).

## Releases

| Release | Program | State |
|---|---|---|
| Japanese 1.00, Windows, four CDs | `GA.exe`, 970,813 bytes, dated 20 July 2002 | Recognised, imported from its CDs, and plays to its endings |

Others are [listed](https://vndb.org/v860), and none has been looked at: an
edition on DVD (December 2002), later ones, and unofficial translations into
English, Spanish and Chinese, which change the game's files *(published)*.
None of them is recognised, so a copy with a translation applied isn't
either: import the game from its CDs.

## Where it stands

It plays from a new game to its endings, all its text right, with its
battles, movies, music, voices and effects. It saves and loads, and takes the
keyboard, the mouse or a controller. `reluva-tool` has played it
[by itself](systems/running.md#in-reluva): every chapter, battle and ending. A
person has played only its first part. Reluva runs the game's own program in its
x86 emulator ([running.md](systems/running.md)). What comes next is in
[PLAN.md](PLAN.md).

## Using it

The PC doesn't have to be set to Japanese, and the game's installer isn't
run.

1. In the launcher, *Import Game...*, and pick the folder that holds the
   four CDs' images (or copies of the CDs), or CD 1 alone.
2. With CD 1 alone, *Add Other Disc...* for each of the others, in any
   order. The window says which are still wanted.
3. **Movies** has two sets: 640 x 480 (2.0 GB in all), or 320 x 240 (1.4 GB,
   and no need of CD 4).
4. *Import*.

A copy that's installed already can be added with *Add Game...* instead.
From the command line, where `<CDs>` is the folder of all four, and
`--choose 2` is for the smaller movies:

```sh
reluva-tool import <CDs> <destination> --choose 2
```

## This folder

| Page | What's in it |
|---|---|
| This page | The game's releases, where it stands |
| [formats/](formats/) | The game's own files, a page each: [what is where on the CDs and in an install](formats/files.md), [archives](formats/archives.md), [tables](formats/tables.md), [scripts](formats/scripts.md), [pictures and animations](formats/pictures.md), [movies](formats/movies.md), [saved games and settings](formats/saves.md) |
| [systems/](systems/) | How it works: [its program, and what it needs](systems/running.md), [text](systems/text.md), [sound](systems/sound.md), [the battles](systems/battles.md), [the controls](systems/controls.md) |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
