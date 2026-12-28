// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/dos/machine_settings.h"

#include "audio/dls.h"
#include "audio/general_midi.h"
#include "audio/sample_synth.h"
#include "common/settings.h"
#include "common/stream.h"

#include <utility>

namespace reluva::dos {

namespace {

std::string valueOf(const std::map<std::string, std::string> &settings, const char *key) {
    const auto it = settings.find(key);
    return it == settings.end() ? std::string() : it->second;
}

// A list to choose from, its first choice the default.
GameOption choices(const char *key, const char *label, const char *tooltip,
                   std::vector<std::pair<std::string, std::string>> values) {
    GameOption o;
    o.key = key;
    o.label = label;
    o.tooltip = tooltip;
    o.defaultOn = false;
    o.choices = std::move(values);
    return o;
}

} // namespace

// Intel's figures for each, in millions of instructions a second: the
// 386DX at 33 MHz, the 486DX2 at 66 MHz, the Pentium at 90 MHz *(guessed:
// as widely quoted, not from Intel's own sheets)*.
uint64_t speedLimit(const std::string &value) {
    if (value == "386")
        return 11000000;
    if (value == "486")
        return 54000000;
    if (value == "pentium")
        return 150000000;
    return 0;
}

std::vector<GameOption> machineOptions() {
    GameOption speed = choices(settings::kDosCpuSpeed, "Processor Speed",
                               "How fast the game's PC runs. A game made for a slower PC may run too fast on this one.",
                               {{"max", "As Fast as Possible"},
                                {"pentium", "Pentium (90 MHz)"},
                                {"486", "486 (66 MHz)"},
                                {"386", "386 (33 MHz)"}});
    speed.choiceTooltips = {{"max", "As many instructions a second as this computer runs."},
                            {"pentium", "About 150 million instructions a second at most."},
                            {"486", "About 54 million instructions a second at most."},
                            {"386", "About 11 million instructions a second at most."}};
    GameOption card = choices(settings::kDosSoundCard, "Sound Card",
                              "The sound card in the game's PC, at 220h, IRQ 5, DMA 1 (and 5 on the 16).",
                              {{"sb16", "Sound Blaster 16"},
                               {"sbpro2", "Sound Blaster Pro 2"},
                               {"sbpro", "Sound Blaster Pro"},
                               {"sb20", "Sound Blaster 2.0"},
                               {"none", "None"}});
    card.choiceTooltips = {{"sb16", "16-bit stereo, an OPL3, and its MPU-401 at 330h for MIDI music."},
                           {"sbpro2", "8-bit stereo and an OPL3."},
                           {"sbpro", "8-bit stereo and FM music."},
                           {"sb20", "8-bit mono and an OPL2's FM music."},
                           {"none", "No sound at all."}};
    GameOption joystick =
        choices(settings::kDosJoystick, "Joystick",
                "A joystick on the game's PC's game port, played with your game controller. Some games of the "
                "1990s ask you to centre it and move it to its corners first.",
                {{"none", "None"}, {"two-button", "Two Buttons"}, {"four-button", "Four Buttons"}});
    joystick.choiceTooltips = {{"none", "No game port: a game finds no joystick."},
                               {"two-button", "The left stick, and the south and east buttons."},
                               {"four-button", "Both sticks, as two joysticks, and the four face buttons."}};
    GameOption memory =
        choices(settings::kDosMemory, "Memory", "The game's PC's memory. Most games of the 1990s need 8 MB or less.",
                {{"32", "32 MB"}, {"8", "8 MB"}, {"16", "16 MB"}, {"64", "64 MB"}});
    memory.advanced = true;
    GameOption keep;
    keep.key = settings::kDosKeepMachine;
    keep.label = "Keep the Machine on Quit";
    keep.tooltip = "On quitting, the game's PC is kept as it is, and Continue Game comes back to it: where you "
                   "left off, not a save of the game's own. The game's saves stay as they are.";
    keep.defaultOn = false;
    GameOption instruments;
    instruments.key = settings::kMidiInstruments;
    instruments.label = "Music Instruments";
    instruments.tooltip = "A sound font (.sf2) or DLS file of your own for MIDI music to play on. Left empty, "
                          "Reluva's own instruments.";
    instruments.text = true;
    instruments.fileTypes = "sf2;dls";
    return {speed, card, joystick, memory, instruments, keep};
}

Error machineSettings(const std::map<std::string, std::string> &settings, HostOptions &options) {
    options.speedLimit = speedLimit(valueOf(settings, settings::kDosCpuSpeed));

    const std::string memory = valueOf(settings, settings::kDosMemory);
    const uint32_t mib = memory == "8" ? 8 : memory == "16" ? 16 : memory == "64" ? 64 : 32;
    options.memoryBytes = mib << 20;

    using Model = pc::SoundBlaster::Model;
    const std::string card = valueOf(settings, settings::kDosSoundCard);
    options.soundBlaster.reset();
    options.mpu401.reset();
    if (card != "none") {
        pc::SoundBlaster::Settings sb;
        sb.model = card == "sbpro2"  ? Model::kSbPro2
                   : card == "sbpro" ? Model::kSbPro
                   : card == "sb20"  ? Model::kSb20
                                     : Model::kSb16;
        options.soundBlaster = sb;
        // The 16's own MPU-401 UART.
        if (sb.model == Model::kSb16)
            options.mpu401 = pc::Mpu401::Settings{};
    }

    const std::string joystick = valueOf(settings, settings::kDosJoystick);
    options.joysticks = joystick == "two-button" ? 1 : joystick == "four-button" ? 2 : 0;
    options.keepMachine = valueOf(settings, settings::kDosKeepMachine) == "1";

    options.midiInstruments.reset();
    const std::string file = valueOf(settings, settings::kMidiInstruments);
    if (file.empty())
        return {};
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return Error::fail(file + " can't be read.");
    audio::DlsCollection collection;
    if (const Error e = audio::readInstruments(data, collection))
        return Error::fail(file + " isn't a sound font or DLS file Reluva can use: " + e.message);
    options.midiInstruments = audio::dlsInstruments(std::move(collection));
    return {};
}

} // namespace reluva::dos
