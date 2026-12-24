# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# X-Wing Alliance's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/xwing/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/xwing/games/xwa/TESTING.md.
#
# The game's install comes from RELUVA_XWA, with copies of both CDs where
# the engine finds them (in the install as cd1 and cd2, or beside it), as
# an import makes it. Without the variable or a launcher entry the step is
# skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   formats  every file of the kinds Reluva reads, in the install and on
#            the CDs, decoded, each kind as a checksum (xwing formats -hash)
#   movies   every movie's frames and sound decoded, each as a checksum
#            (xwing movies -all)
#
# A command that fails fails the step. The records, in
# tests/engines/xwing/data/gamedata/<release>/<step>.txt, hold only counts,
# names of the game's files and checksums. Records so far: the English
# retail CDs, imported, made on Linux.
#
# Environment: RELUVA_XWA, the install; and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the game's install, its CDs in it or beside it")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "xwing/xwa: Star Wars: X-Wing Alliance \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "X-Wing Alliance isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[ ,]+" "-" slug "${slug}")

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "formats")
    record_run(formats "\\.wav: " xwing formats "${game_dir}" -q -hash)
elseif(STEP STREQUAL "movies")
    record_run(movies "BATTLE7D\\.SNM" xwing movies "${game_dir}" -all)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
