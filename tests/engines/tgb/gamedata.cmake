# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Torque Game Builder engine's test with the game's own files: one step
# each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/tgb/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/tgb/games/majestymanor/TESTING.md.
#
# The game's folder (The Haunting of Majesty Manor as Reluva imports it from
# its CD) comes from the environment variable named by GAME_ENV
# (RELUVA_MAJESTYMANOR), or the launcher's entry for the game. Without either
# the step is skipped.
#
# Each step runs reluva-tool's tgb commands on the game:
#   release  what the game is (detect)
#   files    every script, picture, font, effect, sound and room read, each
#            with a checksum (check -v)
#   uses     what the scripts use of the program (uses)
#   play     the game played from its logos to the choice of rooms, with a
#            checksum of each screen (play, with data/routes/choice-of-rooms.txt)
#   room     from the logos into a room, where something is found and a hint
#            asked for (play, with data/routes/bathroom.txt)
#   rooms    every room as its scripts make it (play, with
#            data/routes/rooms.txt)
#   whole    the whole game, from its logos to its credits (play, with
#            data/routes/whole-game.txt)
#   resume   a player made, then gone on with as Continue Game does (play,
#            with data/routes/choice-of-rooms.txt and then resume.txt)
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/tgb/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on Linux:
# english.
#
# Environment: RELUVA_MAJESTYMANOR, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding GHOST Hunters.exe, common and ghost_hunter")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "tgb/majestymanor: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "The Haunting of Majesty Manor isn't found in ${game_dir}:\n${detected}")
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
    record_run(files "files read" tgb check "${game_dir}" -v)
elseif(STEP MATCHES "^(play|room|rooms|whole|resume)$")
    set(route_play "choice-of-rooms")
    set(route_room "bathroom")
    set(route_rooms "rooms")
    set(route_whole "whole-game")
    set(route_resume "resume")
    set(last_play "Drawn: the player saved")
    set(last_room "Drawn: a hint")
    set(last_rooms "Drawn: the workshop by the flashlight")
    set(last_whole "Route: the credits")
    set(last_resume "Drawn: the choice of rooms")
    set(saves "${OUTPUT}/${STEP}/saves")
    file(REMOVE_RECURSE "${saves}")
    if(STEP STREQUAL "resume")
        run_tool(made tgb play "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/routes/${route_play}.txt" - "${saves}")
    endif()
    record_run(route "${last_${STEP}}" tgb play "${game_dir}"
        "${CMAKE_CURRENT_LIST_DIR}/data/routes/${route_${STEP}}.txt" - "${saves}")
    file(STRINGS "${OUTPUT}/${STEP}/route.txt" screens REGEX "^(Drawn|Route): ")
    foreach(screen IN LISTS screens)
        string(APPEND record "${screen}\n")
    endforeach()
elseif(STEP STREQUAL "uses")
    record_run(all "What [0-9]+ scripts" tgb uses "${game_dir}")
    record_run(game "What [0-9]+ scripts" tgb uses "${game_dir}" ghost_hunter)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
