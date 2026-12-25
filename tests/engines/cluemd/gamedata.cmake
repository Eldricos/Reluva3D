# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Clue: Master Detective's engine test with the game's own files. See
# docs/engines/cluemd/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding EGACLUE.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "cluemd/cluemd: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Clue: Master Detective wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
    record_run(files "Every file" cluemd verify "${game_dir}")
endif()

gamedata_end("${release}" "english")
