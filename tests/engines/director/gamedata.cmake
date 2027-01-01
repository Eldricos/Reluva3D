# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Director engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/director/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/director/games/battlegammon/TESTING.md.
#
# The game's folder (Battlegammon as Reluva imports it from its CD) comes
# from the environment variable named by GAME_ENV (RELUVA_BATTLEGAMMON), or
# the launcher's entry for the game. Without either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every member, frame and script of every movie and cast read to
#            its end, with a checksum of each file (director check -v)
#   opening  the logos and the opening film to the island menu: when each
#            frame comes, and a checksum of what it shows (director play)
#   menus    every button of the island menu and the options, with the help,
#            the box to open a saved game, and the film and pages at the end
#            (director run, as the next)
#   boards   each of the three boards opened, shown in 2-D and 3-D from both
#            sides, and left
#   play     a piece moved, taken back, moved where it can't go, then well;
#            the computer's turn and the next throw; the game saved, left and
#            opened again, by the options and as Continue Game does, then
#            played to its end at 30 frames a second
#   gothic   a whole game on the castle's board in each of its four views, played
#            with the mouse, hits and doublings and all; in the last the view
#            is changed in play
#   desert   the same on the spaceship's board, at the second level
#   canyon   the same on the canyon's, by two people
#   rules    32 games by our rules and by the game's own library, run in the
#            x86 emulator, every answer compared (director rules)
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/director/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: english.
#
# Environment: RELUVA_BATTLEGAMMON, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Battlegammon.dxr")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "director/battlegammon: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Battlegammon isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English\\)")
    set(slug "english")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "files read" director check "${game_dir}" -v)
elseif(STEP STREQUAL "opening")
    record_run(opening "Start" director play "${game_dir}/Battlegammon.dxr" Start)
elseif(STEP STREQUAL "menus")
    # Every setting changed twice; the help read and closed; a saved game not opened, then opened.
    file(REMOVE_RECURSE "${OUTPUT}/no-saves")
    record_run(menus "director run" director run "${game_dir}" "${OUTPUT}/no-saves"
        to:Start click:75,447 to:Option
        click:545,22 wait:100 click:545,22 wait:100
        click:547,96 wait:100 click:547,96 wait:100 click:547,96 wait:100
        click:547,204 wait:100 click:547,204 wait:100 click:547,283 wait:100 click:547,283 wait:100
        click:547,406 wait:500 key:27 click:547,362 wait:500 key:27 wait:500
        click:75,447 to:Start click:75,447 to:Option
        click:547,362 wait:500 key:13 to:2dGothic wait:1000 click:575,19 to:Start
        click:75,447 to:Option click:550,447 to:End wait:500 click:389,295 to:Option
        click:550,447 to:End wait:500 click:251,295 to:credits wait:6000)
elseif(STEP STREQUAL "boards")
    # In the setup the view is the button at 561,53, the home zone's side the one at 563,136 and "done" at 60,19.
    # The next board opens as the last one was seen.
    record_run(boards "director run" director run "${game_dir}" "${OUTPUT}/no-saves"
        to:Start click:119,117 to:2dGothic wait:1000
        click:75,20 to:gameSetup click:561,53 wait:100 click:60,19 to:3dGothic wait:500
        click:63,35 to:gameSetup click:563,136 wait:100 click:60,19 to:3drGothic wait:500
        click:63,35 to:gameSetup click:561,53 wait:100 click:60,19 to:2drGothic wait:500
        click:575,19 to:Start wait:500
        click:332,114 to:2drDesert wait:1000
        click:60,18 to:gameSetup click:561,53 wait:100 click:60,19 to:3drDesert wait:500
        click:62,21 to:gameSetup click:563,136 wait:100 click:60,19 to:3dDesert wait:500
        click:62,21 to:gameSetup click:561,53 wait:100 click:60,19 to:2dDesert wait:500
        click:576,19 to:Start wait:500
        click:372,280 to:2dCanyon wait:1000
        click:63,19 to:gameSetup click:561,53 wait:100 click:60,19 to:3dCanyon wait:500
        click:61,15 to:gameSetup click:563,136 wait:100 click:60,19 to:3drCanyon wait:500
        click:61,15 to:gameSetup click:561,53 wait:100 click:60,19 to:2drCanyon wait:500
        click:63,19 to:gameSetup wait:500
        click:60,444 to:2drCanyon wait:500 click:579,17 to:Start)
elseif(STEP STREQUAL "play")
    # The first throw is always a 1 and a 4 here. A click on a die at 274,20 throws them.
    set(saves "${OUTPUT}/saves")
    file(REMOVE_RECURSE "${saves}")
    record_run(play "director run" director run "${game_dir}" "${saves}"
        to:Start click:119,117 to:2dGothic wait:1000
        down:57,220 wait:200 move:221,300 wait:200 up:221,300 wait:1500 click:575,462 wait:500
        down:57,220 wait:200 move:180,240 wait:200 up:180,240 wait:500
        down:57,220 wait:200 move:221,300 wait:200 up:221,300 wait:1500
        click:290,250 wait:14500 click:274,20 wait:4000
        click:75,20 to:gameSetup click:560,19 wait:500 key:13 wait:500 click:60,19 to:2dGothic wait:500
        click:576,19 to:Start click:75,447 to:Option click:547,362 wait:500 key:13 to:2dGothic wait:1000)
    record_run(continue "throws and moves" director run "${game_dir}" "${saves}"
        open:Battlegammon.bbg cap:30 wait:1000 game:3)
elseif(STEP STREQUAL "gothic")
    record_run(gothic "throws and moves" director run "${game_dir}" "${OUTPUT}/no-saves"
        to:Start click:119,117 to:2dGothic wait:1000 game:1
        click:75,20 to:gameSetup click:561,53 wait:100 click:60,19 to:3dGothic wait:500 game:2
        click:63,35 to:gameSetup click:563,136 wait:100 click:60,19 to:3drGothic wait:500 game:3
        click:63,35 to:gameSetup click:561,53 wait:100 click:60,19 to:2drGothic wait:500 tour:4)
elseif(STEP STREQUAL "desert")
    record_run(desert "throws and moves" director run "${game_dir}" "${OUTPUT}/no-saves"
        to:Start click:75,447 to:Option click:547,96 wait:100 click:75,447 to:Start
        click:332,114 to:2dDesert wait:1000 game:5
        click:60,18 to:gameSetup click:561,53 wait:100 click:60,19 to:3dDesert wait:500 game:6
        click:62,21 to:gameSetup click:563,136 wait:100 click:60,19 to:3drDesert wait:500 game:7
        click:62,21 to:gameSetup click:561,53 wait:100 click:60,19 to:2drDesert wait:500 tour:8)
elseif(STEP STREQUAL "canyon")
    record_run(canyon "throws and moves" director run "${game_dir}" "${OUTPUT}/no-saves"
        to:Start click:75,447 to:Option click:545,22 wait:100 click:75,447 to:Start
        click:372,280 to:2dCanyon wait:1000 game:9
        click:63,19 to:gameSetup click:561,53 wait:100 click:60,19 to:3dCanyon wait:500 game:10
        click:61,15 to:gameSetup click:563,136 wait:100 click:60,19 to:3drCanyon wait:500 game:11
        click:61,15 to:gameSetup click:561,53 wait:100 click:60,19 to:2drCanyon wait:500 tour:12)
elseif(STEP STREQUAL "rules")
    record_run(rules "games won" director rules "${game_dir}" 32)
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
