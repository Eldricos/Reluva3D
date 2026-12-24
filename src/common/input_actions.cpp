// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/input_actions.h"
#include "common/config.h"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace reluva::input {
namespace {
int integer(const std::string &s, int max) {
    int n = -1;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), n);
    return r.ec == std::errc{} && r.ptr == s.data() + s.size() && n >= 0 && n <= max ? n : -1;
}
uint32_t keyCode(const std::string &s) {
    if (s.size() == 1) {
        const unsigned char c = s[0];
        return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c >= 32 && c < 127 ? c : 0;
    }
    if (s.size() == 7 && s.starts_with("Keypad") && s[6] >= '0' && s[6] <= '9')
        return key::kKp0 + (s[6] - '0');
    if (s.size() > 1 && s[0] == 'F') {
        int n = integer(s.substr(1), 12);
        if (n > 0)
            return key::kF1 + n - 1;
    }
    const std::map<std::string, uint32_t> names = {{"Space", key::kSpace},
                                                   {"Enter", key::kReturn},
                                                   {"Tab", key::kTab},
                                                   {"Escape", key::kEscape},
                                                   {"Backspace", key::kBackspace},
                                                   {"Delete", key::kDelete},
                                                   {"UpArrow", key::kUp},
                                                   {"DownArrow", key::kDown},
                                                   {"LeftArrow", key::kLeft},
                                                   {"RightArrow", key::kRight},
                                                   {"Home", key::kHome},
                                                   {"End", key::kEnd},
                                                   {"PageUp", key::kPageUp},
                                                   {"PageDown", key::kPageDown},
                                                   {"Insert", key::kInsert},
                                                   {"LeftShift", key::kLShift},
                                                   {"RightShift", key::kRShift},
                                                   {"LeftCtrl", key::kLCtrl},
                                                   {"RightCtrl", key::kRCtrl},
                                                   {"LeftAlt", key::kLAlt},
                                                   {"RightAlt", key::kRAlt},
                                                   {"KeypadDecimal", key::kKpPeriod},
                                                   {"KeypadEnter", key::kKpEnter},
                                                   {"KeypadAdd", key::kKpPlus},
                                                   {"KeypadSubtract", key::kKpMinus},
                                                   {"KeypadMultiply", key::kKpMultiply},
                                                   {"KeypadDivide", key::kKpDivide},
                                                   // As the launcher's key capture names them.
                                                   {"Comma", ','},
                                                   {"Period", '.'},
                                                   {"Minus", '-'},
                                                   {"Equal", '='},
                                                   {"Slash", '/'},
                                                   {"LeftBracket", '['},
                                                   {"RightBracket", ']'},
                                                   {"Semicolon", ';'},
                                                   {"Apostrophe", '\''},
                                                   {"Backslash", '\\'},
                                                   {"GraveAccent", '`'},
                                                   {"ScrollLock", key::kScrollLock}};
    auto it = names.find(s);
    return it == names.end() ? 0 : it->second;
}
uint32_t parseKey(std::string s, uint16_t &mods) {
    mods = 0;
    for (const auto &[prefix, bit] : std::vector<std::pair<std::string, uint16_t>>{
             {"Ctrl+", keymod::kCtrl}, {"Shift+", keymod::kShift}, {"Alt+", keymod::kAlt}}) {
        if (s.starts_with(prefix)) {
            mods |= bit;
            s.erase(0, prefix.size());
        }
    }
    return keyCode(s);
}
int padButton(const std::string &s) {
    const std::vector<std::string> names = {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",
                                            "GamepadBack",     "GamepadGuide",     "GamepadStart",    "GamepadL3",
                                            "GamepadR3",       "GamepadL1",        "GamepadR1",       "GamepadDpadUp",
                                            "GamepadDpadDown", "GamepadDpadLeft",  "GamepadDpadRight"};
    const auto it = std::find(names.begin(), names.end(), s);
    return it == names.end() ? -1 : static_cast<int>(it - names.begin());
}
int axisCode(std::string s, int &direction, int max) {
    direction = 0;
    if (!s.empty() && (s.back() == '+' || s.back() == '-')) {
        direction = s.back() == '+' ? 1 : -1;
        s.pop_back();
    }
    return integer(s, max);
}
float directional(float v, int direction) {
    if (!std::isfinite(v))
        return 0;
    return direction ? std::max(0.0f, v * direction) : v;
}
uint16_t modifierFor(uint32_t k) {
    return k == key::kLShift || k == key::kRShift ? keymod::kShift
           : k == key::kLCtrl || k == key::kRCtrl ? keymod::kCtrl
           : k == key::kLAlt || k == key::kRAlt   ? keymod::kAlt
                                                  : 0;
}
} // namespace
std::vector<std::string> boundWith(const Action &action, const std::string &token) {
    std::vector<std::string> group{token};
    for (const auto &together : action.boundTogether)
        if (std::find(together.begin(), together.end(), token) != together.end())
            for (const auto &other : together)
                if (other != token)
                    group.push_back(other);
    return group;
}

bool actionsConflict(const Action &a, const Action &b) {
    const auto &ac = a.conflictContext.empty() ? a.context : a.conflictContext;
    const auto &bc = b.conflictContext.empty() ? b.context : b.conflictContext;
    return ac == bc && (a.conflictGroup.empty() || a.conflictGroup != b.conflictGroup);
}

std::vector<std::string> bindings(const std::string &s) {
    std::vector<std::string> result;
    size_t pos = 0;
    while (pos < s.size() && result.size() < 32) {
        const auto end = s.find(';', pos);
        auto token = s.substr(pos, end == std::string::npos ? end : end - pos);
        if (validBinding(token) && std::find(result.begin(), result.end(), token) == result.end())
            result.push_back(token);
        if (end == std::string::npos)
            break;
        pos = end + 1;
    }
    return result;
}
std::string encodeBindings(const std::vector<std::string> &values) {
    std::string result;
    for (const auto &v : values)
        if (validBinding(v)) {
            if (!result.empty())
                result += ';';
            result += v;
        }
    return result;
}
bool validBinding(const std::string &s) {
    uint16_t mods = 0;
    int direction = 0;
    if (s == "clutch:1" || s == "clutch:2")
        return true;
    for (const std::string prefix : {"pedalaxis:", "pedalaxis2:", "shifteraxis:", "shifteraxis2:"})
        if (s.starts_with(prefix))
            return axisCode(s.substr(prefix.size()), direction, 31) >= 0;
    for (const std::string prefix : {"pedalbutton:", "pedalbutton2:", "shifterbutton:", "shifterbutton2:"})
        if (s.starts_with(prefix))
            return integer(s.substr(prefix.size()), 31) >= 0;
    if (s.starts_with("key:"))
        return parseKey(s.substr(4), mods) != 0;
    if (s.starts_with("pad:"))
        return padButton(s.substr(4)) >= 0;
    if (s.starts_with("pad2:"))
        return padButton(s.substr(5)) >= 0;
    if (s.starts_with("axis:"))
        return axisCode(s.substr(5), direction, 5) >= 0;
    if (s.starts_with("axis2:"))
        return axisCode(s.substr(6), direction, 5) >= 0;
    if (s.starts_with("physicalaxis:"))
        return axisCode(s.substr(13), direction, 31) >= 0;
    if (s.starts_with("physicalaxis2:"))
        return axisCode(s.substr(14), direction, 31) >= 0;
    if (s.starts_with("physical:"))
        return integer(s.substr(9), 31) >= 0;
    if (s.starts_with("physical2:"))
        return integer(s.substr(10), 31) >= 0;
    if (s.starts_with("joyaxis2:"))
        return axisCode(s.substr(9), direction, 31) >= 0;
    if (s.starts_with("joybutton2:"))
        return integer(s.substr(11), 31) >= 0;
    if (s.starts_with("hat2:"))
        return s == "hat2:up" || s == "hat2:down" || s == "hat2:left" || s == "hat2:right";
    if (s.starts_with("joyaxis:"))
        return axisCode(s.substr(8), direction, 31) >= 0;
    if (s.starts_with("joybutton:"))
        return integer(s.substr(10), 31) >= 0;
    if (s.starts_with("hat:"))
        return s == "hat:up" || s == "hat:down" || s == "hat:left" || s == "hat:right";
    return s == "mouse:left" || s == "mouse:right" || s == "mouse:middle" || s == "wheel:up" || s == "wheel:down" ||
           s == "motion:x" || s == "motion:y" || s == "motion:x+" || s == "motion:x-" || s == "motion:y+" ||
           s == "motion:y-";
}
uint32_t boundKey(const std::string &token, uint16_t &mods) {
    mods = 0;
    return token.starts_with("key:") ? parseKey(token.substr(4), mods) : 0;
}
bool bindingsConflict(const std::string &a, const std::string &b) {
    if (!validBinding(a) || !validBinding(b))
        return false;
    if (a == b)
        return true;
    if (a.starts_with("key:") && b.starts_with("key:")) {
        uint16_t am = 0;
        uint16_t bm = 0;
        const auto ak = parseKey(a.substr(4), am);
        const auto bk = parseKey(b.substr(4), bm);
        return ak == bk && (am & ~modifierFor(ak)) == (bm & ~modifierFor(bk));
    }
    for (const auto *prefix : {"axis:", "axis2:", "joyaxis:", "joyaxis2:", "physicalaxis:", "physicalaxis2:",
                               "pedalaxis:", "pedalaxis2:", "shifteraxis:", "shifteraxis2:"}) {
        if (a.starts_with(prefix) && b.starts_with(prefix)) {
            int ad = 0;
            int bd = 0;
            const auto ai = axisCode(a.substr(std::char_traits<char>::length(prefix)), ad, 31);
            const auto bi = axisCode(b.substr(std::char_traits<char>::length(prefix)), bd, 31);
            return ai == bi && (ad == 0 || bd == 0 || ad == bd);
        }
    }
    if (a.starts_with("motion:") && b.starts_with("motion:"))
        return a[7] == b[7] && (a.size() == 8 || b.size() == 8 || a.back() == b.back());
    for (const auto *prefix : {"physical:", "physical2:", "joybutton:", "joybutton2:", "pedalbutton:", "pedalbutton2:",
                               "shifterbutton:", "shifterbutton2:"})
        if (a.starts_with(prefix) && b.starts_with(prefix))
            return integer(a.substr(std::char_traits<char>::length(prefix)), 31) ==
                   integer(b.substr(std::char_traits<char>::length(prefix)), 31);
    return false;
}

bool bindingsConflict(const std::string &a, const std::string &b, const BindingAliases &aliases) {
    if (bindingsConflict(a, b))
        return true;
    for (const auto &[standard, raw] : aliases)
        if ((bindingsConflict(a, standard) && bindingsConflict(b, raw)) ||
            (bindingsConflict(b, standard) && bindingsConflict(a, raw)))
            return true;
    // Join hardware and event aliases through a shared normalized endpoint.
    // Do not take an unrestricted transitive closure: a full axis can overlap
    // both directions without making those directions equivalent.
    auto eventToken = [](const std::string &t) {
        return t.starts_with("joybutton:") || t.starts_with("joybutton2:") || t.starts_with("joyaxis:") ||
               t.starts_with("joyaxis2:") || t.starts_with("hat:") || t.starts_with("hat2:");
    };
    for (const auto &[standard, event] : aliases) {
        if (!eventToken(event) || eventToken(standard))
            continue;
        for (const auto &[mapped, physical] : aliases) {
            if (eventToken(mapped) || eventToken(physical))
                continue;
            if (bindingsConflict(standard, mapped) && ((bindingsConflict(a, physical) && bindingsConflict(b, event)) ||
                                                       (bindingsConflict(b, physical) && bindingsConflict(a, event))))
                return true;
        }
    }
    return false;
}

bool reservesNativeBinding(const std::vector<std::string> &bindings, const std::string &token,
                           const BindingAliases &aliases) {
    return std::any_of(bindings.begin(), bindings.end(),
                       [&](const auto &binding) { return bindingsConflict(binding, token, aliases); });
}

bool reservesNativeKey(const std::vector<std::string> &bindings, uint32_t key) {
    return key != 0 && std::any_of(bindings.begin(), bindings.end(), [&](const auto &binding) {
               uint16_t mods = 0;
               return binding.starts_with("key:") && parseKey(binding.substr(4), mods) == key;
           });
}

float unreservedMouseMotion(const std::vector<std::string> &bindings, char axis, float delta) {
    if (delta == 0 || (axis != 'x' && axis != 'y'))
        return delta;
    const auto token = std::string("motion:") + axis + (delta < 0 ? "-" : "+");
    return reservesNativeBinding(bindings, token, {}) ? 0.0f : delta;
}

void maskReservedController(GamepadState &state, const std::vector<std::string> &reserved,
                            const BindingAliases &eventAliases, uint32_t axisMask, uint32_t buttonMask, int player) {
    if (reserved.empty() || player < 0 || player > 1)
        return;
    const std::string suffix = player ? "2:" : ":";
    BindingAliases aliases = state.bindingAliases;
    aliases.insert(aliases.end(), eventAliases.begin(), eventAliases.end());
    for (int axis = 0; axis < 6; ++axis) {
        if (!(axisMask & (1u << axis)))
            continue;
        const auto token = "axis" + suffix + std::to_string(axis) + (state.axes[axis] < 0 ? "-" : "+");
        if (reservesNativeBinding(reserved, token, aliases))
            state.axes[axis] = 0;
    }
    const char *names[] = {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",
                           "GamepadBack",     "GamepadGuide",     "GamepadStart",    "GamepadL3",
                           "GamepadR3",       "GamepadL1",        "GamepadR1",       "GamepadDpadUp",
                           "GamepadDpadDown", "GamepadDpadLeft",  "GamepadDpadRight"};
    for (int button = 0; button < kPadButtons; ++button)
        if ((buttonMask & (1u << button)) && reservesNativeBinding(reserved, "pad" + suffix + names[button], aliases))
            state.buttons &= ~(1u << button);
}

void addNormalizedEventAliases(BindingAliases &aliases, int player) {
    if (player < 0 || player > 1)
        return;
    const std::string suffix = player ? "2:" : ":";
    const char *names[] = {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",
                           "GamepadBack",     "GamepadGuide",     "GamepadStart",    "GamepadL3",
                           "GamepadR3",       "GamepadL1",        "GamepadR1",       "GamepadDpadUp",
                           "GamepadDpadDown", "GamepadDpadLeft",  "GamepadDpadRight"};
    for (int i = 0; i < kPadButtons; ++i)
        aliases.emplace_back("pad" + suffix + names[i], "joybutton" + suffix + std::to_string(i));
    for (int i = 0; i < 6; ++i)
        for (const char *direction : {"+", "-"})
            aliases.emplace_back("axis" + suffix + std::to_string(i) + direction,
                                 "joyaxis" + suffix + std::to_string(i) + direction);
    const char *directions[] = {"up", "down", "left", "right"};
    for (int i = 0; i < 4; ++i) {
        aliases.emplace_back("pad" + suffix + names[kPadUp + i], "hat" + suffix + directions[i]);
        aliases.emplace_back("joybutton" + suffix + std::to_string(kPadUp + i), "hat" + suffix + directions[i]);
    }
}

void addAxisAliases(BindingAliases &aliases, const std::string &standard, const std::string &raw, float inputMin,
                    float inputMax, float outputMin, float outputMax) {
    if (!std::isfinite(inputMin) || !std::isfinite(inputMax) || !std::isfinite(outputMin) ||
        !std::isfinite(outputMax) || inputMin == inputMax || outputMin == outputMax)
        return;
    // Split the input interval at the point mapped to output zero. A
    // half-axis mapping may never reach zero, in which case use its endpoint.
    const float zero = std::clamp(-outputMin / (outputMax - outputMin), 0.0f, 1.0f);
    const float middle = inputMin + zero * (inputMax - inputMin);
    auto add = [&](const char *direction, float a, float b) {
        const auto token = standard + direction;
        if (!validBinding(token) || !validBinding(raw))
            return;
        if (std::max(a, b) > 0)
            aliases.emplace_back(token, raw + "+");
        if (std::min(a, b) < 0)
            aliases.emplace_back(token, raw + "-");
    };
    if (outputMin > 0)
        add("+", inputMin, middle);
    if (outputMin < 0)
        add("-", inputMin, middle);
    if (outputMax > 0)
        add("+", middle, inputMax);
    if (outputMax < 0)
        add("-", middle, inputMax);
}

void addPedalAliases(BindingAliases &aliases, const std::string &standard, const std::string &raw, float rest,
                     float full) {
    if (!validBinding(standard) || !validBinding(raw) || !std::isfinite(rest) || !std::isfinite(full) ||
        std::abs(full - rest) < .05f)
        return;
    // Raw directional inputs are measured from zero, not the pedal rest.
    // A nonzero rest may already activate a raw binding, so conservatively
    // include each sign present anywhere in the measured travel.
    if (std::max(rest, full) > 0)
        aliases.emplace_back(standard, raw + "+");
    if (std::min(rest, full) < 0)
        aliases.emplace_back(standard, raw + "-");
}

std::string bindingKey(const Action &action) {
    return "binding." + action.context + "." + action.id;
}

bool validBindingList(const std::vector<std::string> &tokens) {
    if (tokens.size() > 32)
        return false;
    std::set<std::string> seen;
    for (const auto &token : tokens)
        if (!validBinding(token) || !seen.insert(token).second)
            return false;
    return true;
}

BindingSyncPlan reconcileBindings(const std::vector<Action> &actions, const BindingSnapshot &baseline,
                                  const BindingSnapshot &launcher, const BindingSnapshot &native) {
    BindingSyncPlan plan;
    for (const auto &action : actions) {
        const auto key = bindingKey(action);
        const auto b = baseline.find(key);
        const auto l = launcher.find(key);
        const auto n = native.find(key);
        if (l == launcher.end() || n == native.end() || !validBindingList(l->second) || !validBindingList(n->second)) {
            plan.unavailable.insert(key);
            continue;
        }
        if (l->second == n->second)
            continue;
        if (b == baseline.end() || !validBindingList(b->second)) {
            plan.conflicts.insert(key);
            continue;
        }
        if (l->second == b->second)
            plan.toLauncher.emplace(key, n->second);
        else if (n->second == b->second)
            plan.toNative.emplace(key, l->second);
        else
            plan.conflicts.insert(key);
    }
    return plan;
}

namespace {
bool decodeExact(const std::string &value, std::vector<std::string> &tokens) {
    tokens = bindings(value);
    return encodeBindings(tokens) == value && validBindingList(tokens);
}
} // namespace

ScopedBinding scopedBinding(const Action &action, const BindingSettings &global, const BindingSettings &engine,
                            const BindingSettings &target) {
    const auto key = bindingKey(action);
    ScopedBinding result;
    for (const auto &[origin, settings] : std::vector<std::pair<BindingOrigin, const BindingSettings *>>{
             {BindingOrigin::kTarget, &target}, {BindingOrigin::kEngine, &engine}, {BindingOrigin::kGlobal, &global}}) {
        const auto it = settings->find(key);
        if (it == settings->end())
            continue;
        result.origin = origin;
        result.valid = decodeExact(it->second, result.tokens);
        return result;
    }
    result.tokens = action.defaultBindings;
    result.valid = validBindingList(result.tokens);
    return result;
}

BindingSnapshot decodeBindingSnapshot(const std::vector<Action> &actions, const BindingSettings &settings,
                                      std::set<std::string> &invalid) {
    BindingSnapshot result;
    invalid.clear();
    for (const auto &action : actions) {
        const auto key = bindingKey(action);
        const auto it = settings.find(key);
        if (it == settings.end())
            continue;
        std::vector<std::string> tokens;
        if (decodeExact(it->second, tokens))
            result.emplace(key, std::move(tokens));
        else
            invalid.insert(key);
    }
    return result;
}

BindingSnapshot acknowledgedBindings(const std::vector<Action> &actions, const BindingSnapshot &launcher,
                                     const BindingSnapshot &native) {
    BindingSnapshot result;
    for (const auto &action : actions) {
        const auto key = bindingKey(action);
        const auto l = launcher.find(key);
        const auto n = native.find(key);
        if (l != launcher.end() && n != native.end() && l->second == n->second && validBindingList(l->second))
            result.emplace(key, l->second);
    }
    return result;
}

std::set<std::string> newBindingConflicts(const std::vector<Action> &actions, const BindingSnapshot &before,
                                          const BindingSnapshot &after, const BindingAliases &aliases) {
    std::set<std::string> result;
    for (size_t i = 0; i < actions.size(); ++i) {
        const auto a = bindingKey(actions[i]);
        const auto nextA = after.find(a);
        if (nextA == after.end())
            continue;
        for (size_t j = i + 1; j < actions.size(); ++j) {
            const auto b = bindingKey(actions[j]);
            const auto nextB = after.find(b);
            if (a == b || nextB == after.end() || !actionsConflict(actions[i], actions[j]))
                continue;
            const auto oldA = before.find(a);
            const auto oldB = before.find(b);
            for (const auto &x : nextA->second)
                for (const auto &y : nextB->second) {
                    if (!bindingsConflict(x, y, aliases))
                        continue;
                    const bool unchanged =
                        oldA != before.end() && oldB != before.end() &&
                        std::find(oldA->second.begin(), oldA->second.end(), x) != oldA->second.end() &&
                        std::find(oldB->second.begin(), oldB->second.end(), y) != oldB->second.end();
                    if (!unchanged) {
                        result.insert(a);
                        result.insert(b);
                    }
                }
        }
    }
    return result;
}

BindingSettings encodeBindingBaseline(const BindingSnapshot &snapshot) {
    BindingSettings result;
    for (const auto &[key, tokens] : snapshot)
        if (key.starts_with("binding.") && validBindingList(tokens))
            result.emplace("sync." + key, encodeBindings(tokens));
    return result;
}

BindingSnapshot decodeBindingBaseline(const std::vector<Action> &actions, const BindingSettings &target,
                                      std::set<std::string> &invalid) {
    BindingSettings encoded;
    for (const auto &action : actions) {
        const auto key = bindingKey(action);
        const auto it = target.find("sync." + key);
        if (it != target.end())
            encoded.emplace(key, it->second);
    }
    return decodeBindingSnapshot(actions, encoded, invalid);
}

namespace {
BindingSnapshot withChanges(BindingSnapshot snapshot, const BindingSnapshot &changes) {
    for (const auto &[key, tokens] : changes)
        snapshot[key] = tokens;
    return snapshot;
}

BindingSnapshot previousValues(const BindingSnapshot &snapshot, const BindingSnapshot &changes) {
    BindingSnapshot result;
    for (const auto &[key, tokens] : changes)
        result.emplace(key, snapshot.at(key));
    return result;
}
} // namespace

ConfigBindingAdapter::ConfigBindingAdapter(Config &config, std::string target, std::vector<Action> actions)
    : _config(config), _target(std::move(target)), _actions(std::move(actions)) {
}

bool ConfigBindingAdapter::validTarget() const {
    return !_target.empty() && _target != Config::kGlobalSection && !Config::isEngineSection(_target) &&
           _config.hasSection(_target) && !_config.get(_target, "engine").empty();
}

BindingSnapshot ConfigBindingAdapter::readBindings() const {
    BindingSnapshot result;
    if (!validTarget())
        return result;
    const auto global = _config.values(Config::kGlobalSection);
    const auto engine = _config.values(Config::engineSection(_config.get(_target, "engine")));
    const auto target = _config.values(_target);
    for (const auto &action : _actions) {
        const auto value = scopedBinding(action, global, engine, target);
        if (value.valid)
            result.emplace(bindingKey(action), value.tokens);
    }
    return result;
}

BindingSnapshot ConfigBindingAdapter::readBaseline(std::set<std::string> &invalid) const {
    return decodeBindingBaseline(_actions, validTarget() ? _config.values(_target) : BindingSettings{}, invalid);
}

bool ConfigBindingAdapter::storageUnchanged() const {
    return validTarget() && _config.fileUnchanged();
}

bool ConfigBindingAdapter::canApplyBindings(const BindingSnapshot &expected, const BindingSnapshot &changes) const {
    if (!validTarget() || !_config.fileUnchanged() || _pending || readBindings() != expected)
        return false;
    for (const auto &[key, tokens] : changes)
        if (!expected.count(key) || !validBindingList(tokens) ||
            std::none_of(_actions.begin(), _actions.end(), [&](const Action &a) { return bindingKey(a) == key; }))
            return false;
    return true;
}

bool ConfigBindingAdapter::applyBindings(const BindingSnapshot &expected, const BindingSnapshot &changes) {
    if (!canApplyBindings(expected, changes))
        return false;
    Config next = _config;
    for (const auto &[key, tokens] : changes)
        next.set(_target, key, encodeBindings(tokens));
    if (next.save())
        return false;
    _before = _config.values(_target);
    _written = next.values(_target);
    _config = std::move(next);
    _pending = true;
    return true;
}

bool ConfigBindingAdapter::rollbackBindings(const BindingSnapshot &expected, const BindingSnapshot &previous) {
    if (!_pending || readBindings() != expected || _config.values(_target) != _written)
        return false;
    Config next = _config;
    for (const auto &[key, tokens] : previous) {
        const auto it = _before.find(key);
        if (it == _before.end())
            next.unset(_target, key);
        else
            next.set(_target, key, it->second);
    }
    if (next.save())
        return false;
    _config = std::move(next);
    finishTransaction();
    return true;
}

bool ConfigBindingAdapter::saveBaseline(const BindingSnapshot &baseline) {
    if (!validTarget() || (_pending && _config.values(_target) != _written))
        return false;
    Config next = _config;
    for (const auto &[key, tokens] : baseline) {
        if (!validBindingList(tokens) ||
            std::none_of(_actions.begin(), _actions.end(), [&](const Action &a) { return bindingKey(a) == key; }))
            return false;
        next.set(_target, "sync." + key, encodeBindings(tokens));
    }
    if (next.save())
        return false;
    _config = std::move(next);
    return true;
}

void ConfigBindingAdapter::finishTransaction() {
    _pending = false;
    _before.clear();
    _written.clear();
}

BindingSnapshot bindingAuthorityBaseline(const std::vector<Action> &actions, const BindingSnapshot &launcher,
                                         const BindingSnapshot &native, BindingSyncAuthority authority) {
    BindingSnapshot result;
    for (const auto &action : actions) {
        const auto key = bindingKey(action);
        const auto l = launcher.find(key);
        const auto n = native.find(key);
        if (l == launcher.end() || n == native.end() || !validBindingList(l->second) || !validBindingList(n->second))
            continue;
        result.emplace(key, authority == BindingSyncAuthority::kNative ? l->second : n->second);
    }
    return result;
}

bool bindingResolutionBaseline(const std::vector<Action> &actions, const BindingSnapshot &baseline,
                               const BindingSnapshot &launcher, const BindingSnapshot &native,
                               const BindingConflictResolution &resolution, BindingSnapshot &comparison) {
    if (resolution.baseline != baseline || resolution.launcher != launcher || resolution.native != native)
        return false;
    const auto plan = reconcileBindings(actions, baseline, launcher, native);
    if (plan.conflicts.empty() || resolution.choices.size() != plan.conflicts.size())
        return false;
    auto selected = baseline;
    for (const auto &[key, authority] : resolution.choices) {
        if (!plan.conflicts.count(key))
            return false;
        const auto l = launcher.find(key);
        const auto n = native.find(key);
        if (l == launcher.end() || n == native.end() || !validBindingList(l->second) || !validBindingList(n->second))
            return false;
        switch (authority) {
        case BindingSyncAuthority::kNative:
            selected[key] = l->second;
            break;
        case BindingSyncAuthority::kLauncher:
            selected[key] = n->second;
            break;
        default:
            return false;
        }
    }
    comparison = std::move(selected);
    return true;
}

BindingSyncResult BindingSyncCoordinator::synchronize(const std::vector<Action> &actions,
                                                      const BindingSnapshot &baseline, LauncherBindingAdapter &launcher,
                                                      NativeBindingAdapter &native, const BindingAliases &aliases,
                                                      bool forceBaselineSave) {
    BindingSyncResult result;
    if (_busy) {
        result.status = BindingSyncStatus::kBusy;
        return result;
    }
    _busy = true;
    struct BusyGuard {
        bool &busy;
        ~BusyGuard() { busy = false; }
    } guard{_busy};

    if (!launcher.storageUnchanged() || !native.storageUnchanged())
        return result;
    const auto oldLauncher = launcher.readBindings();
    const auto oldNative = native.readBindings();
    result.plan = reconcileBindings(actions, baseline, oldLauncher, oldNative);
    const auto &plan = result.plan;
    const auto nextLauncher = withChanges(oldLauncher, plan.toLauncher);
    const auto nextNative = withChanges(oldNative, plan.toNative);
    const auto launcherConflicts = newBindingConflicts(actions, oldLauncher, nextLauncher, aliases);
    const auto nativeConflicts = newBindingConflicts(actions, oldNative, nextNative, aliases);
    result.plan.conflicts.insert(launcherConflicts.begin(), launcherConflicts.end());
    result.plan.conflicts.insert(nativeConflicts.begin(), nativeConflicts.end());
    if (!plan.conflicts.empty()) {
        result.status = BindingSyncStatus::kConflict;
        return result;
    }
    const bool launcherTakes = plan.toLauncher.empty() || launcher.canApplyBindings(oldLauncher, plan.toLauncher);
    const bool nativeTakes = plan.toNative.empty() || native.canApplyBindings(oldNative, plan.toNative);
    if (!launcherTakes || !nativeTakes) {
        // Which changes, alone, each side won't take, for the message.
        for (const auto &[key, tokens] : launcherTakes ? BindingSnapshot{} : plan.toLauncher)
            if (!launcher.canApplyBindings(oldLauncher, {{key, tokens}}))
                result.plan.refused.insert(key);
        for (const auto &[key, tokens] : nativeTakes ? BindingSnapshot{} : plan.toNative)
            if (!native.canApplyBindings(oldNative, {{key, tokens}}))
                result.plan.refused.insert(key);
        return result;
    }

    bool nativeWritten = false;
    bool launcherWritten = false;
    auto rollback = [&] {
        bool restored = true;
        if (launcherWritten)
            restored =
                launcher.rollbackBindings(nextLauncher, previousValues(oldLauncher, plan.toLauncher)) && restored;
        if (nativeWritten)
            restored = native.rollbackBindings(nextNative, previousValues(oldNative, plan.toNative)) && restored;
        result.status = restored && launcher.storageUnchanged() && native.storageUnchanged() &&
                                launcher.readBindings() == oldLauncher && native.readBindings() == oldNative
                            ? BindingSyncStatus::kFailed
                            : BindingSyncStatus::kRecoveryRequired;
    };
    if (!plan.toNative.empty()) {
        if (!native.applyBindings(oldNative, plan.toNative)) {
            rollback();
            return result;
        }
        nativeWritten = true;
    }
    if (!plan.toLauncher.empty()) {
        if (!launcher.applyBindings(oldLauncher, plan.toLauncher)) {
            rollback();
            return result;
        }
        launcherWritten = true;
    }
    if (!launcher.storageUnchanged() || !native.storageUnchanged() || launcher.readBindings() != nextLauncher ||
        native.readBindings() != nextNative) {
        rollback();
        return result;
    }
    auto acknowledged = baseline;
    for (const auto &[key, tokens] : acknowledgedBindings(actions, nextLauncher, nextNative))
        acknowledged[key] = tokens;
    if ((forceBaselineSave || acknowledged != baseline) && !launcher.saveBaseline(acknowledged)) {
        rollback();
        return result;
    }
    const bool launcherFinished = launcher.finishTransactionChecked();
    const bool nativeFinished = native.finishTransactionChecked();
    // The baseline is already saved and either checkpoint may be released.
    // Do not attempt a partial rollback or report successful synchronization.
    result.status =
        launcherFinished && nativeFinished ? BindingSyncStatus::kApplied : BindingSyncStatus::kRecoveryRequired;
    return result;
}

void Resolver::configure(const std::vector<Action> &actions, const std::map<std::string, std::string> &settings) {
    clear();
    _actions.clear();
    _aliases.clear();
    for (const auto &a : actions) {
        const auto it = settings.find(bindingKey(a));
        _actions.push_back(
            {a, it == settings.end() ? bindings(encodeBindings(a.defaultBindings)) : bindings(it->second)});
    }
}
void Resolver::setBindingAliases(BindingAliases aliases) {
    _aliases = std::move(aliases);
}
void Resolver::setContext(std::string c) {
    if (_context != c) {
        clear();
        _context = std::move(c);
    }
}
void Resolver::clearEventSuppression() {
    for (int i = 0; i < 2; ++i) {
        _suppressedButtons[i] = 0;
        _suppressedHat[i] = 0;
        _suppressedAxes[i].clear();
    }
}
void Resolver::beginFrame() {
    _wheel = _mouseX = _mouseY = 0;
    clearEventSuppression();
}
void Resolver::clear() {
    _keys.clear();
    _mods = 0;
    _mouse = 0;
    for (int i = 0; i < 2; ++i) {
        _joyButtons[i] = 0;
        _hat[i] = 0;
        _joyAxes[i].clear();
        _pads[i] = {};
    }
    beginFrame();
}
void Resolver::controller(int player, const GamepadState *state) {
    if (player >= 0 && player < 2)
        _pads[player] = state ? *state : GamepadState{};
}
void Resolver::event(const Event &e) {
    const int player = e.joyPlayer;
    if ((e.type == EventType::kJoyAxis || e.type == EventType::kJoyButtonDown || e.type == EventType::kJoyButtonUp ||
         e.type == EventType::kJoyHat || e.type == EventType::kJoyRemoved) &&
        (player < 0 || player >= 2))
        return;
    switch (e.type) {
    case EventType::kFocusLost:
        clear();
        break;
    case EventType::kKeyDown:
        _keys.insert(e.key);
        _mods = e.mods;
        break;
    case EventType::kKeyUp:
        _keys.erase(e.key);
        _mods = e.mods;
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        if (e.button == MouseButton::kLeft || e.button == MouseButton::kRight || e.button == MouseButton::kMiddle) {
            const auto bit = 1u << static_cast<unsigned>(e.button);
            if (e.type == EventType::kMouseDown)
                _mouse |= bit;
            else
                _mouse &= ~bit;
        }
        break;
    case EventType::kMouseWheel:
        if (std::isfinite(_wheel + e.wheelY))
            _wheel += e.wheelY;
        break;
    case EventType::kMouseMove:
        if (std::isfinite(_mouseX + e.moveX))
            _mouseX += e.moveX;
        if (std::isfinite(_mouseY + e.moveY))
            _mouseY += e.moveY;
        break;
    case EventType::kJoyAxis:
        if (e.joyAxis >= 0 && e.joyAxis < 32)
            _joyAxes[player][e.joyAxis] = std::clamp(e.joyValue / 32767.0f, -1.0f, 1.0f);
        break;
    case EventType::kJoyButtonDown:
        if (e.joyButton >= 0 && e.joyButton < 32)
            _joyButtons[player] |= 1u << e.joyButton;
        break;
    case EventType::kJoyButtonUp:
        if (e.joyButton >= 0 && e.joyButton < 32)
            _joyButtons[player] &= ~(1u << e.joyButton);
        break;
    case EventType::kJoyHat:
        _hat[player] = e.joyHat & (joyhat::kUp | joyhat::kDown | joyhat::kLeft | joyhat::kRight);
        break;
    case EventType::kJoyRemoved:
        _joyAxes[player].clear();
        _joyButtons[player] = 0;
        _hat[player] = 0;
        _pads[player] = {};
        _suppressedButtons[player] = 0;
        _suppressedHat[player] = 0;
        _suppressedAxes[player].clear();
        break;
    default:
        break;
    }
}
float Resolver::tokenValue(const std::string &s) const {
    uint16_t mods = 0;
    int direction = 0;
    if (s == "clutch:1" || s == "clutch:2")
        return directional(_pads[s.back() == '2'].clutch, 0);
    for (int player = 0; player < 2; ++player) {
        for (const bool pedal : {true, false}) {
            const auto &aux = pedal ? _pads[player].pedals : _pads[player].shifter;
            const std::string base = pedal ? "pedal" : "shifter";
            const std::string suffix = player ? "2:" : ":";
            const std::string axis = base + "axis" + suffix;
            const std::string button = base + "button" + suffix;
            if (s.starts_with(axis)) {
                const int n = axisCode(s.substr(axis.size()), direction, 31);
                return aux.connected && n >= 0 && n < aux.axisCount ? directional(aux.axes[n], direction) : 0;
            }
            if (s.starts_with(button)) {
                const int n = integer(s.substr(button.size()), 31);
                return aux.connected && n >= 0 && (aux.buttons & (1u << n)) ? 1 : 0;
            }
        }
    }
    if (s.starts_with("key:")) {
        const auto k = parseKey(s.substr(4), mods);
        const uint16_t self = modifierFor(k);
        return k && _keys.count(k) && (_mods & ~self) == (mods & ~self) ? 1 : 0;
    }
    if (s.starts_with("pad:") || s.starts_with("pad2:")) {
        const bool second = s.starts_with("pad2:");
        const int n = padButton(s.substr(second ? 5 : 4));
        return n >= 0 && (_pads[second].buttons & (1u << n)) ? 1 : 0;
    }
    if (s.starts_with("axis:") || s.starts_with("axis2:")) {
        const bool second = s.starts_with("axis2:");
        const int n = axisCode(s.substr(second ? 6 : 5), direction, 5);
        return n < 0 ? 0 : directional(_pads[second].axes[n], direction);
    }
    if (s.starts_with("physicalaxis:") || s.starts_with("physicalaxis2:")) {
        const bool second = s.starts_with("physicalaxis2:");
        const int n = axisCode(s.substr(second ? 14 : 13), direction, 31);
        return n < 0 ? 0 : directional(_pads[second].physicalAxes[n], direction);
    }
    if (s.starts_with("physical:") || s.starts_with("physical2:")) {
        const bool second = s.starts_with("physical2:");
        const int n = integer(s.substr(second ? 10 : 9), 31);
        return n >= 0 && (_pads[second].physicalButtons & (1u << n)) ? 1 : 0;
    }
    if (s.starts_with("joyaxis:") || s.starts_with("joyaxis2:")) {
        const bool second = s.starts_with("joyaxis2:");
        const int n = axisCode(s.substr(second ? 9 : 8), direction, 31);
        const auto it = _joyAxes[second].find(n);
        return it == _joyAxes[second].end() || _suppressedAxes[second].count(n) ? 0
                                                                                : directional(it->second, direction);
    }
    if (s.starts_with("joybutton:") || s.starts_with("joybutton2:")) {
        const bool second = s.starts_with("joybutton2:");
        const int n = integer(s.substr(second ? 11 : 10), 31);
        return n >= 0 && ((_joyButtons[second] & ~_suppressedButtons[second]) & (1u << n)) ? 1 : 0;
    }
    if (s.starts_with("hat:") || s.starts_with("hat2:")) {
        const bool second = s.starts_with("hat2:");
        const auto name = s.substr(second ? 5 : 4);
        const int bit = name == "up"     ? joyhat::kUp
                        : name == "down" ? joyhat::kDown
                        : name == "left" ? joyhat::kLeft
                                         : joyhat::kRight;
        return ((_hat[second] & ~_suppressedHat[second]) & bit) ? 1 : 0;
    }
    if (s.starts_with("mouse:")) {
        const auto b = s == "mouse:left"    ? MouseButton::kLeft
                       : s == "mouse:right" ? MouseButton::kRight
                                            : MouseButton::kMiddle;
        return (_mouse & (1u << static_cast<unsigned>(b))) ? 1 : 0;
    }
    if (s == "wheel:up")
        return std::max(0.0f, _wheel);
    if (s == "wheel:down")
        return std::max(0.0f, -_wheel);
    if (s.starts_with("motion:"))
        return directional(s[7] == 'x' ? _mouseX : _mouseY, s.back() == '+' ? 1 : s.back() == '-' ? -1 : 0);
    return 0;
}
void Resolver::suppressPolledEvents(const Resolver &polled, const BindingAliases &aliases) {
    clearEventSuppression();
    const auto accepted = polled.acceptedBindings();
    BindingAliases combined = aliases;
    combined.insert(combined.end(), polled._aliases.begin(), polled._aliases.end());
    for (const auto &pad : polled._pads)
        combined.insert(combined.end(), pad.bindingAliases.begin(), pad.bindingAliases.end());
    // Mask, rather than erase, held event state. SDL need not repeat a held
    // event when a competing polled binding releases.
    for (int player = 0; player < 2; ++player) {
        const std::string suffix = player ? "2:" : ":";
        auto represented = [&](const std::string &token) {
            for (const auto &[action, other] : accepted)
                if (bindingsConflict(token, *other, combined))
                    return true;
            return false;
        };
        for (int i = 0; i < 32; ++i)
            if ((_joyButtons[player] & (1u << i)) && represented("joybutton" + suffix + std::to_string(i)))
                _suppressedButtons[player] |= 1u << i;
        for (auto &[index, value] : _joyAxes[player])
            if (value != 0 && represented("joyaxis" + suffix + std::to_string(index) + (value > 0 ? "+" : "-")))
                _suppressedAxes[player].insert(index);
        const char *names[] = {"up", "down", "left", "right"};
        const int bits[] = {joyhat::kUp, joyhat::kDown, joyhat::kLeft, joyhat::kRight};
        for (int i = 0; i < 4; ++i)
            if ((_hat[player] & bits[i]) && represented("hat" + suffix + names[i]))
                _suppressedHat[player] |= bits[i];
    }
}

std::vector<Resolver::AcceptedBinding> Resolver::acceptedBindings() const {
    std::vector<AcceptedBinding> accepted;
    BindingAliases aliases = _aliases;
    for (const auto &pad : _pads)
        aliases.insert(aliases.end(), pad.bindingAliases.begin(), pad.bindingAliases.end());
    for (const auto &entry : _actions) {
        if (entry.action.context != _context)
            continue;
        for (const auto &token : entry.tokens) {
            const float v = tokenValue(token);
            if (!std::isfinite(v) || (entry.action.analogue ? v == 0 : std::abs(v) < .5f))
                continue;
            bool blocked = false;
            if (entry.action.exclusive)
                for (const auto &[action, other] : accepted) {
                    if (!action->exclusive || action == &entry.action || !actionsConflict(*action, entry.action))
                        continue;
                    if (bindingsConflict(token, *other, aliases)) {
                        blocked = true;
                        break;
                    }
                }
            if (!blocked)
                accepted.emplace_back(&entry.action, &token);
        }
    }
    return accepted;
}

float Resolver::value(const std::string &id) const {
    float result = 0;
    for (const auto &[action, token] : acceptedBindings()) {
        if (action->id != id)
            continue;
        const float v = tokenValue(*token);
        if (!action->analogue)
            return 1;
        if (std::abs(v) > std::abs(result))
            result = v;
    }
    return result;
}
} // namespace reluva::input
