# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# James Bond 007: Nightfire's engine test with the game's own files: one
# step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/nightfire/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/nightfire/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_NIGHTFIRE): the folder it was installed to, the one holding
# engine.dll and bond/, or Reluva's import of it. Without it the step is
# skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   archive  every file in bond/assets.007 read and inflated
#            (nightfire archive-check): the directory's MD5, its folders
#            and depth, and the files' counts and a checksum of their
#            contents
#   host     the game's modules loaded and its engine started in the x86
#            emulator, on an instruction clock (nightfire host -clock): how
#            many modules, their bases, why it stopped, as a short code, and
#            the instructions run, in all and a checksum of them by module
#   level    the same, then the first mission's first map started and 80
#            frames run with no input (nightfire host -map -frames), the
#            last 22 of them the level drawn: the same counts, the modules
#            the engine loaded too, the frames the renderer presented and
#            the engine ran, those of one colour (nothing drawn), and a
#            checksum of the presented frames' pixels
# The host and level steps give the game an obviously made-up CD key, as
# it needs one to start (docs/engines/nightfire/PLAN.md, Decisions); never
# a real one.
# A command that fails fails the step. The records, in
# tests/engines/nightfire/data/gamedata/<release>/<step>.txt, hold only
# counts and checksums. The step passes when its record is the same as the
# committed one. Records so far: english-1.0 (a retail 1.0 install, made
# on Linux).
#
# Environment: RELUVA_NIGHTFIRE, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one it was installed to, holding engine.dll and bond")

# What the game is: the record's folder is named after the release, an
# unknown one's "unknown", which has no record.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "nightfire/nightfire: (James Bond 007: Nightfire[^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "James Bond 007: Nightfire isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release STREQUAL "James Bond 007: Nightfire (en, windows)")
    set(slug "english-1.0")
else()
    set(slug "unknown")
endif()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "archive")
    record_run(archive "files read" nightfire archive-check "${game_dir}")
    file(READ "${OUTPUT}/${STEP}/archive.txt" out)
    string(REGEX MATCH "directory: [^\n]*" directory "${out}")
    set(record "${record}${directory}\n")
elseif(STEP STREQUAL "host" OR STEP STREQUAL "level")
    # A save folder of its own each time, so nothing of a run before is read.
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    set(level)
    if(STEP STREQUAL "level")
        set(level -map m1_austria01 -frames 80)
    endif()
    run_tool(out nightfire host "${game_dir}" -save "${save}" -cdkey AAAAAAAAAAAAAAAAAAAA -clock 100000 -count
             ${level})
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    file(WRITE "${OUTPUT}/${STEP}/${STEP}.txt" "${out}")
    string(REGEX MATCHALL "\n  0x[0-9a-f]+ " bases "${out}")
    list(LENGTH bases count)
    string(REGEX REPLACE "[\n ]" "" bases "${bases}")
    string(REPLACE ";" " " bases "${bases}")
    string(REGEX MATCH "stopped: ([a-z]+):" stopped "${out}")
    set(stop "${CMAKE_MATCH_1}")
    string(REGEX MATCH "instructions: ([0-9]+)\n$" total "${out}")
    set(total "${CMAKE_MATCH_1}")
    string(REGEX MATCH "instructions by module:\n.*\ninstructions:" by_module "${out}")
    string(SHA256 sum "${by_module}")
    string(SUBSTRING "${sum}" 0 16 sum)
    if(count EQUAL 0 OR stop STREQUAL "" OR total STREQUAL "")
        message(FATAL_ERROR "nightfire host's output isn't as expected:\n${out}")
    endif()
    set(record "${record}modules: ${count}, at ${bases}\nstop: ${stop}\n")
    if(STEP STREQUAL "level")
        string(REGEX MATCH "frames: ([0-9]+) presented, ([0-9]+) of the engine's" frames "${out}")
        set(presented "${CMAKE_MATCH_1}")
        set(engine_frames "${CMAKE_MATCH_2}")
        string(REGEX MATCH "frames' checksum: ([0-9a-f]+)" pixels "${out}")
        set(pixels "${CMAKE_MATCH_1}")
        string(REGEX MATCH "frames of one colour: ([0-9]+)" plain "${out}")
        set(plain "${CMAKE_MATCH_1}")
        if(presented STREQUAL "" OR pixels STREQUAL "" OR plain STREQUAL "")
            message(FATAL_ERROR "nightfire host's frames aren't as expected:\n${out}")
        endif()
        string(APPEND record "frames: ${presented} presented, ${engine_frames} run, ${plain} of one colour, "
               "pixels ${pixels}\n")
    endif()
    set(record "${record}instructions: ${total}, by module ${sum}\n")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
