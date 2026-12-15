// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/game/native_bindings.h"

#include "common/fs.h"
#include "engines/unreal/game/level_play.h"

#include <algorithm>
#include <set>

namespace reluva::unreal {

const std::vector<InputKeyToken> &inputKeyTokens() {
    static const std::vector<InputKeyToken> kTokens = [] {
        std::vector<InputKeyToken> tokens;
        static const std::vector<std::string> kNames = [] {
            std::vector<std::string> names;
            for (char c = 'A'; c <= 'Z'; ++c)
                names.push_back(std::string("key:") + c);
            for (char c = '0'; c <= '9'; ++c)
                names.push_back(std::string("key:") + c);
            for (int n = 1; n <= 12; ++n)
                names.push_back("key:F" + std::to_string(n));
            return names;
        }();
        for (const auto &name : kNames) {
            const char c = name[4];
            tokens.push_back({name.c_str(), name.size() == 5 ? int(c) : 0x70 + std::stoi(name.substr(5)) - 1});
        }
        // EInputKey's codes, as Windows' virtual keys.
        const InputKeyToken named[] = {{"key:Space", 32},    {"key:Backspace", 8},      {"key:Tab", 9},
                                       {"key:Enter", 13},    {"key:LeftShift", 16},     {"key:RightShift", 16},
                                       {"key:LeftCtrl", 17}, {"key:RightCtrl", 17},     {"key:LeftAlt", 18},
                                       {"key:RightAlt", 18}, {"key:PageUp", 0x21},      {"key:PageDown", 0x22},
                                       {"key:End", 0x23},    {"key:Home", 0x24},        {"key:LeftArrow", 37},
                                       {"key:UpArrow", 38},  {"key:RightArrow", 39},    {"key:DownArrow", 40},
                                       {"key:Insert", 0x2d}, {"key:Delete", 0x2e},      {"key:Equal", 0xbb},
                                       {"key:Comma", 0xbc},  {"key:Minus", 0xbd},       {"key:Period", 0xbe},
                                       {"key:Slash", 0xbf},  {"key:LeftBracket", 0xdb}, {"key:RightBracket", 0xdd}};
        tokens.insert(tokens.end(), std::begin(named), std::end(named));
        return tokens;
    }();
    return kTokens;
}

const std::vector<InputButtonToken> &inputButtonTokens() {
    static const std::vector<InputButtonToken> kTokens = [] {
        static const std::vector<std::pair<std::string, std::string>> kNames = [] {
            std::vector<std::pair<std::string, std::string>> names;
            for (int n = 0; n <= 9; ++n)
                names.emplace_back("key:Keypad" + std::to_string(n), "NumPad" + std::to_string(n));
            for (const auto &[token, name] :
                 {std::pair<const char *, const char *>{"key:KeypadDecimal", "NumPadPeriod"},
                  {"key:KeypadAdd", "GreyPlus"},
                  {"key:KeypadSubtract", "GreyMinus"},
                  {"key:KeypadMultiply", "GreyStar"},
                  {"key:KeypadDivide", "GreySlash"},
                  {"mouse:left", "LeftMouse"},
                  {"mouse:right", "RightMouse"},
                  {"mouse:middle", "MiddleMouse"},
                  {"wheel:up", "MouseWheelUp"},
                  {"wheel:down", "MouseWheelDown"}})
                names.emplace_back(token, name);
            for (int n = 0; n < 16; ++n)
                names.emplace_back("joybutton:" + std::to_string(n), "Joy" + std::to_string(n + 1));
            for (const auto &[token, name] : {std::pair<const char *, const char *>{"hat:up", "JoyPovUp"},
                                              {"hat:down", "JoyPovDown"},
                                              {"hat:left", "JoyPovLeft"},
                                              {"hat:right", "JoyPovRight"}})
                names.emplace_back(token, name);
            return names;
        }();
        std::vector<InputButtonToken> tokens;
        for (const auto &[token, name] : kNames)
            tokens.push_back({token.c_str(), name.c_str()});
        return tokens;
    }();
    return kTokens;
}

bool InputKeyCodec::configure(const std::function<std::string(int code)> &nameOf) {
    _tokens.clear();
    _names.clear();
    std::map<std::string, int> codes;
    for (const auto &[token, code] : inputKeyTokens()) {
        const auto name = fs::toLower(nameOf(code));
        const auto [known, added] = codes.emplace(name, code);
        if (name.empty() || name == "none" || (!added && known->second != code)) {
            _tokens.clear();
            _names.clear();
            return false;
        }
        _tokens[name].push_back(token);
        _names[token] = name;
    }
    std::set<std::string> known;
    for (int code = 1; code < 256; ++code)
        known.insert(fs::toLower(nameOf(code)));
    for (const auto &[token, gameName] : inputButtonTokens())
        if (const auto name = fs::toLower(gameName); known.count(name) && !codes.count(name)) {
            _tokens[name].push_back(token);
            _names[token] = name;
        }
    return true;
}

const std::vector<std::string> &InputKeyCodec::tokens(const std::string &name) const {
    static const std::vector<std::string> kNone;
    const auto found = _tokens.find(name);
    return found == _tokens.end() ? kNone : found->second;
}

std::string InputKeyCodec::name(const std::string &token) const {
    const auto found = _names.find(token);
    return found == _names.end() ? std::string() : found->second;
}

namespace {
std::string trimmedLower(std::string text) {
    text.erase(0, text.find_first_not_of(' '));
    text.erase(text.find_last_not_of(' ') + 1);
    return fs::toLower(text);
}

// A token's place in an action's list: inputKeyTokens' order, then inputButtonTokens'.
size_t tokenRank(const std::string &token) {
    const auto &keys = inputKeyTokens();
    for (size_t i = 0; i < keys.size(); ++i)
        if (token == keys[i].token)
            return i;
    const auto &buttons = inputButtonTokens();
    for (size_t i = 0; i < buttons.size(); ++i)
        if (token == buttons[i].token)
            return keys.size() + i;
    return keys.size() + buttons.size();
}

bool sameKeys(std::vector<std::string> a, std::vector<std::string> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}
} // namespace

bool nativeKeyInventory(const std::map<std::string, Vm::InputEntry> &entries, const InputKeyCodec &codec,
                        const std::map<std::string, std::string> &expressions, NativeKeyInventory &out) {
    std::map<std::string, std::string> settings;
    for (const auto &[key, entry] : entries)
        settings.emplace(key, entry.value);
    std::map<std::string, std::string> aliases;
    if (!parseInputAliases(settings, aliases))
        return false;
    std::map<std::string, std::string> byExpression; // lowercase expression to binding key
    std::map<std::string, std::string> byId;         // action id to binding key
    for (const auto &[key, expression] : expressions) {
        if (!byExpression.emplace(trimmedLower(expression), key).second)
            return false;
        byId.emplace(key.substr(key.rfind('.') + 1), key);
    }
    NativeKeyInventory result;
    for (const auto &key : expressions)
        result.actions.emplace(key.first, std::vector<std::string>{});
    for (const auto &[name, entry] : entries) {
        const auto &tokens = codec.tokens(name);
        if (name.starts_with("aliases[") || tokens.empty() || entry.value.empty())
            continue;
        std::string action;
        if (const auto found = byExpression.find(trimmedLower(entry.value)); found != byExpression.end())
            action = found->second;
        else {
            auto id = movementInputAction(entry.value, aliases);
            if (id.empty())
                id = buttonInputAction(entry.value, aliases);
            if (const auto found = byId.find(id); !id.empty() && found != byId.end())
                action = found->second;
        }
        if (action.empty()) {
            result.occupied.insert(name);
            continue;
        }
        auto &list = result.actions.at(action);
        list.insert(list.end(), tokens.begin(), tokens.end());
        result.keyActions.emplace(name, action);
    }
    for (auto &[key, tokens] : result.actions)
        std::sort(tokens.begin(), tokens.end(),
                  [](const std::string &a, const std::string &b) { return tokenRank(a) < tokenRank(b); });
    out = std::move(result);
    return true;
}

FallenBindingAdapter::FallenBindingAdapter(Vm &vm, const std::function<std::string(int code)> &nameOf,
                                           std::map<std::string, std::string> expressions)
    : _vm(vm), _expressions(std::move(expressions)) {
    _valid = !_expressions.empty() && _codec.configure(nameOf);
}

void FallenBindingAdapter::preferOrder(const input::BindingSnapshot &order) {
    _order = order;
}

input::BindingSnapshot FallenBindingAdapter::ordered(input::BindingSnapshot snapshot) const {
    for (auto &[key, tokens] : snapshot)
        if (const auto preferred = _order.find(key); preferred != _order.end() && sameKeys(preferred->second, tokens))
            tokens = preferred->second;
    return snapshot;
}

bool FallenBindingAdapter::read(std::map<std::string, Vm::InputEntry> &entries, NativeKeyInventory &inventory) const {
    return _valid && !_recoveryRequired && _vm.effectiveInputSettings(entries) &&
           nativeKeyInventory(entries, _codec, _expressions, inventory);
}

input::BindingSnapshot FallenBindingAdapter::readBindings() const {
    std::map<std::string, Vm::InputEntry> entries;
    NativeKeyInventory inventory;
    return read(entries, inventory) ? ordered(inventory.actions) : input::BindingSnapshot{};
}

bool FallenBindingAdapter::storageUnchanged() const {
    std::map<std::string, Vm::InputEntry> entries;
    NativeKeyInventory inventory;
    return (!_vm.inputTransactionPending() || _vm.verifyInputTransaction()) && read(entries, inventory);
}

// The writes that give each changed action its keys: its present keys
// unbound, then its new ones given its expression. A new key must be free
// or one being unbound, Left and Right Shift, Ctrl and Alt come together,
// and the result must read back as asked.
bool FallenBindingAdapter::stage(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes,
                                 std::map<std::string, Vm::InputEntry> &entries,
                                 std::map<std::string, std::string> &writes) const {
    NativeKeyInventory inventory;
    if (_vm.inputTransactionPending() || !read(entries, inventory) || ordered(inventory.actions) != expected)
        return false;
    std::map<std::string, std::string> staged;
    for (const auto &[action, tokens] : changes) {
        if (!_expressions.count(action) || !input::validBindingList(tokens))
            return false;
        for (const auto &[name, owner] : inventory.keyActions)
            if (owner == action)
                staged[name] = "";
    }
    std::set<std::string> assigned;
    for (const auto &[action, tokens] : changes) {
        std::set<std::string> names;
        for (const auto &token : tokens) {
            const auto name = _codec.name(token);
            if (name.empty())
                return false;
            const auto &together = _codec.tokens(name);
            for (const auto &other : together)
                if (std::find(tokens.begin(), tokens.end(), other) == tokens.end())
                    return false;
            names.insert(name);
        }
        for (const auto &name : names) {
            const auto entry = entries.find(name);
            if (entry == entries.end() || !assigned.insert(name).second ||
                (!entry->second.value.empty() && !staged.count(name)))
                return false;
            staged[name] = _expressions.at(action);
        }
    }
    auto next = entries;
    for (const auto &[name, value] : staged)
        next.at(name).value = value;
    NativeKeyInventory readback;
    if (!nativeKeyInventory(next, _codec, _expressions, readback))
        return false;
    for (const auto &[action, tokens] : readback.actions) {
        const auto changed = changes.find(action);
        const auto &wanted = changed != changes.end() ? changed->second : expected.at(action);
        if (!sameKeys(tokens, wanted))
            return false;
    }
    for (auto it = staged.begin(); it != staged.end();)
        it = entries.at(it->first).value == it->second ? staged.erase(it) : std::next(it);
    writes = std::move(staged);
    return true;
}

bool FallenBindingAdapter::canApplyBindings(const input::BindingSnapshot &expected,
                                            const input::BindingSnapshot &changes) const {
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> writes;
    return stage(expected, changes, entries, writes);
}

bool FallenBindingAdapter::applyBindings(const input::BindingSnapshot &expected,
                                         const input::BindingSnapshot &changes) {
    std::map<std::string, Vm::InputEntry> entries;
    std::map<std::string, std::string> writes;
    if (!stage(expected, changes, entries, writes))
        return false;
    for (const auto &[action, tokens] : changes)
        _order[action] = tokens;
    if (writes.empty())
        return true;
    _before = expected;
    if (_vm.beginInputTransaction(entries, writes))
        return true;
    if (_vm.inputTransactionPending() && !_vm.rollbackInputTransaction())
        _recoveryRequired = true;
    return false;
}

bool FallenBindingAdapter::rollbackBindings(const input::BindingSnapshot &expected,
                                            const input::BindingSnapshot &previous) {
    auto restored = expected;
    for (const auto &[action, tokens] : previous)
        restored[action] = tokens;
    if (_recoveryRequired || restored != _before || readBindings() != expected || !_vm.rollbackInputTransaction()) {
        _recoveryRequired = true;
        return false;
    }
    for (const auto &[action, tokens] : previous)
        _order[action] = tokens;
    _before.clear();
    return true;
}

void FallenBindingAdapter::finishTransaction() {
    if (_vm.inputTransactionPending() && !_vm.commitInputTransaction())
        _recoveryRequired = true;
    _before.clear();
}

} // namespace reluva::unreal
