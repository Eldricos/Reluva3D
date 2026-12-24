# Star Wars Battlefront: unconfirmed items

What Reluva does that hasn't been checked against the running original.
The game isn't played yet, so these are what its pages and the data viewer
take for granted.

## Read from the code, not seen running

- **How maps are lit, fogged and faded** ([drawing.md](systems/drawing.md)),
  from the shaders and the program. A picture of the original beside
  Reluva's, from the same place, would settle most of it.

## Seen running, not traced in the code

None yet.

## Inferred

- **The bank's samples are 16-bit PCM** and **the streams IMA ADPCM**,
  from their sizes ([sounds.md](formats/sounds.md)). Decoding and hearing
  them would settle both.
- **43 of the properties' names are fitted**, not documented, and the
  misspelt and marked-out ones are taken to do nothing
  ([classes.md](formats/classes.md#the-properties-names)). The program's
  own lookups would settle both.
- **What a material's flags mean**, from what they're found on
  ([models.md](formats/models.md#a-materials-flags)).
- **The far scene draws the models named `LOWD`**
  ([models.md](formats/models.md#levels-of-detail-gmod)).
- **Patches of leaves aren't turned with what they hang on**, and
  **`Stiffness` keeps plants upright** ([plants.md](systems/plants.md)).
- **How a sky's domes move with the camera**
  ([sky.md](formats/sky.md#domeinfo)).
- **The ground lies a cell further along z**, from the files alone
  ([terrain.md](formats/terrain.md#a-patch)).
- **The low half of a byte is the first cell** of what grows
  ([terrain.md](formats/terrain.md#plants-folg-prp_)).
- **`Battlefront.exe` is under SecuROM**, from its sections and the
  library inside it
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-program)).

## Guessed

- **Animations play at 30 frames a second** in the data viewer.
- **How sharp the sun's glint on water is.**

## Settled

None yet.
