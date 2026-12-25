# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# KotOR's engine test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/odyssey/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/odyssey/games/kotor/TESTING.md.
#
# The game's install comes from RELUVA_KOTOR; without it the step is
# skipped. The launcher's entry for the game will do too once the engine
# recognises the game, in phase 3: until then the launcher can't add it.
#
# Each step runs reluva-tool on the install:
#   release    what the release is, by chitin.key's MD5: the engine doesn't
#              detect the game yet
#   archives   every resource of every archive read, each archive's as a
#              checksum (odyssey archives -hash)
#   formats    every GFF, 2DA and talk table decoded, the GFFs written back,
#              each kind's text as a checksum (odyssey formats -hash)
#   resources  the containers in the game's order of search after start-up
#              and with each module loaded, each resource they supply read,
#              each state's suppliers as a checksum
#              (odyssey resources -ini <its own> -modules -hash). Not the
#              install's swkotor.ini, which the player's options rewrite,
#              but one the step writes in OUTPUT with only what it needs:
#              Texture Quality=2, as the shipped one has. Every alias takes
#              the program's default, which names the same folder as the
#              shipped one's, in other case.
#
# A command that fails fails the step. The records, in
# tests/engines/odyssey/data/gamedata/<release>/<step>.txt, hold only
# counts, names of the game's files and checksums. Records so far: us-1.0
# (the US retail release, made on Linux).
#
# Environment: RELUVA_KOTOR, the install; and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding chitin.key and swkotor.exe")

# The release, by its key's MD5, which the records' folder is named after.
set(key "")
file(GLOB children "${game_dir}/*")
foreach(child IN LISTS children)
    get_filename_component(leaf "${child}" NAME)
    string(TOLOWER "${leaf}" leaf)
    if(leaf STREQUAL "chitin.key" AND NOT IS_DIRECTORY "${child}")
        set(key "${child}")
    endif()
endforeach()
if(key STREQUAL "")
    message(FATAL_ERROR "${game_dir} has no chitin.key: it isn't KotOR's install")
endif()
file(MD5 "${key}" key_md5)
if(key_md5 STREQUAL "46e33d68320eb3e9aa28cccc5258a23b")
    set(release "US 1.0")
    set(slug "us-1.0")
else()
    message(FATAL_ERROR "chitin.key's MD5 is ${key_md5}, a release the records don't know. Add it in "
                        "tests/engines/odyssey/gamedata.cmake, and its records with RELUVA_GAMEDATA_UPDATE=1.")
endif()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\nchitin.key: ${key_md5}\n")
elseif(STEP STREQUAL "archives")
    record_run(archives "problems" odyssey archives "${game_dir}" -hash)
elseif(STEP STREQUAL "formats")
    record_run(formats "failures" odyssey formats "${game_dir}" -hash)
elseif(STEP STREQUAL "resources")
    set(ini "${OUTPUT}/${STEP}/swkotor.ini")
    set(ini_text "[Graphics Options]\nTexture Quality=2\n")
    file(WRITE "${ini}" "${ini_text}")
    string(STRIP "${ini_text}" shown)
    string(REPLACE "\n" " " shown "${shown}")
    set(record "${record}ini: the step's own, ${shown}\n")
    record_run(resources "problems" odyssey resources "${game_dir}" -ini "${ini}" -modules -hash)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
