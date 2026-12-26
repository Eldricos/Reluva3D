# Star Wars Battlefront: unconfirmed items

What Reluva does that hasn't been checked against the running original.
No picture of the original has been compared with Reluva's yet.

## Read from the code, not seen running

- **How maps are lit, fogged and faded** ([drawing.md](systems/drawing.md)),
  from the shaders and the program. A picture of the original beside
  Reluva's, from the same place, would settle most of it.
- **How the menus look and move** ([interface.md](systems/interface.md)):
  above all words cut at the screen's edge, such as *Back* a little at the
  left and *Launch* by half in Galactic Conquest, which follow from the
  scripts' own numbers.
- **The loading screen** ([loading.md](systems/loading.md)).

- **How sounds fade, give way and move from side to side**
  ([sound.md](systems/sound.md)). A recording of the original on a map,
  standing still beside a waterfall, would settle most of it.

- **How soldiers move, and how weapons shoot and hurt**
  ([soldiers.md](systems/soldiers.md), [weapons.md](systems/weapons.md)).
  Playing both side by side would settle most of it.
- **How soldiers, shots and effects look**
  ([battle-drawing.md](systems/battle-drawing.md),
  [animation.md](systems/animation.md), [effects.md](formats/effects.md)).

- **How vehicles move, break and are driven by the computer**
  ([vehicles.md](systems/vehicles.md)), and **how the weather looks**
  ([air.md](systems/air.md)).

- **The rules of a battle** ([battles.md](systems/battles.md)), and **what
  its screens show and where** ([hud.md](systems/hud.md)). A recording of
  one battle on `nab1` would settle most of both.

- **What people see of each other** ([multiplayer.md](systems/multiplayer.md)):
  names, votes, messages and the list of players. Two copies of the
  original on a LAN would settle it.

## Seen running, not traced in the code

None yet.

## Inferred

- **The bank's samples are 16-bit PCM** and **the streams IMA ADPCM**,
  from their sizes and from how smoothly they decode
  ([sounds.md](formats/sounds.md)). Hearing them would settle both.
- **The listener's rolloff factor is always 10**, and **which of several
  places for one stream plays** ([sound.md](systems/sound.md)).
- **Enter is typed as a new line** in the menus
  ([interface.md](systems/interface.md#keys)).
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

- **The posture button folds a droideka up**
  ([soldiers.md](systems/soldiers.md#droidekas)).

- **A battle's first waves come a second apart**
  ([battles.md](systems/battles.md#waves)).
- **`HoloRotateRate` is in turns a second** ([hud.md](systems/hud.md)).

## Guessed

- **How high birds fly and how they flap**, how a bolt of lightning bends and
  how far off it strikes, and how a bonfire flickers ([air.md](systems/air.md)).
- **After a death it's 4 seconds** until the player can choose again.
- **How far the mouse turns a soldier** at each speed.
- **When enemies show on the map**, but on easy or once few are left.
- **Soldiers come up to 1.5 metres from a path's node.**
- **The dead lie there for 10 seconds.**
- **The computer's soldiers look about them each 0.3 seconds.**
- **A player who changes sides is one more there.**
- **The posture button counts as held after 0.35 seconds.**
- **What `BallMoveSpeed` and its like add up to** for a rolling droideka.

- **Animations play at 30 frames a second.**
- **How long one animation mixes into the next**, and that a foot sounds
  when it becomes the lower one ([animation.md](systems/animation.md)).
- **How solid a droideka's shield looks.**
- **How sharp the sun's glint on water is.**
- **How a text's glow in the menus is drawn.**
- **The menus' models turn as at 30 frames a second.**

## Settled

None yet.
