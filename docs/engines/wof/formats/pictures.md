# Wheel of Fortune: pictures (`WHEELS.DAT`, `VALUES.DAT`, `CHAMPS.DAT`, `GIRL.DAT`)

> **Status:** partial · **Checked on:** the 1987 release's four files, every record · **Confidence:** layout confirmed; behaviour from the code

## Overview

Everything the game shows that isn't drawn by its code or typed in the
PC's letters: the wheel, the wedge at its pointer, the champions screen's
heading and the hostess.

## Layout

All numbers are little-endian. **Pixels** are 2 bits each, as in the CGA's
memory: the leftmost of a byte's four is in its high bits. Rows follow each
other from the top, with nothing between them. The four colours are in
[screen.md](../systems/screen.md#colours).

### With a header

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Width in bits, twice the pixels |
| 2 | 2 | Height in rows |
| 4 | width / 8 × height | The pixels |

| File | Records | Bytes each | Pixels | What |
|---|---|---|---|---|
| `WHEELS.DAT` | 144 | 1,300 | 72x72 | The wheel, turned: 48 for each of three rounds |
| `VALUES.DAT` | 72 | 380 | 20x75 | The wedge at the pointer: 24 for each round |
| `CHAMPS.DAT` | 1 | 2,564 | 320x32 | The champions screen's heading |

`CHAMPS.DAT` is 2,688 bytes: the 124 after its picture are zeros, and the
game doesn't read them (`0x14c3`).

### `GIRL.DAT`

No headers: 20 pictures, each followed at once by its mask, of the same
size. The sizes and offsets are in the program, at `0x456` in its data
([menu-exe.md](menu-exe.md)); an offset counts the pictures alone.

| Pictures | Pixels | What |
|---|---|---|
| 0 | 24x63 | Turning at the board's right |
| 1, 2 | 24x63 | Walking left |
| 3 to 6 | 24x63 | Turning a letter in each of the four rows, from the right |
| 7, 8 | 24x21 | Clapping at the right: her middle only |
| 9 | 24x63 | Turning at the board's left |
| 10, 11 | 24x63 | Walking right |
| 12 to 15 | 24x63 | Turning a letter in each row, from the left |
| 16, 17 | 24x21 | Clapping at the left |
| 18, 19 | 40x63 | Standing at the right, and at the left |

What she's doing in 7, 8, 16 and 17 is *(inferred)* from their being shown
in turn while the wheel spins.

## Behaviour

- **The wheel and wedges** for a round are read as it starts, one round's
  after another's in each file (`0x0d77`). The wheel turns by going
  down through its pictures, and the wedge goes down one each time the
  wheel comes to an even one (`0x0bd4`): it's half the wheel's number,
  rounded up, and 47's is 0.
- **The hostess** is drawn through her mask: a pixel is what was there AND
  the mask, OR the picture (`0x283d`).

## In Reluva

Not read yet. The pixels are as [cga.md](../../../common/graphics/cga.md)'s
code reads them.

## Sources and checks

- **Where the facts come from:** the code that reads each file (`0x0d77`,
  `0x143d`, `0x14c3`) and draws it, compared with the files.
- **How it was checked:** every header in the three files is as the table
  says, the records fill the first two exactly, and the hostess's 40
  pictures and masks fill hers. All were seen on the screen of the running
  original.
