# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Fable's engine test with the game's own files: its folder as Reluva
# imports it, the install with the CD's files in CD/. Played from the
# scripts in scripts/fable/, what's on its screen compared by checksum.
# See docs/engines/dos/games/fable/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding FABLE.EXE and the CD's files in CD")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "dos/fable: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Fable wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

set(saves "${OUTPUT}/${STEP}/saves")
file(REMOVE_RECURSE "${saves}")

macro(play name)
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}/${name}")
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}/${name}")
    record_run(${name} "ended" dos play "${game_dir}" "${saves}"
        "${CMAKE_CURRENT_LIST_DIR}/scripts/fable/${name}.txt" --frames "${OUTPUT}/${STEP}/${name}" ${ARGN})
endmacro()

# The title's checksum in a run's kept output: "<ms> title: <checksum>".
function(title_shot var name)
    file(READ "${OUTPUT}/${STEP}/${name}.txt" out)
    string(REGEX MATCH "[0-9]+ title: ([0-9a-f]+)" found "${out}")
    set(${var} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "kept")
    # Quit with the machine kept, then Continue Game: the title as an
    # unbroken run's at the same time of the machine's, and the game's
    # own files apart from the machine's.
    play(kept-first --set dos_keep_machine=1)
    if(NOT EXISTS "${saves}/machine.state" OR EXISTS "${saves}/C/machine.state")
        message(FATAL_ERROR "The machine wasn't kept in ${saves}/machine.state")
    endif()
    file(READ "${OUTPUT}/${STEP}/kept-first.txt" first)
    if(first MATCHES "asked:")
        message(FATAL_ERROR "Quitting with the machine kept asked to be sure:\n${first}")
    endif()
    play(kept-second --set dos_keep_machine=1 --resume)
    play(title)
    title_shot(resumed kept-second)
    title_shot(unbroken title)
    if(resumed STREQUAL "" OR NOT resumed STREQUAL unbroken)
        message(FATAL_ERROR "Continue Game's title (${resumed}) isn't the unbroken run's (${unbroken})")
    endif()
elseif(STEP MATCHES "^(title|new-game|keys|restore)$")
    play(${STEP})
    # What the game writes is kept apart from its folder, its settings there.
    if(NOT EXISTS "${saves}/C/FABLE.CFG")
        message(FATAL_ERROR "The game's settings weren't written in ${saves}/C")
    endif()
    file(READ "${saves}/C/FABLE.CFG" settings)
    if(NOT settings MATCHES "DeviceID    = 0xe018")
        message(FATAL_ERROR "The game's settings don't name the SB16's driver:\n${settings}")
    endif()
endif()

gamedata_end("${release}" "1.00E")
