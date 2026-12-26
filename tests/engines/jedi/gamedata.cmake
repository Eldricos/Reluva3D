# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Dark Forces' engine test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/jedi/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/jedi/games/darkforces/TESTING.md.
#
# The game's folder comes from RELUVA_DARKFORCES. Without the variable or a
# launcher entry the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   formats  every file of the kinds Reluva reads, in all the game's
#            archives, read to its end: how many of each kind, and a
#            checksum of what they hold (jedi formats -hash)
#   scenes   every cut scene of the game's list, played with no window: when
#            each came on, for how long, how many pictures it showed, and a
#            checksum of them, their colours and times (jedi scenes)
#   menus    the menus, with an agent made up for it who has reached the last
#            mission: a checksum of what each shows, every mission's briefing
#            at its top and its end, and the data pad's pages among them
#            (jedi menus)
#   frames   four places in each level: a checksum of what's drawn there,
#            which was the original's to the pixel (jedi frames)
#   play     the Secret Base played from its landing to its end at each
#            difficulty: a checksum of where the player was after each part,
#            with what health, shields and random number, and of what was
#            heard and read, all of which was the original's to the last bit
#            (jedi play). What the player's hands do is in
#            tests/engines/jedi/data/secret-base-<difficulty>.keys
#   missions each mission finished, by a player with every weapon who is put
#            down where something has to be done and does it, in the order
#            that the mission wants: checksums as for play. The original's
#            were finished by the same, each in the same frame (jedi play)
#   music    every mission's music, from calm to a fight and back: a
#            checksum of its notes, all of which were the original's
#            (jedi music)
#
# A command that fails fails the step. The records, in
# tests/engines/jedi/data/gamedata/<release>/<step>.txt, hold only counts,
# kinds of file and checksums.
#
# Environment: RELUVA_DARKFORCES, the install; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the game's install")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "jedi/darkforces: Star Wars: Dark Forces \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Dark Forces isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[ ,]+" "-" slug "${slug}")

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
elseif(STEP STREQUAL "formats")
    record_run(formats "voc  +[0-9]+ files" jedi formats "${game_dir}" -q -hash)
elseif(STEP STREQUAL "scenes")
    record_run(scenes "logo +from +[0-9]+ ms" jedi scenes "${game_dir}")
elseif(STEP STREQUAL "menus")
    # Out of the opening; the agent's name, and the questions there are.
    set(actions key:escape wait:500 shot:agents key:n type:Second shot:name key:enter key:r wait:300 shot:remove key:y
        wait:300 key:tab)
    foreach(mission RANGE 13)
        list(APPEND actions key:up)
    endforeach()
    foreach(mission RANGE 1 14)
        # Escape ends the scene that some missions have; without one it
        # leaves the briefing, so that it's come back to.
        list(APPEND actions key:enter wait:300)
        if(mission MATCHES "^(2|5|6|8|10|14)$")
            list(APPEND actions key:escape wait:300)
        endif()
        list(APPEND actions shot:briefing${mission} key:pagedown key:pagedown key:pagedown key:pagedown key:pagedown
             key:pagedown key:pagedown shot:end${mission} key:c wait:300 key:down)
    endforeach()
    list(APPEND actions key:enter wait:300 key:escape wait:300 key:o wait:300 key:f1 wait:300 shot:map key:space
         wait:300 shot:weapons key:space wait:300 shot:items key:space wait:300 shot:goals key:space wait:300
         shot:words key:escape wait:300 key:escape wait:300 shot:mission key:a wait:300 shot:abort key:n key:q
         wait:300 shot:quit key:n key:c wait:300 shot:settings key:j wait:300 shot:joystick)
    record_run(menus "joystick +[0-9a-f]+" jedi menus "${game_dir}" --agent First:14 ${actions})
elseif(STEP STREQUAL "frames")
    # x, y, z, and which way it looks: across and up.
    set(ARC -729.07,92.31,-528.67,7120,0 -707.76,94.14,-404.80,16209,1321
        -725.20,95.33,-450.16,15703,-366 -477.91,-65.38,460.29,16135,-830)
    set(DTENTION 196.12,-6.38,521.24,8411,130 191.84,-9.18,500.72,3974,0
        197.92,24.96,397.74,13276,0 112.58,34.14,345.53,16209,1321)
    set(EXECUTOR -1116.55,-55.35,286.90,13899,337 -1104.74,31.61,354.27,9275,1458
        -604.86,2.62,203.53,16135,-830 -1042.73,31.11,220.49,3257,1171)
    set(FUELSTAT -72.04,15.92,-277.63,8097,974 -176.19,-79.87,-336.56,9384,0
        -283.78,-24.23,-198.31,13099,-70 118.52,-21.71,-412.85,13153,-1150)
    set(GROMAS 39.51,-25.78,287.34,13921,-290 150.73,-42.37,362.52,4526,-109
        -409.07,94.33,356.16,5160,0 36.08,-29.80,338.03,8325,0)
    set(IMPCITY 935.51,-143.08,-129.22,11944,0 911.49,-67.91,-283.62,12179,-724
        905.67,-142.48,-196.68,7260,1317 313.87,-198.03,-337.02,7774,0)
    set(JABSHIP 172.48,3.87,6.29,1834,0 531.05,-0.85,170.96,12350,0
        453.92,-8.54,304.07,930,1347 347.30,8.92,558.66,13179,0)
    set(NARSHADA -331.40,-36.67,-86.28,4804,0 -97.00,-23.15,-425.46,14660,0
        -284.36,-3.58,-125.66,1852,0 -487.11,-81.87,-175.73,16186,0)
    set(RAMSHED -248.73,3.18,691.65,4987,1109 -185.52,11.68,144.93,13869,0
        -205.77,-19.88,-155.72,3180,0 -143.25,25.56,526.76,7161,0)
    set(ROBOTICS 3.03,-22.68,288.83,2192,0 349.43,-24.94,193.89,10154,0
        68.72,-0.80,292.90,8877,0 -219.20,2.46,229.15,2743,-915)
    set(SECBASE 182.79,12.92,276.65,13179,0 300.40,12.35,299.04,9289,0
        287.88,-7.71,322.32,13153,-1150 248.59,-6.45,259.33,6169,1125)
    set(SEWERS 102.70,1.79,380.36,5397,365 322.19,-2.09,213.83,13692,0
        -5.61,21.20,442.04,14390,193 126.48,-0.37,354.61,13274,0)
    set(TALAY 431.05,-20.08,691.48,11944,0 364.51,-14.14,671.71,3727,0
        398.46,-21.28,754.71,10944,503 284.40,-12.37,664.47,3944,0)
    set(TESTBASE -68.63,64.20,111.01,5421,0 -82.74,12.20,3.60,6626,0
        -255.63,-4.38,44.65,8411,130 -12.92,14.35,-6.92,9289,0)
    foreach(level ARC DTENTION EXECUTOR FUELSTAT GROMAS IMPCITY JABSHIP NARSHADA RAMSHED
            ROBOTICS SECBASE SEWERS TALAY TESTBASE)
        record_run(${level} "3 +sector +[0-9]+ +[0-9a-f]+" jedi frames "${game_dir}" ${level} ${${level}})
    endforeach()
elseif(STEP STREQUAL "play")
    # The random number that each was won with in the original.
    foreach(run IN ITEMS "1 easy 0x742389a1" "2 medium 0x21" "3 hard 0x63")
        separate_arguments(run)
        list(GET run 0 difficulty)
        list(GET run 1 name)
        list(GET run 2 dice)
        record_run(${name} "complete" jedi play "${game_dir}" SECBASE --difficulty ${difficulty} --dice ${dice} --keys
                   "${CMAKE_CURRENT_LIST_DIR}/data/secret-base-${name}.keys")
    endforeach()
elseif(STEP STREQUAL "missions")
    # The first five frames let the machinery begin.
    string(CONCAT ARC
           "#104,-458,-224,4096 u:2 #254,-464,638,0 -:2 u:2 #274,-440,158,8192 -:2 u:2 #382,-383.96,-496.47,0 "
           "-:10")
    set(DTENTION "#102,135.61,614.61,0 -:10")
    string(CONCAT EXECUTOR
           "+imlame #140,-248.3,151.6,0 #122,-240,151,4096 -:2 u:2 -:300 #105,-170,153,4096 u:2 -:600 "
           "#97,-96,117,4096 u:2 -:150 #120,-96,110,4096 u:2 -:300 #113,-55,56,0 -:125")
    set(FUELSTAT "#369,-187.84,-320.29,5689 u:2 #314,-579.67,-139.8,1592 -:2 u:2 #392,-421.65,-162.4,0 -:2 u:2 -:600")
    set(GROMAS "#148,-409.58,358.24,5408 u:2 -:300 #247,-167.09,501.27,9531 f:8 -:40")
    string(CONCAT IMPCITY
           "#338,864.36,-236.28,0 -:3 #208,600,-249.47,4096 u:2 -:150 #180,423.45,339.34,0 -:2 "
           "#251,976.94,-249.39,0 -:80")
    set(JABSHIP "#225,464.27,378.19,0 -:5 #202,160.34,-47.99,0 @336,36.95,284,0 -:10")
    set(NARSHADA "#141,-41.98,5.93,0 -:5")
    set(RAMSHED "#263,-222,944,0 u:2 -:20")
    string(CONCAT ROBOTICS
           "#368,-300.1,293.18,4096 u:2 #369,-127.25,392.97,9559 -:2 u:2 #371,-127.36,192.8,14974 -:2 u:2 "
           "#258,-273.16,529.23,0 -:10")
    set(SECBASE "-:2 #29,239.39,274.64,0 -:3 #188,164.71,301.35,0 -:300")
    string(CONCAT SEWERS
           "#285,105,297.4,0 f:8 #340,258.15,344.63,5085 u:2 f:8 #343,262.67,318.99,14332 u:2 f:8 "
           "#359,317.85,344.63,11299 u:2 -:10")
    set(TALAY "-:150 #236,487,710,0 -:2 #93,226.62,25.42,10243 u:2 -:150 #277,0.85,223.8,0 -:300")
    set(TESTBASE "#78,-92.14,100.9,0 -:3 #306,349.4,476,4096 f:8 -:80")
    foreach(level ARC DTENTION EXECUTOR FUELSTAT GROMAS IMPCITY JABSHIP NARSHADA RAMSHED
            ROBOTICS SECBASE SEWERS TALAY TESTBASE)
        separate_arguments(parts UNIX_COMMAND "${${level}}")
        record_run(${level} "complete" jedi play "${game_dir}" ${level} --armed --difficulty 1 --dice 0x742389ac -:5
                   ${parts})
    endforeach()
elseif(STEP STREQUAL "music")
    foreach(mission RANGE 1 14)
        record_run(mission${mission} "# [0-9]" jedi music "${game_dir}" ${mission} --picks 1,0,1 stalk:4200 fight:17000
                   stalk:25000)
    endforeach()
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
