# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_gui: the launcher (Dear ImGui): the games list, adding games,
# settings, and each engine's pages.
add_library(reluva_gui STATIC title_case.cpp addon_layers.cpp binding_capture.cpp launcher.cpp launcher_details.cpp launcher_input.cpp launcher_library.cpp launcher_maintenance.cpp launcher_mods.cpp launcher_settings.cpp game_metadata.cpp game_icon.cpp library_maintenance.cpp desktop_integration.cpp discord_presence.cpp json_field.cpp library_view.cpp system_info.cpp)
target_link_libraries(reluva_gui PUBLIC reluva_engines imgui PRIVATE reluva_warnings reluva_image)

# Compile factual per-game records into the launcher, so no runtime source
# checkout or separate metadata installation is required.
file(GLOB_RECURSE game_metadata CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/engines/*/metadata/*.ini")
set(metadata_header "${CMAKE_CURRENT_BINARY_DIR}/game_metadata.inc")
set(metadata_content "")
foreach(record IN LISTS game_metadata)
    get_filename_component(game_id "${record}" NAME_WE)
    get_filename_component(metadata_dir "${record}" DIRECTORY)
    get_filename_component(engine_dir "${metadata_dir}" DIRECTORY)
    get_filename_component(engine_id "${engine_dir}" NAME)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${record}")
    file(READ "${record}" contents)
    string(APPEND metadata_content "{\"${engine_id}/${game_id}\", R\"metadata(${contents})metadata\"},\n")
endforeach()
file(GENERATE OUTPUT "${metadata_header}" CONTENT "${metadata_content}")
target_include_directories(reluva_gui PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

target_compile_definitions(reluva_gui PRIVATE RELUVA_BUILD_VERSION="${PROJECT_VERSION}")
option(RELUVA_UPDATE_CHECKS "Enable HTTPS update checks when libcurl is available" ON)
if(RELUVA_UPDATE_CHECKS)
    find_package(CURL QUIET)
    if(CURL_FOUND)
        target_link_libraries(reluva_gui PRIVATE CURL::libcurl)
        target_compile_definitions(reluva_gui PRIVATE RELUVA_HAVE_CURL)
        message(STATUS "Reluva update checks: on (libcurl ${CURL_VERSION_STRING})")
    else()
        message(STATUS "Reluva update checks: off, libcurl wasn't found (see docs/DEVELOPMENT.md)")
    endif()
else()
    target_compile_definitions(reluva_gui PRIVATE RELUVA_UPDATE_CHECKS_OFF)
    message(STATUS "Reluva update checks: off, RELUVA_UPDATE_CHECKS is OFF")
endif()
if(WIN32)
    target_link_libraries(reluva_gui PRIVATE ole32 shell32 uuid)
endif()
set(RELUVA_DISCORD_APP_ID "" CACHE STRING "Registered Discord application ID; empty disables presence")
if(RELUVA_DISCORD_APP_ID MATCHES "^[0-9]+$")
    target_compile_definitions(reluva_gui PRIVATE RELUVA_DISCORD_APP_ID="${RELUVA_DISCORD_APP_ID}")
    message(STATUS "Reluva Discord presence: on (application ${RELUVA_DISCORD_APP_ID})")
elseif(RELUVA_DISCORD_APP_ID STREQUAL "")
    message(STATUS "Reluva Discord presence: off, RELUVA_DISCORD_APP_ID is empty (see docs/DEVELOPMENT.md)")
else()
    message(WARNING "RELUVA_DISCORD_APP_ID must be Discord's numeric application id; "
                    "\"${RELUVA_DISCORD_APP_ID}\" isn't, so Discord presence is off")
endif()
