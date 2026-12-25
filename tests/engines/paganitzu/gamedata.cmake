# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Paganitzu engine's tests with the games' own files: one step each time
# ctest runs this script (cmake -P), as registered for each part by
# reluva_add_gamedata_test in src/engines/paganitzu/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and each part's TESTING.md in
# docs/engines/paganitzu/games/.
#
# The part's folder comes from the environment variable named by GAME_ENV
# (RELUVA_PAGANITZU1 to RELUVA_PAGANITZU3), or the launcher's entry for the
# game. Without either the step is skipped.
#
# Each step runs reluva-tool on the part:
#   release    what the game is (detect)
#   files      every numbered file read, with what it holds (files)
#   screens    every room and message drawn, for EGA and CGA (screens)
#   sounds     every sound made (sounds)
# and, for Part 1, which can be played:
#   rooms      the same keys played in each room, by the rules alone (play)
#   whole      Part 1 played from its first room to its last, by the keys in
#              tests/engines/paganitzu/data/part1-keys.txt (play)
#   run        some of the game with its screen, menu and saved games, and all
#              that's around it: story, title, ending and high scores (run)
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/paganitzu/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: part1-1.01, part1-1.02, part2-1.02, part3-1.02.
#
# Environment: RELUVA_PAGANITZU1 to RELUVA_PAGANITZU3, each part's folder;
# and those of the shared helpers (cmake/ReluvaGamedata.cmake):
# RELUVA_GAMEDATA_UPDATE=1, RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
string(REGEX MATCH "[1-3]$" part "${GAME}")
gamedata_begin("the one holding paga${part}.001 to paga${part}.016 and more")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "paganitzu/${GAME}: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Paganitzu Part ${part} isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\((1\\.[0-9]+)\\)")
    set(slug "part${part}-${CMAKE_MATCH_1}")
else()
    set(slug "unknown-release")
endif()

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/data/part1-keys.txt" keys REGEX "^[^#]")
list(JOIN keys " " keys)

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "files read" paganitzu files "${game_dir}")
elseif(STEP STREQUAL "screens")
    record_run(screens "messages drawn" paganitzu screens "${game_dir}")
elseif(STEP STREQUAL "sounds")
    record_run(sounds "sounds made" paganitzu sounds "${game_dir}")
elseif(STEP STREQUAL "rooms")
    foreach(room RANGE 1 20)
        record_run(room${room} "half steps" paganitzu play "${game_dir}" ${room}
                   "R9 D9 L9 U9 .20 F D20 R20 U20 L20 F L15 D7 R15 U7 .40")
    endforeach()
elseif(STEP STREQUAL "whole")
    record_run(whole "half steps" paganitzu play "${game_dir}" 1 "${keys}")
elseif(STEP STREQUAL "run")
    set(saves "${OUTPUT}/saves")
    file(REMOVE_RECURSE "${saves}")
    # High scores of its own, whatever the copy's are.
    file(WRITE "${saves}/P1_HIGH.SCO" "ONE\r\nTWO\r\nTHREE\r\nFOUR\r\n\r\n 50000 \r\n 4000 \r\n 300 \r\n 20 \r\n 1 \r\n")
    # The logos, all of the story, the title left alone, and every page of its menu.
    record_run(title "the end" paganitzu run "${game_dir}" "${saves}" 0
               400 =logo 3100 =story1 Enter 500 =story2 Enter 500 =story3 Enter 500 =story4 Enter 500 =story5
               Enter 500 =story6 Enter 2000 =title 12000 =scores 8000 =makers 8000 =menu
               Down 200 Enter 500 =scores2 Escape 300 Down 200 Enter 1500 =about1 Enter 500 =about2 Enter 2000
               Up 200 Up 200 Enter 1500 =order1 Enter 500 =order2 Enter 500 =order3 Enter 500 =order4 Enter 2000
               =title2 Escape)
    # Room 1's hint and a few steps; each of the menu's pages; a pause; the game saved in the fifth place.
    record_run(new "the end" paganitzu run "${game_dir}" "${saves}" 0
               500 Escape 500 Escape 3500 Enter 1500 =starts 1500 =hint Enter 500 +Right 900 -Right =moved +Left 300 =left -Left
               P 600 =pause Enter 300
               F1 1500 Down Down Enter 1500 =help Escape 1000
               F1 1500 Down Down Down Enter 1000 =sound Escape 1000
               F1 1500 =menu Enter 1500 Down Down Down Down Enter 1500 =saved)
    # The code for room 17, which is dark; and a life given up.
    record_run(resumed "the end" paganitzu run "${game_dir}" "${saves}" 5
               1000 =resumed F1 1500 +Ctrl +A +L 300 -L -A -Ctrl 1000
               +7 100 -7 100 +1 100 -1 100 +7 100 -7 3000 Enter 1000 =dark F6 3000 Enter 1000 =again)
    # Two rooms on: quit, a name typed for the scores, and another game. Then the code that wins it, and its
    # ending every ten seconds.
    string(SUBSTRING "${keys}" 0 240 two_rooms)
    run_tool(played paganitzu play "${game_dir}" 1 "${two_rooms}" "${saves}/P1_GAME3.SAV")
    set(ending "")
    foreach(at RANGE 10 290 10)
        list(APPEND ending 10000 "=ending${at}")
    endforeach()
    record_run(won "the end" paganitzu run "${game_dir}" "${saves}" 3
               1000 F1 1500 Up 200 Up 200 =quit Enter 500 Enter 2000 =entry
               :Ab1x 300 Backspace 300 :- 300 =name Enter 2000 =scores Escape 1000 Up 200 Enter 3000 Enter 500
               F1 1500 +Ctrl +A +L 300 -L -A -Ctrl 1000 +5 100 -5 100 +8 100 -8 100 +9 100 -9 ${ending}
               +N :n -N 2000 =title Escape 500 Escape)
    file(READ "${saves}/P1_HIGH.SCO" scores)
    string(REGEX REPLACE "[\r\n]+" "," scores "${scores}")
    string(APPEND record "scores: ${scores}\n")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
