# Family Feud: addresses

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Every routine of the game's own code, `0x02f9` to `0x830c`, has been read.
The names are ours: the program has none. "Compared" says how a routine was
held against a rebuilt one: **files** (the formats' readers and pictures),
**games** (whole games), **answers** (the matcher and the typing), **screens**
(whole games, every picture), or not at all ([TESTING.md](../TESTING.md#against-the-originals-own-code)).

## The game's routines

### The game and its rounds

| Address | What | Compared |
|---|---|---|
| `0x02f9` | Main: command line, credits, title, then each game to "another?" | games |
| `0x1734` | A family's turn. Arguments: whether strikes count, whether the whole family is asked, name, family (1 or 2). Gives the answer's place, or −1 | games |
| `0x1c2f` | A player passes or plays. Second argument: whether it's straight after the face-off | games |
| `0x1e69` | The computer passes or plays | games |
| `0x1f75` | The computer's turn. Arguments: how many answers, whether strikes count | games |
| `0x5d11` | Everything set for a new game | games |
| `0x5f4e` | The face-off, 6 KB. Written out four times over, by who rang and who's asked | games |
| `0x46cf` | One family or two | games |
| `0x2dae` | Chooses and reads the questions, for the rounds or Fast Money; writes `flags.ff` | files, games |

### Fast Money and the end

| Address | What | Compared |
|---|---|---|
| `0x231f` | Fast Money. Argument: the family | games, screens |
| `0x29c1` | Shows and scores the answers of the first or the second | games, screens |
| `0x5aca` | Adds Fast Money's winnings to the round scores' | games |
| `0x573c` | The total won, and its banner | games, screens |
| `0x27ef` | The computer's excuse | games, screens |

### Names and champions

| Address | What | Compared |
|---|---|---|
| `0x47c9` | A family's name: reads `champs.lst`, picks from it, or types | files, games |
| `0x500b` | The winner put into the list, a champion that lost taken out, and the file written | games |
| `0x5215` | A champion that lost to the computer taken out, and the file written | games |
| `0x5305` | The list put in order | games |
| `0x539c` | The champions' screen. Argument: which one is marked, 20 for none | games, screens |

### Answers

| Address | What | Compared |
|---|---|---|
| `0x7b04` | The matcher. Arguments: the answers, what's typed, how many. Changes what's typed | answers |
| `0x80f2` | One pattern against what's typed | answers |
| `0x8271` | Copies one wording without its `+` | answers |
| `0x82be` | Whether a character is neither letter, digit, `+` nor `~` | answers |
| `0x411a` | Types a line, no clock. Arguments: where to, x, y, room | answers |
| `0x439d` | The same against the clock, with the seconds left. Gives those left, or −1 | answers |
| `0x5cea` | Clears a line | games |

### Keys, time and sound

| Address | What | Compared |
|---|---|---|
| `0x432d` | Waits for a key: its character, or 0 for one without | screens |
| `0x4fe6` | Waits for a key: its scan code | screens |
| `0x4352` | A line of a file, its CR dropped and 33 taken from each character | files |
| `0x789f` | Whether a key is waiting. Drops the keys without a character, but for F1 | screens |
| `0x786d` | Waits sixteenths of a second | screens |
| `0x78c3` | The clock's low word, for the random numbers | screens |
| `0x78ce`, `0x795f` | Sets the clock to 64 ticks, and back. The second puts DOS's time right | screens |
| `0x79ed` | Plays a tune. Arguments: the tune, its tempo | files |
| `0x7a24`, `0x7a2b`, `0x7a37` | Stops, holds and goes on with the tune | no |
| `0x7a4b` | The timer's interrupt: the notes | files |
| `0x7abb`, `0x7ac2`, `0x7ac6`, `0x7ae2` | The count of ticks and the key, read for the above | no |

### Drawing

| Address | What | Compared |
|---|---|---|
| `0x3633`, `0x37b3`, `0x3818` | Read the pictures, a face-off's file, the fonts | files |
| `0x38a8` | The title | files |
| `0x3914` | The face-off. Arguments: member, 0 for standing or who rings | files |
| `0x3ab3` | A family. Arguments: family, what it does (0 stands, 1 is glad, 2 is sorry, 3 turns to), who to, whether to draw it whole | files |
| `0x3d37`, `0x3da2` | The whole family; one person's frame | files |
| `0x3c17` | Who plays Fast Money | files |
| `0x3ca8` | The winner's banner | files |
| `0x3e61` | A picture put on the screen. Arguments: y, x, rows, bytes to a row, from where | files |
| `0x3e24` | Keeps the screen's top 70 rows, the board, to be put back after the strikes | screens |
| `0x3f12` | The board with its covers. Second argument: Fast Money's | files |
| `0x3fc0` | Opens a place | files |
| `0x4008` | One, two or three crosses over the board | files |
| `0x5557` | Opens the answers left after a round | games |
| `0x5d74` | An answer and its points on the board: its first wording, without `+`, in capitals, 18 letters at most | games |
| `0x58f9` | The pot, and with 1 both scores too | games |
| `0x56c0` | A strike's mark at the side, and counts it | games |
| `0x55ea`, `0x5633`, `0x5649` | Clear the scores, the clock's place, the strikes' marks | screens |
| `0x5666` | "Used already", and waits | games |
| `0x5c2a` | Whose turn it is (0), whose chance to steal (1), who takes over (2), and waits | games |
| `0x5b16` | The question, in two lines if it's long: cut at the last space up to the 38th character | screens |
| `0x5edd` | A text: 9 pixels to a character, 4 to a space | screens |
| `0x5ba0`, `0x5bc7`, `0x5bee` | Clear and fill boxes | screens |
| `0x5c15` | Clears the screen | screens |
| `0x54a4` | The credits | screens |

In Fast Money's second half a test meant to put one-digit points further to
the right looks at the wrong thing (`0x2c86`), so all of the first member's
are put at the same place.

## The library's routines it calls

A graphics library and Lattice C's runtime, not read further than what they
do.

| Address | What |
|---|---|
| `0x830c`, `0x84d5`, `0x8815` | Load an ESI font, draw a character, draw a text |
| `0x8697`, `0x919d`, `0x8fb1` | Start the fonts and the graphics, set the mode |
| `0x86cc`, `0x888f`, `0x8731`, `0x8766`, `0x8e89`, `0x912e` | A frame, a line, a box by its size, choose a font, a circle, fill a box |
| `0xb3e6`, `0xb4ff`, `0xb518` | Compare long numbers, make a routine's frame, leave the program |
| `0xb66e`, `0xb5a3`, `0xb614`, `0xb847`, `0xb86b`, `0xbd0a` | `fopen`, `fclose`, `fgetc`, `fprintf`, `fscanf`, `unlink` |
| `0xba86`, `0xba93`, `0xbaa1` | `open`, `close`, `read` |
| `0xb9f9`, `0xbbf0`, `0xbc06` | An interrupt of the BIOS, and copies between segments |
| `0xbc73`, `0xbc8c` | `rand`, `srand` |
| `0xbc55`, `0xbf41` | `puts`; a character to a file, or with −1 what's kept for it |
| `0xbd34`, `0xbd60`, `0xbdc2` | `sprintf`, and numbers into text |
| `0xbe4e`, `0xbe6b`, `0xbe8a`, `0xbe9f`, `0xbeb6`, `0xbf1f` | `strcat`, `strcmp`, `strcpy`, `strlen`, `strncmp`, `toupper` |

## Variables

| Address | What |
|---|---|
| `0x3190`, `0x3196` | `mono`; whether sound is on |
| `0x3192`, `0x3194` | The member who faces off, and the round, both from 0 |
| `0x3198` | Strikes |
| `0x319a` | Who plays the board: 1 is family 1, 0 is family 2, −1 nobody yet |
| `0x319c` | Whose turn in the family |
| `0x319e` | Whether family 1 rang |
| `0x31a0`, `0x31a2` | Each family's place in the champions, 20 for none |
| `0x31a4` | Whether an answer was found after a face-off both missed |
| `0x31a6` | How many answers are open |
| `0x31a8` | The pot, 32 bits |
| `0x31ac`, `0x31b0` | The scores, 32 bits |
| `0x31b4`, `0x31b8` | What each family has won before, 32 bits |
| `0x907c` | The kept board |
| `0xca4c`, `0xca5c` | The families' names, 16 bytes each |
| `0xca6c` | Five questions, 80 bytes each |
| `0xcbfc`, `0xcc06` | How each opens, and how many answers it has |
| `0xcc10` | The points: 15 words to a question |
| `0xcca6` | The answers: 15 of 60 bytes to a question |
| `0xde3a` | Which are open: 15 words to a question. Only as many are cleared as the questions read have answers |
| `0xded0` | Ten champions, 20 bytes each: name, then winnings in 32 bits |
