# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Rogue Squadron 3D's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/factor5/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/factor5/games/rogue/TESTING.md.
#
# The game's install comes from RELUVA_ROGUE, with the CD's two bundles
# where the engine finds them (an import puts them in the install). Without
# the variable or a launcher entry the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   formats  every file in the archives of the kinds Reluva reads decoded,
#            each kind as a checksum, and the others counted (factor5
#            formats -hash)
#   mission  the program played from empty saves (factor5 play): a pilot
#            made and picked, the first mission begun, and left by its menu
#   controls the same with Menu set in the launcher to Q, and opened by it
#
# The game runs on the machine's clock, so the last two record only the
# order of what happens: the mouse the ship's in flight, the menus' once the
# mission has been left, and given back at the end.
#
# A command that fails fails the step. The records, in
# tests/engines/factor5/data/gamedata/<release>/<step>.txt, hold only
# counts, names of the game's files and checksums. Records so far:
# english-1.3 (made on Linux).
#
# Environment: RELUVA_ROGUE, the install; and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the game's install, the CD's two bundles in it or beside it")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "factor5/rogue: Star Wars: Rogue Squadron 3D \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Rogue Squadron 3D isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[ ,]+" "-" slug "${slug}")

# A pilot made, and in another run Mos Eisley, its opening skipped, to
# Mission Failed: `menu` is the key that opens the menu in flight.
function(play_mission menu)
    set(saves "${OUTPUT}/${STEP}/saves")
    file(REMOVE_RECURSE "${saves}")
    run_tool(made factor5 play "${game_dir}" -seconds 33 -write "${saves}" -keys
             "6:esc,9:esc,14:enter,19:enter,24:enter")
    run_tool(played factor5 play "${game_dir}" -seconds 88 -write "${saves}" ${ARGN} -keys
             "6:esc,9:esc,14:enter,19:enter,24:enter,29:enter,34:enter,39:enter,44:enter,50:enter,55:enter,61:${menu},64:down,66:enter,69:left,71:enter,83:enter")
    string(REGEX MATCHALL "the mouse [a-z ]+" events "${played}")
    list(JOIN events "\n" events)
    file(REMOVE_RECURSE "${saves}")
    set(record "${record}${events}\n" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "formats")
    record_run(formats "all: " factor5 formats "${game_dir}" -q -hash)
elseif(STEP STREQUAL "mission")
    play_mission(esc)
elseif(STEP STREQUAL "controls")
    play_mission(q -set binding.flight.menu key:Q)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
