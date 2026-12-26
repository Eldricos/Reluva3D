# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Scooby-Doo! Phantom of the Knight's engine test with the game's own
# files: one step each time ctest runs this script (cmake -P), as
# registered by reluva_add_gamedata_test in
# src/engines/terraglyph/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/terraglyph/TESTING.md.
#
# The game's folder comes from RELUVA_PHANTOM, or the launcher's entry for
# it: an import, holding Scooby.exe, object.ini and the CD's files in its
# cd folder. Without either the step is skipped. Nothing is written there.
#
# Each step runs reluva-tool's terraglyph commands on the game:
#   release   what the game is (detect)
#   files     the folder's files and sizes (files)
#   sounds    every sound file's sounds and headers (dat-list), and one
#             voice written as the game plays it (dat-sound -played)
#   art       every room's background and object's frame drawn
#             (art-check); the rooms and objects listed (art-list); a room
#             and an object written (art-room, art-object)
#   text      the language file's messages and object.ini's objects,
#             against the art file (eng-strings, ini-objects)
#   viewer    each of the data viewer's pages, a few keys pressed (page)
# A command that fails fails the step. What each prints (the game's folder
# taken out) is checksummed, with a summary line, into a record, with a
# checksum of each picture and sound written:
# tests/engines/terraglyph/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english (the English CD imported, made on Linux); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them (TESTING.md).
#
# Environment: RELUVA_PHANTOM, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import of the game, holding Scooby.exe, object.ini and the cd folder")

# What the game is: the record's folder is named after its language
# ("english").
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "terraglyph/phantom: [^(]*\\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Phantom of the Knight isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

# A file of the CD's, in <var>.
function(cd_file var name)
    find_folder(cd "${game_dir}" cd)
    find_folder(scooby "${cd}" Scooby)
    file(GLOB found "${scooby}/*")
    foreach(path IN LISTS found)
        get_filename_component(leaf "${path}" NAME)
        string(TOLOWER "${leaf}" leaf)
        string(TOLOWER "${name}" want)
        if(leaf STREQUAL want)
            set(${var} "${path}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "No ${name} in ${game_dir}/cd/Scooby")
endfunction()

if(STEP STREQUAL "release")
    record_run(release "terraglyph/phantom" detect "${game_dir}")
endif()

if(STEP STREQUAL "files")
    record_run(files "" terraglyph files "${game_dir}")
endif()

if(STEP STREQUAL "sounds")
    foreach(name MUSIC SFX VOICE)
        cd_file(path ${name}.DAT)
        record_run(${name} "sounds," terraglyph dat-list "${path}")
    endforeach()
    set(dir "${OUTPUT}/${STEP}")
    record_run(voice "" terraglyph dat-sound "${path}" Sign_In.SHAGGY.Type_Name "${dir}/voice.wav" -played)
    record_file(voice.wav "${dir}/voice.wav")
endif()

if(STEP STREQUAL "art")
    cd_file(art TGIFILE.ART)
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}/knight")
    record_run(check "frames," terraglyph art-check "${art}")
    record_run(list "animations named" terraglyph art-list "${art}")
    record_run(room "" terraglyph art-room "${art}" ROOM_P01_Drawbridge "${dir}/room.png")
    record_file(room.png "${dir}/room.png")
    record_run(knight "" terraglyph art-object "${art}" OBJ_KST_KNIGHT1 "${dir}/knight")
    file(GLOB frames "${dir}/knight/*.png")
    list(SORT frames)
    foreach(frame IN LISTS frames)
        get_filename_component(leaf "${frame}" NAME)
        record_file("knight.${leaf}" "${frame}")
    endforeach()
endif()

if(STEP STREQUAL "text")
    cd_file(eng SCOOBY.ENG)
    cd_file(ini object.ini)
    cd_file(art TGIFILE.ART)
    record_run(messages "messages" terraglyph eng-strings "${eng}")
    record_run(objects "objects," terraglyph ini-objects "${ini}" "${art}")
endif()

if(STEP STREQUAL "viewer")
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    # The drawbridge with its objects a second on; the knight drinking;
    # a voice; object.ini scrolled.
    set(rooms_keys right right right right right right wait1000)
    set(objects_keys pgdn pgdn pgdn pgdn pgdn pgdn pgdn right right right right right down wait250)
    set(sounds_keys right right down down down)
    set(text_keys pgdn)
    foreach(page rooms objects sounds text)
        record_run(${page} "" terraglyph page "${game_dir}" ${page} "${dir}/${page}.png" ${${page}_keys})
        record_file(${page}.png "${dir}/${page}.png")
    endforeach()
endif()

gamedata_end("${release}" "${slug}")
