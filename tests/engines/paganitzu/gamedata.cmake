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
#   rooms      the same keys played in each room, by the rules alone (play)
#   whole      the part played from its first room to its last, by the keys in
#              tests/engines/paganitzu/data/part<number>-keys.txt (play); and in Part 3
#              by way of an other world, by part3-other-world-keys.txt
#   run        some of the game with its screen, menu and saved games, and all
#              that's around it: story, title, ending and high scores, and in
#              Part 2 its scenes with the skull and Al's dream, in Part 3 an
#              other world; and the story, title and ending in CGA (run)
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

# The keys of a file in data/.
function(read_keys file variable)
    file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/data/${file}" lines REGEX "^[^#]")
    list(JOIN lines " " joined)
    set(${variable} "${joined}" PARENT_SCOPE)
endfunction()
read_keys("part${part}-keys.txt" keys)

# A saved game the keys lead to: so many of their characters from the first room.
function(play_to length name)
    string(SUBSTRING "${keys}" 0 ${length} first_keys)
    run_tool(played paganitzu play "${game_dir}" 1 "${first_keys}" "${saves}/P${part}_GAME${name}.SAV")
endfunction()

# A picture every so many milliseconds, up to the last.
function(watch variable name every last)
    set(moves "")
    foreach(at RANGE ${every} ${last} ${every})
        math(EXPR seconds "${at} / 1000")
        list(APPEND moves ${every} "=${name}${seconds}")
    endforeach()
    set(${variable} "${moves}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "files read" paganitzu files "${game_dir}")
elseif(STEP STREQUAL "screens")
    record_run(screens "messages drawn" paganitzu screens "${game_dir}")
elseif(STEP STREQUAL "sounds")
    record_run(sounds "sounds made" paganitzu sounds "${game_dir}")
elseif(STEP STREQUAL "rooms")
    set(moves "R9 D9 L9 U9 .20 F D20 R20 U20 L20 F L15 D7 R15 U7 .40")
    if(part EQUAL 2)
        set(moves "R9 D9 L9 U9 .20 F D20 R20 A .60 U20 L20 F L15 D7 A R15 U7 .60")
    endif()
    foreach(room RANGE 1 20)
        record_run(room${room} "half steps" paganitzu play "${game_dir}" ${room} "${moves}")
    endforeach()
elseif(STEP STREQUAL "whole")
    record_run(whole "half steps" paganitzu play "${game_dir}" 1 "${keys}")
    if(part EQUAL 3)
        read_keys("part3-other-world-keys.txt" keys)
        record_run(other-world "half steps" paganitzu play "${game_dir}" 13 "${keys}")
    endif()
elseif(STEP STREQUAL "run")
    set(saves "${OUTPUT}/saves")
    file(REMOVE_RECURSE "${saves}")
    # High scores of its own, whatever the copy's are, with DOS's line ends on every system.
    file(MAKE_DIRECTORY "${saves}")
    file(CONFIGURE OUTPUT "${saves}/P${part}_HIGH.SCO"
         CONTENT "ONE\nTWO\nTHREE\nFOUR\n\n 50000 \n 4000 \n 300 \n 20 \n 1 \n" @ONLY NEWLINE_STYLE DOS)
    set(code_starts 1500 +Ctrl +A +L 300 -L -A -Ctrl 1000)
    set(wins F1 ${code_starts} +5 100 -5 100 +8 100 -8 100 +9 100 -9)
    if(part EQUAL 3)
        set(wins F1 ${code_starts} +6 100 -6 100 +8 100 -8 100 +9 100 -9)
    endif()
    # From the menu: quit, a name typed for the scores, and another game.
    set(quits F1 1500 Up 200 Up 200 =quit Enter 500 Enter 2000 =entry
        :Ab1x 300 Backspace 300 :- 300 =name Enter 2000 =scores Escape 1000 Up 200 Enter 3000 Enter 500)
    if(part EQUAL 1)
        # The logos, all of the story, the title left alone, and every page of its menu.
        record_run(title "the end" paganitzu run "${game_dir}" "${saves}" 0
                   400 =logo 3100 =story1 Enter 500 =story2 Enter 500 =story3 Enter 500 =story4 Enter 500 =story5
                   Enter 500 =story6 Enter 2000 =title 12000 =scores 8000 =makers 8000 =menu
                   Down 200 Enter 500 =scores2 Escape 300 Down 200 Enter 1500 =about1 Enter 500 =about2 Enter 2000
                   Up 200 Up 200 Enter 1500 =order1 Enter 500 =order2 Enter 500 =order3 Enter 500 =order4 Enter 2000
                   =title2 Escape)
        # Room 1's hint and a few steps; each of the menu's pages; a pause; the game saved in the fifth place.
        record_run(new "the end" paganitzu run "${game_dir}" "${saves}" 0
                   500 Escape 500 Escape 3500 Enter 1500 =starts 1500 =hint Enter 500
                   +Right 900 -Right =moved +Left 300 =left -Left P 600 =pause Enter 300
                   F1 1500 Down Down Enter 1500 =help Escape 1000
                   F1 1500 Down Down Down Enter 1000 =sound Escape 1000
                   F1 1500 =menu Enter 1500 Down Down Down Down Enter 1500 =saved)
        # The code for room 17, which is dark; and a life given up.
        record_run(resumed "the end" paganitzu run "${game_dir}" "${saves}" 5
                   1000 =resumed F1 ${code_starts} +7 100 -7 100 +1 100 -1 100 +7 100 -7 3000 Enter 1000 =dark
                   F6 3000 Enter 1000 =again)
        # Two rooms on: quit, and another game won by a code, with its ending.
        play_to(240 3)
        watch(ending ending 10000 290000)
        record_run(won "the end" paganitzu run "${game_dir}" "${saves}" 3
                   1000 ${quits} ${wins} ${ending} +N :n -N 2000 =title Escape 500 Escape)
    elseif(part EQUAL 2)
        record_run(title "the end" paganitzu run "${game_dir}" "${saves}" 0
                   400 =logo 3100 =story1 Enter 1500 =story2 Enter 2500 =story3 Enter 1500 =story4 Enter 2500 =story5
                   Enter 1500 =story6 Enter 1500 =story7 Enter 3000 =title 12000 =scores 8000 =makers 8000 =menu
                   Down 200 Enter 500 =scores2 Escape 300 Down 200 Enter 2500 =about1 Enter 1500 =about2 Enter 2000
                   Up 200 Up 200 Enter 1500 =order1 Enter 500 =order2 Enter 2000 =title2 Escape)
        # Room 1 left alone; a pause; each of the menu's pages; the game saved in the fifth place.
        record_run(new "the end" paganitzu run "${game_dir}" "${saves}" 0
                   500 Escape 500 Escape 3500 Enter 1500 =starts 2000 =later P 600 =pause Enter 300
                   F1 1500 Down Down Enter 1500 =help Escape 1000
                   F1 1500 Down Down Down Enter 1000 =sound Escape 1000
                   F1 1500 =menu Enter 1500 Down Down Down Down Enter 1500 =saved)
        # From before room 1's hint: the skull, page by page, and its points; then room 17 by its code, and a life given up.
        play_to(42 2)
        record_run(hint "the end" paganitzu run "${game_dir}" "${saves}" 2
                   1000 =resumed +Right 200 -Right 4000 =hint1 Enter 1500 =hint2 Enter 1500 =hint3 Enter 1500 =hint4
                   Enter 2000 =back F1 ${code_starts} +7 100 -7 100 +1 100 -1 100 +7 100 -7 3000 =room17 F6 3000 =again)
        # Before the way out of room 10, and before Al's dream in room 15.
        play_to(4117 3)
        watch(scene scene 10000 400000)
        record_run(middle "the end" paganitzu run "${game_dir}" "${saves}" 3 1000 =room10 +Right 400 -Right ${scene})
        play_to(6215 4)
        watch(dream dream 5000 65000)
        record_run(dream "the end" paganitzu run "${game_dir}" "${saves}" 4 1000 =room15 +Left 1500 -Left ${dream})
        # Room 3: Al killed by his amulet; quit, and another game won by a code, with its ending.
        play_to(618 3)
        watch(ending ending 10000 200000)
        record_run(won "the end" paganitzu run "${game_dir}" "${saves}" 3
                   1000 =room3 Space 1000 =amulet 1700 =killed ${quits} ${wins} ${ending}
                   +N :n -N 2000 =title Escape 500 Escape)
    else()
        set(story "")
        foreach(page RANGE 2 9)
            list(APPEND story Enter 2500 =story${page})
        endforeach()
        record_run(title "the end" paganitzu run "${game_dir}" "${saves}" 0
                   400 =logo 3100 =story1 ${story} Enter 3000 =title 12000 =scores 8000 =makers 8000 =menu
                   Down 200 Enter 500 =scores2 Escape 300 Down 200 Enter 2500 =about1 Enter 1500 =about2 Enter 2000
                   Up 200 Up 200 Enter 1500 =order1 Enter 500 =order2 Enter 500 =order3 Enter 2000
                   =title2 Escape)
        # What's said in room 1, and a few steps; each of the menu's pages; the game saved in the fifth place.
        record_run(new "the end" paganitzu run "${game_dir}" "${saves}" 0
                   500 Escape 500 Escape 3500 Enter 1500 =starts 1500 =said Enter 500
                   +Down 900 -Down =moved P 600 =pause Enter 300
                   F1 1500 Down Down Enter 1500 =help Escape 1000
                   F1 1500 Down Down Down Enter 1000 =sound Escape 1000
                   F1 1500 =menu Enter 1500 Down Down Down Down Enter 1500 =saved)
        # Beside the way to room 13's other world, into it and back; then room 20 by its code, whose blocks move.
        read_keys("part3-other-world-keys.txt" keys)
        string(SUBSTRING "${keys}" 0 345 keys) # its first paragraph
        run_tool(played paganitzu play "${game_dir}" 13 "${keys}" "${saves}/P3_GAME2.SAV")
        watch(blocks blocks 1000 6000)
        record_run(other-world "the end" paganitzu run "${game_dir}" "${saves}" 2
                   1000 =room13 +Left 200 -Left 1000 =turns 5000 =other F6 1000 =back 5000 =room13again
                   F1 ${code_starts} +8 100 -8 100 +2 100 -2 100 +0 100 -0 2000 ${blocks} F6 3000 =again)
        # Room 3: quit, and another game won by a code, with its ending, some of whose pages wait for a key.
        read_keys("part3-keys.txt" keys)
        play_to(1220 3)
        set(ending "")
        foreach(at RANGE 10 660 10)
            list(APPEND ending 10000 "=ending${at}")
            math(EXPR turns "${at} % 30")
            if(turns EQUAL 0)
                list(APPEND ending Enter)
            endif()
        endforeach()
        watch(after ending-after 10000 300000)
        record_run(won "the end" paganitzu run "${game_dir}" "${saves}" 3
                   1000 =room3 ${quits} ${wins} ${ending} ${after}
                   Enter 2000 =thanks Enter 2000 =goodbye Enter 4000 =title Escape 500 Escape)
    endif()
    # In CGA's colours: the story, the title and its pages, a room, the menu, and the ending by a code.
    set(story "")
    set(last_page 6)
    if(part EQUAL 2)
        set(last_page 7)
    elseif(part EQUAL 3)
        set(last_page 9)
    endif()
    foreach(page RANGE 2 ${last_page})
        list(APPEND story Enter 1500 =story${page})
    endforeach()
    record_run(cga-title "the end" paganitzu run "${game_dir}" "${saves}" 0 cga
               400 =logo 3100 =story1 ${story} Enter 3000 =title 12000 =scores 8000 =makers 8000 =menu
               Down 200 Down 200 Enter 2500 =about1 Enter 1500 =about2 Enter 2000
               Up 200 Up 200 Enter 1500 =order1 Enter 500 =order2 Enter 500 =order3 Enter 2000 =title2 Escape)
    set(ending "")
    if(part EQUAL 3)
        foreach(page RANGE 1 50)
            list(APPEND ending 2500 =ending${page} Space)
        endforeach()
    else()
        watch(ending ending 10000 300000)
    endif()
    record_run(cga-won "the end" paganitzu run "${game_dir}" "${saves}" 5 cga
               1000 =resumed Enter 500 F1 1500 =menu Escape 1000 ${wins} ${ending})
    file(READ "${saves}/P${part}_HIGH.SCO" scores)
    string(REGEX REPLACE "[\r\n]+" "," scores "${scores}")
    string(APPEND record "scores: ${scores}\n")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
