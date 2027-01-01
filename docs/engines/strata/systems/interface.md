# Strata: menus, the status bar and the automap

> **Status:** done · **Code:** `src/engines/strata/app/` · **Checked against:** pictures from `reluva-tool strata tour`, and the engine test · **Confidence:** from the code unless marked

## Overview

What the player sees around the 3D view: the title screen and its
menus, the status bar, messages, the automap, terminals, the tally after
each map and the ending. All of it is drawn at the window's 1280 by 800,
in Reluva's own fonts, over the 3D view drawn at its *Detail*.

## How it works

### Menus

The title screen shows the first map turning slowly behind the menu;
left twenty seconds untouched, it plays the project's demos
([recordings.md](../formats/recordings.md)):

- **New Game**: the episode, if there's more than one, then the skill
  ([gameplay.md](gameplay.md#skills)).
- **Continue**: the newest save.
- **Load Game**: the eight slots, the quicksave and the map-start
  autosave, each by its name; beside the menu, the one chosen's picture
  of the view as it was saved (none for the map-start save, made before
  the map is seen), map, skill, time played, and the date and time it
  was saved, in the player's time zone.
- **Split Screen**: a game of two to four players on this screen
  (below).
- **Options** (below), **Level Editor** ([editor.md](editor.md)) and
  **Quit**.

Escape in play pauses the game and opens **Resume**, **Save Game**,
**Load Game**, **Options**, **Restart the Map**, **Cheats**, **Quit
to the Title** and **Record a Demo** (**Stop Recording** while it
records: [recordings.md](../formats/recordings.md)); when playing from
the editor, **Back to the Editor** instead of loading and quitting, and
no recording. **Save Game** shows its slots as Load
does; a slot chosen, the game is named, starting from the slot's name or
the map's title: keys type (those the menus use too), Backspace takes
off a character, Enter saves and Escape goes back. A name is 40 bytes
at most; one left empty is the map's title, skill and time played, as
the quicksave and map-start save are named. Saving over a slot that
holds a game asks first. So does **Restart the Map**, once the map has been played
more than five seconds, and loading a game or **Quit to the Title**,
once more than five seconds have been played since the last save, load
or start of the map; never while the player lies dead or the map is
played from the editor. **No** is chosen first. F9's quickload doesn't
ask: it's a key to be quick.

Dead, the player is told to use or fire to try the map again from its
start, with what was carried into it, or Escape for the menu, to load a
game (not when playing from the editor, which has no saves). The cheats are **Invulnerable**,
**Walk Through Walls**, **Every Weapon and Key**, **Kill Every
Monster** and **Reveal the Map**.

**Options:** *Detail* (Low, High, Full), *Field of View* (60 to 120
degrees), *Mouse Speed*, *Mouse Look*, *Invert Mouse*, *Always Run*,
*Autoaim*, *Crosshair*, *Brightness*, *Frames a Second*, *Effects
Volume*, *Music Volume*, and four for those who need them: *View Bob*
(0 to 100%, the eye's rise and fall and the weapon's sway while
walking), *Less Flashing* (flickering and strobing lights held steady, a
hit's and a pickup's flashes and a shot's light a third as strong, a
power running out not blinking) and *Text Size* (100, 125 or 150%: the menus, the messages,
the death prompt and terminals; a menu's box grows with it, as far as
the screen allows, and scrolls what no longer fits; the status bar and
the automap stay as they are) and *Captions* (each sound heard shown in
words over the bar, off unless chosen; see below). *Classic Rules*,
off unless chosen, gives the next new game of one player a score and
lives ([gameplay.md](gameplay.md#score-and-classic-rules)). All are kept in the save folder's `options.ini`
([saves.md](../formats/saves.md#optionsini)). *Brightness*, 0 to 4,
raises the view's colours by a gamma curve, the darker the more, black
and white left as they are: each step takes a tenth off the curve's
power, so at 4 a colour a quarter of full shows at 44%. The menus, the
status bar and the editor are left as they are. The launcher's **Game
Options** set *Detail*, *Always Run*, *Autoaim*, *Mouse Look* and
*Brightness* too: one changed in the game holds until it's changed in
the launcher again. Last, **Controls** lists every control, the
menus' too, with the first two of what it's bound to, as the
launcher's Game Controls names them; they're changed there. The
prompts name the bindings too: dead, "E or Left Mouse Button to try
the map again" (the first of Use's and of Fire's); a terminal, "E or
move to close", as firing doesn't close one.

Menus answer the keys, the mouse (pointing and clicking, the wheel) and
a gamepad. A line that can't be chosen, such as an empty save slot to
load, does nothing when clicked. A menu with more lines than the
screen has room for shows as many as fit, scrolled to keep the one
chosen in the middle, with arrows where there are more. The title's backdrop, the blinking and
the tally's lines keep time by the clock, at any frame rate.

### The status bar

The bar along the bottom shows health, armour, the weapon in hand and
its ammunition, which of the six weapons are carried, the keycards, and
every kind of ammunition against what can be carried. Each keycard's
slot has its letter, R, B or Y, as well as its colour. Over the view: a
crosshair, messages for a few seconds, the time left on powerups, and
the screen tinted red when hurt, gold on a pickup, green in the hazard
suit, pale blue with the shield and dusky with the cloak, blinking in a
powerup's last four seconds; under water, the view is tinted blue-green
by the water the eye is in, and the breath left is shown with the
powers, as *Air*, while it isn't full, in red for its last five seconds.
A weapon firing from its own cell shows
"N charged" in blue in place of its ammunition.

The face in the middle of the bar is Strata's own, drawn by code as a
grid of blocks in a helmet. It shows five stages of hurt: at 80 health
and above, 60, 40, 20, and below 20, each bloodier, with a grim mouth
from 40 down. It glances left and right now and then. For a second
after a hit it looks toward where the hit came from, or winces if it
came from ahead. It grins on a pickup, its eyes shine gold while it
can't be hurt (the shield, or god mode), and its eyes are crosses once
dead. The stages follow how Doom's and Wolfenstein 3D's faces work, as
seen when playing them; the cut-offs every 20 health and the second it
looks are Strata's own. *(guessed)*

With Classic Rules, a strip above the bar's left shows the score and
the lives. With anything in the pack, a strip above the bar's right
shows the chosen item, how many, and which of the pack's kinds it is. Dead, the prompt says how many lives the next try leaves, or
*Game over* on the last. Hurt by a monster, a red arc shows around the crosshair toward
where it was when it hurt them, up being ahead, fading over a second;
a damaging floor or crusher, with no one to point at, shows none.

With *Captions* on, each sound heard is shown in words at the right,
above the bar, the newest at the bottom, five at most, each for three
seconds, fading in its last half second: `^` before it when it's
ahead, `v` behind, `<` to the left, and `>` after it to the right; the
player's own sounds have none. A sound heard again moves its line to
the newest, with where it came from this time. Only what can be heard
is captioned: a sound too far off to play has none. Strata's sounds'
captions are its own; the menus' have none. A project names its own
sounds' captions, or changes Strata's, in `sounds/captions.txt`
([content.md](content.md#sounds)).

### The automap

Tab shows the map from above over the view, north up and centred on the
player: the walls they've seen, coloured by what they are (solid, steps,
doors, teleporters, secrets shown as solid walls), the player as an
arrow, and the kills, items, secrets and time. A keyed door is drawn
thicker, in its key's colour and with its letter, so the red one isn't
mistaken for a wall.
With the map scanner, the walls not yet seen show grey. The zoom keys
change its scale.

### Terminals

Using a terminal shows its message, by its tag, on a panel over the view:
`|` breaks a line, `||` a paragraph. Using again, or moving away, puts it
down. A character's speech is the same, in a box of its own colours under
its name, low on the screen so the character still shows above it; one
with no message says "They have nothing to say."

### The tally and the ending

After an exit, the tally shows a line at a time the kills, items and secrets as
shares of the map's totals, and the time against the par; with Classic
Rules, then the bonus and the score with the lives; use or fire
goes on, though not in its first half second. After an episode's last
map, its ending plays to `@victory`; a key goes on to the title after its
first second.

### Split screen

**Split Screen** on the title sets up a game of several players: how
many (2 to 4), Co-op or Deathmatch, the map to start on (any of the
project's), the skill, and, for a deathmatch, whether there are
monsters, a frag limit (none, or 5 to 100) and a time limit (none, or
5 to 60 minutes). The game goes on from the map as its next map says,
as any other ([gameplay.md](gameplay.md#several-players)).

Two players have the screen's top and bottom halves; three or four its
quarters, a fourth quarter left by three showing the map's title and
everyone's kills, or frags and the time left in a deathmatch. Each
part is a whole view of its own, drawn as the screen is but smaller:
the player's view, weapon and status bar, messages, map and terminals,
with the others in their colours (green, red, blue and yellow, as
their starts are in the editor). In co-op the map shows the others as
arrows in their colours.

Player 1 plays on the keyboard and mouse; players 2 to 4 on the pads,
the first pad connected being player 2's, laid out as a pad is by
default (below), but fixed: the launcher's bindings are player 1's. Any
player's Start pauses the game for all. The first pad still works the
menus. Each sound is played as the player nearest it hears it, and the
captions are player 1's.

**Lockstep Test** (Off, No Lag, or 50, 100 or 200 ms of lag) plays
each player's world on its own, as each would be on their own machine,
kept in step by sending only inputs over a network in memory, with the
lag if chosen ([lockstep.md](../formats/lockstep.md)). The first world
is the one shown. Each player's input is played a few ticks after it's
given (2 with no lag, 8 with 100 ms), so the mouse turns the view that
much later. If the worlds come apart the game says so: "Out of step with
player N's world at tick T."

A split screen game is saved as any, the map-start save too, its name
saying whose ("Base, co-op for 2, ..."), with a player dead or not, as
they come back; loaded, it's the same game on a split screen, played as
one world even if the Lockstep Test was chosen. It's recorded as any,
every player's input kept ([recordings.md](../formats/recordings.md)),
and the Lockstep Test isn't played while it is. Loading a saved game of
one ends it.

### Network game

**Network Game** on the title plays two to four players, each on their
own machine ([network.md](../formats/network.md)):

- **Your Name** is what the others see you called.
- **Meeting Server** is a meeting server's name or address, with `:port`
  if it isn't 28530. It finds games hosted behind routers. Leave it
  empty for none ([meeting-server.md](../../../common/meeting-server.md)).
- **Host a Game** opens the host's lobby. It shows the players as they
  join, with each one's round trip to the host, and the input delay
  that would be chosen from them. It has the same choices as Split
  Screen except how many play, which is who has joined. **Start** begins
  the game for everyone.
- **Join a Game** lists the games hosted on this network, and at the
  meeting server, with the host's name and how many have joined. A game
  of another project, or other files of it, is marked and can't be
  joined. **Join an Address** joins by name or address, with `:port` if
  it isn't 27990.

A player who has joined sees the lobby's players and the host's game,
and waits for the start. Escape leaves the lobby. **Say** in the lobby,
or **T** in play, writes a line to everyone. Said lines show over the
bottom left in the speaker's colour for ten seconds, and the play goes
on while you write.

Each machine shows its own player on the whole screen, with its own
sounds and captions. The others are in their colours, as in split
screen. The players' names are used in what the game says ("You
fragged Bo.") and the tally. In a deathmatch, everyone's frags show at
the top right, most first. Input is played a few ticks after it's given,
on every machine at once, so the mouse turns the view that much later:
the delay the lobby showed, from 50 ms for players close by. When another
player's input is late, play waits for it. After half a second the screen
says "Waiting for Bo...".

The menu doesn't pause a network game. Your player stands still under
it while the others play on. The game can't be saved, but **Record a
Demo** records it from where it is, without starting the map again, and
the tally
moves on by itself after ten seconds. When anyone quits, loads a game or
is lost, the game ends for everyone, back at the title, saying why: "Bo
left the game." If the worlds ever come apart, the game says so, as the
Lockstep Test does.

### Controls

Every control is an action the launcher's **Game Controls** can bind to
any key, mouse button, mouse movement, wheel or gamepad input. A gamepad
is ready to play: the left stick moves and steps aside, the right one
turns and looks, the right trigger fires, X uses, A jumps, B crouches, the bumpers
change weapons, Y uses the pack's chosen item and the pad's left and
right choose it, Back is the automap and Start the menu. The keyboard's
Use Item is R, Next Item and Previous Item are ] and [, and Crouch (Held)
is C.

## In Reluva

`Game` (`src/engines/strata/app/game.cpp` and
`src/engines/strata/app/game_draw.cpp`) runs the title, play, the tally
and the ending; `MenuStack` (`src/engines/strata/app/menu.cpp`) the menus;
`Canvas` (`src/engines/strata/app/canvas.cpp`) draws text, shapes and
pictures; the controls and options are in
`src/engines/strata/app/controls.cpp`, the other players' pads in
`src/engines/strata/app/pads.cpp`, and the saves in
`src/engines/strata/app/saves.cpp` ([saves.md](../formats/saves.md)).

## Sources and checks

- **Where the facts come from:** Strata's own code; the layout is its
  own.
- **How it was checked:** by looking at `reluva-tool strata tour`'s
  pictures of the title, a map, the automap and the menu; the engine
  test plays through the menus into a map
  ([TESTING.md](../TESTING.md#the-basic-engine-test)).
