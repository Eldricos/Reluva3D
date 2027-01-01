# Platformer: the engine's words in other languages (`lang/<code>.txt`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/words.cpp`, `src/engines/platformer/frontend/game.cpp` · **Checked on:** the unit tests' and the engine test's files · **Confidence:** Reluva's own

## Overview

The words the engine shows of its own (its menus, Options, the status
window, Level Done, its messages and prompts, the Controls page, the
saved games' lines and the score box's two players) in another
language, or English changed. Each is a file in the game's `lang/`
folder, named by the language's code: `lang/fr.txt`, `lang/pt-br.txt`.
A code is up to 16 letters, digits, `-` and `_`, read in lower case.
English is built into the engine; `lang/en.txt` changes its words for
the game.

What the game says of its own is the game's, in its own words, and
isn't in these files: game.ini's title, author and goal name, the levels'
names, the signs, `story.txt`, `ending.txt`. The level editor is in
English. The names of keys and buttons on the Controls page ("Left
Ctrl", "Pad A", "Stick Left") are English too, as the launcher names
them, but for "Not Bound".

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)): comment lines (`#`
or `;` first), then one `[words]` section of `key = words` lines, both
sides trimmed. `language` is the language's own name, as Options shows
it.

```ini
# Skyseed Valley's French
[words]
language = Français
menu.main = Menu principal
menu.new_game = Nouvelle partie
status.in = Dans {level}
died.title = Vous n'avez pas passé {level}
```

A placeholder is a name in braces, of lower-case letters, digits and
`_`, where the engine puts a value: a level's name, a score. A
translation has the same placeholders as the English, each as often, in
any order. A brace that isn't around such a name is a brace.

`reluva-tool platformer export-words <file.txt>` writes every key with
its English, as a file to translate, each with its room before it.

## Behaviour

A game's words in a language are put together, each key from the last
of these that has it:

1. the engine's English, built in;
2. the game's `lang/en.txt`;
3. the engine's own translation into the language, where it carries one
   (it carries none yet);
4. the game's `lang/<code>.txt`.

So a file needn't have every key: what it leaves out is English, or
the game's English. A line is left out, its key's words staying as they
were, when its key isn't one of the engine's, its placeholders aren't
the English ones, it has no words, or it isn't a `key = words` line; a
section other than `[words]` is left out. A key given twice has its
last. A file that can't be split into sections (a line before the
first, other than a comment), of over a megabyte, or that can't be read
is left out whole, and isn't offered as a language. Each of these is
written to the log as the language is chosen, and Check says it.

Options lists English first, then the languages by code, by the names
their files give them (by their code where a file gives none): only
when the game has one other than English is Language in Options at all.
The choice is kept in `settings.ini`'s `language`
([sav.md](sav.md#settingsini)), and the menus shown are said again in it
at once.

The engine's font draws the Latin alphabet with Western European
accents (`src/graphics/font.h`); a character it hasn't is drawn as the
letter without its accent, a curly quote or dash as a straight one, and
anything else as `?`, so that what's missing is seen. Menus and windows
are as wide as their words, counted in characters, up to the screen's
width; the status window's and Level Done's labels make a column as wide
as the widest; the Controls page's actions as wide as the longest; and
messages wrap. Words wider than their place run past its edge.

Check ([objects.md](../systems/objects.md#checking-a-game)) says, of each
file: what's left out, as above; a file in `lang/` named so that it
isn't used; words with characters the font hasn't, each with what's
drawn for it; and words too long for their place, counted without their
placeholders against the room in the table below, which is for the
320-pixel screen with room left for the placeholders' values. Words
that wrap fit at any length.

The words are only drawn: no tick of a level, nor anything kept in a
saved game, depends on them, so a game plays the same in any language.
The high-score name given when none is typed (`name.player`) is the one
exception that's kept, in `scores.txt`, as it would be typed.

### Every key

| Key | English | Room |
|---|---|---|
| `language` | English | 16 |
| `title.by` | by {author} | 20 |
| `title.press_key` | Press a Key | 53 |
| `title.demo` | Demo | 53 |
| `menu.main` | Main Menu | 48 |
| `menu.resume` | Return to Game | 45 |
| `menu.new_game` | New Game | 45 |
| `menu.load` | Load Game | 45 |
| `menu.save` | Save Game | 45 |
| `menu.options` | Options | 45 |
| `menu.controls` | Controls | 45 |
| `menu.story` | Story | 45 |
| `menu.scores` | High Scores | 45 |
| `menu.editor` | Level Editor | 45 |
| `menu.end_game` | End Game | 45 |
| `menu.quit` | Quit | 45 |
| `menu.players` | How Many Players? | 48 |
| `menu.one_player` | One Player | 45 |
| `menu.two_players` | Two Players | 45 |
| `menu.difficulty` | Choose a Difficulty | 48 |
| `menu.episode` | Choose an Episode | 48 |
| `episode.finished` | Finished | 12 |
| `episode.locked` | Locked | 12 |
| `episode.needs` | Finish {episode} first. | wraps |
| `menu.no` | No | 45 |
| `menu.yes` | Yes | 45 |
| `confirm.end` | End This Game? | 48 |
| `confirm.quit` | Quit the Game? | 48 |
| `confirm.load_over` | Load It and End This Game? | 48 |
| `confirm.save_over` | Save Over This Saved Game? | 48 |
| `died.title` | You didn't make it past {level} | 30 |
| `died.try_again` | Try Again | 45 |
| `died.to_map` | Back to the Map | 45 |
| `slots.empty` | Empty | 27 |
| `slots.saved_game` | Saved Game | 16 |
| `save.summary` | {place}, {difficulty}, score {score} | 25 |
| `save.summary_two` | {place}, {difficulty}, 2 players, score {score} | 25 |
| `save.in_episode` | {episode}, {summary} | 4 |
| `skill.easy` | Easy | 12 |
| `skill.normal` | Normal | 12 |
| `skill.hard` | Hard | 12 |
| `options.item` | {name}: {value} | 4 |
| `options.sound` | Sound | 25 |
| `options.music` | Music | 25 |
| `options.sound_effects` | Sound Effects | 25 |
| `options.score_box` | Score Box | 25 |
| `options.speed` | Game Speed | 25 |
| `options.endless` | Lives Never Run Out | 25 |
| `options.key_symbols` | Key Symbols | 25 |
| `options.fades` | Screen Fades | 25 |
| `options.shake` | Screen Shake | 25 |
| `options.timer` | Level Timer | 25 |
| `options.effects` | Weather and Dark | 25 |
| `options.language` | Language | 25 |
| `options.on` | On | 16 |
| `options.off` | Off | 16 |
| `options.reduced` | Reduced | 16 |
| `options.sound_card` | Sound Card | 16 |
| `options.pc_speaker` | PC Speaker | 16 |
| `options.percent` | {percent}% | 12 |
| `message.more` | ({page} of {pages}: a key reads on) | 40 |
| `message.cant_load` | That saved game can't be loaded. | wraps |
| `message.saved` | Game saved. | wraps |
| `message.not_saved` | The game couldn't be saved. | wraps |
| `message.in_wall` | The game can't be saved with a player inside a wall: they would be stuck there. | wraps |
| `message.first_level` | This game's first level, {level}, can't be read. | wraps |
| `message.no_level` | The level {level} can't be read. | wraps |
| `message.no_map` | The map {map} can't be read. | wraps |
| `message.changed` | This level has been changed since the game was saved, so it starts again from its beginning. | wraps |
| `message.assisted_won` | Well done! Lives Never Run Out kept this game going, so its score of {score} isn't put in the high scores. | wraps |
| `message.assisted_lost` | Game over. Lives Never Run Out kept this game going, so its score of {score} isn't put in the high scores. | wraps |
| `message.cheated_won` | Well done! Cheats were used in this game, so its score of {score} isn't put in the high scores. | wraps |
| `message.cheated_lost` | Game over. Cheats were used in this game, so its score of {score} isn't put in the high scores. | wraps |
| `message.game_over` | Game Over | wraps |
| `cheat.supplies` | Cheat: full shots and a key of each colour | 53 |
| `cheat.lives` | Cheat: {lives} more lives | 53 |
| `cheat.skip` | Cheat: level skipped | 53 |
| `debug.god` | God Mode: {value} | 53 |
| `debug.no_clip` | No-Clip: {value} | 53 |
| `debug.no_clip_wall` | No-Clip stays on inside a wall | 53 |
| `debug.boxes` | Collision Boxes: {value} | 53 |
| `debug.give` | Every key, full shots and every ability | 53 |
| `debug.levels` | Go to a Level | 48 |
| `prompt.save_name` | Name the saved game: | 48 |
| `prompt.score_won` | Well done! Your name for the high scores: | 48 |
| `prompt.score_lost` | Game over. Your name for the high scores: | 48 |
| `prompt.scores_won` | Well done! Your names for the high scores: | 48 |
| `prompt.scores_lost` | Game over. Your names for the high scores: | 48 |
| `name.player` | Player | 16 |
| `scores.episode` | High Scores: {episode} | 30 |
| `scores.episodes` | (left and right: the other episodes) | 40 |
| `ending.title` | The End | 48 |
| `ending.done` | Well done: you have finished {title}! | wraps |
| `text.pages_more` | (page {page} of {pages}, up and down to read on) | 40 |
| `text.pages` | (page {page} of {pages}) | 40 |
| `text.pages_short` | ({page} of {pages}) | 14 |
| `text.lines_more` | ({line} of {lines}: up and down to read on) | 40 |
| `card.entering` | Entering | 48 |
| `card.back_in` | Back in | 48 |
| `entrance.done` | Done | 12 |
| `status.title` | Status | 48 |
| `status.in` | In {level} | 30 |
| `status.on_map` | On the map: {level} | 30 |
| `label.score` | Score | 16 |
| `label.extra_life` | Extra life | 16 |
| `label.lives` | Lives | 16 |
| `label.shots` | Shots | 16 |
| `label.drops` | Drops | 16 |
| `label.keys` | Keys | 16 |
| `label.abilities` | Abilities | 16 |
| `label.secrets` | Secrets | 16 |
| `label.time` | Time | 16 |
| `label.best` | Best | 16 |
| `label.difficulty` | Difficulty | 16 |
| `label.player` | Player {player} | 15 |
| `label.players` | Players | 16 |
| `label.items` | Items | 16 |
| `label.bonus` | Bonus | 16 |
| `value.of` | {count} of {total} | 14 |
| `label.health` | Health | 16 |
| `label.health_of` | Health {player} | 16 |
| `label.boost` | Boost | 16 |
| `value.unlimited` | Unlimited | 14 |
| `value.boost` | {boost}, {seconds} s | 30 |
| `boost.invincible` | invincible | 14 |
| `boost.jump` | high jump | 14 |
| `boost.speed` | speed | 14 |
| `boost.points` | double points | 14 |
| `label.letters` | Letters | 16 |
| `value.letters_broken` | {letters}, out of order | 30 |
| `value.letters_spelt` | {letters}, spelt | 30 |
| `status.playing` | Playing | 30 |
| `status.out_checkpoint` | Out, back at a checkpoint | 30 |
| `status.out_life` | Out, back with a life | 30 |
| `status.two` | Two | 30 |
| `colour.red` | red | 6 |
| `colour.blue` | blue | 6 |
| `colour.green` | green | 6 |
| `colour.yellow` | yellow | 6 |
| `ability.swim` | swim | 5 |
| `ability.pogo` | pogo | 5 |
| `ability.shoot` | shoot | 5 |
| `ability.none` | none | 19 |
| `tally.title` | Level Done | 48 |
| `tally.new_best` | New Best | 16 |
| `hud.player1` | 1UP | 6 |
| `hud.player2` | 2UP | 6 |
| `controls.playing` | Playing | 48 |
| `controls.player2` | Player 2, in a Two-Player Game | 48 |
| `controls.menus` | In the Menus | 48 |
| `controls.not_bound` | Not Bound | 24 |
| `control.left` | Walk Left | 20 |
| `control.right` | Walk Right | 20 |
| `control.up` | Look Up and Use | 20 |
| `control.down` | Look Down | 20 |
| `control.jump` | Jump | 20 |
| `control.pogo` | Pogo Stick | 20 |
| `control.shoot` | Shoot | 20 |
| `control.weapon` | Next Weapon | 20 |
| `control.item` | Use Item | 20 |
| `control.next_item` | Next Item | 20 |
| `control.status` | Status Window | 20 |
| `control.menu` | Main Menu | 20 |
| `control.menu_up` | Up | 20 |
| `control.menu_down` | Down | 20 |
| `control.menu_left` | Left | 20 |
| `control.menu_right` | Right | 20 |
| `control.accept` | Choose | 20 |
| `control.back` | Back | 20 |

The room is in characters, without the placeholders; "wraps" fits at
any length.

## In Reluva

`wordSpecs` (the keys, English and rooms), `Words` (`read`, `say`),
`gameLanguages`, `loadWords`, `languageProblems` and `englishWordsFile`
(`src/engines/platformer/formats/words.cpp`); `Game` loads the words as
a game opens and when Options changes them, and says everything in them
(`src/engines/platformer/frontend/game.cpp`); `drawScoreBox`
(`src/engines/platformer/render/view.cpp`) and `progressSummary`
(`src/engines/platformer/formats/save.cpp`) take them too; Check's
problems come from `checkGameFolder`
(`src/engines/platformer/game/objects.cpp`); `font::drawnAs`
(`src/graphics/font.cpp`) says what the font draws for a character.

The format is the platformer's own. Reluva's launcher has no language
of its own to follow (its `language` for a game is the language of the
release it found), and `src/common` no translation code; this is kept in
the engine until another engine needs one, when the file and `Words`
can move to `src/common` as they are, the keys being each engine's.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.words` reads every key's
  English back from `export-words`' file, sees each fit its room and be
  drawn as it is; reads a test language with placeholders reordered, a
  key misspelt, placeholders missing and extra, a line with no `=`, a
  key twice and a section of another name, and a file with a line
  before its section; plays a game's `en.txt` under its other languages,
  its file over a test translation of the engine's own, one that can't
  be read, and files named so that they aren't used; sees Check name
  characters the font hasn't and words too long, and checkGameFolder
  have them; shortens a saved game's place as a language's line leaves
  room; and draws the score box's players in a language's words. The
  engine test (`language`) sees Language in Options only with a
  `lang/` file, chooses it, sees the menus, the status window (its
  labels' column as wide as a long label) and Level Done in it, English
  for what it leaves out and for a line with the wrong placeholders,
  and `settings.ini` with it and, back in English, without it. Every
  other test that reads the engine's words, and the engine record, are
  as they were in English.
