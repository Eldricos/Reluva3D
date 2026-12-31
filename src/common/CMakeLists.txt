# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_common: the platform-independent core every other library builds
# on (files, streams, archives, settings, logging, hashes, the System
# interface the backends implement). No SDL here. Includes are from src/
# ("common/fs.h"), for everything that links it. Windows' Japanese code
# page is built in (code_page.h).
set(unicode ${PROJECT_SOURCE_DIR}/third_party/unicode)
set(embedded_code_page ${CMAKE_CURRENT_BINARY_DIR}/embedded_code_page.cpp)
add_custom_command(OUTPUT ${embedded_code_page}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${embedded_code_page} -DINPUT=${unicode}/CP932.TXT
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedCodePage.cmake
    DEPENDS ${unicode}/CP932.TXT ${PROJECT_SOURCE_DIR}/cmake/EmbedCodePage.cmake
    VERBATIM)
add_library(reluva_common STATIC
    ${embedded_code_page}
    input_actions.cpp
    native_binding_sync.cpp
    native_key_translation.cpp
    archive.cpp
    code_page.cpp
    config.cpp
    cue.cpp
    iso9660.cpp
    game_disc.cpp
    dcl.cpp
    detection.cpp
    verify.cpp
    fs.cpp
    inflate.cpp
    installshield.cpp
    installshield_z.cpp
    log.cpp
    md4.cpp
    crypto.cpp
    meeting.cpp
    md5.cpp
    ms_compress.cpp
    ne.cpp
    net.cpp
    pe.cpp
    portmap.cpp
    riff.cpp
    settings.cpp
    setup_factory.cpp
    stb_image.cpp
    stream.cpp
    text.cpp
    winhelp.cpp
    winwrite.cpp
    wise.cpp
    x_file.cpp
    zip.cpp)
target_include_directories(reluva_common PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(reluva_common PRIVATE reluva_warnings)
# musl's maths functions, which maths.h is over: PUBLIC, so that everything
# linking reluva_common can include it.
target_link_libraries(reluva_common PUBLIC reluva_musl_maths)
# stb_image (third_party/, see its README) as a system include, so our
# warnings don't apply to it: stb_image.cpp builds it, zip.cpp uses its
# inflate.
target_include_directories(reluva_common SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/stb)
