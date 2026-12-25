# Family Feud: research notes

Working notes, kept as they were written: they don't follow the page
templates, and they may hold guesses since settled or corrected. What the
engine relies on is on its pages in [formats/](../formats/) and
[systems/](../systems/), each with its source.

Addresses are in the code of `menu.exe` (MD5
`b2419a8e5a75b5ab3569374b194da564`), from its start: 0x200 less than the
place in the file. Those of variables are in its data segment, which starts
0xdb70 into the code.

| File | Contents |
|---|---|
| [addresses.md](addresses.md) | Every routine of the game's own code, the library's that it calls, and its variables |
