# Star Trek: Away Team: testing

## Automated checks

### Unit tests

`tests/engines/stawayteam/unit/`, a file per topic, each a suite
`stawayteam.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stawayteam.unit.detection` | Recognising the game: an empty folder and the program alone aren't the game; its two files, whatever they hold, are an unknown release. Importing it: from a CD's `Setup` folder, the files Reluva uses and the movies in their folders, the readme and the manual, and not the rest, and none of its content missing; from an install without movies, with a note, and added as it is, its movies named as missing |

| `stawayteam.unit.maps` | A map read (its size, camera, minimap, song, ground grid, models, spawn points and polygons); its ground's cells drawn, textures blended by their values and a polygon over them; the camera kept on the map; ways found along waypoints' lines, and none where there's none; an officer at their spawn point, walking where sent at the walk's pace; a camera's script read and played: panning eased, a line shown, the team beamed in, a cut that keeps its time, and skipped to its last step, or skipped in its last step's wait and nothing run again; an officer walking into a trigger, relayed to an arrow turned on and off, once only; a guard patrolling its route, looking about, seeing an officer, alerted and attacking; officers chosen by key, Shift and box, sent together and set running; a wall hiding an officer, a guard shooting her down past it, its beam going down to the ground 200 ahead of it, and an officer killing it; an officer's muzzle 0 before her first shot and her phaser's after, and kept in a save; footsteps as loud as Stealth and the move make them, a noise heard and one not, a guard going to look and back; a mission's objectives read, counted to complete, its Win Action ending it with its message, a protect objective failing as its officer falls; a guard's alert calling those in its radius, its stun gun downing an officer, a hurt guard retreating to its alarm, one sent after an officer pursuing him; an officer's items and counts, a concussion grenade thrown at 45° landing half way and skipping on to the guard it was thrown at, stunning it in its reach, a grenade thrown short of an officer skipping on to hurt him and none left after, a grenade thrown over a wall from where the officer stands, one that Needs LOS walked round for, and its range on the ground with the foreshortening undone, a hypospray healing an officer; time stopped with orders given and going on, orders cancelled, the vision button's states and an enemy's sight tinted in front of it and not behind; a phaser switched to stun stunning a guard unhurt, a remote mine put down and set off, a tricorder reading a guard's description; a relocation choosing the officers in its polygon, one leaving a map and arriving on another, the mission's end shared by its maps; a water warp's waves and its rows moved with time; the ground's fractal the same each time, its corners the map's and its edges shared by the cells beside; the view scrolled by the mouse at its edge, speeding up and slowing to a stop; Zoom Out held to its most, Reset, and Zoom In let go easing back; a guard alerted by the nearer of two officers; a wall cut in two strips, a lifted crate drawn over one and under the other; a hostage taken off the team left on the map, revived by a hypospray and back on the team; an enhancement making a team-mate's weapons do a quarter more for its 60 seconds; a phaser set to overload going off at its holder after 10 seconds, and one thrown going off where it lands; the Psychic Rack refused on an immune guard, taking another over (of the team for the while, Slovaak standing still), sent after a third which goes after it in turn, its hurt shared with Slovaak up to half his health, let go and Slovaak chosen, and ending as its charge runs out; a head's colour fading out to grey at half brightness over a quarter second while its officer's not chosen and back once they are, Damage Background blinking from a hurt and Hover Background fading in and out with the pointer; the pause button at the right end of the Pause Indicator's strip, and the strip's beat; the full inventory opened by a right-click on the bar, showing a place's items above it, a click on one choosing it and closing it, and closing 1.5 seconds after the mouse leaves; a guard's patrol path walked Back and forth from its nearest corner, its End of path action run at the end, and begun again at the corner nearest it; two officers sent to numbered targets, the second there giving up beside the first and, sent again, going to the next; a network game's map, the other's order carried out by the host and the host's state read by the other, who keeps its camera and own choice, and hears the host's dialog and voice-over once, as the world brings them, and none of its own; a camera script whose second step names another map going on there from that step, the view on its part; an officer from an original's save walking on to where they were sent; a map from an original's save with its queued action run a second later, its series at its second action, the officer standing in a trigger not setting it off again and the officer chosen chosen; a dialog's voice-over half played as the game's saved going on from there as it's loaded; an officer's line said in their own words and recording, and in the mission's where they have none; an officer chosen saying a Select line to the player who chose them alone, hurt saying a Damage line, none over another and none as they fall; an item's recording and the failure lines for a class, or Generic ones, heard only while the officer's chosen, and written from their script without voice-overs; a number key choosing its officer alone and again bringing the view to them, Ctrl keeping a group and Shift calling it back, kept in a save, neither while a camera script plays nor for another player's officer, and Ctrl+S asking for the keyboard screen, a script playing or not; an action set in Game Controls leaving its own key alone and pressed by the launcher's input; a guard sighting and shooting an officer alike at 30, 45 and 60 frames a second; a scroll key and the zoom held as the game pauses let go; the End Game Menu, and a window outside the map, holding the game and its time; a dialog line typed out 90 characters a second, time stopped or not, but not under a window; the team bar's slot under the pointer told; over a slot, the chosen hypospray's cursor, the Action Button there sending her to use it on him, the Move Button choosing him, again moving the view to him, and with two chosen choosing him alone; the remote mine's DETONATE pressed while held and going off as it's let go on it; the audio decoy's wave smooth, noisy as a decoy's put down and smooth again 2 seconds on; a map and the game written as the original saves them and read back, the officer a part of their own and chosen, the enemy in its state, the times, the picture and the references' list where the holder says |
| `stawayteam.unit.menus` | Fonts: a line's width with nothing between characters, lower case drawn as capitals in a font without it, control characters left out, others it hasn't got drawn as its first; the credits' lines (comments left out, blank lines kept, long ones cut); the toolkit's widgets (a picture dimmed, a picture button's label, shortcut and click, a toggle's size and click, a frame's sides, a slider's height and dragged value, a check box's size and key); the options' file (defaults, written and read back, the sound's on the mixer); the controls (the actions' defaults as shown, a key taken from another action, a held key, kept and read back, reset); Game Controls (the 48 actions' ids, labels and defaults as tokens; a binding's tokens and back, those the launcher can't name or the game can't hold refused; options.ini read, written and refused for a shared input or a changed file, an action the launcher can't name left out; the actions set taking over, one held as play starts waiting to be let go, the wheel's a press let go at once); buttons: the `&` left out of the label and its shortcut kept, chosen by the shortcut (not with Ctrl), by a click, and not when let go off it; fonts' lines broken at spaces and line breaks, and beside a picture; the briefing: a mission's lines read, typed out, Space showing a line whole and the next coming, END BRIEFING leaving, and a long line scrolled by its bar's down arrow a pixel, the wheel 12, the track 10 and the thumb dragged; the debriefing: its lines read, its panels fading in one after another, CONTINUE after the last fading them out in turn and then going on; the escape menu: its buttons, RESTART MISSION asked first, CONFIGURE, and a network game's CONFIGURE, END GAME and RESUME alone, and on a map its RESTART MISSION, said yes to, beginning the mission again rather than restarting its maps; the End Game Menu failed alone, at a network game's host and for the player who joined, Enter pressing LOAD GAME, RESTART or END GAME; the original's saves read compressed and as text, named by their description, their team and items found; Reluva's saves written and read, and a mission's start saved, one save each mission; the team selection: a roster, its fields, items and item types and a mission read, the team to start with, START MISSION refused while an item is missing and EXIT asking; a mission's score, the items found by it (not those at -1), an officer's items as had, found and overridden; saves written, read back and listed; the save and load screens; the loading screen's picture, LOADING ending at (500, 363) and the spinner turning at (515, 335) |
| `stawayteam.unit.network` | Network games over the in-memory network: a game found by broadcast, joined, a third refused; the chat both ways in one order; only the host choosing the mission and starting; the countdown seen by both, stopped by another mission or the other leaving; all of it again losing a third of what's sent; the host leaving; the other's commands reaching the host once each, in order, and the host's world reaching it whole then as its change, an order given as it's on its way given again over it till a world has it; the host's new round reaching it; a game made after the browser's first asks found by its later ones; Choose Netgame without a network, finding a game, the name cut at 16; the Net Lobby's typed line sent with Enter, the first mission chosen, the start given once each |
| `stawayteam.unit.particles` | Particle systems: envelopes moving and ending each way; bursts at their rate, stopping after their number, turned on and off; a particle rising, falling at its Gravity's rate and bouncing, swirling at its distance, one that Tries To Collide turned back at a wall and one that doesn't going through; cylinder and line start shapes; on a map, a system turned on by its message, and an entity an action makes with its own system, deleted on time; sparks meeting a crate setting off its collide trigger Triggered By Anything and not one by Players; a Collidable spark in the way of a thrown thing, turning it, and of a shape put over it, and not without Collidable |
| `stawayteam.unit.formats` | Frames (raw, each kind of run-length code, blended pixels with their alpha (a 255 kept short of whole) and drawn in 16 bits, where a click meets them, damaged ones), objects in binary (a sequence and its frames, a waypoint map, objects in properties, another version, bytes left over, a class the game doesn't have), objects in text (arrays with and without counts, keys more than once, spaces at values' ends, LF and CRLF, written back as they were, text that isn't an object) and `.RDS` scripts (comments, labels with spaces, paragraphs; lines ending at CR alone, a last line without one and a line of 1,023 bytes ending the file) |

Reading `DATA.dat` is the common ZIP reader's, tested in
`common.unit.archives`, with an end record signed as the game signs it.

### The basic engine test

`stawayteam.engine` (`tests/engines/stawayteam/engine.cpp`), without the
game's files: a small install of its own (the program, and a `DATA.dat`
signed as the game's with a `Rules.txt`, two pictures, a sequence, a
model, a font, a sound and a script, the menus' pictures and fonts, all
made in the test), found as an unknown release, started (its movies not
there, so the main menu, its picture and buttons placed and its song),
S showing the difficulty window and N (CANCEL) closing it, E showing the
settings, P unchecking their check box, F showing the difficulty window
over them and Esc closing it, S showing the sound's settings and Esc
closing them, K the keyboard's and Esc closing them, C closing the settings, C showing the
credits and Esc closing them, Esc asking to quit, N closing the dialog, Q (Quit's key) asking again
and Y quitting, a checksum of the screen at each; the data viewer run
on it: its pictures shown on each background, zoomed, by folder and without the
status line, then each page in turn (the sequence stepped, the model
turned, the font, the sound played, the objects), a checksum of each
screen; Verify Game Files on a copy of it: passing whole, naming a
movie that isn't Bink, and naming the program missing and `DATA.dat`
damaged; Continue Game's saves, Reluva's own newest first, one that
isn't a save or of no mission not listed, and the game refusing to start
with a save that isn't listed, by name or by a path out of its folder;
then the game with rules that
aren't an object, and with none, each saying what's wrong. Against its record
(`data/engine-record.txt`).

### The game-files test

With your own copy of the game, `RELUVA_STAWAYTEAM=<the game's folder>
ctest -L gamedata` (or the launcher's entry for it) runs
`tests/engines/stawayteam/gamedata.cmake`; without it its steps are
skipped. See docs/DEVELOPMENT.md, "Engine tests".

| Step | What it runs | What its record holds |
|---|---|---|
| `release` | `reluva-tool detect` | The release found |
| `netplay` | `reluva-tool stawayteam net-play`: two copies of the main menu in one process, each on a thread of its own with made-up input, over UDP on this machine, three times (about 150 seconds). Each time the host makes a game and the other joins it after REFRESH LIST; Mission 1 chosen and started; END BRIEFING in both; the other's Skip In-game Movie, eight times; both views on the first officer. The first time the other chooses the team and sends them off, then 15 seconds; the second the host's mission failed (a mission-failed action run), Enter on its End Game Menu's RESTART, then the other's escape menu's END GAME; the third the host's mission won (its Win Action run, then 22 seconds), Enter in both on the End Game Menu, Space through both debriefings, then the host's briefing EXIT, said yes to | That both reached the map, the camera's scripts were skipped, the host carried out the other's order (its first officer away from the spawn points), the officers stand in the same places in both copies (within a pixel), and each player's choice is their own (the other's the whole team, the host's its first officer); then that the host's restart began the mission again in both (its scripts playing again in the host's), and the host played on after the other left; then that both began Mission 2, and the other, its host gone, was at the main menu and told so |

The records are in `tests/engines/stawayteam/data/gamedata/en/`, made on
Linux with the US English retail release. The screens' places the check
clicks are the retail `Rules.txt`'s.

### Playing a mission by a script

`reluva-tool stawayteam mission-play <game folder> <script> <output
folder>` plays the game with no window or sound, by a script, to compare
a mission with a recording of the original
(`src/engines/stawayteam/tools/play.cpp`). The game's own saves go in
the output folder's `saves`, and their copies for the original program
in its `Save Game`, with its screenshots and nothing else.

The script has a command a line, `#` starting a comment. They run one
after another as fast as they can; only `wait` lets time pass, at the
game's own speed. The screen's places are the retail `Rules.txt`'s, 640
by 480; the map's are the map's own.

| Command | What it does |
|---|---|
| `mission <n>` | A new game starts at Mission n (the developer setting); read before the game starts, wherever it is |
| `no-pause` | The game doesn't pause as an officer's first hit, as the option says; read before the game starts |
| `wait <ms>` | Lets the game run that long |
| `key <name> [alt] [ctrl] [shift]` | A key pressed and let go, typing its character if it has one and neither Alt nor Ctrl is held: a letter, a digit, `space`, `return`, `escape`, `backspace` or `tab` |
| `click <x> <y>` | The left button clicked at a place on the screen |
| `type <text>` | Text typed |
| `log <ms>` or `log off` | Every that many milliseconds of waiting, a line: the mission's clock, the view, whether paused, the dialog line shown, and each officer's place, health and whether chosen; and each objective as its status changes |
| `follow on` or `off` | While waiting, the game kept from pausing and the view on the first officer, but while a camera script plays |
| `report` | The officers with their items, the objectives with their counts, and the enemies with their parts, states, health and places |
| `shot <name>` | The screen written to `<name>.png` in the output folder |
| `camera <x> <y>` | The view moved to a place on the map |
| `walk <x> <y> [officer]` | The team, or one officer by their place on the team from 0, sent running there |
| `act <x> <y>` | The Action Button let go there, for the team as chosen |
| `use <officer or all> <x> <y> <item>` | That officer chosen (or all, the first's item), their item chosen by its name, and the Action Button let go there |
| `attack [stun]` | The team chosen, set to stun if asked, shooting the live enemy nearest the first officer |
| `stun <part> <seconds>` | The enemy that is that part of the map stunned |
| `run <file> [officer]` | An action in the game's text, from a file beside the script, run on the map, the officer its instigator |
| `objective <status> <name>` | The objective set Complete, Failed, Incomplete or Disabled, by the game's own action |
| `relay <name>`, `activate <name>` | The game's relay or activate action on what's named |
| `win` | The mission's Win Action run |
| `freeze-enemies [name, name...]` | Every enemy held still, as the game's `CPauseActorAction` holds one, but those named |

The bridge opening of Mission 06, which has no team selection; a
mission with one has its screen's clicks after the briefing:

```text
mission 6
no-pause
wait 1500
key s alt        # NEW GAME
wait 1500
key return       # the difficulty window's OK
wait 4000
key e alt        # END BRIEFING
wait 4000
log 1000
follow on
wait 40000
shot bridge
report
```

### What the automated checks don't cover

That the real release is recognised: its signatures need the real
files, which the tests never hold. That the real `DATA.dat` is read
whole: `reluva-tool stawayteam data-extract` on it; and its objects and
scripts: `reluva-tool stawayteam data-check`, which should find 753
objects, all written back the same, 48 scripts with 1,378 entries, the
11 other text files, and no problems; its objects in binary:
`reluva-tool stawayteam object-check`, 3,738 models, 179 sequences, 19
fonts and 33 waypoint maps, none failed; and its pictures:
`reluva-tool stawayteam frame-check`, 671 frames read and one file not
a frame. How the pictures look: the data viewer, or `reluva-tool
stawayteam frame-png`.

Network games over a real network: two copies of Reluva, on two
machines of a local network or one, one making a game with CREATE GAME
and the other finding it in Choose Netgame and joining it, then talking
in the lobby and starting.

## A playthrough by hand

1. Add the install's folder in the launcher: it's found as "Star Trek:
   Away Team".
2. Start it: the four opening movies, each skipped by a key or a click,
   with their sound; then the main menu's screen: the starry background
   moving, the title, the Reflexive logo bottom left, the startup song,
   and the six buttons, each lit under the mouse and pressed while held
   down, a sound as one is clicked; Start New Game shows the difficulty
   window, the game's level checked, a click checking the other, the
   buttons brightening under the mouse, START GAME or CANCEL closing it;
   Settings shows the settings window, the sliders following the mouse,
   Brightness lightening the screen, the check box crossed and cleared,
   RESET DEFAULTS putting them back, the values the same when the game is
   run again; CONFIGURE SOUND shows the sound window, the music getting
   quieter and louder with its slider and silent muted, the master the
   same over both, the paired buttons taking turns; CONFIGURE KEYBOARD
   shows the keyboard screen, a tab for each category, a click on an
   action and a key binding it, another action with that key losing it
   and the list of changes saying so for 10 seconds, the mouse's labels
   swapping with Reverse Mouse Buttons, RESET asking and putting the
   defaults back, the bindings the same when the game is run again;
   Credits rolls the credits in a window
   the menu shows through, fading in at the bottom and out at the top,
   headings underlined red, roles green, starting again after the last,
   RESUME closing it; Quit (or Esc, or Q) asks, No closes the dialog, Yes
   goes back to the launcher. With "Developer: First Mission" at 2 (a
   build with developer keys), START GAME shows the briefing: the movie
   in its frame, the text typed out beside the portrait, Space showing it
   whole, END BRIEFING going on to the team selection, its BRIEFING back:
   Slovaak and Marcus Refelian on the shuttle, an officer clicked in the
   roster shown in full, ADD MEMBER and REMOVE MEMBER lit when they can
   be used, the required officer kept with a message, the tabs swapping
   the panels, the inventory's items by type with a name under the
   mouse and a description on a double click, a click on a required
   item choosing the next officer who has it, the band behind those
   the officer shown has pulsing dark red, the officers on the
   transporter drawn whole, body and head, and at a new game the items
   not found yet (the cloaking band, the remote mine) missing from the
   inventories, EXIT asking; START
   MISSION (or END BRIEFING at mission 1) showing the map in the view,
   the ground blended and the models in front of one another as they
   stand, scrolled by the arrows and the mouse at the view's edges, Esc
   asking before the main menu; the interface round it, the info bar
   rising under the mouse with the minimap and the view outlined on it;
   Mission 01's opening: the view panning over the crates with Data's
   lines in the dialog, then home, the team beaming in and Marcus
   Refelian's line; the team at their spawn points, the first chosen
   with a marker under them, a click elsewhere sending them walking round
   the walls, facing the way they go, R, C and W and the move button
   running, crouching and walking; the Klingons and Romulans facing their
   ways; after the opening, Data's lines teaching the team's moves, the
   guide arrows blinking where the tutorial points, triggers' lines as
   the team walks into them; a box dragged round the team choosing them
   all, sent together to the goto spots; the Romulans walking their
   rounds, and one turning on an officer who walks into its sight, not
   one behind a wall; the team chosen and an enemy clicked: them walking
   till they see it and shooting, its flashes, it falling, and an
   officer it shoots losing health on the team bar; S or the sound button
   showing the team's footsteps as rings, bigger running than crouching,
   and a listening guard coming to look; the objectives button or O
   listing the objectives, RESUME closing it; an officer lost and the
   mission failed with RESTART starting it again; Mission 01 won: the
   debriefing's panels fading in, the time taken, Marcus Refelian's log,
   CONTINUE going on to Mission 02; Mission 02's team walking through the
   door to the Security Deck, shown there, and back; an officer's slot
   chosen showing the map they're on; the mission's song playing on its
   maps, the next starting as one ends, and the map's own for missions
   without; the pause button and Enter stopping time, the indicator and
   its words; Backspace and CANCEL ORDERS stopping the chosen; V, a click
   on an enemy and Tab showing its sight; Esc and the options button
   opening the escape menu, CONFIGURE, RESTART MISSION and END GAME; the
   phaser's panel as the info bar rises, KILL clicked to STUN and the
   phaser stunning; a proximity mine put down and going off as an enemy
   comes near; a remote mine's DETONATE; the tricorder on an enemy and
   a crate, and on a Romulan with a scan of its own; the pointer at the
   edges and over the map with each item; the inventory's places, `]`
   and `[` and its buttons, the item's name under it; M holding the info
   bar up, the minimap's dots and squares; the keypad's +, - and * zooming
   while held, and easing back near the map's size; the scrolling
   speeding up and coasting to a stop;
   Ivan Verov's band switched on from its panel, fading and draining, the
   enemies not seeing it; the holographic projection drawing an enemy's
   fire; Brexen Ijoula's stasis field holding an enemy and
   picked up again; a grenade's arc and bounces; an EM pulse grenade near
   electronics; Mission 01's prisoners not shooting; an enemy that's lost
   the team going to look where it saw them; Pause/Break on a map with an
   arrow key and keypad + held: the title saying it's paused, the sound
   and the mission's clock stopped, and on Pause/Break again the view
   coasting to a stop with neither held; the same losing the focus; and
   neither pausing in a network game; the frame cap at 30 and at 60, the
   scrolling, walking and a guard's shots at the same pace; a Klingon's body found by
   another, raising the alarm; an enemy beamed out by its alarm; the
   doors of Mission 02's ship opening for the team and the crew and
   closing after them; the team walking round one another and the
   enemies; Mission 01's first scientist rescued (Computer Systems on the
   panel, the force field down, the scientist reached and beamed out, the
   count); Data joining the team in Mission 05; Worf's death failing
   Mission 08; the phasers' orange and yellow beams and the disruptors'
   green ones as they shoot, from the gun to the one shot, and the
   footsteps silent as in the original; SAVE GAME in the escape menu, a
   name typed and saved, and LOAD GAME (escape menu, main menu, End Game
   Menu) beginning that mission again from its briefing; DELETE GAME
   asking first; a mission completed and the next briefing describing an
   item the score's found (Remote Mines, at 250); Mission 03's pond
   rippling, and the ground's blending ragged against the original's;
   Mission 05's buildings with their roofs' trim and windows up on them;
   enemies called by one
   that's seen the team, running after it out of sight, and retreating to
   their alarms when hurt (Mission 08); a grenade chosen on the bar or
   by G and thrown, the blast stunning those near, a hypospray chosen by
   H and used on a hurt officer; Mission 01 won and
   CONTINUE going to Mission 02's briefing. With "Opening Movies" off, the main menu's screen at once.
   With `DATA.dat` missing or damaged, it says so instead.
3. `reluva-viewer` with the game: the pictures, their colours and
   blended edges right on each background; sequences playing; a
   character's model (`Characters/Klingon.mdl16`) turning through its
   directions in each animation; the fonts' characters; sounds playing;
   an object of each kind of file.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| November 2026 | US English retail | Linux | Detection of the install (`reluva-tool detect`); the import's plan (`reluva-tool import`) from the install, and from a CD's layout made of its files; all 6,949 files of `DATA.dat` read, their CRC-32s matching; `data-check`: all 753 objects and 48 scripts read; `frame-check`: all 671 frames read; `object-check`: all 3,969 objects in binary read; the viewer's pages on the real data, by their screens (the Klingon turning through `Idle`'s 12 directions); the opening movies and the main menu's screen, by their screens (sound not heard: no output here) |
