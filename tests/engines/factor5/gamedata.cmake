# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Rogue Squadron 3D's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/factor5/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/factor5/games/rogue/TESTING.md.
#
# The game's install comes from RELUVA_ROGUE, with the CD's two bundles
# where the engine finds them (an import puts them in the install). Without
# the variable or a launcher entry the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   formats  every file in the archives of the kinds Reluva reads decoded,
#            each kind as a checksum, and the others counted (factor5
#            formats -hash)
#
# A command that fails fails the step. The records, in
# tests/engines/factor5/data/gamedata/<release>/<step>.txt, hold only
# counts, names of the game's files and checksums. Records so far:
# english-1.3 (made on Linux).
#
# Environment: RELUVA_ROGUE, the install; and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the game's install, the CD's two bundles in it or beside it")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "factor5/rogue: Star Wars: Rogue Squadron 3D \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Rogue Squadron 3D isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[ ,]+" "-" slug "${slug}")

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "formats")
    record_run(formats "all: " factor5 formats "${game_dir}" -q -hash)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
