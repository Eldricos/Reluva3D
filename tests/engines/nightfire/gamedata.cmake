# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# James Bond 007: Nightfire's engine test with the game's own files: one
# step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/nightfire/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/nightfire/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_NIGHTFIRE): the folder it was installed to, the one holding
# engine.dll and bond/, or Reluva's import of it. Without it the step is
# skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   archive  every file in bond/assets.007 read and inflated
#            (nightfire archive-check): the directory's MD5, its folders
#            and depth, and the files' counts and a checksum of their
#            contents
# A command that fails fails the step. The records, in
# tests/engines/nightfire/data/gamedata/<release>/<step>.txt, hold only
# counts and checksums. The step passes when its record is the same as the
# committed one. Records so far: english-1.0 (a retail 1.0 install, made
# on Linux).
#
# Environment: RELUVA_NIGHTFIRE, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one it was installed to, holding engine.dll and bond")

# What the game is: the record's folder is named after the release, an
# unknown one's "unknown", which has no record.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "nightfire/nightfire: (James Bond 007: Nightfire[^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "James Bond 007: Nightfire isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release STREQUAL "James Bond 007: Nightfire (en, windows)")
    set(slug "english-1.0")
else()
    set(slug "unknown")
endif()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "archive")
    record_run(archive "files read" nightfire archive-check "${game_dir}")
    file(READ "${OUTPUT}/${STEP}/archive.txt" out)
    string(REGEX MATCH "directory: [^\n]*" directory "${out}")
    set(record "${record}${directory}\n")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
