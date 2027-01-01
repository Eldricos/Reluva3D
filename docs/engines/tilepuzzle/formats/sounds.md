# Tile Puzzle: a game's music and sounds

> **Status:** decoded · **Code:** `src/engines/tilepuzzle/audio/music.h` · **Confidence:** Reluva's own

## Overview

A game can have tunes, for its title and its levels, and sounds of its own in
place of the engine's. Both are ordinary files in the game's folder. A game
without them is silent but for the engine's sounds.

## Layout

### Tunes

A tune is a file anywhere in the game's folder, named by a `music:` line of
[`game.pack`](pack.md#music) or of a [story](story.md).

| Kind | Endings |
|---|---|
| Notes, played by Reluva | `.mid`, `.midi`, `.rmi` |
| Recordings | `.ogg`, `.mp3`, `.flac`, `.wav`, `.voc`, `.aif`, `.aiff` |

Notes make for the smallest files and the sound of the time: they're played
by an [FM synthesizer](../../../common/audio/fm.md) such as sound cards had,
unless the player has picked instruments of their own.

A recording may last ten minutes at up to 48 kHz, five at 96, and have two
channels; its file may be 64 MB. Notes may go on as long as they like, in a
file of 1 MB, on any of MIDI's 16 channels.

### Sounds

A sound in the folder `sounds/` takes the place of the engine's of the same
name, in any of the endings for recordings: `sounds/gem.wav`, say. One may last
ten seconds at up to 48 kHz, five at 96, and its file be 4 MB. Those in folders
inside `sounds/` aren't heard.

| Name | When it's heard |
|---|---|
| `push` | A boulder or a keg is pushed |
| `light` | A brazier lights a dark level |
| `treasure` | A treasure is found |
| `goal` | A boulder comes to rest on a goal square |
| `pipe` | A pipe breaks |
| `lever` | A lever is pulled in its turn |
| `gem` | A gem is picked up |
| `key` | A key, a lantern or something to wear is picked up |
| `thief` | The thief takes what the player wears |
| `door` | A door opens, secret or not |
| `gates` | A switch, a plate, a lever or a crystal changes the gates, jets or traps, or a gem gate opens |
| `snap` | A trap catches something, or levers spring back |
| `exit` | The exit opens |
| `teleport` | Something is teleported |
| `splash` | Something falls into water |
| `crumble` | A floor or a cracked wall gives way, or something falls into a pit |
| `burn` | A boulder puts out a fire, or a creature burns |
| `fuse` | A powder keg is lit |
| `blast` | It goes off, or a mine does |
| `dig` | The player digs through dirt |
| `spit` | A snake spits |
| `dart` | A statue shoots |
| `tick` | Another line of a menu is picked |
| `rewind` | A move is taken back |
| `died` | The player dies |
| `won` | The level is beaten |

`reluva-tool tilepuzzle sounds <game folder>` writes the engine's own there, to
start from, but for those the game has already.

## Behaviour

- A tune starts again at its end. One that both screens have goes on from one
  to the next, from a level to the same level started again too.
- The case of a name's letters doesn't matter.
- A tune or sound that's missing, too long or can't be read doesn't stop the
  game: the tune is left out, and the engine's own sound is heard.
  `reluva-tool tilepuzzle check` says what's wrong with any of them. The editor
  marks a tune that isn't there, and says why one can't be played where it's
  picked. The launcher names tunes that aren't there, too, under *Missing
  Content*.
- The music has its own volume, *Music Volume* in the launcher, where *Music
  Instruments* can be picked as well: a [SoundFont](../../../common/audio/soundfont.md)
  or [DLS](../../../common/audio/dls.md) file.

## In Reluva

`Music` plays one tune at a time. It keeps the last three it has read, and
reads one again when its file has changed, so a tune can be worked on while
the editor is open. `Sounds` has the effects: the engine's are made from tones
and noise as it starts.

## Sources and checks

- **Where the facts come from:** the names and limits are this engine's own;
  the files' formats are described with
  [Reluva's shared audio](../../../common/audio/midi.md).
- **How it was checked:** `tilepuzzle.unit.audio` plays tunes and sounds of a
  game made in the test, and tries missing, broken, long and changed ones.
