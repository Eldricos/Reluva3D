// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/game/level_play.h"
#include "engines/unreal/game/candidate_input_keys.h"
#include "common/input_actions.h"

#include "common/fs.h"

#include <optional>
#include <algorithm>
#include <charconv>
#include <cstring>
#include <chrono>
#include <cmath>
#include <utility>

namespace reluva::unreal {

LevelPlay::LevelPlay(const PackageSet &packages, const Package &map)
    : _packages(packages), _map(map), _vm(std::make_unique<Vm>(packages)),
      _level(std::make_unique<ScriptLevel>(*_vm, map)) {
    const char *names[kFieldCount] = {"Location",
                                      "PrePivot",
                                      "Rotation",
                                      "DrawScale",
                                      "DrawType",
                                      "bHidden",
                                      "Mesh",
                                      "Skin",
                                      "Texture",
                                      "MultiSkins",
                                      "AnimSequence",
                                      "AnimFrame",
                                      "AnimRate",
                                      "bAnimLoop",
                                      "Style",
                                      "ScaleGlow",
                                      "LastRenderTime",
                                      "bUnlit",
                                      "bMultiMeshRenderInitial",
                                      "Region",
                                      "AmbientSound",
                                      "SoundRadius",
                                      "SoundVolume",
                                      "SoundPitch",
                                      "bCorona",
                                      "AmbientGlow",
                                      "Specular",
                                      "bMultiTextureOn",
                                      "PreRotate",
                                      "AxisScale",
                                      "bParticles",
                                      "bRandomFrame"};
    for (size_t k = 0; k < kFieldCount; ++k)
        _names[k] = _vm->name(names[k]);
    _actorName = _vm->name("Actor");
}

Error LevelPlay::start(const std::string &portal, const std::filesystem::path &saved,
                       const std::filesystem::path &saveFolder, const std::filesystem::path &configFolder,
                       LevelStart *changes) {
    releaseNativeKeys();
    _aliases.clear();
    _vm->setConfigFolder(configFolder);
    if (Error err = _level->load())
        return err;
    _level->setSaveFolder(saveFolder);
    std::optional<LevelStartWatch> watch;
    if (changes) {
        *changes = {};
        watch.emplace(*_level, _map);
    }
    if (!saved.empty()) {
        if (Error err = _level->restore(saved))
            return err;
        _player = _level->player();
    } else if (_level->savedByGame()) { // a saved game of the original's: the map is its package
        _player = _level->resumeSavedGame(iniSetting(_packages, "URL", "Name"), _loginError);
    } else {
        _level->beginPlay(defaultGameType(_packages));
        _player = _level->login(iniSetting(_packages, "URL", "Class"), iniSetting(_packages, "URL", "Name"),
                                _loginError, portal);
    }
    if (watch) {
        watch->finish(*changes);
        changes->player = _player ? _player->cls->name : std::string();
        changes->loginError = _loginError;
    }
    return Error::success();
}

int LevelPlay::advance(float seconds, int maxTicks, const std::function<void()> &afterFirstTick) {
    // A cut scene fast-forwarded: as many ticks as fit in a frame's time
    // (a twentieth of a second of the scripts' running), however few were
    // owed, until the game turns it off.
    if (_level->fastForward()) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(50);
        int ticks = 0;
        for (; ticks < 300 && _level->fastForward() && std::chrono::steady_clock::now() < until; ++ticks) {
            _level->tick(kTick);
            _time += kTick;
            if (ticks == 0 && afterFirstTick)
                afterFirstTick();
        }
        _owed = 0;
        return ticks;
    }
    _owed += std::max(0.0f, seconds);
    int ticks = 0;
    while (_owed >= kTick && ticks < maxTicks) {
        _level->tick(kTick);
        _owed -= kTick;
        _time += kTick;
        ++ticks;
        if (ticks == 1 && afterFirstTick)
            afterFirstTick();
    }
    // What's left over a tick is dropped: the game slows down instead.
    if (_owed >= kTick) {
        _behind += _owed - std::fmod(_owed, kTick);
        _owed = std::fmod(_owed, kTick);
    }
    return ticks;
}

void LevelPlay::press(const char *exec) {
    if (!_player || _player->deleted)
        return;
    if (VmFunction *f = _vm->findFunction(_player, _vm->name(exec)))
        _vm->invoke(f, _player, {Value::floatValue(0)});
}

// A setting of the player's [Engine.Input]: as the game last set it (the
// controls page), else User.ini's, else DefUser.ini's.
std::optional<std::string> nativeInputSetting(Vm &vm, const std::string &key) {
    const std::string *value = vm.configSetting("Engine.Input", key);
    if (!value)
        return std::nullopt;
    return *value;
}

std::string LevelPlay::inputSetting(const std::string &key) const {
    return nativeInputSetting(*_vm, key).value_or(std::string());
}

std::vector<std::string> expandInputCommands(const std::string &binding,
                                             const std::map<std::string, std::string> &aliases) {
    std::vector<std::string> commands;
    auto split = [&](const std::string &binding, auto &self, int depth) -> void {
        size_t at = 0;
        while (at <= binding.size()) {
            size_t end = binding.find('|', at);
            if (end == std::string::npos)
                end = binding.size();
            std::string command = binding.substr(at, end - at);
            at = end + 1;
            command.erase(0, command.find_first_not_of(' '));
            command.erase(command.find_last_not_of(' ') + 1);
            if (command.empty())
                continue;
            auto alias = aliases.find(fs::toLower(command));
            if (alias != aliases.end() && depth < 4)
                self(alias->second, self, depth + 1);
            else
                commands.push_back(command);
        }
    };
    split(binding, split, 0);
    return commands;
}

std::string standaloneInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases,
                                  const std::map<std::string, std::string> &commands) {
    // Do not expand aliases or discard empty compound segments: rewriting
    // such a binding would lose its original native meaning or spelling.
    if (binding.find_first_of("|\r\n\t") != std::string::npos)
        return {};
    const auto first = binding.find_first_not_of(' ');
    if (first == std::string::npos)
        return {};
    const auto command = fs::toLower(binding.substr(first, binding.find_last_not_of(' ') - first + 1));
    if (aliases.count(command) || command == "axis" || command.starts_with("axis "))
        return {};
    const auto found = commands.find(command);
    return found == commands.end() ? std::string{} : found->second;
}

namespace {
// A command as the game's parser reads it: case, runs of spaces and the
// spelling of a Speed number don't matter (DefUser.ini has
// "Axis aBaseY  Speed=+300.0"). Empty when a Speed isn't a plain number.
std::string normalizedCommand(std::string_view command) {
    std::string out;
    size_t at = 0;
    while (at < command.size()) {
        const size_t first = command.find_first_not_of(' ', at);
        if (first == std::string_view::npos)
            break;
        const size_t last = std::min(command.find(' ', first), command.size());
        auto token = fs::toLower(std::string(command.substr(first, last - first)));
        at = last;
        if (token.starts_with("speed=")) {
            auto number = std::string_view(token).substr(6);
            if (number.starts_with('+'))
                number.remove_prefix(1);
            double value = 0;
            const auto [ptr, ec] = std::from_chars(number.data(), number.data() + number.size(), value);
            if (ec != std::errc{} || ptr != number.data() + number.size() || !std::isfinite(value) ||
                value != std::trunc(value) || std::abs(value) > 1e6)
                return {};
            token = "speed=" + std::to_string(static_cast<long long>(value));
        }
        if (!out.empty())
            out += ' ';
        out += token;
    }
    return out;
}

// Split at the bars, rejecting empty commands and control characters.
std::optional<std::vector<std::string>> inputCommands(const std::string &binding) {
    if (binding.find_first_of("\r\n\t") != std::string::npos || binding.find('\0') != std::string::npos)
        return std::nullopt;
    std::vector<std::string> commands;
    size_t start = 0;
    while (true) {
        const size_t end = binding.find('|', start);
        const auto command =
            normalizedCommand(std::string_view(binding).substr(start, end == std::string::npos ? end : end - start));
        if (command.empty())
            return std::nullopt;
        commands.push_back(command);
        if (end == std::string::npos)
            return commands;
        start = end + 1;
    }
}
} // namespace

std::string exactInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases,
                             const std::map<std::string, std::string> &expressions) {
    auto commands = inputCommands(binding);
    if (!commands)
        return {};
    // The Fallen binds every default key to an alias (W=MoveForward), and
    // its aliases name themselves as exec functions ("Button bFire | Fire",
    // Alias=Fire). Read a lone alias through one level; any other alias
    // reference is left opaque.
    std::string self;
    if (commands->size() == 1)
        if (const auto alias = aliases.find(commands->front()); alias != aliases.end()) {
            self = alias->first;
            commands = inputCommands(alias->second);
            if (!commands)
                return {};
        }
    std::string normalized;
    for (const auto &command : *commands) {
        if (command != self && aliases.count(command))
            return {};
        if (!normalized.empty())
            normalized += '|';
        normalized += command;
    }
    const auto found = expressions.find(normalized);
    return found == expressions.end() ? std::string{} : found->second;
}

std::string movementInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases) {
    // The Fallen's own aliases (DefUser.ini, English Windows release), as
    // normalizedCommand spells them. The documented held-key scales are 20
    // times these axis speeds, as vm_level.cpp drives them.
    static const std::map<std::string, std::string> kExpressions{
        {"axis abasey speed=300", "forward"},    {"axis abasey speed=-300", "back"},
        {"axis astrafe speed=300", "right"},     {"axis astrafe speed=-300", "left"},
        {"axis abasex speed=150", "turn_right"}, {"axis abasex speed=-150", "turn_left"},
        {"axis alookup speed=100", "look_up"},   {"axis alookup speed=-100", "look_down"}};
    return exactInputAction(binding, aliases, kExpressions);
}

std::string buttonInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases) {
    // Fire requires both the held script button and the press-time exec.
    // vm_level.cpp applies aUp at +/-300 for jump and duck. The Fallen's
    // Jump alias runs the exec before the axis.
    static const std::map<std::string, std::string> kExpressions{{"button bfire|fire", "fire"},
                                                                 {"fire|button bfire", "fire"},
                                                                 {"button bextra1|axis aup speed=300|jump", "jump"},
                                                                 {"button bextra1|jump|axis aup speed=300", "jump"},
                                                                 {"button bduck|axis aup speed=-300", "duck"}};
    return exactInputAction(binding, aliases, kExpressions);
}

namespace {
bool candidateAction(const std::string &action) {
    static const std::set<std::string> kActions{"forward", "back",      "left", "right", "turn_left", "turn_right",
                                                "look_up", "look_down", "jump", "duck",  "fire"};
    return kActions.count(action) != 0;
}

bool candidateAliasKey(const std::string &key) {
    if (!key.starts_with("aliases[") || key.back() != ']')
        return false;
    const auto index = key.substr(8, key.size() - 9);
    if (index.empty() || index.size() > 2 || (index.size() > 1 && index.front() == '0'))
        return false;
    int number = 0;
    for (const char digit : index) {
        if (digit < '0' || digit > '9')
            return false;
        number = number * 10 + digit - '0';
    }
    return number < 64;
}

std::map<std::string, Vm::InputEntry> candidateAliasEntries(const std::map<std::string, Vm::InputEntry> &entries) {
    std::map<std::string, Vm::InputEntry> result;
    for (const auto &[key, entry] : entries)
        if (key.starts_with("aliases["))
            result.emplace(key, entry);
    return result;
}
// Accept only the documented command-first form that refreshInputAliases
// reads identically. Preserve original entries separately for provenance.
bool parseCandidateAliases(const std::map<std::string, Vm::InputEntry> &entries,
                           std::map<std::string, std::string> &out) {
    std::map<std::string, std::string> parsed;
    const std::string prefix = "(Command=\"";
    const std::string separator = "\",Alias=";
    for (const auto &[key, entry] : entries) {
        if (!candidateAliasKey(key))
            return false;
        const auto &value = entry.value;
        // The Fallen's DefUser.ini fills unused slots (31-39) this way.
        if (value.empty() || value == "(Command=\"\",Alias=None)")
            continue;
        if (!value.starts_with(prefix) || value.back() != ')')
            return false;
        const auto end = value.find('"', prefix.size());
        if (end == std::string::npos || value.compare(end, separator.size(), separator) != 0)
            return false;
        const auto command = value.substr(prefix.size(), end - prefix.size());
        const auto aliasStart = end + separator.size();
        if (aliasStart >= value.size() - 1 || command.empty() || command.find("Alias=") != std::string::npos)
            return false;
        for (unsigned char ch : command)
            if (ch < 32 || ch > 126 || ch == '\\')
                return false;
        const auto name = value.substr(aliasStart, value.size() - aliasStart - 1);
        for (size_t i = 0; i < name.size(); ++i) {
            const char ch = name[i];
            if (!(ch >= 'a' && ch <= 'z') && !(ch >= 'A' && ch <= 'Z') && ch != '_' &&
                !(i > 0 && ch >= '0' && ch <= '9'))
                return false;
        }
        if (!parsed.emplace(fs::toLower(name), command).second)
            return false;
    }
    out = std::move(parsed);
    return true;
}

// pressKey expands a defined alias in place of the command, so "Jump" or
// "Fire" segments match only when no alias of that name is defined.
std::string specialExpressionAction(const std::string &expression, const std::map<std::string, std::string> &aliases) {
    const auto movement = movementInputAction(expression, aliases);
    return movement.empty() ? buttonInputAction(expression, aliases) : movement;
}
} // namespace

bool parseInputAliases(const std::map<std::string, std::string> &settings, std::map<std::string, std::string> &out) {
    std::map<std::string, Vm::InputEntry> entries;
    for (const auto &[key, value] : settings)
        entries.emplace(key, Vm::InputEntry{value, {}, false});
    return parseCandidateAliases(candidateAliasEntries(entries), out);
}

CandidateInputInventory classifyInputInventory(const std::map<std::string, Vm::InputEntry> &entries,
                                               const std::map<std::string, std::string> &aliases) {
    CandidateInputInventory result;
    for (const auto &[key, entry] : entries) {
        // Alias definitions are metadata, not physical key alternatives.
        if (key.starts_with("aliases[")) {
            if (!candidateAliasKey(key))
                result.opaque.insert(key);
            continue;
        }
        if (entry.value.empty()) {
            result.empty.insert(key);
            continue;
        }
        auto action = movementInputAction(entry.value, aliases);
        if (action.empty())
            action = buttonInputAction(entry.value, aliases);
        // Only the experimental letter routing currently supports these keys.
        if (action.empty() || !candidateKeyCode(key)) {
            result.opaque.insert(key);
            continue;
        }
        result.actions[action].push_back(key);
    }
    return result;
}

bool classifyObservedSpecialInventory(Vm &vm, const VmClass *console, const std::map<std::string, std::string> &aliases,
                                      ObservedSpecialInventory &out) {
    std::map<int, std::string> observed;
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> observedAliases;
    ObservedSpecialKeyCodec codec;
    // A supplied table is not evidence of the effective native definitions.
    if (!observedSpecialInputKeys(vm, console, observed) || !codec.configure(observed) ||
        !vm.effectiveInputSettings(entries) ||
        !parseCandidateAliases(candidateAliasEntries(entries), observedAliases) ||
        (!aliases.empty() && aliases != observedAliases))
        return false;
    ObservedSpecialInventory result;
    for (const auto &observation : observed) {
        const auto &name = observation.second;
        const auto entry = entries.find(name);
        if (entry == entries.end())
            return false;
        const auto token = codec.token(name);
        if (token.empty()) {
            result.opaque.insert(name);
            continue;
        }
        if (entry->second.value.empty()) {
            result.empty.insert(token);
            continue;
        }
        const auto action = specialExpressionAction(entry->second.value, observedAliases);
        if (action.empty())
            result.opaque.insert(name);
        else
            result.actions.emplace(token, action);
    }
    out = std::move(result);
    return true;
}

std::optional<std::string> observedSpecialAction(Vm &vm, const VmClass *console, uint32_t key) {
    std::map<int, std::string> names;
    ObservedSpecialKeyCodec codec;
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> aliases;
    if (!observedSpecialInputKeys(vm, console, names) || !codec.configure(names) ||
        !vm.effectiveInputSettings(entries) || !parseCandidateAliases(candidateAliasEntries(entries), aliases))
        return std::nullopt;
    const auto name = codec.name(key);
    const auto entry = entries.find(name);
    if (name.empty() || entry == entries.end())
        return std::nullopt;
    const auto &expression = entry->second.value;
    if (expression.empty())
        return std::string{};
    auto action = specialExpressionAction(expression, aliases);
    if (action.empty())
        return std::nullopt;
    return action;
}

bool stageObservedSpecialMove(Vm &vm, const VmClass *console, const std::map<int, std::string> &expectedNames,
                              const std::map<std::string, Vm::InputEntry> &expected, std::string_view source,
                              std::string_view destination, ObservedSpecialMove &out) {
    std::map<int, std::string> names;
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> aliases;
    ObservedSpecialKeyCodec codec;
    if (vm.inputTransactionPending() || !observedSpecialInputKeys(vm, console, names) || names != expectedNames ||
        !codec.configure(names) || !vm.effectiveInputSettings(entries) || entries != expected ||
        !parseCandidateAliases(candidateAliasEntries(entries), aliases))
        return false;
    const auto from = codec.name(codec.physical(source));
    const auto to = codec.name(codec.physical(destination));
    if (from.empty() || to.empty() || from == to)
        return false;
    const auto original = entries.find(from);
    const auto target = entries.find(to);
    if (original == entries.end() || target == entries.end() || !original->second.local || !target->second.local ||
        original->second.source.empty() || original->second.source != target->second.source ||
        !target->second.value.empty())
        return false;
    const auto &expression = original->second.value;
    if (specialExpressionAction(expression, aliases).empty())
        return false;
    ObservedSpecialMove plan;
    plan.changes = {{from, ""}, {to, expression}};
    plan.restore = {{from, expression}, {to, ""}};
    out = std::move(plan);
    return true;
}

bool Vm::beginObservedSpecialMoveForTesting(const VmClass *console, const std::map<int, std::string> &expectedNames,
                                            const std::map<std::string, InputEntry> &expected, std::string_view source,
                                            std::string_view destination) {
    ObservedSpecialMove plan;
    return stageObservedSpecialMove(*this, console, expectedNames, expected, source, destination, plan) &&
           beginInputTransactionImpl(expected, plan.changes, {}, InputWriteScope::kSpecial);
}

bool candidateBindingSnapshot(const CandidateInputInventory &inventory, const std::set<std::string> &actions,
                              bool complete, std::map<std::string, std::vector<std::string>> &out) {
    if (!complete || !inventory.opaque.empty())
        return false;
    std::map<std::string, std::vector<std::string>> snapshot;
    std::set<std::string> used;
    for (const auto &action : actions) {
        if (!candidateAction(action))
            return false;
        snapshot.emplace(action, std::vector<std::string>{});
    }
    for (const auto &[action, keys] : inventory.actions) {
        const auto found = snapshot.find(action);
        if (found == snapshot.end())
            return false;
        for (const auto &key : keys) {
            const auto physical = candidateKeyCode(key);
            if (!physical || inventory.empty.count(key) || !used.insert(key).second)
                return false;
            found->second.push_back(candidateKeyToken(physical));
        }
        if (!input::validBindingList(found->second))
            return false;
    }
    out = std::move(snapshot);
    return true;
}

CandidateBindingPreflight::CandidateBindingPreflight(Vm &vm, std::set<std::string> actions,
                                                     std::map<std::string, std::string> aliases, bool complete)
    : _vm(vm), _actions(std::move(actions)), _aliases(std::move(aliases)), _complete(complete) {
    std::map<std::string, Vm::InputEntry> entries;
    if (!_complete || !_vm.effectiveInputSettings(entries))
        return;
    _aliasEntries = candidateAliasEntries(entries);
    std::map<std::string, std::string> observed;
    // A supplied table is not evidence of the effective native definitions.
    if (!parseCandidateAliases(_aliasEntries, observed) || (!_aliases.empty() && _aliases != observed))
        return;
    _aliases = std::move(observed);
    if (!_vm.localInputTemplates(_templates) || !templatesUnchanged(entries))
        return;
    _aliasesObserved = true;
}

bool CandidateBindingPreflight::templatesUnchanged(const std::map<std::string, Vm::InputEntry> &entries) const {
    std::map<std::string, std::string> stored;
    auto expected = _templates;
    expected.insert(_pendingTemplates.begin(), _pendingTemplates.end());
    if (!_vm.localInputTemplates(stored) || stored != expected)
        return false;
    const auto inventory = classifyInputInventory(entries, _aliases);
    for (const auto &[action, expression] : stored) {
        auto classified = movementInputAction(expression, _aliases);
        if (classified.empty())
            classified = buttonInputAction(expression, _aliases);
        if (!_actions.count(action) || classified != action)
            return false;
        const auto found = inventory.actions.find(action);
        if (found != inventory.actions.end())
            for (const auto &key : found->second)
                if (!entries.at(key).local || entries.at(key).value != expression)
                    return false;
    }
    return true;
}

void CandidateBindingPreflight::setPendingTemplates(std::map<std::string, std::string> templates) {
    _pendingTemplates = std::move(templates);
}

void CandidateBindingPreflight::finishTemplates(bool committed) {
    if (committed)
        _templates.insert(_pendingTemplates.begin(), _pendingTemplates.end());
    _pendingTemplates.clear();
}

bool CandidateBindingPreflight::aliasesUnchanged(const std::map<std::string, Vm::InputEntry> &entries) const {
    return _aliasesObserved && candidateAliasEntries(entries) == _aliasEntries;
}

bool CandidateBindingPreflight::read(std::map<std::string, std::vector<std::string>> &out) const {
    std::map<std::string, Vm::InputEntry> entries;
    return _vm.effectiveInputSettings(entries) && aliasesUnchanged(entries) && templatesUnchanged(entries) &&
           candidateBindingSnapshot(classifyInputInventory(entries, _aliases), _actions, _complete, out);
}

bool CandidateBindingPreflight::stage(const std::map<std::string, std::vector<std::string>> &expected,
                                      const std::map<std::string, std::vector<std::string>> &changes,
                                      std::map<std::string, Vm::InputEntry> &entries,
                                      std::map<std::string, std::string> &writes,
                                      std::map<std::string, std::string> &templates) const {
    std::map<std::string, Vm::InputEntry> current;
    std::map<std::string, std::vector<std::string>> snapshot;
    std::map<std::string, std::string> staged;
    if (!_vm.effectiveInputSettings(current) || !aliasesUnchanged(current) || !templatesUnchanged(current) ||
        !candidateBindingSnapshot(classifyInputInventory(current, _aliases), _actions, _complete, snapshot) ||
        snapshot != expected || !stageCandidateReplacements(current, _aliases, changes, staged, _templates))
        return false;
    std::map<std::string, std::string> additions;
    const auto inventory = classifyInputInventory(current, _aliases);
    for (const auto &[action, tokens] : changes) {
        const auto previous = inventory.actions.find(action);
        if (!tokens.empty() || previous == inventory.actions.end() || previous->second.empty() ||
            _templates.count(action))
            continue;
        const auto &expression = current.at(previous->second.front()).value;
        additions.emplace(action, expression);
    }
    for (const auto &[key, value] : staged) {
        if (!current.at(key).local)
            return false;
    }
    entries = std::move(current);
    writes = std::move(staged);
    templates = std::move(additions);
    return true;
}

CandidateNativeBindingAdapter::CandidateNativeBindingAdapter(Vm &vm, std::vector<input::Action> actions,
                                                             std::map<std::string, std::string> aliases, bool complete)
    : _vm(vm), _preflight(
                   vm,
                   [&actions] {
                       std::set<std::string> ids;
                       for (const auto &action : actions)
                           ids.insert(action.id);
                       return ids;
                   }(),
                   std::move(aliases), complete) {
    std::set<std::string> ids;
    for (const auto &action : actions) {
        if (!candidateAction(action.id) || action.context.empty() || !ids.insert(action.id).second ||
            !_actionKeys.emplace(input::bindingKey(action), action.id).second)
            _validActions = false;
    }
    _validActions = _validActions && !actions.empty();
}

bool CandidateNativeBindingAdapter::translate(const input::BindingSnapshot &qualified,
                                              input::BindingSnapshot &bare) const {
    if (!_validActions)
        return false;
    input::BindingSnapshot translated;
    for (const auto &[key, tokens] : qualified) {
        const auto action = _actionKeys.find(key);
        if (action == _actionKeys.end())
            return false;
        translated.emplace(action->second, tokens);
    }
    bare = std::move(translated);
    return true;
}

input::BindingSnapshot CandidateNativeBindingAdapter::readBindings() const {
    input::BindingSnapshot snapshot;
    if (_recoveryRequired || !_validActions || !_preflight.read(snapshot))
        return {};
    input::BindingSnapshot qualified;
    for (const auto &[key, id] : _actionKeys)
        qualified.emplace(key, snapshot.at(id));
    return qualified;
}

bool CandidateNativeBindingAdapter::storageUnchanged() const {
    input::BindingSnapshot snapshot;
    return _validActions && !_recoveryRequired && (!_vm.inputTransactionPending() || _vm.verifyInputTransaction()) &&
           _preflight.read(snapshot);
}

bool CandidateNativeBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                                     const input::BindingSnapshot &changes) const {
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> writes;
    std::map<std::string, std::string> templates;
    input::BindingSnapshot bareExpected;
    input::BindingSnapshot bareChanges;
    return !_recoveryRequired && !_vm.inputTransactionPending() && translate(expected, bareExpected) &&
           translate(changes, bareChanges) && _preflight.stage(bareExpected, bareChanges, entries, writes, templates);
}

bool CandidateNativeBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                                  const input::BindingSnapshot &changes) {
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> writes;
    std::map<std::string, std::string> templates;
    input::BindingSnapshot bareExpected;
    input::BindingSnapshot bareChanges;
    if (_recoveryRequired || _vm.inputTransactionPending() || !translate(expected, bareExpected) ||
        !translate(changes, bareChanges) || !_preflight.stage(bareExpected, bareChanges, entries, writes, templates))
        return false;
    if (writes.empty())
        return true;
    _before = expected;
    if (_vm.beginInputTransaction(entries, writes, templates)) {
        _preflight.setPendingTemplates(std::move(templates));
        return true;
    }
    if (_vm.inputTransactionPending() && !_vm.rollbackInputTransaction())
        _recoveryRequired = true;
    return false;
}

bool CandidateNativeBindingAdapter::rollbackBindings(const input::BindingSnapshot &expected,
                                                     const input::BindingSnapshot &previous) {
    auto restored = expected;
    for (const auto &[action, tokens] : previous)
        restored[action] = tokens;
    if (_recoveryRequired || restored != _before || readBindings() != expected || !_vm.rollbackInputTransaction()) {
        _recoveryRequired = true;
        return false;
    }
    _preflight.finishTemplates(false);
    _before.clear();
    return true;
}

void CandidateNativeBindingAdapter::finishTransaction() {
    if (_vm.inputTransactionPending() && !_vm.commitInputTransaction())
        _recoveryRequired = true;
    else {
        _preflight.finishTemplates(true);
        _before.clear();
    }
}

bool stageCandidateReplacement(const std::map<std::string, Vm::InputEntry> &entries,
                               const std::map<std::string, std::string> &aliases, const std::string &action,
                               const std::vector<std::string> &tokens, std::map<std::string, std::string> &out) {
    return stageCandidateReplacements(entries, aliases, {{action, tokens}}, out);
}

bool stageCandidateReplacements(const std::map<std::string, Vm::InputEntry> &entries,
                                const std::map<std::string, std::string> &aliases,
                                const std::map<std::string, std::vector<std::string>> &requests,
                                std::map<std::string, std::string> &out,
                                const std::map<std::string, std::string> &templates) {
    const auto inventory = classifyInputInventory(entries, aliases);
    std::map<std::string, std::string> changes;
    std::map<std::string, std::string> expressions;
    for (const auto &[action, tokens] : requests) {
        const auto existing = inventory.actions.find(action);
        if (!candidateAction(action) || !input::validBindingList(tokens))
            return false;
        if (existing == inventory.actions.end() || existing->second.empty()) {
            if (tokens.empty())
                continue;
            const auto saved = templates.find(action);
            if (saved == templates.end())
                return false;
            auto classified = movementInputAction(saved->second, aliases);
            if (classified.empty())
                classified = buttonInputAction(saved->second, aliases);
            if (classified != action)
                return false;
            expressions.emplace(action, saved->second);
            continue;
        }
        const auto &expression = entries.at(existing->second.front()).value;
        expressions.emplace(action, expression);
        for (const auto &key : existing->second) {
            if (entries.at(key).value != expression)
                return false;
            changes.emplace(key, "");
        }
    }
    std::set<std::string> assigned;
    std::map<std::string, std::vector<std::string>> requested;
    for (const auto &[action, tokens] : requests) {
        auto &keys = requested[action];
        for (const auto &token : tokens) {
            const auto key = candidateKeyName(candidateTokenKey(token));
            if (key.empty())
                return false;
            const auto entry = entries.find(key);
            if (entry == entries.end() || (!entry->second.value.empty() && !changes.count(key)) ||
                !assigned.insert(key).second)
                return false;
            changes[key] = expressions.at(action);
            keys.push_back(key);
        }
    }
    auto staged = entries;
    for (const auto &[key, value] : changes)
        staged.at(key).value = value;
    const auto readback = classifyInputInventory(staged, aliases);
    for (const auto &[action, keys] : requested) {
        const auto found = readback.actions.find(action);
        const std::vector<std::string> actual =
            found == readback.actions.end() ? std::vector<std::string>{} : found->second;
        if (actual != keys)
            return false;
    }
    for (auto it = changes.begin(); it != changes.end();) {
        if (entries.at(it->first).value == it->second)
            it = changes.erase(it);
        else
            ++it;
    }
    out = std::move(changes);
    return true;
}

void LevelPlay::refreshInputAliases() {
    _aliases.clear();
    for (int k = 0; k < 64; ++k) {
        const std::string a = inputSetting("Aliases[" + std::to_string(k) + "]");
        const size_t c = a.find("Command=\"");
        const size_t n = a.find("Alias=");
        if (c == std::string::npos || n == std::string::npos)
            continue;
        const size_t cEnd = a.find('"', c + 9);
        std::string alias = a.substr(n + 6);
        alias = alias.substr(0, alias.find_first_of(",)"));
        if (cEnd != std::string::npos)
            _aliases[fs::toLower(alias)] = a.substr(c + 9, cEnd - c - 9);
    }
}

std::optional<std::string> LevelPlay::keyBinding(int inputKey) {
    const VmObject *console = _level->console();
    const auto name = consoleInputKeyName(*_vm, console ? console->cls : nullptr, inputKey);
    if (name.empty() || fs::toLower(name) == "none")
        return std::nullopt;
    return inputSetting(name);
}

std::string LevelPlay::bindingAction(const std::string &binding) {
    refreshInputAliases();
    const auto movement = movementInputAction(binding, _aliases);
    return movement.empty() ? buttonInputAction(binding, _aliases) : movement;
}

bool LevelPlay::pressKey(const std::string &key, bool down) {
    // "Jump | Axis aUp Speed=+300": the commands between the bars. A name
    // among the aliases (Aliases[n]=(Command="Button bShowObjectives",Alias=ShowObjectives))
    // is its command. "Button bX" holds the player's input bX while the key
    // is down; an exec function is called as the key goes down, with its
    // argument if it has one ("SwitchWeapon 2"); axes are left out (the
    // page's own controls steer).
    return pressCommand(key, down ? inputSetting(key) : std::string{}, down);
}

bool LevelPlay::pressCommand(const std::string &owner, const std::string &binding, bool down) {
    const auto physical = fs::toLower(owner);
    std::vector<std::string> commands;
    if (down) {
        if (_pressedCommands.count(physical))
            return true;
        refreshInputAliases();
        commands = expandInputCommands(binding, _aliases);
        _pressedCommands.emplace(physical, commands);
    } else {
        const auto pressed = _pressedCommands.find(physical);
        if (pressed == _pressedCommands.end())
            return false;
        commands = std::move(pressed->second);
        _pressedCommands.erase(pressed);
    }
    bool any = false;
    for (const std::string &command : commands) {
        const size_t space = command.find(' ');
        const std::string verb = command.substr(0, space);
        const std::string rest = space == std::string::npos ? std::string() : command.substr(space + 1);
        if (fs::toLower(verb) == "axis")
            continue;
        any = true;
        if (fs::toLower(verb) == "button") {
            const auto button = rest.substr(0, rest.find(' '));
            const bool held = _buttonOwners.update(fs::toLower(button), physical, down);
            if (_player && !_player->deleted)
                if (Value *v = _player->find(*_vm, button))
                    v->i = held ? 1 : 0;
            continue;
        }
        if (!down || !_player || _player->deleted)
            continue;
        VmFunction *f = _vm->findFunction(_player, _vm->name(verb));
        if (!f)
            continue;
        std::vector<Value> args;
        if (!rest.empty() && !f->params.empty()) {
            const VmProperty *p = f->params[0];
            switch (p->type) {
            case VType::kByte:
            case VType::kInt:
                args.push_back(Value::intValue(std::atoi(rest.c_str())));
                break;
            case VType::kFloat:
                args.push_back(Value::floatValue(std::strtof(rest.c_str(), nullptr)));
                break;
            case VType::kName:
                args.push_back(Value::nameValue(_vm->name(rest)));
                break;
            case VType::kString:
                args.push_back(Value::stringValue(rest));
                break;
            default:
                break;
            }
        }
        _vm->invoke(f, _player, args);
    }
    return any;
}

void LevelPlay::releaseNativeKeys() {
    while (!_pressedCommands.empty()) {
        const auto key = _pressedCommands.begin()->first;
        pressKey(key, false);
    }
}

bool LevelPlay::consoleKey(int inputKey, bool down) {
    if (!_player || _player->deleted)
        return false;
    VmObject *console = _level->console();
    if (!console)
        return false;
    if (down)
        _level->keysDown().insert(inputKey);
    else
        _level->keysDown().erase(inputKey);
    // EInputAction: 1 pressed, 3 let go.
    return _vm
        ->callEvent(console, "KeyEvent",
                    {Value::byteValue(inputKey), Value::byteValue(down ? 1 : 3), Value::floatValue(0)})
        .asBool();
}

bool LevelPlay::paused() const {
    return _level->paused();
}

bool LevelPlay::windowsOpen() const {
    VmObject *console = _level->console();
    const Value *v = console ? console->find(*_vm, "bUWindowActive") : nullptr;
    return v && v->asBool();
}

void LevelPlay::consoleMouse(float x, float y) {
    if (VmObject *console = _level->console()) {
        if (Value *v = console->find(*_vm, "MouseX"))
            *v = Value::floatValue(x);
        if (Value *v = console->find(*_vm, "MouseY"))
            *v = Value::floatValue(y);
    }
}

bool LevelPlay::menuShowing() const {
    const Value *v = _player && !_player->deleted ? _player->find(*_vm, "bShowMenu") : nullptr;
    return v && v->asBool();
}

std::string LevelPlay::takeTravel() {
    return std::exchange(_level->travel(), std::string());
}

bool LevelPlay::quitAsked() const {
    return _level->quitAsked();
}

std::vector<ScriptLevel::SoundRequest> LevelPlay::takeSounds() {
    return std::exchange(_level->soundRequests(), {});
}

bool LevelPlay::locationOf(VmObject *actor, Vec3f &out) {
    if (!actor || actor->deleted)
        return false;
    const Value *v = actor->find(*_vm, "Location");
    if (!v)
        return false;
    const auto l = Vm::vectorOf(*v);
    out = {l[0], l[1], l[2]};
    return true;
}

bool LevelPlay::velocityOf(VmObject *actor, Vec3f &out) {
    if (!actor || actor->deleted)
        return false;
    const Value *v = actor->find(*_vm, "Velocity");
    if (!v)
        return false;
    const auto l = Vm::vectorOf(*v);
    out = {l[0], l[1], l[2]};
    return true;
}

Vec3f LevelPlay::viewerVelocity() {
    Vec3f out{};
    if (!_player)
        return out;
    const Value *target = _player->find(*_vm, "ViewTarget");
    VmObject *viewer = target && target->asObject() ? target->asObject() : _player;
    velocityOf(viewer, out);
    return out;
}

LevelPlay::Room LevelPlay::roomAt(const Vec3f &at) {
    Room room;
    const Value region = _level->regionAt({at[0], at[1], at[2]});
    VmObject *zone = !region.fields.empty() ? region.fields[0].asObject() : nullptr;
    if (!zone)
        return room;
    const Value *water = zone->find(*_vm, "bWaterZone");
    if (water && water->asBool())
        return {22, 0.5f};
    const Value *type = zone->find(*_vm, "ZoneRoomType");
    const Value *factor = zone->find(*_vm, "ZoneRoomFactor");
    room.type = type ? type->asInt() : 0;
    room.level = room.type && factor ? factor->asFloat() : 0;
    return room;
}

// Each actor with an AmbientSound and a SoundVolume above 0, as the audio
// driver takes them: heard as far as 25 x (SoundRadius + 1) units, at
// 2 x SoundVolume x AmbientFactor / 255 (the .ini's, 0.7), a Keypoint's
// (an AmbientSound actor's) times the level's AmbientBus / 128, a light's
// times its LightBrightness / 255; its pitch SoundPitch / 64.
void LevelPlay::ambientSounds(std::vector<Ambient> &out) {
    out.clear();
    const std::string factorSetting = audioSetting("AmbientFactor");
    const float factor = factorSetting.empty() ? 0.7f : std::strtof(factorSetting.c_str(), nullptr);
    float bus = 1;
    if (VmObject *info = _level->levelInfo())
        if (const Value *v = info->find(*_vm, "AmbientBus"))
            bus = float(v->asInt()) / 128;
    for (VmObject *a : _level->actors()) {
        if (a->deleted || !a->cls)
            continue;
        const std::array<int, kFieldCount> &slot = slotsOf(a->cls);
        auto at = [&](Field f) -> const Value * {
            const int k = slot[size_t(f)];
            return k >= 0 && size_t(k) < a->values.size() ? &a->values[size_t(k)] : nullptr;
        };
        const Value *s = at(kAmbientSoundField);
        VmObject *sound = s ? s->asObject() : nullptr;
        if (!sound || !sound->package || sound->exportIndex < 0)
            continue;
        auto byte = [&](Field f, int otherwise) {
            const Value *v = at(f);
            return v ? v->asInt() : otherwise;
        };
        const int volume = byte(kSoundVolume, 128);
        if (volume <= 0)
            continue;
        Ambient am;
        am.actor = a;
        am.sound = {sound->package, sound->exportIndex};
        am.streamed = _level->streamedSound(sound);
        am.music = ScriptLevel::soundName(sound).find("MUSIC") != std::string::npos;
        locationOf(a, am.at);
        am.radius = 25.0f * float(byte(kSoundRadius, 32) + 1);
        am.volume = 2 * float(volume) * factor / 255;
        auto &kinds = _ambientKinds[a->cls];
        if (!kinds.known) {
            kinds = {true, _vm->isA(a, "Keypoint")};
        }
        if (kinds.keypoint)
            am.volume *= bus;
        if (const Value *t = a->find(*_vm, "LightType"); t && t->asInt() != 0)
            if (const Value *b = a->find(*_vm, "LightBrightness"))
                am.volume *= float(b->asInt()) / 255;
        am.pitch = float(byte(kSoundPitch, 64)) / 64;
        out.push_back(am);
    }
}

std::string LevelPlay::audioSetting(const std::string &key) {
    const std::string *device = _vm->configSetting("Engine.Engine", "AudioDevice");
    const std::string *v = device ? _vm->configSetting(*device, key) : nullptr;
    return v ? *v : std::string();
}

float LevelPlay::masterVolume() {
    if (_level->masterVolume() >= 0)
        return _level->masterVolume();
    const std::string v = audioSetting("MasterVolume");
    return v.empty() ? 255 : std::strtof(v.c_str(), nullptr);
}

bool LevelPlay::takeKillSounds() {
    return std::exchange(_level->killSounds(), false);
}

void LevelPlay::hudEvent(int code) {
    if (const Value *hud = _player && !_player->deleted ? _player->find(*_vm, "myHUD") : nullptr;
        hud && hud->asObject())
        _vm->callEvent(hud->o, "HudEvent", {Value::intValue(code)});
}

bool LevelPlay::copies(VmObject *actor, std::vector<Copy> &out) {
    out.clear();
    if (!actor || actor->deleted)
        return false;
    Vm &vm = *_vm;
    const Value *base = actor->find(vm, "MultiMesh");
    if (!base || !base->asObject())
        return false;
    for (VmObject *mm : _level->multiMeshes(actor)) {
        Copy c;
        if (const Value *v = mm->find(vm, "Location")) {
            const auto l = Vm::vectorOf(*v);
            c.location = {l[0], l[1], l[2]};
        }
        if (const Value *v = mm->find(vm, "Rotation")) {
            const auto r = Vm::rotatorOf(*v);
            c.rotation = {r[0], r[1], r[2]};
        }
        if (const Value *v = mm->find(vm, "AxisScale")) {
            const auto s = Vm::vectorOf(*v);
            c.axisScale = {s[0], s[1], s[2]};
        }
        if (const Value *v = mm->find(vm, "DrawScale"))
            c.drawScale = v->asFloat();
        if (const Value *v = mm->find(vm, "ScaleGlow"))
            c.scaleGlow = v->asFloat();
        if (const Value *v = mm->find(vm, "Style"))
            c.style = uint8_t(v->asInt());
        if (const Value *v = mm->find(vm, "ColorFilter")) {
            const auto f = Vm::vectorOf(*v);
            c.colorFilter = {f[0], f[1], f[2]};
        }
        c.texture = refOf(mm->find(vm, "Texture"));
        out.push_back(c);
    }
    return true;
}

std::vector<ScriptLevel::Decal> LevelPlay::decals() const {
    std::vector<ScriptLevel::Decal> out;
    for (const auto &[actor, d] : _level->decals())
        if (!actor->deleted)
            out.push_back(d);
    return out;
}

LevelPlay::View LevelPlay::view() {
    View v;
    if (!_player || _player->deleted)
        return v;
    Vm &vm = *_vm;
    // PlayerCalcView(out Actor ViewActor, out Vector CameraLocation, out Rotator CameraRotation)
    Value actor = Value::objectValue(nullptr);
    Value where = vm.vectorValue(0, 0, 0);
    Value turned = vm.rotatorValue(0, 0, 0);
    if (const Value *loc = _player->find(vm, "Location"))
        where = *loc;
    if (const Value *rot = _player->find(vm, "ViewRotation"))
        turned = *rot;
    if (VmFunction *f = vm.findFunction(_player, vm.name("PlayerCalcView")))
        vm.invoke(f, _player, {actor, where, turned}, {&actor, &where, &turned});
    const auto l = Vm::vectorOf(where);
    const auto r = Vm::rotatorOf(turned);
    v.location = {l[0], l[1], l[2]};
    v.rotation = {r[0], r[1], r[2]};
    v.actor = actor.asObject();
    if (const Value *fov = _player->find(vm, "FovAngle"); fov && fov->asFloat() > 1)
        v.fov = fov->asFloat();
    if (const Value *hud = _player->find(vm, "myHUD"); hud && hud->asObject())
        if (const Value *bars = hud->o->find(vm, "bLetterBox"))
            v.letterbox = bars->asBool();
    return v;
}

ObjectRef LevelPlay::refOf(const Value *v) const {
    if (!v || !v->asObject() || !v->o->package || v->o->exportIndex < 0)
        return {};
    return {v->o->package, v->o->exportIndex};
}

// Where each property look() reads is in a class's values, found once.
const std::array<int, LevelPlay::kFieldCount> &LevelPlay::slotsOf(const VmClass *cls) {
    auto it = _slots.find(cls);
    if (it == _slots.end()) {
        std::array<int, kFieldCount> slots{};
        // Actor's own display flags: DS9_Fan and CTV_Wind have a
        // bParticles of their own, for their scripts, that hides it.
        const VmClass *actor = cls;
        while (actor && actor->nameId != _actorName)
            actor = actor->parent();
        for (size_t k = 0; k < kFieldCount; ++k) {
            const VmClass *owner = (k == kParticles || k == kRandomFrame) && actor ? actor : cls;
            const VmProperty *p = owner->findProperty(_names[k]);
            slots[k] = p ? p->slot : -1;
            if (k == kRegion && p && p->structType && _regionZoneField < 0)
                if (const VmProperty *z = p->structType->findProperty(_vm->name("ZoneNumber")))
                    _regionZoneField = z->slot;
        }
        it = _slots.emplace(cls, slots).first;
    }
    return it->second;
}

bool LevelPlay::mayBeSeen(VmObject *a, uint64_t zones) {
    if (!a || a->deleted || !a->cls)
        return false;
    const std::array<int, kFieldCount> &slot = slotsOf(a->cls);
    auto at = [&](Field f) -> const Value * {
        const int k = slot[size_t(f)];
        return k >= 0 && size_t(k) < a->values.size() ? &a->values[size_t(k)] : nullptr;
    };
    if (const Value *v = at(kHidden); v && v->asBool())
        return false;
    if (const Value *r = at(kRegion); r && _regionZoneField >= 0 && size_t(_regionZoneField) < r->fields.size()) {
        const int zone = r->fields[size_t(_regionZoneField)].asInt();
        if (zone >= 0 && zone < 64 && !((zones >> zone) & 1))
            return false;
    }
    return true;
}

// The level's BSP doesn't move (movers aren't counted), so the answer for
// the same two places is kept: an actor standing still asks it of each
// light every frame.
bool LevelPlay::wallBetween(const Vec3f &from, const Vec3f &to) {
    WallKey key{};
    std::memcpy(key.bits.data(), from.data(), 12);
    std::memcpy(key.bits.data() + 3, to.data(), 12);
    if (auto it = _walls.find(key); it != _walls.end())
        return it->second;
    if (_walls.size() > 200000)
        _walls.clear();
    const bool wall = _level->worldBetween({from[0], from[1], from[2]}, {to[0], to[1], to[2]}, 24);
    _walls.emplace(key, wall);
    return wall;
}

// The zone's own if it sets one, else the level's (LevelInfo's: M03's
// tunnels have ZoneInfos of their own, the fog only on LevelInfo).
float LevelPlay::distanceFog(const Vec3f &at, std::array<float, 3> &color) {
    Vm &vm = *_vm;
    const Value region = _level->regionAt({at[0], at[1], at[2]});
    VmObject *zone = nullptr;
    if (region.st)
        if (const VmProperty *f = region.st->findProperty(vm.name("Zone")); f && size_t(f->slot) < region.fields.size())
            zone = region.fields[size_t(f->slot)].asObject();
    auto fogOf = [&](VmObject *z) {
        const Value *d = z ? z->find(vm, "DistanceFogging") : nullptr;
        return d ? d->asFloat() : 0.0f;
    };
    // The camera's zone's own (its ZoneInfo's, or for a zone without one
    // the LevelInfo's), as Render.dll's SetDistanceFogging reads it.
    if (!zone)
        zone = _level->levelInfo();
    const float distance = fogOf(zone);
    if (distance <= 0)
        return 0;
    color = {0, 0, 0};
    if (const Value *c = zone->find(vm, "DistanceFogColor"); c && c->st)
        for (size_t k = 0; k < 3; ++k)
            if (const VmProperty *f = c->st->findProperty(vm.name(k == 0   ? "R"
                                                                  : k == 1 ? "G"
                                                                           : "B"));
                f && size_t(f->slot) < c->fields.size())
                color[k] = float(c->fields[size_t(f->slot)].asInt()) / 255;
    return distance;
}

void LevelPlay::coronas(std::vector<Corona> &out) {
    out.clear();
    for (VmObject *a : _level->actors()) {
        if (a->deleted || !a->cls)
            continue;
        const std::array<int, kFieldCount> &slot = slotsOf(a->cls);
        auto at = [&](Field f) -> const Value * {
            const int k = slot[size_t(f)];
            return k >= 0 && size_t(k) < a->values.size() ? &a->values[size_t(k)] : nullptr;
        };
        const Value *on = at(kCoronaField);
        if (!on || !on->asBool())
            continue;
        Corona c;
        c.actor = a;
        // Its Skin, drawn: Render.dll takes no corona from a light without
        // one (not its Texture, a sprite's or an editor icon).
        c.texture = refOf(at(kSkin));
        if (!c.texture)
            continue;
        if (const Value *v = at(kLocation)) {
            const auto l = Vm::vectorOf(*v);
            c.location = {l[0], l[1], l[2]};
        }
        if (const Value *v = at(kDrawScale))
            c.drawScale = v->asFloat();
        if (const Value *r = at(kRegion); r && _regionZoneField >= 0 && size_t(_regionZoneField) < r->fields.size())
            c.zone = r->fields[size_t(_regionZoneField)].asInt();
        if (const Value *v = a->find(*_vm, "LightHue"))
            c.hue = uint8_t(v->asInt());
        if (const Value *v = a->find(*_vm, "LightSaturation"))
            c.saturation = uint8_t(v->asInt());
        if (const Value *v = a->find(*_vm, "LightRadius"))
            c.radius = 25.0f * float(v->asInt() + 1);
        if (const Value *v = a->find(*_vm, "bStatic"))
            c.isStatic = v->asBool();
        c.ref = a->exportIndex >= 0 && a->package == &_map ? a->exportIndex + 1 : 0;
        out.push_back(c);
    }
}

bool LevelPlay::look(VmObject *a, Look &out) {
    if (!a || a->deleted || !a->cls)
        return false;
    Vm &vm = *_vm;
    const std::array<int, kFieldCount> &slot = slotsOf(a->cls);
    auto at = [&](Field f) -> Value * {
        const int k = slot[size_t(f)];
        return k >= 0 && size_t(k) < a->values.size() ? &a->values[size_t(k)] : nullptr;
    };
    auto vec = [&](Field f, Vec3f &to) {
        if (const Value *v = at(f)) {
            const auto p = Vm::vectorOf(*v);
            to = {p[0], p[1], p[2]};
        }
    };
    vec(kLocation, out.location);
    vec(kPrePivot, out.prePivot);
    if (const Value *v = at(kRotation)) {
        const auto r = Vm::rotatorOf(*v);
        out.rotation = {r[0], r[1], r[2]};
    }
    if (const Value *v = at(kPreRotate)) {
        const auto r = Vm::rotatorOf(*v);
        out.preRotate = {r[0], r[1], r[2]};
    }
    if (const Value *v = at(kDrawScale))
        out.drawScale = v->asFloat();
    out.axisScale = {1, 1, 1};
    vec(kAxisScale, out.axisScale);
    const Value *particles = at(kParticles);
    out.particles = particles && particles->asBool();
    const Value *randomFrame = at(kRandomFrame);
    out.randomFrame = randomFrame && randomFrame->asBool();
    if (const Value *v = at(kDrawType))
        out.drawType = v->asInt();
    if (const Value *v = at(kHidden))
        out.hidden = v->asBool();
    out.mesh = refOf(at(kMeshField));
    out.skin = refOf(at(kSkin));
    out.texture = refOf(at(kTexture));
    if (const int k = slot[kMultiSkins]; k >= 0)
        for (size_t i = 0; i < out.multiSkins.size() && size_t(k) + i < a->values.size(); ++i)
            out.multiSkins[i] = refOf(&a->values[size_t(k) + i]); // an array property's elements follow each other
    if (const Value *v = at(kAnimSequence))
        out.animSequence = v->i ? vm.nameText(v->i) : std::string();
    if (const Value *v = at(kAnimFrame))
        out.animFrame = v->asFloat();
    if (const Value *v = at(kAnimRate))
        out.animRate = v->asFloat();
    if (const Value *v = at(kAnimLoop))
        out.animLoop = v->asBool();
    if (const Value *v = at(kStyle))
        out.style = uint8_t(v->asInt());
    if (const Value *v = at(kScaleGlow))
        out.scaleGlow = v->asFloat();
    if (const Value *v = at(kUnlit))
        out.unlit = v->asBool();
    if (const Value *v = at(kAmbientGlow))
        out.ambientGlow = uint8_t(v->asInt());
    out.colorFilter = {1, 1, 1};
    if (const Value *c = a->find(vm, "ColorFilter")) {
        const auto f = Vm::vectorOf(*c);
        out.colorFilter = {f[0], f[1], f[2]};
    }
    out.multi = {};
    if (const Value *on = at(kMultiTextureOn); on && on->asBool()) {
        Look::MultiTexture &m = out.multi;
        m.on = true;
        auto flag = [&](const char *n) {
            const Value *v = a->find(vm, n);
            return v && v->asBool();
        };
        auto number = [&](const char *n, float fallback) {
            const Value *v = a->find(vm, n);
            return v ? v->asFloat() : fallback;
        };
        auto byte = [&](const char *n, uint8_t fallback) {
            const Value *v = a->find(vm, n);
            return v ? uint8_t(v->asInt()) : fallback;
        };
        m.envMap = flag("bMultiTextureEnvMap");
        m.two = refOf(a->find(vm, "MultiTextureTwo"));
        m.oneStyle = byte("MultiTextureOneStyle", 1);
        m.twoStyle = byte("MultiTextureTwoStyle", 1);
        m.twoFatness = byte("MultiTextureTwoFatness", 128);
        m.oneGlow = number("MultiTextureOneScaleGlow", 1);
        m.twoGlow = number("MultiTextureTwoScaleGlow", 1);
        m.oneUnlit = flag("bMultiTextureOneUnlit");
        m.twoUnlit = flag("bMultiTextureTwoUnlit");
        m.colorFilter = out.colorFilter;
    }
    if (const Value *v = at(kSpecularField))
        out.specular = v->asFloat();
    if (const Value *v = at(kRenderInitial))
        out.renderInitial = v->asBool();
    out.tweenFrom.clear();
    if (out.animFrame < 0)
        if (const ScriptLevel::TweenFrom *from = _level->tweenFromOf(a)) {
            out.tweenFrom = vm.nameText(from->sequence);
            out.tweenFromFrame = from->frame;
            out.tweenFromLoop = from->loop;
        }
    out.layers.clear();
    if (const auto *layers = _level->layersOf(a))
        for (const auto &[group, l] : *layers) {
            if (!l.sequence || (l.weight <= 0 && !l.fromSequence))
                continue;
            const std::string bone = l.bone ? vm.nameText(l.bone) : std::string();
            // What it replaced first, held under it while it fades in.
            if (l.fromSequence)
                out.layers.push_back({vm.nameText(l.fromSequence),
                                      bone,
                                      l.rest,
                                      l.fromFrame,
                                      l.fromWeight,
                                      {},
                                      l.fromLoop,
                                      vm.nameText(group)});
            out.layers.push_back({vm.nameText(l.sequence), bone, l.rest, l.frame, l.weight, l.clear, l.loop,
                                  vm.nameText(group), l.weightRate != 0 ? l.shown : nullptr, l.weightRate < 0});
        }
    out.faces.clear();
    if (const auto *skins = _level->skinsOf(a))
        for (const auto &[tag, c] : *skins) {
            // One held at its first frame does nothing.
            if (!c.sequence || (!c.tweening && c.frame == 0))
                continue;
            Look::Face f{vm.nameText(c.sequence), c.frame, c.weight};
            if (c.tweening) {
                f.fromSeconds = c.fromFrame;
                f.fromWeight = c.fromWeight;
                f.mix = c.duration > 0 ? std::clamp(c.elapsed / c.duration, 0.0f, 1.0f) : 1.0f;
            }
            out.faces.push_back(f);
        }
    out.adjust = _level->boneAdjust(a);
    return true;
}

void LevelPlay::drawn(VmObject *a) {
    auto it = a ? _slots.find(a->cls) : _slots.end();
    if (it == _slots.end())
        return;
    const int k = it->second[kLastRenderTime];
    if (k >= 0 && size_t(k) < a->values.size())
        if (const Value *now = _level->levelInfo()->find(*_vm, "TimeSeconds"))
            a->values[size_t(k)] = Value::floatValue(now->asFloat());
}

void LevelPlay::preRender(VmObject *a) {
    if (a && !a->deleted)
        _vm->callEvent(a, "C3DPreRender");
}

int LevelPlay::health() {
    const Value *v = _player ? _player->find(*_vm, "Health") : nullptr;
    return v ? v->asInt() : 0;
}

std::string LevelPlay::title() {
    const Value *v = _level->levelInfo() ? _level->levelInfo()->find(*_vm, "Title") : nullptr;
    return v ? v->s.str() : std::string();
}

std::vector<std::string> LevelPlay::activeObjectives() {
    std::vector<std::string> out;
    VmObject *info = _level->levelInfo();
    const VmProperty *titles = info ? info->cls->findProperty(_vm->name("Objective_Title")) : nullptr;
    const VmProperty *states = info ? info->cls->findProperty(_vm->name("Objective_State")) : nullptr;
    if (!titles || !states)
        return out;
    for (int k = 0; k < titles->arrayDim && k < states->arrayDim; ++k) {
        const Value &t = info->values[size_t(titles->slot + k)];
        if (!t.s.empty() && info->values[size_t(states->slot + k)].asInt() == 0)
            out.push_back(t.s);
    }
    return out;
}

VmObject *LevelPlay::actorAt(int32_t ref) {
    VmObject *a = ref ? _vm->objectAt(_map, ref) : nullptr;
    return a && !a->deleted ? a : nullptr;
}

std::string LevelPlay::playerState() {
    return _player && _player->state ? _player->state->name : std::string("none");
}

} // namespace reluva::unreal
