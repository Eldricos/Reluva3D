# Star Wars Battlefront: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Profiles and saved games are Reluva's own text files**, and it doesn't
  read the original's.
- **An online account's password isn't kept.**
- **The resolutions offered are six fixed ones**, not the video card's.

## Bugs fixed

None yet.

## Not yet as the original

- **There are no vehicles, turrets, heroes, natives or droids** on the maps,
  so only `nab1`, which has the fewest of them, has been played. The screen
  to choose a soldier on says *None* for vehicles. What comes when is in
  [PLAN.md](PLAN.md#phases).
- **The computer's soldiers follow rules of Reluva's own** where the
  original's haven't been read ([computer-soldiers.md](systems/computer-soldiers.md)).
- **Enemies show on the map for a second after they shoot**, by a rule of
  Reluva's own.
- **The screen to choose a soldier on doesn't show the soldier.**
- **The statistics lack most of a soldier's own numbers, and the awards.**
- **Leaving the playing field does nothing.** The bounds are read, but
  nobody is warned or killed.
- **The one who died sees the place they died** until they choose again.
- **Playing with others** isn't there: its menus open, find nobody, and say
  so when a game is started or joined.
- **Of the options, those of the sound, the keys and mouse buttons, the
  mouse's speed and direction, the difficulty and the view do something.**
  Those of the picture, joysticks and aiming are kept but change nothing.
- **The data viewer's maps lack a few things the game draws:** the scene
  mirrored in water and bent below it (the game's own plainest water is
  drawn instead), Kamino's waves and foam (its sea is flat), bumps on the ground, decals, the two
  shadings `Refraction` and `Detail`, trees as flat pictures far off, falling leaves,
  birds that fly up, and ships passing overhead.
- **Of effects, those of soldiers and their weapons are drawn**, and not a
  map's own or its weather. Particles with the blending `BLUR` are left
  out. Explosions leave no marks, and soldiers no footprints.
- **Soldiers' shots start from a fixed place by their posture**, not from
  the weapon as it's drawn, so that a battle doesn't depend on drawing.
- **Nothing helps a player aim**, and the droid some send off isn't there.
- **What stands on a map can't be damaged or mended.**
- **Going down a slope or a step, feet stay on the ground**, by a rule of
  Reluva's own.

- **Nothing echoes.** The original's reverb needs EAX hardware; without it
  it has none either.
- **Sound is mixed for two loudspeakers**, whatever the system has.

## Additions outside the game

- **Import without setup.** Reluva takes the files off the CDs as the
  game's setup would install them, without running it. It writes nothing
  to the registry, and asks for no CD key.
