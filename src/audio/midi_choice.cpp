// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_choice.h"

#include "audio/midi_port.h"
#include "audio/sample_synth.h"
#include "common/settings.h"
#include "common/stream.h"

#include <cstdlib>
#include <system_error>
#include <vector>

namespace reluva::audio::midi_choice {

namespace {

const std::string *valueOf(const std::map<std::string, std::string> &settings, const char *key) {
    const auto it = settings.find(key);
    return it == settings.end() || it->second.empty() ? nullptr : &it->second;
}

Error fromFile(const std::filesystem::path &file, std::shared_ptr<const MidiInstruments> &out) {
    std::vector<uint8_t> data;
    if (file.empty() || !readFile(file, data))
        return Error::fail(file.empty() ? std::string("No instruments file is chosen.")
                                        : file.string() + " can't be read.");
    DlsCollection collection;
    if (const Error e = readInstruments(data, collection))
        return Error::fail(file.string() + " isn't a sound font or DLS file Reluva can use: " + e.message);
    out = dlsInstruments(std::move(collection));
    return Error::success();
}

} // namespace

Error instruments(const std::map<std::string, std::string> &settings, const std::string &fallback,
                  std::shared_ptr<const MidiInstruments> &out) {
    const std::string *file = valueOf(settings, settings::kMidiInstruments);
    std::string chosen = fallback;
    if (const std::string *synth = valueOf(settings, settings::kMidiSynth))
        chosen = *synth;
    else if (file)
        chosen = kFile; // an instruments file set before there was a choice
    out = fallback == kFm ? fmVoices() : generalMidi();
    if (chosen == kFm) {
        out = fmVoices();
    } else if (chosen == kFile || chosen == kWindows) {
        std::shared_ptr<const MidiInstruments> read;
        const Error e = fromFile(chosen == kFile ? std::filesystem::path(file ? *file : "") : windowsGmDls(), read);
        if (e)
            return e;
        out = std::move(read);
    } else if (chosen == kPort) {
        const std::string *name = valueOf(settings, settings::kMidiPort);
        std::shared_ptr<MidiPort> port;
        if (const Error e = host_midi::open(name ? *name : "", port))
            return e;
        out = portInstruments(std::move(port));
    } else if (chosen == kGeneral) {
        out = generalMidi();
    }
    if (const std::string *map = valueOf(settings, settings::kMidiMap); map && *map == kMt32)
        out = fromMt32(std::move(out));
    return Error::success();
}

std::filesystem::path windowsGmDls() {
#ifdef _WIN32
    const char *root = std::getenv("SystemRoot");
    const std::filesystem::path file =
        std::filesystem::path(root ? root : "C:\\Windows") / "System32" / "drivers" / "gm.dls";
    std::error_code ec;
    if (std::filesystem::is_regular_file(file, ec))
        return file;
#endif
    return {};
}

} // namespace reluva::audio::midi_choice
