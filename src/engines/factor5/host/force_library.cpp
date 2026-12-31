// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/force_library.h"

#include "common/stream.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/factor5/formats/force_effects.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::factor5 {

namespace {

constexpr const char *kLibrary = "IFORCE2.dll";
// Where IDirectInputDevice2 has CreateEffect, and any COM object Release,
// in its table of methods.
constexpr uint32_t kCreateEffect = 0x48;
constexpr uint32_t kRelease = 0x8;

// DIEFFECT, DirectX 5's, and its flags (DIEFF_).
constexpr uint32_t kEffectSize = 52;
constexpr uint32_t kByOffset = 2;
constexpr uint32_t kCartesian = 0x10;
constexpr uint32_t kPolar = 0x20;
constexpr uint32_t kEnvelopeSize = 20;
constexpr uint32_t kForever = 0xffffffffu;
constexpr uint32_t kNoTrigger = 0xffffffffu;
constexpr int32_t kFirstButton = 48; // DIJOFS_BUTTON0
constexpr int32_t kFull = 10000;

/** What CreateEffect is given: its effect's GUID, and what DIEFFECT says. */
struct Effect {
    uint32_t guid = 0; // its first part
    uint32_t coordinates = kPolar;
    std::vector<uint32_t> axes = {0, 4}; // X and Y, by their places in the game's data
    std::vector<uint32_t> direction;
    std::vector<uint32_t> envelope; // without its size; or none
    std::vector<uint32_t> specific;
};

// GUID_Sine's and the others', by `Waveform`: sine, square, triangle, and
// the sawtooth up and down.
constexpr uint32_t kWaves[] = {0x13541c23, 0x13541c22, 0x13541c24, 0x13541c25, 0x13541c26};
constexpr uint32_t kConstantForce = 0x13541c20;
constexpr uint32_t kRampForce = 0x13541c21;
constexpr uint32_t kSpring = 0x13541c27;

// The library's own defaults, for a setting the file leaves out.
constexpr int32_t kUsualMagnitude = 5000;
constexpr int32_t kUsualPeriod = 1000000;
constexpr int32_t kUsualFade = 100000;

// IFORCE2.DLL's (0x10003b40): none if it would change nothing.
std::vector<uint32_t> envelopeOf(const ForceDesign &design) {
    const bool forever = design.number("InfiniteDuration") != 0;
    const int32_t level = design.number("Magnitude", kUsualMagnitude);
    const int32_t attackLevel = design.number("AttackLevel");
    const int32_t attackTime = design.number("AttackDuration", kUsualFade);
    const int32_t fadeLevel = design.number("FadeLevel");
    const int32_t fadeTime = design.number("FadeDuration", kUsualFade);
    const bool attacks = attackTime && attackLevel != level;
    const bool fades = fadeTime && fadeLevel != level && !forever;
    if (!attacks && !fades)
        return {};
    return {uint32_t(attackLevel), uint32_t(attackTime), uint32_t(forever ? level : fadeLevel),
            forever ? 0 : uint32_t(fadeTime)};
}

// A spring's pull along one axis (DICONDITION): the second's settings are
// the first's with a 2.
void addCondition(const ForceDesign &design, const std::string &which, std::vector<uint32_t> &out) {
    for (const auto &[setting, usual] : {std::pair{"Offset", 0},
                                         {"PosCoefficient", kFull},
                                         {"NegCoefficient", kFull},
                                         {"PosSaturation", kFull},
                                         {"NegSaturation", kFull},
                                         {"DeadBand", 0}})
        out.push_back(uint32_t(design.number(setting + which, usual)));
}

// The effect a design makes; nothing for one of a kind the game has none of.
std::optional<Effect> effectOf(const ForceDesign &design) {
    Effect effect;
    const int32_t level = design.number("Magnitude", kUsualMagnitude);
    effect.direction = {uint32_t(design.number("Direction")), 0};
    if (design.type == "Spring") {
        const int32_t axes = design.number("Axes"); // 0: X, 1: Y, 2: both
        if (axes < 0 || axes > 2)
            return std::nullopt;
        effect.guid = kSpring;
        effect.coordinates = kCartesian;
        if (axes != 2)
            effect.axes = {axes == 1 ? 4u : 0u};
        effect.direction.assign(effect.axes.size(), uint32_t(kFull));
        addCondition(design, "", effect.specific);
        if (axes == 2)
            addCondition(design, "2", effect.specific);
        return effect;
    }
    effect.envelope = envelopeOf(design);
    if (design.type == "Vector Force") {
        effect.guid = kConstantForce;
        effect.specific = {uint32_t(level)};
    } else if (design.type == "Ramp") {
        const int64_t change = design.number("MagnitudeChange");
        const int64_t start = level - change / 2;
        effect.guid = kRampForce;
        for (const int64_t at : {start, start + change})
            effect.specific.push_back(uint32_t(std::clamp<int64_t>(at, -kFull, kFull)));
    } else if (design.type == "Periodic") {
        const int32_t wave = design.number("Waveform");
        if (wave < 0 || wave >= int32_t(std::size(kWaves)))
            return std::nullopt;
        effect.guid = kWaves[wave];
        effect.specific = {uint32_t(level), uint32_t(design.number("ValueOffset")), uint32_t(design.number("Phase")),
                           uint32_t(design.number("Period", kUsualPeriod))};
    } else {
        return std::nullopt;
    }
    return effect;
}

/** The projects loaded, by the handles the game has for them. */
class ForceLibrary {
public:
    explicit ForceLibrary(x86::Win32Process &process) : _process(process) {}

    // _IFLoadProjectFile(file, device)
    uint32_t load(x86::Cpu &c) {
        std::vector<uint8_t> file;
        Project project;
        project.device = c.arg(1);
        if (!c.valid(project.device, 4) || !readFile(_process.hostPath(c.string(c.arg(0)), false), file) ||
            parseForceProject(file, project.effects))
            return 0;
        const uint32_t handle = _process.memory().alloc(4);
        if (handle)
            _projects[handle] = std::move(project);
        return handle;
    }

    // _IFCreateEffects(project, name, count): the effects, as a list ended by 0.
    uint32_t create(x86::Cpu &c) {
        const auto project = _projects.find(c.arg(0));
        const uint32_t count = c.arg(2);
        if (count && c.valid(count, 4))
            c.write32(count, 0);
        if (project == _projects.end())
            return 0;
        std::vector<uint32_t> made;
        const std::vector<const ForceDesign *> parts = project->second.effects.parts(c.string(c.arg(1)));
        for (const ForceDesign *part : parts)
            if (const uint32_t effect = make(c, project->second.device, *part))
                made.push_back(effect);
        const uint32_t list =
            !made.empty() && made.size() == parts.size() ? _process.memory().alloc(uint32_t(4 * made.size() + 4)) : 0;
        if (!list) {
            for (const uint32_t effect : made)
                release(c, effect);
            return 0;
        }
        for (size_t i = 0; i < made.size(); ++i)
            c.write32(list + uint32_t(4 * i), made[i]);
        c.write32(list + uint32_t(4 * made.size()), 0);
        project->second.lists.push_back(list);
        if (count && c.valid(count, 4))
            c.write32(count, uint32_t(made.size()));
        return list;
    }

    // _IFReleaseEffects(project, effects)
    uint32_t releaseEffects(x86::Cpu &c) {
        const auto project = _projects.find(c.arg(0));
        if (project == _projects.end() || !std::erase(project->second.lists, c.arg(1)))
            return 0;
        releaseList(c, c.arg(1));
        return 1;
    }

    // _IFReleaseProject(project)
    uint32_t releaseProject(x86::Cpu &c) {
        const auto project = _projects.find(c.arg(0));
        if (project == _projects.end())
            return 0;
        for (const uint32_t list : project->second.lists)
            releaseList(c, list);
        _process.memory().free(project->first);
        _projects.erase(project);
        return 1;
    }

private:
    struct Project {
        ForceProject effects;
        uint32_t device = 0; // the game's IDirectInputDevice2
        std::vector<uint32_t> lists;
    };

    // Has the device make an effect; 0 if it doesn't.
    uint32_t make(x86::Cpu &c, uint32_t device, const ForceDesign &design) {
        const std::optional<Effect> effect = effectOf(design);
        if (!effect)
            return 0;
        const int32_t button = design.number("TriggerButton", -1);
        // The GUID and where the effect goes, then DIEFFECT and what it points to.
        constexpr uint32_t kGuidSize = 16;
        constexpr uint32_t kDescribed = kGuidSize + 4;
        const auto bytes = [](const std::vector<uint32_t> &words) { return uint32_t(4 * words.size()); };
        const uint32_t block = _process.memory().alloc(kDescribed + kEffectSize + kEnvelopeSize + bytes(effect->axes) +
                                                       bytes(effect->direction) + bytes(effect->specific));
        if (!block)
            return 0;
        uint32_t end = block + kDescribed + kEffectSize;
        const auto put = [&](const std::vector<uint32_t> &words) {
            const uint32_t at = end;
            for (const uint32_t word : words) {
                c.write32(end, word);
                end += 4;
            }
            return at;
        };
        const uint32_t axes = put(effect->axes);
        const uint32_t direction = put(effect->direction);
        const uint32_t specific = put(effect->specific);
        uint32_t envelope = 0;
        if (!effect->envelope.empty()) {
            envelope = put({kEnvelopeSize});
            put(effect->envelope);
        }
        char guid[48];
        std::snprintf(guid, sizeof guid, "{%08x-8e33-11d0-9ad0-00a0c9a06e35}", effect->guid);
        x86::ComHost::writeGuid(c, block, guid);
        const uint32_t out = block + kGuidSize;
        c.write32(out, 0);
        end = block + kDescribed;
        put({kEffectSize, kByOffset | effect->coordinates,
             design.number("InfiniteDuration") ? kForever : uint32_t(design.number("Duration", -1)), 0,
             uint32_t(design.number("Gain", kFull)), button < 0 ? kNoTrigger : uint32_t(button + kFirstButton),
             uint32_t(design.number("RepeatInterval")), uint32_t(effect->axes.size()), axes, direction, envelope,
             bytes(effect->specific), specific});
        uint32_t failed = 0;
        const Error stopped =
            c.call(c.read32(c.read32(device) + kCreateEffect), {device, block, block + kDescribed, out, 0}, failed);
        const uint32_t made = stopped || failed ? 0 : c.read32(out);
        _process.memory().free(block);
        return made;
    }

    static void release(x86::Cpu &c, uint32_t object) {
        uint32_t left = 0;
        if (Error e = c.call(c.read32(c.read32(object) + kRelease), {object}, left))
            c.abort(e.message);
    }
    void releaseList(x86::Cpu &c, uint32_t list) {
        for (uint32_t at = list; const uint32_t effect = c.read32(at); at += 4)
            release(c, effect);
        _process.memory().free(list);
    }

    x86::Win32Process &_process;
    std::map<uint32_t, Project> _projects;
};

} // namespace

void addForceLibrary(x86::Win32Process &process) {
    const auto library = std::make_shared<ForceLibrary>(process);
    process.provideStdcall(kLibrary, "_IFLoadProjectFile@8", 2, [library](x86::Cpu &c) { return library->load(c); });
    process.provideStdcall(kLibrary, "_IFCreateEffects@12", 3, [library](x86::Cpu &c) { return library->create(c); });
    process.provideStdcall(kLibrary, "_IFReleaseEffects@8", 2,
                           [library](x86::Cpu &c) { return library->releaseEffects(c); });
    process.provideStdcall(kLibrary, "_IFReleaseProject@4", 1,
                           [library](x86::Cpu &c) { return library->releaseProject(c); });
}

} // namespace reluva::factor5
