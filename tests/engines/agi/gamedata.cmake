# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The AGI engine's test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/agi/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/agi/games/mumg/TESTING.md.
#
# The game's folder (Mixed-Up Mother Goose's, with its files as on its
# disks) comes from the environment variable named by GAME_ENV (RELUVA_MUMG),
# or the launcher's entry for the game. Without either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every script, picture, view, sound, word and item read to its
#            end, counted and checksummed (agi check)
#   drawings every picture drawn, and every view's cels (agi drawings)
#   sounds   every sound's length, and what's sent to play it, on a Tandy
#            and on a PC's speaker (agi sounds)
#   walk     played from the title to a walk between rooms, by the moves in
#            data/walk.moves (agi play)
#   saves    a game saved, loaded, and saved again, by data/saving.moves;
#            then gone on with in another run, by data/loading.moves; and in
#            one that starts in it, by data/resuming.moves
#   whole    a whole game, from a new one to the ending and another new one,
#            by data/whole.moves
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/agi/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on
# Linux: mumg-english-dos-2.915.
#
# Environment: RELUVA_MUMG, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding logdir, words.tok and vol.0")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "agi/mumg: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Mixed-Up Mother Goose isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English, DOS, AGI 2\\.915\\)")
    set(slug "mumg-english-dos-2.915")
else()
    set(slug "mumg-unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "damaged" agi check "${game_dir}")
elseif(STEP STREQUAL "drawings")
    record_run(drawings "" agi drawings "${game_dir}")
elseif(STEP STREQUAL "sounds")
    record_run(sounds "damaged" agi sounds "${game_dir}")
elseif(STEP STREQUAL "walk")
    record_run(walk "checksum" agi play "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/walk.moves" 12345)
elseif(STEP STREQUAL "saves")
    set(work "${OUTPUT}/saves/work")
    file(REMOVE_RECURSE "${work}")
    foreach(run IN ITEMS saving loading resuming)
        file(READ "${CMAKE_CURRENT_LIST_DIR}/data/${run}.moves" moves)
        file(WRITE "${work}/${run}.moves" "saves ${work}/saves\n${moves}")
        record_run(${run} "checksum" agi play "${game_dir}" "${work}/${run}.moves" 12345)
        record_file(${run}.left "${work}/saves/MGSG.1")
    endforeach()
elseif(STEP STREQUAL "whole")
    record_run(whole "checksum" agi play "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/whole.moves" 11)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
