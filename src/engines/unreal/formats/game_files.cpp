// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/formats/game_files.h"

#include "common/archive.h"
#include "common/content_names.h"
#include "common/fs.h"
#include "common/text.h"

#include <algorithm>
#include <map>
#include <string>
#include <utility>

namespace reluva::unreal {

namespace {

std::string withSlashes(std::string_view name) {
    std::string out(name);
    for (char &c : out)
        if (c == '\\')
            c = '/';
    return out;
}

// Whether a layer gives the normalized `key`: never RMS's own names, nor
// one a choice took from it.
bool layerGives(const ContentFolderLayer &layer, const std::string &key) {
    return !isContentManagementName(key) && !layer.hidden.contains(key);
}

} // namespace

std::string gameText(std::string_view windows1252) {
    std::string out;
    out.reserve(windows1252.size());
    for (const char ch : windows1252) {
        const auto c = uint8_t(ch);
        if (c < 0x80) {
            out += ch;
        } else if (c == 0x91 || c == 0x92) {
            out += '\'';
        } else if (c == 0x93 || c == 0x94) {
            out += '"';
        } else if (c == 0x96 || c == 0x97) {
            out += '-';
        } else if (c == 0x85) {
            out += "...";
        } else if (text::windows1252CodePoint(c) != 0xfffd) { // not one of its five unassigned
            out += text::windows1252ToUtf8(std::string_view(&ch, 1));
        }
    }
    return out;
}

bool utf8File(std::string_view bytes) {
    return bytes.starts_with("\xEF\xBB\xBF");
}

std::string gameFileText(std::string_view bytes) {
    return utf8File(bytes) ? gameTextUtf8(bytes.substr(3)) : gameText(bytes);
}

std::string gameTextUtf8(std::string_view utf8) {
    std::string out;
    out.reserve(utf8.size());
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t c = text::nextUtf8(utf8, i);
        if (c == 0x2018 || c == 0x2019)
            out += '\'';
        else if (c == 0x201c || c == 0x201d)
            out += '"';
        else if (c == 0x2013 || c == 0x2014)
            out += '-';
        else if (c == 0x2026)
            out += "...";
        else
            out += text::utf8Of(c);
    }
    return out;
}

GameFiles::GameFiles(std::filesystem::path game, std::vector<ContentFolderLayer> layers)
    : _game(std::move(game)), _layers(std::move(layers)) {
}

std::optional<std::filesystem::path> GameFiles::find(std::string_view name) const {
    const std::string relative = withSlashes(name);
    const std::string key = normalizeArchiveName(relative);
    for (auto layer = _layers.rbegin(); layer != _layers.rend(); ++layer)
        if (layerGives(*layer, key))
            if (auto file = fs::findFile(layer->folder, relative))
                return file;
    if (_game.empty())
        return std::nullopt;
    return fs::findFile(_game, relative);
}

std::vector<std::filesystem::path> GameFiles::list(std::string_view folder, std::string_view extension) const {
    const std::string relative = withSlashes(folder);
    std::string prefix = normalizeArchiveName(relative);
    if (!prefix.empty())
        prefix += '/';
    std::map<std::string, std::filesystem::path> byName; // lower-case name -> the file
    auto add = [&](const std::filesystem::path &top, const ContentFolderLayer *layer) {
        const auto dir = relative.empty() ? std::optional(top) : fs::findDirectory(top, relative);
        if (!dir)
            return;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(*dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec))
                continue;
            const std::string name = fs::toLower(it->path().filename().string());
            if (!extension.empty() && fs::toLower(it->path().extension().string()) != extension)
                continue;
            if (layer && !layerGives(*layer, prefix + name))
                continue;
            byName.try_emplace(name, it->path()); // the highest first, so it wins
        }
    };
    for (auto layer = _layers.rbegin(); layer != _layers.rend(); ++layer)
        add(layer->folder, &*layer);
    if (!_game.empty())
        add(_game, nullptr);
    std::vector<std::filesystem::path> out;
    out.reserve(byName.size());
    for (auto &[name, file] : byName)
        out.push_back(std::move(file));
    return out;
}

bool GameFiles::hasFolder(std::string_view folder) const {
    const std::string relative = withSlashes(folder);
    if (!_game.empty() && fs::findDirectory(_game, relative))
        return true;
    return std::any_of(_layers.begin(), _layers.end(), [&](const ContentFolderLayer &layer) {
        return fs::findDirectory(layer.folder, relative).has_value();
    });
}

} // namespace reluva::unreal
