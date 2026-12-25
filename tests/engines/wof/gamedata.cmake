# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Wheel of Fortune's engine test with the game's own files: what's read from
# them, and the games in sessions/ played again. Those were played in the
# original too, and every screen and sound was the same, so the records are
# the original's. See docs/engines/wof/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding MENU.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "wof/wof: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Wheel of Fortune wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

# Plays sessions/<name>.txt for each name.
macro(replay)
    foreach(name IN ITEMS ${ARGN})
        record_run(${name} " keys, " wof replay "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/sessions/${name}.txt")
    endforeach()
endmacro()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "program")
    record_run(program "" wof program "${game_dir}")
elseif(STEP STREQUAL "puzzles")
    record_run(puzzles "" wof puzzles "${game_dir}" --no-marks)
elseif(STEP STREQUAL "pictures")
    record_run(pictures "pictures saved" wof pictures "${game_dir}" "${OUTPUT}/${STEP}/pictures")
elseif(STEP STREQUAL "tunes")
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    foreach(tune RANGE 5)
        run_tool(out wof tune "${game_dir}" ${tune} "${OUTPUT}/${STEP}/${tune}.wav")
        record_file(tune-${tune} "${OUTPUT}/${STEP}/${tune}.wav")
    endforeach()
elseif(STEP STREQUAL "games")
    replay(won lost late tie computer spins names champions leave leave-bonus)
elseif(STEP STREQUAL "starts")
    replay(all-used list-full list-too-rich)
elseif(STEP STREQUAL "turns")
    replay(turns-1 turns-2 turns-3)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "1987")
