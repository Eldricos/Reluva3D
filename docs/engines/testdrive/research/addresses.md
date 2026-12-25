# Test Drive: addresses in `TDEGA.EXE`

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

## Parts

| From | To | What |
|---|---|---|
| `0x0010` | `0x1db3` | Screens and menus, in C, 8 KB |
| `0x1dc0` | `0x493c` | Driving, 11 KB |
| `0x493d` | `0xa4e2` | Distinctive's own library, 24 KB; much of it one drawing routine in several forms |
| `0xa4e3` | `0xc99f` | Microsoft's C library of 1986, 9 KB: not to be rewritten |
| `0xc9a0` | `0x13e0f` | Data |

Entry at `0xa50c`, stack `14a5:0800`, 47 relocations.

## Routines

| Address | What |
|---|---|
| `0x0010` | The way round: the intro `0x010e`, the scores `0x012d`, a game `0x0163`, the question before leaving `0x01de` |
| `0x0243` | Reads `CARS.TXT` |
| `0x02bf` | The same car again, or another |
| `0x037a` | The intro: the publisher `0x03f4`, the car `0x051b`, the title `0x0792`, the keys `0x092c` |
| `0x098c` | Choosing a car; the demonstration's from `0x09ce`, a page `0x0ab2` |
| `0x0d75` | Reads a car's `.SS`, and has it drive off its page |
| `0x1030` | A game: before each stage, and from `0x1139` after it; to black after the last car from `0x11f4` |
| `0x10d9` | Reads the car's `.BIN` to `DS:0x268f`, 1,238 bytes asked for |
| `0x125d` | A stage's points |
| `0x12db` | The scores: read by `0x1369`, written by `0x162e`; the name `0x1482`, the table `0x16d7`, the credits `0x186e` |
| `0x1993` | The gas station; what's said `0x1b36`, coming up `0x1d20` |
| `0x1dc0` | A drive: its pictures loaded (`0x4792`), the stage set up, the dashboard drawn, and the loop |
| `0x1e22`-`0x1e69` | The driving's drawing loop |
| `0x1ec0` | After a wreck; `0x1eda` *Game Over*; `0x1f7b` waits for a key other than a direction |
| `0x1f4e`, `0x1f93` | Set up a stage; a car at its place |
| `0x2013` | Copies the driving's state for drawing |
| `0x2054` | Where the road ahead is; a stretch's row from `0x2421`, its edges from `0x2206`, the rows between from `0x22da` |
| `0x2478` | The same for the mirror |
| `0x28c5` | What's on the road and beside it: the cliff's marks from `0x29e7`, signs `0x2a54`, the police `0x2b9e`, obstacles `0x2c57`, cars at the road's end `0x2d00` |
| `0x2dee` | The ground's rows; `0x3306` the mirror's |
| `0x2edc` | The sky and the cliff |
| `0x2f7a` | What's in the mirror; `0x33fb` its sky and cliff |
| `0x349d` | The mirror's frame, the ticket, the road's end's text |
| `0x351a` | Draws or clears the gear lever |
| `0x35c6` | The radar detector; from `0x3615` the wheel, from `0x3655` the mark on it, from `0x36e0` the needles, from `0x37dd` the Corvette's bars and digits, `0x38cd` one of those |
| `0x38eb` | The dealership and its note |
| `0x392c` | The windscreen breaks |
| `0x39eb`, `0x3a18` | A sine; the sine of a ratio's angle |
| `0x3a37` | An edge of the road, row by row |
| `0x3ac2`, `0x3ace` | Draw on the screen; in the view's picture. `0x3af7` copies that to the screen |
| `0x3b1f` | The driving's tick; its simulation from `0x3bea` |
| `0x3bb4` | D and O while driving |
| `0x3c10` | Clutch, lever, wheel, pedals; the wheel from `0x3d7d`, the lever from `0x3de5`, the engine from `0x3eaa` |
| `0x3fad` | The revs for the speed |
| `0x3fe8` | The car along the road; its grip from `0x4021`, across it from `0x40fe` |
| `0x4200` | The next stretch of road; `0x4241` looks 40 further on, `0x467d` puts what's there on the road |
| `0x428d`, `0x42f1` | Oncoming cars; cars going our way |
| `0x438a` | The police car; `0x44a8` in front of us |
| `0x455f` | Cars left behind; `0x45c9` the one furthest ahead |
| `0x45e2` | The radar; `0x4616` sends the police car |
| `0x4b98` | Clears the screen |
| `0x4bd0` | Draws text; `0x9507` in the middle, `0x6c85` sets its colours |
| `0x4d84` | Sets a palette |
| `0x4d96` | Sets the screen's mode |
| `0x5c24` | A key or the joystick, as a direction |
| `0x5d47` | Pause |
| `0x67dd` | Waits for a key; `0x6846` the last one typed, `0x6852` and `0x68f4` what it is, `0x6939` drops them |
| `0x7894` | Starts a wait; `0x7881` sees it out, `0x95b0` and `0x6c3b` until a key |
| `0x768b` | A step of one picture turning into another |
| `0x91cf` | Moves some rows of the screen up or down |
| `0x92a8` | Types a letter of a name; `0x942f` inserts one |
| `0x694a`, `0x698c`, `0x699e` | The timer put back, for a drive, for the screens; the last two by `0x69cf` |
| `0x6a1f` | The timer's interrupt: tunes; its commands' table at `0x6b42` |
| `0x5d95` | How much of a shape the window leaves; `0x4f25`, `0x8442` shift what its left edge cuts |
| `0x6d1c`, `0x6cbe` | Copy a shape to the screen; `0x7a37`, `0x7a5f` and `0x4df1` OR it, `0x7c3b`, `0x7c63` and `0x8308` AND it, `0x7e7c` and `0x8058` XOR it |
| `0x6eab` | Which planes a shape's are; `0x6f16` those of 0, `0x6f6a` those of 1 |
| `0x85d5` | A line |
| `0x8baf` | The driving's random numbers |
| `0x8d8c` | The score lines' checksum |
| `0x8dc7` | The disk check |
| `0x95f4` | The joystick's calibration |
| `0xa12f` | Reads the joystick's port |
| `0xa90e` | C's own `rand` |

## Variables

| Address | What |
|---|---|
| `DS:0x84` | The demonstration is on |
| `DS:0x88` | How many cars; `DS:0x78f2` their names |
| `DS:0xcc` | The palette, 16 bytes |
| `DS:0xde` | The argument the program has to be started with |
| `DS:0x29e`, `DS:0x2a8` | Five words each: a stage's millions of points, and its seconds to beat |
| `DS:0x2b2` | Five more, 250, 233, 291, 333 and 375: the stage's is copied to `DS:0x7f40` (`0x1065`), which nothing reads |
| `DS:0x8be` | The gear lever is shown (D) |
| `DS:0x906` | Place on the road: a pointer to its stretch; `DS:0x912` how far into it, of 90 |
| `DS:0x90a`, `DS:0x90c` | Heading, and where the car points |
| `DS:0x910` | Place across the road |
| `DS:0x914` | Steering, kept within 3,776 each way |
| `DS:0x916` | The gear's ratio |
| `DS:0x919` | The road's curve here, times 64 |
| `DS:0x91b` | Revs; `DS:0x91d` the revs the engine's note is at |
| `DS:0x921` | The joystick moves the gear lever itself (O) |
| `DS:0x927` | Speed; its high byte in miles an hour |
| `DS:0x929` | Driving 0, left 1, stage ended 2, crashed or blown up 3 |
| `DS:0x93a` | Ticks |
| `DS:0x941`, `DS:0x942` | How many oncoming cars, and cars going our way |
| `DS:0x945`, `DS:0x96d` | Oncoming cars, and cars going our way: 8 bytes each. After them the radar trap (`DS:0x99d`) and the obstacle (`DS:0x9a5`) |
| `DS:0xa15`, `DS:0xa1b` | The radar's speeds and the traffic's, by the limit at `DS:0xa21` |
| `DS:0xa23` | What the police are doing; to `DS:0xa2f` the rest of theirs |
| `DS:0xa46` | How far over the police car is as it goes round a car |
| `DS:0xa77` | The clutch is down |
| `DS:0xa78` | Gear |
| `DS:0xa7d` | Where the gear lever is on the screen |
| `DS:0xac5` | The air's drag, by the speed |
| `DS:0x91f` | For how many pictures yet the lever is in sight; `DS:0x922`, `DS:0x923` it has moved, the instruments have |
| `DS:0x938` | The drive has ended at the dealership |
| `DS:0x1383`, `DS:0x13e7` | The car's shapes; the Corvette's others |
| `DS:0x143d`, `DS:0x1437` | How large something is at a stretch; the lowest row that a hill leaves |
| `DS:0x1445` | The wheel is turned left 0, straight 1, right 2 |
| `DS:0x19bb` | The stretch where the cliff hides the road |
| `DS:0x1ff7`, `DS:0x2019` | What's said at a road's end |
| `DS:0x203e` | The marks on the cliff |
| `DS:0x2077` | The engine's note, by its revs |
| `DS:0x2297` | Sines, for whole degrees up to 76 |
| `DS:0x22f2`, `DS:0x2420`, `DS:0x24d6` | 15 times the sine for whole degrees up to 90; 46,080 times it from 45; 256 times the tangent from 45 |
| `DS:0x2532`, `DS:0x2539` | The cracks: how many at each moment, and where each one's points are |
| `DS:0x2b71` | The kinds of road |
| `DS:0x6361` | Where each stage's road starts |
| `DS:0x637c` | The EGA's usual palette |
| `DS:0x6424` | Paused |
| `DS:0x642a` | Ticks since the program started |
| `DS:0x642c`-`DS:0x643f` | The sound: the next step, the tune behind, ticks left of the note `DS:0x6438` and of its end that's silent `DS:0x643a`, the shift for that `DS:0x643c`, what's playing `DS:0x643d`, and what there is `DS:0x643e` (1 one tune, 2 one behind, 4 sound at all) |
| `DS:0x6440`-`DS:0x6451` | The tunes' three repeats: times left, starts, ends |
| `DS:0x6452` | The notes, as the timer chip's divisors; the driving's own three from `DS:0x64fc` |
| `DS:0x6520` | Place in the 256 random numbers at `DS:0x6522` |
| `DS:0x64fc`, `DS:0x64fe`, `DS:0x6500` | The divisors of the engine, the tyres and the radar detector |
| `DS:0x690e`, `DS:0x6910` | The text's colours |
| `DS:0x6b44` | The letters; `DS:0x6e2c` where each is |
| `DS:0x66e8` | The joystick is on; `DS:0x66e9` it has been calibrated? |
| `DS:0x78e6` | Cars left, 5 at first |
| `DS:0x7b16` | Stage, 0 to 4 |
| `DS:0x78ec` | Stretches driven, and then the average speed |
| `DS:0x8098` | The game's points, 32 bits |
| `DS:0x80a4` | Time driven, in steps, and then in seconds |
