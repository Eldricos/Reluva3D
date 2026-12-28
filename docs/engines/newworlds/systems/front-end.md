# Star Trek: New Worlds: the front end and the campaign

> **Status:** done · **Code:** `src/engines/newworlds/ui/front_end.cpp`, `src/engines/newworlds/ui/mission_flow.cpp`, `src/engines/newworlds/formats/campaign.cpp` · **Checked against:** the exe's code, and a recording of the front end (2026-11-15) · **Confidence:** from the code unless marked

## Overview

The game starts with its logo and intro movies, then a main menu of
Win32 dialogs: Single Player Campaign (a race, or the tutorials, and a
mission from the list its progress allows), Create Multiplayer Game,
Game Options, Play Movie, About, Exit. A mission runs its briefing, play
and debriefing, then the next level of the campaign chain; a race's last
win plays its winning movie.

## How it works

### The front end

Traced from STNW.exe (WinMain about 0x4bdf00-0x4be603; the dialogs' procs below). The front end is a set of modal Win32 dialogs (DialogBoxParamA) over a black 640 x 480 x 16 launcher window titled "Star Trek: New Worlds Launcher". All its art is in the exe's own resources: each dialog's background is a full-size SS_BITMAP static, every button a BS_BITMAP (its picture set with BM_SETIMAGE at WM_INITDIALOG), race and resolution buttons push-like auto radio buttons; "disabled" looks are a second button with pale art in the same place, swapped with ShowWindow/EnableWindow. Lists and edits are plain controls drawn white on black (WM_CTLCOLOR*: white text, transparent, the black stock brush). No owner drawing; no front-end art in the .cat archives (inter.bmp, ereg1/2.bmp are the registration wizard's).

- **The launcher's states** (0x65287c, starting at 2): 2 the intro movies (LOGOS.BIK, STNW.BIK; not for a network launch or -lobby), then 1; 3 a race's winning movie (FEDWIN, KLIWIN, ROMWIN.BIK by the alignment, after J9 is won), then 1; 1 the front end: 640 x 480 x 16, `MEDIA\startrek.wav` once (asynchronous), the options reset, game.ini and the command line read, the main menu (or the lobby dialog for -lobby); the menu returning 0 quits; else the dialog's command string (`-level "F1" -alignment federation`, or -create/-join for multiplayer) is parsed and the game runs (0x43c810 -> 0x4df610), its briefing, play, debriefing and next level chained; it returns 1 (back to the main menu: after a quit, a loss not replayed, or a level with no next one), 3 (the winning movie) or 0 (quit).
- **Main menu** (dialog 0x69, proc 0x4bfba0, background bitmap 163: the logo over a black text window): Single Player Campaign (0x418, bitmap 173) opens the single-player dialog; Create Multiplayer Game (0x400, 170) the multiplayer dialog; Game Options (0x458, 180) the options dialog; Play Movie (0x3fd, 169) runs STNW.BIK again (through binkplay.exe from the CD); About STNW (0x402, 168) swaps the read-only text window (0x3fc, the version and copyright text) to the credits; Exit (2, 122) quits. A hidden "Old Interface" button (0x452) would start the engine's own shell (0x4e0090, unreached in the release); dialog 0x7b (an AVI player) is never opened.
- **Single Player Campaign** (dialog 0xa4, proc 0x419d70, background 206: "Race and Difficulty" with Average, Expert, Novice over the race buttons, "Cadet Mode On (Easy Game)" by the checkbox, "Select Mission" over the list): Federation, Romulan, Klingon (0x442-0x444; 193, 195, 194) and Tutorial (0x455, 210) fill the mission list (0x41b) and enable Play; Play (0x43f, 208; Play Disabled 0x46f, 209 until a race is chosen) builds `-level "<short>" -alignment <side>`, sets cadet mode from checkbox 0x47f (0x8575c8: the player's objects' health x 2) and starts; Back (0x43e, 207) returns to the menu. The list (0x419340) is read from `kapla.rse` (as level.dat: short, max players, description; lines with '/' skipped, each numbered from 1), showing descriptions: for a race, J levels and its own letter (F, R, K; T, M, H for the natives), the tutorial C levels; U, D, E never; a race's levels numbered above its progress (game.ini FedLevel=, RomLevel=, KliLevel=, TauLevel=, MetLevel=, HubLevel=, read each time the dialog opens) left out, not greyed; the first entry selected.
- **Options** (dialog 0xb5, proc 0x419820, background 211: "Volume Control", Sound Effects, Music, Voice, "Screen Size"): three sliders 0-127 (0x459 effects, default 127; 0x461 music, 80; 0x462 voice, 127), kept for the session only (never saved); 640 x 480, 800 x 600, 1024 x 768 (0x47b-0x47d; 242, 243, 241) written to game.ini's GAMEXRES/GAMEYRES on Accept Settings (0x463, 213); Cancel Settings (0x40c, 212).
- **Multiplayer Setup** (dialog 0x83, procs 0x417fb0 / 0x417710 for the lobby, background 205; Create 0x409 bitmap 138, Join 0x40a 1013, Cancel 0x40c 139, Host Disabled 0x46a 204, Join Disabled 0x417 159, the races 193, 195, 194; the address labels 202 and 203 by provider; the game name 'Game 1' at 0x634b80, without DirectPlay the status 0x634cac) and the session browser (dialog 0x84, proc 0x41a3f0, background 218, 364 x 332): DirectPlay hosting and joining (game name, service provider, address or phone, player count 2 to the level's maximum, races, a multiplayer level list from kapla.rse without the C levels).
- **The main menu's text**: the version and copyright at [0x653304], the credits at [0x653308] (Latin-1, 0x99 the trademark sign). The button bitmaps are loaded at 0x416f70 (multiplayer), 0x417100 (single player), 0x417260 (options) and 0x417370 (the lobby), just before each DialogBoxParamA.
- **game.ini** ([STNW], GetPrivateProfileString 0x5c0b90): GAMEXRES, GAMEYRES (640 x 480 by default), HIDDENWORLDS (two cheats write it and SIXMULTIPLAYERS), and the races' progress lines.

### The campaign chain

The next level after each, by side, from the level-flow table at
0x659f60 (49 records of {prev[6], next[6]}):

- **Federation:** F1 F2 F3 J1 J2 J3 J4 F8 J6 J7 F12 J8 F14 J9
- **Klingon:** K1 K2 J1 J2 J3 K7 J4 K8 J6 J7 K12 J8 K14 J9
- **Romulan:** R1 R2 J1 J2 J3 J4 R8 R9 J6 J7 R12 J8 R14 J9
- **Training:** C1 stands alone; C4, C5, C6, C7 and C8 run as a chain.
- **No next level:** J9, the bonus missions F15, K15 and R15, the E
  levels and the D levels.

After a mission (0x4decb0, 0x4dfaf0, 0x4de3b0): a pass goes to the next
level, starting with its briefing; a fail replays the same level, its
full briefing included; a quit, J9 or no next level returns to the main
menu. A pass writes the highest level reached to `game.ini`
([level.md](../formats/level.md#campaign-progress)). The game has no saved
games: a mission is always played from its start
([saves.md](saves.md)).

### Against the recording

- Checked against a recording of the front end (2026-11-15 16:53: the main menu, Options, About twice, Multiplayer Setup, Single Player, a mission started):
  - The main menu's dialog units are 8 x 15, not the 7 x 15 fitted to its art: its text window stands at 294, 62 and runs off the screen's right edge (its scroll bar out of sight), the buttons 194 x 22 at 68, 270 and 472 (Exit and Options cut off). The dialog, wider than the screen, stands at its top left corner.
  - Each picture button shows Windows' own light button face either side of its narrower picture, the focus's dotted rectangle on the first control that takes it (Single Player Campaign, Back, the effects slider, Cancel). The sliders are black in a thin grey frame, a light line for the channel, a light 10 x 21 thumb. The lists and text boxes have a thin frame, grey above and left, white below and right; the multiplayer status box a raised one.
  - Multiplayer Setup opens with Create and Join disabled whatever DirectPlay does (until a race is chosen), the Cable/DSL box hidden, the player count 2 with its arrows, and its list the joint J levels then the head-to-head D levels, the first selected. Reluva's now so.
  - The Cadet Mode box starts unticked; About pressed again shows the credits from their top again; a double click on a mission does nothing (Play starts it). As Reluva's.

## In Reluva

`FrontEnd` (`src/engines/newworlds/ui/front_end.cpp`) lays out every
screen from the exe's own dialog templates (RT_DIALOG, read at run time;
dialog units by the dialog's font: MS Sans Serif 8 at 6 × 13, Times New
Roman 10 at 8 × 15) and draws them with its own bitmaps (RT_BITMAP): none
of the art or text is copied into Reluva, so the front end needs the
player's `STNW.exe`. Lists and text windows are written in the game's
`fe8pt` font, white on black; the selection, check box and scroll bar as
Windows' classic controls. Multiplayer Setup is shown as the game shows it
with no DirectPlay: Create and Join disabled, the status "Could not
initialize DirectPlay". Game Options' volumes are the mixer's for the
session (the music the missions' own at twice the slider); the screen size
is written to `game.ini` and used from the next mission. The mission's run
(`src/engines/newworlds/ui/mission_flow.cpp`) chains the levels; the
data viewers are behind Tab on the main menu, and without `STNW.exe` they
come up alone. Tests: `tests/engines/newworlds/unit/front_end.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given (WinMain
  about 0x4bdf00-0x4be603, the dialogs' procedures).
- **How it was checked:** against a recording of the front end
  (2026-11-15 16:53: the main menu, Options, About twice, Multiplayer
  Setup, Single Player, a mission started).
