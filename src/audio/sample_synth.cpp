// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/sample_synth.h"

#include "audio/midi_file.h"
#include "audio/soundfont.h"
#include "common/stream.h"

#include <cstring>
#include <utility>

namespace reluva::audio {

Error readInstruments(const std::vector<uint8_t> &data, DlsCollection &out) {
    if (data.size() >= 12 && std::memcmp(data.data() + 8, "sfbk", 4) == 0)
        return readSoundFont(data, out);
    return readDls(data, out);
}

Error loadInstruments(const std::filesystem::path &file, MidiPlayer::MakeSynth &out) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return Error::fail(file.string() + " can't be read.");
    auto collection = std::make_shared<DlsCollection>();
    if (const Error e = readInstruments(data, *collection))
        return Error::fail(file.string() + " isn't a sound font or DLS file Reluva can use: " + e.message);
    out = [collection = std::shared_ptr<const DlsCollection>(std::move(collection))](int rate) {
        return std::make_unique<SampleSynth>(rate, collection);
    };
    return Error::success();
}

SampleSynth::SampleSynth(int rate, std::shared_ptr<const DlsCollection> collection)
    : MidiSynth(rate), _collection(std::move(collection)), _synth(rate) {
    for (int i = 0; i < 16; ++i)
        SampleSynth::channelChanged(i);
}

const DlsInstrument *SampleSynth::instrumentFor(int index) const {
    const Channel &c = channel(index);
    const auto program = uint32_t(c.program);
    if (index != kDrumChannel) {
        const DlsInstrument *found = _collection->find(uint32_t(c.bank), program);
        return found ? found : _collection->find(0, program);
    }
    for (const uint32_t kit : {program, 0u})
        if (const DlsInstrument *found = _collection->find(DlsInstrument::kDrums, kit))
            return found;
    for (const DlsInstrument &i : _collection->instruments)
        if (i.bank & DlsInstrument::kDrums)
            return &i;
    return nullptr;
}

void SampleSynth::channelChanged(int index) {
    const Channel &c = channel(index);
    _synth.setInstrument(index, _collection.get(), instrumentFor(index));
    _synth.setVolume(index, c.volume);
    _synth.setExpression(index, c.expression);
    _synth.setPan(index, c.pan);
    _synth.setModWheel(index, c.modulation);
    _synth.setPitchBend(index, c.bend);
    _synth.setSustain(index, c.sustain);
}

void SampleSynth::render(float *out, size_t frames, float gain) {
    _synth.render(out, frames, gain);
}

} // namespace reluva::audio
