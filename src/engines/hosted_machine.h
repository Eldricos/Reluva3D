// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The machine a game hosted on Reluva's Windows is told it runs on: the
// launcher's rows for the cpu, cpu_mhz, windows_version, memory,
// graphics_card and card_video_filter settings
// (common/settings.h), the same in every engine that offers them, and what
// a game's settings ask of them (docs/launcher-integration.md#options).

#pragma once

#include "common/settings.h"
#include "emulation/x86/a3d.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/graphics_card.h"
#include "emulation/x86/memory_profile.h"
#include "emulation/x86/sound_card.h"
#include "emulation/x86/windows_version.h"
#include "engines/engine.h"
#include "graphics/glide/pipeline.h"

#include <charconv>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva {

/**
 * The processor, its clock, the release of Windows, the memory and the
 * graphics card a hosted program is told of, for Win32Process::setCpuProfile,
 * setWindowsVersion and setMemoryProfile, the emulated memory sized by
 * x86::memorySizeFor, and DirectX::useCard with the card's video filter. A host leaves those calls out
 * for the defaults, so CPUID, the version calls, the loader, the memory's
 * and DirectX's answers stay as they are without them
 * (docs/common/x86/cpu-profiles.md, windows.md, directx.md).
 */
struct HostedMachine {
    /** The clocks the cpu_mhz setting takes, in whole MHz. */
    ///@{
    static constexpr uint32_t kLowestMhz = 1;
    // Below 4295 MHz the count's low 32 bits take over a second to wrap, as
    // a program timing a second with them alone needs.
    static constexpr uint32_t kHighestMhz = 4000;
    ///@}

    const x86::CpuProfile *cpu = nullptr;         // null: no profile, so CPUID's default and no processor key
    uint32_t cpuMhz = 0;                          // 0: the profile's own clock, or 1000 without one
    const x86::WindowsVersion *windows = nullptr; // null: no version, so Windows XP's numbers and Loader{}
    const x86::MemoryProfile *memory = nullptr;   // null: no profile, so 256 MB and the host's own memory size
    const x86::GraphicsCard *card = nullptr;      // null: DirectX's generic card
    bool videoFilter = false;                     // DirectX::videoFilter: the card's, where it has one
    int voodooDevice = 0;                      // DirectX::offerVoodoo's board: 0 none, 1 a Voodoo Graphics, 2 a Voodoo2
    const x86::SoundCard *soundCard = nullptr; // null: DirectSound's generic card
    bool headphones = false;                   // 3D sound placed for headphones (sound_3d)
    bool operator==(const HostedMachine &) const = default;
};

/** How a host's RDTSC counts, which decides what the clock reaches. */
enum class TimeStampCount {
    kByClock,        // Win32Process::timeStampFromClock: so many a millisecond of the program's clock
    kByInstructions, // the instructions run, whatever the clock: only the registry's ~MHz follows it
};

/**
 * The cpu_mhz setting's clock in `value`, surrounding spaces aside.
 * @return 0, the default, unless it's a whole number of MHz in the range HostedMachine gives.
 */
inline uint32_t hostedMachineMhz(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
        value.remove_prefix(1);
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t'))
        value.remove_suffix(1);
    uint32_t mhz = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), mhz);
    if (value.empty() || error != std::errc() || end != value.data() + value.size() ||
        mhz < HostedMachine::kLowestMhz || mhz > HostedMachine::kHighestMhz)
        return 0;
    return mhz;
}

/** What a game's settings (GameTarget::settings) ask of the machine; a value it doesn't take is the default. */
inline HostedMachine hostedMachine(const std::map<std::string, std::string> &settings) {
    auto value = [&](const char *key) {
        const auto it = settings.find(key);
        return it == settings.end() ? std::string_view() : std::string_view(it->second);
    };
    HostedMachine machine;
    machine.cpu = x86::findCpuProfile(value(settings::kCpu));
    machine.cpuMhz = hostedMachineMhz(value(settings::kCpuMhz));
    machine.windows = x86::findWindowsVersion(value(settings::kWindowsVersion));
    machine.memory = x86::findMemoryProfile(value(settings::kMemory));
    machine.card = x86::findGraphicsCard(value(settings::kGraphicsCard));
    machine.videoFilter = value(settings::kCardVideoFilter) == "on";
    machine.voodooDevice = value(settings::kVoodooDevice) == "voodoo1"   ? 1
                           : value(settings::kVoodooDevice) == "voodoo2" ? 2
                                                                         : 0;
    machine.soundCard = x86::findSoundCard(value(settings::kSoundCard));
    machine.headphones = value(settings::kSound3d) == "headphones";
    return machine;
}

/** Tells `directX` of the machine's graphics card and of the Voodoo beside it, if it has one. */
inline void useHostedCards(x86::DirectX &directX, const HostedMachine &machine) {
    directX.useCard(machine.card, machine.videoFilter);
    if (machine.voodooDevice == 1)
        directX.offerVoodoo(glide::voodoo1Board());
    if (machine.voodooDevice == 2) {
        // 12 MB, as voodooDeviceCard lists it: 4 of frame buffer, 4 to each texture unit.
        glide::Board board = glide::voodoo2Board();
        board.frameBufferMemory = 4u << 20;
        board.tmuMemory = 4u << 20;
        directX.offerVoodoo(board);
    }
}

/**
 * Tells `directSound` and `a3d`, where the program has them, of the
 * machine's sound card and whether its 3D sound is for headphones.
 */
inline void useHostedSound(x86::DirectSound *directSound, const HostedMachine &machine, x86::A3d *a3d = nullptr) {
    if (directSound) {
        directSound->useCard(machine.soundCard);
        directSound->useHeadphones(machine.headphones);
    }
    if (a3d)
        a3d->headphones = machine.headphones;
}

/**
 * The launcher's rows for the machine, for MetaEngine::engineOptions: the
 * processor, its clock (a line typed in), the release of Windows, the
 * memory, the graphics card and its video filter, each first with Reluva's
 * usual. Their tooltips say what `count` lets the clock reach.
 */
inline std::vector<GameOption> hostedMachineOptions(TimeStampCount count) {
    const bool byClock = count == TimeStampCount::kByClock;
    GameOption cpu;
    cpu.key = settings::kCpu;
    cpu.label = "Processor";
    cpu.tooltip = std::string("The processor the game is told it runs on: what its CPUID instruction answers, what "
                              "Windows says of it, and the clock ") +
                  (byClock ? "its time stamp counter (RDTSC) counts at" : "Windows gives it") +
                  ", the processor's own unless Processor Clock gives another. Each is reported with only the "
                  "features Reluva's processor runs. Reluva's Usual answers CPUID as a Pentium (family 5, model 4) "
                  "without MMX" +
                  (byClock ? ", at 1000 MHz" : "") +
                  ", and puts no processor in Windows' registry. How the game plays with any other hasn't been "
                  "tried.";
    cpu.choices = {{std::string(x86::kLegacyCpu), "Reluva's Usual"}};
    for (const x86::CpuProfile &profile : x86::cpuProfiles()) {
        cpu.choices.emplace_back(profile.id, std::string(profile.name) + " (" + std::to_string(profile.mhz) + " MHz)");
        std::string features;
        for (const auto &[bit, name] : {std::pair{x86::kCpuidFpu, "FPU"}, std::pair{x86::kCpuidTsc, "TSC"},
                                        std::pair{x86::kCpuidCx8, "CMPXCHG8B"}, std::pair{x86::kCpuidCmov, "CMOV"},
                                        std::pair{x86::kCpuidMmx, "MMX"}})
            if (profile.features() & bit)
                features += std::string(features.empty() ? "" : ", ") + name;
        cpu.choiceTooltips[std::string(profile.id)] =
            profile.vendor() + ", family " + std::to_string(profile.family()) + ", model " +
            std::to_string(profile.model()) + ", stepping " + std::to_string(profile.stepping()) + ", at " +
            std::to_string(profile.mhz) + " MHz unless Processor Clock gives another. CPUID reports " + features + ".";
    }
    GameOption mhz;
    mhz.key = settings::kCpuMhz;
    mhz.label = "Processor Clock (MHz)";
    mhz.text = true;
    const std::string range =
        std::to_string(HostedMachine::kLowestMhz) + " to " + std::to_string(HostedMachine::kHighestMhz);
    mhz.tooltip =
        byClock ? "The clock the processor runs at, in whole MHz, " + range +
                      ": how fast its time stamp counter (RDTSC) counts, by which games measure its speed, and, with "
                      "a Processor chosen, the clock Windows gives it. 0, or empty where the level above sets none: "
                      "the Processor's own, or 1000 with Reluva's Usual. How the game plays at another hasn't been "
                      "tried."
                : "The clock Windows gives the Processor chosen, in whole MHz, " + range +
                      "; 0, or empty where the level above sets none, its own. With Reluva's Usual it changes "
                      "nothing. This game's time stamp counter (RDTSC) counts the instructions run, whatever the "
                      "clock. How the game plays at another hasn't been tried.";
    if (!byClock)
        mhz.requirement = GameOption::Requirement{
            settings::kCpu,
            std::string(x86::kLegacyCpu),
            {std::string(x86::kLegacyCpu)},
            "with Reluva's Usual processor, the clock reaches nothing: this game's time stamp counter counts "
            "instructions, and Windows names no processor to give it to. Choose a Processor first."};
    GameOption windows;
    windows.key = settings::kWindowsVersion;
    windows.label = "Windows Version";
    windows.tooltip =
        "The release of Windows the game is told it runs on: what GetVersion, GetVersionEx and "
        "VerifyVersionInfo answer, what the Visual C++ .NET runtimes' version variables say, and how "
        "modules are loaded: a program's thread storage (TLS) set up as Windows 95 to Me or NT did "
        "it, and under NT's releases its TLS callbacks run, its DLLs told of each thread's start and "
        "end, and a last error kept for each thread. The registry has the release's values, and the "
        "environment and the shell's folders are the release's, though Windows' own folder is "
        "C:\\WINDOWS under every one. Reluva's Usual gives Windows XP's numbers with neither loader, an empty environment and no such values. How the "
        "game plays with any other hasn't been tried.";
    windows.choices = {{std::string(x86::kLegacyWindows), "Reluva's Usual"}};
    for (const x86::WindowsVersion &version : x86::windowsVersions())
        windows.choices.emplace_back(version.id, version.name);
    GameOption memory;
    memory.key = settings::kMemory;
    memory.label = "Memory";
    memory.tooltip = "The memory the game is told the machine has: what GlobalMemoryStatus and GlobalMemoryStatusEx "
                     "report, with a page file half as large again and the 2 GB of addresses a program has. With one "
                     "chosen, the game has those 2 GB to reserve and commit in, only what it uses taking this "
                     "computer's memory, VirtualQuery tells which pages are reserved and which committed, and its "
                     "threads' stacks are as large as it asks. Reluva's Usual reports 256 MB with as much free as the "
                     "game's memory has. How the game plays with any other hasn't been tried.";
    memory.choices = {{std::string(x86::kLegacyMemory), "Reluva's Usual"}};
    for (const x86::MemoryProfile &profile : x86::memoryProfiles())
        memory.choices.emplace_back(profile.id, profile.name);
    GameOption card;
    card.key = settings::kGraphicsCard;
    card.label = "Graphics Card";
    card.tooltip =
        "The graphics card the game is told it has, for its Direct3D: the name and PCI ids DirectDraw and "
        "Direct3D 8 give, its video memory, its largest textures, the texture formats it takes, how many "
        "textures it draws at once, and, for 3dfx's, that it draws only in 16 bits, with no stencil and "
        "no transform and lighting of its own; Direct3D then refuses what the card couldn't do. What's "
        "drawn is drawn as before, and shown so unless the Card's Video Filter says. Reluva's Usual is a card of 32 MB that takes everything Reluva draws. "
        "How the game plays with any other hasn't been tried.";
    card.choices = {{std::string(x86::kLegacyCard), "Reluva's Usual"}};
    for (const x86::GraphicsCard &profile : x86::graphicsCards())
        card.choices.emplace_back(profile.id, profile.name);
    GameOption filter;
    filter.key = settings::kCardVideoFilter;
    filter.label = "Card's Video Filter";
    filter.tooltip =
        "With a Graphics Card of 3dfx's chosen, the game's 16-bit frames shown as that card's video "
        "output scanned them out: the dither it drew with taken back out, then each pixel averaged with "
        "its neighbours short of an edge, so dithered shading looks smooth, a little softer. It's Reluva's "
        "reading of 3dfx's documents, not a copy of a card's picture. Off, each frame is shown as drawn. "
        "How each game looks with it hasn't been tried.";
    filter.choices = {{"off", "Off"}, {"on", "On"}};
    filter.requirement = GameOption::Requirement{settings::kGraphicsCard,
                                                 std::string(x86::kLegacyCard),
                                                 {std::string(x86::kLegacyCard)},
                                                 "Reluva's Usual card has no video filter. Choose a Graphics Card "
                                                 "first."};
    GameOption voodoo;
    voodoo.key = settings::kVoodooDevice;
    voodoo.label = "Voodoo as Second Device";
    voodoo.tooltip =
        "A 3dfx Voodoo Graphics or Voodoo2 beside the graphics card, as a second device in DirectDraw's "
        "list, as 3dfx's own DirectX driver added one. A game that lets its player choose a device offers it; "
        "chosen, the game is told of that card, in 16-bit modes alone, and its Direct3D is drawn as the "
        "Voodoo's pixel pipeline draws, where the pipeline can draw it. Reluva's reading of 3dfx's documents, "
        "not a copy of a card's picture. How each game plays with it hasn't been tried.";
    voodoo.choices = {{"none", "None"}, {"voodoo1", "Voodoo Graphics"}, {"voodoo2", "Voodoo2"}};
    GameOption sound;
    sound.key = settings::kSoundCard;
    sound.label = "Sound Card";
    sound.tooltip =
        "The sound card the game is told it has, for its DirectSound: the rates it gives, how many sounds it "
        "mixes and places in 3D itself, and whether it has Creative's EAX or Aureal's A3D. A game may choose "
        "its 3D sound, or its effects, by them. Every sound is still mixed by Reluva, and heard as before. "
        "Reluva's Usual has EAX, and mixes in software. How the game plays with any other hasn't been tried.";
    sound.choices = {{std::string(x86::kGenericSoundCard), "Reluva's Usual"}};
    for (const x86::SoundCard &profile : x86::soundCards())
        sound.choices.emplace_back(profile.id, profile.name);
    // Only for finding out how a game takes another machine: what it's played on is Reluva's usual.
    cpu.advanced = mhz.advanced = windows.advanced = memory.advanced = card.advanced = filter.advanced =
        voodoo.advanced = sound.advanced = true;
    GameOption sound3d;
    sound3d.key = settings::kSound3d;
    sound3d.label = "3D Sound For";
    sound3d.tooltip =
        "How the game's sounds placed in 3D, by its DirectSound or Aureal's A3D, are heard. On Speakers, "
        "panned between the two. On Headphones, each ear hears a sound as a head would bring it: later and "
        "duller the farther round the head it is, by Brown and Duda's model of a head, not a recording of "
        "one. Leave Surround off with it. How each game sounds with it hasn't been tried.";
    sound3d.choices = {{"speakers", "Speakers"}, {"headphones", "Headphones"}};
    return {cpu, mhz, windows, memory, card, filter, voodoo, sound, sound3d};
}

/**
 * Takes a tool's -cpu ID, -mhz N, -windows ID, -ram ID (the memory), -card ID,
 * -video-filter on|off, -voodoo none|voodoo1|voodoo2, -sound-card ID or
 * -sound-3d speakers|headphones, at
 * `argv[a]`, into `machine`, as the settings would give it, moving `a`
 * onto its value.
 * @return False if `argv[a]` is none of them. True if it is, with `error`
 *         set if its value is missing or one the setting doesn't take.
 */
inline bool hostedMachineArgument(int argc, char **argv, int &a, HostedMachine &machine, std::string &error) {
    const std::string arg = argv[a];
    if (arg != "-cpu" && arg != "-mhz" && arg != "-windows" && arg != "-ram" && arg != "-card" &&
        arg != "-video-filter" && arg != "-voodoo" && arg != "-sound-card" && arg != "-sound-3d")
        return false;
    if (a + 1 >= argc) {
        error = arg + ": needs a value";
        return true;
    }
    const std::string value = argv[++a];
    std::string known;
    if (arg == "-cpu") {
        machine.cpu = x86::findCpuProfile(value);
        if (machine.cpu || value == x86::kLegacyCpu)
            return true;
        known = std::string(x86::kLegacyCpu);
        for (const x86::CpuProfile &profile : x86::cpuProfiles())
            known += ", " + std::string(profile.id);
    } else if (arg == "-windows") {
        machine.windows = x86::findWindowsVersion(value);
        if (machine.windows || value == x86::kLegacyWindows)
            return true;
        known = std::string(x86::kLegacyWindows);
        for (const x86::WindowsVersion &version : x86::windowsVersions())
            known += ", " + std::string(version.id);
    } else if (arg == "-card") {
        machine.card = x86::findGraphicsCard(value);
        if (machine.card || value == x86::kLegacyCard)
            return true;
        known = std::string(x86::kLegacyCard);
        for (const x86::GraphicsCard &card : x86::graphicsCards())
            known += ", " + std::string(card.id);
    } else if (arg == "-sound-card") {
        machine.soundCard = x86::findSoundCard(value);
        if (machine.soundCard || value == x86::kGenericSoundCard)
            return true;
        known = std::string(x86::kGenericSoundCard);
        for (const x86::SoundCard &card : x86::soundCards())
            known += ", " + std::string(card.id);
    } else if (arg == "-sound-3d") {
        machine.headphones = value == "headphones";
        if (value == "headphones" || value == "speakers")
            return true;
        known = "speakers, headphones";
    } else if (arg == "-video-filter") {
        machine.videoFilter = value == "on";
        if (value == "on" || value == "off")
            return true;
        known = "on, off";
    } else if (arg == "-voodoo") {
        machine.voodooDevice = value == "voodoo1" ? 1 : value == "voodoo2" ? 2 : 0;
        if (machine.voodooDevice || value == "none")
            return true;
        known = "none, voodoo1, voodoo2";
    } else if (arg == "-ram") {
        machine.memory = x86::findMemoryProfile(value);
        if (machine.memory || value == x86::kLegacyMemory)
            return true;
        known = std::string(x86::kLegacyMemory);
        for (const x86::MemoryProfile &profile : x86::memoryProfiles())
            known += ", " + std::string(profile.id);
    } else {
        machine.cpuMhz = hostedMachineMhz(value);
        if (machine.cpuMhz)
            return true;
        known = "whole MHz, " + std::to_string(HostedMachine::kLowestMhz) + " to " +
                std::to_string(HostedMachine::kHighestMhz);
    }
    error = arg + ": " + known + "; not " + value;
    return true;
}

} // namespace reluva
