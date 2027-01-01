// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/avi_file.h"
#include "emulation/x86/media_libraries.h"

#include "audio/general_midi.h"
#include "emulation/x86/a3d.h"
#include "emulation/x86/acm.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/dciman.h"
#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/dmusic.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dshow.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/glide/voodoo.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/mci.h"
#include "emulation/x86/mciwnd.h"
#include "emulation/x86/midi_out.h"
#include "emulation/x86/mixer_device.h"
#include "emulation/x86/opengl/opengl.h"
#include "emulation/x86/play_sound.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/video_compression.h"
#include "emulation/x86/wave_out.h"
#include "emulation/x86/wing.h"

namespace reluva::x86 {

MediaLibraries::MediaLibraries(Win32Process &process, const Machine &machine)
    : _lines(std::make_shared<SoundLines>()), _directX(std::make_unique<DirectX>(process)),
      _retainedMode(std::make_unique<Direct3DRM>(process, *_directX)),
      _openGl(std::make_unique<OpenGl>(process, *_directX)), _winG(std::make_unique<WinG>(process)),
      _dciMan(std::make_unique<DciMan>(process)), _videoCompression(std::make_unique<VideoCompression>(process)),
      _aviFile(std::make_unique<AviFile>(process)), _directInput(std::make_unique<DirectInput>(process)),
      _directPlay(std::make_unique<DirectPlay>(process)), _joysticks(std::make_unique<Joysticks>(process)),
      _cdAudio(std::make_unique<CdAudio>(process, _lines)), _movies(std::make_unique<MciWnd>(process, _lines)),
      _waveOut(std::make_unique<WaveOut>(process, machine.waveMixer, _lines)) {
    _movies->mp3 = machine.mp3Codec;
    _directX->vertexBlending = machine.vertexBlending;
    _directX->userClipPlanes = machine.userClipPlanes;
    if (machine.waveMapper)
        _waveOut->mapThroughCodecs(machine.mp3Codec);
    if (machine.voodooOpenGl) {
        // The board's filter as the player sets it: the MiniGL opens Glide
        // with grSstWinOpen, which asks for no smoothing of its own.
        const bool filter = machine.voodoo && machine.voodoo->videoFilter == glide::VideoFilter::kOn &&
                            glide::hasVideoFilter(*machine.voodoo);
        _openGl->provideMiniGl("3dfxgl.dll", filter,
                               machine.voodooOpenGlPipeline ? machine.voodoo : std::optional<glide::Board>());
        process.provideSame("opengl32.dll", "3dfxvgl.dll");
    }
    if (machine.directSound)
        _directSound = std::make_unique<DirectSound>(process, _lines);
    if (_directSound && machine.a3d)
        _directSound->offerA3d();
    std::shared_ptr<const audio::MidiInstruments> instruments = machine.midiInstruments;
    if (!instruments && (machine.midiMixer || machine.directMusicMixer))
        instruments = audio::generalMidi();
    if (machine.midiMixer)
        _midiOut = std::make_unique<MidiOut>(process, *machine.midiMixer, instruments, _lines);
    _mci = std::make_unique<Mci>(process, Mci::Options{machine.waveMixer, _cdAudio.get(), machine.midiMixer,
                                                       instruments, _lines, machine.waveMixer != nullptr,
                                                       machine.midiMixer != nullptr, machine.mp3Codec});
    _playSound = std::make_unique<PlaySound>(process, machine.waveMixer, _lines, machine.mp3Codec);
    // DirectSound's card has its volumes too.
    const bool wave =
        machine.waveMixer || machine.directSound || machine.a3d || machine.directMusicMixer || machine.directShowMixer;
    _mixerDevice = std::make_unique<MixerDevice>(
        process, _lines, MixerDevice::Card{wave || machine.midiMixer, wave, machine.midiMixer != nullptr});
    _audioCompression = std::make_unique<AudioCompression>(process, machine.mp3Codec);
    if (machine.a3d)
        _a3d = std::make_unique<A3d>(process, _lines);
    // DirectMusic's synthesizer plays the DLS collections it's given, so it
    // has no FM voices: there, Reluva's set.
    if (machine.directMusicMixer)
        _directMusic = std::make_unique<DirectMusic>(
            process, *machine.directMusicMixer, instruments->frequencyModulation() ? audio::generalMidi() : instruments,
            _lines);
    if (machine.directShowMixer)
        _directShow = std::make_unique<DirectShow>(process, *machine.directShowMixer, _lines, machine.mp3Codec);
    if (machine.voodoo)
        _voodoo = std::make_unique<glide::Voodoo>(process, *_directX, *machine.voodoo, machine.voodooDrawing);
    if (machine.directX8) {
        _directX->provideDirect3D8();
        _directInput->provideVersion8();
        if (_directSound)
            _directSound->provideVersion8();
    }
    // The DirectX these make up, as its registry key gives it under a
    // Windows version: 7.0's interfaces, and 8.0's with directX8.
    process.setDirectXVersion(machine.directX8 ? "4.08.00.0400" : "4.07.00.0700");
    if (machine.displayModes.more) {
        process.displayModes = moreDisplayModes(std::move(process.displayModes), machine.displayModes.desktop);
        _directX->modes = moreDisplayModes(std::move(_directX->modes), machine.displayModes.desktop);
    }
}

MediaLibraries::~MediaLibraries() = default;

} // namespace reluva::x86
