# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Mysterious Journey II's engine test with the game's own files: one step
# each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/lithtech/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/lithtech/games/mj2/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_MJ2), or the launcher's entry for it: an installed copy, holding
# Lithtech.exe and the .rez archives. Without either the step is skipped.
# Nothing is written there: what the game writes goes to the build's output
# folder.
#
# Each step runs reluva-tool's commands on the game:
#   release     what the game is (detect)
#   play        the game's own program from its menu, by the scripts in
#               playthroughs/: a new game, saved and quit; then, in
#               another run on the same save folder, the save loaded
#   worlds1 to worlds3
#               each of the 27 worlds started directly, a third of them to
#               a step, its picture at frames 1, 91 and 181
# A command that fails fails the step. What each prints (the game's folder
# taken out) is checksummed, with a summary line, into a record, with a
# checksum of each picture kept and of the save files written:
# tests/engines/lithtech/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english-1.01 (made on Linux); make others with RELUVA_GAMEDATA_UPDATE=1,
# and check them (TESTING.md).
#
# The run's clock follows the instructions run, and its threads take turns
# by them, so it repeats exactly; but not with another size of memory, so
# that's given too (docs/engines/lithtech/games/mj2/systems/running.md).
#
# Environment: RELUVA_MJ2, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an installed copy of the game, holding Lithtech.exe and the .rez archives")

# What the game is: the record's folder is named after its release
# ("english-1.01"), or "unknown" for one Reluva's table doesn't have.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "lithtech/mj2: Mysterious Journey II \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Mysterious Journey II isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[, ]+" "-" slug "${slug}")

if(STEP STREQUAL "release")
    record_run(release "lithtech/mj2" detect "${game_dir}")
endif()

# The game run on the fixed clock at 640 by 480, with `ARGN`, on the save
# folder `save`: its output, then each picture kept, and each save file,
# their record lines begun with `prefix`.
function(record_game name save prefix)
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}/shots/${name}")
    file(MAKE_DIRECTORY "${save}" "${dir}/shots/${name}")
    record_run(${name} "[0-9]+ frames, [0-9]+ instructions" lithtech run "${game_dir}" -fixed-clock 200000 -memory 512
               -set screenwidth=640 -set screenheight=480 -save "${save}" -shots "${dir}/shots/${name}" ${ARGN})
    file(GLOB shots "${dir}/shots/${name}/*.tga")
    file(GLOB_RECURSE saves "${save}/Save/*")
    list(SORT shots)
    list(SORT saves)
    foreach(shot IN LISTS shots)
        get_filename_component(leaf "${shot}" NAME)
        record_file("${prefix}${leaf}" "${shot}")
    endforeach()
    foreach(file IN LISTS saves)
        file(RELATIVE_PATH leaf "${save}/Save" "${file}")
        record_file("${prefix}${leaf}" "${file}")
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "play")
    set(scripts "${CMAKE_CURRENT_LIST_DIR}/playthroughs")
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    record_game(new "${save}" "new." -every 0 -play "${scripts}/new_game.txt")
    file(READ "${OUTPUT}/${STEP}/new.txt" out)
    if(NOT out MATCHES "the program exited with 0")
        message(FATAL_ERROR "The game didn't quit by its menus")
    endif()
    record_game(load "${save}" "load." -every 0 -play "${scripts}/load_game.txt")
endif()

if(STEP MATCHES "^worlds([1-3])$")
    set(third ${CMAKE_MATCH_1})
    set(worlds
        AIRFIELD ANSALAVILLAGE ANSALAVILLAGE_NIGHT BEACH CHEMAYSCABIN CRASHEDSPACESHIP CRASHEDSPACESHIPEXTERIOR
        EMPTYORACLEROOM GALEASWRECKSLOWER GALEASWRECKSUPPER INTRO MUSEUM NEUTRALZONE NEUTRALZONE_SUNSET NOMAD
        ORACLEDECOY OUTRO OVERRIDECHAMBER PRISON PROMENADE SHUTTLEBAY TRANSAITOWER TRANSAIVILLAGE UNDERWATERPORT
        WINDMILLS WINDYLABYRINTH WOODS)
    math(EXPR first "(${third} - 1) * 9")
    list(SUBLIST worlds ${first} 9 worlds)
    foreach(world IN LISTS worlds)
        string(TOLOWER "${world}" name)
        set(save "${OUTPUT}/${STEP}/save/${name}")
        file(REMOVE_RECURSE "${save}")
        record_game(${name} "${save}" "${name}." -world ${world} -every 90 -until 181)
    endforeach()
endif()

gamedata_end("${release}" "${slug}")
