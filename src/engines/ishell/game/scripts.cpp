// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The commands of the plug-ins a title brings: Kromo's lists and text files, tables, and lists of files
// (docs/engines/ishell/games/crystalkey/systems/commands.md).

#include "common/stream.h"
#include "engines/ishell/game/runtime.h"
#include "graphics/draw.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

namespace reluva::ishell {

namespace {

// What a script answers for nothing at all.
const char *const kNothing = "void";

// Whether the text has the other at a place.
bool sameAt(const std::string &text, size_t at, const std::string &other, bool matchCase) {
    if (at + other.size() > text.size())
        return false;
    return std::equal(other.begin(), other.end(), text.begin() + std::ptrdiff_t(at), [&](char a, char b) {
        return a == b || (!matchCase && std::tolower(uint8_t(a)) == std::tolower(uint8_t(b)));
    });
}

} // namespace

void Runtime::listItem(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr list = target(element, command, "ListTarget");
    if (!list)
        return;
    int index = 0;
    if (command.flag("ColMode"))
        index = cookieNumber(_cookies.get(command.text("Col"))).value_or(0);
    else
        index = command.number("Col");
    index += command.number("IncCol");
    std::string source;
    if (index >= 1 && size_t(index) <= list->children.size())
        source = list->children[size_t(index) - 1]->object->written("Source");
    if (command.number("outputType") == 0) {
        _cookies.set(command.text("outputObject"), source);
        return;
    }
    const ElementPtr to = target(element, command, "outputObject");
    if (!to)
        return;
    if (to->kind == ElementKind::kField) {
        to->text = source;
        invalidate();
        return;
    }
    setUrl(*to, source, to->urlOption);
    refresh();
}

void Runtime::collection(Element & /*element*/, const Object &command, const Args & /*args*/) {
    const std::string name = command.text("CollectionCookie");
    const std::string what = command.text("CollectionCommand", "Append");
    const std::string result = command.text("CollectionResult");
    std::vector<std::string> items = cookieList(_cookies.get(name));
    const int index = command.flag("Para_IDCookieFlag")
                          ? cookieNumber(_cookies.get(command.text("Para_IDCookieName"))).value_or(0)
                          : command.number("Para_ID", 1);
    const std::string text = command.flag("Para_StringCookieFlag") ? _cookies.get(command.text("Para_StringCookieName"))
                                                                   : command.written("Para_String");
    const bool inside = index >= 1 && size_t(index) <= items.size();
    const auto at = items.begin() + (inside ? index - 1 : 0);
    if (what == "Count") {
        _cookies.set(result, std::to_string(items.size()));
        return;
    }
    if (what == "GetAt") {
        _cookies.set(result, inside ? *at : kNothing);
        return;
    }
    if (what == "Append") {
        items.push_back(text);
    } else if (what == "PutAt") {
        if (inside)
            *at = text;
    } else if (what == "RemoveAt") {
        if (inside)
            items.erase(at);
    } else if (what == "InsertAt") {
        if (inside)
            items.insert(at, text);
    } else if (what == "Push") {
        items.insert(items.begin(), text);
    } else if (what == "Pop") {
        _cookies.set(result, items.empty() ? kNothing : items.front());
        if (!items.empty())
            items.erase(items.begin());
    } else if (what == "Empty") {
        items.clear();
    } else {
        report("no list command " + what);
        return;
    }
    _cookies.set(name, listCookie(items));
}

void Runtime::script(Element &element, const Object &command, const Args & /*args*/) {
    std::vector<std::string> values;
    std::vector<ElementPtr> targets;
    std::string result;
    for (const Value &part : command.get("Commands").list) {
        if (!part.object || part.object->flag("Commented"))
            continue;
        const Object &object = *part.object;
        if (object.type == "cKR_ScriptResult") {
            result = object.text("ScriptResultCookie");
        } else if (object.get("Target").kind != Value::Kind::kNone) {
            targets.push_back(target(element, object));
        } else {
            values.push_back(object.flag("ParameterIsCookie", true) ? _cookies.get(object.text("ParameterCookie"))
                                                                    : object.written("ParameterValue"));
        }
    }
    const std::string name = command.text("Script");
    const auto answer = [&](const std::string &text) {
        if (!result.empty())
            _cookies.set(result, text);
    };
    const auto answerWhether = [&](bool yes) { answer(yes ? "true" : "false"); };
    if (name == "oKRString_BeginsWith") {
        if (values.size() >= 2)
            answerWhether(sameAt(values[0], 0, values[1], values.size() > 2 && values[2] == "true"));
        return;
    }
    if (targets.empty() || !targets.front()) {
        report("no element for " + name);
        return;
    }
    if (name == "oKRBasic_CheckIntersecting") {
        if (targets.size() < 2 || !targets[1])
            return;
        const auto rect = [&](const Element &e) {
            Rect r{0, 0, e.width, e.height};
            int x = 0;
            int y = 0;
            origin(e, x, y);
            r.translate(x, y);
            return r;
        };
        answerWhether(rect(*targets[0]).intersects(rect(*targets[1])));
        return;
    }
    Element &holder = *targets.front();
    OpenText &file = holder.file;
    if (name == "oKRTextfile_Open") {
        file = {};
        std::vector<uint8_t> data;
        const auto path = findFile(holder.url, holder.urlOption);
        file.open = path && readFile(*path, data);
        file.data.assign(data.begin(), data.end());
        answerWhether(file.open);
    } else if (name == "oKRTextfile_Close") {
        answerWhether(file.open);
        file = {};
    } else if (name == "oKRTextfile_Find") {
        const bool matchCase = values.size() > 1 && values[1] == "true";
        size_t at = values.size() > 2 && values[2] == "Beginning" ? 0 : file.at;
        if (values.empty() || values[0].empty() || !file.open) {
            answerWhether(false);
            return;
        }
        while (at < file.data.size() && !sameAt(file.data, at, values[0], matchCase))
            at++;
        const bool found = at < file.data.size();
        if (found)
            file.at = at;
        answerWhether(found);
    } else if (name == "oKRTextfile_ReadUntil") {
        if (!file.open || values.empty()) {
            answer(kNothing);
            return;
        }
        size_t end = file.data.size();
        if (values[0] != "EOF")
            end = std::min(end, file.data.find(values[0] == "Tab" ? '\t' : '\r', file.at));
        answer(file.data.substr(file.at, end - file.at));
        // Past what ended it.
        file.at = std::min(end + 1, file.data.size());
    } else if (name == "oKRTextfile_ReadLength") {
        if (!file.open || values.empty()) {
            answer(kNothing);
            return;
        }
        if (values.size() > 1 && values[1] == "Beginning")
            file.at = 0;
        const size_t length = size_t(std::max(std::atoi(values[0].c_str()), 0));
        const std::string text = file.data.substr(file.at, length);
        file.at += text.size();
        answer(text);
    } else {
        report("no script " + name);
    }
}

void Runtime::rowDone(Element &table, const std::string &mode) {
    execute(
        table,
        [&](const Object &event) { return event.type == "cASTableDoneEvent" && event.text("Mode", "GetRow") == mode; },
        {});
}

void Runtime::tableRow(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr held = target(element, command);
    if (!held || held->kind != ElementKind::kTable)
        return;
    Table &table = held->table;
    const int rows = int(table.rows.size());
    const std::string selection = command.text("SelectionMode", "SelectFirst");
    if (selection == "SelectFirst") {
        table.selection = std::min(1, rows);
    } else if (selection == "SelectNext") {
        table.selection = std::min(table.selection + 1, rows);
    } else if (selection == "SelectFirstThat") {
        const std::string column = command.text("ColumnCookie");
        const std::string value = valueText(command);
        const auto its = std::find(table.columns.begin(), table.columns.end(), column);
        table.selection = 0;
        for (int n = 0; its != table.columns.end() && n < rows && !table.selection; n++)
            if (table.rows[size_t(n)][size_t(its - table.columns.begin())] == value)
                table.selection = n + 1;
    } else if (selection != "SelectCurrent") {
        report("no table selection " + selection);
        return;
    }
    execute(*held, "cASTableSelectedEvent");
    if (table.selection < 1 || table.selection > int(table.rows.size()))
        return;
    const std::string mode = command.text("OperationMode", "GetRow");
    std::vector<std::string> &row = table.rows[size_t(table.selection) - 1];
    // Each column goes to or comes from the cookie of its name.
    for (size_t n = 0; n < table.columns.size(); n++) {
        if (mode == "SetRow")
            row[n] = _cookies.get(table.columns[n]);
        else
            _cookies.set(table.columns[n], row[n]);
    }
    rowDone(*held, mode);
}

void Runtime::tableFile(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr held = target(element, command);
    if (!held || held->kind != ElementKind::kTable)
        return;
    if (_saves.empty()) {
        report("nowhere to save " + held->url);
        return;
    }
    // Saved apart from the game's own, which is left as it came.
    const std::filesystem::path file = _saves / std::filesystem::path(held->url).filename();
    std::error_code failed;
    std::filesystem::create_directories(_saves, failed);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    const std::string text = held->table.text();
    out.write(text.data(), std::streamsize(text.size()));
    if (!out)
        report(file.filename().string() + " can't be written");
}

} // namespace reluva::ishell
