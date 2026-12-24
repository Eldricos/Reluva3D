# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Starfleet Academy's engine test with the game's own files: an import is
# recognised, every file in it whole, and the program run by a script to a
# new game's first menu. See docs/engines/stacademy/TESTING.md.
include("${HELPERS}")
gamedata_begin("an import of the game, holding sfa.exe and the folders cd1 to cd5")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "stacademy/stacademy: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Starfleet Academy wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
    record_run(files "" stacademy files "${game_dir}")
    record_run(verify "whole" stacademy verify "${game_dir}")
elseif(STEP STREQUAL "run")
    # A fixed clock, so the files opened, when, and the pictures repeat.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save")
    file(MAKE_DIRECTORY "${out}/save")
    set(record "")
    record_run(new_game "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/new-game.txt" -files
        -save "${out}/save" -shots "${out}")
    foreach(shot IN ITEMS menu film save)
        file(SHA256 "${out}/${shot}.png" sum)
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}${shot}: ${sum}\n")
    endforeach()
endif()

gamedata_end("${release}" "1.00")
