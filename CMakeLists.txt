# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

cmake_minimum_required(VERSION 3.24)
project(reluva VERSION 0.1.0 LANGUAGES C CXX)

# Optimized unless asked otherwise: the x86 interpreter and the software
# rasterizer are many times slower in a debug build.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Visual Studio: the interpreter's stand-ins and handlers are thousands of
# lambdas and template instances, more sections than an object file holds
# by default in a debug build (error C1128); and the sources are UTF-8,
# whatever the system's code page.
if(MSVC)
    add_compile_options(/bigobj /utf-8)
    # Visual Studio's "x64-Release" configuration is CMake's RelWithDebInfo,
    # whose defaults are made for debugging: /Ob1 inlines only what's
    # marked inline, and /INCREMENTAL links every call through a jump stub.
    # The interpreter calls a handler for every instruction it runs, so a
    # profile of LEGO Alpha Team found these costing much of the game's
    # thread. Inline fully and link plainly, keeping the debug information.
    foreach(lang C CXX)
        string(REPLACE "/Ob1" "/Ob2" CMAKE_${lang}_FLAGS_RELWITHDEBINFO "${CMAKE_${lang}_FLAGS_RELWITHDEBINFO}")
    endforeach()
    foreach(kind EXE SHARED MODULE)
        string(REGEX REPLACE "/INCREMENTAL(:[A-Z]+)?" "/INCREMENTAL:NO" CMAKE_${kind}_LINKER_FLAGS_RELWITHDEBINFO
               "${CMAKE_${kind}_LINKER_FLAGS_RELWITHDEBINFO}")
        string(APPEND CMAKE_${kind}_LINKER_FLAGS_RELWITHDEBINFO " /OPT:REF /OPT:ICF")
    endforeach()
endif()

# Floating point as written, with no multiply and add fused into one step:
# Clang does that by default on ARM (and GCC wherever FMA is available),
# which rounds differently. The game code expects the original's x86
# results (collision, movement, what a networked game agrees on), the same
# on every machine. Visual Studio doesn't fuse unless asked.
if(NOT MSVC)
    add_compile_options(-ffp-contract=off)
endif()

option(RELUVA_USE_SYSTEM_SDL "Use an installed SDL3 instead of building it" OFF)
option(RELUVA_BUILD_TESTS "Build unit tests" ON)
# The games' debug keys and the launcher's "Developer:" settings, for
# working on the engines: release builds for players turn them off
# (src/common/developer.h).
option(RELUVA_DEVELOPER_KEYS "Build in the games' debug keys and developer settings" ON)
if(RELUVA_BUILD_TESTS)
    enable_testing()
endif()
# Which engines are built: engines.cfg (see cmake/ReluvaEngines.cmake).
include(cmake/ReluvaEngines.cmake)

include(FetchContent)

# clang-format leaves the build folder alone: the code downloaded into it
# (SDL3, Dear ImGui in _deps/) isn't ours, and an IDE often makes its build
# folder inside the checkout (out/, cmake-build-*/). A .clang-format there
# turns formatting off, but SDL brings a .clang-format of its own, which
# is nearer to its files; so a .clang-format-ignore too, which clang-format
# checks first. Its patterns match one folder level each (clang-format 18),
# hence one per depth. Not in an in-source build, where this would switch
# it off for Reluva's own code.
set(ignore_all "# Written by Reluva's CMakeLists.txt: no formatting in the build folder.\n")
set(level "*")
foreach(depth RANGE 1 16)
    string(APPEND ignore_all "${level}\n")
    string(APPEND level "/*")
endforeach()
foreach(dir IN ITEMS "${CMAKE_BINARY_DIR}" "${FETCHCONTENT_BASE_DIR}")
    if(dir AND NOT dir STREQUAL CMAKE_SOURCE_DIR)
        file(WRITE "${dir}/.clang-format"
             "# Written by Reluva's CMakeLists.txt: no formatting in the build folder.\n"
             "DisableFormat: true\nSortIncludes: Never\n")
        file(WRITE "${dir}/.clang-format-ignore" "${ignore_all}")
    endif()
endforeach()

# --- SDL3 -------------------------------------------------------------------
if(RELUVA_USE_SYSTEM_SDL)
    find_package(SDL3 REQUIRED CONFIG)
else()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.14
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(SDL3)
endif()

# --- Dear ImGui (no CMake support upstream, so build it here) -----------------
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.9b
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
    ${PROJECT_SOURCE_DIR}/src/gui/ui_items.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
# Its hooks for a test engine (src/gui/ui_items.cpp), which the launcher's
# tests use to find its controls; PUBLIC, as the define changes ImGui's
# structures for everything that includes it.
target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_TEST_ENGINE)
target_include_directories(imgui PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(imgui PUBLIC SDL3::SDL3)

# --- libarchive and xz's liblzma: 7-Zip and RAR mod packages (P6.9e) ---------
# Only what reading those two needs: liblzma for 7-Zip's LZMA and LZMA2;
# libarchive reads RAR itself. Its other libraries (zlib, bzip2, crypto,
# XML...) stay off, so nothing is looked for on the system and every
# platform builds the same.
set(XZ_NLS OFF CACHE BOOL "" FORCE)
set(XZ_DOC OFF CACHE BOOL "" FORCE)
set(XZ_THREADS no CACHE STRING "" FORCE)
set(XZ_SANDBOX no CACHE STRING "" FORCE)
foreach(tool XZ XZDEC LZMADEC LZMAINFO SCRIPTS SYMLINKS SYMLINKS_LZMA)
    set(XZ_TOOL_${tool} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(xz
    GIT_REPOSITORY https://github.com/tukaani-project/xz.git
    GIT_TAG v5.8.5
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL)
# Its tests would join Reluva's in ctest.
set(BUILD_TESTING OFF)
FetchContent_MakeAvailable(xz)
unset(BUILD_TESTING)
# Its API headers, which it keeps to itself, for NSIS installers' LZMA.
target_include_directories(liblzma SYSTEM INTERFACE $<BUILD_INTERFACE:${xz_SOURCE_DIR}/src/liblzma/api>)
# libarchive looks for liblzma with CMake's FindLibLZMA, which wants a built
# library and checks it by linking: it's given the target, and the answers.
set(LIBLZMA_INCLUDE_DIR "${xz_SOURCE_DIR}/src/liblzma/api" CACHE PATH "" FORCE)
set(LIBLZMA_LIBRARY liblzma CACHE STRING "" FORCE)
foreach(check AUTO_DECODER EASY_ENCODER LZMA_PRESET)
    set(LIBLZMA_HAS_${check} TRUE CACHE BOOL "" FORCE)
endforeach()
foreach(option MBEDTLS NETTLE OPENSSL LIBB2 LZ4 LZO ZSTD ZLIB BZip2 LIBXML2 EXPAT WIN32_XMLLITE PCREPOSIX
               PCRE2POSIX LIBGCC CNG TAR CPIO CAT UNZIP XATTR ACL ICONV TEST INSTALL WERROR)
    set(ENABLE_${option} OFF CACHE BOOL "" FORCE)
endforeach()
set(ENABLE_LZMA ON CACHE BOOL "" FORCE)
# Its regular expressions are for its tar and cpio programs only; looking
# for a library of them fails on Windows, which has none.
set(POSIX_REGEX_LIB NONE CACHE STRING "" FORCE)
FetchContent_Declare(libarchive
    GIT_REPOSITORY https://github.com/libarchive/libarchive.git
    GIT_TAG v3.8.5
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(libarchive)
# Its static library is built with LIBARCHIVE_STATIC; whatever includes
# archive.h needs it too, or Windows looks for it in a DLL.
target_compile_definitions(archive_static INTERFACE LIBARCHIVE_STATIC)
target_include_directories(archive_static SYSTEM INTERFACE ${libarchive_SOURCE_DIR}/libarchive)

# --- Warnings -----------------------------------------------------------------
add_library(reluva_warnings INTERFACE)
if(MSVC)
    target_compile_options(reluva_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(reluva_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

# --- shared code: a library per folder (each folder's CMakeLists.txt) ------
# common/ is the core the others build on; none of them may use SDL.
add_subdirectory(third_party/musl)
add_subdirectory(src/common)
add_subdirectory(src/audio)
add_subdirectory(src/graphics)
add_subdirectory(src/image)
add_subdirectory(src/video)
add_subdirectory(src/emulation)

# Everything an engine may use. Engines link this and nothing else from
# src/: not the backends, the launcher or the tools.
add_library(reluva_shared INTERFACE)
target_link_libraries(reluva_shared INTERFACE reluva_common reluva_audio reluva_graphics reluva_image reluva_video
                                              reluva_emulation)
target_compile_definitions(reluva_shared INTERFACE RELUVA_DEVELOPER_KEYS=$<BOOL:${RELUVA_DEVELOPER_KEYS}>)

# --- engines: talk only to the shared code (reluva_shared) ---------------------
# Each engine's own CMakeLists.txt (src/engines/<engine>/) declares it; the
# ones engines.cfg enables are built, with the registry over them
# (reluva_engines).
reluva_configure_engines()

# --- backends, launcher, programs ---------------------------------------------
# Every program at the top of the build folder (build/reluva,
# build/reluva-tool; build/Release/... with Visual Studio), wherever its
# CMakeLists.txt is: the docs, CI and people's habits run them from there.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_subdirectory(src/backends)
add_subdirectory(src/gui)
# reluva: the program (src/base/)
add_subdirectory(src/base)
# reluva-viewer, reluva-render-check and reluva-tool (src/devtools/)
add_subdirectory(src/devtools)

# --- tests ----------------------------------------------------------------------
# reluva-tests: the shared code's tests (tests/common/) and each enabled
# engine's (reluva_add_engine_tests in its CMakeLists.txt). See
# docs/DEVELOPMENT.md (Tests).
reluva_add_tests(common
    SOURCES ${PROJECT_SOURCE_DIR}/tests/common/unit.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_stack.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_profile.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_identity.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_transfer.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_mount.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_manager.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_search.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_fingerprint.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_package.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_archive.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/nsis.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/inno.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/ea_car_installer.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_layout.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_provenance.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_signature.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_dedup.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_generated.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_patch.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_script.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_folders.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_code.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_official.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_addon.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_capture.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/translation.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/subtitles.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/vcdiff.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_native.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/content_acceptance.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/mod_catalog.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/mod_directory_archive.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/jit.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/damaged.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/windows.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/windows_more.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/exceptions.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/msvcr7.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/windows_xp.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/winsock.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/direct3d.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/direct3d8.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/directdraw.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/retained_mode.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/directsound.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/x_file.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/directx6.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/opengl.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/glu.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/media_libraries.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/indeo.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/mdec.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/fourxm.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/x86_more.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/mmx.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/x86_16.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/ne_loader.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/win16.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/win16_gdi.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/win16_windows.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/win16_multimedia.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/area.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/drives.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/mixer.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/general_midi.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/acm.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/mci.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/directmusic_objects.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/directshow.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/a3d.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/avi_file.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/video_compression.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/frame_decoder.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/wing.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/dciman.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/midi_out.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/ea_audio.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/prologic.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/glide.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/glide_more.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/glide_boards.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/glide_gpu.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/glide_process.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/sockets.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/net_bound.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/sdl_controller.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/input_actions.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/tracker.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/windows_resources.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/windows_formats.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/old_documents.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/directmusic.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/midi.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/portmap.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/crypto.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/meeting.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/truetype.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/letters.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/maths.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/random.cpp
        ${PROJECT_SOURCE_DIR}/tests/common/quicktime.cpp
    TOPICS unit.content_manager unit.content_search unit.content_fingerprint unit.content_package unit.content_archive unit.nsis unit.inno unit.ea_car_installer unit.content_layout unit.content_provenance unit.content_signature unit.content_dedup unit.content_generated unit.content_patch unit.content_script unit.content_folders unit.content_code unit.content_official unit.content_addon unit.content_capture unit.translation unit.subtitles unit.vcdiff unit.content_native unit.content_acceptance unit.content_transfer unit.content_identity unit.content_mount unit.mod_directory_archive unit.content_profile unit.mod_catalog unit.content_stack unit.hashes unit.files unit.archives unit.text unit.audio unit.image unit.video unit.net unit.x86
        unit.jit unit.damaged unit.windows unit.windows_more unit.windows_xp unit.msvcr7 unit.exceptions unit.winsock unit.direct3d unit.direct3d8 unit.media_libraries unit.directx6 unit.opengl unit.glu unit.directdraw unit.retained_mode unit.directsound unit.x_file unit.indeo unit.mdec unit.fourxm unit.x86_more unit.x86_16 unit.ne_loader unit.win16 unit.win16_gdi unit.win16_windows unit.win16_multimedia unit.area unit.mmx unit.drives unit.mixer unit.midi unit.general_midi unit.midi_out unit.directmusic_objects unit.directshow unit.a3d unit.wing unit.avi_file unit.video_compression unit.frame_decoder unit.dciman unit.mci unit.acm unit.ea_audio unit.prologic
        unit.glide unit.glide_more unit.glide_boards unit.glide_gpu unit.glide_process unit.sockets unit.net_bound unit.sdl_controller unit.input_actions
        unit.tracker unit.windows_resources unit.windows_formats unit.old_documents unit.directmusic unit.portmap unit.truetype unit.crypto unit.meeting unit.maths
        unit.random unit.quicktime unit.letters)
# reluva-viewer's Tests window's planning (src/devtools/test_runs.h).
reluva_add_tests(devtools
    SOURCES ${PROJECT_SOURCE_DIR}/tests/devtools/test_runs.cpp
    TOPICS unit.test_runs)
# What every engine's run shares (src/engines/), with each engine's options
# and the content each says it takes.
reluva_add_tests(engines
    SOURCES ${PROJECT_SOURCE_DIR}/tests/engines/network.cpp ${PROJECT_SOURCE_DIR}/tests/engines/content.cpp
    TOPICS unit.network unit.content)
# The launcher (src/gui/), drawn without a display.
reluva_add_tests(gui
    SOURCES ${PROJECT_SOURCE_DIR}/tests/gui/launcher.cpp ${PROJECT_SOURCE_DIR}/tests/gui/mods.cpp
            ${PROJECT_SOURCE_DIR}/tests/gui/packages.cpp ${PROJECT_SOURCE_DIR}/tests/gui/sharing.cpp
            ${PROJECT_SOURCE_DIR}/tests/gui/start.cpp ${PROJECT_SOURCE_DIR}/tests/gui/gamedata.cpp
            ${PROJECT_SOURCE_DIR}/tests/gui/binding_capture.cpp ${PROJECT_SOURCE_DIR}/tests/gui/labels.cpp
            ${PROJECT_SOURCE_DIR}/tests/gui/library_maintenance.cpp ${PROJECT_SOURCE_DIR}/tests/gui/library_move.cpp
            ${PROJECT_SOURCE_DIR}/tests/gui/library_scan.cpp ${PROJECT_SOURCE_DIR}/tests/gui/library_view.cpp
            ${PROJECT_SOURCE_DIR}/tests/gui/addon_layers.cpp
    TOPICS unit.launcher unit.mods unit.packages unit.sharing unit.start gamedata.launcher unit.binding_capture
           unit.labels unit.library_maintenance unit.library_move unit.library_scan unit.library_view
           unit.addon_layers)
reluva_finish_tests()
if(RELUVA_BUILD_TESTS)
    # liblzma's encoders make the LZMA in the Inno Setup installers tests/common/inno.cpp builds.
    target_link_libraries(reluva-tests PRIVATE reluva_test_runs liblzma reluva_gui)
endif()
