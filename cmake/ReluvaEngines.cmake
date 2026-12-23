# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Which engines are built, and how an engine declares itself.
#
# engines.cfg (at the top of the repository) lists the engines, one per
# line: <engine>=enabled or <engine>=disabled. engines.local.cfg, if there
# is one (git ignores it), overrides any of its lines for one machine;
# -DRELUVA_ENGINES_FILE=<file> reads another file instead of engines.cfg.
# An engine is a folder src/engines/<engine>/ with a CMakeLists.txt that
# calls reluva_add_engine() (and reluva_add_engine_viewers() for its data
# viewer, reluva_add_engine_test() for its tests).
# The testbed is always built: reluva-viewer (`reluva-viewer testbed`) uses it.

set(RELUVA_ENGINES_FILE "${PROJECT_SOURCE_DIR}/engines.cfg" CACHE FILEPATH
    "The list of engines to build (<engine>=enabled or disabled, one per line)")
set(RELUVA_ENGINES_LOCAL_FILE "${PROJECT_SOURCE_DIR}/engines.local.cfg")

# reluva_add_engine(<engine> ACCESSOR <function> SOURCES <files>...)
#   A library of the engine's code, reluva_engine_<engine>, using common/.
#   <function> returns its MetaEngine (`const MetaEngine& <function>()`).
function(reluva_add_engine name)
    cmake_parse_arguments(E "" "ACCESSOR" "SOURCES" ${ARGN})
    if(NOT E_ACCESSOR OR NOT E_SOURCES)
        message(FATAL_ERROR "reluva_add_engine(${name}) needs ACCESSOR and SOURCES")
    endif()
    set(target reluva_engine_${name})
    add_library(${target} STATIC ${E_SOURCES})
    target_link_libraries(${target} PUBLIC reluva_shared PRIVATE reluva_warnings)
    set_property(GLOBAL APPEND PROPERTY RELUVA_ENGINE_TARGETS ${target})
    set_property(GLOBAL APPEND PROPERTY RELUVA_ENGINE_ACCESSORS ${E_ACCESSOR})
endfunction()

# reluva_add_engine_viewers(<engine> ACCESSOR <function> SOURCES <files>...)
#   The engine's data viewer, in a library of its own,
#   reluva_engine_<engine>_viewers, using the engine's. <function> returns
#   its MetaViewer (`const MetaViewer& <function>()`, src/engines/viewer.h).
#   reluva-viewer, reluva-tool and reluva-tests link it; reluva, the program
#   players get, doesn't.
function(reluva_add_engine_viewers name)
    cmake_parse_arguments(V "" "ACCESSOR" "SOURCES" ${ARGN})
    if(NOT V_ACCESSOR OR NOT V_SOURCES)
        message(FATAL_ERROR "reluva_add_engine_viewers(${name}) needs ACCESSOR and SOURCES")
    endif()
    set(target reluva_engine_${name}_viewers)
    add_library(${target} STATIC ${V_SOURCES})
    target_link_libraries(${target} PUBLIC reluva_engine_${name} PRIVATE reluva_warnings)
    set_property(GLOBAL APPEND PROPERTY RELUVA_VIEWER_TARGETS ${target})
    set_property(GLOBAL APPEND PROPERTY RELUVA_VIEWER_ACCESSORS ${V_ACCESSOR})
endfunction()

# reluva_add_tests(<area> SOURCES <files>... TOPICS <topic>... [LABELS <labels>...])
#   Test files for reluva-tests, the one test program: <area> is "common" or
#   an engine's name. Each topic is a suite the files register
#   (tests/support/test.h), named <area>.<topic> ("idtech3.unit.collision",
#   "idtech3.engine"); ctest runs each as a test of that name, labelled
#   <area> and the topic's first word ("unit", "engine"). Engines call
#   it as reluva_add_engine_tests; reluva_finish_tests makes the program.
function(reluva_add_tests area)
    if(NOT RELUVA_BUILD_TESTS)
        return()
    endif()
    cmake_parse_arguments(T "" "" "SOURCES;TOPICS;LABELS" ${ARGN})
    set_property(GLOBAL APPEND PROPERTY RELUVA_TEST_SOURCES ${T_SOURCES})
    foreach(topic IN LISTS T_TOPICS)
        string(REGEX REPLACE "\\..*$" "" kind "${topic}")
        set_property(GLOBAL APPEND PROPERTY RELUVA_TEST_TOPICS "${area}.${topic}")
        set_property(GLOBAL PROPERTY RELUVA_TEST_LABELS_${area}.${topic} "${area};${kind};${T_LABELS}")
    endforeach()
endfunction()
macro(reluva_add_engine_tests)
    reluva_add_tests(${ARGN})
endmacro()

# reluva-tests from every test file added, and a ctest test for each topic,
# plus one checking that every suite the program has is among them.
function(reluva_finish_tests)
    if(NOT RELUVA_BUILD_TESTS)
        return()
    endif()
    get_property(sources GLOBAL PROPERTY RELUVA_TEST_SOURCES)
    get_property(topics GLOBAL PROPERTY RELUVA_TEST_TOPICS)
    add_executable(reluva-tests
        ${PROJECT_SOURCE_DIR}/tests/support/main.cpp
        ${PROJECT_SOURCE_DIR}/tests/support/record.cpp
        ${sources})
    # The engines' viewers, which some engine tests open; and the SDL
    # backend, for the tests of its game controllers (SDL's virtual
    # joysticks) and GPU compute (the Glide stand-in's GPU renderer, skipped
    # without a GPU): tests/common/.
    target_link_libraries(reluva-tests PRIVATE reluva_viewers reluva_backend_sockets reluva_backend_sdl3
                                               reluva_warnings)
    # Test files include their data and helpers from the repository's top
    # ("tests/engines/idtech3/fixtures.h") and find committed records through
    # RELUVA_SOURCE_DIR.
    target_include_directories(reluva-tests PRIVATE ${PROJECT_SOURCE_DIR})
    target_compile_definitions(reluva-tests PRIVATE RELUVA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    # reluva-tests.txt in the build: every ctest test, a line each, for
    # reluva-viewer's Tests window (src/devtools/test_runs.h), tab-separated:
    #     <name> <labels, comma-separated> <engine> <game id> <variable>
    # the last three for the game-files steps only.
    set(list "")
    foreach(topic IN LISTS topics)
        get_property(labels GLOBAL PROPERTY RELUVA_TEST_LABELS_${topic})
        add_test(NAME ${topic} COMMAND reluva-tests ${topic})
        set_tests_properties(${topic} PROPERTIES LABELS "${labels}")
        list(JOIN labels "," joined)
        string(APPEND list "${topic}\t${joined}\n")
    endforeach()
    add_test(NAME tests.coverage COMMAND reluva-tests --covered-by ${topics})
    string(APPEND list "tests.coverage\t\n")
    get_property(gamedata GLOBAL PROPERTY RELUVA_GAMEDATA_TESTS)
    foreach(line IN LISTS gamedata)
        string(APPEND list "${line}\n")
    endforeach()
    file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/reluva-tests.txt" CONTENT "${list}" @ONLY)
endfunction()

# reluva_add_engine_tools(<engine> [WITH_SDL] SOURCES <file>...)
#   An engine's reluva-tool commands (src/engines/<engine>/tools/), built into
#   reluva-tool only when the engine is. Each file registers its commands
#   (src/devtools/tool.h). WITH_SDL: they open a window of their own, through
#   the SDL backend (src/backends/sdl3/), which reluva-tool is then built
#   with. reluva_finish_tool makes the program.
function(reluva_add_engine_tools name)
    cmake_parse_arguments(ARG "WITH_SDL" "" "SOURCES" ${ARGN})
    foreach(source IN LISTS ARG_SOURCES)
        get_filename_component(source "${source}" ABSOLUTE)
        set_property(GLOBAL APPEND PROPERTY RELUVA_TOOL_SOURCES "${source}")
    endforeach()
    if(ARG_WITH_SDL)
        set_property(GLOBAL PROPERTY RELUVA_TOOL_WITH_SDL ON)
    endif()
endfunction()

function(reluva_finish_tool)
    get_property(sources GLOBAL PROPERTY RELUVA_TOOL_SOURCES)
    get_property(with_sdl GLOBAL PROPERTY RELUVA_TOOL_WITH_SDL)
    add_executable(reluva-tool ${ARGN} ${sources})
    # The viewers too: a command may open one (and it's a developer's program).
    target_link_libraries(reluva-tool PRIVATE reluva_viewers reluva_backend_sockets reluva_warnings)
    if(with_sdl)
        target_link_libraries(reluva-tool PRIVATE reluva_backend_sdl3)
    endif()
endfunction()

# reluva_add_gamedata_test(<engine> GAME <game id> ENV <variable> SCRIPT <file>
#                          [NAME <name>] STEPS <step>...)
#   The engine test that needs a game's own files: each step a ctest test,
#   <name>.gamedata.<step> (<name> the engine's, unless a second game of it
#   needs its own: awe.attwn), labelled gamedata. ctest runs <file> as a CMake
#   script with:
#     TOOL     reluva-tool, which runs the game's code and reads its files;
#     HELPERS  cmake/ReluvaGamedata.cmake, the helpers every such script
#              shares (running the tool, keeping and comparing records);
#     STEP     the step;
#     ENGINE, GAME  the engine and <game id>, as the launcher stores the
#              game (its detection's id), to find the game's folder in
#              the launcher's list;
#     RECORDS  the folder of committed records,
#              tests/engines/<engine>/data/gamedata/;
#     OUTPUT   a folder in the build for each step's full output,
#              gamedata/<name>/.
#   The game's folder comes from the environment variable <variable> when
#   the tests run, or else from the launcher's entry for the game
#   (reluva.ini); without either the steps print "SKIPPED:" and count as
#   skipped, so anyone can run ctest. See docs/DEVELOPMENT.md (Engine tests).
function(reluva_add_gamedata_test name)
    if(NOT RELUVA_BUILD_TESTS)
        return()
    endif()
    cmake_parse_arguments(G "" "GAME;ENV;SCRIPT;NAME" "STEPS" ${ARGN})
    if(NOT G_NAME)
        set(G_NAME ${name})
    endif()
    foreach(step IN LISTS G_STEPS)
        set(test ${G_NAME}.gamedata.${step})
        add_test(NAME ${test}
            COMMAND ${CMAKE_COMMAND}
                -DTOOL=$<TARGET_FILE:reluva-tool>
                -DHELPERS=${PROJECT_SOURCE_DIR}/cmake/ReluvaGamedata.cmake
                -DSTEP=${step}
                -DENGINE=${name}
                -DGAME=${G_GAME}
                -DGAME_ENV=${G_ENV}
                -DRECORDS=${PROJECT_SOURCE_DIR}/tests/engines/${name}/data/gamedata
                -DOUTPUT=${PROJECT_BINARY_DIR}/gamedata/${G_NAME}
                -P ${G_SCRIPT})
        set_tests_properties(${test} PROPERTIES
            LABELS "gamedata;${name}"
            SKIP_REGULAR_EXPRESSION "SKIPPED:"
            TIMEOUT 3600)
        set_property(GLOBAL APPEND PROPERTY RELUVA_GAMEDATA_TESTS
            "${test}\tgamedata,${name}\t${name}\t${G_GAME}\t${G_ENV}")
    endforeach()
endfunction()

# Reads <file>'s lines into RELUVA_ENGINE_STATE_<engine> (enabled or
# disabled), stopping on anything else.
function(reluva_read_engine_file file)
    file(STRINGS "${file}" lines)
    set(seen "")
    foreach(line IN LISTS lines)
        string(REGEX REPLACE "#.*$" "" line "${line}")
        string(STRIP "${line}" line)
        if(line STREQUAL "")
            continue()
        endif()
        if(NOT line MATCHES "^([A-Za-z0-9_]+)[ \t]*=[ \t]*([A-Za-z]+)$")
            message(FATAL_ERROR "${file}: \"${line}\": expected <engine>=enabled or <engine>=disabled")
        endif()
        set(engine "${CMAKE_MATCH_1}")
        string(TOLOWER "${CMAKE_MATCH_2}" state)
        if(NOT state STREQUAL "enabled" AND NOT state STREQUAL "disabled")
            message(FATAL_ERROR "${file}: \"${line}\": the state is enabled or disabled")
        endif()
        if(NOT IS_DIRECTORY "${PROJECT_SOURCE_DIR}/src/engines/${engine}"
           OR NOT EXISTS "${PROJECT_SOURCE_DIR}/src/engines/${engine}/CMakeLists.txt")
            message(FATAL_ERROR "${file}: there's no engine \"${engine}\" (no src/engines/${engine}/CMakeLists.txt)")
        endif()
        set(RELUVA_ENGINE_STATE_${engine} "${state}" PARENT_SCOPE)
        list(APPEND seen ${engine})
    endforeach()
    set(RELUVA_ENGINES_LISTED ${seen} PARENT_SCOPE)
endfunction()

# Adds the engines the files enable (and the testbed), then makes
# reluva_engines: the registry, over every engine built.
function(reluva_configure_engines)
    # The switches this replaces, if a build folder still has them.
    foreach(old RELUVA_ENGINE_IDTECH3 RELUVA_ENGINE_NEWWORLDS)
        if(DEFINED CACHE{${old}})
            unset(${old} CACHE)
            message(STATUS "Ignoring ${old}: engines are chosen in engines.cfg now")
        endif()
    endforeach()

    set_property(DIRECTORY "${PROJECT_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${RELUVA_ENGINES_FILE}")
    if(NOT EXISTS "${RELUVA_ENGINES_FILE}")
        message(FATAL_ERROR "No engine list: ${RELUVA_ENGINES_FILE}")
    endif()
    reluva_read_engine_file("${RELUVA_ENGINES_FILE}")
    set(listed ${RELUVA_ENGINES_LISTED})
    if(EXISTS "${RELUVA_ENGINES_LOCAL_FILE}")
        set_property(DIRECTORY "${PROJECT_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${RELUVA_ENGINES_LOCAL_FILE}")
        reluva_read_engine_file("${RELUVA_ENGINES_LOCAL_FILE}")
        list(APPEND listed ${RELUVA_ENGINES_LISTED})
    endif()

    # The testbed first, then every engine folder, listed or not.
    add_subdirectory("${PROJECT_SOURCE_DIR}/src/engines/testbed" "${PROJECT_BINARY_DIR}/engines/testbed")
    file(GLOB entries LIST_DIRECTORIES true RELATIVE "${PROJECT_SOURCE_DIR}/src/engines"
        "${PROJECT_SOURCE_DIR}/src/engines/*")
    list(SORT entries)
    set(summary "")
    foreach(engine IN LISTS entries)
        if(NOT EXISTS "${PROJECT_SOURCE_DIR}/src/engines/${engine}/CMakeLists.txt")
            continue()
        endif()
        if(engine STREQUAL "testbed")
            if(DEFINED RELUVA_ENGINE_STATE_testbed AND RELUVA_ENGINE_STATE_testbed STREQUAL "disabled")
                message(WARNING "The testbed is always built (reluva-viewer uses it)")
            endif()
            continue()
        endif()
        if(NOT engine IN_LIST listed)
            message(WARNING "The engine \"${engine}\" isn't in ${RELUVA_ENGINES_FILE}, so it isn't built. "
                            "Add a line \"${engine}=enabled\" (or \"${engine}=disabled\").")
            list(APPEND summary "${engine} (not listed)")
            continue()
        endif()
        if(RELUVA_ENGINE_STATE_${engine} STREQUAL "enabled")
            add_subdirectory("${PROJECT_SOURCE_DIR}/src/engines/${engine}" "${PROJECT_BINARY_DIR}/engines/${engine}")
            list(APPEND summary "${engine}")
        else()
            list(APPEND summary "${engine} (disabled)")
        endif()
    endforeach()
    list(JOIN summary ", " text)
    message(STATUS "Reluva engines: testbed, ${text}")

    # The registry's list of accessors, rewritten only when it changes.
    get_property(accessors GLOBAL PROPERTY RELUVA_ENGINE_ACCESSORS)
    set(content "// Generated by cmake/ReluvaEngines.cmake from engines.cfg. Do not edit.\n")
    foreach(a IN LISTS accessors)
        string(APPEND content "RELUVA_ENGINE(${a})\n")
    endforeach()
    set(generated "${PROJECT_BINARY_DIR}/generated/engines/engine_list.inc")
    file(CONFIGURE OUTPUT "${generated}" CONTENT "${content}" @ONLY)

    get_property(targets GLOBAL PROPERTY RELUVA_ENGINE_TARGETS)
    # Every game's achievements, built in (src/engines/achievement_sets.h).
    file(GLOB sets CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/engines/*/achievements/*.ini")
    set(content "// Generated by cmake/ReluvaEngines.cmake from src/engines/*/achievements/. Do not edit.\n")
    foreach(path IN LISTS sets)
        string(REGEX MATCH "([^/]+)/achievements/([^/]+)\\.ini$" unused "${path}")
        set(game "${CMAKE_MATCH_1}/${CMAKE_MATCH_2}")
        set_property(DIRECTORY "${PROJECT_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
        file(READ "${path}" text)
        string(APPEND content "{\"${game}\", R\"set(${text})set\"},\n")
    endforeach()
    file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/generated/engines/achievement_sets.inc" CONTENT "${content}" @ONLY)

    add_library(reluva_engines STATIC "${PROJECT_SOURCE_DIR}/src/engines/registry.cpp"
        "${PROJECT_SOURCE_DIR}/src/engines/achievement_run.cpp"
        "${PROJECT_SOURCE_DIR}/src/engines/achievement_sets.cpp"
        "${PROJECT_SOURCE_DIR}/src/engines/fair_saves.cpp")
    target_include_directories(reluva_engines PRIVATE "${PROJECT_BINARY_DIR}/generated")
    target_link_libraries(reluva_engines PUBLIC reluva_shared ${targets} PRIVATE reluva_warnings)

    # reluva_viewers: the engines' viewers (reluva_add_engine_viewers), with
    # a registry of their own, so that reluva can be linked without them.
    get_property(accessors GLOBAL PROPERTY RELUVA_VIEWER_ACCESSORS)
    set(content "// Generated by cmake/ReluvaEngines.cmake from engines.cfg. Do not edit.\n")
    foreach(a IN LISTS accessors)
        string(APPEND content "RELUVA_VIEWER(${a})\n")
    endforeach()
    file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/generated/engines/viewer_list.inc" CONTENT "${content}" @ONLY)

    get_property(targets GLOBAL PROPERTY RELUVA_VIEWER_TARGETS)
    add_library(reluva_viewers STATIC "${PROJECT_SOURCE_DIR}/src/engines/viewer_registry.cpp")
    target_include_directories(reluva_viewers PRIVATE "${PROJECT_BINARY_DIR}/generated")
    target_link_libraries(reluva_viewers PUBLIC reluva_engines ${targets} PRIVATE reluva_warnings)
endfunction()
