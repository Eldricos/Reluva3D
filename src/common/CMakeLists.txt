# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_common: the platform-independent core every other library builds
# on (files, streams, archives, settings, logging, hashes, the System
# interface the backends implement). No SDL here. Includes are from src/
# ("common/fs.h"), for everything that links it.

# Lua (third_party/lua, see its README) for mod scripts, its own warnings
# left as they are; only content_script.cpp includes it. Built as C++, so
# a script's error unwinds the host's functions it passes through with
# exceptions, destructors run, rather than with longjmp.
set(RELUVA_LUA_SOURCES lapi.c lauxlib.c lbaselib.c lcode.c lcorolib.c lctype.c ldebug.c ldo.c ldump.c lfunc.c
    lgc.c llex.c lmathlib.c lmem.c lobject.c lopcodes.c lparser.c lstate.c lstring.c lstrlib.c ltable.c
    ltablib.c ltm.c lundump.c lutf8lib.c lvm.c lzio.c)
list(TRANSFORM RELUVA_LUA_SOURCES PREPEND ${PROJECT_SOURCE_DIR}/third_party/lua/)
add_library(reluva_lua STATIC ${RELUVA_LUA_SOURCES})
target_include_directories(reluva_lua SYSTEM PUBLIC ${PROJECT_SOURCE_DIR}/third_party/lua)
set_source_files_properties(${RELUVA_LUA_SOURCES} PROPERTIES LANGUAGE CXX)

# Monocypher (third_party/monocypher, see its README): Ed25519, SHA-512
# and BLAKE2b, to check mods' signatures; only content_signature.cpp
# includes it.
add_library(reluva_monocypher STATIC ${PROJECT_SOURCE_DIR}/third_party/monocypher/monocypher.c
                                     ${PROJECT_SOURCE_DIR}/third_party/monocypher/monocypher-ed25519.c)
target_include_directories(reluva_monocypher SYSTEM PUBLIC ${PROJECT_SOURCE_DIR}/third_party/monocypher)

add_library(reluva_common STATIC
    input_actions.cpp
    native_binding_sync.cpp
    native_key_translation.cpp
    archive.cpp
    config.cpp
    content_stack.cpp
    content_authorization.cpp
    content_profile.cpp
    content_identity.cpp
    content_transfer.cpp
    content_mount.cpp
    content_read.cpp
    content_write.cpp
    content_copy.cpp
    content_fingerprint.cpp
    content_folders.cpp
    content_dedup.cpp
    content_generated.cpp
    content_patch.cpp
    content_package.cpp
    bzip2.cpp
    content_archive.cpp
    content_layout.cpp
    content_provenance.cpp
    content_signature.cpp
    content_launch.cpp
    content_manager.cpp
    content_session.cpp
    content_search.cpp
    content_set_scripts.cpp
    content_native.cpp
    content_code.cpp
    content_official.cpp
    content_addon.cpp
    content_capture.cpp
    content_script.cpp
    translation.cpp
    translation_files.cpp
    subtitles.cpp
    mod_catalog.cpp
    mod_directory_archive.cpp
    cue.cpp
    iso9660.cpp
    letters.cpp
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
    lzma_raw.cpp
    sha1.cpp
    sha256.cpp
    ms_compress.cpp
    ne.cpp
    net.cpp
    net_bound.cpp
    ea_car_installer.cpp
    inno.cpp
    nsis.cpp
    pe.cpp
    resource_text.cpp
    portmap.cpp
    riff.cpp
    settings.cpp
    setup_factory.cpp
    stb_image.cpp
    stream.cpp
    text.cpp
    vcdiff.cpp
    winhelp.cpp
    help_translation.cpp
    own_text.cpp
    winwrite.cpp
    wise.cpp
    x_file.cpp
    zip.cpp)
target_include_directories(reluva_common PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(reluva_common PRIVATE reluva_warnings reluva_lua reluva_monocypher archive_static liblzma)
if(WIN32)
    target_link_libraries(reluva_common PRIVATE advapi32)
endif()
# musl's maths functions, which maths.h is over: PUBLIC, so that everything
# linking reluva_common can include it.
target_link_libraries(reluva_common PUBLIC reluva_musl_maths)
# stb_image (third_party/, see its README) as a system include, so our
# warnings don't apply to it: stb_image.cpp builds it, zip.cpp uses its
# inflate.
target_include_directories(reluva_common SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/stb)
