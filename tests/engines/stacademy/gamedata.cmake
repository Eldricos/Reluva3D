# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Starfleet Academy's engine test with the game's own files: an import is
# recognised, and every file in it whole. See
# docs/engines/stacademy/TESTING.md.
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
endif()

gamedata_end("${release}" "1.00")
