# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# X-Wing Alliance's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/xwing/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/xwing/games/xwa/TESTING.md.
#
# The game's install comes from RELUVA_XWA, with copies of both CDs where
# the engine finds them (in the install as cd1 and cd2, or beside it), as
# an import makes it. Without the variable or a launcher entry the step is
# skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect), and its files verified (xwing
#            verify)
#   formats  every file of the kinds Reluva reads, in the install and on
#            the CDs, decoded, each kind as a checksum (xwing formats -hash)
#   movies   every movie's frames and sound decoded, each as a checksum
#            (xwing movies -all)
#   mission  the game's program run in the emulator (xwing host): a pilot
#            made, and the campaign's first mission launched and flown
#   campaign the same, for battle 1's first mission, by a pilot standing
#            there (xwing pilot): its speech is on CD 2
#   skirmish the same, for a skirmish
#
# A command that fails fails the step. The records, in
# tests/engines/xwing/data/gamedata/<release>/<step>.txt, hold only counts,
# names of the game's files and checksums. Records so far: the English
# retail CDs, imported, made on Linux.
#
# Environment: RELUVA_XWA, the install; and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the game's install, its CDs in it or beside it")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "xwing/xwa: Star Wars: X-Wing Alliance \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "X-Wing Alliance isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[ ,]+" "-" slug "${slug}")

set(new_pilot "2:r,3:enter")

# The game run from a new state for 40 seconds with `keys`, by this
# machine's clock: too slow a machine gets less far. Kept: every file it
# opened of those it loads for its screens and for a mission, by name, as
# a checksum, and the missions and models among them; not its sounds,
# whose loading goes on as it plays, nor their lists, a wingman's voice
# being chosen by chance, nor how many frames it drew, but
# whether it drew any.
# With a mission's number after them, by a pilot standing at it, made in a
# shorter run before.
function(record_host keys)
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/write")
    file(MAKE_DIRECTORY "${out}/write")
    if(ARGC GREATER 1)
        run_tool(log xwing host "${game_dir}" -seconds 7 -pad -write "${out}/write" -keys "${new_pilot}")
        file(GLOB pilots "${out}/write/*.plt")
        list(LENGTH pilots count)
        if(NOT count EQUAL 1)
            message(FATAL_ERROR "No pilot was made in 7 seconds:\n${log}")
        endif()
        run_tool(log xwing pilot "${pilots}" "${ARGV1}" "${pilots}")
        # What the game writes as it's left, to know its last pilot by.
        file(WRITE "${out}/write/config.cfg" "lastpilot r\n")
    endif()
    run_tool(log xwing host "${game_dir}" -seconds 40 -pad -files -write "${out}/write" -keys "${keys}")
    file(REMOVE_RECURSE "${out}/write")
    file(WRITE "${out}/host.txt" "${log}")
    string(REPLACE ";" "," flat "${log}")
    string(REGEX MATCHALL "opened: [^\n]*" lines "\n${flat}")
    set(kept "")
    set(files 0)
    foreach(line IN LISTS lines)
        string(TOLOWER "${line}" line)
        if(NOT line MATCHES "\\.(abp|cbm|dat|fnt|lst|opt|plt|tie|txt)( |$)" OR line MATCHES "\\\\wave\\\\")
            continue()
        endif()
        math(EXPR files "${files} + 1")
        string(APPEND kept "${line}\n")
        if(line MATCHES "([^\\/ ]+\\.(opt|tie))$")
            set(names "${names} ${CMAKE_MATCH_1}")
        endif()
    endforeach()
    string(SHA256 sum "${kept}")
    string(SUBSTRING "${sum}" 0 16 sum)
    string(REGEX MATCH "([0-9]+) frames shown" shown "${log}")
    if(NOT CMAKE_MATCH_1 GREATER 100)
        message(FATAL_ERROR "The game drew ${CMAKE_MATCH_1} frames (see ${out}/host.txt)")
    endif()
    if(NOT names MATCHES "\\.tie")
        message(FATAL_ERROR "No mission was launched (see ${out}/host.txt)")
    endif()
    set(record "${record}host: ${sum} | ${files} files opened\nopened:${names}\n" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
    record_run(verify "" xwing verify "${game_dir}")
elseif(STEP STREQUAL "formats")
    record_run(formats "\\.wav: " xwing formats "${game_dir}" -q -hash)
elseif(STEP STREQUAL "movies")
    record_run(movies "BATTLE7D\\.SNM" xwing movies "${game_dir}" -all)
elseif(STEP STREQUAL "mission")
    record_host("${new_pilot},5:click170x340,9:click170x200,11:enter,13:click554x461,25:space")
elseif(STEP STREQUAL "campaign")
    record_host("3:enter,6:click330x200,10:click554x461,14:click554x461,18:click554x461,26:space" 9)
    file(STRINGS "${OUTPUT}/${STEP}/host.txt" speech REGEX "MissionVoice.B1m1.M010101\\.wav$")
    if(NOT speech)
        message(FATAL_ERROR "Its speech wasn't found: CD 2 isn't in the drive in flight")
    endif()
elseif(STEP STREQUAL "skirmish")
    record_host("${new_pilot},5:click60x260,8:click320x160,10:enter,13:click554x461,25:space")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
