# Game++: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **P selects the units against aircraft**, not F11, which is the
  launcher's ([systems/controls.md](systems/controls.md)).
- **Saved games are Reluva's own** ([systems/saved-games.md](systems/saved-games.md)):
  neither game loads the other's. Players and options are in the game's
  own files, which both read.
- **Games between players are Reluva's own**
  ([systems/multiplayer.md](systems/multiplayer.md)): over UDP, between
  copies of Reluva, and not with the original program. There's no IPX,
  modem, serial cable or Gaming Zone. When the host goes, another player
  leads and the battle goes on.
- **PCs that play together are compared every second.** The original's
  check is there, but off. Its *Out of Sync* sign can therefore be seen.

## Bugs fixed

None yet.

## Not yet as the original

- **Only the tutorials have been played to their ends.** What a campaign
  mission needs late in it may still be missing: the log names any command
  that isn't done. What's to come, and in what order, is in
  [PLAN.md](PLAN.md).
- **Hills far off are rougher.** The original draws them with fewer
  triangles, which also makes them fade more evenly into the fog.
- **The opening movies aren't shown.**
- **Chance falls otherwise.** The computer player's name in a skirmish is
  drawn with Reluva's own random numbers, not the program's.
- **The 1.1 patch and other releases** are found by their files' names,
  as an unknown release, and nothing more is known of them
  ([systems/game-files.md](systems/game-files.md)).

## Additions outside the game

None yet.
