# Star Trek: New Worlds: voice, music and movies (`Media/`, Bink)

> **Status:** decoded · **Code:** `src/audio/decode.cpp`, `src/engines/newworlds/render/movie_player.cpp` · **Checked on:** the retail install's `Media/` and the CD's movies · **Confidence:** confirmed unless marked

## Overview

Loose files in the game folder, in standard formats: the briefings'
voice-overs, the announcements and the music as MP3 and WAV in `Media/`,
and the movies as Bink video (`SFC2.BIK` in the install; the intro and the
winning movies on the CD, in its `MOVIES` folder, which a clean install
doesn't copy).

```text
Media/
  StarTrek.wav     2,968,536 bytes (changed by the fan patch)
  FedVO/  KlingVO/  RomVO/  Misc/  Music/
```

## Layout

### Voice-overs (`FedVO`, `KlingVO`, `RomVO`)

MP3s named after the mission and a number from 005 (`F1005`, `K12009`,
`J1R011`; joint missions carry the side's letter: `J1F`, `J1K`, `J1R`):

| Folder | Missions | Files |
|---|---|---|
| `FedVO` | F1 (005-015), F2 (005-012), F3 (005-017), F8 (005-014), F12 (005-010), F14 (005-013); J1F (005, 006, 010-021), J2F-J9F | 135 |
| `KlingVO` | K1 (005-013), K2 (005-012), K7 (005-013), K8 (005-015), K12 (005-013, plus a `K12009A`), K14 (005-011); J1K-J9K | 124 |
| `RomVO` | R1 (005-013), R2 (005-016, no 012), R8 (005-014), R9 (005-014), R12 (005-009), R14 (005-010); J1R-J9R (each without gaps from 005: J1R, J2R to 011, J3R, J6R, J7R to 013, J4R to 015, J8R, J9R to 009) | 113 |

Exactly the missions with text in the side's misc archive (`fedmisc`,
`klimisc`, `rommisc`; no J5), mission 14 with its own recordings though it
reuses 12's map.

**The recordings are speeches, not the strings read aloud.** Heard
(October 2026): `F1005` (34 s) opens the briefing, "I wish I could be there
to brief you in person but the…"; `F1012` (6 s) "This mineral field should
supply complete resources…"; `F1013` (11 s) "While the Taubat government
is desperate to involve the Federation…"; `F1015` (10 s) "The situation
couldn't be much worse, you'll be caught between the greed…".

**They're the briefing's narration, in number order.** In a recording of
F1 being played ([play-f1.md](../research/play-f1.md)) the briefing steps through the
mission table's pages, each lasting as long as its clip: `F1005` starts
with the first page (STELLAR CARTOGRAPHY, string 2), `F1012` with the
mining advisory (9), `F1013` with the next (10) and `F1015` on the closing
emblem screen; the other clips' lengths fit the steps between. In a
recording of K1 ([play-k1.md](../research/play-k1.md)) all nine of its clips were found,
each starting with its page, and likewise in K2, J1 and J2
([play-k2.md](../research/play-k2.md), [play-j1k.md](../research/play-j1k.md),
[play-j2k.md](../research/play-j2k.md)). **One clip per briefing step, in number
order**, usually opening with STELLAR CARTOGRAPHY and PLANETARY DATA (J3
opens with its INCOMING TRANSMISSION page, [play-j3k.md](../research/play-j3k.md)). Which page each
step shows is the mission's own: usually the table's heading pages in
order without the transmission ones, but J2 shows its pages out of the
table's order, leaves some out and plays four clips over views with no
page, so the briefing is scripted per mission like the rest of it. In K7
([play-k7.md](../research/play-k7.md)) six of the nine clips play over the emblem
screen with no page at all. A lettered clip (`K12009A`) is an extra step
between its number and the next ([play-k12.md](../research/play-k12.md)).

**Format:** MPEG-2 Layer III, 64 kbit/s, 22,050 Hz, mono, with an ID3v2
tag naming the original file (`F1005.WAV`) and the encoder (SoundJam MP).

### Announcements (`Misc`)

WAV files, the same for every mission:

- **Building complete** (`com`), one per building type and side:
  Klingon `A_k…com` (17: `ka` accommodation, `kams`, `kapg`, `kch` colony
  hub, `kcy` construction yard, `kdt`, `klf` livestock farm, `kms` mining
  station, `kpg` power generator, `kpht` photon artillery, `krp` resource
  processor, `ksb` sickbay, `ksf`, `ksg` static gun, `kss` science
  station, `ktp` transporter pad, `kvy` vehicle yard), Federation
  `B_f…com` (17: `fab`, `fams`, `fapg`, `fcy`, `fhf` hydroponics farm,
  `fms`, `fpg`, `fpht`, `fpt`, `frp`, `fsb`, `fsby`, `fsc`, `fsf`, `fsg`,
  `ftp`, `fvy`), Romulan `B_r…com` (10). `fed01.stb`'s "Vehicle yard
  completed, Sir." is such a message.
- **Events**, per side (`f`, `k`, `r`): `atckvoc` (under attack),
  `lowpowr` (low power), `miswin` / `mislose` (mission won / lost),
  `objmet` (objective met).
- **Eight lines per side**, each in one voice (`FED001c` … `FED008a`,
  `KLI001a` … `KLI008b`, `ROM001b` … `ROM008b`): numbered and lettered like
  the vehicles' voice lines in the actor archives (line, then voice a-e),
  so probably generic unit responses.
- **Tutorials:** `Tutor01`-`tutor41` and `tut-2_01`-`tut-2_27` (MP3), the
  training and tutorial missions' speech (`cvr03.stb`'s `~INSTRUCTION~`
  pages).

Heard in recordings (found by cross-correlation, as the voice clips are;
F1's YouTube recording and K2's):

- A building's `com` line plays as it's finished (`B_fcycom` at 5:03, as
  the construction yard is; `B_fabcom` at 20:54, the accommodation block)
  and also in quick runs of different buildings, as the player goes
  through the build menu (8:18-8:28, 21:15-26:16): it's the building's
  spoken name.
- `lowpowr` two seconds before each "not enough power" message (K2 8:12,
  9:12); `atckvoc` after weapons fire is reported (F1 15:37-16:38, K2
  5:20); `objmet` as objectives are met (F1 26:46, 29:21, 31:10);
  `miswin` as the mission is won (F1 31:27).
- Of the eight lines: `FED002c` with both "held up" messages (F1 17:41,
  18:12: short of resources, of crew); `FED001c` as the vehicle yard is
  finished (7:22) and once later; `FED004b` as a scan starts (13:13);
  `FED005b` and `KLI005a`, short, every minute or so: acknowledging orders,
  presumably.

### Music (`Music`)

MP3s:

- **A theme per planet type**, about 2.9 MB each: `AlpineStart`
  (`alpwrld`), `DesertStart` (`deswrld`), `IceStart` (`icewrld`),
  `LavaStart` (`vlcwrld`), `MarsStart` (`redwrld`, the red / barren worlds)
  and `MountainStart` (by elimination `alnwrld`).
- **A theme per race met:** `Federation_`, `Klingon_`, `Romulan_`,
  `Hubrin_`, `Metar_`, `Taubat_Encounter`.
- **Stings per side** (Federation, Klingon, Romulan): big danger, colony
  in danger, general danger, mission failed, mission succeeded, objective
  met, mystery; and `birdofprey`, `RomBirdofPrey`, `fedcrashedss`.

`StarTrek.wav` (2.9 MB, in `Media/` itself) is presumably the main menu's
music.

`StarTrek.wav` (2.9 MB, in `Media/` itself) is the main menu's fanfare:
STNW.exe plays `MEDIA\startrek.wav` once as the front end opens
([front-end.md](../systems/front-end.md#the-front-end)).

## Behaviour

### Movies

STNW.exe plays each movie with the release's own Bink player, one run per movie (0x4bf8e0):
`_spawnv(_P_WAIT, "<game>\movies\binkplay.exe", movie, "/I102 /C /R")`. It waits for the player to exit and ignores its exit code.

- **Before playing:** a CD check. The movie must open for reading ("Insert your New Worlds CD" otherwise) and must *not* open for writing ("Insert your AUTHENTIC ORIGINAL New Worlds CD" otherwise). Reluva doesn't do this.
- **The movies played:**
  - The intro is LOGOS.BIK, then STNW.BIK, as two runs (0x4be151, 0x4be15b), so ending LOGOS still plays STNW.
  - STNW.BIK also plays alone (0x4bfdef).
  - A campaign win plays FEDWIN, KLIWIN or ROMWIN.BIK (chosen at 0x4df9c4, played at 0x4be113).

**The player** (BINKPLAY.EXE, Bink 1.0m, Shrinker-packed; read from its unpacked image and its own help text):
- `/I#` is the window style: 0 normal, 1 no caption, 2 neither border nor caption, plus 100 for always on top. So `/I102` is a bare window that stays on top.
- `/R` fills the screen behind it with black. `/C` hides the cursor over it.
- STNW passes neither `/U` (which would turn off pause, skip or quit) nor `/J` (keep playing without the focus).
- **Keys:** only typed characters act (WM_CHAR, the window procedure at 0x401a20).
  - Esc quits.
  - '.' skips to the end; with one movie that is the same as Esc.
  - Space pauses or resumes; Enter resumes.
  - Nothing else does anything, and no mouse message is handled.
- **Focus:** losing it pauses the movie, and getting it back resumes.

Reluva's player takes the same keys: Esc or '.' (either one) ends a movie and goes on to the next queued, Space toggles pause, Return resumes, a click does nothing, and losing the focus pauses.

## In Reluva

The shared audio code (`src/audio/`, for every engine) decodes both sound
formats: `decodeSound` picks WAV (PCM, IMA ADPCM) or MP3 (through
minimp3, `third_party/minimp3`) by content, and `Mixer` plays any number
of them at once, with music, speech and effects volumes for the game's
settings. The briefings play each step's clip
([briefings.md](../systems/briefings.md)), the announcements play as in
[sound.md](../systems/sound.md), and the planet's theme plays through a
mission. `MoviePlayer` (`src/engines/newworlds/render/movie_player.cpp`)
plays the movies with Reluva's shared Bink decoder, from the game
folder's `MOVIES` folder or the folder itself; the launcher reports the
CD's movies as missing content when they aren't there
(`src/engines/newworlds/newworlds.cpp`). The data viewer's sounds page
lists the game folder's loose `.mp3` and `.wav` files after the archives'
sounds and plays them; `reluva-tool newworlds wav-info` and `wav-decode`
take MP3s too.

## Sources and checks

- **Where the facts come from:** a directory listing of the install
  (October 2026), then the files themselves, heard and decoded; when each
  clip plays from recordings of play found by cross-correlation (F1's and
  K2's, [research/play.md](../research/play.md)); the movies from
  STNW.exe and the release's `BINKPLAY.EXE`.
- **How it was checked:** the voice MP3s decode to within 1 of ffmpeg's
  samples.

## Open questions

- Which of the eight lines per side is what (four of the Federation's are
  placed above).
