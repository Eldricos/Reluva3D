// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/fs.h"
#include "common/text.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero::swbf {

namespace {

constexpr size_t kMostArguments = 6;

std::u16string widen(const std::string &text) {
    std::u16string out;
    for (const char c : text)
        out += char16_t(uint8_t(c));
    return out;
}

// A text with each "%s" in turn put in; "%%" is a percent sign.
std::u16string fill(const std::u16string &text, const std::vector<std::u16string> &parts) {
    std::u16string out;
    size_t next = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != u'%' || i + 1 >= text.size()) {
            out += text[i];
            continue;
        }
        const char16_t kind = text[++i];
        if (kind == u's' || kind == u'S') {
            if (next < parts.size())
                out += parts[next];
            ++next;
        } else {
            if (kind != u'%')
                out += u'%';
            out += kind;
        }
    }
    return out;
}

} // namespace

std::optional<std::u16string> ShellState::find(const std::string &key) const {
    const auto it = texts.find(hashName(key));
    if (it == texts.end())
        return std::nullopt;
    return toUtf16(it->second);
}

std::u16string ShellState::localize(const std::string &key) const {
    return find(key).value_or(widen(key));
}

void addAnswer(ScriptHost &host, const char *name, const ScriptValue &answer) {
    host.add(name, [answer](const ScriptArgs &) { return ScriptResults{answer}; });
}

void addTextFunctions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_tounicode", [](const ScriptArgs &args) -> ScriptResults { return {widen(args.text(0))}; });
    host.add("ScriptCB_ununicode", [](const ScriptArgs &args) -> ScriptResults {
        std::string out;
        for (const char16_t c : args.wideText(0))
            out += char(uint8_t(c));
        return {out};
    });
    host.add("ScriptCB_UnicodeStrCat",
             [](const ScriptArgs &args) -> ScriptResults { return {args.wideText(0) + args.wideText(1)}; });
    host.add("ScriptCB_getlocalizestr",
             [&state](const ScriptArgs &args) -> ScriptResults { return {state.localize(args.text(0))}; });
    host.add("ScriptCB_usprintf", [&state](const ScriptArgs &args) -> ScriptResults {
        const auto text = state.find(args.text(0));
        if (!text)
            return {widen(args.text(0))};
        std::vector<std::u16string> parts;
        for (int i = 1; i < args.count() && parts.size() < kMostArguments; ++i)
            parts.push_back(args.wideText(i));
        return {fill(*text, parts)};
    });
    host.add("ScriptCB_FormatTimeString", [](const ScriptArgs &args) -> ScriptResults {
        const int all = std::max(0, int(args.number(0)));
        const std::string text = all >= 3600 ? text::format("%02d:%02d:%02d", all / 3600, all / 60 % 60, all % 60)
                                             : text::format("%02d:%02d", all / 60, all % 60);
        return {widen(text)};
    });
    host.add("ScriptCB_GetLanguage",
             [&state](const ScriptArgs &) -> ScriptResults { return {fs::toLower(state.language), 0}; });
    host.add("ScriptCB_GetMissionTime",
             [&state](const ScriptArgs &) -> ScriptResults { return {float(state.seconds)}; });
    addAnswer(host, "ScriptCB_GetPlatform", "PC");
    addAnswer(host, "ScriptCB_GetBuildStr", "1.0"); // 0x697da8
}

} // namespace reluva::zero::swbf
