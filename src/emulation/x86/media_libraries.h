// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/display_modes.h"
#include "graphics/glide/pipeline.h"

#include <memory>
#include <optional>

namespace reluva::audio {
class Mixer;
class MidiInstruments;
} // namespace reluva::audio

namespace reluva::glide {
class Voodoo;
} // namespace reluva::glide

namespace reluva::x86 {

class A3d;
class AudioCompression;
class CdAudio;
class DciMan;
class Direct3DRM;
class DirectInput;
class DirectMusic;
class DirectPlay;
class DirectShow;
class DirectSound;
class DirectX;
class Joysticks;
class Mci;
class MciWnd;
class MidiOut;
class MixerDevice;
class OpenGl;
class PlaySound;
class SoundLines;
class VideoCompression;
class AviFile;
class WaveOut;
class WinG;
class Win32Process;

/**
 * Every graphics, sound and input library a program of the time finds on
 * a PC, given to a process at once (docs/common/x86/media-libraries.md):
 * what Windows and DirectX install, and what a card's drivers add if the
 * PC has the card.
 */
class MediaLibraries {
public:
    /** The PC the program finds. */
    struct Machine {
        // Where waveOut's sound goes, and MCI's and PlaySound's; none, and
        // there's no wave device. The other libraries' mixers are set on each.
        audio::Mixer *waveMixer = nullptr;
        // Where MIDI's goes (midiOut, and MCI's sequencer); none, and
        // there's no MIDI device. On these
        // instruments, or Reluva's own (audio/general_midi.h).
        audio::Mixer *midiMixer = nullptr;
        std::shared_ptr<const audio::MidiInstruments> midiInstruments;
        // Where DirectMusic's goes; none, and it isn't installed. On the
        // same instruments, where its files bring none.
        audio::Mixer *directMusicMixer = nullptr;
        // Where the sound of DirectShow's films and files goes; none, and it
        // isn't installed.
        audio::Mixer *directShowMixer = nullptr;
        // Programs, and the sound libraries they come with, choose between
        // these and waveOut by which they find, so a host leaves out what
        // it doesn't want its game to choose.
        bool directSound = true;
        // DirectX 8's Direct3D, DirectInput and DirectSound (D3D8.dll,
        // DINPUT8.dll, DirectSoundCreate8 and the rest), as on a PC of the
        // XP era. Off by default, as their interfaces take room in the
        // process's memory: the programs without them keep the addresses
        // their tests' records have.
        bool directX8 = false;
        bool a3d = false; // a card with Aureal A3D
        // Direct3D 7's and 8's vertex blending (DirectX::vertexBlending), as
        // a card with hardware transform and lighting of 2000 on has it. Off
        // by default, as a program that finds it may draw its models
        // another way: the tests' records keep theirs.
        bool vertexBlending = false;
        // Direct3D 8's user clip planes (DirectX::userClipPlanes). Off by
        // default, as a program that finds them may draw another way: the
        // tests' records keep theirs.
        bool userClipPlanes = false;
        // The Fraunhofer MPEG Layer-3 decoder Windows 98 and later ship:
        // MP3 among the Audio Compression Manager's drivers, and heard in
        // WAVE files and films (PlaySound, MCI, MCIWnd, DirectShow). Off by
        // default, as Windows 95 has none, and a program that lists the
        // drivers runs more of its code for one more.
        bool mp3Codec = false;
        // The wave mapper as Windows' is: waveOut's WAVE_MAPPER takes what
        // the Audio Compression Manager's codecs decode (Microsoft and IMA
        // ADPCM, and MP3 with mp3Codec), decoding each buffer as it's
        // written. Off, it takes PCM alone, as the tests' records have it.
        bool waveMapper = false;
        // A Voodoo's OpenGL drivers, which a game may look for before
        // opengl32.dll: 3dfxgl.dll as 3dfx's MiniGL (OpenGl::provideMiniGl),
        // on `voodoo`'s video filter; 3dfxvgl.dll as opengl32.dll.
        bool voodooOpenGl = false;
        // With voodooOpenGl and `voodoo`, the MiniGL's triangles drawn by
        // that board's pixel pipeline, not Direct3D's pixel code.
        bool voodooOpenGlPipeline = false;
        // The Voodoo in the PC, and with it Glide; none, and a game that
        // looks for one finds no Glide library.
        std::optional<glide::Board> voodoo;
        // Where it draws (glide::drawAs; kCompared's comparisons go to
        // Voodoo::onComparison). The processor's drawing is the same on
        // every machine, as tests' records need.
        glide::Drawing voodooDrawing = glide::Drawing::kProcessor;
        // The display modes offered through EnumDisplaySettings, DirectDraw
        // and Direct3D 8 alike: with `more`, the sizes of later monitors,
        // widescreen among them, up to the desktop's
        // (x86::moreDisplayModes), at each depth each offers. Off by
        // default, as a program that lists the modes runs more of its code
        // for more: the tests' records keep theirs.
        DisplayModeChoice displayModes;
    };
    /**
     * Provides the libraries to `process`. They have to outlive the
     * program's use of them, and are made before it's loaded, as imports
     * are bound then. What the host provides of its own afterwards stands
     * in place of these.
     */
    explicit MediaLibraries(Win32Process &process, const Machine &machine);
    ~MediaLibraries();

    /** The libraries, for the host to set up. */
    ///@{
    DirectX &directX() { return *_directX; }
    Direct3DRM &retainedMode() { return *_retainedMode; }
    DirectInput &directInput() { return *_directInput; }
    DirectPlay &directPlay() { return *_directPlay; }
    Joysticks &joysticks() { return *_joysticks; }
    CdAudio &cdAudio() { return *_cdAudio; }
    MciWnd &movies() { return *_movies; }
    ///@}
    /** Those a machine may not have; null on one without. */
    ///@{
    DirectSound *directSound() { return _directSound.get(); }
    A3d *a3d() { return _a3d.get(); }
    glide::Voodoo *voodoo() { return _voodoo.get(); }
    ///@}

private:
    std::shared_ptr<SoundLines> _lines; // the volumes the devices share
    std::unique_ptr<DirectX> _directX;
    std::unique_ptr<Direct3DRM> _retainedMode; // holds _directX
    std::unique_ptr<OpenGl> _openGl;           // and this
    std::unique_ptr<WinG> _winG;
    std::unique_ptr<DciMan> _dciMan;
    std::unique_ptr<VideoCompression> _videoCompression;
    std::unique_ptr<AviFile> _aviFile;
    std::unique_ptr<DirectSound> _directSound;
    std::unique_ptr<DirectInput> _directInput;
    std::unique_ptr<DirectPlay> _directPlay;
    std::unique_ptr<Joysticks> _joysticks;
    std::unique_ptr<CdAudio> _cdAudio;
    std::unique_ptr<MciWnd> _movies;
    std::unique_ptr<WaveOut> _waveOut;
    std::unique_ptr<MidiOut> _midiOut;
    std::unique_ptr<Mci> _mci; // holds _cdAudio
    std::unique_ptr<PlaySound> _playSound;
    std::unique_ptr<MixerDevice> _mixerDevice;
    std::unique_ptr<AudioCompression> _audioCompression;
    std::unique_ptr<A3d> _a3d;
    std::unique_ptr<DirectMusic> _directMusic;
    std::unique_ptr<DirectShow> _directShow;
    std::unique_ptr<glide::Voodoo> _voodoo; // holds _directX
};

} // namespace reluva::x86
