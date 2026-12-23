// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/media_libraries.h"

#include "audio/general_midi.h"
#include "emulation/x86/a3d.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/mci.h"
#include "emulation/x86/mciwnd.h"
#include "emulation/x86/midi_out.h"
#include "emulation/x86/play_sound.h"
#include "emulation/x86/wave_out.h"

namespace reluva::x86 {

MediaLibraries::MediaLibraries(Win32Process &process, const Machine &machine)
    : _directX(std::make_unique<DirectX>(process)), _retainedMode(std::make_unique<Direct3DRM>(process, *_directX)),
      _directInput(std::make_unique<DirectInput>(process)), _directPlay(std::make_unique<DirectPlay>(process)),
      _joysticks(std::make_unique<Joysticks>(process)), _cdAudio(std::make_unique<CdAudio>(process)),
      _movies(std::make_unique<MciWnd>(process)), _waveOut(std::make_unique<WaveOut>(process, machine.waveMixer)) {
    if (machine.directSound)
        _directSound = std::make_unique<DirectSound>(process);
    std::shared_ptr<const audio::MidiInstruments> instruments = machine.midiInstruments;
    if (machine.midiMixer) {
        if (!instruments)
            instruments = audio::generalMidi();
        _midiOut = std::make_unique<MidiOut>(process, *machine.midiMixer, instruments);
    }
    _mci =
        std::make_unique<Mci>(process, Mci::Machine{_cdAudio.get(), machine.waveMixer, machine.midiMixer, instruments});
    _playSound = std::make_unique<PlaySound>(process, machine.waveMixer);
    if (machine.a3d)
        _a3d = std::make_unique<A3d>(process);
}

MediaLibraries::~MediaLibraries() = default;

} // namespace reluva::x86
