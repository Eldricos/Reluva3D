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
#   release   what the game is (detect)
#   archives  the three data archives' tables (dat-list)
#   puzzles   Regular.bin's and Bonus.bin's puzzles (puzzles)
#   movies    every movie decoded (movies)
#   start     Wheel3.exe run to its main menu, 40 seconds, a frame kept a
#             second (run -fixed-clock)
#   match     a 5-round Normal Game played through by clicks and keys at
#             set times, a frame kept each 10 seconds (run -fixed-clock)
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
# `args`: the record has its output and each frame kept.
function(record_game name)
    set(dir "${OUTPUT}/${STEP}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/save" "${dir}/frames")
    record_run(${name} "instructions" artech run "${game_dir}" "${dir}/save" -fixed-clock 80000
               -frames "${dir}/frames" ${ARGN})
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

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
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
    # "tom", Hawaii. Round 1 (Regular.bin's 43): a spin, $500, N typed;
    # BUY A VOWEL, A; a spin, Lose a Turn; solved on Tom's next turn.
    # Rounds 2 to 4 (2186, 1472, 951) solved on Tom's first turn. The
    # puzzles and the landings follow from every call to rand() before
    # them (play.md): round 4's answer given before the turn's second pick
    # puts round 5 on a Next line please puzzle (576). There Tom spins
    # $600 (Y), $500 (C), then, held past the clock, Bankrupt; on his next
    # turn $600 (T), then, held to the next pick, the Prize (F), and
    # solves by the missing letters: the Bonus Question, A clicked. Then
    # the Bonus Round (Bonus.bin's 95, WINNERS): G, B, M and A picked, W
    # and I typed. Back at the main menu, its records kept, by 1310 s.
    record_game(match -seconds 1325 -every 10
                -click 22 400 230 -click 30 232 337 -click 36 250 275 -click 38 250 275 -click 41 400 430
                -key 50 t -key 51 o -key 52 m -key 54 enter -click 60 400 430
                -click 135 395 342 -key 150 n -click 157 250 380 -key 161.5 a -click 170 400 337
                -click 354 557 382 -type 355.5 "banana split pea soup" -key 364 enter
                -click 549 557 382 -type 550.5 "fiji islands" -key 556 enter
                -click 663 557 382 -type 664.5 "washing cash machine" -key 673 enter
                -click 752 557 382 -type 753.5 "for external use only" -key 761 enter
                -click 902.5 400 337 -key 917 y -click 923.5 400 337 -key 938 c -click 951.5 400 337
                -click 1063.8 400 337 -key 1078.3 t -click 1091.8 400 337 -key 1106.3 f
                -click 1115.8 557 382 -type 1117.3 hddddddhdhdd -key 1123.5 enter -click 1142.5 400 378
                -key 1245 g -key 1246.5 b -key 1248 m -key 1249.5 a -type 1254 wi -key 1256.5 enter)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
