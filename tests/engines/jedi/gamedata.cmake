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
#            at its top and its end among them (jedi menus)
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
    list(APPEND actions key:enter wait:300 key:escape wait:300 key:o wait:300 shot:message key:o wait:300 shot:mission
         key:a wait:300 shot:abort key:n key:q wait:300 shot:quit key:n key:c wait:300 shot:settings key:j wait:300
         shot:joystick)
    record_run(menus "joystick +[0-9a-f]+" jedi menus "${game_dir}" --agent First:14 ${actions})
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
