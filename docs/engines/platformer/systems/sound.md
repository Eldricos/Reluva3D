# Platformer: sound and music

> **Status:** done · **Code:** `src/engines/platformer/audio/sound.cpp`, `src/engines/platformer/sample/music.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The game makes a sound for each thing that happens, and plays music
(MIDI, tracker modules or recorded tunes): a level's `music`, the map's
and the title's from game.ini. The
main menu's Options sets how loud each is, or turns it off, and whether
the sound effects are the sound card's or the PC speaker's
([below](#the-pc-speaker)); the editor's level tried plays both at full,
and the sound effects the game's game.ini chooses, whatever the game's
Options say.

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
at a time, as a speaker would: made again, it starts over. Different
sounds play together, mixed, as a sound card's would.

### The PC speaker

Options' Sound Effects, PC Speaker ([front-end.md](front-end.md#options)),
plays a second set of sounds in place of these, as the DOS games of the
time did for a PC without a sound card: one square wave, its pitch set
afresh at each tick of a 140-a-second clock, swept and stepped, the
speaker on or off and nothing between. A game's own files in `sounds/`
aren't played then; its own speaker sounds, in `speaker.txt`
([below](#a-games-own-speaker-sounds)), are, and the engine's for the
rest. The music isn't changed: Options' Music turns it down or off, as
many a player of the speaker did.

The speaker has one voice: a sound cuts the one sounding, unless that
one matters more. Each sound has a priority, 0 to 3, and cuts only one
whose priority is no higher; one that can't is not played at all, not
kept for later (it's counted as asked for all the same):

| Priority | Sounds | Why |
|---|---|---|
| 3 | `die`, `life`, `goal`, `exit`, `enter`, `teleport`, `secret`, `word`, `boost` | What ends or turns the game: nothing in play may cut them |
| 2 | `hurt`, `key`, `door`, `switch`, `checkpoint`, `stun`, `break`, `spring`, `splash`, `health`, `weapon`, `boost-end`, `item`, `blast`, `box-open`, `device-down`, `letter`, `crush` | What the player should hear happen, over the sounds of moving and shooting |
| 1 | `jump`, `pogo`, `shoot`, `shot-hit`, `points`, `drop`, `ammo`, `no-ammo`, `bump`, `bomb`, `box-hit`, `device-hit`, `rumble`, `menu-pick` | The ordinary sounds of play |
| 0 | `land`, `ledge`, `swim`, `tick`, `menu-move` | What comes again and again, and would otherwise cut the rest short |

The engine's speaker sounds are Reluva's own, made for this engine, each
a few steps meant to suggest what happened; none is longer than half a
second, and they were chosen by ear from the idea, not from any game's:

| Sound | Idea | Steps |
|---|---|---|
| `jump` | Up | 200-800x9 |
| `land` | A low blip | 90x2 70x2 |
| `pogo` | Up, and a spring's wobble | 250-1000x7 0x1 700-1000x3 |
| `shoot` | A zap, high to low | 1800-400x10 |
| `shot-hit` | A rattle | 300x1 150x1 250x1 100x2 |
| `points` | A quick arpeggio up | 1047x2 1319x2 1568x2 2093x3 |
| `drop` | Two high notes | 1760x2 2637x3 |
| `life` | The arpeggio twice, then held | 523x4 659x4 784x4 1047x4 523x4 659x4 784x4 1047x4 1568x14 |
| `key` | Three notes up | 1175x4 1568x4 2349x8 |
| `ammo` | A rise, and held | 600-900x4 900x3 |
| `goal` | A fanfare | 392x8 523x8 659x8 784x8 0x3 659x6 784x20 |
| `door` | A creak down | 160-120x8 0x2 140-90x12 |
| `switch` | A click | 1500x2 0x1 750x3 |
| `die` | Falling, in pieces | 900-700x10 0x2 700-500x10 0x2 500-300x12 0x2 300-60x30 |
| `stun` | A fall, and a buzz | 1400-300x8 250x4 |
| `ledge` | A tap | 350x2 |
| `exit` | A call up | 523x6 784x6 1047x6 1568x14 |
| `menu-move` | A tick | 880x2 |
| `menu-pick` | Two notes up | 1047x3 1568x4 |
| `enter` | A long rise | 300-1200x18 |
| `checkpoint` | Two notes, the second held | 880x5 0x1 1175x10 |
| `no-ammo` | A low buzz | 120x6 |
| `teleport` | Three sweeps up, each higher | 400-1600x8 600-2000x8 800-2400x10 |
| `bump` | A thud | 140x3 |
| `tick` | A click | 3000x1 |
| `secret` | An arpeggio, and a rise | 659x5 831x5 988x5 1319x5 0x2 1319-1760x16 |
| `break` | Tones jumping about, as the speaker has no noise | 330x1 120x1 420x1 90x1 260x1 70x2 200-50x6 |
| `spring` | A long boing | 120-1100x12 1100-800x4 |
| `splash` | Two falls | 700-200x5 0x1 500-150x7 |
| `swim` | A small rise | 300-500x5 |
| `hurt` | Two falls, low | 400-150x8 0x1 250-100x6 |
| `health` | Two notes up | 784x4 1175x8 |
| `weapon` | Up and back | 500x3 1000x3 750x5 |
| `boost` | Three sweeps up | 440-1760x8 660-2200x8 880-2640x10 |
| `boost-end` | A fall | 1320-440x14 |
| `item` | Two notes | 698x4 1047x6 |
| `bomb` | A thud, and the fuse lit | 220-160x4 0x2 1200x2 |
| `blast` | Down low, chopped | 200-60x12 0x1 150-40x12 0x1 100-30x14 |
| `box-hit` | Two knocks | 260-220x3 0x1 220-180x3 |
| `box-open` | A knock and a rise | 300x2 170x2 700-1100x6 1100-1500x6 |
| `device-hit` | A quick warble | 1800x1 900x1 1800x1 900x1 |
| `device-down` | A beep, then falling | 1200x3 0x1 900-250x12 300-50x20 |
| `letter` | Two high notes | 1319x3 1976x5 |
| `word` | An arpeggio, and a rise | 988x6 1245x6 1480x6 1976x6 0x2 1976-2637x20 |
| `crush` | Two low falls | 100-50x5 0x1 80-40x12 |
| `rumble` | Low, chopped | 60-45x12 0x1 55-40x12 0x1 50-35x20 |

Each step is written as `speaker.txt` has them: `<hz>x<ticks>` a tone
held, `<from>-<to>x<ticks>` a sweep, `0x<ticks>` the speaker off. They
are made into sound as the game starts at the mixer's rate, by
`audio::renderSpeaker` ([speaker.md](../../../common/audio/speaker.md)):
each tone is the timer chip's nearest, the wave at 5000 each side of
silence, as high as the sound card's sounds above, and softened by a
one-pole low-pass at 6000 Hz, which takes the hard edge off the wave and
some of what it aliases into at the mixer's rate (none at a rate of
12,000 Hz or less, where 6000 Hz is half of it or more); a speaker's own
cone did much the same. Options' Sound volume still sets how loud they
are, which a real speaker couldn't.

#### A game's own speaker sounds

`speaker.txt`, beside game.ini (its name in any case), gives a game's
own speaker sounds, a line each: the sound's name, `=`, and its steps.
A blank line or one starting `#` is passed over, and so is a UTF-8
byte-order mark at the file's start; lines may end CR LF:

```text
# Skyseed's speaker sounds
jump = 300-1200x8
land = 80x3
```

A sound without a line is the engine's. A sound's steps are 1 to 1000
ticks each, 4000 in all, the tones 19 to 20000 hertz. Check names each
line passed over, the engine's sound played for it: one that isn't
`<sound>=<steps>`, a name that isn't a sound's (with the one meant when
it's a letter or two from it), a sound given already on an earlier line
(the first is played), and steps that can't be read, saying which. The
file is read as the speaker's sounds are turned on, and, in the editor,
again at each try. The steps have no repeat: an arpeggio played twice is
written out twice. The editor doesn't edit the file.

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
`ownSoundFile` finds a game's own. `SoundPlayer::setSpeaker` turns the
speaker's on and off; `builtinSpeakerSteps` and `speakerPriority` are
the engine's speaker sounds and their priorities, `readSpeakerFile` a
game's `speaker.txt`, and `makeSpeakerSound` makes either into sound with
`audio::renderSpeaker`, played on one `audio::SpeakerVoice`
(`src/audio/speaker.h`). The extensions are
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

- **Where the facts come from:** the engine's own design. The speaker
  sounds were made for this engine, as steps and sweeps chosen to suggest
  each thing, after the way the genre's games used the speaker (one
  tone, set each timer tick), not from any game's sounds; the 140-a-second
  tick and the priorities are Reluva's own choices. `item`,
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
  Ogg Vorbis file. Its `speaker sounds` reads each of the engine's
  speaker sounds back from its text, a priority 0 to 3 and half a second at
  most, hears the sound card's jump through a mixer the same, sample for
  sample, as `makeBuiltinSound`'s alone, with the speaker's turned on and
  off again or not, and the speaker's jump as `makeSpeakerSound`'s; on the
  speaker, `die` isn't cut by `jump`, is by `life`, and once done
  `land` plays; a `speaker.txt` gives its sounds, in any case of their
  names, with Check's four problems, and one starting with a byte-order
  mark and its lines ending CR LF. `common.unit.speaker` checks the
  rendering frame for frame
  ([speaker.md](../../../common/audio/speaker.md#sources-and-checks)).

## Open questions

- None of the sounds, the speaker's among them, has been listened to in
  a playthrough by hand
  ([TESTING.md](../TESTING.md#what-the-automated-checks-dont-cover)).
