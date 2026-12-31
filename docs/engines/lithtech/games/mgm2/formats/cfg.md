# Mini Golf Master 2: settings (`.cfg`) and course results (`.stt`)

> **Status:** partial · **Code:** `src/engines/lithtech/formats/config_file.cpp` · **Checked on:** `default.cfg`, and the files the game writes as it runs · **Confidence:** confirmed unless marked

## Overview

Both are plain text, with a carriage return and a line feed after each line.
The `.cfg` files hold every setting, the key bindings, and which courses
are finished. A `.stt` file holds what has been played on one course. Which
file is written when is in
[running.md](../systems/running.md#settings-and-saves).

## Layout

### A `.cfg` file

Each line is a command, carried out in turn, so the last one to set
something counts *(inferred)*. `//` starts a comment.

| Line | What it does |
|---|---|
| `"<name>" "<value>"` | Gives a console variable its value. Names match ignoring case *(inferred)*, as `default.cfg` and `autoexec.cfg` spell some differently |
| `AddAction <action> <number>` | Names something the game can be told to do |
| `enabledevice "<device>"` | Reads a device: `##mouse`, `##keyboard`, `##joystick` |
| `rangebind "<device>" "<control>" <from> <to> "<action>" …` | The action for a control, or one for each range of an axis. A key is a letter, or `##` and its DirectInput number |
| `scale`, `rangescale` | What an axis's movement is multiplied by |

The variables of note:

| Variable | What |
|---|---|
| `RenderDLL` | The renderer: `d3d.ren` or `Soft.ren` |
| `ScreenWidth`, `ScreenHeight`, `ScreenDepth` | The display's mode |
| `c_MusicVol`, `c_SoundVolume` | The volumes, 0 to 100 |
| `c_DisableMusic`, `c_DisableSound` | 1 for none |
| `completed_<course>`, `belowpar_<course>`, `perfect_<course>` | 1 once a course has been finished, finished under par, or finished with nine holes in one: the check, the star and the star with a P on its sign |
| `unlock_<course>` | Written as 0 for each course; not known |
| `unlockallcourses` | 1 opens every course (0x1000d03e, 0x1000d0b1 in `cshell.dll`), and shows each as finished. The `completed_` variables stay as they are |

### A `.stt` file

`stats\<COURSE>.stt` has a section for each hole, and one for the hall of
fame:

| Section | Line | What |
|---|---|---|
| `[Hole <1 to 9>]` | `TimesPlayed` | How often it's been played, once for each player |
| | `TotalShots` | All their strokes |
| | `HoleInOnes` | Holes in one |
| `[HallOfFame]` | `HOF_NumStats` | How many scores follow, three at most |
| | `HOF_Name<n>`, `HOF_Icon<n>` | The player's name, in quotes, and character |
| | `HOF_Score<n>`, `HOF_Date<n>` | Their strokes for the course, and the day (`"12/31/26"`) |

### How a score enters the hall of fame

*(from the code)* Three scores aren't always a course's best three:

- While there are fewer than three, a score is added (0x1007b9e7).
- With three there, a new score goes in only if it's lower than the lowest,
  and takes that one's place, not the highest's (0x1007b87a).
- The sort after it (0x1007b8e2) leaves the first entry where it is, and
  puts the higher of the others first.

So scores of 40, 74, 58 and 73 leave 40, 74 and 58, in that order.

## In Reluva

The game reads and writes both itself. Reluva changes one value: its *Unlock
All Courses* sets `unlockallcourses` in the player's `game.cfg` before the
game starts, if it isn't so already. It goes by the last line that names
the variable, and leaves the rest of the file as it was.

## Sources and checks

- **Where the facts come from:** `default.cfg`; the files written in play;
  the game's instructions, for what the signs mean; `cshell.dll` at the
  addresses given.
- **How it was checked:** two games of Wood Ridge A by two players, a new start
  between them: each hole's plays and strokes add up, the scorecard's
  averages are right, and the hall of fame is as above. A
  course opened and closed by `unlockallcourses`, with the courses finished
  as they were.

## Open questions

- What `unlock_<course>` is for.
- What the settings the menus don't show do. Many are left from another
  game ([files.md](files.md#leftovers)).
