# Platformer: sound and music

> **Status:** done · **Code:** `src/engines/platformer/audio/sound.cpp`, `src/engines/platformer/sample/music.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The game makes a sound for each thing that happens, and plays music
(MIDI, tracker modules or recorded tunes): a level's `music`, the map's
and the title's from game.ini. The
main menu's Options sets how loud each is, or turns it off; the editor's
level tried plays both at full, whatever the game's Options say.

## How it works

### Sound effects

Each sound has a name; a game's own `sounds/<name>` is played where it
has one, else the engine's. Its file can be `.wav`, `.ogg`, `.flac`,
`.mp3` or `.voc`, in any case, looked for in that order: with two of
the same name, the first is played. The engine's are made when the game starts,
of square waves stepped and swept in pitch, as a PC's speaker would play
them:

| Names | When |
|---|---|
| `jump`, `land`, `pogo`, `bump`, `ledge` | Moving: a jump, a hard landing, a bounce, a head on a ceiling (or, on the map, an entrance done already), grabbing a ledge |
| `shoot`, `shot-hit`, `no-ammo`, `stun` | A shot, it meeting a wall, no shots left, an enemy hit |
| `points`, `drop`, `life`, `key`, `ammo`, `goal` | Collecting each item; `life` for any extra life, `key` for a holder taking a gem too |
| `door`, `switch`, `tick`, `checkpoint`, `teleport`, `exit`, `enter` | A door opening, a switch or floor plate (and its target switched back), a timed switch's or a plate's time running, a checkpoint, a teleporter, an exit, an entrance |
| `secret`, `break`, `spring`, `splash`, `swim` | A secret area found, a breakable tile broken, a spring's throw or bounce, falling into water fast, a stroke in water |
| `die` | Losing a life |
| `hurt`, `health`, `weapon`, `boost`, `boost-end` | In a game with them ([objects.md](objects.md#health-weapons-and-boosts)): a hit that leaves health, health or a Health Up taken, a weapon taken or switched to, a boost taken, and its end |
| `item`, `bomb`, `blast` | In a game with items ([objects.md](objects.md#items-to-carry)): an item picked up or chosen with Next Item, a bomb put down or thrown, and its blast; a bomb's fuse ticks with `tick`, as a timed switch's time does, and a blast breaking tiles and stunning enemies makes `break` and `stun` once each |
| `box-hit`, `box-open`, `device-hit`, `device-down`, `letter`, `word` | In a game with them ([objects.md](objects.md#boxes-devices-and-letters)): an item box hit short of opening, and opened; a device hit, and destroyed; a bonus letter taken, and its word spelt in order. A box hit the wrong way makes `bump` |
| `crush`, `rumble` | In a game with them ([objects.md](objects.md#scripted-events)): a crusher meeting the floor, and a screen shake beginning; a spawner's enemy comes in with `teleport` |
| `menu-move`, `menu-pick` | The menus |

What's in the file is read by what it holds, whatever its extension:
any of the kinds Reluva's sound decoder reads (`src/audio/decode.h`); one
it can't is logged, and the engine's played instead. Each sound plays one
at a time, as a speaker would: made again, it starts over.

Check ([objects.md](objects.md#checking-a-game)) names a file in
`sounds/` the engine never plays: one without an extension it looks for,
one not named as a sound, with the name meant when one is a letter or
two from it ("jumps.wav ... (jump.wav?)"), one passed over for another of
its name earlier in the order, and one it can't read; and in `music/`, a
file without one of the extensions below, or that can't be read as what
its extension says. The editor's Art panel plays each sound and tune
([editor.md](editor.md#the-art-panel)).

### Music

Files in the game's `music/`, each played by what its extension (in any
case) says it is, looping:

| Extension | What | How it loops |
|---|---|---|
| `.mid`, `.midi` | A standard MIDI file of type 0 or 1 | From its start, at its end |
| `.mod`, `.s3m`, `.xm`, `.it` | A tracker module, read by `src/audio/tracker.h` | As the module says: where the song goes back to a row it has played (a jump back, or its restart position), it plays on from there, as a tracker does, its notes still sounding; a song with nothing to play after its end starts over from its first order. However long, it isn't cut |
| `.ogg`, `.flac`, `.mp3`, `.wav`, `.voc` | A recorded tune, read by Reluva's sound decoder | Whole, or between its loop points where the file has them (a WAV's sampler loop) |

MIDI plays on the instruments the player chooses with the launcher's
Music Instruments, a sound font (`.sf2`) or DLS file, for all the
engine's games or for one; left empty, on Reluva's FM synthesiser.
Instruments that can't be read are said to be, in a message, as the game
starts, and the music plays on the FM synthesiser instead; so does a
level tried from the editor. A module or a recording is played as it is,
at the mixer's rate. The same tune going on from one screen to the next
isn't started again; the last three recordings played are kept
decoded, so that the title's and the map's, which come round again and
again, aren't decoded again each time. A module is played as the mixer
asks for its sound, a tick of the song at a time: it starts at once, and
holds no more than a tick's sound and the module itself, however long
the song. Started again, it's read from its file again, which is quick.
A file that can't be read as its kind is logged, and there's no music.

The sample game's four tunes are written in its source, as notes, and
saved as MIDI files when the game is made ([sample-game.md](sample-game.md)).

## In Reluva

`SoundPlayer` (`src/engines/platformer/audio/sound.cpp`) plays both through
Reluva's mixer; `makeBuiltinSound` makes the engine's sounds, and
`ownSoundFile` finds a game's own. The extensions are
`kSoundExtensions`, `kMidiExtensions`, `kTrackerExtensions` and
`kMusicExtensions` (`src/engines/platformer/formats/project.h`). The MIDI
files are read and played by `src/audio/midi_file.h` and
`src/audio/midi_player.h`; modules by `audio::loadTrackerModule` and
`audio::TrackerStream` ([tracker.md](../../../common/audio/tracker.md#streaming));
recordings by `audio::decodeSound`. The engine's option is
`settings::kMidiInstruments` (`engineOptions` in
`src/engines/platformer/platformer.cpp`); the engine reads the file once
with `audio::loadInstruments` and gives it to the game and the editor.

## Sources and checks

- **Where the facts come from:** the engine's own design. `item`,
  `bomb` and `blast` were added after the others, and the boxes',
  devices' and letters' after them, so the engine's sound names before
  them are where they were.
- **How it was checked:** `platformer.unit.items` hears a bomb's `bomb`,
  and its blast's `blast`, `break` and `stun` once each;
  `platformer.unit.objectives` hears `box-open` once for a box opened,
  `bump` for one hit the wrong way, `device-hit` for each hit and
  `device-down` once for a device destroyed, and `word` once for a word
  spelt; `platformer.unit.formats` checks the sample's
  tunes are MIDI files Reluva reads, that a tune plays on the
  instruments given, and without any on the FM synthesiser, and that the
  volumes are the mixer's for effects and music, set to full again by the
  next player on the same mixer, as the editor's after the game; the engine
  test's `music instruments` case runs a game with a file that can't be
  read, which is said to be, and the game goes on.
  `platformer.unit.editortools`'s `music kinds` plays a MIDI file, a MOD
  and a WAV through a mixer, the last two heard, held by a pause and
  looping, refuses a module and a recording that can't be read and a
  file of no kind, and plays a FLAC-named sound that is a WAV within; its
  `media check` sees Check name each kind of sound and music problem.
  Its `tracker stream` plays a generated 465-second module through the
  mixer: from the first block the sound is the whole render's, sample for
  sample, past five minutes, held by a pause, half as loud at half the
  music's volume, and still playing round its end. How
  they sound was not tested, nor a real sound font, nor a real module or
  Ogg Vorbis file.

## Open questions

- None of the sounds has been listened to in a playthrough by hand
  ([TESTING.md](../TESTING.md#what-the-automated-checks-dont-cover)).
