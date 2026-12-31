# Parker Brothers Classic Card Games: the program in the emulator

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

December 2026. A throwaway host, outside the repository, ran the unchanged
`ClassicCard.exe` in [the x86 emulator](../../../../../common/x86/README.md),
with the stand-ins there were and rough ones for those missing. It decided
the way the engine works ([PLAN.md](../PLAN.md#decisions)).

## How far it got

| Tried | Result |
|---|---|
| Logos and intro movies | Play, through the game's own `SMACKW32.DLL` run in the emulator |
| Signing in, characters, choosing a game | Work |
| Single Player, all nine games | Each deals, and waits for the player. In Gin Rummy, Mille Bornes, Rook, Spades and Free Parking the computer's players were seen to play or bid |
| The **?** menu, and saving a game | Work: *Your game has been saved* |
| Sound | Music and effects reach the mixer; nobody has listened to them |
| Hot Seat | Its set-up screen opens |
| `UseDirDraw` off | Draws the same through GDI, at several times the work |
| DirectDraw in a window | Garbled: the program expects a desktop of 256 colours |
| Loading a saved game, a game played to its end, the tutorials, network play, running with no CD | Not tried |

The program draws all the time, over 800 times a second, and never calls
`Sleep`, so the host has to pace it.

## What the emulator lacked

All but DirectPlay's are there now
([Again, with the stand-ins](#again-with-the-stand-ins)).

| Missing | What the game does with it |
|---|---|
| DirectDraw's class through `CoCreateInstance`, giving the interface asked for | Makes `IDirectDraw2`. Only `DirectDrawCreate` and `DirectDrawCreateEx` were there |
| WINMM's memory files: `mmioOpenA` with no file name, and `mmioWrite` | Every sound effect. Without them each game stops as it starts |
| `IsChild`, `PtInRect` (32-bit), `RegQueryInfoKeyA`, `GetProfileIntA`, `WriteProfileStringA`, the clipboard's functions, comdlg32's two file dialogs | The menus call `PtInRect` all the time; the dialogs and the clipboard were never reached |
| `IDirectPlay4A`, and `DirectPlayCreate` (`DPLAYX.dll` by number, 1) | Lists the kinds of connection. Without it only Hot Seat can be chosen |

### Again, with the stand-ins

The same host, with its own versions of these taken out and
`provideXpCalls` asked for (31 December 2026): no import is missing but
`DirectPlayCreate`, which still fails, and each of the nine games deals.
Not reached: the file dialogs, saving again, and the clipboard. The
program's text boxes cut, copy and paste on Ctrl+X, C and V (0x4d5845),
but Ctrl+V in the box for the first player's name does nothing, though
the character reaches the program (0x41b043). Names can be typed in
capitals, which they couldn't before
([windows.md](../../../../../common/x86/windows.md)).

## How the host was set up

- The install as `C:\Classic\` (the program's folder has to end with a
  backslash), the CD as drive D:, labelled `PBCLASSIC`, a CD drive.
- Settings: `UseDirDraw` and `DirDrawFullScreen` `TRUE`,
  `DirDrawBitDepth` `8`, `Display Resolution` `800 x 600`, and
  `INSTALLPATH`.
- A screen of 256 colours offered by DirectDraw
  (`DirectX::offerPalettized`), and Windows 98's GDI (`useEraGdi`).
- `DirectSound::provideVersion8` before the program is loaded, or it has
  no DirectSound by class.
- `DirectPlayCreate` failing.

## The clicks

At 800 by 600, with `nomovies.txt` there and no players yet. The program
asks for a name straight away; the trial typed `tom`, then clicked, 2 or
3 seconds apart:

| Click | What |
|---|---|
| 358, 434 | OK, for the name |
| 766, 580 | Forward, to the choice of game |
| One of the games, below | |
| 464, 470 | Single Player (Multiplayer is 334, 470) |
| 40, 565 | **?**, in a game |
| 185, 375 | The disk: save or load |
| 344, 431 | Save (Load is beside it, at 400, 431) |

| Game | Click | Game | Click |
|---|---|---|---|
| Gin Rummy | 185, 490 | Rook | 530, 115 |
| Free Parking | 140, 355 | Cribbage | 630, 240 |
| Spades | 170, 230 | Mille Bornes | 655, 360 |
| Rack-O | 270, 125 | Solitaire | 614, 490 |
| Hearts | 400, 95 | | |
