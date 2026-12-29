# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# SimAnt's engine test with the game's own files: it's played from the
# scripts in scripts/, and what's on its screen compared by checksum. See
# docs/engines/simant/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding SIMANTW.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "simant/simant: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "SimAnt wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

# Plays <script> with the saves in <saves>; anything more is settings.
macro(play name script saves)
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}/${name}")
    record_run(${name} "ended" simant play "${game_dir}" "${saves}" "${CMAKE_CURRENT_LIST_DIR}/scripts/${script}.txt"
        --frames "${OUTPUT}/${STEP}/${name}" ${ARGN})
endmacro()

set(saves "${OUTPUT}/${STEP}/saves")
file(REMOVE_RECURSE "${saves}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP MATCHES "^(quick|full|tutorial|experimental)$")
    play(${STEP} ${STEP} "${saves}")
elseif(STEP STREQUAL "controls")
    play(controls controls "${saves}" binding.window.map=key:V binding.ant.alarm=key:P)
elseif(STEP STREQUAL "help")
    play(help help "${saves}")
    play(controller help-controller "${saves}" binding.help.contents=pad:GamepadBack
        binding.help.pointer=pad:GamepadFaceLeft)
elseif(STEP STREQUAL "save")
    play(save save "${saves}")
    if(EXISTS "${game_dir}/ZQ.ANT" OR NOT EXISTS "${saves}/ZQ.ANT")
        message(FATAL_ERROR "The game wasn't saved in ${saves}, or was in the game's folder")
    endif()
elseif(STEP STREQUAL "quit")
    play(save save "${saves}")
    play(quit quit "${saves}")
elseif(STEP STREQUAL "content")
    # Mod profiles over the game's copy: the files its program finds with
    # none, an empty profile, a test mod (a copy of a data file, a patch to
    # SIMANTW.EXE and a script) and safe mode; a rival's file taken from
    # the release; the program run to its title; the folders unchanged.
    record_run(content "content check:" simant content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "screen-size")
    play(800x600 screen-size "${saves}" screen_size=800x600)
    play(1024x768 screen-size "${saves}" screen_size=1024x768)
    play(help-800x600 help-screen-size "${saves}" screen_size=800x600)
endif()

gamedata_end("${release}" "1.34")
