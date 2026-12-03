# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Away Team's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/stawayteam/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/stawayteam/TESTING.md.
#
# The game's folder (the one holding Star Trek.exe and DATA.dat) comes from
# the environment variable named by GAME_ENV (RELUVA_STAWAYTEAM). Without
# it the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   netplay  a network game: two copies of the main menu over UDP on this
#            machine, the joined player's order carried out by the host and
#            both copies' officers in the same places, then the host's
#            mission failed and restarted for both, the host playing on
#            once the other's left; then
#            the mission won, the next begun for both, and the host
#            leaving it (net-play; about 150 seconds)
# A command that fails fails the step. What each prints is checksummed, with
# a summary line, into a record:
# tests/engines/stawayteam/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far,
# made on Linux: en (the US English release); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them.
#
# Environment: RELUVA_STAWAYTEAM, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Star Trek.exe and DATA.dat")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "stawayteam/stawayteam: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Star Trek: Away Team isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(en, windows\\)")
    set(slug "en")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "netplay")
    record_run(net-play "net-play:" stawayteam net-play "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
