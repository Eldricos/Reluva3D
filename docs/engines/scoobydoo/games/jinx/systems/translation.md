# Scooby-Doo! Jinx at the Sphinx: translations

> **Status:** done · **Code:** `src/engines/scoobydoo/translation.cpp`, `src/engines/scoobydoo/host/speech.cpp`, `src/engines/scoobydoo/host/game_process.cpp` (`hookSoundStarted`), `src/engines/scoobydoo/tools/play.cpp` (`-translation`) · **Checked against:** an import of the English GSP CD, played with a made-up pack · **Confidence:** confirmed

## Overview

The game speaks its lines and shows no words for them, and there is no
text in its files to translate: what it writes is in its pictures
(T45). So a pack translates it as subtitles, which Reluva draws over the
game's screen, as it does for Clue's butler
([subtitles](../../../../../common/translation.md)). The pack has a place
for each spoken sound, with no English to go by, since the words of a
sound aren't on file: a translator works from listening to it.

## How it works

- **Which sounds are spoken:** each of the two sounds files, `HD.MMA`
  and `cd/Mummy.MMA`, marks a sound that has lips to move with it
  ([mma.md](../formats/mma.md)). Those are the lines: 1,614 of the
  game's 1,812 sounds. The other 198 are effects and music, and are not
  listed.
- **When a sound starts:** the program starts every sound through one
  call, the sounds list's making of a stream (`0x41b320`, called from
  `0x41ae70`, from a sound's play at `0x41c587`). Its list is in ECX,
  with the list's file at `[ecx+0x5c]` and that file's number at
  `[file+0x43c]`, and the sound's entry is its second argument. The
  file's number is the one at `0x18` of the file: 10000 for `HD.MMA`, 0
  for `Mummy.MMA`. This was found by disassembly and by watching the
  call in runs (`play -watch`), where the sign-in's music and clicks
  and Fred's lines came through it with those numbers.

## In Reluva

- **The pack's places** (`spokenSounds`): one for each sound with lips,
  keyed by its file and its name, in lower case without its extension:
  `hd.mma/global_9501_1_shaggy`, `cd/mummy.mma/level_spooky`. Each is as
  long as the sound itself. The game names no speaker, so the lines
  have none. A mod's sounds file is read in place of the release's.
- **Shown** (`hookSoundStarted`, `startSpeech`): the call above is
  hooked: a jump to Reluva, which tells the subtitles which sound
  started on the program's clock, then the call's own first bytes and a
  jump back. A translated line shows from then for the sound's length.
  The game's screen is shown again every 100 ms while a line is up, so
  it comes and goes on time when the game draws nothing new.
- **Not cut short:** Reluva isn't told when a sound stops, so a line
  shows its whole length even if the player clicks on and the sound is
  cut off. Two lines heard at once are both shown.
- **Films:** the speech in the films (the opening and the endings) is in
  the films' own sound, which is not started this way, and has no
  subtitles yet.
- **Letters** (`typing`): the game's own bitmap fonts, `SignInScrollFont`
  and its lit copy, draw only the player's name on the Sign In screen,
  and the saved players' names. Their letter map has a to z, 0 to 9 and
  the space (`theLetterMap`, letters 6 to 42), the name editor
  (`0x44e6e0`) takes at most 10 letters and no space first or twice, and
  the screen's letter buttons are a picture. No words of the game are
  drawn with them, so there are none for a pack to change, and a pack's
  other letters can't be typed there; the check says so.
- **Measured:** the subtitles, by the shared check of the overlay
  (*Subtitles over a game* in
  [translation.md](../../../../../common/translation.md)): a word the
  band can't break and that runs past it is named. The overlay pages a
  line two rows at a time, so a line's length is never cut.
- **The play tool** (`reluva-tool scoobydoo play ... -translation <pack>
  [-subtitles off|on|speaker]`): plays with a pack's subtitles, prints
  each line as it comes up and goes, and draws them in its shots.

## Sources and checks

- **Unit tests** (`scoobydoo.unit.content`): only sounds with lips are
  listed, by their file's number, entry and key, as long as they are; a
  mod's sounds file is read over the release's; lists not in the form
  are refused; the adapter has no text, no table to fill, and its
  typing line.
- **With the game's files:** the `translation` step exports a pack
  (1,614 places, no other text), exports it again over itself and
  checks it. The `translation-play` step fills every place with its sound's
  name, plays the new game's first 120 s, and records each line as it
  comes and goes: `level_spooktacular` and `level_spooky` on the
  difficulty screen, and Fred's `storage_room_370b_2_fred` at the dig
  site, with the shot of it drawn over the scene
  ([TESTING.md](../TESTING.md)).
