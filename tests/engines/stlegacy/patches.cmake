# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Legacy's official patches, with the game's own files: run by
# ctest (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/stlegacy/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/stlegacy/TESTING.md.
#
# The patches come from the environment variable named by GAME_ENV
# (RELUVA_STLEGACY_PATCHES): a folder holding STL_patch_v1.1.exe and
# STLegacyv1.2.exe. Without it the step is skipped. Nothing is written
# there, nor in the game's folders below.
#
#   read     each patch's files as Reluva takes them out of it (stlegacy
#            patch): path, size and MD5, each checked against the setup's
#            own size and MsiFileHash
#   install  English 1.0's install (RELUVA_STLEGACY) imported with 1.1,
#            with 1.2 alone, and with both in turn: what is found there,
#            and every file's MD5 (stlegacy hashes), which must be the
#            english-1.1 or english-1.2 record's (gamedata.cmake's import
#            step, made on the installs the patches' own setups made);
#            then the release table for Verify Game Files made of these
#            imports and the install (stlegacy release-files, checked
#            against the DVD's and the patches' MsiFileHash where
#            RELUVA_STLEGACY_DISC gives the DVD), which must be the one
#            built in, src/engines/stlegacy/data/release-files.txt
#   dvd      the same imports from the DVD (RELUVA_STLEGACY_DISC, as for
#            disc.cmake), checked against the same records
#
# The records (counts and checksums) are tests/engines/stlegacy/data/
# gamedata/patches/<step>.txt. The install step writes and deletes about
# 10 GB and takes about a minute; the dvd step about 3.4 GB at a time, in
# about three minutes.

include("${HELPERS}")
gamedata_begin("the folder holding STL_patch_v1.1.exe and STLegacyv1.2.exe")

set(patch11 "${game_dir}/STL_patch_v1.1.exe")
set(patch12 "${game_dir}/STLegacyv1.2.exe")
foreach(patch IN ITEMS "${patch11}" "${patch12}")
    if(NOT EXISTS "${patch}")
        message(FATAL_ERROR "${GAME_ENV} has no ${patch}")
    endif()
endforeach()

# Every file's MD5 in `dir` but DirectX/'s, recorded as <name>, and its
# checksum in <var>: as gamedata.cmake's import step records a release's.
function(record_hashes name dir var)
    run_tool(out stlegacy hashes "${dir}")
    string(REGEX REPLACE "[^\n]*  [Dd][Ii][Rr][Ee][Cc][Tt][Xx]/[^\n]*\n" "" out "${out}")
    string(REGEX REPLACE "hashes: [^\n]*\n$" "" out "${out}")
    file(WRITE "${OUTPUT}/${STEP}/${name}.txt" "${out}")
    string(SHA256 sum "${out}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}${name}: ${sum}\n" PARENT_SCOPE)
    set(${var} "${sum}" PARENT_SCOPE)
endfunction()

# The hashes line of a release's committed import record, in <var>.
function(recorded_hashes var release)
    set(file "${RECORDS}/${release}/import.txt")
    file(STRINGS "${file}" lines REGEX "^hashes: ")
    if(NOT lines MATCHES "^hashes: ([0-9a-f]+)")
        message(FATAL_ERROR "${file} has no hashes line")
    endif()
    set(${var} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

# 1.0 from `source` imported to `game` with the patches after it; what's
# found there and its files' MD5s recorded as <name>, checked against
# `release`'s record.
function(import_patched name source game release)
    file(REMOVE_RECURSE "${game}")
    set(patches "")
    foreach(patch IN LISTS ARGN)
        list(APPEND patches -patch "${patch}")
    endforeach()
    record_run(${name}.import " files, [0-9.]+ MB" import "${source}" "${game}" ${patches})
    record_run(${name}.release "stlegacy/stlegacy" detect "${game}")
    record_hashes(${name}.hashes "${game}" sum)
    recorded_hashes(want ${release})
    if(NOT sum STREQUAL want)
        message(FATAL_ERROR "${name}: the import's files aren't ${release}'s: compare "
                            "${OUTPUT}/${STEP}/${name}.hashes.txt with stlegacy hashes on that release")
    endif()
    message("${name}: ${release}'s files, byte for byte, but for DirectX/")
    set(record "${record}" PARENT_SCOPE)
endfunction()

file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
set(disc "$ENV{RELUVA_STLEGACY_DISC}")
if(STEP STREQUAL "read")
    record_run(patch-1.1 "files, [0-9]+ bytes" stlegacy patch "${patch11}")
    record_run(patch-1.2 "files, [0-9]+ bytes" stlegacy patch "${patch12}")
elseif(STEP STREQUAL "install")
    set(install "$ENV{RELUVA_STLEGACY}")
    if(install STREQUAL "")
        message("SKIPPED: set RELUVA_STLEGACY to English 1.0's install as well to run this step")
        return()
    endif()
    run_tool(installed detect "${install}")
    if(NOT installed MATCHES "Star Trek: Legacy \\(English 1\\.0\\)")
        message(FATAL_ERROR "RELUVA_STLEGACY isn't English 1.0's install:\n${installed}")
    endif()
    set(both "${OUTPUT}/${STEP}/both")
    set(only11 "${OUTPUT}/${STEP}/1.1")
    set(only12 "${OUTPUT}/${STEP}/1.2")
    import_patched(both "${install}" "${both}" english-1.2 "${patch11}" "${patch12}")
    file(REMOVE_RECURSE "${both}")
    import_patched(1.1 "${install}" "${only11}" english-1.1 "${patch11}")
    import_patched(1.2 "${install}" "${only12}" english-1.2 "${patch12}")

    set(checks -check "${patch11}" -check "${patch12}")
    if(NOT disc STREQUAL "")
        list(APPEND checks -check "${disc}")
    endif()
    set(table "${OUTPUT}/${STEP}/release-files.txt")
    execute_process(COMMAND "${TOOL}" stlegacy release-files "1.0=${install}" "1.1=${only11}" "1.2=${only12}"
                            ${checks}
        OUTPUT_FILE "${table}" ERROR_VARIABLE said RESULT_VARIABLE rc TIMEOUT 1800)
    file(REMOVE_RECURSE "${only11}" "${only12}")
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "reluva-tool stlegacy release-files failed (${rc}):\n${said}")
    endif()
    message("${said}")
    file(READ "${table}" made)
    file(READ "${CMAKE_CURRENT_LIST_DIR}/../../../src/engines/stlegacy/data/release-files.txt" built)
    string(REGEX REPLACE "#[^\n]*\n" "" built "${built}")
    if(NOT made STREQUAL built)
        message(FATAL_ERROR "The release table made from the releases isn't the one built in: compare ${table} "
                            "with src/engines/stlegacy/data/release-files.txt")
    endif()
    record_file(release-files "${table}")
elseif(STEP STREQUAL "dvd")
    if(disc STREQUAL "")
        message("SKIPPED: set RELUVA_STLEGACY_DISC to the folder holding the DVD's image as well to run this step")
        return()
    endif()
    import_patched(1.1 "${disc}" "${OUTPUT}/${STEP}/1.1" english-1.1 "${patch11}")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}/1.1")
    import_patched(1.2 "${disc}" "${OUTPUT}/${STEP}/1.2" english-1.2 "${patch12}")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}/1.2")
    import_patched(both "${disc}" "${OUTPUT}/${STEP}/both" english-1.2 "${patch11}" "${patch12}")
    file(REMOVE_RECURSE "${OUTPUT}/${STEP}/both")
endif()

gamedata_end("the official patches" "patches")
