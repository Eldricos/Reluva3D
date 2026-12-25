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
| `0x0243` | Reads `CARS.TXT` |
| `0x0d75` | Reads a car's `.SS` |
| `0x10d9` | Reads the car's `.BIN` to `DS:0x268f`, 1,238 bytes asked for |
| `0x1370` | Reads `SCORES`; `0x1630` writes it |
| `0x1e22`-`0x1e69` | The driving's drawing loop |
| `0x1ec0` | After a wreck |
| `0x1f4e`, `0x1f93` | Set up a stage; a car at its place |
| `0x2013` | Copies the driving's state for drawing |
| `0x351a` | Draws or clears the gear lever |
| `0x3653` | The mark on the steering wheel; from `0x36e0` the needles, from `0x37dd` the Corvette's digits |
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
| `0x6a1f` | The timer's interrupt: tunes; its commands' table at `0x6b42` |
| `0x6d1c`, `0x6cbe` | Copy a shape to the screen; `0x7a37` and `0x4df1` OR it, `0x7c3b` and `0x8308` AND it |
| `0x6eab` | Which planes a shape's are; `0x6f16` those of 0, `0x6f6a` those of 1 |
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
| `DS:0x2a8`, `DS:0x2b2` | Five words each, a stage's good and slow times? (98, 134, 131, 123, 153 and 250, 233, 291, 333, 375) |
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
| `DS:0xac5` | The air's drag, by the speed |
| `DS:0x2077` | The engine's note, by its revs |
| `DS:0x2297` | Sines, for whole degrees up to 76 |
| `DS:0x2b71` | The kinds of road |
| `DS:0x6361` | Where each stage's road starts |
| `DS:0x637c` | The EGA's usual palette |
| `DS:0x6424` | Paused |
| `DS:0x6452` | The notes, as the timer chip's divisors |
| `DS:0x6520` | Place in the 256 random numbers at `DS:0x6522` |
| `DS:0x64fe` | What the tyres do, for the sound |
| `DS:0x690e`, `DS:0x6910` | The text's colours |
| `DS:0x6b44` | The letters; `DS:0x6e2c` where each is |
| `DS:0x66e8` | The joystick is on; `DS:0x66e9` it has been calibrated? |
| `DS:0x78e6` | Cars left, 5 at first |
| `DS:0x7b16` | Stage, 0 to 4 |
| `DS:0x80a4` | Time driven, in steps |
