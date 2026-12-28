# Star Trek: New Worlds: the GUI archives (`fedgui`, `kligui`, `romgui`, `glblgui`)

> **Status:** decoded · **Code:** `src/engines/newworlds/ui/game_ui.cpp` · **Checked on:** the four GUI archives of the retail install · **Confidence:** confirmed unless marked

## Overview

`fedgui.cat`, `kligui.cat`, `romgui.cat` (one per side) and `glblgui.cat`
(shared). Checked October 2026: they hold only pictures (`.lbp`, chunk tag
`0x16`; all 748 decode, see [lbp.md](lbp.md)), fonts ([fif.md](fif.md)) and,
in `glblgui`, sounds and `frend.stb`. No interface layouts: where the
pictures go on screen is in STNW.exe's tables
([interface.md](../systems/interface.md#the-in-game-interface)).

| Archive | Pictures | Fonts |
|---|---|---|
| `fedgui` | 241 | `fepnttle`, `fe8pt`, `fe5pt` (×5) |
| `kligui` | 197 | `klpnttle`, `kl8pt`, `kl5pt` |
| `romgui` | 197 | `rmpnttle`, `rm8pt`, `rm5pt` |
| `glblgui` | 113 | `fedengft`, `feengft2`, `final12` |

## Layout

### Pictures

Under `lbp/gui/<side>/`: buttons, frames and corners of the interface
(`corner`, `asybcrnr`, `opacbutt`, `ops2butt`, `basebut`, `vcr`, …), and
**portraits** under `ptrt/`, each small (`sm/`) and large (`lg/`, 64 × 60):

| Folder | What | Federation examples |
|---|---|---|
| `build` | buildings | `fhub`, `fca` (accommodation), `flp` (landing pad), `fcy`, `fvpy`, `frps`, `fss`, `fsb`, `fms1`, `fms2`, `fpgs1`, `fpgs2`, `fpds`, `fpdt`, `fsc`, `fsg`, `fhf`, `fsfr`, `f_hcp` |
| `upgde` | building upgrades | `frps_bs`-`frps_fs`, `fss_bs`-`fss_fs`, `fsb_bs`-`fsb_es`, `fhub_bs` |
| `craft` | vehicles | `fapc`, `fgs`, `fmsg`, `fpv`, `fsv` (the vehicles with voice sets, see [wav.md](wav.md)), `fconb` (the construction vehicle), `fwb`, `fcrgb`, `fptl`, `fus`, `fs`, … |
| `crew` | crew and races | `f_c1`-`f_c34`, `fairbk` (Admiral Fairbanks), `f_sarek`, `f_fox`; on every side `taubat`, `metar`, `hubrin`, `orion` |

The Klingon and Romulan sets are alike (`kchub`, `k_kirgat`, `k_plyr`;
`rchub`, `r_narok`, `jathek`, `r_plyr`). The portraits link the names:
`fhub` is the `fch` model, `fca` `accom`, `flp` `landpad`; a building's
upgrades are its `_b`, `_c`, … models (the resource processor's five,
`frps_bs`-`frps_fs`, match the tutorial's "upgrade it to include all 6 ore
processors").

The building portraits are rendered from the models with all their
textures, so they show what the files leave out: the Federation buildings'
yellow-and-black hazard-striped aprons, which identified the `pad` texture
(see [geo.md](geo.md#textures)).

`fedgui` and `glblgui` also hold 21 test pictures under another build path,
`game/stc/bin/rsc/res/kurtscou/` (`kscout1s`-`5l`, `ktank1s`-`5l`,
`ksmile_b`, `ksmile_m`).

### Emblem screens

`glblgui.cat` holds each side's emblem as a full-screen picture cut into six
tiles, `ufp001`-`006` (the Federation), `kliemp01`-`06` (the Klingon Empire)
and `romemp01`-`06` (the Romulan Star Empire): three across and two down,
256 + 256 + 128 by 256 + 224 pixels, so together the 640 × 480 screen. They
are the emblem screen that ends a briefing (seen in recordings of play,
[play.md](../research/play.md)). The `f_win`, `k_win`, `r_win` and `f_lose`... sets
beside them are likewise six tiles each, presumably the mission won and
lost screens.

The interface's own pieces (`corner`, `border`, `wallpapr`, `basebut`,
`opacbutt`, `vcr`, the icons) are in each side's archive under
`lbp/gui/fed/`, `kln/` and `rom/`; they're format 6 pictures, the alpha
layer smoothing their edges (the Federation's corner is rounded, the
Klingons' cut across). Which piece goes where, and in which colours, is
STNW.exe's: [interface.md](../systems/interface.md#the-in-game-interface).
The mouse cursors are `glblgui.cat`'s `lbp/gui/*.lbp`
([interface.md](../systems/interface.md#mouse-cursors)).

## In Reluva

`src/engines/newworlds/ui/game_ui.cpp` loads a side's pieces, portraits
and fonts and draws the interface from them; the emblem screens are drawn
by the briefings ([briefings.md](../systems/briefings.md)). The data
viewer's textures page shows every picture, and `reluva-tool newworlds
lbp-info` decodes one.

## Sources and checks

- **Where the facts come from:** the archives (October 2026); the
  portraits' meanings from their names and the models they show.
- **How it was checked:** all 748 pictures decode; the emblem screens'
  tiles fit together into the 640 × 480 screen.
