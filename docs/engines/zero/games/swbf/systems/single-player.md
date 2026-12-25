# Star Wars Battlefront: campaigns and Galactic Conquest

> **Status:** done · **Code:** `src/engines/zero/swbf/game.cpp`, `src/engines/zero/swbf/shell_missions.cpp`, `src/engines/zero/battle/statistics.cpp` · **Checked on:** English 1.0, both campaigns and Galactic Conquest played to their ends without a window · **Confidence:** confirmed unless marked

## Overview

What the game keeps from one battle to the next: how far a campaign is,
who holds which planet in Galactic Conquest, and what a planet gives its
holder in battle. Also the numbers kept of each soldier, for the lists
after a battle. The rules of the battle itself are in
[battles.md](battles.md).

## How it works

The menus' scripts have nearly all of it: which mission comes next, how the
planets change hands, and what the computer's side does with its turn. The
program keeps what they say over a battle, and tells them who won.

### What the scripts set

| Function | |
|---|---|
| `ScriptCB_SetHistoricalRulesOn` (0x7a6a12) | A campaign's battle |
| `ScriptCB_SetMetagameRulesOn` (0x7a6a11) | A battle for a planet |
| `ScriptCB_SetCanSwitchSides` (0x6f9a35) | Whether the player may choose the side; in a battle for a planet they never may (0x51a113) |
| `ScriptCB_SetPlayerSide`, `ScriptCB_SetMetagameTeams` | The player's team in the battle to come |
| `ScriptCB_MetagameSetBonus(team, name)` (0x42fea0) | See [Bonuses](#bonuses); `None` takes all back |
| `ScriptCB_SaveSPState`, `ScriptCB_SaveMetagameState` | What's to be given back after the battle |

The profile's option for heroes only counts without the first two rules
(0x4f69a0).

### Who won

`ScriptCB_GetLastBattleVictory` (0x41e6c0) gives the team that won, 1 or 2,
or -1 when no battle counts. It isn't whether the player won: the scripts
compare it with the side the mission had the player on.

Leaving a battle early (0x55c2d9):

- **For a planet,** the other team has won it.
- **In a campaign,** no battle counts, and the briefing is as it was.

### Campaigns

The missions of each, with the player's side, in the script `missionlist`:

| Campaign | Missions |
|---|---|
| Clone Wars | `nab1c_h` 1, `nab2c_h` 1, `kas1c_h` 1, `geo1r_h` 1, `kam1c_h` 2, `rhn1r_h` 1, `kas2c_h` 2 |
| Galactic Civil War | `tat1i_h` 1, `tat2i_h` 1, `rhn2a_h` 2, `yav2i_h` 1, `yav1i_h` 2, `hot1i_h` 2, `bes2a_h` 1, `bes1a_h` 1, `end1a_h` 1 |

A profile has how many missions of each are open. `ScriptCB_SetSPProgress`
only ever raises it. Some missions unlock something the first time they're
won, a bit each in the profile (0x41a6f0).

### Galactic Conquest

Who attacks is always the first in the scripts' own list, but each map has
its teams the way its battle was made. So the player's team is their side
of the galaxy, turned over when the other side attacks, and again when
the map has them backwards (0x430e00).

What's kept over a battle, and saved, is `metagame_state` and, of
`metagame_state_local`, which side each player has (0x42fb20).

### Bonuses

Each side may take the bonus of a planet it holds into a battle. The
missions' own `ActivateBonus` gives them too, but only ever a hero.

| Name | Planet | What it does |
|---|---|---|
| `Regeneration` | Naboo | Each of the team's soldiers gains 1% of their full health a second (0x4f6d50) |
| `SensorJam` | Rhen Var | On [the map](hud.md#the-map) this team sees every soldier, and the other nobody at all (0x5114a1) |
| `Hero` | Tatooine | The team's [hero](battles.md#heroes) comes |
| `Reinforcements` | Kashyyyk | Once fewer than a fifth are left, a tenth of the first number is added, once (0x4f6f7e) |
| `Sabotage` | Bespin | The other team's vehicles come with 85% of their health gone (0x4ff9db) |
| `SneakAttack` | (none) | The other team begins with a fifth fewer (0x4f702d) |
| `AdvancedTraining` | Yavin 4 | The *player's* team is [4 better](computer-soldiers.md), whichever team has the bonus (0x4f7080) |

The last looks like a mistake of the original's, and Reluva has it too.
Endor, Geonosis, Hoth and Kamino are the sides' bases. What they do is in
the scripts alone, and doesn't reach the battle.

5 seconds into the battle a voice tells of each bonus, by the mission's
`SetPlanetaryBonusVoiceOver(listener, owner, number, sound)`; the number is
the bonus's bit, from 0.

### What's counted

Of each soldier, by their number, until somebody has won (0x4f7500):

| Number | How |
|---|---|
| Kills | One of a friend, or of oneself, counts as a kill and takes two away (0x4f7de0) |
| Head shots | A shot that hits the head, whether or not it kills (0x48f5ad) |
| Vehicles destroyed | But not buildings |
| Killing spree | The most enemies killed in 5 seconds |
| Streak | The most enemies killed in one life |
| Survivalist | Enemies killed with less than a quarter of the killer's health left (0x4f896a) |
| Narrow escapes | Health under a tenth, then whole again (0x4f7d96) |
| Longest life, longest in one place | A place is 10 metres round where they last were counted from (0x4f7c22) |
| Time with each class, weapon and vehicle | A weapon without a name doesn't count |
| Who killed whom | How often each |

**A soldier's own list** (0x41da10) has three blank lines, then head shots,
favourite class, weapon and vehicle, longest life, narrow escapes, vehicles
destroyed, who killed them most (*Nemesis*), and whom they did (*Bait*).

**The awards** (0x41dee0) are two blank lines and eight more, each for who
has the most of something, the first of those alike: *Tank Buster*
vehicles, *Killing Spree*, *Camper* the longest in one place,
*Survivalist*, *Traitor* friends killed, *Public Enemy* the streak, *Bantha
Fodder* deaths, and *Dead Eye* head shots. Nobody has one for nothing. The
winner's side's symbol flies in from its side of the screen.

## In Reluva

- `Game` goes from the menus to the loading screen, the battle and the menus
  again. `ShellState` has what's kept over a battle.
- `Statistics` counts, but for kills, deaths and posts, which `Conquest`
  needs itself. `addBattleFunctions` fills the lists.
- `reluva-tool zero menus` plays through all of it without a window: its
  steps `win`, `lose` and `leave` go on to a battle, and through it. The
  side that's to win is helped.
- The original keeps the times of only the 5 classes and vehicles and the 10
  weapons had last; Reluva keeps all.

## Sources and checks

- **Where the facts come from:** the scripts of the menus, and the program at
  the addresses given.
- **How it was checked:** the unit tests `zero.unit.conquest` (`bonuses`,
  `statistics`), `zero.unit.shell` (`rules`) and `zero.unit.hud`
  (`awards`), and the gamedata steps `campaign-*` and `conquest-*`
  ([TESTING.md](../TESTING.md)). Not beside the original.

## Open questions

- The bonus of value 2 does something at each command post every 10
  seconds (0x4f6e1e). No script gives it, and its name isn't known.
- What `ScriptCB_SetSunlight` changes on the galaxy's screen.
