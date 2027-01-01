// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a game's MIDI plays on, as the player chooses (audio::midi_choice):
// read from the settings as an engine reads them, played on the one
// synthesizer every hosted API uses, and offered by the launcher.
//
//   reluva-tests gui.unit.midi_choice

#include "audio/general_midi.h"
#include "audio/midi.h"
#include "audio/midi_choice.h"
#include "common/config.h"
#include "common/settings.h"
#include "gui/launcher_parts.h"
#include "tests/common/directmusic_files.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
namespace choice = audio::midi_choice;

namespace {

using Instruments = std::shared_ptr<const audio::MidiInstruments>;

Instruments chosen(const std::map<std::string, std::string> &settings, const std::string &fallback,
                   Error *error = nullptr) {
    Instruments out;
    const Error e = choice::instruments(settings, fallback, out);
    if (error)
        *error = e;
    return out;
}

// Each choice, and the engine's own where the player made none.
void testChosen(const std::filesystem::path &tmp) {
    CHECK(chosen({}, choice::kGeneral) == audio::generalMidi());
    CHECK(chosen({}, choice::kFm) == audio::fmVoices() && audio::fmVoices()->frequencyModulation());
    CHECK(!audio::generalMidi()->frequencyModulation());
    CHECK(chosen({{settings::kMidiSynth, "opl3"}}, choice::kGeneral) == audio::fmVoices());
    CHECK(chosen({{settings::kMidiSynth, "general"}}, choice::kFm) == audio::generalMidi());
    // An instruments file: its instruments, the test collection's bank 1, program 5.
    const std::filesystem::path file = tmp / "set.dls";
    const std::vector<uint8_t> dls = test::buildTestDls();
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(dls.data()), std::streamsize(dls.size()));
    const Instruments own =
        chosen({{settings::kMidiSynth, "file"}, {settings::kMidiInstruments, file.string()}}, choice::kFm);
    CHECK(own && own != audio::generalMidi() && !own->frequencyModulation() && own->patch(1, 5).instrument);
    // A file set before there was a choice is still played.
    CHECK(chosen({{settings::kMidiInstruments, file.string()}}, choice::kFm)->patch(1, 5).instrument);
    // A file chosen but not there, or none chosen: the engine's own, and why.
    Error e;
    CHECK(chosen({{settings::kMidiSynth, "file"}, {settings::kMidiInstruments, (tmp / "gone.sf2").string()}},
                 choice::kFm, &e) == audio::fmVoices());
    CHECK(e && e.message.find("gone.sf2") != std::string::npos);
    CHECK(chosen({{settings::kMidiSynth, "file"}}, choice::kGeneral, &e) == audio::generalMidi() && e);
    // Windows' own gm.dls, where this isn't Windows or it's not there: the same.
    if (choice::windowsGmDls().empty())
        CHECK(chosen({{settings::kMidiSynth, "windows"}}, choice::kGeneral, &e) == audio::generalMidi() && e);
    // A value not known: the engine's own.
    CHECK(chosen({{settings::kMidiSynth, "mt32"}}, choice::kFm, &e) == audio::fmVoices() && !e);
}

// The loudest sample of `frames` frames.
int loudest(audio::GeneralMidiSynth &synth, int frames) {
    std::vector<int16_t> out(size_t(frames) * 2);
    synth.read(out.data(), frames, 22050);
    int peak = 0;
    for (const int16_t v : out)
        peak = std::max(peak, std::abs(int(v)));
    return peak;
}

// The synthesizer midiOut, MCI's sequencer and the MPU-401 play on, on FM
// voices: notes sound, are counted, and GM System On cuts them.
void testFmDevice() {
    audio::GeneralMidiSynth synth(audio::fmVoices());
    CHECK(loudest(synth, 256) == 0);
    synth.send(0x0000c0 | 19 << 8); // the church organ, on channel 1
    synth.send(0x7f4090);           // middle C, loud
    CHECK(loudest(synth, 2048) > 500 && synth.voices() == 1);
    synth.send(0x403c91); // a second channel's note
    CHECK(loudest(synth, 512) > 0 && synth.voices() == 2);
    synth.sendExclusive({0xf0, 0x7e, 0x7f, 0x09, 0x01, 0xf7});
    loudest(synth, 256);
    CHECK(synth.voices() == 0);
    CHECK(loudest(synth, 2048) < 50);
    // Its drums, on channel 10.
    synth.send(0x7f2499);
    CHECK(loudest(synth, 2048) > 0);
}

// The launcher's rows: the engine's own choice first, gm.dls offered only
// on Windows where it's there, and the file needed only by its choice.
void testRows() {
    const std::vector<GameOption> fm = launcher_parts::midiSettings(choice::kFm, false);
    CHECK(fm.size() == 2 && fm[0].key == std::string(settings::kMidiSynth) && fm[0].choices.size() == 3);
    CHECK(!fm.empty() && fm[0].choices[0].first == choice::kFm);
    const std::vector<GameOption> general = launcher_parts::midiSettings(choice::kGeneral, true);
    CHECK(general.size() == 2 && general[0].choices.size() == 4 && general[0].choices[0].first == choice::kGeneral);
    CHECK(general.size() == 2 && general[0].choices.back().first == choice::kWindows);
    if (general.size() == 2) {
        const GameOption &file = general[1];
        CHECK(file.key == std::string(settings::kMidiInstruments) && file.text && file.fileTypes == "sf2;dls");
        CHECK(file.requirement && file.requirement->key == std::string(settings::kMidiSynth));
        if (file.requirement) {
            const std::string pick = choice::kFile;
            CHECK(!launcher_parts::requirementOff(*file.requirement, &pick));
            CHECK(launcher_parts::requirementOff(*file.requirement, nullptr)); // unset: the engine's own
            for (const char *other : {choice::kGeneral, choice::kFm, choice::kWindows}) {
                const std::string value = other;
                CHECK(launcher_parts::requirementOff(*file.requirement, &value));
            }
        }
    }
}

// A file chosen before there was a choice gets "file" once, at every level.
void testOldFile() {
    Config config;
    config.set(Config::kGlobalSection, settings::kMidiInstruments, "gm.sf2");
    config.set("simant", "engine", "simant");
    config.set("simant", settings::kMidiInstruments, "other.dls");
    config.set("simant", settings::kMidiSynth, "opl3");
    CHECK(settings::moveOldKeys(config) && !settings::moveOldKeys(config));
    CHECK(config.get(Config::kGlobalSection, settings::kMidiSynth) == "file");
    CHECK(config.get("simant", settings::kMidiSynth) == "opl3");
}

const test::Suite kSuite("gui.unit.midi_choice",
                         {
                             {"chosen", testChosen},
                             {"fm device", [](const std::filesystem::path &) { testFmDevice(); }},
                             {"rows", [](const std::filesystem::path &) { testRows(); }},
                             {"old file", [](const std::filesystem::path &) { testOldFile(); }},
                         });

} // namespace
