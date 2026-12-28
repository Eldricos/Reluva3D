# Star Trek: New Worlds: the interface as first drawn from recordings (history)

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

What the GUI page said about the in-game interface before STNW.exe's
interface tables were read (October 2026), kept as it was. Superseded:
every side's interface uses the Federation fonts, the titles are white
(the Klingons' orange) with cyan text, not gold and blue, and the panels'
places come from the exe's tables
([interface.md](../systems/interface.md#the-in-game-interface)). The
Romulan portrait matching below is still the only reading of which face
each section's messages show.

## The panels and portraits

Each side's GUI archive (`fedgui`, `kligui`, `romgui`) holds the pieces its
in-game panels are built from, under `lbp/gui/fed/`, `kln/` and `rom/`:

| Piece | Size | What it is |
|---|---|---|
| `corner` | 12 × 12 | a panel's top-left corner, flipped for the other three |
| `border` | 16 × 12 | the top edge, tiled; flipped for the bottom, turned for the sides |
| `wallpapr` | 64 × 64 | the dark grid tiled inside a panel |
| `sqre_asy*` | | square panel pieces (not used yet) |
| `logo32`, `shldicon`, `pwricon`, `popnicon`, `closebut`, `vcr`, `basebut`, `opacbutt` | | the emblem, icons and buttons |
| `ptrt/crew/lg/f_c1`... (`k_c`, `r_c`) | 64 × 60 | crew portraits |
| `ptrt/crew/lg/taubat`, `metar`, `hubrin`, `orion` | 64 × 60 | the natives' portraits |

The pieces are format 6 pictures (palette indices and an alpha layer), and
the alpha layer smooths their edges: the Federation's corner is rounded,
the Klingons' cut across. Federation pieces are purple, Klingon ones
copper. Each side has its own fonts: `fepnttle`, `fe8pt` and `fe5pt`
(`kl...`, `rm...` for the others).

Where the panels sit, from recordings of play ([play.md](play.md)), on the
640 × 480 screen:

- **NEW WORLDS**, top right, about 100 pixels wide: the colony size (20/50
  at the start) and the six resources' stock (every recording started with
  500, 1000, 2300, 500, 4000 and 5000).
- A compass strip along the top centre, ticks every 5 degrees.
- **COMMUNICATIONS**, bottom centre, about 200 × 62: the sender's portrait,
  the sender's section, the message, and which message of how many.
- **TRICORDER**, bottom right: the map small, with "TERRAIN AT <a:b>" under
  it.
- **COMMAND**, a list of the mission's objectives, each marked complete or
  incomplete.

The titles are gold and the text blue. The missions page draws these (key
**I**) with the side's own pieces and fonts. The right-hand panels are made
wide enough for their text in the 5 pt font, a little wider than the
recordings' 100 pixels. Which crew portrait goes with which section isn't
known: Reluva hands the side's first portraits to Command, Operations,
Engineering, Science, Medical, Security, Intelligence and Communications in
that order, except the Romulans' (below).

The Romulan recordings ([play.md](play.md)) show the same panels in grey
with green and teal: teal text, a green Tricorder relief map, the
Romulan emblem behind the briefings. Matching each message's face to
`ptrt/crew/lg/r_c*` (a sliding comparison of the recordings' 64 × 64
portrait against each picture) gives: Operations `r_c17`, Engineering
`r_c19`, Science `r_c21`, Intelligence `r_c18` or `r_c13` (the two pale
faces match equally), Security `r_c20` in R2 but `r_c19` in J1. So a face
belongs to an officer, and a section's messages usually but not always
come from the same one; presumably the officer posted there (the STAFF
panel lists each officer's section and post). Reluva uses these for the
Romulans. The others: `r_narok`, `r_plyr`, `jathek`, and the natives'
`hubrin`, `metar`, `orion`, `taubat`; the Hubrin's messages show their
emblem, not a face (C11).
