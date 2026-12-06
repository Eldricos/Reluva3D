# SimCoaster: the advisor in the park

> **Status:** partial · **Code:** `src/engines/tpw/ui/advisor.cpp` · **Checked against:** the recording's picture and sound · **Confidence:** inferred unless marked

## Overview

In the park the advisor is a blue creature with white gloves and a bow
on its antennae, who pops up at the bottom right of the screen, over the
"?" button, and talks: a line of the speech bank as the player first
does something. The recording has him from 2:44 on, dozens of times. No
text comes with what he says: the game's string tables hold none of it.

## How it works

### Him

Each world has its own advisor model (`levels/science/advisor/Advisor_SCI.MD2`,
`Advisor_ARA`, `Advisor_WAT`) and 26 animations (`Advisor_SCIm1.MD2`
on). His textures are the front end's advisor's
(`global/Advisor/textures/`). The model holds all he ever shows at once:
his body (`Body`, `Bug Head`, his antennae, eyes, hands), and his props
and costumes beside it: hats for each job (`Security Hat`, `Handyman
Hat`, `Research Hat`, `Garden hat`, `Bowler Hat`, a hard hat and
others), a mouth for each sound (`Mouth - Aah`, `Eee`, `Ooh`, `Sss`, for
the lip-sync of `global/Speech/lips.wad`), shut eyes, a golden ticket, a
letter, award ribbons. No animation hides any: the game chooses what
shows. The second recording has him hold up an award's ribbon as it's
won, then it flies off on its own; a golden ticket flies alone
([park-awards.md](park-awards.md#won),
[challenges.md](challenges.md#a-golden-ticket-won)). The recording shows him bare most often, in a mortarboard, a
police cap or an army cap at times.

He stands along his model's z, as the gates do ([fly-in.md](fly-in.md#the-fixed-items)),
facing −y.

### What he says

The speech bank (`global/Speech/speechHD.SDT`, 1,136 lines,
[sound-maps.md](../formats/sound-maps.md)) has no names but numbers.
The recording's sound, matched against every line by its spectrum (each
line's 24 bands' energies slid along the recording's), finds the front
end's three lines where they're known, and in the park 40 more, 0.73 to
0.96 alike. Where the player first does something:

| Line | At | What the player does |
|---|---|---|
| 1000 | 1:51.9 | The briefing of Operation Expand! shows |
| 1120 | 2:06.1 | Its details page |
| 959 | 2:23.7 | The Challenges tab |
| 380 | 2:44.8 | The Buy window opens |
| 502 | 2:55.4, 3:22.8 | A shop bought, being placed |
| 376 | 4:08.0 | The path tool |
| 965 | 5:40.2 | Visitor Statistics opens |
| 1112 | 6:06.5 | A ready-made coaster chosen |
| 1109 | 11:52.4 | The gates' obstacle clears: Operation Expand! done |
| 864 | 13:25.8 | The Research Lab opens |

The others come without a clear cause on the screen: tips, it seems,
or what the park's doing.

The second recording's sound, matched the same way (each line's 24
bands' energies, from 120 to 5,000 Hz, a frame every 20 ms, correlated
with the recording's by FFT, 0.80 and over kept), finds about 90 lines
in its 3 hours 21 minutes. Those with a clear cause, the frame at each
line's start looked at:

| Line | At | What the player does |
|---|---|---|
| 1000 + *n* | ch002 0:00.8, ch008 0:54.3, ch013 6:08.1, 49:41.2, 54:15.1 | Mission *n*'s briefing shows: 1000 Expand!, 1001 Plughole!, 1003 Fillup! (twice, as it shows again), 1004 Promote! *(confirmed)* |
| 1120 | ch008 1:06.7, ch013 54:29.2 | The briefing's details page, both times *(confirmed)* |
| 1110 | ch008 3:19.1 | Operation Plughole! done, the lake drained |
| 392 | ch004 0:32.9, 2:59.4 | An attraction put down, sparkling: the first and second |
| 395 | ch004 0:54.9 | A ride's window opens (Kinetic Energy) |
| 396 | ch004 1:43.0 | A sideshow's (Kinetic Krane) |
| 397 | ch006 5:59.5 | A shop's (Rocket Fuel Depot) |
| 772 | ch009 3:01.0 | A member of staff's |
| 940 | ch007 2:23.2 | Renaming an attraction |
| 982 | ch008 0:35.9 | The Message Center opens |
| 889 | ch012 14:38.6 | The Park Awards |
| 989 | ch011 16:18.4 | The Buy window's facilities |
| 1034 | ch012 2:31.9 | A challenge's details on the Challenges tab |
| 565, 566, 624 to 626, 826, 1 | ch005, ch006 | Building a coaster |

1000 to 1017 are so the eighteen briefings', running on to the front
end's 1018 *(inferred)*; 1109 and 1110 the first two missions' done
(1112 and 1120 say other things, so the run stops). 823 and 824 come
eight times each in different hats, 908 four times, 284 and its
neighbours (284 to 290) over twenty times, with nothing in common on the
screen: tips or the park's own sounds.

## In Reluva

`Advisor` (`src/engines/tpw/ui/advisor.cpp`) shows him at the bottom
right while he talks, his first animation playing, his body only, and
says a line once a park for each of the Buy window, the Challenges tab,
Visitor Statistics, the Research Lab, the path tool, placing an
attraction, putting it down, a ride's, a sideshow's, a shop's and a
member of staff's windows, renaming, the Message Center, the Park
Awards, the Buy window's facilities and the first mission done, one
after another, once though 392 and 502 came twice *(guessed)*; and
each time, the mission's briefing's line as it shows, the details
page's, a challenge's details', and the second mission's done; aloud
with the game's sound, else timed as 6 seconds. `Advisor::present` shows him
holding a prop, silent; `drawProp` draws one prop alone anywhere on the
screen, lit from the front. `reluva-tool tpw window-shot
<game folder> <world folder> <out.png> advisor` draws him. The unit
tests (`tpw.unit.ui`) cue him.

## Sources and checks

- **Where the facts come from:** the advisor's models; the speech bank;
  the recording's frames and sound.
- **How it was checked:** the matching beside the front end's known
  lines (1018, 1019, 1020 at their times), in both recordings; `window-shot advisor` beside
  the recording at 3:02, his head where the recording's is.

## Open questions

- What sets off each of the other lines, the coaster's among them;
  whether a line comes again and how often (392 and 502 did); the later
  missions' done lines.
- Which animation he plays, which hat he wears, his lip-sync
  (`lips.wad`) and his eyes' blinking.
- Whether he can be turned off ("You can turn the advisor on and off
  from the Options screen", `TOTD` 20).
