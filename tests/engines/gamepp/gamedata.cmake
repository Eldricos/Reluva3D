# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Game++ engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/gamepp/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/gamepp/TESTING.md.
#
# The game's folder (Star Wars: Force Commander installed or imported: the
# one holding Force.exe) comes from the environment variable named by
# GAME_ENV (RELUVA_FORCECOMMANDER), or the launcher's entry for the game.
# Without either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release   what the game is (detect)
#   archives  every file in its archives read, each kind as a checksum of
#             its names and contents (gamepp rpk -check)
#   contents  every file whose contents are known read, and what they hold
#             counted (gamepp data); every script listed as text, without
#             the commands' names and with them (gamepp script -all)
#   media     every cut scene and all the music decoded, with checksums and
#             lengths (gamepp movies and music); it takes the cut scenes to
#             be there, as in an import (setup leaves them on the CD)
#   viewer    the data viewer's pages, a checksum of each (gamepp view)
#   menus     the scripts run by Reluva: the opening titles, the main menu, a player made and
#             chosen, and the skirmish's settings; what each shows, what it
#             came to that isn't done, and the saved player (gamepp run)
#   players   a game between two copies of Reluva through the game's own
#             screens: one hosts, the other finds it and joins, both give
#             orders; what each shows, and that they're in step (-pcs)
#   host      the retail program run in the emulator for its first seconds:
#             the script commands it registers, and the first its scripts
#             call (gamepp host -commands)
# A command that fails fails the step. The records, in
# tests/engines/gamepp/data/gamedata/<release>/<step>.txt, hold only counts
# and checksums. Records so far: english-1.0 (the US retail CDs) and
# english-1.1 (the same with the update), made on Linux.
#
# Environment: RELUVA_FORCECOMMANDER, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Force.exe")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "gamepp/forcecommander: Star Wars: Force Commander \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Force Commander isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "archives")
    set(archives "${game_dir}/Resource/forcecommand")
    record_run(data "files in" gamepp rpk "${archives}/forcecommand.rpk" -check)
    record_run(speech "files in" gamepp rpk "${archives}/Voice Lines.rpk" -check)
    if(EXISTS "${archives}/fcv1p1.rpk")
        record_run(update "files in" gamepp rpk "${archives}/fcv1p1.rpk" -check)
    endif()
elseif(STEP STREQUAL "contents")
    record_run(files "read" gamepp data "${game_dir}")
    record_run(scripts "lines" gamepp script "${game_dir}" -all -numbers)
    record_run(names "lines" gamepp script "${game_dir}" -all)
elseif(STEP STREQUAL "media")
    record_run(music "unpacked" gamepp music "${game_dir}")
    file(GLOB movies "${game_dir}/Resource/Movies/*.[zZ][nN][mM]")
    if(NOT movies)
        message(FATAL_ERROR "The cut scenes aren't in ${game_dir}: import both CDs")
    endif()
    record_run(movies "decoded" gamepp movies "${game_dir}")
elseif(STEP STREQUAL "viewer")
    # A character's animation, a landscape's maps, and each page's first.
    record_run(models "Reluva" gamepp view "${game_dir}" "tab,/,b,r,e,n,_,r,e,b,enter,v,v,b")
    record_run(landscapes "Reluva" gamepp view "${game_dir}" "tab,tab,/,r,u,u,l,1,enter,m,m,m")
    record_run(others "Reluva" gamepp view "${game_dir}" "right,tab,tab,tab,tab,tab,tab,right,tab,right,tab,k,k,tab,right")
elseif(STEP STREQUAL "menus")
    set(out "${OUTPUT}/menus")
    file(REMOVE_RECURSE "${out}")
    file(MAKE_DIRECTORY "${out}")
    # The opening titles are over by the 60th frame.
    set(player -do "60:click 192,152" -do "90:click 450,305" -do "115:type test" -do "120:click 575,425")
    set(skirmish -do "150:click 150,127" -do "180:click 575,425" -do "215:click 200,190")
    # The opening's fourth movie, black above and below, after three ended with Space.
    record_run(opening "objects" gamepp run "${game_dir}" 160 -movies -saves "${out}/none" -png "${out}/opening.png"
               -do "40:key 32" -do "80:key 32" -do "120:key 32")
    record_file(opening.shown "${out}/opening.png")
    record_run(main "objects" gamepp run "${game_dir}" 60 -saves "${out}/none" -png "${out}/main.png")
    record_file(main.shown "${out}/main.png")
    record_run(player "objects" gamepp run "${game_dir}" 145 -saves "${out}/saves" -png "${out}/player.png" ${player})
    record_file(player.shown "${out}/player.png")
    record_file(player.saved "${out}/saves/Players/FoCom000.sfe")
    file(REMOVE_RECURSE "${out}/saves")
    record_run(skirmish "objects" gamepp run "${game_dir}" 260 -saves "${out}/saves" -png "${out}/skirmish.png"
               ${player} ${skirmish})
    record_file(skirmish.shown "${out}/skirmish.png")
elseif(STEP STREQUAL "players")
    set(out "${OUTPUT}/players")
    file(REMOVE_RECURSE "${out}")
    file(MAKE_DIRECTORY "${out}")
    set(do "")
    foreach(pc 1 2)
        # Multiplayer, a player's name, TCP/IP.
        list(APPEND do -do "${pc}@60:click 192,190" -do "${pc}@90:type test${pc}" -do "${pc}@100:click 606,425"
             -do "${pc}@140:click 240,139")
    endforeach()
    set(host -do "1@160:click 447,305" -do "1@190:click 606,425" -do "1@320:click 606,425")
    set(join -do "2@160:click 175,305" -do "2@200:click 447,305" -do "2@235:click 190,128" -do "2@245:click 606,425"
        -do "2@285:type hello" -do "2@288:key 13" -do "2@300:click 489,161")
    # The nearest unit chosen, and sent somewhere.
    set(orders -do "1@440:move 320,229" -do "1@445:click 320,229" -do "1@460:move 420,260" -do "1@464:rclick 420,260"
        -do "2@440:move 320,229" -do "2@445:click 320,229" -do "2@460:move 220,260" -do "2@464:rclick 220,260")
    record_run(lobby "PC [12]" gamepp run "${game_dir}" 318 -pcs 2 -saves "${out}/lobby" -png "${out}/lobby.png" ${do}
               ${host} ${join})
    record_run(battle "PC [12]" gamepp run "${game_dir}" 560 -pcs 2 -saves "${out}/saves" -png "${out}/battle.png" ${do}
               ${host} ${join} ${orders})
    foreach(picture lobby battle)
        record_file(${picture}.host "${out}/${picture}.png")
        record_file(${picture}.joined "${out}/${picture}-2.png")
    endforeach()
elseif(STEP STREQUAL "host")
    set(out "${OUTPUT}/host")
    file(REMOVE_RECURSE "${out}")
    file(MAKE_DIRECTORY "${out}")
    # The scripts start within 2 or 3 seconds; the opening movie is on after.
    run_tool(log gamepp host "${game_dir}" -seconds 10 -write "${out}/write" -commands "${out}/commands.log")
    file(REMOVE_RECURSE "${out}/write")
    # As text, not lists, which names with ; or [ in them would break.
    string(REPLACE ";" "," log "${log}")
    foreach(kind library group command operator)
        string(REGEX MATCHALL "\n${kind}: [0-9a-f]+" found "${log}")
        list(LENGTH found count)
        # Not how many times each was called.
        string(REGEX REPLACE " x[0-9]+ " " " names "${log}")
        string(REGEX MATCHALL "\n${kind}: [^\n]*" names "${names}")
        string(SHA256 sum "${names}")
        string(SUBSTRING "${sum}" 0 16 sum)
        string(APPEND record "${kind}: ${sum} | ${count} registered\n")
    endforeach()
    # The first calls, without their times and arguments.
    file(READ "${out}/commands.log" calls LIMIT 40000)
    string(REGEX REPLACE "(^|\n)[0-9.]+ " "\\1" calls "${calls}")
    string(REGEX REPLACE " \\([0-9a-f ]*\\)\n" "\n" calls "${calls}")
    string(LENGTH "${calls}" length)
    if(length LESS 3000)
        message(FATAL_ERROR "The scripts called too little: see ${out}/commands.log")
    endif()
    string(SUBSTRING "${calls}" 0 3000 calls)
    string(SHA256 sum "${calls}")
    string(SUBSTRING "${sum}" 0 16 sum)
    string(APPEND record "calls: ${sum} | the first 3000 characters\n")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
