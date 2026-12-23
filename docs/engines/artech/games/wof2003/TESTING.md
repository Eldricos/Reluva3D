# Wheel of Fortune 2003: testing

## Automated checks

### Unit tests

`tests/engines/artech/unit/`, a file per topic, each a suite
`artech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `artech.unit.detection` | Recognising Wheel of Fortune 2003 by its files' names as an unknown release; importing it from a CD laid out as the English one (an InstallShield 6 header, the program in a cabinet, the rest loose, one movie missing, which holds the import back), and recognising the import; the import without its movies needing the CD, planned as an install, the CD added to it (another folder refused, the same CD twice adding nothing); the CD with every movie complete; refusing a CD without its data and another game's cabinet |
| `artech.unit.controls` | Game Controls: the actions declared, each with defaults; the mouse, Escape, Enter, Up, a letter, Space and the right button passed on by default; Click and Enter rebound, their own inputs then not passed on; a stick moving the pointer as the mouse's movement and its button clicking; nothing moved by a stick held at the start; keys held let go when the focus goes |
| `artech.unit.formats` | Data archives: the header and table, entries unpacked from a file, other names and versions and cut tables refused; UAP sprites of kinds 6 and 5, their colours and alpha, and bad ones refused; puzzles: the board's rows, the solution, the category and the Bonus Question's answers |

### The basic engine test

`artech.engine` (`tests/engines/artech/engine.cpp`), without the
game's files: a small install of its own (two archives with a
background, sprites and a sound, and a puzzle file) recognised as an
unknown release, then the data viewer taken through its pages, a sound
played: its screens and sound against its record
(`data/engine-record.txt`). Then Verify Game Files on two copies of it
with the Bonus Round's puzzles, Vanna's archive and a movie added
(`test::checkVerifyGameFiles`): whole, they pass; without `Data/Vanna.dat`
and with `Data/menus.dat` overwritten, and without `Bonus.bin` and with
`Video/artech.avi` overwritten, each file is named and no other. And
Discs Needed's reason, for the install (no movies) and for a copy with
one movie of the 225, in the record.

The launcher's own tests (`gui.unit.library_maintenance`) take it
through its metadata, icon, name, documents, controls group and
capability reasons, with every other game.

### The game-files test

`artech.gamedata.<step>` (`tests/engines/artech/gamedata.cmake`), on
the game's own files: an import of the CD, its folder named by
`RELUVA_WOF2003` or the launcher's entry for it; skipped without one.
Each step runs `reluva-tool artech` and checks what it prints, and the
frames a run keeps, against a record
(`data/gamedata/english/<step>.txt`):

| Step | What it runs |
|---|---|
| `release` | `detect`: the English release |
| `archives` | `dat-list` on the three archives |
| `puzzles` | `puzzles` on `Regular.bin` and `Bonus.bin` |
| `movies` | `movies`: the 225 movies decoded |
| `start` | `run -fixed-clock 80000` for 40 seconds: the copyright screen, the intro movies and the main menu, a frame a second |
| `intro-click` | `run -fixed-clock 80000` for 12 seconds, a frame each 0.5: a click 4 s in, during Infogrames' movie, goes straight to the main menu, Artech's unplayed: its set by 5.4 s, the menu by about 9 |
| `intro-key` | `run -fixed-clock 80000` for 18 seconds, a frame each 0.5: Escape 11 s in, during Artech's movie, goes straight to the main menu: its set by 12.4 s |
| `opening` | `run -fixed-clock 80000` for 100 seconds, a frame each 1 from 60 s: the match's set-up, then `gameopen.avi` and Hawaii's movie played through, a click at 66 s and Escape at 80 s doing nothing; Vanna by 93 s |
| `options` | `run -fixed-clock 80000` for 54 seconds, a frame each second from 20 s: Options; RESPONSE TIME clicked to 20, 25, 10 and 15 seconds, SOUND to OFF, ON and OFF; RESET TO DEFAULTS, 15 and ON; Done and the main menu; nothing written to the save |
| `options-game` | `run -fixed-clock 80000` for 150 seconds, a frame each 2 from 20 s, its sound kept: 10 seconds and the sound off, then a Solo Game left alone; silent from its opening on, and its first turn lost at about 124 s, as at the 10 seconds a game gets when Options isn't opened |
| `help` | `run -fixed-clock 80000` for 100 seconds, a frame each 1.5 from 30 s: Help; Next through its 13 pages and round to Rules; Back twice, round to The Wheel; Done; Help again, on Rules, and Next to The Wheel (continued), its page number kept; Done |
| `exit` | `run -fixed-clock 80000` for 215 seconds, a frame each 2 from 24 s, and its sound: Exit, NO, back to the menu; Exit, YES; the closing movies and the credits, to the program's own end at about 207.7 s, exit code 0 |
| `exit-key` | `run -fixed-clock 80000` for 70 seconds, a frame a second from 34 s: Exit, YES, and Escape during Vanna's goodbye; the movies play on, and the credits end as they come up, the program at about 57 s |
| `exit-up` | `run -fixed-clock 80000` for 100 seconds, a frame each 2 from 50 s: Exit, NO, Exit, YES, and Up held from 60 s for 50 seconds: the credits roll fast, and the program ends at about 89 s |
| `scores` | Four runs, each from the save the last left: `solo`'s game, tom's $22,050 kept; Career Statistics, its 5-round list showing him; a Solo Game for "tom" set up again, to 75 seconds; Career Statistics, the list empty. Their frames from about 26 s (the game's from 590 s), and each `wheel.ini` |
| `match` | `run -fixed-clock 80000` for 1,315 seconds, a frame each 10: a 5-round Normal Game against two computer players. Round 1: Tom spins $500 (N), buys an A, $500 (S), then Free Spin (L); his clock runs out, YES takes the free spin, and he solves. Round 2: three spins and letters, an O bought, solved, aimed at a Fill in the number puzzle for round 3. Round 3, the Jackpot round: the Jackpot wedge (N), solved, the jackpot paid; the Bonus Question, answered right. Round 4: the top value, $5,000 (T), an O bought, the Prize (P), solved, the prize paid. Round 5: a computer player on Bankrupt; Tom spins $400 (M) and solves. The Bonus Round won (JUNKYARD), back at the main menu; and the records it keeps in `wheel.ini` ([play.md](systems/play.md)) |
| `solo` | `run -fixed-clock 80000` for 620 seconds, a frame each 6: a Solo Game, the 5-round game; Tom solves round 1 and round 2 (Next line please) at once and answers the Bonus Question right (B), $4,000; in round 3, the Jackpot round, he spins $600 (D) and solves, $5,200; in round 4, $300 (G), solved, $5,800; round 5 solved at once, $6,300. The Bonus Round (ISLAND) won, the riverboat's $15,750; WINNER with $22,050, the main menu, `wheel.ini` |
| `solo-quit` | `run -fixed-clock 80000` for 360 seconds, a frame each 2 from 296 s: `solo`'s game to round 3, $4,000 won, $1,200 in the round from a spin and a D, then Escape, QUIT GAME and YES; the main menu by 330 s, and `wheel.ini` with the game completed and its $4,000, the round's $1,200 lost |
| `solo-out` | `run -fixed-clock 80000` for 376 seconds, a frame each 5: the same Solo Game set up and then left alone; each turn's clock runs out and takes a FREE token, and with the eleventh the game ends in round 1: WINNER with $0, the main menu, `wheel.ini` |
| `career` | `run -fixed-clock 80000` for 68 seconds, a frame each 1.5 from 24 s, from a `wheel.ini` written with twelve players: Career Statistics, opening on the 15-minute game's list; the right arrow through the other five lengths, each list its players by winnings; in the 5-round game's twelve, the scroll bar down to the last row and up one; round to Short 10 and the 15-minute game, and BACK to the main menu |
| `exam` | `run -fixed-clock 80000` for 110 seconds, a frame each 2 from 24 s: the Contestant Exam, its title and 5:00 clock; pages 1 to 3 typed in, page 4 left blank, Done at 4:09; 12 right, the fewest that pass: Vanna beside the address panel, then the main menu |
| `exam-fail` | `run -fixed-clock 80000` for 102 seconds, a frame each 2 from 24 s: the same, with BETTER HOMES AND GARDENS' last letter wrong (GARDEXS); 11 right, failed: Vanna alone, then the main menu |
| `exam-timeout` | `run -fixed-clock 80000` for 350 seconds, a frame each 4 from 24 s: the same 12 typed in, Done not clicked; the clock runs out to 0:00 at about 328 s, and the exam is passed as with Done: Vanna beside the address panel, then the main menu |
| `exam-intro` | `run -fixed-clock 80000` for 44 seconds, a frame each 2 from 24 s, its sound kept: the Contestant Exam's title, and over it Charlie's introduction, `menus.dat`'s entry 1862, from about 29.3 s; at its end the 5:00 clock |
| `place-list` | `run -fixed-clock 80000` for 76 seconds, a frame each second from 50, from a `wheel.ini` with a game in each place but Great Outdoors: a Solo Game's set-up, the place's right arrow clicked ten times, all ten shown |
| `place-outdoors` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in Great Outdoors (from the same `wheel.ini`, right once), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-orient` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in Orient Escape (right once), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-adventure` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in Ultimate Adventure (right twice), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-retro` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in 70's Retro (right 3 times), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-europe` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in European Vacation (right 4 times), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-cars` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in Fast Cars (right 5 times), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-vegas` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in Las Vegas (left 3 times), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-orleans` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in New Orleans (left twice), ended by its free spins, counted in that place's number in `wheel.ini` |
| `place-winter` | `run -fixed-clock 80000` for 400 seconds, a frame each 10: `solo-out`'s Solo Game in Winter Sports (left once), ended by its free spins, counted in that place's number in `wheel.ini` |
| `tournament` | `run -fixed-clock 80000` for 1,470 seconds, a frame each 6, from a `wheel.ini` written with three past winners of $60,000 (ann, bob and cal): Tournament, the three picked, Hawaii; its movie; ann, bob, cal and ann solve rounds 1 to 4 at once, and the score screens show $500 each after round 3; in round 5 bob's and cal's clocks run out and ann solves. Round 6 goes round until the game's timer sounds; in the Hurry-up Round ($300) ann's R pays $600 and she solves. Her Bonus Round (WARDROBE) won, $15,000, its movie the train; WINNER with $17,100; `wheel.ini` with the three's games in the second length |
| `tournament-list` | `run -fixed-clock 80000` for 32 seconds, a frame a second from 26 s, from a `wheel.ini` with ann of 6 games, bob of 3 and 3, cal of 5 and dan of one with $60,000: Tournament, its first pick listing ann, bob and dan |
| `tournament-hurry` | `run -fixed-clock 80000` for 1,410 seconds, a frame each 2 from 1,276 s, its save as `tournament`'s: the Hurry-up Round played by all three, ann's Z passing the turn, bob's C and his solve left to time out, cal's R and her solve; ann's Bonus Round's opening the last frame |
| `tournament-lost` | `run -fixed-clock 80000` for 1,490 seconds, a frame each 10 from 1,390, from the same `wheel.ini`: the tournament again, ann's Bonus Round letters picked and no answer typed; WARDROBE shown, WINNER with $2,100, and `wheel.ini` keeping that |
| `ten-thousand` | `run -fixed-clock 80000` for 960 seconds, a frame each 10: the same game's set-up; Tom solves round 1 at once, which brings round 2 on early enough that his first spin lands on $10,000 (T), and he solves it; the score screen with his $11,000. Round 3, the Jackpot round: $300 (R), $300 (T), an A bought, then Bankrupt, his $650 lost; on his next turn he solves, and the score screen shows $11,500, the first two rounds' money kept. Round 4, a Who is it? puzzle: Tom solves at once, and answers the Bonus Question wrong (A); the score screen shows $12,000, the round's $500 and nothing for the answer. Round 5, a Slogan: solved at once, no Bonus Question. The Bonus Round lost (HE WON'T BUDGE, JUDGE given), back at the main menu; `wheel.ini` |
| `computer-ahead` | `run -fixed-clock 80000` for 1,035 seconds, a frame each 10: a 3 Round Normal Game, one person, tom; a computer player wins round 1, $2,100, and tom rounds 2 and 3, $1,000; the computer the winner, tom shown as WINNER, and no Bonus Round |
| `computer-solves` | `run -fixed-clock 80000` for 1,395 seconds, a frame each 10: the same game, round 3 left to the computers, the second solving it; COMPUTER named WINNER with $3,700, and no Bonus Round |
| `computer-tie` | `run -fixed-clock 80000` for 1,260 seconds, a frame each 10: the same game, tom making $1,600 in round 3 by three spins and two vowels, to tie the computer's $2,100; tom, the first of the two, the winner, and his Bonus Round won (FLOWER) |
| `two-people` | `run -fixed-clock 80000` for 610 seconds, a frame each 6: a 3 Round Normal Game for two people, ann and bob, and the computer; each person solving a round, ann two; her Bonus Round won; both people kept in `wheel.ini` |
| `three-people` | `run -fixed-clock 80000` for 520 seconds, a frame each 6: the same for three people, ann, bob and cal, no computer; each solving a round, all three on $500; ann, the first, taking the tie and winning her Bonus Round; all three kept in `wheel.ini` |
| `length-short` | `run -fixed-clock 80000` for 1,100 seconds, a frame each 10: a Normal Game of the Short 10 Minute Game (left once), one person, tom, left alone; its timer running out in round 2 (GETTING A GOOD NIGHT'S SLEEP), the Hurry-up Round played by the computers, one winning, no Bonus Round; `wheel.ini` counting the game in the first length |
| `length-extended` | `run -fixed-clock 80000` for 1,745 seconds, a frame each 10: the same in the Extended 20 Minute Game (right once), the timer running out in round 3 (TAKING AN AFTERNOON NAP); `wheel.ini` counting the game in the third length |
| `pause` | `run -fixed-clock 80000` for 262 seconds, a frame each 2 from 200: `length-short`'s game, Escape during a computer's turn opening the PAUSED screen at about 210 s, and RESUME GAME clicked at 240; the game going on, its timer put back as it was when paused |
| `pause-quit` | `run -fixed-clock 80000` for 262 seconds, a frame each 2 from 236: `pause`'s game, QUIT GAME at 240 and YES at 245; Vanna waving, the main menu by 253 s, and `wheel.ini` with the game completed in the first length |
| `pause-no` | `run -fixed-clock 80000` for 262 seconds, a frame each 2 from 236: the same, NO at 245; the game going on |
| `length-four` | `run -fixed-clock 80000` for 605 seconds, a frame each 6: `three-people`'s game in the 4 Round Game (left 3 times), ann solving round 4 (LEMON LIMES & ORANGES) and winning her Bonus Round (RING FINGER), $15,500; all three kept in the fifth length |

The runs are on the fixed clock
([hosting.md](systems/hosting.md#in-reluva)), so each repeats exactly;
on another system the maths library's last bit can make one go
differently with nothing wrong, so keep records of your own there
(`RELUVA_GAMEDATA_RECORDS`, [DEVELOPMENT.md](../../../../DEVELOPMENT.md#the-game-files-test-with-your-own-copy-of-the-game)).
Make them with `RELUVA_GAMEDATA_UPDATE=1`, and look at the frames
before you keep them.

### What the automated checks don't cover

Without the game's files, the game itself: the engine test starts it on
an install whose program can't run, and records that it says why. With
them, the intro movies are skipped with a click and with a key, and a
game's opening is shown not to skip; the Options are set, and a game
played with them; Help's pages are turned; Exit is answered NO and
YES, the closing run to the program's end, and cut short; what
`wheel.ini` keeps is read back by the next run; two matches go one way each
through the game: Tom spins 14
times, landing on dollar values and the top value, Free Spin, the
Jackpot, the Prize, $10,000 and Bankrupt; Normal Games for two people
and for three are played through, each solving, three ending level,
two a computer player ends ahead, and one it ends tied with the
person; the Short 10 and Extended 20 Minute Games are left to their
timers' Hurry-up Rounds, one paused and resumed, quit and not quit,
and a 4 Round Game
played to its Bonus Round; a Solo Game is played
through, and another left until its free spins run out, in each of the
ten places too, Great Outdoors opened by a save; a tournament is played
to its end, through the timer's Hurry-up Round, its Bonus Round won and,
in another, lost on time; Career
Statistics is shown, and the Contestant Exam passed with 12 right,
failed with 11, and passed again when its time runs out, its
introduction's sound kept; and their frames are compared
with the original only by hand (below). The shared
stand-ins it needed have their own tests (`common.unit.windows_media`,
`common.unit.gsm610`, `common.unit.windows`, `common.unit.indeo`). The readers on the game's own files, which the
tests can't hold: checked by hand with `reluva-tool artech` (below).

## A playthrough by hand

### The readers, on the game's files

On an imported game:

```bash
reluva-tool artech dat-extract <game>/Data/wheel.dat <output folder>
reluva-tool artech puzzles <game>/Regular.bin
reluva-tool artech movies <game>/Video
reluva-viewer <game>
```

Every entry of the three archives should come out without an error,
2,499 and 500 puzzles be listed, and all 225 movies decode with no
problems. In the viewer, the sprites should sit right over the
backgrounds they belong to.

### Its program, run

```bash
reluva-tool artech run <game> <save folder> -seconds 60 -frames <frames folder> -calls 20
```

It should run the 60 seconds without stopping, and the frames show the
copyright screen, then the Infogrames and Artech Studios movies, then
the main menu from about 14 seconds: Normal Game, Solo Game,
Tournament, Career Statistics, Contestant Exam. How soon depends on the
computer's load (up to 30 seconds), so the times below may need moving.

Into a game, with its sound:

```bash
reluva-tool artech run <game> <save folder> -seconds 130 -frames <frames folder> -sound <file.wav> -click 32 400 230 -click 42 232 337 -click 52 400 430 -key 62 t -key 63 o -key 64 m -key 66 enter -click 74 400 430
```

Normal Game, one player, the standard 15-minute game, "tom" as Player
1's name (drawn in Arial, or Liberation Sans), Hawaii; then the frames
should show the opening movie, Vanna, and the first puzzle's board with
its category and the player's name. The sound file should have the
menu's music and sound through the opening; her voice, listened for.

### The game

In Reluva, each against a recording of the original. Four recordings
of the original game on Windows were compared, frame by frame, with the
frames of Reluva's runs: a Standard game in the Disco theme, won with the
Bonus Round; one in Hawaii, the theme of the game-files test; one in the
winter theme and one in the Asian theme. What each item has been
compared on so far:

- [ ] The intro movies (Infogrames, Artech, the opening), each skipped
  with a click. The movies and the opening match; skipping isn't in the
  recordings. In Reluva: a click or a key in either intro movie goes
  to the main menu; the opening can't be skipped, as the code says.
- [ ] The main menu and its screens; the high scores. The main menu
  matches; its other screens and the high scores aren't compared yet.
  In Reluva: Options, and a game with them; Help's pages; Exit, its
  question, the closing and the program's end; Career
  Statistics, each length's list and its scroll bar; the Contestant
  Exam, passed, failed and run out of time.
- [ ] Setting up players: people and computer players. Not compared yet;
  after it, Vanna White's introduction over the set, a silhouette first,
  matches. In Reluva: one person and two computer players, two people
  and one, and three people, their names asked for in turn.
- [ ] A normal game: spinning, calling consonants, buying vowels,
  solving; Bankrupt, Lose a Turn, Free Spin, the Prize and $10,000
  wedges, the Jackpot. The board, the wheel, the score screen, solving,
  and Vanna in the flower ring at each round's start match. In Reluva's
  match: Tom spinning, calling consonants (typed), buying vowels, Free
  Spin (its tag, and YES taking it when his clock ran out), the
  Jackpot (paid with the puzzle), the top value, the Prize (its tag,
  the round's prize paid with the puzzle), and in the second match
  $10,000 (its tag, paid with the puzzle); computer players on Lose a
  Turn and Bankrupt; Tom on Bankrupt in the second match (the round's
  money lost, the rounds won kept); a Jackpot round.
- [ ] A Bonus Question after a puzzle of its categories. In the Hawaii
  recording, and in Reluva's match: the panel of three answers, the
  pointer lighting one, a click giving it, as in the recording; the
  right answer paid; in the second match a wrong one, paid nothing.
- [ ] The Bonus Round, won and lost, and the prize's movie. Won, with
  its prize's movie, matches; lost, in the second match, isn't in the
  recordings.
- [ ] Solo play, and a tournament. Not in the recordings. In Reluva: a
  Solo Game's set-up, its movie, five rounds with spins and a Bonus
  Question, the Bonus Round won, and a game ended by its free spins
  running out. A tournament's set-up from three
  past winners, its movie, six rounds, the Hurry-up Round when its
  timer runs out, and the Bonus Round won, and lost on time.
- [ ] Vanna's voice, the sound effects and the music. Not compared yet.
  In Reluva: the Contestant Exam's introduction found in a run's sound,
  as the archive holds it.
- [ ] The high scores kept after quitting and starting again. Not in
  the recordings. In Reluva: kept in `wheel.ini` and read back by the
  next run (`scores`), shown by Career Statistics; a tournament adds to
  its players' records; a name typed again for a Normal or Solo Game
  loses its record as the game starts, as the code says: to be checked
  against the original.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English CD | Linux | `reluva-tests artech` passes; `reluva-tool import` of a copy of the CD: 233 files, recognised as the English release, the program byte for byte the installed one; the install recognised as it too |
| December 2026 | English CD, imported | Linux | The readers, as above: 14,964 archive entries, 7,084 sprites, 2,999 puzzles; the 225 movies' 20,023 frames decoded the same as FFmpeg's, byte for byte; the viewer's pages looked at |
| December 2026 | English CD, imported | Linux | `reluva-tool artech run` for 60 seconds: the copyright screen, the two intro movies and the main menu in its frames, the menu at 14 seconds; `reluva-tests` passes |
| December 2026 | English CD, imported | Linux | `reluva-tool artech run` into a game, as above: its set-up, the name in Liberation Sans, the opening, Vanna and the board in its frames; music and sound in its sound file, not listened to; every GSM sound of `Vanna.dat` decoded as libgsm does; `reluva-tests` passes |
| December 2026 | English CD, imported | Linux | The engine, its input given at times: the set-up, the first puzzle, a spin to $600 and T called; not by hand |
| December 2026 | English CD, imported | Linux | The game-files test made and passed twice (`release`, `archives`, `puzzles`, `movies`, `start`, `match`): a 5-round Normal Game played through on the fixed clock, Tom winning $2,500 and the Bonus Round's $80,000, `wheel.ini` written with Tom's winnings; its frames looked at. Not against recordings of the original: none yet |
| December 2026 | English CD, imported | Linux | Against four recordings of the original: the intro movies, the main menu, Vanna's introduction, the board, the wheel, the score screen, solving, the Bonus Round won and its prize's movie match. Vanna's movies were drawn on a grey box: their transparency masks are now decoded, every mask of 167 movies the same as Intel's codec gives, and she's drawn over the set as in the recordings. The game-files records made again; `reluva-tests` passes |
| December 2026 | English CD, imported | Linux | The match extended and its record made again, then passed: Tom spins ($500, then Lose a Turn), calls N, buys an A, and solves five puzzles; round 5's puzzle, aimed at from the puzzle draw worked out in the code, brings a Bonus Question, answered A, as the Hawaii recording's player answered theirs, with a click; the Bonus Round (TOKYO) won, $85,750 in `wheel.ini`. Each puzzle drawn checked against a count of the calls to `rand()`. Its frames looked at |
| December 2026 | English CD, imported | Linux | The match given more of the wheel and its record made again, then passed: in round 5 Tom lands on Bankrupt ($1,100 lost), then on the Prize, and solving it pays the round's prize (skiing, $4,150); each landing aimed at from the wheel's table and the calls to `rand()` before the spin, and each where the count said. The Bonus Question kept (round 5, answered A); the Bonus Round now WINNERS, $26,600 in `wheel.ini`. Its frames looked at |
| December 2026 | English CD, imported | Linux | The match made again for Free Spin, then passed: rounds 1 to 4 replanned from the wheel's table and the calls to `rand()`, so that Tom lands on Free Spin and takes it, on the Jackpot and is paid it, on the top value and on the Prize; round 3's puzzle aimed at for the Bonus Question (FANTASIA ####, B). A computer player lands on Bankrupt. The Bonus Round's prize draw found to stop the program on its 11th prize; round 5 aimed away from it. $42,700 in `wheel.ini`. Its frames looked at |
| December 2026 | English CD, imported | Linux | A second match added, `ten-thousand`, and recorded, then passed: round 1 solved at once, so that Tom's first spin of round 2 is the call to `rand()` that lands on the $10,000 wedge; T, solved, $10,500 for the round. Its frames looked at |
| December 2026 | English CD, imported | Linux | `ten-thousand` extended into round 3 and recorded again, then passed: Tom's fourth spin, held past the clock to the next pick, lands on Bankrupt with $650; he solves on his next turn, and the score screen shows $11,500, rounds 1 and 2 kept. Its frames looked at |
| December 2026 | English CD, imported | Linux | `ten-thousand` extended into round 4 and recorded again, then passed: round 4's puzzle, drawn after 128 calls to `rand()`, is a Who is it? one; Tom solves it at once and answers the Bonus Question wrong, A; $12,000 on the score screen, nothing paid for the answer. Its frames looked at |
| December 2026 | English CD, imported | Linux | `ten-thousand` played to the game's end and recorded again, then passed: round 5, a Slogan, solved without a Bonus Question; the Bonus Round (HE WON'T BUDGE) lost with JUDGE, the answer shown, WINNER with $12,500, the main menu; $12,500 in `wheel.ini`. Its frames looked at |
| December 2026 | English CD, imported | Linux | A `solo` step added and recorded, then passed: a Solo Game set up (no count of people asked), its movie, Tom alone; rounds 1 and 2 drawn as in a Normal Game and solved, the Bonus Question answered right, $4,000 on the score screen. Its frames looked at |
| December 2026 | English CD, imported | Linux | A `tournament` step added and recorded, then passed: three past winners written into `wheel.ini` (the list takes more than 5 games or $50,000, from the code), picked, and their tournament played for three rounds, each player solving one; $500 each on the score screen. Its frames looked at |
| December 2026 | English CD, imported | Linux | `tournament` played to its end and recorded again, then passed: rounds 4 and 5 solved by ann, the timer's alarm in round 6 about 1,155 s after round 1 (12,000 counts of 96 ms, from the code), the Hurry-up Round solved, the Bonus Round won ($15,000, the train's movie), WINNER; `wheel.ini` with each player's game in the second length. Its frames looked at |
| December 2026 | English CD, imported | Linux | `solo` played to the game's end and recorded again, then passed: spins in rounds 3 and 4 ($600, $300), five rounds solved, the Bonus Round won, $22,050 in `wheel.ini`. A `solo-out` step added and recorded, then passed: the FREE tokens, 11, taken one a lost turn, and the game over with the last. Its frames looked at |
| December 2026 | English CD, imported | Linux | A `career` step added and recorded, then passed: Career Statistics from twelve players written into `wheel.ini`; the six lengths' lists in the file's order, each sorted by winnings and showing only those with a game of that length; the 5-round list scrolled. Its frames looked at |
| December 2026 | English CD, imported | Linux | `exam` and `exam-fail` steps added and recorded, then passed: the Contestant Exam's 16 puzzles typed in, 12 right passing and 11 failing, as the code's mark of 12 (0x4025f9) says; the pass's movie with the address to write to, the fail's without; nothing written to `wheel.ini`. Their frames looked at |
| December 2026 | English CD, imported | Linux | An `exam-timeout` step added and recorded, then passed, with `exam` and `exam-fail` again: the exam's 300-second count (0x492518, from the code) run down to 0:00 with 12 right and no Done, its answers marked and passed. Its frames looked at |
| December 2026 | English CD, imported | Linux | An `exam-intro` step added, the first to keep a run's sound, and recorded, then passed: the exam's introduction, sound 0x20746, is `menus.dat`'s entry 1862, found in the run's sound sample for sample at 29.3 s, a man's voice by its pitch; the exam's clock starts at its end. Its frames looked at |
| December 2026 | English CD, imported | Linux | `intro-click`, `intro-key` and `opening` steps added and recorded, then passed: a click or Escape in either intro movie goes to the main menu, as the code's handler (0x40dd70) says; `gameopen.avi` and the place's movie, waited on to their end (0x435770), not skipped. Their frames looked at |
| December 2026 | English CD, imported | Linux | `options` and `options-game` steps added and recorded, then passed: the Options screen's values; a response time of 10 seconds losing a turn 6 seconds sooner, and the sound off silencing the game, as the code that takes them at a game's start says (0x411169). Their frames, and the sound, looked at |
| December 2026 | English CD, imported | Linux | A `help` step added and recorded, then passed: Help's 13 pages turned both ways and round, as the code's page number (0x4a1f84) says, and that number kept when Help is opened again. Its frames looked at |
| December 2026 | English CD, imported | Linux | `exit` and `exit-key` steps added and recorded, then passed: Exit's question answered NO and YES, as its screen's code (0x40cc30) says; the closing's movies and credits (0x403fc0, 0x404290), and the program ending by itself, exit code 0, by the window's message 0x1500 (0x44f316); a key in the movies ending the credits as they start. Their frames, and the sound, looked at |
| December 2026 | English CD, imported | Linux | A `scores` step added and recorded, then passed, with `solo` and `solo-out` again, their input shared with it: a save written by one run read by the next, Career Statistics showing tom's $22,050, and that record written over by the next game for "tom" as it starts (0x4110a6, 0x410480), as the code says. Its frames, and each `wheel.ini`, looked at |
| December 2026 | English CD, imported | Linux | A `two-people` step added and recorded, then passed: two people set up (0x416740, 0x411a63), the rounds starting on each player in turn, each person solving, the leader's Bonus Round won, and both kept in `wheel.ini`. Its frames looked at |
| December 2026 | English CD, imported | Linux | A `three-people` step added and recorded, then passed: three people and no computer, the rounds starting on each in turn, a three-way tie at the end taken by the first, as the code's choice of winner says (0x41ece8), and her Bonus Round won. Its frames looked at |
| December 2026 | English CD, imported | Linux | A `computer-ahead` step added and recorded, then passed: a computer player ending ahead of the one person, the person named winner as the code's choice among the people says (0x41ece8), and no Bonus Round played. Its frames looked at |
| December 2026 | English CD, imported | Linux | What skips the Bonus Round found: `computer-ahead` and `two-people` run again with a watch on the program's variables (a change to `run` not kept), the computer chosen as winner from all three seats (0x41ece8), its win marked (0x4a5230) and the Bonus Round's handler passed over (0x4185b1), and tom put in the winner's place (0x4086b4) |
| December 2026 | English CD, imported | Linux | A `computer-tie` step added and recorded, then passed: round 3's spins planned from the count of calls to `rand()` (a change to `run` not kept) for a tie on $2,100 with a computer player, the person the winner as the code's first with the most says (0x41ece8), and the Bonus Round played and won. Its frames looked at |
| December 2026 | English CD, imported | Linux | Who a computer player's win names found: `computer-ahead` and a game with round 3 left to the computers run with a watch on 0x4a53b0 (a change to `run` not kept), which followed each turn; a `computer-solves` step added and recorded, then passed, its WINNER box naming the computer player that solved. Its frames looked at |
| December 2026 | English CD, imported | Linux | A `tournament-lost` step added and recorded, then passed, the tournament's input shared with `tournament`, which passed again: the Bonus Round's answer left untyped, the board waiting about 40 seconds before showing it. Its frames looked at |
| December 2026 | English CD, imported | Linux | The places: `place-list` and nine `place-*` steps added and recorded, then passed, and `solo-out` again, its set-up shared with them: the place screen's order, Great Outdoors hidden until each other place has a game (0x411620), and each place's game counted in its own number of `[Themes Played]`. Their frames looked at |
| December 2026 | English CD, imported | Linux | The other game lengths: `length-short`, `length-extended` and `length-four` steps added and recorded, then passed. The two timed games run again with a watch on the timer's flag (a change to `run` not kept): the timer started with round 1 (0x4186e3), its end setting the Hurry-up Round (0x419bd8) for the next turn (0x41fb25), 1,440 seconds on in the Extended 20, about 584 in the Short 10; the 4 Round Game's Bonus Round after round 4 (0x41b64b). Their frames looked at |
| December 2026 | English CD, imported | Linux | Why the Short 10's Hurry-up Round was set 8 seconds late: `length-short`'s game run again with `run` changed to report the timer's count, the event queue, the threads and the event thread's stack (not kept). The count ran out on time, and its event waited in the queue while the thread finished a computer player's turn start (0x41fac0), which waits for its movies and sounds (0x435770) |
| December 2026 | English CD, imported | Linux | Why the 15-minute game's timer runs 19.2 minutes: its 12,000 counts are the game's tenths of a second, as the turn's times are (0x411169, 0x422a33), so 20 minutes, each 96 ms. A `pause` step added and recorded, then passed, after a run with `run` changed (not kept) to report the count: Escape opening the PAUSED screen (0x4182fc), and RESUME GAME putting the timer's count back (0x40bfe0, 0x40c999). Its frames looked at |
| December 2026 | English CD, imported | Linux | `pause-quit` and `pause-no` steps added and recorded, then passed, and `pause` again, its input shared with them: QUIT GAME's question (0x40c323), YES ending the game (0x40c410, 0x418313) and counting it in `wheel.ini`, NO going back to it (0x40c469). Their frames looked at |
| December 2026 | English CD, imported | Linux | Why the PAUSED screen shows 10 seconds: `run` changed to report the response time's values and the turn's clock, and a Solo Game run with Options not opened, opened, and clicked round to 15, 25 and 10. The game's index starts at 0, not 1, and is set only as Options draws it (0x4174e6), so a game started without Options gets 100 tenths, 10 seconds (0x411169), as the PAUSED screen shows; its first turn's clock loaded 50, 100 and 200 at 10, 15 and 25. The change to `run` not kept |
| December 2026 | English CD, imported | Linux | `solo-quit` step added and recorded, then passed, and `solo` again, its first two rounds' input shared with it: a game quit from the PAUSED screen after $4,000 was won keeps it in `wheel.ini`, counted as completed. Its frames looked at |
| December 2026 | English CD, imported | Linux | Items 10 to 15 of the list left. Read in the code, with `run` changed to report values in runs not kept: the computer players' choice and letters (0x401050, 0x401810, 0x4018a0), the place's animations picked while a turn waits (0x40b6d0), the Bonus Question's categories and $3,000 (0x41f856, 0x418dad), the solve's clock (0x4a5450 and 250), the timed games' three counts (0x4186c4). `solo-quit` changed to quit with $1,200 in the round, recorded and passed; `tournament-hurry` added and recorded, and `tournament` and `tournament-lost` passed again, their input shared with it. Frames looked at |
| December 2026 | English CD, imported | Linux | Items 16 to 20 of the list left. `tournament-list` and `exit-up` steps added and recorded, then passed: the list by games played, over 5 and summed over lengths; `run` given `-hold`, to keep a key down, and Up seen to speed the credits. Read in the code: the exam's 0.96-second tick, the goodbye by `rand()`, the unused font table, and the first Indeo block's fields, tried on Intel's codec. In runs changed to report them (not kept): only Arial drawn and added, `vfb087.avi` played, and the block sent with 0 at 0x28 |
| December 2026 | English CD, imported | Linux | Items 21 to 24 of the list left, read in the code and checked on every file: an entry named by its archive's number (1 to 3, as opened) and its own; the sequences' parts and their lengths, every one of the 1,220 walked to its end, each bitmap's and sound's entry a sprite or a wave; the sprites' palette from offset 16 for every kind, the colours stored times alpha (none of 653,962 above it), so `decodeUap` now divides it out; the puzzle files' 42-byte header and the record length in it, the parser following it, `puzzles` and `archives` passed again; ten of Vanna's category lines matched to their names by a speech recogniser |
| December 2026 | English CD, imported | Linux, `reluva` on a virtual display (Xvfb) | The window's focus taken away for 20 seconds during the first intro movie, and given back: the program held, its movies taking 12 seconds to the main menu as with the focus left alone ([hosting.md](systems/hosting.md#in-reluva)); the window black while away |
| December 2026 | English CD, imported | Linux, `reluva` on a virtual display (Xvfb) | Game Controls' defaults and a binding: Escape during the intro movies going to the main menu within 3 seconds; with Skip or Pause bound to Q in the game's settings, Escape doing nothing and Q the same. No controller was at hand: a stick's pointer and button are `artech.unit.controls`' |
| December 2026 | English CD, imported, and the install from it | Linux | Discs Needed: a copy of the import without `Video/` run on a fixed clock, twice, through `solo-out`'s Solo Game: each movie's "Video Warning" answered, the game played to its end, WINNER from about 250 seconds to 400, a click, Escape and Enter doing nothing, and no game kept in `wheel.ini` ([game-files.md](systems/game-files.md#in-reluva)). `reluva-tool artech verify` on the import (231 files whole, no CD needed) and on the install (its 6 files whole, the CD needed); `reluva-tool import` on the install, its 8 files, waiting for the CD. The `release` step's record has Verify Game Files' answer |
| December 2026 | English CD, imported | Linux, `reluva` on a virtual display (Xvfb, with openbox for fullscreen), sound to SDL's dummy driver | Checks by hand: the launcher lists the game with its details (Playable, Artech Studios, Infogrames Interactive, Game show); its icon was blank, the 16-colour one in `Wheel3.exe` taken, and is the 256-colour wheel once the launcher passes over a wholly transparent picture. Start from the launcher; F12 saved the Artech logo, 1066 by 800, in the game's `screenshots/`; Alt+Enter on the main menu filled the 1280 by 1024 screen, the picture 1280 by 960 between bars, and again brought back the 1280 by 800 window; Ctrl+F5 asked first ("A game being played will be lost"), and Return to launcher went back, the game's Last Played and 48 seconds played recorded. Not checked: a controller, the sound's volume, Locate Game and Add Game's Discs Needed through the launcher's own windows |
