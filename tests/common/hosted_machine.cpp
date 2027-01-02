// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The machine a hosted game is told of, as the launcher offers it and a
// game's settings ask for it (src/engines/hosted_machine.h): the rows, each
// first with Reluva's usual; the settings read back, anything they don't
// take as the default, and a game's clock over its engine's; and a tool's
// arguments for them.

#include "common/config.h"
#include "engines/hosted_machine.h"
#include "tests/support/test.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Settings = std::map<std::string, std::string>;

// Unset, set to the rows' defaults, or to what they don't take: the
// defaults, for which a host makes neither call.
void testDefaults() {
    CHECK(hostedMachine({}) == HostedMachine{});
    Settings defaults;
    for (const GameOption &row : hostedMachineOptions(TimeStampCount::kByClock))
        defaults[row.key] = row.text ? std::string() : row.choices.front().first;
    CHECK(defaults.size() == 9 && hostedMachine(defaults) == HostedMachine{});
    CHECK(hostedMachine({{"cpu", "legacy"},
                         {"cpu_mhz", ""},
                         {"windows_version", "legacy"},
                         {"memory", "legacy"},
                         {"graphics_card", "legacy"},
                         {"card_video_filter", "off"},
                         {"voodoo_device", "none"},
                         {"sound_card", "generic"},
                         {"sound_3d", "speakers"}}) == HostedMachine{});
    // The filter only as "on" says.
    for (const char *other : {"", "On", "game", "1"})
        CHECK(!hostedMachine({{"card_video_filter", other}}).videoFilter);
    CHECK(hostedMachine({{"card_video_filter", "on"}}).videoFilter);
    // Ids are exact: another case, a space, a processor or Windows not offered.
    for (const char *unknown : {"", "Pentium", "pentium ", "pentium-5", "athlon-64", "xp", "98"})
        CHECK(!hostedMachine({{"cpu", unknown}}).cpu);
    for (const char *unknown : {"", "XP", " xp", "vista", "7", "pentium"})
        CHECK(!hostedMachine({{"windows_version", unknown}}).windows);
    for (const char *unknown : {"", "64", "64MB", "64 MB", "4gb", "xp"})
        CHECK(!hostedMachine({{"memory", unknown}}).memory);
    for (const char *unknown : {"", "Voodoo3", "voodoo3 ", "voodoo2", "voodoo5", "geforce"})
        CHECK(!hostedMachine({{"graphics_card", unknown}}).card);
    for (const char *unknown : {"", "Live", "live ", "sb", "awe64", "legacy"})
        CHECK(!hostedMachine({{"sound_card", unknown}}).soundCard);
    // Headphones only as "headphones" says.
    for (const char *other : {"", "Headphones", "headphone", "on", "binaural"})
        CHECK(!hostedMachine({{"sound_3d", other}}).headphones);
    CHECK(hostedMachine({{"sound_3d", "headphones"}}).headphones);
}

void testClock() {
    CHECK(hostedMachineMhz("200") == 200);
    CHECK(hostedMachineMhz(" 300\t") == 300);
    CHECK(hostedMachineMhz("1") == HostedMachine::kLowestMhz);
    CHECK(hostedMachineMhz("4000") == HostedMachine::kHighestMhz);
    for (const char *bad : {"", " ", "0", "4001", "-200", "+200", "200 MHz", "200MHz", "2e2", "0x100", "two hundred",
                            "1.5", "99999999999", "4294967496"})
        if (hostedMachineMhz(bad) != 0)
            test::fail(std::string("\"") + bad + "\" reads as " + std::to_string(hostedMachineMhz(bad)) + " MHz");
    CHECK(hostedMachine({{"cpu_mhz", "233"}}).cpuMhz == 233);
    CHECK(hostedMachine({{"cpu_mhz", "fast"}}).cpuMhz == 0);
}

// A game's empty field is unset, so it takes a clock set for all its
// engine's games; a 0 of its own gives the default over it, as the clock's
// tooltips say.
void testClockOverEngine() {
    Config config;
    config.set("game", "engine", "sith");
    config.set(Config::engineSection("sith"), settings::kCpuMhz, "300");
    CHECK(hostedMachine(config.settingsFor("game")).cpuMhz == 300);
    config.set("game", settings::kCpuMhz, "0");
    CHECK(hostedMachine(config.settingsFor("game")).cpuMhz == 0);
    config.unset("game", settings::kCpuMhz);
    CHECK(hostedMachine(config.settingsFor("game")).cpuMhz == 300);
    for (const GameOption &row :
         {hostedMachineOptions(TimeStampCount::kByClock)[1], hostedMachineOptions(TimeStampCount::kByInstructions)[1]})
        if (row.tooltip.find("0, or empty where the level above sets none") == std::string::npos)
            test::fail("the clock's tooltip doesn't say how to give the default over an engine's clock");
}

// Each choice offered reads back as what it names, and the other settings
// keep to theirs.
void testRows() {
    const std::vector<GameOption> rows = hostedMachineOptions(TimeStampCount::kByClock);
    CHECK(rows.size() == 9);
    if (rows.size() != 9)
        return;
    // Not advanced: it's how the player listens, not the machine the game is told of.
    const GameOption &sound3d = rows[8];
    CHECK(sound3d.key == settings::kSound3d && sound3d.label == "3D Sound For" && !sound3d.advanced);
    CHECK(sound3d.choices.size() == 2 && sound3d.choices.front().first == "speakers");
    CHECK(hostedMachine({{"sound_3d", sound3d.choices[1].first}}).headphones);
    const GameOption &sound = rows[7];
    CHECK(sound.key == settings::kSoundCard && sound.label == "Sound Card" && !sound.text);
    CHECK(sound.choices.size() == x86::soundCards().size() + 1);
    CHECK(sound.choices.front() == (std::pair<std::string, std::string>{"generic", "Reluva's Usual"}));
    for (const auto &[id, name] : sound.choices)
        CHECK(id == "generic" ? !hostedMachine({{"sound_card", id}}).soundCard
                              : hostedMachine({{"sound_card", id}}).soundCard->name == name);
    const GameOption &cpu = rows[0];
    const GameOption &mhz = rows[1];
    const GameOption &windows = rows[2];
    const GameOption &memory = rows[3];
    const GameOption &card = rows[4];
    CHECK(card.key == settings::kGraphicsCard && card.label == "Graphics Card" && !card.text);
    CHECK(card.choices.size() == x86::graphicsCards().size() + 1);
    CHECK(card.choices.front() == (std::pair<std::string, std::string>{"legacy", "Reluva's Usual"}));
    for (size_t i = 1; i < card.choices.size() && i <= x86::graphicsCards().size(); ++i) {
        const x86::GraphicsCard &profile = x86::graphicsCards()[i - 1];
        CHECK(card.choices[i] ==
              (std::pair<std::string, std::string>{std::string(profile.id), std::string(profile.name)}));
        const HostedMachine read = hostedMachine({{"graphics_card", card.choices[i].first}});
        CHECK(read.card == &profile && !read.cpu && !read.windows && !read.memory && read.cpuMhz == 0);
    }
    CHECK(cpu.key == settings::kCpu && cpu.label == "Processor" && !cpu.text);
    CHECK(mhz.key == settings::kCpuMhz && mhz.label == "Processor Clock (MHz)" && mhz.text && mhz.choices.empty());
    CHECK(windows.key == settings::kWindowsVersion && windows.label == "Windows Version" && !windows.text);
    CHECK(memory.key == settings::kMemory && memory.label == "Memory" && !memory.text);
    CHECK(memory.choices.size() == x86::memoryProfiles().size() + 1);
    CHECK(memory.choices.front() == (std::pair<std::string, std::string>{"legacy", "Reluva's Usual"}));
    for (size_t i = 1; i < memory.choices.size() && i <= x86::memoryProfiles().size(); ++i) {
        const x86::MemoryProfile &profile = x86::memoryProfiles()[i - 1];
        CHECK(memory.choices[i] ==
              (std::pair<std::string, std::string>{std::string(profile.id), std::string(profile.name)}));
        const HostedMachine read = hostedMachine({{"memory", memory.choices[i].first}});
        CHECK(read.memory == &profile && !read.cpu && !read.windows && read.cpuMhz == 0);
    }
    CHECK(memory.choices[3].second == "64 MB" && memory.choices.back().second == "3 GB");
    CHECK(cpu.choices.size() == x86::cpuProfiles().size() + 1);
    CHECK(windows.choices.size() == x86::windowsVersions().size() + 1);
    CHECK(cpu.choices.front() == (std::pair<std::string, std::string>{"legacy", "Reluva's Usual"}));
    CHECK(windows.choices.front() == (std::pair<std::string, std::string>{"legacy", "Reluva's Usual"}));
    for (size_t i = 1; i < cpu.choices.size() && i <= x86::cpuProfiles().size(); ++i) {
        const x86::CpuProfile &profile = x86::cpuProfiles()[i - 1];
        CHECK(cpu.choices[i].first == profile.id);
        const HostedMachine read = hostedMachine({{"cpu", cpu.choices[i].first}});
        CHECK(read.cpu == &profile && read.cpuMhz == 0 && !read.windows && !read.memory);
    }
    CHECK(cpu.choices[2].second == "Pentium MMX (200 MHz)");
    CHECK(cpu.choices.back().second == "AMD Athlon XP (1533 MHz)");
    for (size_t i = 1; i < windows.choices.size() && i <= x86::windowsVersions().size(); ++i) {
        const x86::WindowsVersion &version = x86::windowsVersions()[i - 1];
        CHECK(windows.choices[i] ==
              (std::pair<std::string, std::string>{std::string(version.id), std::string(version.name)}));
        const HostedMachine read = hostedMachine({{"windows_version", windows.choices[i].first}});
        CHECK(read.windows == &version && !read.cpu && read.cpuMhz == 0);
    }
    const HostedMachine all = hostedMachine({{"cpu", "k6"}, {"cpu_mhz", "300"}, {"windows_version", "98se"}});
    CHECK(all.cpu == x86::findCpuProfile("k6") && all.cpuMhz == 300 && all.windows == x86::findWindowsVersion("98se"));
    // The Voodoo beside the card: none unless a board is named rightly.
    const GameOption &voodoo = rows[6];
    CHECK(voodoo.key == settings::kVoodooDevice && voodoo.label == "Voodoo as Second Device" && !voodoo.text);
    CHECK(voodoo.choices.size() == 3 && voodoo.choices.front().first == "none");
    CHECK(hostedMachine({{"voodoo_device", "voodoo1"}}).voodooDevice == 1);
    CHECK(hostedMachine({{"voodoo_device", "voodoo2"}}).voodooDevice == 2);
    for (const char *other : {"", "none", "Voodoo2", "voodoo3"})
        CHECK(hostedMachine({{"voodoo_device", other}}).voodooDevice == 0);
}

// The keys, labels and choices are the same for either count, so every
// engine offers the same rows; the tooltips say what the clock reaches.
void testCounts() {
    const std::vector<GameOption> clock = hostedMachineOptions(TimeStampCount::kByClock);
    const std::vector<GameOption> instructions = hostedMachineOptions(TimeStampCount::kByInstructions);
    CHECK(clock.size() == instructions.size());
    for (size_t i = 0; i < clock.size() && i < instructions.size(); ++i) {
        CHECK(clock[i].key == instructions[i].key && clock[i].label == instructions[i].label);
        CHECK(clock[i].choices == instructions[i].choices && clock[i].text == instructions[i].text);
        for (const GameOption *row : {&clock[i], &instructions[i]})
            if (row->tooltip.find("hasn't been tried") == std::string::npos)
                test::fail(row->label + "'s tooltip doesn't say it's untried");
    }
    if (clock.size() == 6 && instructions.size() == 6) {
        CHECK(clock[4].tooltip == instructions[4].tooltip && clock[5].tooltip == instructions[5].tooltip);
        CHECK(clock[1].tooltip.find("RDTSC") != std::string::npos);
        CHECK(instructions[1].tooltip.find("counts the instructions run") != std::string::npos);
        CHECK(clock[0].tooltip != instructions[0].tooltip && clock[1].tooltip != instructions[1].tooltip);
        CHECK(clock[2].tooltip == instructions[2].tooltip && clock[3].tooltip == instructions[3].tooltip);
        for (const char *said : {"GlobalMemoryStatus", "2 GB", "reserved", "stacks", "256 MB"})
            if (clock[3].tooltip.find(said) == std::string::npos)
                test::fail(std::string("the Memory tooltip doesn't say ") + said);
        // What the version reaches besides its calls, what NT's loader does past TLS, and Usual's lack of either.
        for (const char *said : {"runtimes' version variables", "TLS callbacks", "each thread's start and end",
                                 "a last error kept for each thread", "with neither loader"})
            if (clock[2].tooltip.find(said) == std::string::npos)
                test::fail(std::string("the Windows Version tooltip doesn't say ") + said);
    }
}

// Under Advanced, each processor with what CPUID reports of it, and the
// clock drawn off with Reluva's usual processor only where it would reach
// nothing.
void testLauncherFields() {
    for (const TimeStampCount count : {TimeStampCount::kByClock, TimeStampCount::kByInstructions}) {
        const std::vector<GameOption> rows = hostedMachineOptions(count);
        CHECK(rows.size() == 9);
        if (rows.size() != 9)
            return;
        // The machine's advanced; the headphones' row last, not.
        for (const GameOption &row : rows)
            CHECK(row.advanced == (row.key != settings::kSound3d) && !row.slider);
        CHECK(rows[0].choiceTooltips.size() == x86::cpuProfiles().size() && !rows[0].choiceTooltips.count("legacy"));
        CHECK(rows[2].choiceTooltips.empty() && !rows[0].requirement && !rows[2].requirement);
        CHECK(rows[3].choiceTooltips.empty() && !rows[3].requirement);
        CHECK(rows[4].choiceTooltips.empty() && !rows[4].requirement);
        // The filter drawn off without a card, which alone has one.
        const GameOption &filter = rows[5];
        CHECK(filter.key == settings::kCardVideoFilter && filter.label == "Card's Video Filter");
        CHECK(filter.choices == (std::vector<std::pair<std::string, std::string>>{{"off", "Off"}, {"on", "On"}}));
        CHECK(filter.requirement.has_value());
        if (filter.requirement) {
            const GameOption::Requirement &r = *filter.requirement;
            CHECK(r.key == settings::kGraphicsCard && r.whenUnset == "legacy");
            CHECK(r.offWhen == std::vector<std::string>{"legacy"} && !r.reason.empty());
        }
        const bool byClock = count == TimeStampCount::kByClock;
        CHECK(rows[1].requirement.has_value() == !byClock);
        if (rows[1].requirement) {
            const GameOption::Requirement &r = *rows[1].requirement;
            CHECK(r.key == settings::kCpu && r.whenUnset == "legacy");
            CHECK(r.offWhen == std::vector<std::string>{"legacy"} && !r.reason.empty());
        }
    }
    const std::map<std::string, std::string> tips = hostedMachineOptions(TimeStampCount::kByClock)[0].choiceTooltips;
    CHECK(tips.at("pentium-mmx") == "GenuineIntel, family 5, model 4, stepping 3, at 200 MHz unless Processor Clock "
                                    "gives another. CPUID reports FPU, TSC, CMPXCHG8B, MMX.");
    CHECK(tips.at("pentium") == "GenuineIntel, family 5, model 2, stepping 12, at 133 MHz unless Processor Clock "
                                "gives another. CPUID reports FPU, TSC, CMPXCHG8B.");
    CHECK(tips.at("k6").rfind("AuthenticAMD, family 5, model 6,", 0) == 0);
    CHECK(tips.at("pentium-ii").find("CMOV, MMX") != std::string::npos);
}

// A tool's -cpu, -mhz, -windows, -ram, -card, -video-filter, -sound-card and
// -sound-3d, from the argument before the value.
void testArguments() {
    auto take = [](std::vector<std::string> words, HostedMachine &machine, std::string &error, int &at) {
        std::vector<char *> argv;
        for (std::string &w : words)
            argv.push_back(w.data());
        at = 0;
        error.clear();
        return hostedMachineArgument(int(argv.size()), argv.data(), at, machine, error);
    };
    HostedMachine machine;
    std::string error;
    int at = 0;
    CHECK(take({"-cpu", "k6"}, machine, error, at) && error.empty() && at == 1);
    CHECK(machine.cpu == x86::findCpuProfile("k6"));
    CHECK(take({"-mhz", "350"}, machine, error, at) && error.empty() && machine.cpuMhz == 350);
    CHECK(take({"-windows", "nt4sp6"}, machine, error, at) && error.empty());
    CHECK(machine.windows == x86::findWindowsVersion("nt4sp6") && machine.cpu == x86::findCpuProfile("k6"));
    CHECK(take({"-cpu", "legacy"}, machine, error, at) && error.empty() && !machine.cpu);
    CHECK(take({"-windows", "legacy"}, machine, error, at) && error.empty() && !machine.windows);
    CHECK(take({"-ram", "128mb"}, machine, error, at) && error.empty() && at == 1);
    CHECK(machine.memory == x86::findMemoryProfile("128mb"));
    CHECK(take({"-ram", "legacy"}, machine, error, at) && error.empty() && !machine.memory);
    CHECK(take({"-ram", "128"}, machine, error, at) && error.find("512mb") != std::string::npos);
    CHECK(take({"-card", "voodoo3"}, machine, error, at) && error.empty() && at == 1);
    CHECK(machine.card == x86::findGraphicsCard("voodoo3"));
    CHECK(take({"-card", "legacy"}, machine, error, at) && error.empty() && !machine.card);
    CHECK(take({"-card", "voodoo2"}, machine, error, at) && error.find("banshee") != std::string::npos);
    CHECK(take({"-video-filter", "on"}, machine, error, at) && error.empty() && at == 1 && machine.videoFilter);
    CHECK(take({"-video-filter", "off"}, machine, error, at) && error.empty() && !machine.videoFilter);
    CHECK(take({"-video-filter", "yes"}, machine, error, at) && error.find("on, off") != std::string::npos);
    CHECK(take({"-sound-card", "live"}, machine, error, at) && error.empty() && at == 1);
    CHECK(machine.soundCard == x86::findSoundCard("live"));
    CHECK(take({"-sound-card", "generic"}, machine, error, at) && error.empty() && !machine.soundCard);
    CHECK(take({"-sound-card", "awe64"}, machine, error, at) && error.find("vortex2") != std::string::npos);
    CHECK(take({"-sound-3d", "headphones"}, machine, error, at) && error.empty() && machine.headphones);
    CHECK(take({"-sound-3d", "speakers"}, machine, error, at) && error.empty() && !machine.headphones);
    CHECK(take({"-sound-3d", "on"}, machine, error, at) && error.find("speakers, headphones") != std::string::npos);
    // A value it doesn't take says what it takes.
    CHECK(take({"-cpu", "486"}, machine, error, at) && error.find("pentium-mmx") != std::string::npos &&
          error.find("486") != std::string::npos);
    CHECK(take({"-windows", "vista"}, machine, error, at) && error.find("98se") != std::string::npos);
    CHECK(take({"-mhz", "0"}, machine, error, at) && error.find("1 to 4000") != std::string::npos);
    CHECK(take({"-mhz"}, machine, error, at) && !error.empty() && at == 0);
    // Not one of them, LEGO Island's tool's -memory among them: nothing taken.
    CHECK(!take({"-memory", "64"}, machine, error, at) && error.empty() && at == 0);
}

} // namespace

static const test::Suite
    kSuite("common.unit.hosted_machine",
           {{"defaults", [](const std::filesystem::path &) { testDefaults(); }},
            {"the clock", [](const std::filesystem::path &) { testClock(); }},
            {"a clock over the engine's", [](const std::filesystem::path &) { testClockOverEngine(); }},
            {"the rows", [](const std::filesystem::path &) { testRows(); }},
            {"either count", [](const std::filesystem::path &) { testCounts(); }},
            {"a tool's arguments", [](const std::filesystem::path &) { testArguments(); }},
            {"the launcher's fields", [](const std::filesystem::path &) { testLauncherFields(); }}});
