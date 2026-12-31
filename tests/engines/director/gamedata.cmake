# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Director engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/director/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/director/games/battlegammon/TESTING.md.
#
# The game's folder (Battlegammon as Reluva imports it from its CD) comes
# from the environment variable named by GAME_ENV (RELUVA_BATTLEGAMMON), or
# the launcher's entry for the game. Without either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every member, frame and script of every movie and cast read to
#            its end, with a checksum of each file (director check -v)
#   opening  the logos and the opening film to the island menu: when each
#            frame comes, and a checksum of what it shows (director play)
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/director/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: english.
#
# Environment: RELUVA_BATTLEGAMMON, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Battlegammon.dxr")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "director/battlegammon: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Battlegammon isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English\\)")
    set(slug "english")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "files read" director check "${game_dir}" -v)
elseif(STEP STREQUAL "opening")
    record_run(opening "Start" director play "${game_dir}/Battlegammon.dxr" Start)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
