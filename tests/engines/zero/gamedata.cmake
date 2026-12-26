# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Zero engine's test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/zero/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine tests)
# and docs/engines/zero/games/swbf/TESTING.md.
#
# The game's folder (Star Wars Battlefront installed, the one holding
# LaunchBF.exe and GameData) comes from the environment variable named by
# GAME_ENV (RELUVA_SWBF), or the launcher's entry for the game. Without
# either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every file checked as Verify Game Files does (verify), and every
#            chunk of its containers read and counted by kind (check)
#   open     every texture, font, text, model, animation, sky and map opened,
#            and what they name that isn't there listed (open)
#   sounds   every sample and every piece of a stream decoded, and what the
#            sounds' settings and the maps name looked up (sounds)
#   fight    every class of soldier put on a map, moved about, and each of its
#            weapons used (fight)
#   drive    every class of vehicle and fixed gun driven, flown and shot (drive)
#   scripts  every compiled script read, and every mission set up (scripts)
#   battles-*  every mission on a planet's maps fought to its end between the
#            computer's soldiers, won by each side in turn (battle)
#   won, lost  the same battle played through the game's own screens, by a
#            player who stands still, with the better soldiers and the worse (play)
#   menus    the menus walked by their own scripts, a way at a time, to the
#            maps they end at, and by chance (menus)
#   campaign-cw, campaign-gcw  a campaign from the menus to its last film,
#            its first mission left and lost before it's won (menus)
#   conquest-won, conquest-lost  Galactic Conquest from the menus until the
#            galaxy is won or lost; the first saved and loaded on the way (menus)
#   together-battle, together-people  games in one process that find each
#            other through the menus: a battle fought to its end and the next
#            begun, the guest leaving, and the host; a dedicated session with a
#            password joined by its address, somebody late, and one voted out
#            (together)
#   import   the game imported from its three CDs (import, from the folder
#            RELUVA_SWBF_CDS names, which holds their images or a folder for
#            each), every file compared with the installed game's
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/zero/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on Linux:
# english-1.0.
#
# Environment: RELUVA_SWBF, the game's folder; RELUVA_SWBF_CDS, the folder of
# its CDs (the import step); and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding LaunchBF.exe and GameData")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "zero/swbf: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Star Wars Battlefront isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English, 1\\.0\\)")
    set(slug "english-1.0")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(verify "every file" zero verify "${game_dir}")
    record_run(chunks "files, " zero check "${game_dir}")
elseif(STEP STREQUAL "open")
    record_run(open "opened|placed" zero open "${game_dir}")
elseif(STEP STREQUAL "sounds")
    record_run(sounds "decoded|looked up" zero sounds "${game_dir}")
elseif(STEP STREQUAL "fight")
    record_run(fight "[0-9]+ (classes|things)" zero fight "${game_dir}")
elseif(STEP STREQUAL "drive")
    record_run(drive "classes" zero drive "${game_dir}")
elseif(STEP STREQUAL "scripts")
    record_run(scripts "scripts" zero scripts "${game_dir}")
elseif(STEP MATCHES "^battles-(.*)$")
    set(missions_bes bes1a bes1a_h bes1r bes2a bes2a_h bes2r)
    set(missions_end end1a end1a_h)
    set(missions_geo geo1r geo1r_h)
    set(missions_hot hot1i hot1i_h)
    set(missions_kam kam1c kam1c_h)
    set(missions_kas kas1c kas1c_h kas1i kas2c kas2c_h kas2i)
    set(missions_nab nab1c nab1c_h nab1i nab2a nab2c nab2c_h)
    set(missions_rhn rhn1i rhn1r rhn1r_h rhn2a rhn2a_h rhn2c)
    set(missions_tat tat1i tat1i_h tat1r tat2i tat2i_h tat2r)
    set(missions_yav yav1c yav1i yav1i_h yav2i yav2i_h yav2r)
    foreach(mission IN LISTS missions_${CMAKE_MATCH_1})
        foreach(side 1 2)
            # The Gungans' battle is a close one even with help: they lose it by chance 1 and 2.
            set(chance 1)
            if("${mission}-${side}" STREQUAL "nab1c_h-2")
                set(chance 3)
            endif()
            record_run("${mission}-${side}" "won" zero battle "${game_dir}" ${mission} ${side} ${chance})
        endforeach()
    endforeach()
elseif(STEP STREQUAL "won" OR STEP STREQUAL "lost")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    set(side 1)
    if(STEP STREQUAL "lost")
        set(side 2)
    endif()
    # The first side is the better one in both.
    record_run(play "as team" zero play "${game_dir}" "${OUTPUT}/${STEP}" nab1c ${side} 1)
elseif(STEP MATCHES "^(menus|campaign-.*|conquest-.*)$")
    # A player is made first, whose folder the other ways start from.
    set(player "${OUTPUT}/${STEP}/player")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${player}")
    record_run(player "ifs_|to play" zero menus "${game_dir}" "${player}"
        ~ifs_login 1 448,408 1 back back back back back back back back =Zoe enter 3 304,289 ~ifs_main 1 ?)
    set(login ~ifs_login 1 "!ifs_login_StartLoadProfile(ifs_login_listbox_contents[1].showstr, nil)" ~ifs_main 1)
    function(walk name)
        file(COPY "${player}/" DESTINATION "${OUTPUT}/${STEP}/${name}")
        record_run(${name} "ifs_|to play" zero menus "${game_dir}" "${OUTPUT}/${STEP}/${name}" ${login} ${ARGN})
        set(record "${record}" PARENT_SCOPE)
    endfunction()
    # From a planet chosen to the battle: the bonus, the other side's turn.
    set(galaxy 293,367 4 151,320 ~ifs_meta_opts 1 673,600 6 348,117 2 686,585 3 enter)
    set(turn 364,370/686,585/enter) # goes on without saving
    if(STEP STREQUAL "campaign-cw")
        walk(all 293,367 4 164,254 4 745,585 leave 5 ? lose 5 win win win win win win win 6 400,300 5 ?)
    elseif(STEP STREQUAL "campaign-gcw")
        walk(all 293,367 4 201,287 4 745,585 win win win win win win win win win 6 400,300 5 ?)
    elseif(STEP STREQUAL "conquest-won")
        walk(began ${galaxy} win 269,396 3 193,200 1 723,585 5 ?)
        record_run(saved "ifs_" zero menus "${game_dir}" "${OUTPUT}/${STEP}/began" ${login}
            293,367 4 151,320 ~ifs_meta_opts 1 349,600 4 193,200 1 723,585 6 ?
            win:${turn} win:${turn} win:${turn} win:${turn} win:${turn} win:${turn} win:${turn} win:${turn}
            5 400,300 5 ?)
    elseif(STEP STREQUAL "conquest-lost")
        walk(all ${galaxy} lose:${turn} lose:${turn} lose:${turn} lose:${turn} 5 400,300 5 ?)
    else()
        walk(action 293,367 4 131,353 3 122,152 122,152 1 105,300 1 400,585 3 enter 2)
        walk(campaign 293,367 4 164,254 4 764,585 4 764,585 4 737,585 4)
        walk(conquest ${galaxy} 4 enter 5 enter 6 enter 6)
        walk(options 267,414 4 313,251 1 esc 1 313,284 1 esc 1 293,317 1 esc 1 326,350 1 esc 1 ?)
        walk(others 289,392 4 278,303 4 ?)
        # (Some seeds find errors that are the scripts' own: these don't.)
        walk(chance *11)
    endif()
elseif(STEP MATCHES "^together-(.*)$")
    set(player "${OUTPUT}/${STEP}/player")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${player}")
    record_run(player "ifs_" zero menus "${game_dir}" "${player}"
        ~ifs_login 1 448,408 1 back back back back back back back back =Zoe enter 3 304,289 ~ifs_main 1)
    # Several players from their main menus on, by the way they take there.
    function(play name count way)
        set(steps "")
        foreach(i RANGE 1 ${count})
            file(COPY "${player}/" DESTINATION "${OUTPUT}/${STEP}/${name}/${i}")
            list(APPEND steps ${i}:~ifs_login ${i}:1
                "${i}:!ifs_login_StartLoadProfile(ifs_login_listbox_contents[1].showstr, nil)"
                ${i}:~ifs_main ${i}:1 ${i}:289,392 ${i}:3 ${i}:${way} ${i}:2)
        endforeach()
        record_run(${name} "ifs_|session|seat|against" zero together "${game_dir}" "${OUTPUT}/${STEP}/${name}"
            ${count} ${steps} ${ARGN})
        set(record "${record}" PARENT_SCOPE)
    endfunction()
    set(naboo 1:105,363 1:105,363 1:1 1:82,267 1:1)
    set(hosted 1:245,320 1:2 ${naboo} 1:739,585 2:235,292 2:3)
    set(joined 2:145,85 2:1 2:764,585 2:battle)
    if(STEP STREQUAL "together-battle")
        play(fought 2 278,303 ${hosted} 2:? help:1 1:battle ${joined} 1:1 1:enter 2:enter
            1:stage:stats 2:1 2:? 1:esc 2:stage:loading 2:battle 2:3 1:who)
        play(guest 2 278,303 ${hosted} 1:battle ${joined} 2:esc 2:1 2:299,362 2:1 2:360,360 2:menus 2:3 2:? 1:3 1:who)
        play(host 2 278,303 ${hosted} 1:battle ${joined} 1:esc 1:1 1:299,362 1:1 1:360,360 1:menus
            2:menus 2:3 2:? 2:400,395 2:2)
    else()
        # Its options, with "Dedicated Server" on; then the wrong password and the right one.
        play(dedicated 2 341,336 1:245,292 1:2 ${naboo} 1:159,498 1:=abc 1:400,585 1:2 1:239,194 1:1 1:?
            1:686,585 1:1 1:739,585 1:3 2:245,320 2:1 2:788,585 2:3 2:? 2:enter 2:1 2:enter 2:1
            2:245,320 2:1 2:266,445 2:=abc 2:.5 2:788,585 2:battle 2:3 2:enter 2:12 2:who)
        set(all "")
        foreach(i 2 3 4)
            list(APPEND all ${i}:235,292 ${i}:3 ${i}:145,85 ${i}:1 ${i}:764,585 ${i}:battle)
        endforeach()
        # The last comes late, and is voted out by the other on their side.
        play(voted 4 278,303 1:245,320 1:2 ${naboo} 1:739,585 1:battle 1:enter 1:20 ${all} 2:enter 3:enter 4:enter
            1:6 2:+tab 2:.5 2:? 2:41,164 2:.5 2:362,585 2:1 1:who 4:3 4:?)
    endif()
elseif(STEP STREQUAL "import")
    set(cds "$ENV{${GAME_ENV}_CDS}")
    if(cds STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CDS to a folder holding the game's three CDs to run this step")
        return()
    endif()
    file(REAL_PATH "${cds}" cds)
    set(into "${OUTPUT}/import")
    file(REMOVE_RECURSE "${into}")
    run_tool(out import "${cds}" "${into}")
    string(REGEX MATCH "[0-9]+ files, [0-9.]+ MB" size "${out}")
    set(record "import: ${size}\n")
    # Names are matched whatever their capitals: the CDs' documents differ
    # in them from the install's.
    file(GLOB_RECURSE installed RELATIVE "${game_dir}" "${game_dir}/*")
    foreach(name IN LISTS installed)
        string(TOLOWER "${name}" lower)
        set("installed:${lower}" "${name}")
    endforeach()
    file(GLOB_RECURSE imported RELATIVE "${into}" "${into}/*")
    list(LENGTH imported count)
    set(same 0)
    foreach(name IN LISTS imported)
        string(TOLOWER "${name}" lower)
        set(key "installed:${lower}")
        if(NOT DEFINED "${key}")
            string(APPEND record "not in the install: ${name}\n")
            continue()
        endif()
        file(MD5 "${into}/${name}" a)
        file(MD5 "${game_dir}/${${key}}" b)
        if(a STREQUAL b)
            math(EXPR same "${same} + 1")
        else()
            string(APPEND record "different from the install: ${name}\n")
        endif()
    endforeach()
    string(APPEND record "the same as the install: ${same} of ${count} files\n")
    file(REMOVE_RECURSE "${into}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
