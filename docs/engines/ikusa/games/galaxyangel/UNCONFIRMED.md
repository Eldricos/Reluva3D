# Galaxy Angel: unconfirmed items

What Reluva does that hasn't been checked against the running original.
Reluva runs the game's own program, so what it does itself is right by
nature; these are what its pages say about it, and what Reluva stands in
for.

## Read from the code, not seen running

- **How a movie's file is treated:** rewritten on the disk, played, and
  scrambled again ([movies.md](formats/movies.md#behaviour)). Reluva doesn't
  let it be.
- **How pictures and animations are drawn** from their files
  ([pictures.md](formats/pictures.md)): the data viewer's pictures haven't
  been compared with the original's.
- **How text is made smooth**, from shapes of twice the size
  ([text.md](systems/text.md#drawing-a-character)).

- **The keys for a chapter's title** ([controls.md](systems/controls.md#how-it-works)).

## Seen running, not traced in the code

- **No CD is asked for.** Reluva gives it none, and nothing complains to
  the game's end
  ([running.md](systems/running.md#what-it-asks-of-windows)).
- **Lines of conversation are 24 pixels apart**
  ([text.md](systems/text.md#drawing-a-character)).

## Inferred

- **What the scripts' commands mean**, from their names and from what
  stands around them ([scripts.md](formats/scripts.md#commands)).
- **Setup asks which set of movies to install:** the cabinet has both, under
  the same names ([files.md](formats/files.md#the-installer)). Setup itself
  hasn't been run.
- **What the tables' values mean**, the map's and the battles'
  ([tables.md](formats/tables.md#the-map-tbi_01tbl-to-tbi_10tbl)).
- **The battles' rules are in `GA.exe`:** only tables and models have been
  found for them in the files.

- **What Enter and R do in a battle**
  ([battles.md](systems/battles.md#the-other-keys)).

## Guessed

- **`d3dxof.dll`'s error numbers**
  ([dxfile.md](../../../../common/x86/dxfile.md#how-it-works)). The game
  looks only at whether a call failed.

## Settled

- **The movies go into `Dat\`:** `movie.tbl`'s `PATH` names it
  ([files.md](formats/files.md#the-installer)).
