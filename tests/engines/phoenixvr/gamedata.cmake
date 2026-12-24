# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Phoenix VR engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/phoenixvr/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/phoenixvr/games/shmummy/TESTING.md.
#
# The game's folder (The Mystery of the Mummy installed, or its CD's game
# folder: the one holding game.exe and Script.lst) comes from the
# environment variable named by GAME_ENV (RELUVA_SHMUMMY), or the launcher's
# entry for the game. Without either the step is skipped.
#
# Each step runs reluva-tool's phoenixvr commands on the game:
#   release   what the game is (detect)
#   play-files  the files fair play checks, and the release they are
#             (play-files)
#   files     every Targa picture, WAV sound and text list read, each with a
#             checksum of what it reads as (files-check -v)
#   scripts   every script read, each warp's files looked for, the commands
#             counted (script-check)
#   pictures  every VR picture and the frames of its animations decoded, each
#             with a checksum (vr-check -v)
#   movies    every movie's frames and sound decoded, each with a checksum
#             (4xm-check -v)
#   play      the whole game played without a window, from a new game to
#             Exit_Game, by the moves in playthroughs/level1.txt to level5.txt
#             (play), saying what each move changed
#   progress  the same with extras.txt's moves put in among them, what the
#             game's achievements are judged by and the ones earned, which
#             are all of them (play -progress -extras)
# A command that fails fails the step. What each prints (paths and timings
# taken out) is checksummed, with a summary line, into a record:
# tests/engines/phoenixvr/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: english (the English Windows CD's game folder, installed or not);
# make others with RELUVA_GAMEDATA_UPDATE=1, and check them.
#
# Environment: RELUVA_SHMUMMY, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding game.exe and Script.lst")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "phoenixvr/shmummy: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "The Mystery of the Mummy isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English\\)")
    set(slug "english")
else()
    set(slug "unknown-release")
endif()

set(moves "${CMAKE_CURRENT_LIST_DIR}/playthroughs")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "play-files")
    record_run(play-files "release:" phoenixvr play-files "${game_dir}")
elseif(STEP STREQUAL "files")
    record_run(files "pictures," phoenixvr files-check "${game_dir}" -v)
elseif(STEP STREQUAL "scripts")
    record_run(scripts "" phoenixvr script-check "${game_dir}")
elseif(STEP STREQUAL "pictures")
    record_run(pictures "pictures," phoenixvr vr-check "${game_dir}" -v)
elseif(STEP STREQUAL "movies")
    record_run(movies "movies," phoenixvr 4xm-check "${game_dir}" -v)
elseif(STEP STREQUAL "play")
    record_run(play "the game ended" phoenixvr play "${game_dir}" level1
               "${moves}/level1.txt" "${moves}/level2.txt" "${moves}/level3.txt" "${moves}/level4.txt"
               "${moves}/level5.txt")
elseif(STEP STREQUAL "progress")
    record_run(progress "achievements:" phoenixvr play -progress -extras "${moves}/extras.txt" "${game_dir}" level1
               "${moves}/level1.txt" "${moves}/level2.txt" "${moves}/level3.txt" "${moves}/level4.txt"
               "${moves}/level5.txt")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
