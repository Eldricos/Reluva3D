// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The MT-32's preset timbres as General MIDI programs
// (docs/common/audio/mt32-map.md).

#include "audio/general_midi.h"

#include <array>
#include <cstdint>
#include <memory>
#include <utility>

namespace reluva::audio {

namespace {

// By the MT-32's program number less one (its Sound List's "Prog-No."),
// the General MIDI program, counted from 0, most like the timbre its
// Sound List names: Reluva's own choice, by name and group.
constexpr std::array<uint8_t, 128> kMap = {
    0, 1, 0, 4, 5, 4, 5, 3,                // Acou Piano 1-3, Elec Piano 1-4, Honkytonk
    16, 17, 18, 18, 19, 19, 20, 21,        // Elec Org 1-4, Pipe Org 1-3, Accordion
    6, 6, 6, 7, 7, 7, 8, 8,                // Harpsi 1-3, Clavi 1-3, Celesta 1-2
    62, 63, 62, 63, 38, 39, 38, 39,        // Syn Brass 1-4, Syn Bass 1-4
    88, 89, 91, 98, 97, 99, 88, 85,        // Fantasy, Harmo Pan, Chorale, Glasses, Soundtrack, Atmosphere,
                                           // Warm Bell, Funny Vox
    102, 96, 68, 102, 80, 100, 53, 80,     // Echo Bell, Ice Rain, Oboe 2001, Echo Pan, Doctor Solo,
                                           // Schooldaze, Bellsinger, Square Wave
    48, 48, 49, 45, 40, 40, 42, 42,        // Str Sect 1-3, Pizzicato, Violin 1-2, Cello 1-2
    43, 46, 46, 24, 25, 26, 27, 104,       // Contrabass, Harp 1-2, Guitar 1-2, Elec Gtr 1-2, Sitar
    32, 32, 33, 34, 36, 37, 35, 35,        // Acou Bass 1-2, Elec Bass 1-2, Slap Bass 1-2, Fretless 1-2
    73, 73, 72, 72, 74, 75, 65, 66,        // Flute 1-2, Piccolo 1-2, Recorder, Pan Pipes, Sax 1-2
    67, 64, 71, 71, 68, 69, 70, 22,        // Sax 3-4, Clarinet 1-2, Oboe, Engl Horn, Bassoon, Harmonica
    56, 56, 57, 57, 60, 60, 58, 61,        // Trumpet 1-2, Trombone 1-2, Fr Horn 1-2, Tuba, Brs Sect 1
    61, 11, 11, 12, 9, 9, 14, 13,          // Brs Sect 2, Vibe 1-2, Syn Mallet, Windbell, Glock, Tube Bell,
                                           // Xylophone
    12, 107, 20, 77, 78, 78, 76, 76,       // Marimba, Koto, Sho, Shakuhachi, Whistle 1-2, Bottleblow,
                                           // Breathpipe
    47, 117, 118, 118, 118, 116, 116, 119, // Timpani, Melodic Tom, Deep Snare, Elec Perc 1-2, Taiko,
                                           // Taiko Rim, Cymbal
    115, 112, 55, 124, 123, 81, 98, 96,    // Castanets, Triangle, Orche Hit, Telephone, Bird Tweet,
                                           // One Note Jam, Water Bells, Jungle Tune
};

// Another set, its programs asked for through the map.
class Mt32Instruments : public MidiInstruments {
public:
    explicit Mt32Instruments(std::shared_ptr<const MidiInstruments> under) : _under(std::move(under)) {}
    Patch patch(uint32_t bank, uint32_t program) const override { return _under->patch(bank, program); }
    bool frequencyModulation() const override { return _under->frequencyModulation(); }
    std::shared_ptr<MidiPort> port() const override { return _under->port(); }
    const std::array<uint8_t, 128> *programMap() const override { return &kMap; }

private:
    std::shared_ptr<const MidiInstruments> _under;
};

} // namespace

const std::array<uint8_t, 128> &mt32Programs() {
    return kMap;
}

std::shared_ptr<const MidiInstruments> fromMt32(std::shared_ptr<const MidiInstruments> instruments) {
    return std::make_shared<Mt32Instruments>(std::move(instruments));
}

} // namespace reluva::audio
