# Cheats

There are none: no cheat codes, no options, and no debug mode a player can
turn on. Looked for in December 2026 in the English release's DEEP.EXE
(SHA-256 `a3735701…a9683c1`), from a disassembly of its whole code object
and its string list. H unless marked.

* **Command line.** 0x1099A takes the first argument that doesn't start with
  `-` as the name of the game's link files (`DS9.LCC` and so on; `DS9` is
  what the player types). Every argument that does is answered with
  "%s is an illegal option" (0x502DC). No option exists.
* **Keyboard.** All keys are read by 0x2E24F (the last key pressed) and
  0x2E2F3 (waits for one). Their callers, and what each compares with:

  | Caller | Where | Keys |
  |---|---|---|
  | 0x10362 | no CD, at the start | Esc quits |
  | 0x10845, 0x18D38 | a message; the copyright notice | any |
  | 0x13181 | asking for the other CD | Esc |
  | 0x215C9, 0x218B2 | a saved game's name (0x21582) | typed into the name, which is compared with nothing |
  | 0x229B3 | the credits | Esc |
  | 0x22A3F | a wait of some time (0x22A1C) | any |
  | 0x23FD6 | a scene waiting for the player | M: the deck map |
  | 0x24659 | the deck map | Esc |
  | 0x26191, 0x26993 | videos | Esc |
  | 0x24174 | a text input (0x2410D) | nothing calls it |
  | 0x24B45, 0x2659B, 0x27F5E, 0x2B31B, 0x2C43B | only with the debug flags below set (0x2B31B gets 0x7144C as an argument, from 0x2C3E5) | Esc, `b`, space, any |

* **Debug flags.** 0x71504, 0x71510, 0x71458, 0x7144C, 0x71EC7 and 0x71EC9 are
  each written once, with 0, as the program starts (0x100D7..0x10174).
* **Scripts.** No scene or dialogue script (`reluva-tool stharbinger script`)
  has "cheat" or "debug" in a name; the few lines of dialogue with "cheat"
  are the characters'. The scripts weren't read through for a shortcut a
  click could take: that would be part of the game as it was made, and is
  the same for every player.

Saved games can be edited, as any file can.
