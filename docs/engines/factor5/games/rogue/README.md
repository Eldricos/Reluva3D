# Star Wars: Rogue Squadron 3D

Game id `rogue`, on the [Factor 5 engine](../../README.md); its code is in
`src/engines/factor5/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English retail, version 1.3, one CD (Windows); `Rogue Squadron.EXE` linked 28 June 1999 | `Rogue Squadron.EXE` and `DATA/OUT/DATA.HDR` (`detectionTable`, `src/engines/factor5/detection.cpp`) | Recognised, imported from its CD or its image, and played as far as the first mission |
| Versions 1.0, 1.2 and 1.21, and the one sold online *(published)* | The same two files present (`fallbackTable`): "unknown release" | Not seen |

The version is the readme's. The program's own log says "Version 1.000,
(US_Build 59)", so the number can't be read from the program.

Signatures, for detection (MD5 of the first 5000 bytes, size):

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `Rogue Squadron.EXE` (the game) | `e8ca13d7e99b0ea4874c72563f470e98` | 2492928 |
| `ROGUE.EXE` (the launcher) | `8b30ed881ba8277b8f7648dbd405243f` | 643072 |
| `DATA/OUT/DATA.HDR` (the list of the data's sections) | `c9472903de434457413a4bde4eb9871e` | 96 |
| `IFORCE2.DLL` (force feedback) | `d98a75d860f4c2bd737ee47db8d8f35f` | 75264 |

### The install and the CD

An install, and an image of the CD (`ROGUE_1_000`, 86,286,336 bytes),
compared by the MD5 of each file *(confirmed)*:

| On the CD | In the install | Notes |
|---|---|---|
| `ROGUE.EXE` | The same | The launcher |
| `ROGUE/`, but its `DATA/BUNDLE.*` | The same paths, without `ROGUE/` | The same bytes |
| `ROGUE/DATA/BUNDLE.000`, `BUNDLE.001` | Not there | Read from the CD: the front end's pictures and scripts |
| `INSTALL/`, the setup program, DirectX | A few of its files | Not needed to play |

So the CD alone makes a complete install, and an install alone lacks the
front end's pictures.

### Its files

| File | What it holds |
|---|---|
| `DATA/OUT/DATA.HDR`, `DATA.DAT` | The game's data: models, levels, sound, music, speech. [data-dat.md](formats/data-dat.md) |
| `BUNDLE.000` to `BUNDLE.002`, `DATA/BUNDLE.*` | The front end's files: pictures, scripts, fonts, sounds, movies. [bundle.md](formats/bundle.md) |
| `BUNDLE.003` | Force feedback effects. Not a bundle: [force-effects.md](formats/force-effects.md) |
| `PlayerProfiles/` | The players' saves and the high scores, as the game writes them |

The front end's movies (`.SNM`) are
[SMUSH's later kind](../../../../common/video/sanm.md), not the `ANIM` kind
of [Mysteries of the Sith](../../../../common/video/smush.md).

## Where it stands

It's recognised, imported from its CD and its files verified. Its retail
program is played in Reluva's x86 emulator
([systems/hosting.md](systems/hosting.md)): its opening, its front end and
the first mission's flight, with its sound, steered by the keyboard, the
mouse or a controller. That's from scripted runs: nobody has played it
through or listened to it, no run has won a mission, and the missions
after the first haven't been tried.

Its files are read too, 940 of the 1,011 in its archives: the data
viewer ([Using it](#using-it)) shows its models, landscapes, pictures,
movies, text, songs, samples and speech. Not read are the cut scenes,
half of the sound library and the front end's scripts
([formats/other-files.md](formats/other-files.md)).

## Using it

- **From the CD:** *Import Game...* on the CD, a copy of it, its image
  (an `.iso`, or a cue sheet) or the folder that's in. It takes about
  70 MB: the installer's files, and the CD's two bundles in `ROGUE/DATA/`,
  where the CD has them.
- **From an install:** it doesn't have those two bundles, so *Add
  Game...* asks for the CD (*Discs Needed*) unless they're in the
  install's folder, in a copy of the CD in it or beside it, or in one the
  setting `cdpath` names.
- **To play:** make a pilot with *create*, then *start*. The keys, and what
  the mouse and a controller do, are the pilot's own, changed in the
  game's *settings* ([controls.md](systems/controls.md#a-new-pilots-setup)),
  or for every pilot in the launcher's *Game Controls*, which come first.
  Escape opens the menu in flight.
- **Its picture:** the launcher's options draw its 3D on the graphics
  card, larger and smoothed, fly it in widescreen, and set flight's frame
  rate ([widescreen.md](systems/widescreen.md)). The game's own *settings*
  have the size it flies at, 640 by 480 to begin with.
- **Force feedback:** the game's own, as a pad's rumble or a wheel's
  motor, for a pilot who has it on in the game's *Controls* menu. New ones
  do; one made before Reluva had it doesn't. *Force Feedback* in the
  launcher's options turns it off
  ([force-feedback.md](systems/force-feedback.md)).
- **To look at its files:** `reluva-viewer` with the game's name or its
  folder. Left and Right go through what a page has:

| Page | More keys |
|---|---|
| *Models* | A, D, W, S turn it; + and - go nearer and away; T, textures; P, its points |
| *Landscapes* | The same; O, the level's objects and paths |
| *Pictures*, *Sprites*, *Textures*, *Landscape Textures* | Up and Down, more of the file; B, the background |
| *Movies* | Space plays; N, the next picture |
| *Text* | Up and Down; L, the language |
| *Songs* | |
| *Samples*, *Speech*, *Front End Sounds* | Space plays and stops |

## This folder

| Page | What's in it |
|---|---|
| This page | The release, the CD and the files |
| [PLAN.md](PLAN.md) | The goal, native or hosted, the phases, the decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
| [formats/](formats/) | The two containers: [data-dat.md](formats/data-dat.md), [bundle.md](formats/bundle.md) |
| | Pictures: [picture.md](formats/picture.md), [sprites.md](formats/sprites.md), [bm.md](formats/bm.md); [text](formats/txt.md) |
| | 3D: [hob.md](formats/hob.md), [hmt.md](formats/hmt.md), [motion.md](formats/motion.md), [landscape.md](formats/landscape.md) |
| | Sound: [snd.md](formats/snd.md), [sng.md](formats/sng.md), [speech.md](formats/speech.md) |
| | Missions: [dat.md](formats/dat.md), [gvm.md](formats/gvm.md), [dem.md](formats/dem.md) |
| | Force feedback: [force-effects.md](formats/force-effects.md) |
| | [other-files.md](formats/other-files.md): what isn't read, and why |
| [systems/hosting.md](systems/hosting.md) | The retail program run in the x86 emulator |
| [systems/controls.md](systems/controls.md) | The keyboard, the mouse and the controller, and what a new pilot gets |
| [systems/force-feedback.md](systems/force-feedback.md) | When the game shoves the stick, and what a pad gets of it |
| [systems/widescreen.md](systems/widescreen.md) | Its modes, what depends on 4:3, and flight by the frame |
| [research/](research/README.md) | Working notes: the first survey |
