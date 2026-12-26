# Platformer: unconfirmed items

The engine is Reluva's own: its code is what its rules are, so nothing in
it is waiting to be checked against another program. What isn't settled
yet is how it plays to a person, which only playing it can tell.

## Read from the code, not seen running

None: every rule is the engine's own and the tests run it
([TESTING.md](TESTING.md#automated-checks)).

## Seen running, not traced in the code

None.

## Inferred

None.

## Guessed

- **How it feels to play.** The player's speeds and the jump's and pogo's
  heights ([physics.md](systems/physics.md#the-numbers)) were chosen to
  clear the gaps and walls their tests set, and the jump's allowances
  (`coyote`, `jump_buffer`) and how far and how quickly the view leads
  ([physics.md](systems/physics.md#the-view)) were set by judgement;
  none has been tuned by a person playing through
  the sample. A game can change the player's numbers and the view's in
  its game.ini. Settled by a playthrough by hand ([TESTING.md](TESTING.md#a-playthrough-by-hand)).
- **Two players' numbers.** How far apart two players can be before the
  view keeps to the first (17 tiles across, 10 up and down), how long
  before the second is brought back (2 seconds), and the shared lives
  ([physics.md](systems/physics.md#two-players),
  [front-end.md](systems/front-end.md#two-players)) were set by
  judgement, not by two people playing; they aren't in game.ini.
- **The new tiles' and difficulties' numbers.** The conveyor's, spring's
  and water's speeds ([physics.md](systems/physics.md#the-numbers)), the
  difficulties' defaults ([game-ini.md](formats/game-ini.md#easy-normal-hard))
  and the enemies' and bonuses' points were chosen by judgement; game.ini
  changes each.
- **Enemies on springs and in water.** Half a hop's speed in water,
  rising slowed by the air's gravity, sinking at least a unit a tick,
  and the walk in water slowed by the player's `water_walk` to `walk`
  ([physics.md](systems/physics.md#water)) were chosen by judgement, to
  make a hop in water lower whatever a game's numbers are; whether a
  bouncing walker or a slow hopper in a pool plays well, only players
  can say. game.ini's `enemy_springs` and `enemy_water` turn them off.
- **The sample game's difficulty.** Each level is played through at
  Easy, Normal and Hard by the tests' scripted presses, but none has
  been finished by a person at any difficulty
  ([sample-game.md](systems/sample-game.md)).
- **Options' steps and the key symbols.** The volumes in quarters, the
  game speeds of 85% and 70%, and the key colours' shapes were chosen by
  judgement ([front-end.md](systems/front-end.md#options),
  [art.md](systems/art.md#key-colours)). Whether 70% is slow enough for
  a player who needs it, and whether the shapes are told apart at a
  glance on a game's own art, only players can say.

## Settled

None yet.
