# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_common: the platform-independent core every other library builds
# on (files, streams, archives, settings, logging, hashes, the System
# interface the backends implement). No SDL here. Includes are from src/
# ("common/fs.h"), for everything that links it.
add_library(reluva_common STATIC
    input_actions.cpp
    native_binding_sync.cpp
    native_key_translation.cpp
    archive.cpp
    config.cpp
    cue.cpp
    disc_drive.cpp
    iso9660.cpp
    dcl.cpp
    dos_program.cpp
    exe_packer.cpp
    detection.cpp
    verify.cpp
    version_resource.cpp
    fs.cpp
    inflate.cpp
    install_archive.cpp
    installshield.cpp
    installshield_z.cpp
    coff.cpp
    p3.cpp
    le.cpp
    log.cpp
    md4.cpp
    crypto.cpp
    meeting.cpp
    md5.cpp
    ms_compress.cpp
    ne.cpp
    local_sockets.cpp
    net.cpp
    net_link.cpp
    pe.cpp
    portmap.cpp
    riff.cpp
    picture_layout.cpp
    frame_pacer.cpp
    settings.cpp
    shortcuts.cpp
    black_frames.cpp
    crt.cpp
    picture_adjust.cpp
    test_pattern.cpp
    setup_factory.cpp
    stb_image.cpp
    state.cpp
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
