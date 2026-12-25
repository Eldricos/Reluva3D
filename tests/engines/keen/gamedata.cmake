# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Commander Keen engine's test with a game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/keen/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and the games' TESTING.md
# (docs/engines/keen/games/).
#
# The game (GAME, keen1 to keen5) is in the folder that the environment
# variable named by GAME_ENV gives (RELUVA_KEEN1 to RELUVA_KEEN5), alone or
# with others, as on their CD; or in the launcher's entry for it. Without
# either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect), and each of its files against the
#            release's (keen files)
#   import   the game imported into a folder of its own (import), where it's
#            found alone and whole (detect, keen verify)
#   damaged  an import with a file missing, then one with a file changed,
#            then one with its program changed: Verify Game Files has to name
#            each (keen verify)
#   data     every file read to its end (keen check): what's in each, and a
#            digest of it unpacked, a line to a file
#   play     episodes 1 and 2: each list of keys in data/keys/<game>/ played
#            (keen record), with how many steps it took and a digest of each
#            step's state
# What each prints is checksummed, with a summary line, into a record (what
# the last does, whole):
# tests/engines/keen/data/gamedata/<game>-<release>/<step>.txt. The step
# passes when its record is the same as the committed one.
#
# Environment: RELUVA_KEEN1 to RELUVA_KEEN5, and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("one with ${GAME}'s program and files, as on the games' CD")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "keen/${GAME}: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "${GAME} isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English, ([0-9.]+)\\)")
    set(slug "${GAME}-${CMAKE_MATCH_1}")
else()
    set(slug "${GAME}-unknown-release")
endif()

# The game copied into a new folder of this step's, in <var>.
function(import_game var)
    set(copy "${OUTPUT}/${STEP}-copy")
    file(REMOVE_RECURSE "${copy}")
    run_tool(out import "${game_dir}" "${copy}" --game ${GAME})
    set(${var} "${copy}" PARENT_SCOPE)
endfunction()

# What Verify Game Files says of a copy with <file> spoiled: it has to name it.
function(record_damage name copy file)
    execute_process(COMMAND "${TOOL}" keen verify "${copy}" ${GAME} OUTPUT_VARIABLE out ERROR_VARIABLE out
        RESULT_VARIABLE rc)
    string(STRIP "${out}" out)
    if(rc EQUAL 0 OR NOT out MATCHES "${file}")
        message(FATAL_ERROR "Verify Game Files doesn't name ${file}:\n${out}")
    endif()
    string(REPLACE "${OUTPUT}" "<output>" out "${out}")
    string(REPLACE "\n" " / " out "${out}")
    set(record "${record}${name}: ${out}\n" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
    record_run(files "files whole" keen files "${game_dir}" ${GAME})
elseif(STEP STREQUAL "import")
    import_game(copy)
    run_tool(found detect "${copy}")
    string(STRIP "${found}" found)
    run_tool(verified keen verify "${copy}" ${GAME})
    string(STRIP "${verified}" verified)
    set(record "found: ${found}\nverify: ${verified}\n")
    record_run(files "files whole" keen files "${copy}" ${GAME})
elseif(STEP STREQUAL "damaged")
    string(REGEX REPLACE "^keen" "" episode "${GAME}")
    if(episode LESS 4)
        set(program "KEEN${episode}.EXE")
        set(missing "LEVEL05.CK${episode}")
        set(changed "EGALATCH.CK${episode}")
    else()
        set(program "KEEN${episode}E.EXE")
        set(missing "AUDIO.CK${episode}")
        set(changed "GAMEMAPS.CK${episode}")
    endif()
    import_game(copy)
    file(REMOVE "${copy}/${missing}")
    record_damage(missing "${copy}" "${missing}")
    # A folder lacking a file isn't to be imported from.
    run_tool(lacking import "${copy}")
    string(REGEX MATCH "[^\n]*files this folder lacks[^\n]*" lacking "${lacking}")
    string(STRIP "${lacking}" lacking)
    string(APPEND record "import: ${lacking}\n")
    import_game(copy)
    file(WRITE "${copy}/${changed}" "Not what the game has here.")
    record_damage(changed "${copy}" "${changed}")
    import_game(copy)
    file(WRITE "${copy}/${program}" "Not a program.")
    record_damage(program "${copy}" "${program}")
elseif(STEP STREQUAL "data")
    run_tool(record keen check "${game_dir}" ${GAME})
    string(REGEX REPLACE "  +" "  " record "${record}")
elseif(STEP STREQUAL "play")
    file(GLOB lists "${CMAKE_CURRENT_LIST_DIR}/data/keys/${GAME}/*.keys")
    list(SORT lists)
    foreach(keys IN LISTS lists)
        get_filename_component(name "${keys}" NAME_WE)
        set(steps "${OUTPUT}/${name}.txt")
        # The place in the random numbers at which these were compared with the original.
        run_tool(played keen record "${game_dir}" ${GAME} "${keys}" "${steps}" 11)
        string(REGEX REPLACE " written to [^\n]*" "" played "${played}")
        string(STRIP "${played}" played)
        string(REPLACE "\n" ", " played "${played}")
        file(MD5 "${steps}" digest)
        string(APPEND record "${name}: ${played}, ${digest}\n")
    endforeach()
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
