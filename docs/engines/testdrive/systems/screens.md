# Test Drive: the screens around the driving

> **Status:** partial · **Code:** `src/engines/testdrive/game/{game,intro,car_pages,leaving_car,gas_station,score_screens,name_entry,display}.cpp` · **Checked against:** the original's own code run alone, picture by picture · **Confidence:** confirmed unless marked

## Overview

The game's first screens name its publisher and itself. Then a car is
chosen from its page, and driven over five stages, with a gas station after
each of the first four, where someone has a word to say on how fast that
was. The points may earn a place in a table of the eight best. Left alone,
the game goes round by itself, with a demonstration.

## How it works

### The way round

By `0x10`:

| Screen | A key | No key |
|---|---|---|
| The intro (`0x10e`) | Choosing a car | The score table, as a demonstration |
| The score table (`0x12d`) | Choosing a car | The credits |
| The credits | Choosing a car | Choosing a car, as a demonstration |
| Choosing a car (`0x163`) | Enter: the game | A demonstration |
| The game (`0x1b9`) | Esc: the intro | |

- **Esc** in any of them but the game asks whether to leave (`0x1de`). Y
  leaves; any other key goes to the intro.
- **The game's end,** by the last car's wreck, a stage driven too slowly
  or the dealership, goes to the score table.
- **After the first game** it asks first whether to drive the same car
  again or choose another (`0x2bf`), by Up, Down and Enter. After 120
  seconds alone there's a demonstration, in the same car if that's marked.

### Waits and keys

A wait is a number of ticks, 100 a second, set at `0x7894`, that the screen
then sees out (`0x7881`) or that a key ends (`0x95b0`, `0x6c3b`). Of the
keys typed since the last look only the last counts (`0x6846`), and some
screens drop those from before them (`0x6939`).

A few control keys work in all of them (`0x6852`): Ctrl-J and Ctrl-K for the
joystick and the keyboard, Ctrl-Q and Ctrl-S for
[the sound](sound.md#turning-it-off), and Ctrl-P for a pause until the next key. The ticks go on in a pause, so a wait may be over
once it ends.

**One picture turns into another** in eight steps, an eighth of the pixels
each, spread over the screen (`0x768b`).

### The intro

By `0x37a`, which any key ends:

| Part | What |
|---|---|
| The publisher (`0x3f4`) | Its name comes up in eight ticks. A ball then rolls along it, 2 pixels a tick, to its place, and all of it stays for 100 |
| The car (`0x51b`) | It comes up in eight steps of 10 ticks. Its driver looks out, puts the window up, 33 pictures of it 4 ticks apart, and drives off from the 26th on |
| The title (`0x792`) | It falls from 195 pixels above its place, a step each 10 ticks, and swings about it as on a spring until it rests |
| The keys (`0x92c`) | The trademark, the car's keys, and how to choose the joystick or the keyboard, for 1,000 ticks |

**The title's fall.** Its speed is in 4,096ths of a pixel a step, and goes
up by 780 each. Past its place it turns round, and the pull is from then on
seven times as strong and always towards its place. Each time it's there
again its speed is divided, by 7 and then by one more each time. Once it's
there at under 3,500, it stays, and that's over in six more steps.

### A car driving off

In the intro (`0x51b`) and from a car's page (`0x0d75`) alike. Its speed is
in 16ths of a pixel a step, from 0, and goes up by 10 each step, until it
has gone the screen's width. Its rear wheel's picture is by the distance
gone, and its front wheel's by a fifth of that, rounded up.

### Choosing a car

By `0x98c`. Each car has a page (`0xab2`): its picture and name on the top
88 rows, and its figures and a graph below. Up brings the next one, and
Down the one before, round the list of [CARS.TXT](../formats/car-text.md).
The top moves up or down by a row a tick (`0x91cf`), first the old car out
and then the new one in; then the figures change.

Enter takes the car. Its window comes down and shows the driver, who drives
off. After 120 seconds alone it's taken for a demonstration.

### A game

By `0x1030`. It starts with 5 cars, and each stage passed adds 2. Before
each stage the screen stays as it is for 400 ticks. After it (`0x1139`):

- **the average speed** is the stretches driven, times 90, over the steps
  it took, in miles an hour;
- **the time,** in seconds, is the steps over 12, though there are 12½ of
  them in one.

Each wreck adds 240 steps (`0x1ec8`). When the last car's wrecked the
screen turns black, and the score table follows.

### The points

By `0x125d`. A stage has a time to beat, and points to be had:

| Stage | Seconds (`DS:0x2a8`) | Millions of points (`DS:0x29e`) |
|---|---|---|
| 1 | 98 | 4 |
| 2 | 134 | 5 |
| 3 | 131 | 6 |
| 4 | 123 | 7 |
| 5 | 153 | 8 |

*Late* is 12 times the seconds over the time to beat. The points are the
stage's millions over *late*, and that counts as 100 if it's less; every
one by which it's less is a point more. So a stage in its time gives 40,000
to 80,000, and a minute over it about a seventh of that.

### The gas station

By `0x1993`. The screen turns black, and then into the station, with the
stage's attendant and the back of the player's car, in eight steps each.
What the attendant says (`0x1b36`) comes up from below on the last 24 rows,
a pixel each 15 ticks, and stays for 100 after each line (`0x1d20`). After
a key it's a pixel a tick.

- **A remark** on the average speed, by `rand` one of three for each of:
  over 105 miles an hour, over 95, over 65, 50 and over, and under 50.
- The average, the time and the points.
- **A warning,** one of three, if there's another stage to come.

**Under 50 miles an hour** the game ends there: the car's taken back.

### The score table

By `0x12db`, for a game's points or for none. More than the last one's in
[SCORES](../formats/scores.md) get a place, below any that are as good, and
its driver is asked for a name (`0x1482`) and the file written (`0x162e`).

The table (`0x16d7`) has the first four with their cars, and the other four
below. The last line has the game's own points, or in a demonstration how to
choose the joystick or the keyboard. It stays for 20 seconds. After it come
the credits (`0x186e`), for 10.

**Typing the name** (`0x92a8`): 15 letters, spaces at first. Left and Right
move among them, Backspace makes the one before a space, Delete takes one
out, and Insert changes between typing over and moving the rest along.
Enter ends it, or 30 seconds without a key. Letters after `z` in ASCII do
nothing.

### The demonstration

It turns 5 to 8 of the cars' pages, one each 400 ticks (`0x9ce`), and takes
the car it's at over the last stage. A key ends it at once, as do 720 steps
(`0x1e5c`), and the intro follows. How the car drives is in
[driving.md](driving.md#the-demonstration).

### Random numbers

The pages, the remarks and the warnings go by C's `rand` (`0xa90e`), which
is never given a start: they're the same each time the program's run, for
the same games.

### The original's own mistakes

- **Three changes of picture aren't waited for:** to black and to the
  station (`0x1a68`, `0x1ad4`), and to black after the last car (`0x1224`).
  Each step sets a wait, of 10 ticks at the station and of one after the
  last car, and the next step begins without seeing it out. So they went as
  fast as the computer did.
- **Inserting a letter** (`0x942f`) loses the one under the cursor, and has
  the one after it twice.
- **The car's tail** stays at the screen's left edge once it has driven off
  its page. In the intro what it leaves is wiped.
- **A key while the intro's car is there** leaves the drawing kept to that
  part of the screen. After Esc, and not Y, the ball isn't seen in the next
  intro.
- **The wrong car at the gas station:** its picture is by the name that the
  last page seen has left (`0xba6`, `0x19b6`). After Esc from another car's
  page, not Y, and *the same car*, it's the other's.
- **Without a `SCORES`** it says so and stops (`0x143d`) *(from the code)*.

## In Reluva

| Class | What it does |
|---|---|
| `Game` | The way round, the points and the scores |
| `Display` | The picture, the ticks, the waits and the keys |
| `Intro`, `CarPages`, `GasStation`, `ScoreScreens` | A screen each |
| `NameEntry` | The name being typed |
| `PlayerDriver` | A drive, for `Game` |

The words are all read from the player's program
([tdega-exe.md](../formats/tdega-exe.md#the-words)). What's shown is the
original's, picture for picture and tick for tick, with these differences
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)):

- The three changes that weren't waited for take the ticks they set.
- Letters typed quickly in a name all count. In the original all but the
  last of those typed between two looks are lost.
- A key typed in the 400 ticks before a stage does nothing. In the original
  it's the first the drive gets. A direction still held then counts here.
- The scores are written to Reluva's folder for the game, never to the
  install's `SCORES`, whose own are the first there are; without one, the
  table is empty.
- The picture is 4 by 3, as the EGA's screen was, so its 200 lines are a fifth
  taller than the pixels are wide. *Picture Shape* in Game Settings can make
  them square.
- Closing the game while a name's being typed keeps the score, with the
  name as it is.
- Ctrl-Q, Ctrl-S and Ctrl-P count when they're pressed, also on a screen that
  isn't waiting for a key.
- Ctrl-J and Ctrl-K do nothing: a controller needs no choosing
  ([controls.md](controls.md#in-reluva)).

`reluva-tool testdrive screens` goes through them by a script and prints
each picture's tick and checksum; `reluva-tool testdrive play-run` plays the
game in each car, from the intro to the score table.

## Sources and checks

- **Where the facts come from:** the program, `0x10` to `0x1db3`, and the
  library it draws with.
- **How it was checked:** the whole program was run in an emulator, its
  driving left out, by a made-up player who typed this and that, and Reluva
  by the same keys. Every picture, the tick it came at, each drive that was
  started and the scores that were written were compared
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-screens-compared)).
- **Not compared:** the original as fast as a computer of its time. The
  emulator's drawing takes no time.

## Open questions

- How long the three changes that aren't waited for took to see.
