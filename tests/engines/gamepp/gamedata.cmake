# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Game++ engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/gamepp/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/gamepp/TESTING.md.
#
# The game's folder (Star Wars: Force Commander installed or imported: the
# one holding Force.exe) comes from the environment variable named by
# GAME_ENV (RELUVA_FORCECOMMANDER), or the launcher's entry for the game.
# Without either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release   what the game is (detect)
#   archives  every file in both archives read, each kind as a checksum of
#             its names and contents (gamepp rpk -check)
# A command that fails fails the step. The records, in
# tests/engines/gamepp/data/gamedata/<release>/<step>.txt, hold only counts
# and checksums. Records so far: english-1.0 (the US retail CDs, made on
# Linux).
#
# Environment: RELUVA_FORCECOMMANDER, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Force.exe")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "gamepp/forcecommander: Star Wars: Force Commander \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Force Commander isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "archives")
    set(archives "${game_dir}/Resource/forcecommand")
    record_run(data "files in" gamepp rpk "${archives}/forcecommand.rpk" -check)
    record_run(speech "files in" gamepp rpk "${archives}/Voice Lines.rpk" -check)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
