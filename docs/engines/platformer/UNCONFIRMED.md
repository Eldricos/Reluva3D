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
  the sample. A game can change the player's numbers in its game.ini,
  but not the view's. Settled by a playthrough by hand ([TESTING.md](TESTING.md#a-playthrough-by-hand)).
- **The new tiles' and difficulties' numbers.** The conveyor's, spring's
  and water's speeds ([physics.md](systems/physics.md#the-numbers)), the
  difficulties' defaults ([game-ini.md](formats/game-ini.md#easy-normal-hard))
  and the enemies' and bonuses' points were chosen by judgement; game.ini
  changes each.
- **The sample game's difficulty.** Each level is played through at
  Normal by the tests' scripted presses, but not at Easy or Hard, and
  none has been finished by a person at each difficulty
  ([sample-game.md](systems/sample-game.md)).
- **Options' steps and the key symbols.** The volumes in quarters, the
  game speeds of 85% and 70%, and the key colours' shapes were chosen by
  judgement ([front-end.md](systems/front-end.md#options),
  [art.md](systems/art.md#key-colours)). Whether 70% is slow enough for
  a player who needs it, and whether the shapes are told apart at a
  glance on a game's own art, only players can say.

## Settled

None yet.
