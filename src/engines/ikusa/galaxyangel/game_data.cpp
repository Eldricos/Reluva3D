// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/game_data.h"

#include "common/bytes.h"
#include "common/parallel.h"
#include "common/text.h"
#include "engines/ikusa/galaxyangel/formats/picture.h"
#include "engines/ikusa/galaxyangel/release.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <system_error>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr const char *kArchives[] = {"gadat000", "gadat001", "gadat002", "gadat010", "gadat011", "gadat012",
                                     "gadat020", "gadat030", "gadat031", "gadat032", "gadat041", "gadat042"};
constexpr const char *kScripts = "gadat001.pak";
constexpr const char *kVoices = "gadat011.pak";

bool isNameLetter(uint8_t c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
           c == '%';
}

// Every word of a file's bytes that could be a file's name, in lower case:
// "bgm_op.wav", "pkscr%02d.rat", and, `bare`, a voice's, "GA101111", which
// scripts and tables give without its ending.
void gatherNames(const std::vector<uint8_t> &data, bool bare, std::set<std::string> &out) {
    for (size_t i = 0; i < data.size();) {
        if (!isNameLetter(data[i])) {
            ++i;
            continue;
        }
        std::string word;
        while (i < data.size() && isNameLetter(data[i]))
            word += char(data[i++]);
        const size_t stem = word.size();
        if (i + 1 < data.size() && data[i] == '.' && isNameLetter(data[i + 1])) {
            word += '.';
            for (++i; i < data.size() && isNameLetter(data[i]); ++i)
                word += char(data[i]);
        }
        word = text::toLower(word);
        if (word.size() > stem)
            out.insert(word);
        else if (bare && stem >= 3)
            out.insert(word + ".wav");
    }
}

// A name with a number to be filled in ("%02d"), filled in every way.
void fillIn(const std::string &pattern, std::set<std::string> &out) {
    const size_t sign = pattern.find('%');
    const size_t end = pattern.find('d', sign);
    if (sign == std::string::npos || end == std::string::npos || end - sign > 3 ||
        pattern.find('%', end) != std::string::npos)
        return;
    int digits = 1;
    for (size_t i = sign + 1; i < end; ++i) {
        if (pattern[i] < '0' || pattern[i] > '9')
            return;
        digits = pattern[i] - '0';
    }
    if (digits < 1 || digits > 3)
        return;
    int most = 1;
    for (int i = 0; i < digits; ++i)
        most *= 10;
    for (int i = 0; i < most; ++i)
        out.insert(pattern.substr(0, sign) + text::format("%0*d", digits, i) + pattern.substr(end + 1));
}

// A battle's table: "mp%1d%1d_%1d_%1d.tbl", each of its number's hexadecimal digits (0x4169bc).
std::string battleTable(int number) {
    return text::format("mp%x%x_%x_%x.tbl", unsigned(number) >> 12 & 15, unsigned(number) >> 8 & 15,
                        unsigned(number) >> 4 & 15, unsigned(number) & 15);
}

// What's in the map's rooms: "%s%stbi_%02d.tbl" (0x4107ac), the second name empty.
std::string mapTable(int number) {
    return text::format("tbi_%02d.tbl", number);
}

// A number as scripts write it: in decimal, whatever zeros it starts with.
std::optional<int> numberIn(const std::string &s) {
    char *end = nullptr;
    const long value = std::strtol(s.c_str(), &end, 10);
    if (s.empty() || *end)
        return std::nullopt;
    return int(value);
}

template<class T>
void addOnce(std::vector<T> &list, const T &value) {
    if (std::find(list.begin(), list.end(), value) == list.end())
        list.push_back(value);
}

} // namespace

EntryKind kindOf(const std::vector<uint8_t> &data) {
    if (isPicture(data))
        return EntryKind::kPicture;
    if (data.size() < 4)
        return EntryKind::kOther;
    if (data[0] == 'B' && data[1] == 'M')
        return EntryKind::kBitmap;
    switch (readLE32(data.data())) {
    case tagLE('I', 'I', 'D', 'X'):
        return EntryKind::kTable;
    case tagLE('R', 'A', 'T', ' '):
        return EntryKind::kAnimation;
    case tagLE('R', 'I', 'F', 'F'):
        return EntryKind::kSound;
    case tagLE('x', 'o', 'f', ' '):
        return EntryKind::kModel;
    case tagLE('D', 'D', 'S', ' '):
        return EntryKind::kDds;
    default:
        // A script starts with its first block's name: "IDS0101:{", or in a few "ID04540001:{".
        return data[0] == 'I' && data[1] == 'D' ? EntryKind::kScript : EntryKind::kOther;
    }
}

const char *kindName(EntryKind kind) {
    switch (kind) {
    case EntryKind::kTable:
        return "table";
    case EntryKind::kScript:
        return "script";
    case EntryKind::kPicture:
        return "picture";
    case EntryKind::kAnimation:
        return "animation";
    case EntryKind::kSound:
        return "sound";
    case EntryKind::kModel:
        return "model";
    case EntryKind::kBitmap:
        return "bitmap";
    case EntryKind::kDds:
        return "DDS texture";
    case EntryKind::kOther:
        break;
    }
    return "other";
}

std::string GameData::Archive::label(size_t entry) const {
    return names[entry].empty() ? text::format("%08x", pak.entries()[entry].id) : names[entry];
}

Error GameData::open(const std::filesystem::path &game) {
    *this = {};
    const std::filesystem::path folder = game / kDataFolder;
    for (const char *name : kArchives) {
        Archive archive;
        archive.name = std::string(name) + ".pak";
        std::error_code ec;
        if (archive.name == kVoices && !std::filesystem::exists(folder / archive.name, ec))
            continue;
        if (Error e = archive.pak.open(folder / archive.name))
            return e;
        archive.names.resize(archive.pak.entries().size());
        _archives.push_back(std::move(archive));
    }
    if (Error e = nameEntries())
        return e;
    if (Error e = readScripts())
        return e;
    if (Error e = readScenes())
        return e;
    if (Error e = readMovies(game))
        return e;
    return readBattles();
}

const GameData::Archive *GameData::archive(std::string_view name) const {
    for (const Archive &archive : _archives)
        if (text::equalsIgnoreCase(archive.name, name) ||
            text::equalsIgnoreCase(archive.name, std::string(name) + ".pak"))
            return &archive;
    return nullptr;
}

Error GameData::read(std::string_view name, std::vector<uint8_t> &out) const {
    const size_t plus = name.find('+');
    const Archive *from = archive(name.substr(0, plus));
    if (!from || plus == std::string_view::npos)
        return Error::fail("no archive for " + std::string(name));
    const std::string entry(name.substr(plus + 1));
    const Pak::Entry *found = from->pak.find(entry);
    if (!found && entry.size() == 8) {
        char *end = nullptr;
        const unsigned long id = std::strtoul(entry.c_str(), &end, 16);
        if (!*end)
            found = from->pak.find(uint32_t(id));
    }
    if (!found)
        return Error::fail("no " + std::string(name));
    return from->pak.read(*found, out);
}

Error GameData::nameEntries() {
    // The files that name others: tables, scripts, animations and models.
    std::vector<std::pair<const Archive *, const Pak::Entry *>> naming;
    for (const char *name : {"gadat000", "gadat001", "gadat002", "gadat020", "gadat032", "gadat042"})
        for (const Pak::Entry &entry : archive(name)->pak.entries())
            naming.emplace_back(archive(name), &entry);
    std::vector<std::set<std::string>> found(naming.size());
    std::vector<Error> errors(naming.size());
    parallelFor(naming.size(), [&](size_t i) {
        std::vector<uint8_t> data;
        errors[i] = naming[i].first->pak.read(*naming[i].second, data);
        const EntryKind kind = kindOf(data);
        if (kind == EntryKind::kTable || kind == EntryKind::kScript)
            gatherNames(data, true, found[i]);
        else if (kind == EntryKind::kAnimation || kind == EntryKind::kModel)
            gatherNames(data, false, found[i]);
    });
    for (Error &e : errors)
        if (e)
            return e;
    // The program's own names.
    std::set<std::string> names = {"ga_base.tbl"};
    for (const std::set<std::string> &some : found)
        names.insert(some.begin(), some.end());
    for (int number = 0; number < 0x2000; ++number)
        names.insert(battleTable(number));
    for (int number = 0; number < 10000; ++number)
        names.insert(text::format("%04d.scn", number));
    for (int number = 0; number < 100; ++number)
        names.insert(mapTable(number));
    std::set<std::string> filled;
    for (const std::string &name : names)
        fillIn(name, filled);
    names.insert(filled.begin(), filled.end());

    for (const std::string &name : names) {
        const uint32_t id = entryId(name);
        for (Archive &archive : _archives)
            if (const Pak::Entry *entry = archive.pak.find(id))
                archive.names[size_t(entry - archive.pak.entries().data())] = name;
    }
    return Error::success();
}

Error GameData::readScripts() {
    const Archive &from = *archive(kScripts);
    for (size_t i = 0; i < from.names.size(); ++i) {
        std::vector<uint8_t> data;
        if (Error e = from.pak.read(from.pak.entries()[i], data))
            return e;
        if (kindOf(data) == EntryKind::kScript)
            _scripts.push_back({from.label(i), readScript({reinterpret_cast<const char *>(data.data()), data.size()})});
    }
    std::stable_sort(_scripts.begin(), _scripts.end(),
                     [](const ScriptFile &a, const ScriptFile &b) { return a.name < b.name; });
    return Error::success();
}

Error GameData::readScenes() {
    using Kind = Statement::Kind;
    std::map<std::pair<std::string, std::string>, std::string> blockOf; // (script, label) -> its block
    for (size_t s = 0; s < _scripts.size(); ++s) {
        const std::vector<Statement> &statements = _scripts[s].statements;
        for (size_t i = 0; i < statements.size(); ++i) {
            const Statement &statement = statements[i];
            if (statement.kind == Kind::kBlock) {
                if (!_scenes.empty() && _scenes.back().script == s)
                    _scenes.back().end = i;
                Scene scene;
                scene.block = statement.name;
                scene.script = s;
                scene.first = i;
                scene.end = statements.size();
                _scenes.push_back(std::move(scene));
            }
            if (statement.kind == Kind::kBlock || statement.kind == Kind::kLabel)
                blockOf[{_scripts[s].name, statement.name}] = _scenes.empty() ? "" : _scenes.back().block;
        }
    }
    // The program and the map go to a scene by its number: id.tbl has its script and block, and
    // s_offset.tbl the block's place there, 0 for one it hasn't got, so the script's start (0x41bd5a).
    std::vector<uint8_t> data;
    Table ids;
    if (Error e = read("gadat001.pak+id.tbl", data))
        return e;
    if (Error e = readTable(data, ids))
        return Error::fail("id.tbl: " + e.message);
    const auto blockNumbered = [&](int number) -> std::string {
        const Table::Section *id = ids.find(text::format("ID_%04d", number));
        if (!id)
            return {};
        const std::string file = text::toLower(id->text("FILENAME"));
        std::string first;
        for (const Scene &scene : _scenes) {
            if (_scripts[scene.script].name != file)
                continue;
            if (scene.block == id->text("CODE"))
                return scene.block;
            if (first.empty())
                first = scene.block;
        }
        return first;
    };
    std::set<std::string> reached = {blockNumbered(1)}; // a new game's
    for (Scene &scene : _scenes) {
        const ScriptFile &script = _scripts[scene.script];
        std::string battle; // what w004 was last set to
        for (size_t i = scene.first; i < scene.end; ++i) {
            const Statement &statement = script.statements[i];
            const std::vector<std::string> &values = statement.values;
            if (statement.kind == Kind::kText) {
                ++scene.texts;
            } else if (statement.kind == Kind::kChoice) {
                ++scene.choices;
            } else if (statement.kind == Kind::kGoTo || statement.kind == Kind::kRun) {
                const auto to =
                    blockOf.find({statement.script.empty() ? script.name : text::toLower(statement.script) + ".scn",
                                  statement.name});
                if (to != blockOf.end() && to->second != scene.block) {
                    addOnce(scene.next, to->second);
                    reached.insert(to->second);
                }
            } else if (statement.kind == Kind::kSet && values.size() == 2 && values[0] == "=") {
                if (statement.name == "w004")
                    battle = values[1];
                // The block the program goes on from after it has had its turn.
                if (statement.name == "w101" && numberIn(values[1]))
                    reached.insert(blockNumbered(*numberIn(values[1])));
            } else if (statement.kind == Kind::kCommand && !values.empty()) {
                const std::optional<int> number = numberIn(values[0]);
                if (statement.name == "voice")
                    ++scene.voices;
                else if (statement.name == "movie" && number)
                    addOnce(scene.movies, *number);
                else if (statement.name == "exit" && number == 2 && numberIn(battle))
                    addOnce(scene.battles, *numberIn(battle));
            }
        }
    }
    // A map table has a section for each thing in a room: the scene it leads to, and when.
    std::map<std::string, std::vector<std::string>> places;
    const Archive &from = *archive(kScripts);
    for (int number = 0; number < 100; ++number) {
        const Pak::Entry *entry = from.pak.find(mapTable(number));
        if (!entry)
            continue;
        Table table;
        if (Error e = from.pak.read(*entry, data))
            return e;
        if (Error e = readTable(data, table))
            return Error::fail(mapTable(number) + ": " + e.message);
        for (const Table::Section &section : table.sections)
            // Two tables have 1 throughout: a room with nothing to do in it.
            if (const std::optional<int> id = numberIn(section.text("ID")); id && *id != 1)
                places[blockNumbered(*id)].push_back(section.name + " of " + mapTable(number) + ", " +
                                                     section.text("TIME"));
    }
    for (Scene &scene : _scenes) {
        scene.places = places[scene.block];
        scene.reached = !scene.places.empty() || reached.count(scene.block) != 0;
    }
    return Error::success();
}

Error GameData::readMovies(const std::filesystem::path &game) {
    std::vector<uint8_t> data;
    Table table;
    if (Error e = read("gadat000.pak+movie.tbl", data))
        return e;
    if (Error e = readTable(data, table))
        return e;
    const Table::Section *section = table.find("MOVIE");
    if (!section)
        return Error::fail("movie.tbl has no list of movies");
    for (const Table::Value &value : section->values) {
        if (value.named)
            continue;
        Movie movie;
        movie.number = int(value.number);
        movie.file = value.text;
        std::error_code ec;
        movie.there = std::filesystem::exists(game / kDataFolder / value.text, ec);
        for (const Scene &scene : _scenes)
            if (std::find(scene.movies.begin(), scene.movies.end(), movie.number) != scene.movies.end())
                movie.scenes.push_back(scene.block);
        _movies.push_back(std::move(movie));
    }
    return Error::success();
}

Error GameData::readBattles() {
    const Archive &from = *archive("gadat002");
    for (int number = 0; number < 0x2000; ++number) {
        Battle battle;
        battle.number = number;
        battle.table = battleTable(number);
        const Pak::Entry *entry = from.pak.find(battle.table);
        if (!entry)
            continue;
        std::vector<uint8_t> data;
        Table table;
        if (Error e = from.pak.read(*entry, data))
            return e;
        if (Error e = readTable(data, table))
            return Error::fail(battle.table + ": " + e.message);
        // A unit has twenty numbers from 100, its own name first.
        const auto units = [&](const char *name) {
            const Table::Section *section = table.find(name);
            return section ? int(std::count_if(section->values.begin(), section->values.end(),
                                               [](const Table::Value &v) {
                                                   return !v.named && v.number >= 100 && v.number % 20 == 0;
                                               }))
                           : 0;
        };
        battle.friends = units("AW_UNIT");
        battle.enemies = units("EF_UNIT");
        battle.others = units("LF_UNIT") + units("MF_UNIT") + units("MO_UNIT");
        if (const Table::Section *stage = table.find("STAGE")) {
            for (uint32_t key = 30; key <= 38; ++key)
                if (const std::string line = stage->text(key); !line.empty())
                    (key < 36 ? battle.toWin : battle.toLose).push_back(line);
            battle.music = stage->text(93);
        }
        for (const Scene &scene : _scenes)
            if (std::find(scene.battles.begin(), scene.battles.end(), number) != scene.battles.end())
                battle.scenes.push_back(scene.block);
        _battles.push_back(std::move(battle));
    }
    return Error::success();
}

} // namespace reluva::ikusa::galaxyangel
