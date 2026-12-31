# The Haunting of Majesty Manor: encrypted pictures (`.xpng`)

> **Status:** decoded · **Code:** none yet · **Checked on:** the CD release's 1,928 files, every one decrypted and read · **Confidence:** confirmed

## Overview

The game's pictures: rooms, objects to find, screens and buttons. Each is
an ordinary PNG file, encrypted. Scripts name a picture without its
extension. All 1,928 are in `ghost_hunter/`.

| Colours | Files |
|---|---|
| Red, green, blue and transparency, 8 bits each | 1,919 |
| Red, green and blue | 9 |

Decoded, they come to 70 million pixels.

The 31 plain `.png` files are Torque Game Builder's own (29, in
`common/gui/images/`) and two of the game's.

## Layout

The whole file is one stream, with no header:

- **The cipher** is AES with a 256-bit key, in CBC mode, its first block
  combined with 16 bytes of 0.
- **The key** is the SHA-256 of a short text in the program, at 0x683344.
- **The end** is filled with bytes of 0 to a whole block of 16. They
  come after the PNG's last chunk, so a PNG reader ignores them.

The game's saves are encrypted the same way, with the same key
([xav.md](xav.md)).

## In Reluva

Not read yet. Reluva's AES-256 and SHA-256 decrypt them;
[the plan](../PLAN.md#phases) says where those are, and has the pictures
in phase 4. The key will be read from the player's own copy of the
program, not written in Reluva.

## Sources and checks

- **Where the facts come from:** `GHOST Hunters.exe`: 0x580ba6 asks for a
  cipher by its name and gives it the text, which 0x581ad4 hashes.
- **How it was checked:** a script of ours decrypted all 1,928 files. Each
  starts with a PNG's signature and a header whose checksum is right, and
  has only 0s after its end. Reluva's own AES-256 and SHA-256 give the
  same bytes.
