# Parker Brothers Classic Card Games: the program

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

`ClassicCard.exe`, read with `objdump` and `strings`, and in part tried in
the emulator ([trial.md](trial.md)).

## What it is

1,823,744 bytes, linked 9 March 1999 with Visual C++ 5, and called
`Classic.exe` inside. Its C runtime is the debug one, linked in, so it
checks its memory all the time (`HeapValidate`, `IsBadReadPtr`). Its code
isn't optimised, and it has no relocations: it must load at `0x400000`.

| Section | Address | Size |
|---|---|---|
| `.text` | 0x401000 | 0x19dd50 |
| `.rdata` | 0x59f000 | 0x52c9 |
| `.data` | 0x5a5000 | 0x15800 in the file, much more in memory |
| `.idata` | 0x77e000 | 0x1b18 |
| `.rsrc` | 0x780000 | 0x291c |

The checks' messages keep its source files' paths, which show its parts:

- `C:\ClassicSrc\Game\` and `C:\ClassicSrc\network\`: the games.
- `C:\core\`: Random Games' own library: DirectDraw, sprites, text, menus,
  files, registry.
- `C:\newcore\Nib\Src\`: network play, over DirectPlay.
- `D:\New Core\Sound\Src\`: sound.

## What it calls

KERNEL32 (123 functions), USER32 (53), SMACKW32 (16), GDI32 (15), WINMM
(12), MSACM32 (11), ADVAPI32 (7), WING32 (4), WSOCK32 (4), ole32 (3),
comdlg32 (2), and one each from COMCTL32, DDRAW and DPLAYX.

It makes these through COM:

| Class | Interface asked for | Where |
|---|---|---|
| DirectDraw, `{D7B70EE0-4340-11CF-B063-0020AFC2CD35}` | `IDirectDraw2`, `{B3A6F3E0-2B43-11CF-A2DE-00AA00B93356}` | `0x40512b`; then calls its `Initialize` |
| DirectSound, `{47D4D946-62E8-11CF-93BC-444553540000}` | `IDirectSound` | |
| DirectPlay, `{D1EB6D20-8923-11D0-9D97-00A0C90A43CB}` | `IDirectPlay4A`, `{0AB1C531-4745-11D1-A7A1-0000F803ABFC}` | |

Sound effects are unpacked with ACM from one of WINMM's memory files to
another: `mmioOpenA` with no name (`0x578d53`), then `mmioWrite`
(`0x5791a8`, `0x5792e7`).

## One of two games

The program holds the code of *Milton Bradley Classic Board Games* too:
its pictures' names, its source files (`Pente\CPenteAI.cpp`,
`checkers\CCheckersGame.cpp`, `connect4\ConnectFour_AI.cpp`), and its
games: Backgammon, Checkers, Chess, Connect 4, Dominoes, Parcheesi and
Pente. A flag at `0x7028cc` picks `ClassicCard.mnu` or `ClassicBoard.mnu`
(`0x561519`). The setup names a `ClassicBoard.exe`. A comment in
`Menu/dialogs.inc` calls the two *Hasbro Classic Games*, which the engine
is named after.

## Its settings

From `HKEY_LOCAL_MACHINE\Software\Hasbro Interactive\Classic`, read
through `0x418ade`:

| Value | What |
|---|---|
| `UseDirDraw` | `TRUE` or `FALSE`: DirectDraw or GDI |
| `DirDrawFullScreen` | `TRUE` or `FALSE` |
| `DirDrawBitDepth` | 8 for 256 colours |
| `Display Resolution` | As `800 x 600`. With none, it asks for a screen of -1 by -1 (`0x405256`) and draws nothing |
| `Multimode`, `Guid`, `CurrentDirectory` | Not traced |
| `PALFILE` | The CD's path, once found (`0x403339`) |
| `INSTALLPATH` | Where it's installed |

## How it finds its files

- **The CD:** every drive from C: up is searched, folder by folder, for
  `Classic.pal` (`0x403313` to `0x403547`), and what it finds is kept in
  `PALFILE`. With none it asks *Cannot Find Classic CD! Try Again?*
- **A file:** first in the program's folder, in the one for its kind
  (`Data`, `Menu`...), then on the CD, then in the current folder. A
  second try joins the current folder and the file's with no backslash
  between (`C:\ClassicData\...`), and never finds anything.
- **A movie:** `<drive>:\Ace Smacks\<name>.smk` (`0x562576`).

It writes its players and saved games in its own folder.

## Its developers' ways in

Both files are looked for in the current folder, and only have to be
there:

- **`nomovies.txt`** skips the movies (`0x5625c2`, `0x5625f1`). Tried: it
  works.
- **`quickgame.txt`** makes two games shorter (`0x5613d9`): Mille Bornes
  goes to 2,000 points instead of 5,000 (`0x4dc8bf`), and another, Rack-O
  by the pictures its code names nearby, to 100 instead of 500
  (`0x507a25`). Not tried.

**Three numbers on the command line** (`0x5613f5`) are kept at `0x7028e8`.
When the first isn't 0 the program skips its first screens (`0x56187d`)
and sets up a game across the network (`0x5658a7`), as a matchmaking
service would start it. Not tried: there's no network play to try it with.
They're no way to a saved game.
