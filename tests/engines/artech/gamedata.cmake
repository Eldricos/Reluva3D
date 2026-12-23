# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Wheel of Fortune 2003's engine test with the game's own files: one step
# each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/artech/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/artech/games/wof2003/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_WOF2003), or the launcher's entry for it: an import of the CD,
# holding Wheel3.exe, Regular.bin, Data and Video. Without either the step
# is skipped. Nothing is written there: what the game saves goes to the
# build's output folder.
#
# Each step runs reluva-tool's artech commands on the game:
#   release   what the game is (detect), Verify Game Files and what's
#             missing (verify)
#   archives  the three data archives' tables (dat-list)
#   puzzles   Regular.bin's and Bonus.bin's puzzles (puzzles)
#   movies    every movie decoded (movies)
#   start     Wheel3.exe run to its main menu, 40 seconds, a frame kept a
#             second (run -fixed-clock)
#   intro-click
#             the start-up with a click during Infogrames' movie, which
#             goes straight to the main menu; a frame kept each 0.5 s
#   intro-key the start-up with Escape during Artech's movie, the same
#   opening   a game's opening movie and its place's, a click and Escape
#             during them doing nothing; a frame kept each second from
#             60 s
#   options   the Options screen: each response time, sound off and on,
#             and its defaults; a frame kept each second from 20 s
#   options-game
#             a response time of 10 seconds and the sound off, then a
#             Solo Game left alone: silent, its turns shorter; what it
#             played kept too, a frame kept each 2 seconds from 20 s
#   help      the Help screen's 13 pages, round, back, and opened again;
#             a frame kept each 1.5 seconds from 30 s
#   exit      Exit answered NO, then YES: the closing movies and credits,
#             to the program's own end, with what it played; a frame kept
#             each 2 seconds from 24 s
#   exit-up   YES, and Up held in the credits, which speeds them; a
#             frame kept each 2 seconds from 50 s
#   exit-key  YES, and a key during the closing movies, which ends the
#             credits as they start; a frame kept each second from 34 s
#   scores    what wheel.ini keeps from one run to the next: solo's game,
#             then runs from its save: Career Statistics, the same name
#             set up again, and Career Statistics once more
#   match     a 5-round Normal Game played through by clicks and keys at
#             set times, a frame kept each 10 seconds (run -fixed-clock)
#   ten-thousand
#             the same game played another way: onto $10,000 and
#             Bankrupt, a Bonus Question answered wrong, and the Bonus
#             Round lost; a frame kept each 10 seconds
#   computer-ahead
#             a 3-round Normal Game a computer player wins ahead of the
#             one person, with no Bonus Round, the person shown as
#             WINNER; a frame kept each 10 seconds
#   computer-solves
#             the same game with a computer player solving the last
#             puzzle, named WINNER; a frame kept each 10 seconds
#   computer-tie
#             the same game with the person tied with that computer
#             player: the person wins and plays the Bonus Round; a frame
#             kept each 10 seconds
#   two-people
#             a 3-round Normal Game for two people and the computer, each
#             person solving, and the winner's Bonus Round; a frame kept
#             each 6 seconds
#   three-people
#             the same for three people, no computer, all three ending
#             level and the first taking the Bonus Round; a frame kept
#             each 6 seconds
#   length-short
#             a Normal Game of the Short 10 Minute Game, one person left
#             alone: its timer's Hurry-up Round in round 2; a frame kept
#             each 10 seconds
#   length-extended
#             the same in the Extended 20 Minute Game: the Hurry-up Round
#             in round 3; a frame kept each 10 seconds
#   pause     length-short's game paused by Escape during a turn and
#             resumed: the PAUSED screen, and the game's timer put back as
#             it was; a frame kept each 2 seconds from 200 s
#   pause-quit
#             the same, QUIT GAME and YES: the game ended, the main menu,
#             and the game counted in wheel.ini; a frame kept each 2
#             seconds from 236 s
#   pause-no  QUIT GAME and NO: the game going on; a frame kept each 2
#             seconds from 236 s
#   length-four
#             three-people's game in the 4 Round Game: the Bonus Round
#             after round 4; a frame kept each 6 seconds
#   solo      a Solo Game played through, with spins, and its Bonus Round
#             won; a frame kept each 6 seconds
#   solo-quit solo's game quit by the PAUSED screen in round 3; a frame
#             kept each 2 seconds from 296 s
#   solo-out  a Solo Game left alone until its free spins run out; a
#             frame kept each 5 seconds
#   career    Career Statistics from a save of twelve players: each game
#             length's list, and the scroll bar; a frame kept each 1.5
#             seconds from 24 s
#   place-list
#             the place screen stepped through all ten, Great Outdoors
#             opened by the save; a frame kept each second from 50 s
#   place-outdoors, place-orient, place-adventure, place-retro,
#   place-europe, place-cars, place-vegas, place-orleans, place-winter
#             solo-out's game in each place but Hawaii, counted in its
#             place's number in wheel.ini; a frame kept each 10 seconds
#   tournament
#             a tournament of three past winners played to its end: the
#             timer's Hurry-up Round and the Bonus Round won; a frame
#             kept each 6 seconds
#   tournament-list
#             the tournament's list from a save of players with games
#             and no money; a frame kept each second from 26 s
#   tournament-hurry
#             the same tournament's Hurry-up Round played by all three; a
#             frame kept each 2 seconds from 1276 s
#   tournament-lost
#             the same tournament, its Bonus Round lost on time; a frame
#             kept each 10 seconds from 1390 s
#   exam      the Contestant Exam passed with 12 of its 16 puzzles, the
#             fewest that pass; a frame kept each 2 seconds from 24 s
#   exam-fail the Contestant Exam failed with 11; a frame kept each 2
#             seconds from 24 s
#   exam-timeout
#             the Contestant Exam left to run out of time with 12 right,
#             and passed; a frame kept each 4 seconds from 24 s
#   exam-intro
#             the Contestant Exam's title, with what it played: Charlie's
#             introduction; a frame kept each 2 seconds from 24 s
# A command that fails fails the step. What each prints (the game's folder
# taken out) is checksummed, with a summary line, into a record, with a
# checksum of each frame kept: tests/engines/artech/data/gamedata/<release>/
# <step>.txt. The step passes when its record is the same as the committed
# one. Records so far: english (the English CD, imported on Linux); make
# others with RELUVA_GAMEDATA_UPDATE=1, and check them (TESTING.md).
#
# The runs use the fixed clock (time follows the instructions run, and the
# date is fixed), so each repeats exactly on one machine. The game's code
# calls the x87's sin, cos and the like, which Reluva works out with the
# system's maths library: on another system the last bit can differ, and a
# run can then go a little differently with nothing broken. Keep a baseline
# of your own there (RELUVA_GAMEDATA_RECORDS, docs/DEVELOPMENT.md).
#
# Environment: RELUVA_WOF2003, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import of the CD, holding Wheel3.exe, Regular.bin, Data and Video")

# What the game is: the record's folder is named after its language
# ("english"), or "unknown" for a release Reluva's table doesn't have.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "artech/wof2003: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Wheel of Fortune 2003 isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
set(slug "unknown")
if(release MATCHES "\\(en, windows\\)")
    set(slug "english")
endif()

# A run of Wheel3.exe on the fixed clock from a new save folder, with
# `args`: the record has its output and each frame kept. SAVE <text>
# starts the folder with that `wheel.ini`, for a game that needs past
# winners; FROM <name> with what an earlier run of the step left in its
# own; SOUND keeps what it played, as a wave file, in the record too.
function(record_game name)
    cmake_parse_arguments(PARSE_ARGV 1 game "SOUND" "SAVE;FROM" "")
    set(dir "${OUTPUT}/${STEP}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/save" "${dir}/frames")
    if(DEFINED game_SAVE)
        file(WRITE "${dir}/save/wheel.ini" "${game_SAVE}")
    endif()
    if(DEFINED game_FROM)
        file(GLOB kept "${OUTPUT}/${STEP}/${game_FROM}/save/*")
        file(COPY ${kept} DESTINATION "${dir}/save")
    endif()
    set(sound "")
    if(game_SOUND)
        set(sound -sound "${dir}/sound.wav")
    endif()
    record_run(${name} "instructions" artech run "${game_dir}" "${dir}/save" -fixed-clock 80000
               -frames "${dir}/frames" ${sound} ${game_UNPARSED_ARGUMENTS})
    if(game_SOUND)
        record_file("${name}.sound" "${dir}/sound.wav")
    endif()
    file(GLOB frames "${dir}/frames/*.png")
    list(SORT frames)
    foreach(frame IN LISTS frames)
        get_filename_component(leaf "${frame}" NAME_WE)
        record_file("${name}.${leaf}" "${frame}")
    endforeach()
    # What the game keeps: its settings and, once a game's played, each
    # player's winnings and games by format.
    foreach(kept wheel.ini)
        if(EXISTS "${dir}/save/${kept}")
            record_file("${name}.${kept}" "${dir}/save/${kept}")
        endif()
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

# A Solo Game's set-up: the 5-round game, "tom", Hawaii; and the input
# that plays it through (solo).
# A tournament's three past winners (0x4108a0: $50,000 or more), and its
# game to the Bonus Round's letters, shared by tournament and
# tournament-lost.
set(tournament_save "")
set(slot 0)
foreach(winner ann bob cal)
    math(EXPR slot "${slot} + 1")
    string(APPEND tournament_save "[Player ${slot}]\nName=${winner}\n"
           "Winnings By Format=0 0 0 0 0 60000\nGames Completed By Format=0 0 0 0 0 1\n")
endforeach()
set(tournament_rounds
    -click 25 395 312 -click 33 380 274 -click 42 380 274 -click 51 380 274
    -click 62 400 432
    -click 112.5 557 382 -type 115 modelannanicolesmith -key 123.5 enter
    -click 199.5 557 382 -type 202 nowshowingintheaterseverywhere -key 214 enter
    -click 301 557 382 -type 303.5 jeeperscreepers -key 311 enter
    -click 391 557 382 -type 393.5 lemonlimesoranges -key 401 enter
    -click 500.5 557 382 -type 503 minorityreport -key 509.5 enter)
set(tournament_play
    ${tournament_rounds}
    -key 1280 r -type 1285.5 chaliebown -key 1292 enter
    -key 1400 w -key 1401.5 d -key 1403 b -key 1404.5 a)
set(solo_name -click 22 400 272 -click 28 250 275 -click 30 250 275 -click 33 400 430
              -key 42 t -key 43 o -key 44 m -key 46 enter)
set(solo_setup ${solo_name} -click 52 400 430)
set(pause_play
    -click 22 400 230 -click 30 232 337 -click 36 250 275 -click 41 400 430
    -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430 -key 205 escape)
set(solo_two_rounds
    -click 93.5 557 382 -type 96 bananasplitpeasoup -key 102.5 enter
    -click 178.6 557 382 -type 181 thelandofthefree -key 187 enter
    -click 207 400 453)
set(solo_play
    ${solo_two_rounds}
    -click 283.5 400 337 -key 298.7 d
    -click 303 557 382 -type 305.5 theamageisone -key 311.5 enter
    -click 381.5 400 337 -key 396.5 g
    -click 400.5 557 382 -type 403 housewarminift -key 409.5 enter
    -click 458.3 557 382 -type 460.8 misspiggybank -key 466.5 enter
    -key 552 d -key 553.5 c -key 555 m -key 556.5 a -type 561 i -key 564.5 enter)

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
    # Verify Game Files, and nothing said to be missing: every file there
    # and whole, the movies too.
    record_run(verify "all there and whole" artech verify "${game_dir}")
elseif(STEP STREQUAL "archives")
    foreach(archive menus wheel Vanna)
        file(GLOB found "${game_dir}/Data/${archive}.dat")
        if(NOT found)
            message(FATAL_ERROR "Data/${archive}.dat isn't in ${game_dir}")
        endif()
        record_run("${archive}.dat" "" artech dat-list "${found}")
    endforeach()
elseif(STEP STREQUAL "puzzles")
    record_run("Regular.bin" "" artech puzzles "${game_dir}/Regular.bin")
    record_run("Bonus.bin" "" artech puzzles "${game_dir}/Bonus.bin")
elseif(STEP STREQUAL "movies")
    record_run(movies "movies" artech movies "${game_dir}/Video")
elseif(STEP STREQUAL "start")
    record_game(start -seconds 40)
elseif(STEP STREQUAL "match")
    # Normal Game, one player, the 5-round game (twice left of Standard),
    # "tom", Hawaii. The puzzles and the landings follow from every call
    # to rand() before them (play.md); a spin clicked after a pick or the
    # clock waits for the next pick, which moves it one call or two.
    # Round 1 (Regular.bin's 43): $500, N; BUY A VOWEL, A; $500, S; then
    # Free Spin, L. His clock runs out, YES takes the free spin, and he
    # solves by the missing letters. Round 2 (207): $300 F, $800 R, $300
    # Y; an O bought; solved once the clock and a pick have gone, so
    # round 3 is a Fill in the number puzzle (530). There Tom spins after
    # the turn's first pick, onto the Jackpot, N, and solves: the Bonus
    # Question, B clicked. Round 4 (2289): after the first pick, the top
    # value, $5,000, T; an O bought; the Prize, P; solved. Round 5 (198):
    # a computer player on Bankrupt; on Tom's second turn $400, M, and
    # solved, which keeps the Bonus Round's prize off the 11th, whose
    # movie the program has no name for. Then the Bonus Round (Bonus.bin's
    # 212, JUNKYARD): G, B, M and A picked, the rest typed. Back at the
    # main menu, its records kept, by 1305 s.
    # 1,315 seconds of the game's clock take longer than run_tool's half
    # hour on a slow machine.
    set(TOOL_TIMEOUT 3600)
    record_game(match -seconds 1315 -every 10
                -click 22 400 230 -click 30 232 337 -click 36 250 275 -click 38 250 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 135 395 342 -key 150 n -click 157 250 380 -key 161.5 a -click 175.5 400 337
                -key 192 s -click 205.5 400 337 -key 220 l -click 254 245 325
                -click 256 557 382 -type 257.5 bpitpeoup -key 262 enter
                -click 412.2 400 337 -key 426.7 f -click 433.2 400 337 -key 447.7 r -click 454.2 400 337
                -key 468.7 y -click 475.7 250 380 -key 480.2 o
                -click 494.6 557 382 -type 495.8 tthaitae -key 499.2 enter
                -click 621 400 337 -key 635.5 n -click 648.5 557 382 -type 650 fatasia -key 654 enter
                -click 674 400 453
                -click 757.4 400 337 -key 774.4 t -click 780.7 250 380 -key 785.2 o -click 791.8 400 337
                -key 806.5 p -click 816 557 382 -type 817.5 rykeeanenmind -key 822.4 enter
                -click 1103.5 400 337 -key 1118 m -click 1124.5 557 382 -type 1125.75 thfifthtfrpri -key 1130.9 enter
                -key 1231 g -key 1232.5 b -key 1234 m -key 1235.5 a -type 1240 jukyd -key 1243.5 enter)
elseif(STEP STREQUAL "ten-thousand")
    # The match's set-up; then Tom solves round 1 (43) at once, which
    # brings round 2 on so early that the spin after his turn's first
    # pick is the 38th call to rand(), onto the $10,000 wedge at 39,
    # only on round 2's wheel. T, and the missing letters typed: Enter
    # once they've flown in. Round 3 (344), the Jackpot round, where a
    # letter is taken only from about 15 seconds after the spin: $300 R,
    # $300 T, an A bought; the fourth spin clicked after the clock, so
    # held to the next pick and the 89th call, onto Bankrupt with $650.
    # On his next turn he solves, and the score screen shows the $11,000
    # of rounds 1 and 2 kept. Round 4 (1991), a Who is it? puzzle, starts
    # with Tom: solved at once, and the Bonus Question answered wrong, A
    # (C is right). Round 5 (144), a Slogan, solved at once on Tom's
    # first turn: it brings no Bonus Question, the game having asked one.
    # The Bonus Round (Bonus.bin's 133, HE WON'T BUDGE): C, D, M and A
    # picked, and JUDGE given, so it's lost. Back at the main menu, its
    # records kept, by 955 s.
    record_game(ten-thousand -seconds 960 -every 10
                -click 22 400 230 -click 30 232 337 -click 36 250 275 -click 38 250 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 135 557 382 -type 137.5 bananasplitpeasoup -key 143.6 enter
                -click 271.6 400 337 -key 286.1 t
                -click 302.5 557 382 -type 304.5 auhorroberlouissevenson -key 314 enter
                -click 423.5 400 337 -key 439 r -click 445.6 400 337 -key 461.1 t
                -click 467.6 250 380 -key 472.1 a -click 486 400 337
                -click 583.5 557 382 -type 586 eepde -key 589.5 enter
                -click 662.5 557 382 -type 665 shecreatedtheamericanflag -key 675 enter
                -click 696 400 378
                -click 792.7 557 382 -type 795.2 adifferentkindofcar -key 803.5 enter
                -key 905 c -key 906.5 d -key 908 m -key 909.5 a -type 914 hwojug -key 917.5 enter)
elseif(STEP STREQUAL "computer-ahead")
    # Normal Game, one person, the 3 Round Game, "tom", Hawaii. Tom lets
    # round 1 (BEFORE & AFTER) go by, and the second computer player wins
    # it, $2,100. In round 2 (Regular.bin's 356) his first turn comes at
    # about 848 s, after a computer's Bankrupt, and he solves by the
    # missing letters; in round 3 (1155) at about 981 s, the two Ls up.
    # TOM $1,000, COMPUTER $0, COMPUTER $2,100: the computer wins
    # (0x41ece8), so there's no Bonus Round (0x41ede8, 0x4185b1), but the
    # WINNER box shows Tom, whose turn it was (0x4086b4), with $1,000; the
    # main menu by 1027 s.
    set(TOOL_TIMEOUT 3600)
    record_game(computer-ahead -seconds 1035 -every 10
                -click 22 400 230 -click 30 232 337 -click 36 555 275 -click 38 555 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 849 557 382 -type 851 gttggdghtp -key 856 enter
                -click 982 557 382 -type 984 juniorcoege -key 989 enter)
elseif(STEP STREQUAL "computer-solves")
    # computer-ahead's game with round 3 left to the computers: the
    # second solves it on its own turn at about 1340 s. TOM $500,
    # COMPUTER $0, COMPUTER $3,700; the WINNER box names the player whose
    # turn it was (0x4a53b0, 0x4086b4), here the winner too, and there's
    # no Bonus Round; the main menu by 1386 s.
    set(TOOL_TIMEOUT 3600)
    record_game(computer-solves -seconds 1395 -every 10
                -click 22 400 230 -click 30 232 337 -click 36 555 275 -click 38 555 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 849 557 382 -type 851 gttggdghtp -key 856 enter)
elseif(STEP STREQUAL "computer-tie")
    # computer-ahead's game to round 3, where Tom makes $1,600 for a tie
    # on $2,100. Each spin lands where rand()'s next call says, modulo
    # 72; a spin takes 3 calls, its landing another, and a letter 2, so
    # these land on $900 (N), $600 (R) and, spun at once before the
    # turn's next pick, $600 again (C); U and I bought take it to $1,600.
    # TOM $2,100, COMPUTER $0, COMPUTER $2,100: the first with the most
    # wins (0x41ece8), Tom, and plays the Bonus Round (FLOWER, Bonus.bin
    # 351), solved with B, C, D and A called, for a $20,000 trip; WINNER
    # with $22,100, the main menu by 1249 s.
    set(TOOL_TIMEOUT 3600)
    record_game(computer-tie -seconds 1260 -every 10
                -click 22 400 230 -click 30 232 337 -click 36 555 275 -click 38 555 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 849 557 382 -type 851 gttggdghtp -key 856 enter
                -click 990 400 337 -key 1006 n -click 1014 400 337 -key 1030 r
                -click 1035 400 337 -key 1051 c
                -click 1057 250 380 -key 1061 u -click 1067 250 380 -key 1071 i
                -click 1077 557 382 -type 1079 jooege -key 1083 enter
                -key 1190 b -key 1191.5 c -key 1193 d -key 1194.5 a -type 1199 fow -key 1202.5 enter)
elseif(STEP STREQUAL "two-people")
    # Normal Game for two people (the middle of the three buttons,
    # 0x416740), the 3 Round Game (twice right of Standard), "ann" and
    # "bob", one name after the other (0x411a63), Hawaii; the computer
    # makes the third. Each round starts on the next player: ann solves
    # round 1 (Regular.bin's 1232) at once, bob round 2 (1182); round 3
    # (967), a Jackpot round, starts with the computer, which calls an S
    # that isn't there, and ann solves it by its missing letters. ANN
    # $1,000, BOB $500: her Bonus Round (BALCONY, Bonus.bin 187): B, C, D
    # and A, then O and Y; the riverboat, $15,750. WINNER with $16,750,
    # the main menu by 602 s, and wheel.ini with both people in the 3
    # Round Game's number.
    set(TOOL_TIMEOUT 3600)
    record_game(two-people -seconds 610 -every 6
                -click 22 400 230 -click 30 405 340 -click 36 555 275 -click 38 555 275 -click 41 400 430
                -key 50 a -key 51 n -key 52 n -key 54 enter -key 57 b -key 58 o -key 59 b -key 61 enter
                -click 67 400 430
                -click 133 557 382 -type 135 modelannanicolesmith -key 142 enter
                -click 224 557 382 -type 226 authorrobertlouisstevenson -key 237 enter
                -click 421 557 382 -type 423 hvygncmptymd -key 428.5 enter
                -key 535 b -key 536.5 c -key 538 d -key 539.5 a -type 544 oy -key 547.5 enter)
elseif(STEP STREQUAL "three-people")
    # Normal Game for three people (the last button), the 3 Round Game,
    # "ann", "bob" and "cal", Hawaii: no computer player. The rounds start
    # on each in turn, and each solves theirs at once for $500: round 1
    # (Regular.bin's 25), round 2 (1057), round 3 (2340), a Jackpot round.
    # All three end on $500, and the winner is the first with the most
    # (0x41ece8), ann: her Bonus Round (JADE, Bonus.bin 382): D, M, P and
    # A, then J; the trip, $19,000. WINNER with $19,500, the main menu by
    # 511 s, and wheel.ini with all three.
    set(TOOL_TIMEOUT 3600)
    record_game(three-people -seconds 520 -every 6
                -click 22 400 230 -click 30 575 340 -click 36 555 275 -click 38 555 275 -click 41 400 430
                -key 50 a -key 51 n -key 52 n -key 54 enter -key 57 b -key 58 o -key 59 b -key 61 enter
                -key 64 c -key 65 a -key 66 l -key 68 enter -click 74 400 430
                -click 141.5 557 382 -type 143.5 washingmachine -key 149.5 enter
                -click 224 557 382 -type 226 nowshowingintheaterseverywhere -key 237.5 enter
                -click 326 557 382 -type 328 jeeperscreepers -key 334.5 enter
                -key 444 d -key 445.5 m -key 447 p -key 448.5 a -type 453 j -key 455 enter)
elseif(STEP MATCHES "^length-(short|extended)$")
    # Normal Game, one person, "tom", Hawaii, the length one arrow from
    # the Standard 15 Minute Game: left, Short 10 (0x4a5440 = 2, 6,000
    # counts); right, Extended 20 (0, 15,000). Tom lets it all go by.
    # Round 1 (BEFORE & AFTER) starts the timer at 109 s (0x4186e3), and
    # its end sets the Hurry-up Round (0x419bd8) for the next turn
    # (0x41fb25), once the thread taking events is free: in the Short 10
    # it was starting a computer's turn (0x41fac0) when the count ran out
    # at 685 s. Short 10: set at 693 s in round 2 (GETTING A GOOD
    # NIGHT'S SLEEP), the computer's turn played out first, the Hurry-up
    # Round from about 800 s, and Vanna's closing movies by 1090 s, the
    # game already in wheel.ini. Extended 20: set at 1549 s (1,440 s, 24 minutes, on)
    # in round 3 (TAKING AN AFTERNOON NAP), the main menu by 1738 s. A
    # computer player wins each, so no Bonus Round; wheel.ini counts tom's
    # game in the length's place.
    set(TOOL_TIMEOUT 3600)
    if(STEP STREQUAL "length-short")
        set(arrow 250)
        set(seconds 1100)
    else()
        set(arrow 555)
        set(seconds 1745)
    endif()
    record_game(${STEP} -seconds ${seconds} -every 10
                -click 22 400 230 -click 30 232 337 -click 36 ${arrow} 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430)
elseif(STEP STREQUAL "pause")
    # length-short's game, Escape at 205 s, during a computer's turn: the
    # key (VK 0x1b, code 0x1d by 0x46b0d8) opens the PAUSED screen over
    # the game (0x4182fc) once the turn's start is done, at 210 s. Its
    # set-up keeps the eight timers' counts and stops their events
    # (0x40bfe0); RESUME GAME, clicked at 240 s, puts them back (0x40c999),
    # so the game's timer loses the 32 s paused, and the game goes on.
    set(TOOL_TIMEOUT 3600)
    record_game(pause -seconds 262 -every 2 -from 200 ${pause_play} -click 240 400 322)
elseif(STEP MATCHES "^pause-(quit|no)$")
    # pause's game, QUIT GAME at 240 s (0x40c323): the screen asks ARE
    # YOU SURE YOU WANT TO QUIT GAME? (0x4947cc set), YES and NO its only
    # answers (0x40c9e4). YES, at 245 s (0x40c410), closes it with 1, and
    # the game screen (0x418313) ends the game: Vanna waving with the
    # turn's $400, the main menu by 253 s, and wheel.ini with the game
    # completed in the Short 10's place, $0. NO (0x40c469) closes it
    # with 0, as RESUME GAME does, and the game goes on.
    set(TOOL_TIMEOUT 3600)
    if(STEP STREQUAL "pause-quit")
        set(answer 343 339)
    else()
        set(answer 470 339)
    endif()
    record_game(${STEP} -seconds 262 -every 2 -from 236 ${pause_play} -click 240 400 296 -click 245 ${answer})
elseif(STEP STREQUAL "length-four")
    # three-people's game in the 4 Round Game, three arrows left of the
    # Standard 15 Minute Game (0x4a5444 = 4), its input a second later
    # from the length on. Rounds 1 to 3 as there, a prize shown before
    # round 4 (skiing, $4,150), and round 4 (LEMON LIMES & ORANGES) solved
    # by ann. The last round played turns the next draw to Bonus.bin
    # (0x41b64b): ann's Bonus Round, RING FINGER (Bonus.bin 417), D, M, P
    # and A, then I, G, F, I and G; $15,500. WINNER with $16,500, the main
    # menu by 595 s, and wheel.ini with the three in the fifth length.
    set(TOOL_TIMEOUT 3600)
    record_game(length-four -seconds 605 -every 6
                -click 22 400 230 -click 30 575 340 -click 36 250 275 -click 38 250 275 -click 40 250 275
                -click 42 400 430
                -key 51 a -key 52 n -key 53 n -key 55 enter -key 58 b -key 59 o -key 60 b -key 62 enter
                -key 65 c -key 66 a -key 67 l -key 69 enter -click 75 400 430
                -click 142.5 557 382 -type 144.5 washingmachine -key 150.5 enter
                -click 225 557 382 -type 227 nowshowingintheaterseverywhere -key 238.5 enter
                -click 327 557 382 -type 329 jeeperscreepers -key 335.5 enter
                -click 414 557 382 -type 416 lemonlimesoranges -key 423 enter
                -key 535 d -key 536.5 m -key 538 p -key 539.5 a -type 544 igfig -key 547 enter)
elseif(STEP STREQUAL "solo")
    # Solo Game, the 5-round game, "tom", Hawaii: no count of people to
    # ask, so the set-up is quicker. Tom plays alone, and the puzzles are
    # drawn as in a Normal Game: round 1 (43) solved at once; round 2
    # (588), Next line please, solved once Vanna's picture has gone from
    # the board (SOLVE isn't taken before), and its Bonus Question
    # answered right, B, $4,000. Round 3 (1095), the Jackpot round: a
    # spin lands on $600, D shows twice, and he solves, $5,200. Round 4
    # (1678): $300, G twice, solved, $5,800. Round 5 (137) solved at once,
    # $6,300. The Bonus Round, ISLAND (Bonus.bin 210): D, C, M and A, then
    # I; its prize, the riverboat, $15,750. WINNER with $22,050, the main
    # menu by 613 s, and wheel.ini. A frame each 6 seconds catches the
    # score screens, about 3 seconds each.
    set(TOOL_TIMEOUT 3600)
    record_game(solo -seconds 620 -every 6 ${solo_setup} ${solo_play})
elseif(STEP STREQUAL "solo-quit")
    # solo's game to round 3, $4,000 won, its spin on $600 and the D
    # twice, $1,200 in the round; then Escape, QUIT GAME and YES: Vanna
    # waving, the main menu by 330 s, and wheel.ini with the game
    # completed and the $4,000 in the Solo Game's place, Hawaii played;
    # the round's $1,200 is lost.
    set(TOOL_TIMEOUT 3600)
    record_game(solo-quit -seconds 360 -every 2 -from 296 ${solo_setup} ${solo_two_rounds}
                -click 283.5 400 337 -key 298.7 d
                -key 303 escape -click 315 400 296 -click 320 343 339)
elseif(STEP STREQUAL "solo-out")
    # The same Solo Game set up, then nothing: each turn's clock runs out
    # and takes one of the 11 FREE tokens, and the turn lost with none
    # left ends the game, in round 1, at about 356 s. WINNER with $0, the
    # main menu, and wheel.ini with tom's game.
    record_game(solo-out -seconds 376 -every 5 ${solo_setup})
elseif(STEP MATCHES "^place-")
    # The place is an index from 0 to 9 that starts on Hawaii, 6, and the
    # arrows step it round (0x411550). Great Outdoors, 7, is passed over
    # until wheel.ini's [Themes Played] counts a game in each of the other
    # nine (0x411620), so place-list and place-outdoors start from such a
    # save. Each place-* step plays solo-out's game there, ended by its
    # free spins, so that wheel.ini counts it in that place's number.
    # The place screen takes clicks from about 53 s.
    set(TOOL_TIMEOUT 3600)
    set(opened "[Themes Played]\nThemes Played=1 1 1 1 1 1 1 0 1 1\n")
    if(STEP STREQUAL "place-list")
        set(arrows "")
        foreach(i RANGE 0 9)
            math(EXPR at "53 + 2 * ${i}")
            list(APPEND arrows -click ${at} 555 275)
        endforeach()
        record_game(place-list SAVE "${opened}" -seconds 76 -every 1 -from 50 ${solo_name} ${arrows})
    else()
        set(save "")
        set(x 555)
        if(STEP STREQUAL "place-outdoors")
            set(clicks 1)
            set(save SAVE "${opened}")
        elseif(STEP STREQUAL "place-orient")
            set(clicks 1)
        elseif(STEP STREQUAL "place-adventure")
            set(clicks 2)
        elseif(STEP STREQUAL "place-retro")
            set(clicks 3)
        elseif(STEP STREQUAL "place-europe")
            set(clicks 4)
        elseif(STEP STREQUAL "place-cars")
            set(clicks 5)
        else()
            set(x 250)
            if(STEP STREQUAL "place-winter")
                set(clicks 1)
            elseif(STEP STREQUAL "place-orleans")
                set(clicks 2)
            else()
                set(clicks 3)
            endif()
        endif()
        set(arrows "")
        foreach(i RANGE 1 ${clicks})
            math(EXPR at "51 + 2 * ${i}")
            list(APPEND arrows -click ${at} ${x} 275)
        endforeach()
        math(EXPR at "${at} + 3")
        record_game(${STEP} ${save} -seconds 400 -every 10 ${solo_name} ${arrows} -click ${at} 400 430)
    endif()
elseif(STEP STREQUAL "tournament")
    # A tournament takes three past winners, and a player counts as one
    # with more than 5 games or $50,000 won (0x4108a0), so the save starts
    # with three of $60,000. Each pick leaves the list, so its first row
    # is clicked three times; then Hawaii and Done. The three are people,
    # in turn, and the game is the 15-minute one (0x412b20): ann solves
    # round 1 (1232) at once, bob round 2 (1057), cal round 3 (2340), ann
    # round 4 (2434); in round 5 (2469) bob's and cal's clocks run out and
    # ann solves, so no two tie. Round 6 (2094) is left to go round until
    # the game's timer, 12,000 counts of 96 ms from round 1, sounds at
    # about 1,250 s. In the Hurry-up Round Vanna spins $300 and ann types
    # R, two of them, $600; the solve starts by itself and she types the
    # rest. She wins, $2,100, and her Bonus Round (WARDROBE, Bonus.bin 6:
    # W, D, B and A, then O) pays $15,000. WINNER with $17,100 is the last
    # frame, and wheel.ini keeps all three in the second game length. The
    # score screens show for about 4 seconds; a frame each 6 seconds
    # catches those after rounds 1, 2, 3 and 5.
    set(TOOL_TIMEOUT 3600)
    record_game(tournament SAVE "${tournament_save}" -seconds 1470 -every 6 ${tournament_play}
                -type 1409 o -key 1412.5 enter)
elseif(STEP STREQUAL "tournament-list")
    # The tournament's list from players with no money: more than 5
    # games completed in all the lengths puts one on it (0x4108a0), so
    # ann, with 6 in one, and bob, with 3 in each of two, are listed,
    # and cal, with 5, isn't; dan, with $60,000 and one game, is.
    string(CONCAT list_save
        "[Player 1]\nName=ann\nWinnings By Format=0 0 0 0 0 0\nGames Completed By Format=0 0 0 0 0 6\n"
        "[Player 2]\nName=bob\nWinnings By Format=0 0 0 0 0 0\nGames Completed By Format=3 0 0 0 0 3\n"
        "[Player 3]\nName=cal\nWinnings By Format=0 0 0 0 0 0\nGames Completed By Format=0 0 0 0 0 5\n"
        "[Player 4]\nName=dan\nWinnings By Format=0 0 0 0 0 60000\nGames Completed By Format=0 0 0 0 0 1\n")
    record_game(tournament-list SAVE "${list_save}" -seconds 32 -every 1 -from 26 -click 25 395 312)
elseif(STEP STREQUAL "tournament-hurry")
    # The tournament's Hurry-up Round played by all three: ann types Z,
    # not in CHARLIE BROWN, and the turn goes to bob at 1,284 s; his C
    # pays the $300 and starts the solve, which he leaves, so DONE goes
    # and cal's turn begins at 1,312 s. A key while Vanna's tag is still
    # coming in is lost, so cal's R waits until 1,322 s: two, $600; she
    # types the rest and solves it, $500 to $1,100, and bob's $300 is
    # gone. Ann, ahead with $1,500, goes to the Bonus Round, whose
    # opening is the last frame.
    set(TOOL_TIMEOUT 3600)
    record_game(tournament-hurry SAVE "${tournament_save}" -seconds 1410 -every 2 -from 1276
                ${tournament_rounds} -key 1280 z -key 1290 c
                -key 1322 r -type 1327.5 haliebown -key 1333 enter)
elseif(STEP STREQUAL "tournament-lost")
    # The tournament again, its Bonus Round's letters picked and no answer
    # typed: the board waits about 40 seconds, then shows WARDROBE, the
    # prize's box dark, and WINNER with ann's $2,100 from the rounds; the
    # main menu by 1480 s, and wheel.ini keeps that.
    set(TOOL_TIMEOUT 3600)
    record_game(tournament-lost SAVE "${tournament_save}" -seconds 1490 -every 10 -from 1390 ${tournament_play})
elseif(STEP STREQUAL "career")
    # Career Statistics from a save of twelve players: ann with a game of
    # each length, bob and cal as after a Solo Game and a tournament, and
    # nine more in the 5-round game alone, their winnings out of the
    # file's order. The screen opens on the 15-minute game; the right
    # arrow goes through the lengths in wheel.ini's order to the 5-round
    # game, whose twelve, sorted by winnings, are more than its nine rows:
    # the scroll bar's down arrow moves one row, three times to the last
    # (a fourth does nothing), and up once. Then on round to Short 10 and
    # the 15-minute game, and BACK to the main menu.
    set(players "")
    set(slot 0)
    foreach(player "ann;1000 2000 3000 4000 5000 60000;1 2 3 4 5 6"
                   "bob;0 500 0 0 0 22050;0 1 0 0 0 1" "cal;0 0 0 0 0 0;0 0 0 0 0 1"
                   "dan;5000" "eve;45000" "fay;700" "gus;30000" "hal;12000" "ivy;90000"
                   "jay;100" "kim;8000" "lou;1500")
        list(GET player 0 name)
        list(GET player 1 won)
        list(LENGTH player fields)
        if(fields EQUAL 2)
            set(won "0 0 0 0 0 ${won}")
            set(games "0 0 0 0 0 1")
        else()
            list(GET player 2 games)
        endif()
        math(EXPR slot "${slot} + 1")
        string(APPEND players "[Player ${slot}]\nName=${name}\nWinnings By Format=${won}\n"
               "Games Completed By Format=${games}\n")
    endforeach()
    record_game(career SAVE "${players}" -seconds 68 -every 1.5 -from 24
                -click 25 400 352
                -click 31 555 77 -click 34 555 77 -click 37 555 77 -click 40 555 77
                -click 44 746 525 -click 46.5 746 525 -click 49 746 525 -click 51.5 746 525
                -click 54 746 130
                -click 57 555 77 -click 60 555 77 -click 63 720 37)
elseif(STEP STREQUAL "exam" OR STEP STREQUAL "exam-fail" OR STEP STREQUAL "exam-timeout")
    # The Contestant Exam: its title from about 31 s, the 5:00 clock from
    # about 42 s, four puzzles a page. Typing fills the blanks in order,
    # going on to the next puzzle by itself, so each page is typed in one
    # go: the missing letters of pages 1 to 3 (THING, PHRASE, TITLE), and
    # next to the next. Page 4 is left blank and Done ends it at about
    # 4:09. Twelve right passes (0x4025f9): Vanna with the address to
    # write to, then the main menu. In exam-fail the last letter of
    # BETTER HOMES AND GARDENS is wrong, and with eleven she is alone.
    # In exam-timeout Done isn't clicked: the clock reaches 0:00 at about
    # 328 s, and the answers are marked as for Done (0x403794).
    set(last n)
    set(every 2)
    set(done -click 90 665 532)
    if(STEP STREQUAL "exam")
        set(seconds 110)
    elseif(STEP STREQUAL "exam-fail")
        set(last x)
        set(seconds 102)
    else()
        set(seconds 350)
        set(every 4)
        set(done "")
    endif()
    record_game(${STEP} -seconds ${seconds} -every ${every} -from 24
                -click 25 400 392
                -type 44 oeipnemerifgmeiaaiehonlt -click 56 470 540
                -type 58 agierebaisoiclu -type 64 omoeowaeeheee -click 70 470 540
                -type 72 moydkoodwllhunn -type 78 akeeddedadbeehoeangae${last}
                -click 87 470 540 ${done})
elseif(STEP STREQUAL "exam-intro")
    # The exam's title, and over it menus.dat's entry 1862, a voice line
    # of 10.9 s (0x4034e5), from about 29.3 s; its end starts the clock
    # (0xfa, 0x4037b7), its 5:00 shown from about 41 s. The sound is kept
    # for its sake: the frames alone are those of exam.
    record_game(exam-intro SOUND -seconds 44 -every 2 -from 24 -click 25 400 392)
elseif(STEP STREQUAL "intro-click" OR STEP STREQUAL "intro-key")
    # Input during either start-up movie stops it and goes to the main
    # menu (0x40dd70), so a click during Infogrames' skips Artech's too:
    # the menu's set is up by 5.4 s rather than 17. A key does the same.
    if(STEP STREQUAL "intro-click")
        record_game(intro-click -seconds 12 -every 0.5 -click 4 100 550)
    else()
        record_game(intro-key -seconds 18 -every 0.5 -key 11 escape)
    endif()
elseif(STEP STREQUAL "opening")
    # The match's set-up, then gameopen.avi from about 63 s and Hawaii's
    # movie from about 77 s; the program waits for each to end
    # (0x435770) whatever is clicked or typed, and Vanna comes on at
    # about 93 s as without them.
    record_game(opening -seconds 100 -every 1 -from 60
                -click 22 400 230 -click 30 232 337 -click 36 250 275 -click 38 250 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 66 100 550 -key 80 escape)
elseif(STEP STREQUAL "options")
    # Options, at the main menu's top left. RESPONSE TIME's value goes
    # 15, 20, 25, 10 and back to 15 seconds; SOUND's ON, OFF, ON, OFF;
    # RESET TO DEFAULTS puts back 15 and ON; Done, and the main menu.
    # Nothing is written to the save: the options aren't kept.
    record_game(options -seconds 54 -every 1 -from 20
                -click 25 68 32
                -click 33 570 232 -click 35 570 232 -click 37 570 232 -click 39 570 232
                -click 41 580 280 -click 43 580 280 -click 44.5 580 280
                -click 46 400 402 -click 48 400 532)
elseif(STEP STREQUAL "options-game")
    # A response time of 10 seconds and the sound off, then solo-out's
    # Solo Game, 14 seconds later. A game takes both as it starts
    # (0x411169): the sound's volume goes to silence (0x447280), from the
    # opening at about 69 s on, and the turn gets 100 tenths of a second,
    # as a game does when Options hasn't been opened, not the 150 of 15.
    record_game(options-game SOUND -seconds 150 -every 2 -from 20
                -click 21 68 32
                -click 26 570 232 -click 27.5 570 232 -click 29 570 232
                -click 30 580 280 -click 31.5 400 532
                -click 36 400 272 -click 42 250 275 -click 44 250 275 -click 47 400 430
                -key 56 t -key 57 o -key 58 m -key 60 enter -click 66 400 430)
elseif(STEP STREQUAL "help")
    # Help, below Options. Next 13 times goes through its pages, Rules to
    # The Wheel (continued), and round to Rules (0x414710); Back twice
    # goes round the other way to The Wheel (0x4166e0); Done. Opened again
    # it shows Rules, but its page number was kept, so Next goes to The
    # Wheel (continued), not to Opening Choices.
    set(next "")
    foreach(at RANGE 34 70 3)
        list(APPEND next -click ${at} 690 275)
    endforeach()
    record_game(help -seconds 100 -every 1.5 -from 30
                -click 25 68 57 ${next} -click 73 110 275 -click 76 110 275 -click 79 400 530
                -click 84 68 57 -click 93 690 275 -click 96 400 530)
elseif(STEP STREQUAL "exit")
    # Exit, below Help: its question over the main menu (screen 7,
    # 0x40cc30). NO goes back to the menu; YES goes on to the closing
    # (screen 8, 0x4172b4): pa_part1, one of Vanna's four goodbyes by
    # rand() (0x40409d), vfb087 on this clock, and pa_part2 (0x403fc0),
    # then the credits over the control room. Their end closes the
    # program (0x4042b4), exit code 0: the run stops at about 207.7 s,
    # before its time is up.
    record_game(exit SOUND -seconds 215 -every 2 -from 24
                -click 25 68 78 -click 30 467 339 -click 34 68 78 -click 38 342 339)
elseif(STEP STREQUAL "exit-up")
    # The same YES, and Up held from 60 s in the credits: its press sets
    # their speed from 2 to 20 (0x4042dc, 0x404399 on its release), so
    # they go by and the program closes at about 89 s, not 207.7.
    record_game(exit-up -seconds 100 -every 2 -from 50
                -click 25 68 78 -click 30 467 339 -click 34 68 78 -click 38 342 339 -hold 60 up 50)
elseif(STEP STREQUAL "exit-key")
    # The same YES, and Escape at 42 s during Vanna's goodbye: the
    # movies play on (0x435770 waits on them alone), but the credits,
    # from about 52 s, end on it at once and fade, the program closing
    # at about 57 s.
    record_game(exit-key -seconds 70 -every 1 -from 34
                -click 34 68 78 -click 38 342 339 -key 42 escape)
elseif(STEP STREQUAL "scores")
    # What wheel.ini keeps, from one run to the next. scores-game is
    # solo's game, tom's $22,050 kept; scores-list, from its save, shows
    # him in Career Statistics' 5-round list (four times right of the
    # 15-minute one). scores-again sets up a Solo Game for "tom" once
    # more: a typed name starts a record of its own, nothing but the name
    # (0x4175b2), and the game's start writes it over the section of that
    # name (0x4110a6, 0x410480), so tom's past game and winnings are gone
    # before it's played; scores-after's list is empty.
    set(TOOL_TIMEOUT 3600)
    set(list -click 25 400 352 -click 30 555 77 -click 32 555 77 -click 34 555 77
             -click 36 555 77 -click 40 720 37)
    record_game(scores-game -seconds 620 -every 10 -from 590 ${solo_setup} ${solo_play})
    record_game(scores-list FROM scores-game -seconds 44 -every 2 -from 26 ${list})
    record_game(scores-again FROM scores-list -seconds 75 -every 5 -from 50 ${solo_setup})
    record_game(scores-after FROM scores-again -seconds 44 -every 2 -from 26 ${list})
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
