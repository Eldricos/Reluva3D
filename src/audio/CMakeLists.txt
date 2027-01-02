# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_audio: the mixer, streams and decoders (WAV, MP3, ADPCM, ...),
# tracker music (MOD, S3M, XM, IT), DirectMusic's player with its DLS
# synthesizer, MIDI on that or on FM or out to the host's MIDI outputs,
# and the OPL chip for DOS programs.
add_library(nuked_opl3 STATIC ${PROJECT_SOURCE_DIR}/third_party/nuked_opl3/opl3.c)
target_include_directories(nuked_opl3 SYSTEM INTERFACE ${PROJECT_SOURCE_DIR}/third_party/nuked_opl3)
add_library(reluva_audio STATIC
    adpcm.cpp
    aiff.cpp
    compressed.cpp
    decode.cpp
    binaural.cpp
    directmusic.cpp
    dls.cpp
    ea_audio.cpp
    environment.cpp
    fm_instruments.cpp
    fm_synth.cpp
    game_audio.cpp
    midi_choice.cpp
    general_midi.cpp
    ima4.cpp
    midi.cpp
    mt32_map.cpp
    midi_file.cpp
    midi_player.cpp
    midi_port.cpp
    midi_setup.cpp
    midi_synth.cpp
    mixer.cpp
    mp3.cpp
    opl_chip.cpp
    prologic.cpp
    sample_synth.cpp
    soundfont.cpp
    stream.cpp
    synth.cpp
    tracker.cpp
    vintage.cpp
    voc.cpp
    wav.cpp)
target_link_libraries(reluva_audio PUBLIC reluva_common PRIVATE nuked_opl3 reluva_warnings)
# The host's MIDI outputs, by each system's own API (midi_port.h).
if(WIN32)
    target_sources(reluva_audio PRIVATE midi_port_winmm.cpp)
    target_link_libraries(reluva_audio PRIVATE winmm)
elseif(APPLE)
    target_sources(reluva_audio PRIVATE midi_port_coremidi.cpp)
    target_link_libraries(reluva_audio PRIVATE "-framework CoreMIDI" "-framework CoreFoundation")
else()
    target_sources(reluva_audio PRIVATE midi_port_alsa.cpp)
    target_link_libraries(reluva_audio PRIVATE ${CMAKE_DL_LIBS})
endif()
# minimp3, stb_vorbis and dr_flac (third_party/, see their READMEs) as
# system includes, so our warnings don't apply to them.
target_include_directories(reluva_audio SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/minimp3
    ${PROJECT_SOURCE_DIR}/third_party/stb ${PROJECT_SOURCE_DIR}/third_party/dr_flac)
