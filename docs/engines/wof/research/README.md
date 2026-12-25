# Wheel of Fortune: research notes

Working notes, kept as they were written: they don't follow the page
templates, and they may hold guesses since settled or corrected. What the
engine relies on is on its pages in [formats/](../formats/) and
[systems/](../systems/), each with its source.

Addresses are offsets in the unpacked program's first segment
([menu-exe.md](../formats/menu-exe.md)). The names are ours: the program
has none.

| File | Contents |
|---|---|
| [functions.txt](functions.txt) | The program's functions, by address and name |

`tools/wof-re/disasm.py` reads `functions.txt` (`<address> <name>` a line),
so it keeps its form.
