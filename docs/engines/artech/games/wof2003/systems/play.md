# Wheel of Fortune 2003: a game, as it plays

> **Status:** partial · **Code:** the game's own, run (`src/engines/artech/host/`) · **Checked against:** runs of the English release on the fixed clock, their frames looked at; the puzzle draw in `Wheel3.exe`'s code · **Confidence:** seen, not traced, unless marked

## Overview

What a Normal Game goes through and the input it takes, as runs of the
game's own program showed it: the set-up, the rounds, solving, the Question, and the Bonus Round; and how the puzzles are drawn.
Reluva doesn't rebuild any of it; the game's program does
it all. This is what the game-files test's match
([TESTING.md](../TESTING.md#the-game-files-test)) relies on, and what
its frames should show.

## How it works

### The set-up

From the main menu, Normal Game asks how many people play (one, here; for two or three,
see [Two or three people](#two-or-three-people)),
then the game's length: a choice cycled by the arrows either side of it,
at (250, 275) and (555, 275) on the 800 by 600 screen. Left from
Standard 15 Minute Game goes Short 10 Minute Game, 5 Round Game, then
4 Round Game; right from it, Extended 20 Minute Game first. Done
(400, 430) takes the one shown. Then each player's name, typed, Enter;
then the place (Hawaii; the others [below](#places)), Done. With one person, two computer players
make up the three. Then `Video\gameopen.avi` and the place's movie: the
program waits for each to end (0x40ad7f; a Solo Game's at 0x40ac2d;
0x435770 looks at no input) *(from the code)*, and a click and Escape
during them changed nothing.

### Places

The place screen shows a place's name between two arrows, at about
(250, 275) and (555, 275), over that place's set, and Done (400, 430)
takes the one shown. *(from the code)* The place is an index from 0 to 9
at 0x47b4d8, which starts at 6, Hawaii; an arrow adds or takes one,
round from 9 to 0 (0x411550). Each, by its arrows from Hawaii and by
the number a game there counted in `wheel.ini`'s `[Themes Played]`
([What it keeps](#what-it-keeps)):

| Index | Place | From Hawaii |
| --- | --- | --- |
| 0 | 70's Retro | right 3 |
| 1 | European Vacation | right 4 |
| 2 | Fast Cars | right 5 |
| 3 | Las Vegas | left 3 |
| 4 | New Orleans | left 2 |
| 5 | Winter Sports | left 1 |
| 6 | Hawaii | |
| 7 | Great Outdoors | right 1, once opened |
| 8 | Orient Escape | right 1 (2 once Great Outdoors is opened) |
| 9 | Ultimate Adventure | right 2 (3) |

Great Outdoors is hidden. An arrow onto 7 steps past it unless
`[Themes Played]` counts at least one game in each of the other nine
(0x411620, reading the line at 0x411650) *(from the code)*. From a save
of 1 in each but the eighth number, it came between Hawaii and Orient
Escape; from no save, Hawaii went straight to Orient Escape. A Solo
Game, left until its free spins ran out, was played in each place but
Hawaii; each counted one game in its own number, Great Outdoors' in
the eighth. The board stood in each place's set (Orient Escape's
temple, Las Vegas' sign, Winter Sports' snowman). The screen took the
arrows from about 53 seconds into those runs, 2 seconds apart; a click
at 50, as the screen came up, was lost.

### Two or three people

HOW MANY PLAYERS? offers 1, 2 and 3, at about (232, 337), (405, 340)
and (575, 340). The button sets the number of people (0x416740, kept at
0x4a1f5c and 0x4a5394), and the names are asked for one after another,
PLAYER 1, PLAYER 2, until there are that many (0x411a63); the computer
makes up the three *(from the code)*. With two, ann and bob, the scores
were ann's in red at the left, bob's in yellow in the middle and
COMPUTER's in blue at the right, and the rounds started on each in
turn: round 1 on ann, round 2 on bob, round 3 on the computer.

In a 3 Round Game each solved a round at once for its least, $500:
ann round 1 (Regular.bin's 1232) and round 3 (967), after the computer
had bought four vowels and called an S that wasn't there; bob round 2
(1182). With ANN $1,000, BOB $500 and COMPUTER $0 after it, ann played
the Bonus Round (BALCONY, Bonus.bin 187) and won its prize, $15,750,
WINNER with $16,750. `wheel.ini` kept both people, each with the game
in the fourth number, the 3 Round Game's; the computer wasn't kept
([What it keeps](#what-it-keeps)).

With three, ann, bob and cal, there was no computer player, and the
rounds again started on each in turn. Each solved theirs at once: round
1 (25), round 2 (1057) and round 3 (2340), the Jackpot round, so all
three ended on $500. The game takes the first player with the most:
it goes through them in order and moves on to a later one only when
that one has more (0x41ece8) *(from the code)*. Ann, the first, played
the Bonus Round (JADE, Bonus.bin 382), won a trip of $19,000, and was
WINNER with $19,500; `wheel.ini` kept all three. The loop looks at
every seat at the table (0x4a5394): the count of people goes there at
set-up (0x41674d), but each seat that then joins the game, person or
computer, sets it to the seats filled (0x41874d), so in play it's 3
*(from the code)*. A run watching it saw 1, then 3 once play began. The
people take the first seats, so a person tied with a computer player
is the winner, as a run showed (below).

A computer player can end ahead, and then there's no Bonus Round. One person, tom, in a 3
Round Game: he let round 1 go by, and the second computer player solved
it for $2,100; the computers were slow, the round lasting until about
620 seconds. Tom's first turns of rounds 2 and 3 came at about 848 and
981 seconds, after a computer's Bankrupt and an A a computer bought that wasn't
there, and he solved both for $500 each (356, GETTING A GOOD NIGHT'S
SLEEP, and 1155, JUNIOR COLLEGE). With TOM $1,000, COMPUTER $0 and
COMPUTER $2,100, Tom was WINNER with $1,000, and no Bonus Round was
played: the main menu came straight after, and `wheel.ini` kept his
$1,000.

The computer was the winner, and the program shows Tom, whose turn it
was, instead. Once the last round is played (0x4a521c, set at 0x41b63c), a winner
whose seat is a computer's (its number at 0x4a53d0, 0 for a person) is
taken at 0x41ede8, which marks it (0x4a5230) and moves to the computer's
win (state 13, 0x408580) *(from the code)*. That plays `win_in.avi` and
one of four of Vanna's movies for the winning seat (0x47a2c4, `vms291`
to `vms303`), then puts in the winner's place the player whose turn it
was (0x4a53b0, at 0x4086b4) and draws the WINNER box for them *(from
the code)*. 0x4a53b0 is set as each turn starts, by event 0x2e
(0x41fac0; 0 throughout a Solo Game), and by events 0x3d and 0x3f
(0x418910, 0x41b1b8), all three carrying the player the turns are on
(0x4a5868, sent at 0x42182f) *(from the code)*. A solve keeps the
turn, so at the end it's whoever solved the last puzzle. A run
watching it saw it follow each turn through rounds 2 and 3 and stay on
Tom from his last turn, at 975 seconds, to the end. The game screen passes its events to
the Bonus Round's handler (0x41bae0) only while 0x4a5230 is clear
(0x4185b1), so there's no Bonus Round *(from the code)*. A computer
player never plays one: that call (0x4185ba) is the only way into the
Bonus Round's handler, and every computer win sets 0x4a5230 first; it's
cleared only at 0x4186f7, as event 0x32 sets up a game *(from the
code)*. The run
watching the program saw the winner as the second computer (2) and
0x4a5230 set at about 1014 seconds, then the winner changed to Tom (0) a
moment later. In the two-person game the winner, a person, went through
0x41edc8 instead, and the round number (0x4a53ac) went to 6 for the
Bonus Round.

When the computer solves the last puzzle itself, it's named. The same
game with Tom leaving round 3 alone: the second computer player solved
it at about 1,340 seconds, on its own turn, and with TOM $500, COMPUTER
$0 and COMPUTER $3,700 the box read WINNER, COMPUTER, $3,700; there
was no Bonus Round, and the main menu came by 1,386. Watched, 0x4a53b0
was 2, that player's seat, as the game ended.

A person tied with that computer player wins. The same game to round
3, where Tom, instead of solving at once, spun $900 and called N, spun
$600 and called R, spun $600 again and called C, then bought U and I,
$1,600, and solved: TOM $2,100, COMPUTER $0, COMPUTER $2,100. Tom,
first of the two on the most, was the winner, played the Bonus Round
(FLOWER, Bonus.bin 351: B, C, D and A called, none in it, then solved),
won a trip of $20,000, and was WINNER with $22,100; `wheel.ini` kept
it. The spins were planned from the count of calls to `rand()` (see
[The wheel](#the-wheel)). Each of Tom's spins made three calls as it
began, its landing from the first, and one more as it landed, and
each letter called made two. The turn's waiting pick came about 8
seconds after a letter, so a spin made sooner kept it out.

A solve with too few letters in it is wrong: bob's, Enter pressed
before the last of 26 letters was typed, had them taken off the board
and the turn moved on to the computer.

### Help

Help, below Options at the main menu's top left (about (68, 57)), is the
game's rules in 13 pages of text in a frame: Rules; Opening Choices and
three pages of it continued (Solo Game, Contestant Exam, Career Stats
with Options, Help and Exit); Free Spin; The Game; Hints; Interface;
Jackpot; Hurry-up Round; The Wheel; The Wheel (continued). Next (about
(690, 275)) and Back (about (110, 275)) turn them, and Done (about (400,
530)) goes back to the main menu. What this page quotes as the help is
from there.

The text is in `Wheel3.exe`, the pages' titles last first from 0x47c05c
(The Wheel (continued)) to 0x47e3c4 (Rules), and the program draws it a
line at a time, a case for each page (0x414740, 13 cases at 0x4147a4)
*(from the code)*. The page is a number at 0x4a1f84: Next adds one and
goes from the last round to Rules (0x414710), Back takes one and goes
from Rules to the last (0x4166e0) *(from the code)*. Nothing else sets
it: Help opens on Rules each time, but the number stays where it was
left, so after Back twice to The Wheel, Done and Help again, Next went
to The Wheel (continued), not to Opening Choices.

### Options

Options, at the main menu's top left (about (68, 32), above Help and
Exit), sets two things. RESPONSE TIME, its value at about (570, 232),
goes 15, 20, 25, 10 seconds and round, one a click; SOUND, at about
(580, 280), ON and OFF; RESET TO DEFAULTS (about (400, 402)) puts back
15 and ON, and Done (about (400, 532)) goes back to the main menu. The
help says the response time is the time a turn gives; the sound, sounds
on and off.

The screen keeps an index, 0 to 3, for the response time and a flag for
the sound (0x4a1f7c, 0x4a1f80), and copies each to the game's own
(0x49fb00, 0x49fb04) each time it draws them (0x4174e6, 0x4173d7): as
the screen opens and after each click. A click sets the screen's index
from the game's, one on, round 4 (0x41689b). The program sets the
screen's index to 1, 15 seconds (0x412c15), the game's sound to 1 and
the turn's time to 150 once, as it starts (0x4170d1), but not the
game's index, which lies past the data the file holds and so starts at
0 *(from the code)*. A game takes them as it
starts (0x411169): the index as 100, 150, 200 or 250 for the turn's time
(0x4a544c, 0x4a5450; tenths of a second *(inferred)*), and the flag into
0x4a543c, which with the sound off has the game set the DirectSound
buffer's volume to its level 0, -10,000, silence (0x417b57, 0x447280)
*(from the code)*. Nothing is written to `wheel.ini` or anywhere else,
so they are back to the program's start each time it starts
*(inferred)*.

So until Options is opened, a game gets 10 seconds a turn, though
Options would show 15, the value RESET TO DEFAULTS puts back. Seen, with a
change to `run` that reported the values: a Solo Game started from the
main menu took index 0 and 100, and its first turn's clock loaded 50
counts (0x4a544c less 50, 0x41ff8d); with Options opened and closed
first the game's index was 1 at 22.8 seconds, as the screen opened,
and the game after it took 150. Clicked round to 15, 25 and 10 the
first turn's clock loaded 100, 200 and 50, and the turn was lost 4.8
seconds later at 15 than at 10, and 14.4 at 25.

Seen: set before a Solo Game left alone, 10 seconds lost its first turn
about 6 seconds sooner than 15, and 25 about 10 seconds later, the turns
about 18, 24 and 34 seconds from the board; with the sound off the game
was silent from its opening on, while the menu's music before it played
as before.

### Exit

Exit, below Help at the main menu's top left (about (68, 78)), dims the
menu and asks ARE YOU SURE YOU WANT TO QUIT GAME?, with YES (about
(342, 339)) and NO (about (467, 339)). NO goes back to the menu. YES
goes on to the closing: the board, Vanna walking on and waving goodbye,
a monitor and a camera, then the credits rising over a control room,
from Infogrames Interactive down, to music. Then the screen fades and
the program ends by itself, exit code 0, at about 207.7 seconds into a
run that clicked YES at 38.

The question is a screen of its own, 7 of the program's table of
screens (0x481f58), pushed over the menu by Exit's button (0x417260);
its YES and NO pop it with an answer of 1 or 0 (0x40cd3d, 0x40cce4),
and on a 1 the menu's handler goes to screen 8, the closing (0x4172b4)
*(from the code)*. The closing plays `Video\pa_part1.avi`, then one of
`vfb084.avi` to `vfb087.avi` picked by `rand()`, then `pa_part2.avi`,
waiting on each (0x403fc0, 0x40409d); then the credits, 174 lines with a
style each, from 0x474740, the style giving the type size (0x4045c2)
and the last line's, 1, marking the end *(from the code)*. When they
have gone by, or on input, the credits' handler fades the screen
(0x424bf0) and returns 0, which ends the game's loop (0x40e170): it
posts the window a message of its own, 0x1500, the window closes and
quits with the code it carries, 0 (0x40e1d8, 0x44f316, 0x44f10d) *(from the code)*.

Seen: a click, Escape, Enter or Space during the credits ended them,
the program gone about 4.6 seconds later. Escape during Vanna's goodbye
didn't stop the movies, but the credits ended as soon as they came up,
at about 52 seconds, and the program at 57.0.

The goodbye is `rand()`'s next number modulo 4 (0x40409d), choosing one
of the four names at 0x475900, 0x4758ec, 0x4758d8 and 0x4758c4
*(from the code)*. In the runs, whose clock is fixed, it was
`vfb087.avi` each time, found by the files the run opened (*seen*).

The credits' handler (0x404290) takes the Up arrow (the game's input
0x37, Windows' key 0x26 by the table at 0x46b0d8) to roll them faster:
pressed, it sets their speed from 2 to 20 (0x4042dc), let go, back to 2
(0x404399) *(from the code)*. Escape, Enter, Space (0x1d, 0x1e, 0x1f)
and a click end them. Up held from 60 seconds, the credits went by
quickly and the program ended at 89.1 seconds, against 207.7 left alone
(*seen*).

### Solo Game

Solo Game, below Normal Game on the main menu (about (400, 272)), asks
no count of people: the game's length comes straight up, then the name
and the place as in a Normal Game. A SOLO GAME movie with Vanna, then
the rounds with one player: one score, red; SOLO GAME in the board's
corner; a row of FREE tokens along the bottom of the wheel. The puzzles
were the Normal Game's draws (BANANA SPLIT PEA SOUP first; THE LAND OF
THE FREE, Next line please, second), with a round's prize shown before
rounds 2 to 4 (rafting, $3,800; skiing, $4,150; horse racing, $4,760)
and the Jackpot round third. SOLVE wasn't taken while Vanna's picture
was on the board at the turn's start. Solved with $0, a round paid
$500; the Bonus Question came as in a Normal Game, and Tom's right
answer (B, THE HOME OF THE BRAVE) took the score screen to $4,000: two
rounds' $500 and $3,000.

The wheel and the letters work as in a Normal Game: in round 3 Tom's
spin landed on $600 and his D showed twice, $1,200, and solving it paid
that, $5,200 in all; in round
4, $300 and two Gs, $5,800. Round 5 solved at once paid $500, $6,300.
After the fifth round the Bonus Round, as in a Normal Game (ISLAND,
Place; D, C, M and A picked, I typed), won: the riverboat's movie,
$15,750, WINNER with $22,050, the main menu; `wheel.ini` kept it in the
5-round game's number.

The FREE tokens are the free spins: 11 in a 5-round game. *(from the
code)* A Solo Game (0x4a5390 2) is given 7, 9 or 11 by its length
(0x417c8d): 7 for 3 rounds or 10 minutes, 9 for 4 rounds or 15
minutes, 11 for 5 rounds or 20 minutes. Each turn whose clock ran out
took one away, and the turn came back; the help says each lost turn
takes one, and that when they're used up the game is over and the
puzzle's answer shown. Left alone from round 1, the eleventh lost turn,
about 356 seconds in, ended it: the board stayed blank, the answer not
shown, then WINNER with $0 and the main menu. `wheel.ini` counted the
game, with nothing won.

### Tournament

Tournament, on the main menu at about (395, 312), plays three past
winners against each other. The game's help says any winner of any
game is put on the list, up to 20, and three are picked. *(from the
code)* A player is on it (0x4108a0) when their games completed, summed
over the six lengths, are more than 5, or their winnings, summed
(0x410710), are $50,000 or more (0xc350); the players are `wheel.ini`'s
sections, read into records of 0x44 bytes from 0x498918. With no one on
the list the click did nothing; with three players of about $8,000
each, nothing either; with three of $60,000 it opened (*seen*). With
four players, ann of 6 games in one length, bob of 3 in each of two,
cal of 5 and dan of one game won with $60,000, the list showed ann, bob
and dan, and not cal (*seen*): the games are counted over all lengths,
and 5 isn't enough.

A screen for each pick, PLAYER 1, PLAYER 2 and PLAYER 3, shows the
names left, the first at about (380, 274): a name picked leaves the
list, so the first row three times picks all three. Then the place,
Hawaii first, and Done (about (400, 432)); no game length is asked:
*(from the code)* the click (0x412b20) sets the second length, the
15-minute game, and three people. A TOURNAMENT movie with Vanna, then
the rounds, TOURNAMENT in the wheel's corner. The three are all people,
in turn, in the order picked (red, yellow, blue), and the turn order
moves on each round: ann had rounds 1 and 4, bob 2 and 5, cal 3. Each
solve with $0 in the round paid $500 (MODEL ANNA NICOLE SMITH, NOW SHOWING IN
THEATERS EVERYWHERE, JEEPERS CREEPERS, LEMON LIMES & ORANGES, MINORITY
REPORT); in round 5 bob's and cal's clocks ran out, Vanna's movie each
time, before ann solved. Prizes were shown before rounds 2, 3 and 4 (a
trip, $4,600; a winter trip, $4,650; skiing, $4,150). Round 6 (CHARLIE
BROWN), left alone, went from player to player as each clock ran out
until the game's timer ended it, and the Hurry-up Round followed
([below](#the-hurry-up-round)). Ann, ahead with $2,100 to bob's and
cal's $500, played the Bonus Round: WARDROBE, won, $15,000; WINNER with
$17,100, and the main menu. `wheel.ini` then had each of the three's
game in the second length, with what each won there: ann $17,100, bob
and cal $500 ([What it keeps](#what-it-keeps)). Played again with her
letters picked and no answer typed, it was lost on time: no clock
shows, the cursor waited on the first blank square, and about 40
seconds after the letters went in the board showed WARDROBE; then the
prize's box, dark, WINNER with her $2,100 from the rounds, and the main
menu by 1,480 seconds, `wheel.ini` keeping $2,100.

### Career Statistics

Career Statistics, on the main menu at about (400, 352), shows the
records `wheel.ini` keeps, one game length at a time, the length's name
between two arrows at the top (about (253, 77) and (555, 77)): it
opened on Standard 15 Minute Game, and the right arrow went on to
Extended 20 Minute Game, 3 Round Game, 4 Round Game, 5 Round Game,
Short 10 Minute Game and back to the start, the left arrow back one:
the order of `wheel.ini`'s six numbers. Each list is on a board like the
puzzle board, a row for each player who has a game of that length, the
name at the left and the winnings at the right, largest first,
whatever their order in the file; a player with a game and nothing won
is listed with $0 (cal, at the 5-round game's end), and one with no game
of that length isn't listed. Nine rows show: with twelve, the scroll
bar's arrows (about (746, 130) and (746, 525)) moved the list a row at a
time, down to the last and no further. The games themselves, and the
places played, aren't shown. BACK, at the top right (about (720, 37)),
goes back to the main menu; `wheel.ini` was left as it was.

### Contestant Exam

The game's help: Charlie introduces an exam of 16 partly filled
puzzles, to be solved in 5 minutes, 12 of them to pass, the letters
typed into the blanks, a click moving between puzzles and "next" and
"back" between pages; Vanna then says whether it was passed, and the
answers aren't given.

On the main menu at about (400, 392), it showed a title, "CONTESTANT
EXAM, Solve 12 puzzles correctly to pass!", from about 6 seconds after
the click. The introduction is a voice over it, not a movie: the exam
starts by playing sound 0x20746, and its end (0xfa) starts the clock
(0x4034df, 0x4037b7) *(from the code)*. In Reluva what played, from
about 4 seconds after the click, was `menus.dat`'s entry 1862, 10.9
seconds of GSM 6.10, sample for sample, and the clock came on at its
end. A man's voice, 135 Hz at its middle against Vanna's 250 to 290:
Charlie's, as the help says *(inferred)*. Then a 5:00 clock and four
puzzles a page, a category to each page: THING, PHRASE, TITLE, PROPER
NAME. Each time it was the same 16, their answers stored in `Wheel3.exe`
in reverse order, TIGER WOODS at 0x474600 to MODEL AIRPLANE at 0x474708
*(from the code)*. A typed letter fills the next blank, drawn
underlined, and once a puzzle is full the next one takes the letters.
"next" is at about (470, 540), "back" left of it from page 2, and Done,
on page 4 at about (665, 532), ends it and stops the clock.

Each typed answer is compared with its own, and 12 or more right passes
(0x402480: `cmp $0xc` at 0x4025f9) *(from the code)*. With exactly 12,
Vanna stood beside a panel with the show's address to write to and its
web site, `VFB090.avi` (0x402439); with 11, the twelfth puzzle's last
letter wrong, and with none typed, she stood alone, `VFB091.avi`
(0x402467); the first for about 13 seconds, the second about 6, then the
main menu. Nothing is written to `wheel.ini`, and the answers aren't
shown.

The clock is a count of seconds at 0x492518, set to 300 when the exam
starts (0x4037d5); each tick of the exam's timer takes one off
(0x40377c), and when the count goes below 0 the exam ends as Done ends
it, its answers marked (0x403794, 0x4023e0) *(from the code)*. Left
alone with 12 right, the clock reached 0:00 about 286 seconds after
5:00 first showed, a little faster than a second a count, and the pass
followed, the address panel and then the main menu.

The exam's timer is the sixth of the game's eight
([A timed game](#a-timed-game)), set to tick every 10 units when the
exam starts (0x401a90), 0.96 seconds: its 300 ticks take 288 seconds,
as seen *(from the code)*. Its event takes one off the count
(0x403770 to 0x40377c).

What Charlie says, as a speech recogniser (Whisper's `small.en`) wrote
it down from entry 1862, not checked by ear *(inferred)*: "I'll be
showing you the Wheel of Fortune test puzzles; there are 16 in all, in
four different categories. Good luck. Let's get started. You've got five
minutes, starting now." It fits the exam seen: 16 puzzles, four
categories, a 5:00 clock started at the voice's end.

### A timed game

*(from the code)* The game's length is one of six (0x47b4dc, the
second by default): by the help text, 10, 15 or 20 minutes, or 3, 4 or
5 rounds. In a game of rounds, the last round solved turns the next
draw to `Bonus.bin` (0x41b64b). A timed game sets one of eight timers
(0x4186b1): 6,000, 12,000 or 15,000 counts for the three. The timers
are run by a multimedia timer every 16 ms (0x4379a9), each count six of
its ticks (0x437780), so 96 ms: 9.6, 19.2 and 24 minutes. The
tournament's 12,000 ran out about 1,155 seconds after round 1's board
came up, as the counts say (*seen*, in Reluva, whose timer runs on the fixed
clock). Its label says 15 minutes.

*(from the code)* The counts are the game's tenths of a second, and in
those it's a 20-minute timer. The game counts every time it gives in
the same unit: the Options' 10, 15, 20 and 25 seconds are 100, 150,
200 and 250 counts (0x411169), and the turn's clock is 300 (0x422a33).
So the Short 10's 6,000 is 10 minutes, but the Standard 15's 12,000 is
20 and the Extended 20's 15,000 is 25. For 15 and 20 minutes they
would be 9,000 and 12,000. The code holds no other count or scale for
them: the length's index (0x47b4dc; 0, 1, 2 by the jump table at
0x4111dc) picks 2, 1 or 0 for 0x4a5440 (0x411115..0x411139), that
picks the count (0x4186b9), and nothing changes it until it runs out.
Nothing slows it either. The 16 ms timer stops while the program's
window is inactive (0x437810, from 0x44f1c0..0x44f1ff) and in a movie
set-up (0x4372f7), and the PAUSED screen puts the counts back as they
were when it opened ([Paused](#paused)); otherwise the count runs on
through movies and score screens alike. On top of that, a tenth is six 16 ms
ticks, 96 ms, so every count runs 4% short: 10 minutes is 9.6, 20 is
19.2, and 25 is 24. The 19.2 minutes is therefore a 20-minute count,
4% short. The three counts are written in the one place, each as it
is (0x4186c4, 0x4186cf, 0x4186da), and 9,000, which 15 minutes would
need, isn't in the program's code, nor is any other unit that would make
6,000, 12,000 and 15,000 into 10, 15 and 20 minutes; so the game the
labels call 15 minutes is given 20 by the program itself, the original
as Reluva, and why can't be told from the code: one step up from what
the labels need, perhaps a mistake, perhaps chosen *(guessed)*.

*(from the code)* Round 1 starts the timer (0x4186e3); when it runs out
(0x437780, event 0x11), its handler stops it and sets 0x4a5254
(0x419bd8), which the start of the next turn reads (0x41fb25): the
Hurry-up Round begins with that turn, not at once. Seen with one person
left alone, round 1 starting the timer at 109 seconds: in the Short 10
Minute Game, 0x4a5254 was set at 693 seconds, in round 2 (GETTING A
GOOD NIGHT'S SLEEP), 8 seconds after the counts' 576
([below](#why-the-short-10s-ended-late)); a computer player's
turn played out, then the Hurry-up Round from about 800 seconds, the
computers calling letters, until one solved it; no Bonus Round, and
Vanna's closing movies by 1,090 seconds. In the Extended 20 Minute Game it was set at 1,549 seconds,
1,440 on, as the counts say, in round 3 (TAKING AN AFTERNOON NAP),
which a computer player solved; the main menu by 1,738 seconds. Each
time `wheel.ini` counted the game in the length's place, $0 won.

#### Why the Short 10's ended late

*(from the code)* The count ran out on time, at
684.96 seconds, 6,000 counts after 109.05, and its event went into the
queue (0x437aa0, at 0x4c52d8) then. But one thread takes the events,
one at a time (0x40e170), and it was in the start of a computer
player's turn (event 0x2e, 0x41fac0). That handler plays the turn's
opening through, waiting for each piece to end (0x435770, 0x4376f0):
the player's panel (0x405340), a sound (0x41f420), 0x30000, and the
computer's first move (0x401050). It returned at 692.82 seconds, and
the timer's event came next. The handler had already looked at
0x4a5254 (0x41fb25) before it, so the Hurry-up Round waited for the
turn after. In the Extended 20 the thread was free when the count ran
out, and the flag was set at once. So the delay is the game's own: the
timer's end waits for whatever handler is running. How long depends on
where the game is, not on the timer, and the original should do the
same. Seen in runs of `run` changed (not kept) to report the count,
the queue's ends, the threads and the event thread's stack.

In the 4 Round Game, three people (ann, bob and cal), the rounds went
as in the 3 Round Game's (the same puzzles, one each, $500), a prize
shown before round 4 (skiing, $4,150), and round 4, LEMON LIMES &
ORANGES, solved by ann: $1,000 to bob's and cal's $500. Then her Bonus
Round, RING FINGER (Thing; D, M, P and A picked, the five missing
letters typed), won: $15,500, WINNER with $16,500, the main menu by 595
seconds, and `wheel.ini` with all three in the 4 Round Game's place.

#### The Hurry-up Round

The help text: an alarm sounds as time runs out; Vanna spins the wheel,
and what it lands on is paid for every consonant; vowels earn and cost
nothing; each player calls a letter in turn, and can solve after each
right one. Seen: when the timer ran out in round 6, Vanna came on
beside the board, spun the wheel, and its
value, $300, stayed in a tag on the right. No SPIN or SOLVE; the vowels
red on the strip. Ann's R, typed on her turn, showed two and paid $600,
and the solve started by itself, DONE shown: she typed the missing
letters and Enter, and it was solved. Left alone, the DONE went after
about 20 seconds and the turn moved on. The help says a tie goes to the
first player in the start order.

Played by all three, in the same tournament: ann's turn came at 1,259.5
seconds; her Z, typed at 1,280 and not in CHARLIE BROWN, passed the
turn to bob at 1,283.8, Vanna's movie between. Bob's C at 1,290 showed
the one C and paid him $300, and the solve started; he typed nothing,
DONE went at about 1,306, and cal's turn came at 1,312.3. Each turn
begins with Vanna's $300 tag coming in again, and a key before it's in
is lost: cal's R at 1,318 was, and an H typed as the start of the
answer at 1,323.5 was taken as her letter instead. Her R at 1,322, about
10 seconds into the turn, showed two and paid $600, and the rest typed
from 1,327.5 solved it at 1,337.9: her total from $500 to $1,100, bob's
$300 from the round gone. Turns left alone ran about 22 seconds each.
Ann, ahead with $1,500 (the first run's $600 for her R not won here),
went to the Bonus Round, THING.

### Paused

Escape during a turn opens a PAUSED screen over the game, the board
dimmed: RESPONSE TIME and SOUND, with their values, then QUIT GAME and
RESUME GAME (about (400, 322)). *(from the code)* Windows' key-down for
Escape (VK 0x1b) becomes the game's key 0x1d (the table at 0x46b0d8,
0x454d36), and the game screen opens the PAUSED screen on it (0x4182fc)
over itself (0x423290, screen 6). Its set-up keeps the eight timers'
counts and turns off their events (0x40bfe0); closing it puts both
back (0x40c999). The counts go on falling meanwhile, but are put back
as they were.

Seen with Escape at 205 seconds in a computer's turn: the screen came
at 209.6, once the event thread was free; the game's count read 4,952
and fell to 4,622 by 241.2 as the screen stayed. RESUME GAME, clicked
at 240, closed it at 241.25, the count back at 4,952 so the 32 seconds
paused didn't count, and the game went on. The screen showed RESPONSE
TIME 10sec.: the game was started without Options opened, so it was
given 10 seconds, not the 15 Options shows ([Options](#options)).

*(from the code)* The screen's clicks go by areas (0x40c9d0): QUIT
GAME (331, 281)–(481, 309), RESUME GAME (310, 312)–(501, 338), the
sound's value (476, 248)–(539, 284), and the response time's. QUIT
GAME (0x40c323) turns the screen to a question (0x4947cc set), whose
only areas are YES (313, 321)–(373, 357) and NO (442, 321)–(498, 357).
YES (0x40c410) and NO (0x40c469) each close the screen (0x423330),
which tells the game's screen by event 0x45 with 1 for YES, else 0.
On 0 the game goes on; on 1 it's ended (0x418313..0x4184e7). The
response time's area sets the game's own turn time (0x40c4ae, 0x4a544c),
in a game, not the Options' choice.

Seen: QUIT GAME, clicked at 240 seconds, showed ARE YOU SURE YOU WANT
TO QUIT GAME? and YES and NO over the dimmed board, and waited on
them. YES, at 245, ended the game: Vanna waving over the place, with
$400 at the bottom, the round money of the yellow computer player whose
turn it was; the main menu by 253 seconds. `wheel.ini` counted the
game as completed in the Short 10's place, with tom's $0. NO, at 245,
went back to the game, which carried on.

A quit game keeps what was won before it. Seen in a Solo Game in
Hawaii quit in round 3, rounds 1 and 2 solved and $4,000 won: Escape at
288 seconds, once Tom's turn had begun (at 250, in the round's opening,
it was ignored), YES at 305, Vanna waving with no money shown, and the
main menu by 312. `wheel.ini` had the game completed in the Solo Game's
place with $4,000, and Hawaii counted as played, as a game played
through would; the Short 10's $0 was tom's, who hadn't won a round.
The round under way is lost: quit again after Tom's spin on $600 and
his D twice, $1,200 in round 3, `wheel.ini` had the same $4,000.

### A round

The board, its category above it, is shown blank; the letter strip
below; the wheel; the three players' scores, red (the person), yellow
and blue. The wheel's pointer takes the colour of the player whose turn
it is. On the person's turn SPIN and SOLVE are offered (about (400, 337)
and (557, 382)), and BUY A VOWEL (250, 380) too once the player has money
in the round. A clock shows after about 10 seconds without a choice, and
the turn is lost when it runs out, about 16 seconds in at the default
response time ([Options](#options)), with a movie of Vanna. The computer players spin, call letters, buy vowels and solve on
their own, by the same buttons.

A spin takes about 11 seconds to land. A dollar wedge then waits for a
consonant, typed: a click on the letter strip below the board wasn't
taken, and the recordings' player typed theirs too, the pointer still.
A key pressed while the wedge's tag is still coming in is lost (one a
second after it landed was; one 4 seconds after was taken). In the
Jackpot round the tag comes in later: a key 14.3 seconds after the
spin began was lost there, one at 15.2 taken. Each of the letter's squares
is turned by Vanna and pays the wedge's value: two Ns on $500 paid
$1,000. BUY A VOWEL shows the five vowels about 3 seconds after the
click; one typed costs $250, and a vowel typed before they show isn't
taken. Called letters are taken off the strip. LOSE A TURN passes the
turn on, Vanna shown over the wheel. BANKRUPT takes the round's money
and passes the turn: Tom, on it with $650 in round 3 of the second
match, was left with $0, and the $11,000 of the rounds he'd won before
was kept: solving round 3 on his next turn took him to $11,500, its
$500 least. (An earlier match's Bankrupt took $1,100 in round 5.) PRIZE pays nothing for
the letter (Tom's P on it left his $9,750 as it was), but the PRIZE tag
flies to the player's score and stays there; it's taken off the wheel
($350 again) for the rest of the round. FREE SPIN, in rounds 1 and 2,
pays nothing for the letter either (Tom's L left his $1,750), and its
FREE tag flies to the score. When that player's turn is lost (Tom's
clock ran out), a Spin FREE disc asks first, YES at about (245, 325),
NO at (547, 310): YES gave Tom the turn back, and the tag was gone.
JACKPOT, in the Jackpot round, pays nothing for the letter (Tom's N),
and the puzzle solved on the same turn pays the jackpot shown over the
board, $5,550, money flying to the score, with the round's money.
$10,000, in round 2, pays nothing for the letter either (Tom's three Ts
left him at $0); the wedge itself flies to the score as a tag, and the
puzzle solved on that turn paid $10,500, the round's least, $500, and
the $10,000.

The first round starts with the person (the first, with more); after
that the turn order moves on. A round's money is kept only by the one who solves it, and no less
than $500 for it: rounds solved by the person with $0 in them paid $500;
one with $750 in it ($1,000 from the Ns, less $250 for an A) paid $750.
Before some rounds a prize is shown: a trip ($4,600), a sailing trip
($8,655), skiing ($4,150). It's won by landing on PRIZE and then solving
the puzzle: Tom did both in round 4 and was paid the boat's $5,600
with the round's money (and in an earlier match, skiing's $4,150);
rounds solved without the PRIZE tag didn't pay their prize. The third round was a Jackpot round, a movie of the jackpot
before it.

### Solving

SOLVE, then the answer typed: each letter goes into the board's next
empty square, in reading order, flying in as it's typed; squares already
showing are passed over, as are spaces and punctuation, so typing only
the missing letters solves it as well as typing it all. A DONE button
shows until the board is full; Enter, or DONE, gives the answer. The
turn's clock goes on while it's typed: SOLVE at once and the letters at
a key each 0.35 seconds gave 21 keys (18 letters and the spaces) in
time.

*(from the code)* SOLVE sets the turn's clock to the response time and
250 more tenths of a second (0x4a5450 and 250), and a turn's clock that
runs out the first time says a line (0x3165d) and gives 50 more (0x419b4e)
before the turn is lost. Seen, at the 10 seconds a game gets without
Options ([Options](#options)): SOLVE at 93.5 seconds set it to 350 at
94.5, it ran out at 128.1, and 50 more ran out at 132.9: 38.4 seconds
from the click, DONE still shown, and the turn lost.

### The Bonus Question

A puzzle of one of the Bonus Question's categories (Fill in the blank,
Fill in the number, Who is it?, Who said it?, Next line please, Where
are we?, Clue) solved brings a question: after Vanna and the
board, a panel slides up over the bottom of the screen with three
answers, the puzzle's own three from `Regular.bin`
([puzzles.md](../formats/puzzles.md)), in boxes A, B and C at about
(400, 378), (400, 453) and (400, 528). The pointer over one lights it;
a click on it gives that answer and the panel goes. The recordings'
player clicked theirs, C (COCKTAIL, after "? PARTY ? LOUNGE ?
WIENERS"). In Reluva's match, Tom solved FANTASIA ####, Fill in the
number (the #s shown from the start, passed over when typing), and
clicked B, 2000, the right one: Tom's total went from $2,900 to $11,950
with the round's $500 and the jackpot's $5,550, so the answer paid
$3,000, as it did in two earlier matches. In the second
match Tom solved SHE CREATED THE AMERICAN FLAG, Who is it?, in round 4
and clicked A, ROSA PARKS, a wrong one (BETSY ROSS, C, is right): the
panel went as it does for a right one, and his total went from $11,500
to $12,000, the round's $500 alone. Round 5's puzzle there, a Slogan,
solved, brought no question.

*(from the code)* The question comes after the solve's money is banked,
when the puzzle's category is one of seven (0x41f856): Clue, Fill in
the blank, Next line please, Where are we?, Who is it?, Who said it?
and Fill in the number (0x13, 0x1c, 0x1d, 0x26 to 0x28, 0x2c).
Slogan isn't one, though its 17 puzzles have three answers in
`Regular.bin`, so they're never asked; and nothing counts the questions,
so a game asks one for each such puzzle solved. A right answer pays
$3,000 in any round (0xbb8: a click, 0x418dad; a key, 0x41a6fd), into
the player's winnings. A computer player answers by chance, A 76 times
in 100, B 15 and C 9 (0x4012a0), whichever is right; the file's right
answers are A in 50 of its 174 questions, B in 51 and C in 73, so it
is right about 30 times in 100. Its $3,000 goes into the round's
money (0x401349), which was banked just before and is cleared as the
next round starts (0x41bb58), so a computer player keeps none of it
*(from the code)*.

### After the last round

The scores are shown, largest first, and the winner goes to the Bonus
Round: a wheel of prizes, which went on to the puzzle with no click,
then a puzzle with R, S, T, L, N and E shown. Three consonants and a
vowel are typed (G, B, M, A here; keys 0.35 seconds apart lost the M,
typed while the B was still going in *(inferred)*, and 1.5 seconds apart
lost none), shown where they are, then the rest is typed as in a round,
Enter to give it (JUNKYARD here, Place, with N and R shown and A
picked: J, U, K, Y and D typed; WINNERS and TOKYO in earlier matches).
Enter before then gives up: the answer is shown, the prize lost; so
does typing nothing, after about 40 seconds
([Tournament](#tournament)). Won,
the prize's movie plays (a train trip, its movie ending on $28,300,
though $15,000 is paid, [below](#the-bonus-rounds-prizes); a
hang-gliding trip, $15,400, and a cruise, $80,000, in the earlier
matches), its value added to the winnings; then WINNER with the
total, and the main menu. `wheel.ini` kept Tom's $42,700: $27,700 from
the rounds, and the prize. Lost, in the second match (HE WON'T BUDGE,
Phrase: C, D, M and A picked, the D shown, then JUDGE typed and given):
Vanna, the right answer shown on the board, the movie's frame open for
about 4 seconds but dark, then WINNER with the rounds' $12,500, and the
main menu; `wheel.ini` kept that.

#### The Bonus Round's prizes

*(from the code)* The Bonus Round's prize is drawn when the puzzle is
solved, `rand()` modulo 11 (0x41e512), from a table of 11 values
($15,500, $22,000, $20,000, $32,000, $18,000, $15,400, $15,750,
$19,000, $80,000, $15,000 and $28,300; the earlier matches' $15,400
and $80,000 are the 6th and the 9th, and the $15,000 the 10th) and one
of 11 movie names, `video\fpJrasic.avi` to `video\fpSail.avi` for the
first nine. The 10th name has no end between `video\fpSky.avi` and
`video\fpRail.avi`, as though a comma were missing between the two, and
the 11th is left null. The routine that makes a file's path (0x40d130,
from 0x41e57f) keeps the name's last part, so drawing 9 pays $15,000
and plays `fpRail.avi`, the train trip that ends on $28,300; `fpSky.avi`,
skydiving, is never played (*seen*, in the tournament: the train, then
$17,100 for ann's $2,100). Drawing 10 hands the null name to the same
routine, which reads address 0. Reluva's interpreter stopped there on
a match whose count drew 10; the original program would fail the same
way, by the same code *(inferred)*. The match is aimed away from it.

### The wheel

*(from the code)* The wheel is 72 positions, three to
each of its 24 wedges, in a table of 16-bit entries (from 0x4a61d8;
0x4a62c0 points at its start, 0x4a61b8). A dollar wedge holds its value
in tens of dollars ($500 is 50); the others are marked by a kind in the
top bits: 0x0800 Lose a Turn, 0x1800 Bankrupt, 0x2000 the Prize (seen:
PRIZE shown when landed on, and it turns back into its dollar value
once won), 0x4000 the Jackpot (seen: JACKPOT where Tom landed),
0x6000 $10,000 (seen: $10,000 where Tom landed); and 0x8000, added over
a dollar value, landed on in round 1, FREE SPIN. Landed on in Reluva's
matches: dollar values and the top value, Lose a Turn, Bankrupt, the
Prize, Free Spin, the Jackpot and $10,000.

Each round's wheel is made from one base wheel by a level from 1 to 4
(0x425090, the round number at most 4, from 0x4a53ac): the top value
put in positions 29 to 31 (0x425140), then the level's extras.

| Level | Top value | Extras |
|---|---|---|
| 1 | $1,000 | 0x8000 over the $300 at 62 to 64 (0x4251d0, when 0x4a51e4 is 0) |
| 2 | $2,500 | $10,000 at 39, between two thirds of Bankrupt (0x4252d0); the Prize at 14 to 16 (0x425260); 0x8000 at 62 to 64 |
| 3 | $3,500 | Bankrupt at 38 to 40 (0x4252a0); the Jackpot at 41 to 43 (0x425220); the Prize; and 0x425350, not traced |
| 4 | $5,000 | the Prize; and 0x4253b0, not traced (round 5's wheel had a second Bankrupt at 38 to 40) |

The base wheel, from position 0: $600 (its third at 71), $400, $300,
Lose a Turn, $800, $350, $450, $700, $300, $600, the top value, $300,
$600, $300, $500, $800, $550, $400, $300, $900, $500, $300, $900,
Bankrupt.

Where a spin lands is drawn as it starts: `rand()` modulo 72, the
position (0x41923a for the person's spin, 0x420068 for a computer
player's), handed to the wheel (0x422940, by a pointer at 0x481f68)
with the one it's at. The wheel works out its turning to stop there
(0x422a90): at the position's angle, less `rand()` modulo 10, plus 2,
steps, so that it stops somewhere in the wedge, unless the wedge and
its neighbours are all Bankrupt or Lose a Turn; then one more call
picks the sound. So, like the puzzles, every landing follows from the
calls before it (*confirmed*: each spin of the match, Tom's and the
computer players', landed where the count said).

### The computer players

*(from the code)* A seat holds a level, 0 for a person and 1 to 10 for
a computer player (0x4a53d0, in each player's 32 bytes), given as the
seat is filled (0x421ad0); the set-up gave both computer players 1
(*seen*). At each of its turns (0x41ffde) a computer player chooses
(0x401050), in this order:

1. Solve, when at most one of the puzzle's squares is hidden
   (0x4a56b0, 0x4a56b4), or the share shown is at least its level's
   (0x401410: 90% at levels 1 and 2, 80% at 3 to 5, 70% at 6 to 8, 60%
   at 9 and 10), or no consonant is left and a vowel is.
2. Buy a vowel, with $350 or more in the round and a vowel left.
3. Spin.

In the Hurry-up Round it calls one letter, then solves. Its letters
aren't chosen by the puzzle: consonants in the order L, S, N, R, T, H,
W, C, M, G, D, P, Y, B, F, K, V, J, X, Z, Q, and vowels A, O, E, U, I,
each the first not yet called (0x401810, 0x4018a0, from 0x473806 and
0x47388c). Its solve fills in the answer (0x41f4c0), so it's always
right, except that in the Hurry-up Round it doesn't try with more than
three squares hidden. Where its spin lands is drawn as for the
person's ([The wheel](#the-wheel)).

Seen, with a change to `run` that reported the letters called, in a
Short 10 game left alone: the first computer player called L, then the
vowel O (A, before it, wasn't watched), S, N and R, and the second went
on with T.

### How the puzzles are drawn

*(from the code)* Each round's puzzle is drawn as the round starts
(0x41cd30): the C library's `rand()` (0x4259cd, Microsoft's: the seed
times 214013 plus 2531011, bits 16 to 30 returned), taken modulo the
number of puzzles, 2,499 in `Regular.bin`, or 501 in `Bonus.bin` for the
Bonus Round (by a flag at 0x4a521c), both fixed in the code (0x41cd56),
though `Bonus.bin` holds 500. From the one drawn it goes on to
the next not yet used this game (flags at 0x4a266c) and not on a list of
13 it never uses (0x41ceb0: 108, 403, 550, 931, 1201, 1231, 1244, 1259,
1916, 2125, 2271, 2383, 2433); the one taken is read from the file
(0x41d080). The seed is the clock's time in seconds: on the fixed clock
(1 October 2002, noon UTC) 1033473600, and the match's six puzzles are
those the draws give from it (*confirmed*, against a count of the calls
to `rand()`).

The draws share `rand()` with everything else random: the computer
players' moves, each spin (calls to it as the wheel starts), a pick
from a list (0x423aa0) about every 6 seconds while the person's turn
waits, and at most events. That pick is one of the place's own
animations, a list of `wheel.dat` entries for each of the ten
(0x47a234, by the place's index), taken each time a 60-tenths timer
runs out (0x419ac6, 0x40b6d0) while the game's view is its usual one
(0x4944e4 at 1); Hawaii's three are 0x10273 to 0x10275. Seen in Hawaii: 0x10274
at 97.2 seconds as tom's turn waited, then 0x10273 at 114.4. So a
round's puzzle moves with all that went before it, and how long the
person takes moves it too: in the match, round 4's answer given before
the next pick, not after, made round 5's draw land on a Bonus Question
puzzle.

### What it keeps

When a game ends the game writes its records into `wheel.ini` in its
folder (in Reluva, the save folder): a section for each player by name,
and the places played. After one 5-round game won with $5,750 and the
Bonus Round's $80,000, in Hawaii:

```ini
[Player 1]
Name=tom
Winnings By Format=0 0 0 0 0 85750
Games Completed By Format=0 0 0 0 0 1
[Themes Played]
Themes Played=0 0 0 0 0 0 1 0 0 0
```

A number for each of the six game lengths, in the order of
[A timed game](#a-timed-game) (*seen*: the 5-round game's in the sixth,
the tournament's, the 15-minute game, in the second, the 3 Round Game's
in the fourth, and Career
Statistics' lists in that order, [above](#career-statistics)), and for each of
ten places, in the order of their index ([Places](#places)): a game in
each counted in its own number. Every
player of the game is kept, the losers too.

There are up to 50 sections, `[Player 1]` to `[Player 50]`. The program
reads them all when it needs the list, a name cut to 8 letters, into a
table of 50 (0x410730, at 0x498918), counting the players and the past
winners among them (0x4a1f28, 0x49d6dc) *(from the code)*. It writes a
player by looking through the sections for the same name, letter for
letter, capitals counting, and failing that takes the first empty one;
with all 50 full, the player with the least won over the six lengths
gives up theirs (0x410480, 0x410710) *(from the code)*. A game writes
each person twice: as it starts (0x4110a6), and at its end, when each
one's winnings are added to the game length's number and one to its
count of games (0x41b6a2); the computer players aren't written, and the
place's count goes up by one (0x410340) *(from the code)*.

A typed name starts a record of its own, holding only the name
(0x4175b2), and nothing looks for it among those kept; a past winner
picked for a tournament brings their record with them (0x41694e)
*(from the code)*. So a tournament adds to what its players had, but a
Normal or Solo Game with a name already kept writes that name's section
over with nothing as it starts: tom's $22,050 from a Solo Game showed in
Career Statistics in the next run, and was gone, with his game, once
another Solo Game for "tom" had been set up. Whether that's the original
too, or something of Reluva's, isn't known.

Closing by Exit writes to `wheel.ini` too: a `[Global Pathnames]`
section with `Path0=C:\`, in a save that had no file before. These are
the folders it looks in, read as it starts ([hosting.md](hosting.md));
as the window closes it writes each one back as `Path0`, `Path1` and on,
and takes away the next (0x454c40, 0x44fd90) *(from the code)*. With
none in the file it uses its own folder, in Reluva `C:\`.

## In Reluva

Nothing of this is Reluva's: the game's program runs it all
([hosting.md](hosting.md)). `reluva-tool artech run` gives it input at
set times (`-click`, `-key`, `-type`), and on the fixed clock a run
repeats exactly, so the same input plays the same game:
the game-files test's `match` step.

## Sources and checks

- Runs of `reluva-tool artech run -fixed-clock 80000`, their frames
  looked at, a second apart; the puzzles found in `Regular.bin` and
  `Bonus.bin` by their categories and words' lengths.
- The puzzle draw: `Wheel3.exe`'s code at the addresses given, and a
  count of the calls to `rand()` in a run (a local change to `run`, not
  kept), each draw's puzzle worked out from the seed and checked against
  the board shown: Regular.bin's 43, 2186, 1472, 951 and 576, Bonus.bin's
  61.
- The Bonus Question: the Hawaii recording (the panel, the answers, the
  click), and the match's run.
- The tournament's list: `Wheel3.exe`'s code at the addresses given,
  its help text, and runs from a `wheel.ini` written for them.
- The Contestant Exam's pass mark, clock and introduction: the code at
  the addresses given, and runs with 12 and 11 right, with its time run
  out, and with its sound kept, matched against the archive's entry;
  the words by `faster-whisper`'s `small.en` model on that entry.
- What `wheel.ini` keeps: the code at the addresses given, and runs
  each started from the save the last left.
- Two or three people, and a computer ahead: the code at the addresses
  given, and 3-round games played by two people and by three through to
  the Bonus Round, by one person behind a computer player, with the
  last puzzle solved by each, and by one tied with it, some run again
  watching the program's own variables.
- Exit's question and the closing: the code at the addresses given,
  and runs answering NO and YES, and with input during the movies and
  the credits, Up held among them; the goodbye's file from a run that
  reported the files it opened (a local change, not kept).
- The places: the code at the addresses given, the place screen
  stepped through all ten, and a Solo Game played in each place but
  Hawaii.
- The timer's unit and the PAUSED screen: the code at the addresses
  given, and runs of `run` changed (not kept) to report the count, with
  Escape and RESUME GAME; QUIT GAME answered YES and NO.
- The game lengths: the code at the addresses given, and Normal Games
  in the Short 10 and Extended 20 Minute Games left alone, and in the 4
  Round Game played through, the first two run again watching the
  timer's flag and the round.
- Nothing else here is from the program's code yet, nor checked against
  the original running on Windows.

## Open questions

- What the computer players' levels above 1 are for: the set-ups
  seen give 1 only.
- Whether the original's 16 ms timer keeps time as Reluva's does
  ([A timed game](#a-timed-game)).
- Whether the original also gives a turn 10 seconds until Options is
  opened, or Reluva starts its data unlike Windows does.
- Whether the original also shows the player whose turn it was as
  WINNER when a computer player wins, though another player is ahead.
- Whether the original also loses a typed name's past games, or the
  set-up offers past players some way not found yet.
- Whether the other three goodbyes play as `vfb087.avi` does: a run
  with a fixed clock gets that one each time.
