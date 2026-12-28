# Star Trek: New Worlds: crew, officers, research and training

> **Status:** done · **Code:** `src/engines/newworlds/game/economy.cpp`, `src/engines/newworlds/game/field_work.cpp`, `src/engines/newworlds/game/research.cpp` · **Checked against:** the exe's code, and recordings of play · **Confidence:** from the code unless marked

## Overview

A side has a roster of people, some of them named officers with a
speciality and a skill. Buildings need crew and an officer to work well;
officers ride in vehicles to make scans strong; research and training run
on the side's points. The Operations panel's Staff and Research tabs show
them ([interface.md](interface.md#the-in-game-interface)).

## How it works

### Crew and efficiency

- **People:** the side's roster of 150, of whom the officers are some;
  those not yet on the planet are in orbit. The roster in orbit comes down
  all at once into the first colony hub as it's made (the barracks task,
  0x5e9900; no timer, no transporter pad), and crew move only between
  buildings after. Crew asked for from a hub are in their building at
  once; a crew party walks 19 units a tick, 380 a second (its own mover,
  0x5f81aa). Crew a building lets go go by the colony's transports
  (0x5e83c0, [bees.md](bees.md#transports)); with no hub to take them to,
  they wait in it, off its crew, and die with it.
- **Efficiency:** each building type's efficiency has an officer term (the
  speciality it wants; 0 none, the term then whole) and a crew term, which
  generators, hubs, pads, housing, farms and defences go without. A mine
  doesn't work without its crew. Life support uses a person a tick, at a
  rate of exchange with power; a farm makes it.
- **Officers:** each mission lists the side's officers (its officer
  records, 0x20 bytes each, built by 0x57cbe6;
  [exe-tables.md](../formats/exe-tables.md#levels)), each with a face, an
  index into the race's list of 40 portraits. The officers still in a
  building or vehicle that's destroyed die with it.

- **Crew let go** (a building's crew-balance tick, 0x5e83c0): more wanted than present, it asks the hub for a crew party (type 18, 85 or 86, class 0x1000, at most 10 people; 0x5e9b10). Fewer, with no request out, it asks for its race's unarmed APC and keeps the surplus in its list, off its crew, until one takes them. No one walks back; with no hub nothing comes.

- **The transporter pad holds no one:** its task (vtable 0x6268ec, 0x5e8e60) is a kind of the hub's barracks (0x62696c), but its constructors (0x59285d, 0x592b87, 0x592eb1) never give it a people capacity (the crew component's 0x5bb4b0: hubs 150, accommodation 200 with 8 crew, the unarmed APC 10), so the barracks code's draw (0x5e9a6b) and top-up (0x5e9b10) take no one. Only hubs hold people.

- **Crew answering a request** (the barracks' slot 31, 0x5ea270): a building asks for its whole shortfall at once (0x5e83c0), and the Personnel Manager gives it to the first holder with that many in its pool and no transport job of its own (0x5ea4d0). N people leave as N one-person parties, all made at once, docked in the hub. From a hub with more than N left in its pool, each is handed straight over (0x5ea453 → 0x5e8100): the switch that would have them walk (0x671338) is 1 in the data and never written, so they're in the building's crew that tick, with nothing on the map. With exactly N left, the parties stay in the hub and it asks for a transport (0x5ea0ff), which carries them. Reluva does so. A party, where one moves (a transport's legs), walks 19 units a tick on its own mover (0x5f81aa), straight, giving up after 20 ticks blocked; through a dock it waits N ticks (7N when no occupant is within 1000, 0x60251b) and 4 more after docking in.

- **Crew requests** (0x5e83c0) ask the colony's dispatcher for the whole shortfall in one message (answered as above). A hub calls an APC for crew sent home only with room for 10 (0x5e9f50); an APC carries 10.

### Where officers start

In the list's order, each officer goes into the first of the side's
objects of their start type; with none, where the officer before went
(the game keeps that from one to the next: J4's Gage follows Kellerman
into the hub, the doctor and scientist after a yard's engineer sit in the
yard); the first with none goes to the hub.

### Messages' faces

- **Message portraits:** each of the exe's mail strings names its sender's face, a number into the race's list of 40 (`~NNN~`, parsed at 0x52ea60). Reluva's per-mission officer numbers already used these lists.
  - Where a mission gives none, the fallback is now each section's usual face, as the lists are laid out: command 1, intelligence 2, engineering 3, security 4, science 5, communications 6, medical 7; Taubat 11, Hubrin 12, Metar 13, Orion 14; Starfleet 27.
  - The Romulan recordings agree.
  - Per message: Reluva's script lines were matched to the exe's mail strings by mission, side, sender and wording (715 of 754 confidently). The 45 whose face differs from the mission's default for their section now name it (`say science:20 "..."`). For example, F1's and F2's scan replies come from officers, and J6's surveys from mission-specific ones.
  - The rest were matched by hand: 37 of 38 have an exe original, 8 more needed a face, and 3 of the first round's J6 faces were corrected (each side has its own specialist: the Federation's 18, the Klingons' 13, the Romulans' 26). R9's "The device study is finished" has no exe original and keeps its section's face.

### Research

A side's research: the mission's topics, each locked until the script has
sent its name a set number of times (0, 1 or 2); the player starts an open
one (the Operations panel's Research tab), and every tick the side's 1000
research points are shared out between the topics running. No building,
officer or crew enters into it. A finished topic sends `researched
<topic>` to the scripts.

### Training

A course for each officer the mission lets train who isn't yet at the top
(1.0), made at the start. The player starts one; the side's 1000 training
points a tick (its own, not research's) are shared out in whole points
between the courses running, 150000 each. A finished course raises the
officer a band (0.25, to 1.0 at most); it isn't offered again.

## In Reluva

The roster, crews and efficiency are in `Economy`
(`src/engines/newworlds/game/economy.cpp`); officers and training in
`FieldWork` (`src/engines/newworlds/game/field_work.cpp`); research in
`src/engines/newworlds/game/research.cpp`. A click on an officer's card
picks the officer, a second brings the camera to whatever they're in
(`src/engines/newworlds/ui/mission_input.cpp`). Reluva's walk to the hub is only its economy without
transports, used outside the missions; in a mission crew wait in a
building let go of, as the game's (0x5e7800).

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** the recorded starting colonies' crews; the full
  play check (`reluva-tool newworlds play-check`).
