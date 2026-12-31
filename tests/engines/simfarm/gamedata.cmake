# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# SimFarm's engine test with the game's own files: it's played from the
# scripts in scripts/, and what's on its screen compared by checksum. See
# docs/engines/simfarm/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding WSIMFARM.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "simfarm/simfarm: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "SimFarm wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

set(scripts "${CMAKE_CURRENT_LIST_DIR}/scripts")
set(saves "${OUTPUT}/${STEP}/saves")
file(REMOVE_RECURSE "${saves}")

# Plays <script>, a file, with the saves in <saves>.
macro(play name script saves)
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}/${name}")
    record_run(${name} "ended" simfarm play "${game_dir}" "${saves}" "${script}"
        --frames "${OUTPUT}/${STEP}/${name}")
endmacro()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP MATCHES "^(farm|scenarios|windows|map)$")
    play(${STEP} "${scripts}/${STEP}.txt" "${saves}")
elseif(STEP STREQUAL "disasters")
    foreach(disaster flood:F frost:R drought:D tornado:T locusts:L windstorm:W)
        string(REPLACE ":" ";" disaster "${disaster}")
        list(GET disaster 0 name)
        list(GET disaster 1 KEY)
        configure_file("${scripts}/disaster.txt" "${OUTPUT}/${STEP}/${name}.txt" @ONLY)
        play(${name} "${OUTPUT}/${STEP}/${name}.txt" "${saves}/${name}")
    endforeach()
elseif(STEP STREQUAL "save")
    play(save "${scripts}/save.txt" "${saves}")
    if(EXISTS "${game_dir}/ZQ.SFM" OR NOT EXISTS "${saves}/ZQ.SFM")
        message(FATAL_ERROR "The farm wasn't saved in ${saves}, or was in the game's folder")
    endif()
    play(load "${scripts}/load.txt" "${saves}")
endif()

gamedata_end("${release}" "1.0c")
