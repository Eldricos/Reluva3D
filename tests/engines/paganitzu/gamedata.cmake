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

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "files read" paganitzu files "${game_dir}")
elseif(STEP STREQUAL "screens")
    record_run(screens "messages drawn" paganitzu screens "${game_dir}")
elseif(STEP STREQUAL "sounds")
    record_run(sounds "sounds made" paganitzu sounds "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
