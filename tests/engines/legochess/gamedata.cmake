# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LEGO Chess's engine test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/legochess/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/legochess/TESTING.md.
#
# The game's folder, an import of its CD, comes from the environment
# variable named by GAME_ENV (RELUVA_LEGOCHESS), or the launcher's entry for
# it. Without either the step is skipped. Nothing is written there.
#
# Steps:
#   release   what the game is (detect), and Verify Game Files, with every
#             film (legochess verify)
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/legochess/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english (the English CD's image imported on Linux).
#
# Environment: RELUVA_LEGOCHESS, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import of the game's CD, holding Lego Chess.exe and the intro folder")

# The record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "legochess/legochess: LEGO Chess \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "LEGO Chess isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    record_run(release "legochess/legochess" detect "${game_dir}")
    record_run(verify "all there and whole" legochess verify "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
