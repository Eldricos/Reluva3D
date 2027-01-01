# Platformer: the title, menus and screens

> **Status:** done · **Code:** `src/engines/platformer/frontend/game.cpp`, `src/engines/platformer/frontend/demo.cpp`, `src/engines/platformer/frontend/controls.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

A game starts at its title screen. Any key brings up the main menu; a
new game goes to the world map, or straight into the first level for a
game without one. The screen is 320 x 200, scaled to the window, or
356 x 200 with the launcher's Screen Shape ([below](#screen-shape)).

## How it works

### The title screen

Bands of sky over a strip of ground, or the game's `title.png` where it
has one, from the screen's top, in the middle across (320 x 200 fills
the genre's screen; a wider screen shows the bands beside it, a narrower
one the picture's middle); over it the game's title, large, "by" its
author, the hero and a walker, 100 pixels either side of the middle, and
"Press a Key", blinking once a second. Game.ini's `title_music` plays.

#### Demos

After game.ini's `demo_wait` seconds on the title screen (20 unless it
says; 0 for never) with no key pressed, a demo plays: the level, its
music, the score box, "Demo" at the foot and "Press a Key" blinking.
Any key goes back to the title, not on to the menu; so does the demo's
end, and the next one waits its time again.

The demos are the game's own, in `demos/` ([demo.md](../formats/demo.md)),
each in turn by its file's name; one that can't be read, or whose level
can't, or is a map, is logged and passed over. A game with none plays the
engine's own: its player in the game's first level (or, where that's a
map, the level of the map's first entrance), at Normal, for twenty
seconds, or until it's stuck. In a game of episodes a demo is played in
the episode it names, with that episode's settings and folder, the
engine's player in the first episode's first level, and the title goes
back to the episode it had after it; a demo of an episode the game
hasn't is passed over.

That player looks ahead with the game's own physics. From where it is,
it plays each of a few dozen moves on a copy of the level, objects and
all, for a little over a second: walking either way; jumping held or
tapped, at once or after a run; a high bounce on the pogo stick (and
one straight down, which breaks a floor that breaks); waiting, then
going, for what moves; backing off for a run; and, with shots and an
enemy ahead, shooting first. These are the moves the editor's Reach
draws ([editor.md](editor.md#reach-and-the-ruler)), by the same code
(`src/engines/platformer/game/trial.cpp`). A move that dies is never
taken. Of the rest it takes the one that leaves the player nearest its
goal once let go for half a second, points picked up and enemies
stunned counting a little; one that gets to the goal beats them all,
the sooner the better. What a move is worth is the best of a few moves
more from where it ends, so that one into a dead end, a pit with no
way out say, counts for less. It plays the move through to landing
(a walk or a wait for a third of a second), working out the next one
from where that ends a little each tick meanwhile, so that no tick
costs much.

Its goal is the exit furthest from the level's start (a nearer one is
more likely a secret's); or first, for a door shut between it and there,
the key of the door's colour, the switch worked with Up that opens it,
or the gem holder that does, or that holder's gem. With no exit, it heads
right. When it has got no nearer its goal by half a tile in six
seconds, it gives up and the demo ends. It's fair at a level with a
plain way through, and gets lost in a maze; a game shows itself best
with demos of its own.

A demo plays as the editor's try does, where it was recorded
([editor.md](editor.md#trying-a-level)): the player has game.ini's lives
and shots (no difficulty's extra), a life lost puts the player back at
the last checkpoint touched (or where the demo started) with the level as
it is, and signs' messages aren't shown. It's the same each time: its
level is made afresh and moved on by the same controls each tick
([physics.md](physics.md)). It ends at the level's exit, too.

#### The story and the ending

The main menu's Story and the ending show the game's `story.txt` and
`ending.txt`, or the episode's own where game.ini gives it one
([game-ini.md](../formats/game-ini.md#episodes)): Story the episode
being played, or the last begun, or the first; without an ending, or with one of blank lines alone, the
game says "Well done: you have finished" and the game's title. A plain
file is one page, as it always was: a window of 12 lines, read on with
Up and Down, its `\r\n` line ends read as `\n`. With `[page]` and `[picture]` lines
([game-ini.md](../formats/game-ini.md#story-and-ending)), it's in pages,
each with its picture where its line says:

| Place | The picture | The text |
|---|---|---|
| `above` (the default) | At the top, in the middle; or in the middle of the screen with no text | In a window under it, as many lines as fit, at least 3 |
| `left`, `right` | At that side, in the middle down, at most half the screen across | In a window in the rest, wrapped to fit it |
| `full` | In the middle of the screen, behind | In a window of 4 lines at the foot |

A picture larger than its place shows its middle. Enter or Right turns
the page, Left turns back, and Up and Down read on in a page longer than
its window; Enter on the last page, or Esc on any, leaves it, as for a
plain file. The window's last line says which page it is ("(page 2 of
3)", "(2 of 3)" in a narrow one); a page of a picture alone has no
window. A picture the game can't show is left out, its page shown as one
without it, the window saying which page it is even with no text; Check names it
([objects.md](objects.md#checking-a-game)).

A page can move ([game-ini.md](../formats/game-ini.md#moving-pages)):
its picture slide in from a side or pan across, sprites of the game's art
walk over it along straight lines, its text typed a letter at a time, a
sound play and the music change at their ticks, and the page turn by
itself. The motion goes on in the game's ticks from when the page is
shown, as many a second as the Game Speed has (60 at 100%, slower as
play is), whatever the frame rate, and the same each time: every place
on the way is worked out in whole numbers from the tick. Sprites are
placed on the 320 x 200 screen, in its middle on a wider one, drawn over
the picture and under the window; a page of motion and no text has no
window, unless it names a picture the game can't show. Typing, the window is its whole size
from the first, the lines not yet typed blank. Enter or Right while a
page still moves brings it to its motion's end, typed whole, the music
as the page would leave it and no sound on the way, and holds it there,
even past a `[turn]`; the next press turns it, as on a page without
motion. Left turns back to a page's start, to move again. Leaving the
story or the ending, music a page started gives way to the title's again.

### The main menu

| Item | What |
|---|---|
| Return to Game | Back to the game, while one is going |
| New Game | In a game of episodes, which ([below](#episodes)); then One Player or Two Players ([below](#two-players)), then Easy, Normal or Hard ([objects.md](objects.md#every-object)): its lives and shots are game.ini's, with the difficulty's `extra_lives` and `extra_ammo` ([game-ini.md](../formats/game-ini.md#easy-normal-hard)) |
| Load Game | The six saved games ([below](#saved-games)) |
| Save Game | While a game is going: a slot, then a name |
| Options | Sound, music, the score box, the game's speed and its help ([below](#options)) |
| Controls | What each action is bound to now ([below](#controls)) |
| Story | The game's `story.txt` ([below](#the-story-and-the-ending)); not there for a game without one, or with an empty one |
| High Scores | The table |
| Level Editor | The editor ([editor.md](editor.md)), unless game.ini's `editor=0` |
| End Game | Back to the title, after asking |
| Quit | After asking |

Up and down move through it, repeating while held; Enter picks, Esc goes
back. Esc in play opens it. The item chosen has a drop beside it.

### Episodes

In a game of more than one episode ([game-ini.md](../formats/game-ini.md#episodes)),
New Game first asks "Choose an Episode": a line to each, in game.ini's
order, the one last begun chosen (the first at first). Under the list is
the chosen episode's blurb, up to three lines, the panel as high as the
longest needs so that it stays put; with a picture, the picture is over
the panel in the room above it, its middle where it's larger. An
episode finished says "Finished" at its right. One whose `needs` isn't
finished says "Locked", drawn dim, and its blurb starts "Finish The
Valley first."; it can be moved to, to read, but Enter on it does
nothing. Esc goes back to the main menu. A game of one episode, or
none, asks nothing.

The episode chosen plays as game.ini's `[episode]` says: its levels
from its folder, its first level, its lives, shots, goal items and
abilities, its map's music, its story and its ending; everything else
is the game's. Won, it's finished, kept in the save folder
([sav.md](../formats/sav.md#episodes)), and those that need it are
open from then on. A saved game goes on in its own episode, a save
from before the game had episodes in the first. The high scores and the
best times are each episode's.

### Options

| Item | Values | What |
|---|---|---|
| Sound | Off, 25%, 50%, 75%, 100% | How loud the sound effects are |
| Music | Off, 25%, 50%, 75%, 100% | How loud the music is; Off stops it |
| Sound Effects | Sound Card, PC Speaker | The sound effects: the game's own files and the engine's, played together, or the PC speaker's, one at a time ([sound.md](sound.md#the-pc-speaker)); the music as it is either way. At first as game.ini's `sound_effects` says, Sound Card unless it says otherwise; not there in a game that allows only one |
| Score Box | On, Off | The score box in play |
| Game Speed | 100%, 85%, 70% | Ticks a second: 60, 51 or 42 |
| Lives Never Run Out | Off, On | The last life is kept |
| Key Symbols | On, Off | Each key colour's symbol over a game's own gems, holders and doors |
| Screen Fades | On, Off | The fade through black between screens ([below](#screen-fades)) |
| Level Timer | Off, On | The level's time in play, at the top right ([below](#level-times)) |
| Screen Shake | On, Off | A level's screen shakes ([objects.md](objects.md#scripted-events)); Off draws them still, the play the same. Only in a game whose game.ini's `objects` has `shake` |
| Weather and Dark | On, Reduced, Off | A level's weather and darkness ([lvl.md](../formats/lvl.md#effects)): Reduced, the weather a quarter as thick and the dark half as deep; Off, neither, a dark level drawn as any other |
| Language | English, then the game's others | The language of the engine's words ([below](#languages)); only in a game with a translation |

Left and Right step an item down or up, stopping at its ends; Enter steps
it up, and from the last value round to the first. Each change is kept
at once, in the game's `settings.ini` ([sav.md](../formats/sav.md#settingsini)),
for the next time it's played.

Sound Effects is kept in `settings.ini` only once it isn't what the
game's game.ini chooses: chosen back, it's taken out again, so a player
who never changes it has no word of it there, and follows the game's
choice if that changes.

Game Speed slows the clock, and nothing else: each tick is the same, the
jumps as high and the timers as many ticks long, so a level plays the
same tick by tick, only slower.

Lives Never Run Out keeps a life that would end the game: the player goes
on with one. From then on the game is helped, saved games of it too, and
its score is kept out of the high scores: at its end, won or lost, a
message says so, with the score, in place of the name asked for.

Key Symbols is for a game with its own art, whose key gems, holders and
door tiles may differ by colour alone: red's symbol is a disc, blue's a
square, green's a triangle and yellow's a diamond, drawn with a black
edge in the middle of each gem, holder (only its outline while it's
empty) and tile of a closed door. The engine's own art has the shapes in
it ([art.md](art.md#key-colours)), and nothing is drawn over it.

Weather and Dark is for a player who finds the falling pieces or the dark
hard to play through. It changes only what's drawn, never the play: a
level's ticks are the same with it at each value.

Neither the speed, the help, the fades, the timer, the effects nor the language is a launcher option: the game's Options
set them, while it's being played, and a launcher option would be a
second place for the same setting, the two able to disagree.

### Languages

The engine's own words (every menu, Options, the status window, Level
Done, the messages, prompts and cards, the Controls page, the saved
games' lines, the score box's two players) are said in the language
Options has, from the game's `lang/<code>.txt` files
([lang.md](../formats/lang.md)), with English for any a file leaves out.
English is built in, and the language at first. Changed, the menus
shown are said again in it at once. The game's own words (its title,
levels, signs, story and ending) are the game's, in whatever language
it wrote them; the level editor stays in English. The status window's
and Level Done's labels make a column as wide as the widest of them,
eleven characters in English, and the Controls page's actions one as
wide as the longest; menus and windows are as wide as their words,
counted in characters, up to the screen's width.

### Screen shape

The launcher's Screen Shape, among the engine's settings, and each game's
own: 320x200 (16:10), the default, or Widescreen 356x200 (16:9), as
tall and 36 pixels wider, 355.6 rounded to an even width. Square pixels
either way, scaled to the window as the backend does. The wider screen
shows more of a level and a map at the sides; everything is placed from
the screen's size: the camera's middle fifth and centring, the score box
at the top left, a health bar, the windows, menus and cards in the
middle, the title's picture and figures. A level narrower than the
screen is in its middle, the sky either side. The editor's try-out
(F5) is the game's shape too, as wide as the editor's window, black above
and below a wider one ([editor.md](editor.md#trying-a-level)). The
engine test plays at 320 x 200, and its record stays that shape's.

It's a launcher setting, and not one of Options, because it's the
window's picture: the backend sizes the window's frame to it when the
game starts.

### Screen fades

Going into a level or onto a map, back to a checkpoint, to the ending,
and back to the title from a game, the screen fades through black: the
old picture darkens over 8 ticks, then the new one brightens over 8, a
little over a quarter of a second. Each step is a whole sixteenth's
shade, worked out in whole numbers from the ticks. Only the picture
fades: the new screen is already there under it, ticking as it does (a
level's card, a map the player can walk), so any key ends the fade at
once and does what it does as well, and a game plays the same with fades
on, off or skipped; the engine test's record doesn't change with them. A
key that began a fade (Enter on New Game, a jump on an entrance) doesn't
end it. Options' Screen Fades turns them off.

A teleporter in a level fades its own way, as part of the play rather
than between screens: the world darkens to black over 20 ticks and back
over 20, the score box over it as ever, and the view goes straight to
where the player is put while it's dark ([objects.md](objects.md#teleporters-in-a-level)).
Being the world's own, it's drawn with Screen Fades off too.

### Playing

Each level starts with a card, "Entering" its name, for a second and a
half. The score box at the top left shows the score, lives and shots,
unless Options turns it off. Enter shows the status window: the level, the
score and the next extra life, lives, shots, drops, key gems and the goal
items with game.ini's `goal_name`, in a game that makes some abilities
found the abilities had ("Abilities swim, shoot", or "none";
[objects.md](objects.md#abilities)), the level's secret areas found ("Secrets
1 of 3", in a level with any), the difficulty, and the level's time so far
with its best ([below](#level-times)). In a game with them it lists too
the game's weapons had with their shots ("Unlimited" for one that never
runs out), each player's health ("2 of 5"), and a boost had, with its
seconds left ([objects.md](objects.md#health-weapons-and-boosts)), and
each item carried with how many of its most ("Bomb 2 of 9";
[objects.md](objects.md#items-to-carry)), and in a level with a Bonus
Word each word's letters, `_` for each not yet taken, with "out of
order" after once it's broken and "spelt" once it's done ("Letters
S_Y"; [objects.md](objects.md#boxes-devices-and-letters)). A power-up's message, taken, is
shown as a sign's is. A sign's message is
shown in a window, its words wrapped at 40 characters, a UTF-8 character
of several bytes counting as one (a word longer than that broken), with its line breaks kept; one of more than 14 lines is
shown 14 at a time, "(1 of 2: a key reads on)" under each but the last,
a key for the next page, and the level waits till the last is read. An enemy or a device with a health bar
([objects.md](objects.md#enemies)) in view shows it across the top. A
level with a Bonus Word has a strip at the foot of the screen spelling
each, its letters dim till they're taken, bright once taken, red once
the word is broken and green once it's spelt; a level without one has
nothing there.

#### The status bar

The score box's second line has the lives and the first player's
weapon in hand with its shots: the ammo's gem and the ammo in a game
without weapons, and with the blaster in hand; a weapon's pickup frame,
and "--" for one that never runs out. Under it, in a level of a game
with health, a box with a row of hearts for each player, the second's
magenta: one for each of full health up to 10, those lost hollow, or a
bar for more. In a game of two with weapons, the second player's
weapon in hand and its shots are at the end of their row. A player with
a boost has a box under that, its orb and the seconds left, blinking in
the last two, the second's beside the first's. A player with an item
chosen has a box under those, its look and how many are carried, the
second's beside the first's, its count in their colour. All of it is drawn by the
engine, over the game's art; a game without health, weapons, boosts or
items has the score box as ever.

On a world map, standing on a level's entrance shows the level's name in
a box at the foot of the screen, read from its file (the file's name for
one that can't be read), with "Done" after it once the level is
finished, and its best time at the difficulty played, if it has one.
A wanderer met sends the player back, or plays its level, and a
blocker beside the player shows its message at a jump, as a sign does
([objects.md](objects.md#wanderers-and-blockers)).

### Two players

New Game asks "How Many Players?", One Player first. Two play together
in one world, each with their own keys and controller
([controls](#controls)); the menus are the first player's. They share
nearly everything, so that neither waits on the other's choices: the
score, lives, shots, drops, goal items and key gems are the two's, as
one player's would be, and either picks them up or uses them. Either
going in at the exit finishes the level for both. On the world map
there's one walker, whom either steers, and the levels they go into
have both again.

Lives are one count for the two. One who falls while the other plays on
costs a life at once and is out of the level, waiting; they come back
when the other reaches a checkpoint, lit or not, and blink a moment, out
of reach. One who falls with no life left stays out until there's one
(an extra life), and comes back at the next checkpoint after that. With
both down, the level is lost as with one player, a life taken for it,
and Try Again brings both back. The game is over when the level is lost
with no life left: so, with the other out, the last one falling. Every
level they go into starts with both.

The score box has a line under it, "1UP" and "2UP" in each player's
colours, grey for one who's out; the status window says how each is
("Playing", "Out, back at a checkpoint", "Out, back with a life"). The
high scores have one place for the two, asking for "Your names" ([high
scores](#high-scores)); their best times are kept with one player's
([level times](#level-times)). The second is the first's sprite with its
blue-green jacket made red-blue, or the game's own `player2` frames
([sprites-ini.md](../formats/sprites-ini.md#the-frames)). How the view
keeps both in sight is in [physics.md](physics.md#two-players); how
enemies choose between them, in [objects.md](objects.md#two-players).
Demos are one player's, and so is the editor's Try
([editor.md](editor.md)).

### Losing a life

Lives are counted as the level (or its last checkpoint) began with them;
one is taken. With some left, the menu is Try Again (from the checkpoint,
or the level's start) or Back to the Map; Esc doesn't leave it. With none
left the game is over. Back at a checkpoint, the player blinks a moment,
out of reach of enemies, darts and beams ([physics.md](physics.md#hazards)).

The score goes back as well: a level's points are kept once it's
finished. Try Again from a checkpoint has the score as it was touched;
from the level's start, Back to the Map and a game over have the score
the level began with.

A level that can't be read any more for Try Again goes back to the map,
named in a message ("The level caves.lvl can't be read."), or without a
map to the title; a map that can't be read for Back to the Map goes to
the title as well. That's the game's fault, not the player's: no game
over, and no high score. So is New Game whose first level can't be read,
which leaves any game being played.

### Finishing

A level with a `par` ([lvl.md](../formats/lvl.md#level)), a secret area,
or items when game.ini has an `items_bonus`, is tallied at its exit: a
window with its name, "Level Done", the time it took (against its par in
whole seconds, with game.ini's `time_bonus` for each second under it), its
best time ([below](#level-times)), the secrets found
(with `secret_bonus` each), the items collected (with `items_bonus` if
all were), the bonus and the score. The bonus is added as the window
opens; it goes after five seconds, or a key half a second in. A level
with none of them still has its end marked in the same window: its name,
"Level Done", its time to the hundredth of a second and its best, and the
score, for two seconds, or a key half a second in.

#### Level times

A level's time is its ticks played, 60 a second, shown as minutes,
seconds and hundredths (`1:05.23`, the hundredths cut, not rounded). It
counts only while the level moves: not while the game is paused, the
status window or the menu is open, or a sign's message waits; and not
before the level's card has gone. Game Speed doesn't change it, a
slowed game having the same ticks, only slower. A life lost puts it back
as the level was there: to where the checkpoint was touched, or to 0
from the level's start, so the time is of the run that got through. A
saved game keeps it.

Finished, a level's time is kept as its best at the difficulty played,
when it has none or this one is less; "Best" on the Level Done window
then says "New Best". A game Lives Never Run Out kept going keeps no
time, as it keeps no high score ([options](#options)), and shows the
best there was; so does a game a cheat or a debug key was used in
([below](#cheats)). The best times are kept for the next time the game is
played, in the save folder's `times.txt`
([times.md](../formats/times.md)). Options' Level Timer shows the time
in play, in a box at the top right, off unless it's turned on.

An exit goes back to the map, the level marked done; in a game without a
map, to the level's `next`. An Exit Door can lead somewhere of its own
([objects.md](objects.md#the-player)): its Leads To, a level or a map,
in place of either (a level played from a map goes back to the map
after); its Arrive At, the name (`id`) of an object on the map it goes
back to, where the player is put in place of where they were; and its
Marks Done, a name kept with the levels finished, that gates can need. A level with `final=1` finished, or any level
finished with game.ini's `goal_count` goal items collected, wins: the game's `ending.txt` (or "Well
done", [above](#the-story-and-the-ending)), then the high scores. An exit with no map and no `next` wins as
well, with "Well done" and not `ending.txt`; Check says so
([objects.md](objects.md#checking-a-game)).
A map or `next` level that can't be read is no win: a message names it
("The level caves.lvl can't be read."), and the game goes back to the
title.

### High scores

A game ending with a score in the table's eight best, above 0, asks for a
name ("Your names" for two, typed as one), then shows the table: the score, the goal items, the name. Enter
takes the name once one is typed; Esc puts "Player", or the language's
word for it ([lang.md](../formats/lang.md)). The names make a column 16
letters wide, counted as letters, not bytes, so that one with accents
lines up with the rest.

In a game of more than one episode the table is the episode's: its
title says which ("High Scores: The Valley"), the episode just played,
or the last begun; Left and Right show the other episodes' tables in
turn, a line at the foot saying so.

### Saved games

Six slots, each with a name typed as it's saved (the slot's own name
offered, "Saved Game" for a used slot without one, or for an empty slot
the name of the level or map played, replaced by the first key typed;
Enter on no name does nothing). Load Game and Save Game show each used
slot's name, and the date and time it was saved, and under it the level
or map it was saved in, its difficulty and score: "Cave Mouth, Hard,
score 1200"; in a game of more than one episode, its episode first:
"The Peaks, Cave Mouth, Hard, score 1200". A place too long for the panel is shortened and ended with
"...", so that the difficulty and the score show. An empty slot is
"Empty".

Saving into a used slot asks first, "Save Over This Saved Game?", and
loading while a game is going, "Load It and End This Game?"; No, the
first offered, or Esc, goes back to the slots.

Saved on the map, a game goes on from there, unless the map has changed
since so that the spot is outside it or in a wall: then from the map's
start. A map's wanderers are where they were as it was saved, going the
way they were ([sav.md](../formats/sav.md#a-saved-game)), unless the map
has changed since. Saved in a level, it goes on from where it was, the level as it
was then: its tiles, everything in it, the player, what's carried, the
tally's clock, the secrets found and the checkpoint touched, which a
life lost goes back to as before. A card says "Back in" and the level's
name first, as "Entering" does going in. A save from before levels were
kept, or of a level changed since, goes on from the level's start, as
the player came into it; for a changed level a message says so
([sav.md](../formats/sav.md#level-state)). The launcher's Continue Game
lists the same saves, each as its name and the same detail ("Before the
cave: Cave Mouth, Hard, score 1200"), beside its date.

### Controls

The keys are the launcher's to change, in three sets: playing (left,
right, up, down, jump, pogo, shoot, next weapon, use item, next item,
status, menu), menus (up, down,
left, right, accept, back), and Player 2's moves (left, right, up, down,
jump, pogo, shoot, next weapon, use item, next item), read only in a
two-player game. Next
Weapon does something only in a game with weapons
([objects.md](objects.md#weapons)), and Use Item and Next Item only in a
game with items ([objects.md](objects.md#items-to-carry)); the main
menu's Controls lists each only there. Next Weapon is Right Shift,
Player 2's Left Shift, as every letter is another control's or in a
cheat word; Use Item is B or Right Ctrl and Next Item Tab, Player 2's K
and Q: the letters no cheat word has, so that typing a cheat uses
nothing. Their defaults are in
the engine's README ([Using it](../README.md#using-it)). The launcher
offers Player 2's controller, and its Game Controls a Bindings For
choice: Player 2's controller bound to a playing action (`pad2:`,
`axis2:`) is the second player's too.

The main menu's Controls lists them as they're bound now, under "Playing",
"In the Menus" and "Player 2, in a Two-Player Game": each action, then its keys and buttons by name
("Left Arrow", "Pad A", "Stick Left", "Left Click"), as many to a line as
fit and the rest under them, or "Not Bound". Up and down read on, as the
story does.

### Cheats

For players, as the genre's games had them: a word typed in a level (not
on a map), its letters one after another, other keys between them or
not. The words are the engine's own, of letters no default control has,
so that typing one doesn't play; a letter bound to a control in the
launcher still does that too, and one bound to a control that opens a
menu (P to the main menu, say) keeps its word from being typed, as the
menu opens at the letter.

| Typed | What it does | Note shown |
|---|---|---|
| `plenty` | 99 shots, and a key gem of each colour held | Cheat: full shots and a key of each colour |
| `lively` | Five more lives, up to 99 | Cheat: 5 more lives |
| `jumpover` | Leaves the level as an exit with no way of its own does: marked done, on to the map or its `next`, or the game won; no tally, no bonus, no time kept | Cheat: level skipped |

They work only when all three allow them: the build
(`RELUVA_CHEATS`, on unless turned off), the launcher's *Allow Cheats*,
on unless switched off (`allow_cheats` in reluva.ini;
[DEVELOPMENT.md](../../../DEVELOPMENT.md#build-folders)), and the game,
whose game.ini can say `cheats=0` ([game-ini.md](../formats/game-ini.md#game)).
Otherwise the letters are only what they're bound to.

A note says what each did for two seconds at the foot of the play, in
the game's language ([lang.md](../formats/lang.md)). From the first, the
game is marked as cheated: its score goes in no high-score table, its
levels keep no best time, and at its end, won or lost, a message says so
with the score, as for Lives Never Run Out ([options](#options)). A game
saved after keeps the mark (`cheated=1`, [sav.md](../formats/sav.md#a-saved-game)),
so that loading it doesn't clear it; a new game starts without. A
cheated game that wins its episode still finishes it, opening the
episodes that need it ([game-ini.md](../formats/game-ini.md#episodes)):
a choice, so that a player stuck can cheat on to the next.

### Debug keys

For the game's maker, not its players: they work only in developer mode
(`developerMode()`, `src/common/developer.h`): built in
(`RELUVA_DEVELOPER_KEYS`, which a release for players turns off) and the
launcher's *Developer Mode* switched on. They are apart from the cheats:
neither the launcher's *Allow Cheats* nor game.ini's `cheats` turns them
off, and a build without cheats keeps them. Each is an F key alone, in
play, which no control has by default. They take no modifier, as every
Shift, Ctrl and Alt is a control's (Jump, Pogo Stick, Next Weapon, Use
Item), which one held for a debug key would work as well; held with
one, or out of developer mode, the F key is a control's as ever.

| Keys | What it does | Note shown |
|---|---|---|
| F2 | God Mode on and off: nothing kills, not hazards, enemies, darts, zapper beams, water without the swim ability, lava, a crusher nor an auto-scroll's edge ([objects.md](objects.md#scripted-events)); a fall out of the level puts the player back where a life lost would, nothing lost | God Mode: On |
| F3 | No-Clip on and off, in a level: through walls and floors with nothing pulling, two pixels a tick each way the controls go, kept inside the level. It still hurts, but for God Mode. Inside a wall (a tile solid on every side), it isn't turned off, which would leave the player stuck there, but says so | No-Clip: On; No-Clip stays on inside a wall |
| F4 | A key gem of each colour, 99 shots and every ability | Every key, full shots and every ability |
| F5 | Go to a Level: every `.lvl` in the episode's levels folder, by its name and file, sorted by file, the one played chosen. A level gone to plays as one entered from the map (back to the map after, in a game with one) or, for a map, walks it; what's carried goes with it | None |
| F6 | Collision boxes on and off: each player's body in white, enemies, darts and lit zapper beams in red, the rest of the level's things in yellow | Collision Boxes: On |
| F7 | Skips the level, as the cheat `jumpover` does | None |

God Mode, No-Clip, F4, Go to a Level and F7 mark the game
as cheated, as a cheat does, finishing an episode all the same
([above](#cheats)); the collision boxes don't, being only
drawn. God Mode and No-Clip stay on from level to level till turned off,
a new game or a saved game loaded (one that can't be loaded leaves
them on); they aren't saved, a game saved with them on going on without
them. So a game isn't saved with a player inside a wall, where only
No-Clip keeps them: Save Game says "The game can't be saved with a
player inside a wall: they would be stuck there." and opens no slots.
Save Game is the only way a game is saved: there's no quick save, none
on quitting, and the launcher's Continue Game only loads one. A menu
too long for the screen, as Go to a Level's can be, shows the part
round the item chosen, a small yellow arrow under its title while
there are items above, and one under its items while there are more
below; a menu that fits has neither.

Neither the debug keys nor the cheats are in the level editor's try
(F5), which is where demos are recorded (F9,
[editor.md](editor.md)): no demo has them. The title screen's demos are
played without them, and with nothing set the world plays tick for tick
as before there were any.

## In Reluva

`Game` (`src/engines/platformer/frontend/game.cpp`) is every screen, and
reads the cheats' letters and the debug keys from the events before the
controls do; the world has the debug keys' powers (`World::setPowers`,
given each tick, none in what `saveState` writes);
`ControlInput` (`src/engines/platformer/frontend/controls.cpp`) turns the
launcher's bindings into what the game reads each tick. A key, a mouse
button, or a joystick's button or hat pressed and let go between two
ticks, even within one frame, is held for the next tick, so the shortest
tap still jumps. A gamepad is read once a frame: a button of it seen down
then is held for the next tick the same way, and one pressed and let go
between two frames is too, where the platform tells of it
(`System::takeGamepadPresses`; the SDL3 backend counts the gamepad's
button events). A tap told of after a screen's change, its press made on
the screen before, is dropped. A joystick's axes count only as they're
held at the tick. The status window's and the menu's keys are kept the
same way for the next frame. With two players, `ControlInput` has a
second resolver for the second player's moves, fed both controllers
(`System::readGamepad(1, ...)`), whose actions are the `player_2`
context's and the playing actions' `pad2:` and `axis2:` inputs, which the
first player's no longer has. The game runs
at any frame rate from 30 to 240, its ticks always 60 a second; what
blinks on its screens (Press a Key, the menu's drop, the name's cursor)
goes by the clock, the same at any frame rate.

## Sources and checks

- **Where the facts come from:** the engine's own design. The status
  bar's hearts, weapon and boost are drawn in code, not taken from the
  game's art, so that every game shows them the same way, and only when
  the game has them, so a game without them shows what it always did.
  Next Weapon is one control that goes round, as the genre's games of
  the time had it with few buttons, rather than one each; Next Item
  likewise, with Use Item beside it, so an item is used without a menu
  and play never stops for it.
- **Episodes:** the menu, the lock and the tables kept apart are this
  engine's own design, from the genre's games sold in parts; see
  [game-ini.md](../formats/game-ini.md#sources-and-checks). The engine
  test's `episodes` case asks which of two, draws the first's picture
  and not the second's, won't start the locked one, wins the first and
  sees it finished, the second open and the first's high scores and
  best time in its own files, shows the second's table with Right,
  plays the second with its own lives from its folder and its story,
  and lists, loads and resumes the saves of each in its episode.
- **How it was checked:** the engine test plays from the title through a
  new game, a level, the status window and a saved game, and goes on
  with it as the launcher does (`platformer.engine`). Its other cases
  load a map spot that's no longer there, finish a level whose map or
  next level can't be read, step the screens at 30 and at 240 frames a
  second, press keys for less than a tick, tap a gamepad's button and its
  Start between two frames and see one jump and the menu, and the tap not
  told of not seen, finish a level three times and see the best time kept
  and replaced only when beaten, the clock stopped by the status window,
  and the Level Timer drawn only when on, lose every life after a
  checkpoint with Try Again, press Enter on an empty name, and leave a
  high score's name untyped in a language whose word for it has accents,
  seeing it in line in the table. Others
  read the Controls page with the launcher's bindings and without, look
  for Story with and without `story.txt`, step Sound and Music and see
  the sound player's volumes and `settings.ini` follow (the mixer's
  follow them in `platformer.unit.formats`), walk the same way tick by tick
  at each speed with the ticks a second as they should be, lose every
  life with Lives Never Run Out and see no name asked for, start a new
  game at Easy and Normal with their lives and shots, try every debug
  key out of developer mode and in it (God Mode over spikes, No-Clip up,
  the supplies, the boxes, Go to a Level twice, a skip that wins) and see
  the game kept out of the high scores and the next game unmarked
  (`debug keys`), see No-Clip kept on inside a wall, the game not saved
  there, and God Mode kept by a saved game that can't be loaded
  (`debug keys kept`), see Go to a Level's arrows in a game of twenty
  levels, below at its top, both in its middle and above at its end
  (`long menu`), type each cheat with the launcher's Allow Cheats off,
  on, and with `cheats=0`, a code broken by a letter, and see the
  cheated game's end keep no best time and no high score, a cheated save
  stay so once loaded (`cheats`); and start a
  two-player game, walk the second alone, save it in the level and go
  on there with both, and lose every life (one down, then both, then a
  game over), see a level's tally
  and its bonus, waited out and passed with a key, and a level's end with
  nothing to tally, fade into a level and skip the fade with a key, leave
  by exits that lead on, mark a name and arrive at a spot on the map, see
  an entrance's name, play at both screen shapes, save over a
  game, answering No and then Yes, load over one, and see a place too
  long for its slot shortened, save in a level and go on there (its
  checkpoint too), show a story with pictures above, beside and behind
  its text, turned forwards and back, and an ending of two pages, and
  wait on the title for the engine's own demo and the game's, in turn,
  each the same twice, left by a key or by its end, with none at
  `demo_wait=0`. `platformer.unit.demo` plays the engine's own demo
  player against a plain one that runs right and jumps at what's ahead:
  it gets 20 tiles further in the sample's first level, out of the
  grotto, and out of six of eight made levels of gaps, steps, spikes,
  walkers and a wall too high to jump (further than the plain one in
  the rest), the same each time, never off the level's left edge; and
  with the exit behind a wall to the top of the level, it gives up in
  under ten seconds, no life lost. The unit tests read `settings.ini` with
  and without its volume keys, and draw key gems,
  holders and doors of a game's own art with Key Symbols on and off.
  The engine test's `bonus word` sees no Letters line in the status
  window of a game without words, and a word's letters as `___`, then
  `SK_` once two are taken; `platformer.unit.objectives` draws the
  word's strip in a level with one, and nothing there in a level
  without.
