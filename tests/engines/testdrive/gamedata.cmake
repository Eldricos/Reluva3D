# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Test Drive's engine test with the game's own files. See
# docs/engines/testdrive/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding TDEGA.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "testdrive/testdrive: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Test Drive wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
endif()

gamedata_end("${release}" "1.1-ega")
