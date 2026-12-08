# Notes from a walkthrough's recording

A working note: what a recording of the original playing shows, as it
was measured. The pages in `systems/` take from it what they rely on.

The recording is a full walkthrough of the game posted on YouTube (video
`VWmy7RBnV2Y`), split by its chapters, one a mission; Missions 01 to 09
were looked at first, Missions 10 to 18 after. It's 1280x720 at 59.94
frames a second: the game's 640x480 stretched, so a game pixel is 2
across and 1.5 down. Most of what
changes changes every second frame, the game drawing about 30 a second.
Times below are seconds into a mission's chapter; places are in the
game's pixels.

Marks: *seen* is measured off the frames; *uncertain* where the
measurement could be off, and why.

## The clock

- A time, `00:03:14`, at the bottom right of the view, in `Trek Title
  Blue`: its figures from about (543, 403) to (625, 413). It stops while
  the game's paused, and turns red (Mission 01 at 659.7–702.0 holding
  `00:09:38`; Mission 07 376.5–392.9 holding `00:05:17`). Its last value is
  the debriefing's TIME TAKEN (Missions 04, 05, 06: `00:21:18`,
  `00:18:57`, `00:06:58`). It goes on during dialog and the opening's
  camera script. *seen*

## Pause Time

- With time stopped, a red strip across the bottom of the view from
  about (119, 399) to (630, 415), "Pause Time Activated" in red in it
  from about (135, 400), and the clock red at its right. Strip, words and
  clock go brighter and darker together, about once a second. Nothing is
  drawn at the view's top left. *seen*
- The first time an officer's hit (Mission 01 at 659.65, Sirta, who's in
  view) time stops in the next frame, and Data's line "One of your team
  members has been attacked. You are now in Pause Time…" comes at once.
  *seen*

- With the End Game Menu, "Pause Time Activated" and the red clock come
  in the frame the menu does, the clock held till CONTINUE (Mission 04
  at 1490.5, `00:21:18`; Mission 11 at 779.43, `00:10:54`; Mission 17 at
  1090.5–1093.2, `00:13:55`); the info bar and the item places are empty
  meanwhile. *seen*; traced after: every window over the map holds the
  game (`0x5b9de1`;
  [systems/objectives.md](../systems/objectives.md#the-end-game-menu)).

## The team bar

- Every head but the chosen officers' is darker and grey (brightness about
  60 against 99, colour spread about 25 against 60); the slot, name and
  health bar are as they were. With several chosen, all of theirs are in
  colour. *seen*; traced after: no colour at half brightness, fading a
  quarter second (`0x4db690`; [systems/maps.md](../systems/maps.md#the-interface)).
- The health bar's red is cut from the top, in whole rows at once, with
  no easing, hurt or healed; its colour doesn't change. *seen*
- Hit, an officer's head blinks with a see-through red square, on about
  0.26 s and off about 0.26 s, from the hit till about 1.9 s after the
  last (Mission 07, T'Andorla, 296.3–305.0; Mission 05, Yraxys,
  446.6–450.6). *seen*; traced after: a quarter second each way, for 2
  seconds from the last hit (`0x481760`;
  [systems/maps.md](../systems/maps.md#the-interface)).
- With the pointer over an officer on the map, their head goes blue over
  about 0.2 s and back over about 0.5 s, and their name is shown by the
  pointer (Mission 05 at 867.0–868.4). *seen*; the program fades it 4 a
  second both ways (`0x481760`), so the slower fade out seen isn't
  explained.
- An officer down or stunned: not seen.

## The inventory

- A yellow triangle at the top right of some of the bar's places: the
  `More Indicator` picture's (its triangle at 23–30 across, 2–6 down in
  its 32x32), at the same place in the icon. Never on the pop-up's
  icons. The Phaser, Phase Neural Disrupter, Phaser and Sniper Rifles,
  Concussion and EM Pulse Grenades, Proximity Mine, Hypospray, Vial of
  Borg Serum, Cloaking Band, Computer Systems and Antimatter Charges have
  it each time they're seen; the Tricorder, Holographic Projector,
  Extractor and Terminal Repair never. Whether a type has more items, or
  the officer, doesn't decide it: a lone Phaser has it, a lone Tricorder
  not. *seen*; the program draws it on every bar place under the icon,
  so it shows where the icon's corner is clear (traced after, `0x422e69`;
  [systems/maps.md](../systems/maps.md#the-interface)).
- The count at a place's bottom left, about 2 in and 3–4 up, in blue;
  none for an item that isn't counted. *seen*
- The pop-up shows and goes in one frame; the bar's item repeated at the
  bottom of its column, the others above on black squares. *seen*

## The info bar

- The phaser's power bar is cut to its charge, a shot taking about a
  fifth, refilling about 2.5% a second; its ticks a fifth apart, the
  rifle's about a third. *seen*
- Set to STUN, the phaser's "Damage:" reads "---" (Mission 04 at
  209.25–209.37). *seen*
- The STUN button is blue with blue words, KILL red with red. *seen*
- The cloaking band's panel: its charge as two figures and `%` ("08%"),
  ACTIVATE or DEACTIVATE; it drained about 4.5% a second, stopped at
  00% and turned off. *seen*
- A generic panel's text is typed out, a line at a time (Mission 08 at
  244.7–245.1, the Vial of Borg Serum). *seen*

## Elsewhere

- A dialog line stays about 0.45–0.5 s after its voice-over ends (four
  lines in Mission 01). *uncertain*: the recording's sound may not be
  in step with its picture. The program's quarter of a second
  (`0x5c9eb9`) and the voice files' own silent ends, 0.05 to 0.15
  seconds in Mission 01's, account for most of it.
- A dialog line is typed out, about 80 characters a second, its 270
  in about 3.4 s (Mission 17 at 1051.8–1055.2). *seen*; traced after:
  90 a second (`0x568d68`;
  [systems/maps.md](../systems/maps.md#noise), the info dialog).
- Sight cones are filled with see-through blue, with no outline; noise
  arcs are thin blue arcs, two to a side. *seen*
- An enemy's beam starts at its gun; the phaser's is orange, a Romulan's
  blue. *seen*
- The debriefing's panels fade in see-through, the stars showing through,
  0.5 s apart and about 0.72 s each; the words come as the third's done.
  Coming in, the title's pixels in Mission 04 (1493.15–1493.65) only
  ever get brighter than the stars under them, never darker. *seen*
- The briefing's text types at about 26 characters a second. *seen*
- A group relocation (Mission 18 at 1291.6) changes map in one frame;
  the five officers chosen before are chosen after, their heads in
  colour and their rings under them, the view on them. *seen*; traced
  after (`0x5cad71`;
  [systems/maps.md](../systems/maps.md#in-reluva)).
- Beaming in (Mission 14 at 150.9, Mission 17 at 108.5): the sparkle
  over each officer for about 0.8 s, the officers fading in under it
  and solid about 1.4 s after it starts, all of them together. Beaming
  out (Mission 11 at 775.3), each figure first goes nearly black for
  0.13–0.2 s, then the sparkle, the figure gone by about 1.07 s.
  *seen*; *uncertain*: the sparkle's faint start is hard to place, so
  the lengths may be short of the warp's 1.75 s.
- A screenplay's lines (Mission 08): Yraxys's "Ah, the Klingon home
  world..." about 2.75 s after the sparkle of beaming in (126.5 to
  129.25): the map starts its 3 s delay with the beaming in;
  time paused through it, only the one whose required actors were on
  the team playing. Worf's two lines from about 1.9 s after the serum's
  used (1049 to 1050.9), paused, and Worf on the bar, fifth, as they
  end (1073). *seen*
- Mission 10's opening (68.5 to 113): Data's two lines over the Space
  Station, the Planet Surface with Marcus and the fourth officer
  beaming in at 90, Marcus's two lines, the station's storage room
  with the second and third officers and Aloram's "pinned down" line
  (108 to 112), then the planet and play, nothing paused. Data's lines
  aren't heard again, there or when the view moves to the station with
  "The time is now" at 216.5, after the Warden's 22 s line at the
  temple; the station's own copy of the opening never plays
  ([systems/maps.md](../systems/maps.md#in-reluva)). *seen*
- Mission 10's holodeck: the core's Computer Systems used at 704
  (10:29), the view on the holodeck's orange grid, drawn over the black
  above the station, at 706 (10:32), and Marcus's "It was all a hoax!"
  at 708.5 (10:35). *seen*
- Mission 11's opening (116.3 to 168.2): Data's four lines, not paused,
  the team beaming in at 156.5 (00:40), then Ivan's and Quint's banter
  about the tunics, paused (159.7 to 168.2). The blue isolinear chip on
  the end table is picked up at 294.6 (02:49), by its model's own
  process ([systems/maps.md](../systems/maps.md)). *seen*
- Mission 11's gate: the gatekeeper's "Entry is forbidden" at 465,
  "You may pass" at 472.5 once the chip's carrier walks up to him, and
  the bio-filter's "Strange" line at 483.6 after the team crosses the
  scanner; none paused ([systems/maps.md](../systems/maps.md)). *seen*
- Mission 11's end: Computer Systems used on the panel at the spire's
  foot at 768.75, the team beaming out at 775.75 and the objectives
  panel at 779.4, all five ticked. Reluva the same: "Database" done 2 s
  after the officer reaches the panel, by its own delay, then the Win
  Action's beam-out and panel. *seen*
- Mission 12's team selection: Thatcher, Brexen Ijoula, Wes Pulaski and
  T'Andorla, all four required items OK, the Antimatter Charge
  T'Andorla's ([systems/team-selection.md](../systems/team-selection.md)).
  Its opening (143 to 168): Data's "start info" over a tour of the
  planter, the wall and tower, the pyramid and the bridge, not paused,
  the team beaming into the garden at 00:00:22. *seen*
- Mission 12's end: T'Andorla sets the last charge at a tower (the
  count 4 of 4); the view pans to it from 3463.5 to 3466.5, the Borg's
  "not infected" line comes at 3470.75 with the drones beaming in about
  a second later, and the objectives panel at 3478, all ticked. That's
  the borg relay's steps to the second: 3 s of pan, 2.7, the line's
  1.5 s delay, then 0.7, 7 and 1.5 to "end game". Reluva the same, but
  for one line: the first step's "12 Mission over" ("Ok, that is the
  last of the antimatter charges") isn't shown in the footage, nor
  anywhere from 3400 on. Every way the original's dialog action goes
  shows it (`0x4df8e0`), so why it's missing is open; Reluva shows it.
  The run ran through the objective's Success Action, which the
  original runs with no instigator (`0x50a235`). *seen*
- Mission 13's start (0 to 30): "Doctor Thatcher?" at 0, "Data? What
  happened?" at 2, Data's long line from 4, the view out to the other
  cells from 8 and back by 18, the line done at about 30: the map's
  camera script to the second, and Reluva the same. Thatcher's alone on
  the bar, her head grey from the first frame, as Mission 12 left it,
  and her field's icon, a "+", over its corner, as on every slot in
  Mission 12; Reluva drew neither. The vision button's lit at Mission
  12's start and end and at 13's, not at 01's or 02's; the sound button's
  lit at 13's start though not at 12's end, so whether they're kept from
  mission to mission is open. *seen*
- Mission 13's force field (30 to 70): the Borg by it, out on its patrol
  at 33, is back in its alcove at 48 and 56, Thatcher standing at the
  field's end in its sight and left be, and steps out again at about
  62. Reluva's Borg got stuck on the panel beside its alcove, patrolled
  on and shot her at 47; and recharging, it saw the team. Now it's home
  at 50 and out at 60, and leaves her be while it recharges. *seen*
- Mission 13's first hypospray (84 to 112): Thatcher leaves her cell at
  about 84, walks past the Borg's beat with her footsteps' rings showing,
  and revives Wes, lying by the green pillar ("science 1", 1814,251), at
  111, his "Where am I?" from that spawn point's Done action. Reluva's
  Borg saw farther up and down the view than its cone's drawn; now it
  sees on the ground as the cone shows. Replayed, Reluva's Borg on its
  beat still hears her steps by her cell and shoots her, so how the
  player got by isn't settled. *seen*
- Mission 13's revives and end: Wes's "Where am I?" (111) and Thatcher's
  answer (113 to about 122), Wes on the bar at once, as in Reluva; the
  Tyraxys banter that follows in Reluva needs Tyraxys on the team, and
  the footage's science officer is Wes, so it's rightly not there.
  Brexen joins at 158 with no line, her spawn point's Done action having
  none. The only dialog boxes are the opening's and Wes's. The third
  node done at about 30:33, the objectives panel 3 seconds later ("Mission
  completed. All primary objectives have been met.", the game paused),
  the three rescues ticked; in Reluva, run with the nodes counted, the
  same 3 seconds and panel, the rescues not done there failed with the
  hidden Protects, as the win check fails what's still to do. *seen*
- Mission 14's opening and end: the second line at 16.4 seconds and the
  third at 26.4 in Reluva, 15.5 to 16.5 and 25.5 to 26.5 in the footage;
  the banter at 45.7, the footage's at 46.5. Of the map's win: the Main
  Remote Panel's "false information" line 2 seconds after it (2803.0 in
  the footage), the team beamed out 3 seconds after that (2806.5) and the
  objectives panel ("Explosives have been set, the disinformation has
  been planted and the fake distress message is in place. Mission
  completed.") 2 more after (2808.5, paused); Reluva's are 5 and 7
  seconds after the win. *seen*
- Mission 14's communications array: hacked with Computer Systems, its
  lights green a second after the officer gets there, the dish open at 3
  and "The fake signal has been implanted successfully." at 5 (the line
  at 17:20 on the footage's clock), as in Reluva. The array's courtyard
  shows no carpets in the footage; Reluva had drawn two, the mine
  scanners, over the paving that hides them
  ([maps.md](../systems/maps.md#the-drawing-order)). *seen*
- Mission 14's antimatter charges: each pod's `Item use` walks the
  officer to its "antimatter placement" polygon, beside the pod (Vin
  Asunder by pod 2 at 3:31 on the footage's clock), and the charge is
  put down there. Reluva had walked him to the map's corner, the
  polygon having no place of its own
  ([maps.md](../systems/maps.md)). *seen*
- Mission 14's pod scans: the medical tricorder on a pod's base,
  "Scanning initiated..." (the Doctor's first line, Scan Pods 1) at 3:51
  on the footage's clock, after Thatcher was walked over; the objectives
  panel at the end has all four pods scanned. Each pod's relay steps the
  master series once, then says "This pod has been scanned and has no
  new information." on any scan after, as Reluva does. *seen*
- Mission 14's "new cloaking mines": Data's line comes on the fourth
  Romulan getting up from a stun or retreating, 4 seconds after, and the
  hidden mines and their scanners 10 seconds after that; in the footage
  it never comes, the dialogs being only the opening's, the array's and
  the end's. In Reluva a Romulan getting up sets the series' first step
  going (a hidden Romulan let loose, the series shut for 20 seconds).
  *seen*
- Mission 15's opening: no one's attacked after the beam-in. The "dying
  borg" is seen as the view rests on its corridor, struggling along it:
  near its path's corner at 376,482 at about 16 seconds on the clock,
  struck by the trap there at about 17 (falling at 149.5 in the video),
  and its body beaming out in green at about 22 as the team beams in
  (2:26 to 2:34 in the video). *seen*. In Reluva it gets there and dies
  at about 10 seconds, while the view is elsewhere, so it's never seen.
  The cause of the 7 seconds is open. What's been checked:
  - The plain Borg (part 431, near the view) walks about 20.6 px/s
    against Reluva's 19.8 and turns within half a second of Reluva's,
    so the clock and the walk's pace agree.
  - The Infected Borgs walk in lurches: dying borg2 is nearly still about
    0.7 s, then moves about 19 px, once each 0.95 s (136.8–140.7 in the
    video, the view still): one cycle of the Infected model's walk (11
    frames at 12 a second), as Reluva walks it. It runs about 1.2 s
    behind Reluva's at 5 seconds and 1.8 s at 8.5, within what can be
    measured.
  - The executable moves walkers as Reluva does: by their walk frames
    (`0x449f80`–`0x44a060`, `0x5511d0`, `0x5512e0`), at the sequence's
    rate times the move's play ratio (`0x449c07`, `0x4496c2`); the
    patrol picks its nearest corner and steps along the path as Reluva
    does (`0x53c9e0`, `0x532e20`); the traps have no outline, so block
    nothing.
  - Its 60 hit points are the Infected model's whole; the opening's
    camera script brings the beam-in at 23.25 seconds in both; the Borg
    at 463,561 (part 316) stands off its way; Reluva's path finding
    finds short ways for both its legs.
  - Reluva's Borg in the alcove beside that corridor walks out at 15
    seconds; the original's is still in it at 20. It starts in
    `Recharge` (Time To Recharge 15), and the executable's recharge
    counts down as Reluva's does (`0x427e10`, `0x427e70`).
  - The game's step (`0x4d5410`, at most 1/6 second a frame in steps of
    1/30) is Reluva's; the update monitor list (`0x720778`, added to at
    `0x4edf20`, `0x4edfa0`) holds parts whose ground is to be drawn
    again, not parts to update; the opening's script doesn't pause the
    actors (Pause Actors 0).
  Left: something that starts or updates characters late, perhaps those
  far from the view, as this one and the alcove Borg are (dying borg2
  and part 431 are near it), or the recording's machine losing time to
  the 1/6-second cap on slow frames while the view was elsewhere.
- Mission 15's Deck 09: as the team comes out of Engineering's lift the
  view pans to the Borg's movie, a Borg beams in and says "You are not
  part of the collective" (1227.5 in the video). *seen*. Engineering's
  lift gives Deck 09's borg starter its Borg AI by a `COtherMapAction`,
  and the AI's first patrol step, a `CGoToAI`, plays the movie by its
  Starting Action. Reluva hadn't Deck 09 loaded yet, nor ran a
  `CGoToAI`'s Starting Action, so the line never came; with the maps
  loaded ahead as the original does, it comes about 4 seconds after
  the team's there, as the script's pan and delays take.
- Mission 15's lift from the Start deck: Engineering shows at 1028.5,
  then about a second later "Pause Time Activated" and Vin's "do you
  think the Borg would assimilate a tribble?", Sheila answering, the
  clock held at `00:14:57`. *seen*. The banter is started on the Start
  deck by the lift's own action, so in Reluva, which played it on that
  map, it was never seen; it now plays on Engineering, about 1.3
  seconds after the lift, time stopped.
- Mission 15's checkups on Deck 09: Sheila's tricorder on a downed
  officer gives "The officer's vitals are not showing any signs of the
  nanites…" as she gets there (1478, 1630, 1670 in the video). *seen*.
  Reluva says it there too, the Starfleet Officers count going up 2
  seconds after, as the map's actions have it.
- Mission 15's Bridge: Wes's Computer Systems on the science terminal
  brings "The containment field in engineering has been taken down…"
  (1772.5 in the video) and 13 seconds later "It seems we have
  triggered a Borg security system…", up 28 seconds (to 1813.5).
  *seen*. They're the Bridge's camera script: a 6-second wait, a
  6-second pan and a 1-second delay between. Reluva matches, both lines
  in the user's own recording: 12.5 and 27.5 seconds up, 13 apart.
- Mission 15's end: Data's "We have isolated your positions. I will now
  beam you aboard." (2288.75 in the video, about 4 seconds), then the
  objectives' "Mission complete" with Pause Time Activated 5.5 seconds
  after the line (2294.5), and MISSION SUCCESSFUL. *seen*. Engineering's
  `done relay` says the line, completes Get to Warp Core 1.5 seconds
  after and beams the team out at 4.5. Reluva's the same: the line up
  3.9 seconds, the beam-out at 4.5 and the objectives 5.5 seconds after
  the line.
- Mission 16's team screen: the required Antimatter Charges reads "OK"
  in the plain font once someone on the team has them, "NEEDED" in red
  before; the pulsing band behind the shown officer's items is blue for
  an item the team has, red for one it hasn't; the recommended list
  sits at the panel's foot (as in Missions 12, 14 and 15). *seen*.
  Reluva showed only "NEEDED", always a red band, and the recommended
  list straight under the required; now as the footage, traced after
  ([systems/team-selection.md](../systems/team-selection.md)).
- Mission 16's opening: after the beam-in (109.5 in the video) Ivan's
  "The Borg beamed Brexen away" (116.5), Brexen's "Get off of me"
  (124.25), Ivan's "disposed of these Borg permanently" (129.5), the
  Borg's "Collective would agree" (133.25–153.25) and "Many areas…"
  (154.25–170.75), then Ivan's "Cube destroyed?" (177.25), answered by
  Sinjin (183–188). *seen*. Reluva's lines come within about half a
  second of these, counted from the first; the answer is by the first
  of the banter's speakers on the team, Yulana on the team Reluva was
  run with.
- Mission 16's floor banter: Ivan's "Be careful everyone…" (212.5) is
  the "floor trigger banter science" polygon's, so it comes where the
  player walks. *seen*.
- Mission 16's end: Brexen's speech (2661–2681.75 in the video) with
  "Pause Time Activated" and the clock held at 00:42:00 throughout, then
  the Captain's line (2683.5). *seen*. The rescue's camera script waits
  20 seconds with its manager's Pause Game; the win's line comes 3
  seconds after the win. Reluva held only the characters, so the clock
  ran on and the Captain's line came 1.5 seconds into the speech,
  cutting it off. Pause Game holds the game's time as the pause button
  does (`0x47822b`, `0x4780e9`); Reluva now holds the clock 20.5
  seconds through the speech and the Captain's line comes 22 seconds
  after it starts, against the footage's 22.5
  ([systems/maps.md](../systems/maps.md)).
- Mission 17's team screen: "OK" beside Computer Systems and Security
  Doors and Systems, the recommended list at the panel's foot. *seen*.
  Reluva's the same.
- Mission 17's pods: Data's "I have received your first scan of the
  pods…" (586–595.5 in the video) and "We have analyzed the readings of
  the pods…" (1033–1042.5), the second scan completing the secondary
  objective. *seen*. Both are the pod relay's series, each a second
  after its scan.
- Mission 17's ending: Ivan uses the Main Computer (about 1045), two
  Vulcans beam in (from about 1048), and their leader walks up and says
  "Finally, we have you…" (1052–1071); then Ivan's "We will see who has
  who. Now Commander Data!" (1071.5), the Vulcan's "An interesting but
  ultimately illogical tactic…" (1076), Ivan's "Things aren't always as
  they seem…" (about 1083.5), everyone beamed out (1088.5–1090) and
  MISSION SUCCESSFUL (1091). *seen*. The leader walks by a `CGoToAI` of
  his own, with no `CBorgAI`, which Reluva never ran: he stood where he
  beamed in and his first line never came. Now he walks, and the lines
  come as the footage's: the first 6.5 seconds after Retrieve Data, the
  rest 19.5, 24.5 and 32 seconds after it, the beam-out 5 after the last
  ([systems/maps.md](../systems/maps.md#the-enemies)).
- Mission 18's opening: Data's three lines at 74.5, 82 and 94 in the
  video, 8 and 19.5 seconds apart as the camera script's pans and waits
  have them; the banter's first line at 111.5, the script's 37.5 seconds
  in; the Master's "Attention Warden brothers…" at 136, after the
  banter's lines, not at the script's 45 seconds. *seen*. Reluva's lines
  came 11.8 and 34.8 seconds apart by its clock, which the temple's map,
  loaded with the wardens', counted a second time; counted on the map
  shown only, they come at 8.2 and 19.8, the banter at 37.8
  ([systems/maps.md](../systems/maps.md#in-reluva)).
- Mission 18's ending: the computer in the temple used, the view on it,
  the domes' lights coming on, then a pan to the Master's chamber and
  his "What's happened? I feel emotions again!…" (1781.5); the
  Acolyte's line 46.3 seconds after it, Slovaak's answer 21.2 after
  that, the Acolyte's last 4.5 after, "Away team to Incursion…" 13.5
  after, and MISSION SUCCESSFUL (Time Taken 00:26:50). *seen*. Reluva's
  are 46.5, 21.0, 5.1 and 13.0 seconds apart, as the script's waits.
  The script's first step copies a burst of particles over nine Vulcans
  by a `CCloneAction`, and the wardens' map's skill checkers run on the
  team by `CExecuteActionOnTeamAction` and `COrAction`: none of these
  were run before ([systems/maps.md](../systems/maps.md#the-enemies)).
- Mission 01's opening: the briefing's five lines at 75.5, 85.5, 99, 108 and
  117.5 in the video. *seen*. Reluva's come 10.2, 23.8, 32.3 and 41.8
  seconds after the first, as the camera script's waits.
- Mission 01's Sirta "Sweet dreams, Romulan weasel." (472) as the
  stunned Romulan falls. *seen*. It's a `CCloneAction` copying a
  trigger onto him, which Reluva didn't run before Mission 18's work.
- Mission 01's scientists: the first's line at 1010, a team member's
  answer 20 seconds after, Refelian's "Good work…" 27.5 after, Sirta's
  "And more Romulans…" and Refelian's "Let's keep moving." in the
  same span;
  the second's line at 1478, "Energize!" 16.5 after, Data's "Captain,
  long range sensors…" 21.5 after. *seen*. Reluva's come 20.2, 27.5,
  31.6, 34.5, then 16.3 and 21.3 seconds after, as the camera scripts'
  waits. Data's line is the Win Action's, so it waits for the band's
  objective as well as the scientists'. The warriors' lines ("Well
  fought!" at 1244.5, "I will toast your honor…" at 1337.5) were not
  played to in Reluva. *not compared*
- Mission 04's opening: Refelian's intro at 131, the camera's pans
  starting 3.5, 9, 16.5 and 24.5 seconds after it as its script's waits
  and pans have them, the team beamed in at about 162 and the banter's
  "These guards that oppose us are innocents…" 8 seconds after (170).
  *seen*. Reluva's are the same within a quarter second; its clock
  stops while the banter's line shows, as the screenplay holds the game.
- Mission 04's ending: Quay stunned (about 1482), Refelian's
  "Engineering, commence the transportation…" a quarter second after,
  "Good work…" 6 seconds after, the team beamed out a second later and
  MISSION SUCCESSFUL with all five objectives ticked, "Avoid Starfleet
  surveillance detection" among them. *seen*. Reluva's lines come
  0.25 and 6 seconds after, but it left the detection objective failed:
  the Win Action's check on another map counted as failing. It passes
  now, as the original's does while that map's open
  ([systems/maps.md](../systems/maps.md#in-reluva)).
- Mission 05's opening: the first line at 153, then the team beamed in
  at 156, the rest of the camera script skipped by the player. *seen*
- Mission 05's War Room: Data's "What is transpiring here?" (271), the
  officer's "The birth of a New Galactic Order…" 2 seconds after; once
  Data's reached, Data's "Your assistance is appreciated…" (293.5), the
  officer's "Commander, we need to escort you out of here." 14 seconds
  after, "Of course. Please proceed." 3 after that, and "First, this
  camera must be taken offline…" 20.5 seconds after the first (314).
  *seen*. Each step's action comes as its pan ends, then its wait, and
  the relay's line a second after the script's last step: 2, 14, 17 and
  20 seconds after, as Reluva runs them.
- Mission 05's ending: the shield console done, "Shields are down."
  (1312.5), Data's "Incursion, base shields are down. Beam us up." 2.5
  seconds after, the team beamed out at 1318 and the objectives at
  1321. *seen*. By the console's Done Action and the Win Action, 1.5,
  4, 7 and 10 seconds after the console; Reluva's line, line and end
  come 1.5, 4 and 10 seconds after it.
- Mission 06's Bridge: "What happened?" at 43.5, "Mutiny!" 2 seconds
  after, then the Bridge crew's lines 8.75, 12.75, 19 and 28.25 seconds
  after "Mutiny!" (54.25 to 73.75). *seen*. Reluva's Bridge camera
  script gives 8.8, 12.8, 18.8 and 28.2, with "What happened?" 1.5
  seconds before.
- Mission 06's notice that a team member's been attacked doesn't show:
  it shows once per player, and the recording's player had it in
  Mission 01. Reluva shows it on fresh options, as the original would.
- Mission 06's rescues and the Brexen guards (120.5, 164, 246, 269.5,
  367, 385.5) come when the player gets there. *not compared*
- Mission 06's ending: the warp core console's "back online" line at
  432.5 and its second line at 443.75, about 11 seconds apart, then the
  objectives about 12 seconds after (455.6–455.8). *seen*. Reluva's
  console gives them 12 seconds apart (the camera's pan), and the
  objectives 11 seconds after (the Win Action's 10 and 1 second delays).
- The remote mine's panel: "Remote Mine", "Number of Mines: N" counting
  those put down (0 while she carries them, back to 0 as they go off),
  and a red DETONATE (Mission 17 at 713–881). *seen*
- The cloaking band on: no mark on the team bar or the item's place;
  the panel's dot green above the percentage while it's off, red below
  it while on; the wearer all but unseen, their ring shown (Mission 18
  at 1760–1780). *seen*
- The Psychic Rack: as an enemy's taken, Slovaak's head goes grey in
  about 0.23 s and no one's chosen; the enemy's item is "Mind Meld,
  Advanced", its panel the charge and BREAK CONTROL (Mission 18 at
  383.3–386). *seen*
- Leaving the debriefing, its panels fade out in the opposite order to
  coming in, the text's first, each about 0.45–0.5 s (Mission 18 at
  1973.15–1974.65). *seen*
- Rescued hostages join the team bar at its bottom, one slot each
  (Mission 13 at 110, 159 and 818). *seen*
- Beaming in (Mission 10 at 90.2, Mission 16 at 109.5): the map shown
  empty a few frames, the sparkle about 0.85 s, the officers
  see-through and green-tinted under it and whole about 1.7 s after it
  starts. Beaming out (Mission 10 at 1443.8): all three black for about
  0.05 s, then the sparkle, gone by about 1.5 s. *seen*; traced after:
  the warp's first quarter is all noise, and `Transporter Effect`'s
  last frames are black, its middle ones teal
  ([systems/items.md](../systems/items.md)).
- Mission 16 shows a LOADING screen before its map, about 0.23 s: the
  logo, a yellow planet, LOADING by a blue oval. *seen*; *uncertain*:
  the recording may be cut there. Traced after: the world shows it as
  it loads ([systems/menus.md](../systems/menus.md#the-loading-screen)).
- With the hypospray chosen, the pointer over another officer's slot on
  the team bar is the hypospray's cursor; a click there heals him, at
  once, with no walk, the two already together (Mission 15 at
  1324.3–1325.1). *seen*; traced after: the pointer over a slot is over
  its officer, and the Action Button there acts on them (`0x5bf4da`,
  `0x5c6640`; [systems/maps.md](../systems/maps.md#the-team-on-the-map)).
- A click on the slot of an officer on another map shows that map,
  them in the middle of the view, about 0.27 s after it (Mission 10 at
  174.1–174.4). *seen*; traced after: it's chosen, and the view set to
  their map at their place (`0x5c6410`, `0x5bdfa0`;
  [systems/maps.md](../systems/maps.md#the-team-on-the-map)).
- The remote mine's DETONATE under the pointer is solid bright red with
  no words, `Detonate Press`'s look (Mission 15 at 1310–1319). *seen*;
  traced after: a toolkit button, pressed while the mouse is held on it
  and going off as it's let go there
  ([systems/items.md](../systems/items.md#gadgets)).
- The audio decoy's panel: a green trace in a framed box, now a smooth
  wave, now noise, changing every few frames (Mission 15 at 600).
  *seen*; traced after: a
  wave over its noise, the noise as a decoy's put down
  ([systems/items.md](../systems/items.md#gadgets)).
- Weapon Enhancement never used in Missions 10 to 18, so no
  enhancement's mark seen. *not seen*
