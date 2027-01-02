# Mysterious Journey II: plan

## Goal

The English North American release (Detalion, The Adventure Company,
2003, three CDs; sold in Europe as Schizm II: Chameleon), imported once
from its install folder or from its CDs without running its installer, and
played in Reluva's window with no CD: the logos, the menus, the opening,
all 27 worlds with their puzzles, films and conversations, saving and
loading, the ending and the credits.

### Why it can be done

- **The game is LithTech Jupiter, hosted whole.** The engine is one
  program, and the game's rules and puzzles are 4.5 MB of compiled code
  beside it ([files.md](formats/files.md#the-programs)). Nothing there is
  packed or protected, and it uses only public interfaces.
- **A trial ran it.** In Reluva's x86 emulator, with about 40 small
  stand-ins added, the shipped program played its logos, menu and opening,
  and started each of its 27 worlds
  ([hosting-trial.md](research/hosting-trial.md)).
- **The emulator is fast enough; drawing on the processor isn't.** Most
  worlds would run at 40 frames a second or more if drawing cost nothing,
  and the heaviest at 26 to 33 *(inferred)*. With it, Ansala Village ran at
  13.
- **The CDs can be read without the installer**
  ([cabinets.md](formats/cabinets.md)), and the archives are simple
  ([rez.md](formats/rez.md)).

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the engine `lithtech` in the family
   layout, with this game as `mj2`; its pages; the English release
   recognised by its files, with its icon, details and readme.
2. **Hosting** (done): `Lithtech.exe` run as shipped, by a command of
   `reluva-tool`, with the missing stand-ins written properly in
   `src/emulation/x86/`, tested and documented there. The keyboard and the
   bones' blending are mended here. Gate: a new game goes from the menu
   through the opening into the first world; the player walks, opens
   something, saves, quits and loads; and every world still starts. How it
   runs: [running.md](systems/running.md).
3. **Drawing on the GPU** (written, its gate not yet met: 22 worlds of
   27 at 30 frames a second when last measured, 7 at 60): all this game
   draws, pixel shaders (one or two, in 23 of the worlds) and cube textures
   (in 17) included, is drawn on the GPU, and lighting vertices and
   setting triangles up is shared among the processor's cores. Gate,
   measured at 1024 by 768 on an ordinary computer with a GPU: 30 frames a
   second where each of the 27 worlds starts, and 60 in most. How it's
   measured: [TESTING.md](TESTING.md#speed). What's known so far:
   [running.md](systems/running.md#in-reluva).
4. **Playing in the launcher:** the window, mouse and keyboard, sound and
   music checked by ear, pausing, the options, and saves in the player's
   folder. Gate: an hour's play by a person from a new game.
5. **Import:** the installed folder, or the three CDs as discs, folders or
   images. The CDs need a reader of Microsoft cabinets with LZX and MSZIP,
   shared in `src/common/` with a page in `docs/common/`, and the rule for
   [calls near the end of a block](formats/cabinets.md#calls-near-the-end-of-a-block),
   whose exact limit is still to be found. Gate: the CDs alone give
   the installed files, byte for byte. *Verify Game Files* follows.
6. **Readers and the data viewer:** archives, textures, models, worlds,
   sounds, voices with their lip-sync, and text, with commands of
   `reluva-tool` that list, extract and check them all.
   Gate: every file of the six archives is read or listed as unknown.
7. **The whole game:** each world's puzzles, films and conversations, by a
   scripted route where one can be made. Anything the emulator does
   differently goes in `KNOWN_DIFFERENCES.md`.
8. **The launcher checklist and a playthrough:** every item of the
   [launcher checklist](../../../../launcher-integration.md#checklist); the
   basic engine test on made-up files; the game-files test (`RELUVA_MJ2`);
   a whole playthrough by a person, compared with the original.

The shared work (the stand-ins of phase 2, the drawing of phase 3 and the
cabinet reader of phase 5) can go in branches of its own (`common/...`)
first, if wanted. Phases 5 and 6 don't wait for 3 and 4.

### Risks

- **Speed on slow computers.** Without a GPU the game is too slow at its
  usual size, and slowness feeds itself: at 1.4 frames a second the
  Airfield's steam cost 380 million instructions a frame, against 9
  million at a steady 30. If a frame takes too long, the game's clock may
  have to be held back. The heaviest worlds may also need the engine's
  busiest functions replaced by native ones.
- **Drawing on the GPU** is shared code that other games use. The
  processor's drawing stays as the reference to check it by.
- **The original has to be seen running,** on Windows, to know what is
  right: the water and glow effects, bump mapping, sound in space and the
  characters' lips above all. What can't be compared stays in
  `UNCONFIRMED.md`.
- **Other releases haven't been seen:** the European ones, and the digital
  one sold today, may have other programs and archives.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Host the shipped program, rather than reimplement the engine and the game | Its rules and puzzles are 4.5 MB of compiled code, not data. The trial reached every world with small additions. The game behaves as the original does, and the work goes into Direct3D 8, which other games can use |
| December 2026 | Keep the whole program hosted, rather than a native engine with only the game's two libraries emulated | That way would need the renderer, physics, animation and effects written anew behind LithTech's interfaces. It stays the fallback if phase 3's gate can't be met |
| December 2026 | One engine, `lithtech`, in the family layout, with this game as `mj2` | The engine is a general one, with other games on it. Schizm II would get its own id if its files differ. No other LithTech game has been checked yet |
| December 2026 | No LithTech or No One Lives Forever source code is read, nor anything written from it | Copies of it are public, but no owner's free licence for them was found, and No One Lives Forever's came under a restrictive one. [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) allows neither. Names come from the game's own files; formats from its bytes and its programs |
| December 2026 | Pages and tools by fans are used for facts only where they weren't made from that source code; where that isn't known, they aren't used | The same. Each page says which it used |
| December 2026 | The CDs' decoder follows Microsoft's published cabinet and LZX documents; cabextract and 7-Zip are used only as programs, to check output | Their code isn't needed, and both give the same wrong bytes at the ends of blocks |
