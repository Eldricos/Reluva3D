# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LEGO Chess's engine test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/legochess/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/legochess/TESTING.md.
#
# The game's folder, an import of its CD, comes from the environment
# variable named by GAME_ENV (RELUVA_LEGOCHESS), or the launcher's entry for
# it. Without either the step is skipped. Nothing is written there.
#
# Steps:
#   release   what the game is (detect), and Verify Game Files, with every
#             film (legochess verify)
#   data      every file read by the engine's readers (legochess check), and
#             the puzzles and the opening book as the tool lists them
#   play      the game played by script (legochess run) with DirectX: past
#             the films, a new player, and a game for two saved; then,
#             started again, that game loaded and won. The pictures kept on
#             the way and the program's own saves are recorded too
#   capture   another game for two, on the Western board, and a pawn taken:
#             a picture every five seconds, and so of the capture's scene
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/legochess/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english (the English CD's image imported on Linux).
#
# Environment: RELUVA_LEGOCHESS, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import of the game's CD, holding Lego Chess.exe and the intro folder")

# The record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "legochess/legochess: LEGO Chess \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "LEGO Chess isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

# One run of the program, `name`, up to `until` ms of its clock, with
# `ARGN`; the runs of a step share its save folder.
function(record_play name until)
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}/save" "${dir}/shots/${name}")
    record_run(${name} "after [0-9]+ frames" legochess run "${game_dir}" -fixed-clock 20000 -until ${until}
               -every 10000 -save "${dir}/save" -shots "${dir}/shots/${name}" ${ARGN})
    file(GLOB_RECURSE saves "${dir}/save/*")
    file(GLOB shots "${dir}/shots/${name}/*.tga")
    list(SORT saves)
    list(SORT shots)
    foreach(file IN LISTS saves shots)
        get_filename_component(leaf "${file}" NAME)
        record_file("${name}.${leaf}" "${file}")
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

# Times are of a computer of 20 million instructions a second, on which
# the program draws about four frames a second and loads for a while:
# sooner, a click would come before what it's for. The two films that
# can be skipped are, by Space; the quick game's second player is made
# a person, and the flat board shown.
set(films -key 21000@space -key 25500@space)
set(to_board -click 60000@320,240 -click 65000@520,179 -click 68000@592,408 -click 84000@440,60)

if(STEP STREQUAL "release")
    record_run(release "legochess/legochess" detect "${game_dir}")
    record_run(verify "all there and whole" legochess verify "${game_dir}")
elseif(STEP STREQUAL "data")
    record_run(check "[0-9]+ files, [0-9]+ not read" legochess check "${game_dir}")
    record_run(puzzles "puzzle" legochess puzzles "${game_dir}/tutorial/puzzles1.cdf")
    record_run(book "moves" legochess book "${game_dir}/RCBOOK.BOK")
elseif(STEP STREQUAL "play")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}")
    # The player "ada"; f3, e5 and g4; the options, Save, the first of the
    # eight places, a name and OK.
    record_play(save 146000 ${films} -key 33000@a -key 34000@d -key 35000@a -click 37000@575,440
                -click 41000@575,440 ${to_board} -click 98000@386,284 -click 101000@386,244 -click 106000@342,84
                -click 109000@342,164 -click 114000@430,284 -click 117000@430,204 -click 122000@40,200
                -click 126000@280,258 -click 131000@250,170 -key 135000@m -click 138000@392,195)
    # The player chosen; the options, Load, the same place and OK; the
    # square moved by the arrows, each of which the program waits to be let
    # go; the flat board again, and the queen to h4: checkmate.
    record_play(load 154000 ${films} -click 33000@320,190 -click 37000@575,440 ${to_board} -click 98000@40,200
                -click 102000@360,258 -click 107000@250,170 -click 111000@392,195 -key 121000@right -key 123000@up -click 127000@440,60
                -click 141000@298,44 -click 144000@474,204)
elseif(STEP STREQUAL "capture")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}")
    # The player "a"; e4, d5 and exd5, and the scene to its end.
    record_play(pawns 136000 -every 5000 ${films} -key 33000@a -click 37000@575,440 -click 41000@575,440
                ${to_board} -click 98000@342,284 -click 101000@342,204 -click 106000@298,84
                -click 109000@298,164 -click 114000@342,204 -click 117000@298,164)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
