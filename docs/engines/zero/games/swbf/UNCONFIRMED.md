# Star Wars Battlefront: unconfirmed items

What Reluva does that hasn't been checked against the running original.
The game isn't played yet, so these are what its pages and the data viewer
take for granted.

## Read from the code, not seen running

None yet.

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
- **How a sky's settings are used:** the sun's angle, the fog's range, the
  domes ([worlds.md](formats/worlds.md#a-sky)). Bespin's red fog says
  something is still missing.
- **The ground's light is doubled**, and **the ground lies a cell further
  along z**, from the files alone
  ([terrain.md](formats/terrain.md#a-patch)).
- **`Battlefront.exe` is under SecuROM**, from its sections and the
  library inside it
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-program)).

## Guessed

- **Animations play at 30 frames a second** in the data viewer.
- **Water's texture goes once over a cell** there.

## Settled

None yet.
