# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Family Feud's test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/familyfeud/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/familyfeud/TESTING.md.
#
# The game's folder, the one holding menu.exe, comes from the environment
# variable named by GAME_ENV (RELUVA_FAMILYFEUD). Without it the step is
# skipped. Nothing is written there, and what play has written there
# (champs.lst and flags.ff) makes no difference.
#
# Each step runs reluva-tool's familyfeud commands on the game:
#   release  what the game is (detect)
#   files    every file read to its end (check), and every note (tunes)
#   answers  every answer to every question typed, right and with each slip
#            there can be: which one it counts as (answers)
#   games    whole games with nobody at them, for one family and for two,
#            till every set of questions has been asked: every picture, wait
#            and tune, and the champions there are at the end (game-run)
#   viewer   every page of the data viewer, gone through to its end: every
#            screen (viewer-run)
# A command that fails fails the step. What each prints is checksummed, with
# a summary line, into a record:
# tests/engines/familyfeud/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far,
# made on Linux: sharedata-1987. A copy whose questions have been changed
# differs in every step but the first.
#
# Environment: RELUVA_FAMILYFEUD, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding menu.exe")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "familyfeud/familyfeud: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Family Feud isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
set(slug "unknown-release")
if(release MATCHES "\\(ShareData, 1987\\)")
    set(slug "sharedata-1987")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(check "file is read" familyfeud check "${game_dir}" --without-records)
    record_run(tunes "" familyfeud tunes "${game_dir}")
elseif(STEP STREQUAL "answers")
    record_run(answers "typed:" familyfeud answers "${game_dir}")
elseif(STEP STREQUAL "games")
    record_run(games "with Fast Money:" familyfeud game-run "${game_dir}")
elseif(STEP STREQUAL "viewer")
    record_run(viewer "of them different" familyfeud viewer-run "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
