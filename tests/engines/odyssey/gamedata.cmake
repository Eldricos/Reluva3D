# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# KotOR's engine test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/odyssey/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/odyssey/games/kotor/TESTING.md.
#
# The game's install comes from RELUVA_KOTOR, or else the launcher's entry
# for the game; without either the step is skipped.
#
# Each step runs reluva-tool on the install:
#   release    what the release is (detect)
#   archives   every resource of every archive read, each archive's as a
#              checksum (odyssey archives -hash)
#   formats    every GFF, 2DA and talk table decoded, the GFFs written back,
#              and every texture, TXI, model, walkmesh, layout and
#              visibility file, compiled script and nwscript.nss
#              decoded, each kind as a checksum
#              (odyssey formats -hash)
#   scripts    every compiled script run once, its routines giving back
#              nothing, and each action held run after a trip through a
#              save's layout (odyssey scripts)
#   objects    every module's objects from its IFO, ARE, GIT and their
#              blueprints, and each script they name looked for
#              (odyssey objects)
#   startup    the Endar Spire started with a made-up player, 3 seconds let
#              pass: each script run, and each routine called that isn't
#              written (odyssey startup)
#   menus      every menu's layout read, the pictures and fonts it names
#              looked for, and drawn in the window it's made for, the
#              pictures as a checksum (odyssey menus -hash)
#   play       the game run with no window from its start: the first two
#              logos skipped by a key, the third let play, the pointer
#              over New Game, then Quit clicked (odyssey play)
#   enter      the game run from its start into the Endar Spire: New Game,
#              a Quick Character named Tester, Play, the loading screen
#              left by a key, 2 seconds in the area, Trask's conversation
#              gone through by 17 keys, each ending a line or giving its
#              first reply, which locks the bunk room's door; a run to the
#              right of three seconds, the camera panned, the locked door
#              clicked, a run at it, then the window closed (odyssey play)
#   areas      every module's area loaded as the data viewer shows it, its
#              rooms, walkmeshes and objects, without a window
#              (odyssey areas)
#   reach      the Endar Spire's two modules, each walked from its entry
#              as the player runs, with their doors as placed and then
#              all opened as the plot opens them: the rooms reached
#              (odyssey reach)
#   media      every sound and film decoded, each kind as a checksum
#              (odyssey media -hash)
#   resources  the containers in the game's order of search after start-up
#              and with each module loaded, each resource they supply read,
#              each state's suppliers as a checksum
#              (odyssey resources -ini <its own> -modules -hash). Not the
#              install's swkotor.ini, which the player's options rewrite,
#              but one the step writes in OUTPUT with only what it needs:
#              Texture Quality=2, as the shipped one has. Every alias takes
#              the program's default, which names the same folder as the
#              shipped one's, in other case.
#   verify     Verify Game Files, as the launcher runs it (odyssey verify)
#   import     the game imported from its four CDs' files (import, from
#              the folder RELUVA_KOTOR_CDS names), each file compared with
#              the install's
#
# A command that fails fails the step. The records, in
# tests/engines/odyssey/data/gamedata/<release>/<step>.txt, hold only
# counts, names of the game's files and checksums. Records so far: us-1.0
# (the US retail release, made on Linux).
#
# Environment: RELUVA_KOTOR, the install; RELUVA_KOTOR_CDS, a folder of
# the CDs' files, each CD in a folder of its own (the import step); and
# those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding chitin.key and swkotor.exe")

# What the release is: the records' folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "odyssey/kotor: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Knights of the Old Republic isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release STREQUAL "Star Wars: Knights of the Old Republic (en, windows)")
    set(slug "us-1.0")
else()
    message(FATAL_ERROR "${release} is a release the records don't know. Add it in "
                        "tests/engines/odyssey/gamedata.cmake, and its records with RELUVA_GAMEDATA_UPDATE=1.")
endif()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "archives")
    record_run(archives "problems" odyssey archives "${game_dir}" -hash)
elseif(STEP STREQUAL "formats")
    record_run(formats "failures" odyssey formats "${game_dir}" -hash)
elseif(STEP STREQUAL "scripts")
    record_run(scripts "scripts: [0-9]" odyssey scripts "${game_dir}")
elseif(STEP STREQUAL "objects")
    record_run(objects "objects: [0-9]" odyssey objects "${game_dir}")
elseif(STEP STREQUAL "startup")
    record_run(startup "startup: " odyssey startup "${game_dir}" end_m01aa 3)
elseif(STEP STREQUAL "menus")
    record_run(menus "menus: [0-9]" odyssey menus "${game_dir}" -hash)
elseif(STEP STREQUAL "play")
    record_run(play "play: " odyssey play "${game_dir}" ms:2000 key ms:2000 key ms:6000 move:480,293 ms:2000
               click:480,413)
elseif(STEP STREQUAL "enter")
    # The key after the loading screen's ends the entry's film, 01A.
    set(trask "")
    foreach(i RANGE 1 17)
        list(APPEND trask key ms:300)
    endforeach()
    record_run(enter "play: " odyssey play "${game_dir}" ms:2000 key ms:2000 key ms:6000 click:480,292 ms:500
               click:356,284 ms:500 click:535,186 ms:500 click:554,221 ms:500 click:264,484 ms:500 click:554,251
               ms:500 type:Tester ms:500 click:272,484 ms:500 click:554,282 ms:500 key ms:2000 key ms:500
               ${trask} hold:c:3000 ms:500 hold:d:400 ms:500 click:600,200 ms:1000 hold:w:1500 ms:500 quit)
elseif(STEP STREQUAL "areas")
    record_run(areas "failures" odyssey areas "${game_dir}")
elseif(STEP STREQUAL "reach")
    record_run(end_m01aa "doors all open" odyssey reach "${game_dir}" end_m01aa)
    record_run(end_m01ab "doors all open" odyssey reach "${game_dir}" end_m01ab)
elseif(STEP STREQUAL "media")
    record_run(media "failures" odyssey media "${game_dir}" -hash)
elseif(STEP STREQUAL "resources")
    set(ini "${OUTPUT}/${STEP}/swkotor.ini")
    set(ini_text "[Graphics Options]\nTexture Quality=2\n")
    file(WRITE "${ini}" "${ini_text}")
    string(STRIP "${ini_text}" shown)
    string(REPLACE "\n" " " shown "${shown}")
    set(record "${record}ini: the step's own, ${shown}\n")
    record_run(resources "problems" odyssey resources "${game_dir}" -ini "${ini}" -modules -hash)
elseif(STEP STREQUAL "verify")
    record_run(verify "whole" odyssey verify "${game_dir}")
elseif(STEP STREQUAL "import")
    # From the CDs' files (RELUVA_KOTOR_CDS: a folder holding the four,
    # each in a folder of its own), the CD with data1.hdr planned and the
    # others added, as the launcher's "Add Other Disc..." does.
    set(cds "$ENV{RELUVA_KOTOR_CDS}")
    if(cds STREQUAL "")
        message("SKIPPED: set RELUVA_KOTOR_CDS to a folder holding the game's four CDs' files to run this step")
        return()
    endif()
    file(REAL_PATH "${cds}" cds)
    file(GLOB discs LIST_DIRECTORIES true "${cds}/*")
    set(first "")
    set(others "")
    foreach(disc IN LISTS discs)
        file(GLOB header "${disc}/[Dd][Aa][Tt][Aa]1.[Hh][Dd][Rr]")
        if(header AND first STREQUAL "")
            set(first "${disc}")
        elseif(IS_DIRECTORY "${disc}")
            list(APPEND others -patch "${disc}")
        endif()
    endforeach()
    if(first STREQUAL "")
        message(FATAL_ERROR "No CD with data1.hdr in ${cds}")
    endif()
    set(into "${OUTPUT}/import")
    file(REMOVE_RECURSE "${into}")
    run_tool(out import "${first}" "${into}" ${others})
    string(REPLACE "${cds}" "<cds>" out "${out}")
    string(REPLACE "${into}" "<into>" out "${out}")
    string(REGEX MATCH "[0-9]+ files, [0-9.]+ MB" size "${out}")
    string(SHA256 sum "${out}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}import: ${sum} | ${size}\n")
    # Each file as the game's own setup installed it, by its name as setup
    # gave it: the install was made by it, so the names' case is the same.
    file(GLOB_RECURSE imported RELATIVE "${into}" "${into}/*")
    list(LENGTH imported count)
    set(same 0)
    foreach(name IN LISTS imported)
        if(EXISTS "${game_dir}/${name}")
            file(MD5 "${into}/${name}" a)
            file(MD5 "${game_dir}/${name}" b)
            if(a STREQUAL b)
                math(EXPR same "${same} + 1")
            else()
                set(record "${record}different from the install: ${name}\n")
            endif()
        else()
            set(record "${record}not in the install: ${name}\n")
        endif()
    endforeach()
    set(record "${record}the same as the install: ${same} of ${count} files\n")
    file(REMOVE_RECURSE "${into}")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
