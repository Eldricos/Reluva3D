// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/subtitles.h"

#include "common/archive.h"
#include "common/log.h"
#include "common/text.h"
#include "common/translation.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <set>
#include <tuple>

namespace reluva {

namespace {

constexpr const char *kHeadings[] = {"sound", "from", "to", "speaker", "english", "translation"};

// Kept up after its sound ends, so the last words aren't gone as they're heard.
constexpr uint64_t kAfterSound = 300;
// A sound never stopped and of no known length: up no longer than this.
constexpr uint64_t kUnended = 60000;
// A stop this close to a sound's end is its end (an engine tells it a frame late).
constexpr uint64_t kEndTolerance = 100;

std::string where(std::string_view name, size_t line) {
    return std::string(name) + ", line " + std::to_string(line) + ": ";
}

std::vector<std::string_view> cellsOf(std::string_view line) {
    std::vector<std::string_view> cells;
    for (;;) {
        const auto tab = line.find('\t');
        cells.push_back(line.substr(0, tab));
        if (tab == std::string_view::npos)
            return cells;
        line.remove_prefix(tab + 1);
    }
}

bool milliseconds(std::string_view cell, uint32_t &out) {
    if (cell.empty() || cell.size() > 9)
        return false;
    const auto [end, ec] = std::from_chars(cell.data(), cell.data() + cell.size(), out);
    return ec == std::errc() && end == cell.data() + cell.size();
}

bool isAlnum(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

using LineKey = std::tuple<std::string, uint32_t, uint32_t>;

LineKey keyOf(const SubtitleLine &line) {
    return {line.sound, line.from, line.to};
}

std::map<LineKey, const SubtitleLine *> byKey(const std::vector<SubtitleLine> &lines) {
    std::map<LineKey, const SubtitleLine *> out;
    for (const SubtitleLine &line : lines)
        out.emplace(keyOf(line), &line);
    return out;
}

// The lines with words, by sound, in their table's order.
std::map<std::string, std::vector<const SubtitleLine *>> bySound(const std::vector<SubtitleLine> &lines) {
    std::map<std::string, std::vector<const SubtitleLine *>> out;
    for (const SubtitleLine &line : lines)
        if (!line.text().empty())
            out[line.sound].push_back(&line);
    return out;
}

} // namespace

bool validSubtitleChoice(std::string_view choice) {
    return choice.empty() || choice == "off" || choice == "on" || choice == "speaker";
}

SubtitleMode subtitleChoiceMode(std::string_view choice, bool languageHasThem) {
    if (choice == "speaker")
        return SubtitleMode::kSpeaker;
    if (choice == "on")
        return SubtitleMode::kOn;
    if (choice == "off")
        return SubtitleMode::kOff;
    return languageHasThem ? SubtitleMode::kOn : SubtitleMode::kOff;
}

std::string subtitleSoundName(std::string_view name) {
    std::string out = normalizeArchiveName(name);
    const size_t slash = out.rfind('/');
    const size_t dot = out.rfind('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        return out;
    const std::string_view ext = std::string_view(out).substr(dot + 1);
    if (ext.empty() || ext.size() > 4 || !std::all_of(ext.begin(), ext.end(), isAlnum) ||
        std::all_of(ext.begin(), ext.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return out;
    out.resize(dot);
    return out;
}

Error parseSubtitleTable(std::string_view text, std::string_view name, std::vector<SubtitleLine> &out) {
    if (text.size() > kTranslationTableBytes)
        return Error::fail(std::string(name) + ": larger than a table may be");
    if (text.starts_with("\xef\xbb\xbf"))
        text.remove_prefix(3);
    if (!text::validUtf8(text))
        return Error::fail(std::string(name) + ": not UTF-8");
    if (text.find('\0') != std::string_view::npos)
        return Error::fail(std::string(name) + ": holds a NUL");
    std::vector<SubtitleLine> lines;
    bool headings = false;
    size_t number = 0;
    while (!text.empty()) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        number++;
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        if (line.find('\r') != std::string_view::npos)
            return Error::fail(where(name, number) + "a CR inside a line");
        if (line.empty() || line.front() == '#')
            continue;
        const auto cells = cellsOf(line);
        if (cells.size() != std::size(kHeadings))
            return Error::fail(where(name, number) + std::to_string(cells.size()) + " cells, not 6");
        if (!headings) {
            for (size_t i = 0; i < cells.size(); i++)
                if (text::toLower(cells[i]) != kHeadings[i])
                    return Error::fail(where(name, number) +
                                       "the headings aren't sound, from, to, speaker, english, translation");
            headings = true;
            continue;
        }
        SubtitleLine next;
        next.sound = subtitleSoundName(cells[0]);
        if (next.sound.empty())
            return Error::fail(where(name, number) + "no sound");
        if (cells[1].empty() != cells[2].empty())
            return Error::fail(where(name, number) + "a span needs both its from and its to");
        if (!cells[1].empty() &&
            (!milliseconds(cells[1], next.from) || !milliseconds(cells[2], next.to) || next.from >= next.to))
            return Error::fail(where(name, number) + "from and to aren't milliseconds, from before to");
        if (Error e = unescapeTableCell(cells[3], next.speaker))
            return Error::fail(where(name, number) + e.message);
        if (Error e = unescapeTableCell(cells[4], next.english))
            return Error::fail(where(name, number) + e.message);
        if (Error e = unescapeTableCell(cells[5], next.translation))
            return Error::fail(where(name, number) + e.message);
        if (lines.size() == kSubtitleLines)
            return Error::fail(std::string(name) + ": more lines than a pack's subtitles may hold");
        next.line = number;
        lines.push_back(std::move(next));
    }
    if (!headings)
        return Error::fail(std::string(name) + ": no headings");
    // A sound's lines: one for the whole, or spans apart.
    std::vector<const SubtitleLine *> order;
    order.reserve(lines.size());
    for (const auto &line : lines)
        order.push_back(&line);
    std::stable_sort(order.begin(), order.end(), [](const SubtitleLine *a, const SubtitleLine *b) {
        return a->sound != b->sound ? a->sound < b->sound : a->from < b->from;
    });
    for (size_t i = 1; i < order.size(); i++) {
        const SubtitleLine &a = *order[i - 1];
        const SubtitleLine &b = *order[i];
        if (a.sound != b.sound)
            continue;
        if (a.to == 0 || b.to == 0)
            return Error::fail(where(name, b.line) + b.sound + " is said whole at line " +
                               std::to_string(a.to == 0 ? a.line : b.line) + ", and has other lines");
        if (b.from < a.to)
            return Error::fail(where(name, b.line) + b.sound + "'s span overlaps line " + std::to_string(a.line) +
                               "'s");
    }
    out = std::move(lines);
    return Error::success();
}

std::string formatSubtitleTable(const std::vector<SubtitleLine> &lines) {
    std::string out = "sound\tfrom\tto\tspeaker\tenglish\ttranslation\n";
    for (const auto &line : lines) {
        out += line.sound + '\t';
        if (line.to != 0)
            out += std::to_string(line.from) + '\t' + std::to_string(line.to) + '\t';
        else
            out += "\t\t";
        out += escapeTableCell(line.speaker) + '\t' + escapeTableCell(line.english) + '\t' +
               escapeTableCell(line.translation) + '\n';
    }
    return out;
}

Error readSubtitles(const Archive &pack, std::vector<SubtitleLine> &out) {
    out.clear();
    if (!pack.has(kSubtitleTable))
        return Error::success();
    std::vector<uint8_t> bytes;
    std::unique_ptr<ContentReader> reader;
    if (!pack.openReader(kSubtitleTable, {kTranslationTableBytes + 1, kTranslationTableBytes + 1}, reader)) {
        if (reader->size() > kTranslationTableBytes)
            return Error::fail(std::string(kSubtitleTable) + ": larger than a table may be");
        if (Error e = reader->read(reader->size(), bytes))
            return Error::fail(std::string(kSubtitleTable) + ": " + e.message);
    } else if (Error e = pack.read(kSubtitleTable, bytes)) {
        return Error::fail(std::string(kSubtitleTable) + ": " + e.message);
    }
    return parseSubtitleTable({reinterpret_cast<const char *>(bytes.data()), bytes.size()}, kSubtitleTable, out);
}

std::string subtitleLineName(const SubtitleLine &line) {
    if (line.from == 0 && line.to == 0)
        return line.sound;
    return line.sound + " " + std::to_string(line.from) + "-" + std::to_string(line.to);
}

std::vector<SubtitleLine> shownSubtitleLines(const std::vector<SubtitleLine> &game,
                                             const std::vector<SubtitleLine> &pack) {
    const auto packs = byKey(pack);
    const auto spoken = bySound(pack);
    std::vector<SubtitleLine> out;
    out.reserve(game.size());
    for (SubtitleLine line : game) {
        if (line.shownByGame)
            continue;
        if (line.english.empty()) {
            const auto found = spoken.find(line.sound);
            if (found != spoken.end())
                for (const SubtitleLine *said : found->second) {
                    SubtitleLine written = *said;
                    if (written.speaker.empty())
                        written.speaker = line.speaker;
                    written.length = line.length;
                    out.push_back(std::move(written));
                }
            continue;
        }
        line.translation.clear();
        const auto found = packs.find(keyOf(line));
        if (found != packs.end() && found->second->english == line.english && !found->second->translation.empty()) {
            line.translation = found->second->translation;
            if (!found->second->speaker.empty())
                line.speaker = found->second->speaker;
        }
        out.push_back(std::move(line));
    }
    std::set<std::string> said;
    for (const SubtitleLine &line : game)
        said.insert(line.sound);
    for (const SubtitleLine &line : pack)
        if (!said.contains(line.sound) && !line.text().empty())
            out.push_back(line);
    return out;
}

std::vector<SubtitleLine> exportSubtitles(const std::vector<SubtitleLine> &game,
                                          const std::vector<SubtitleLine> &pack) {
    std::vector<SubtitleLine> out = pack;
    std::set<std::string> packed;
    for (const SubtitleLine &line : pack)
        packed.insert(line.sound);
    // A sound the pack has lines for keeps them alone: added beside another span of it, the
    // game's would make a table that can't be read (one sound said whole and in spans).
    for (SubtitleLine line : game)
        if (!packed.contains(line.sound) && !line.shownByGame) {
            line.translation.clear();
            line.length = 0;
            out.push_back(std::move(line));
        }
    return out;
}

SubtitleCheck checkSubtitles(const std::vector<SubtitleLine> &pack, const std::vector<SubtitleLine> &game) {
    SubtitleCheck out;
    const auto games = byKey(game);
    const auto packs = byKey(pack);
    const auto spoken = bySound(pack);
    std::map<std::string, const SubtitleLine *> sounds;
    for (const SubtitleLine &line : game) {
        sounds.emplace(line.sound, &line);
        if (line.shownByGame)
            continue;
        if (line.english.empty()) {
            const auto found = spoken.find(line.sound);
            if (found == spoken.end()) {
                out.unwritten.push_back(subtitleLineName(line));
                continue;
            }
            ++out.written;
            for (const SubtitleLine *said : found->second) {
                if (said->translation.empty())
                    out.englishOnly.push_back(subtitleLineName(*said));
                if (line.length != 0 && said->to != 0 && said->from >= line.length)
                    out.pastEnd.push_back(subtitleLineName(*said));
            }
            continue;
        }
        const auto found = packs.find(keyOf(line));
        if (found == packs.end() || found->second->translation.empty())
            out.untranslated.push_back(subtitleLineName(line));
        else if (found->second->english != line.english)
            out.outOfDate.push_back(subtitleLineName(line));
        else
            ++out.translated;
    }
    for (const SubtitleLine &line : pack) {
        if (line.text().empty())
            continue;
        const auto sound = sounds.find(line.sound);
        if (sound == sounds.end())
            out.added.push_back(subtitleLineName(line));
        else if (sound->second->shownByGame)
            out.shownByGame.push_back(subtitleLineName(line));
        else if (!sound->second->english.empty() && !games.contains(keyOf(line)))
            out.unknown.push_back(subtitleLineName(line));
    }
    return out;
}

uint32_t subtitleReadingTime(std::string_view text) {
    size_t letters = 0;
    for (size_t i = 0; i < text.size();) {
        text::nextUtf8(text, i);
        letters++;
    }
    // About 17 letters a second, near the most a reader is asked to keep up with.
    return uint32_t(1000 + 60 * std::min<size_t>(letters, 1000));
}

SubtitleTrack::SubtitleTrack(std::vector<SubtitleLine> lines) {
    // A place for words not yet written is no line to show.
    for (auto &line : lines)
        if (!line.text().empty()) {
            _bySound[line.sound].push_back(std::move(line));
            ++_count;
        }
    for (auto &[sound, said] : _bySound)
        std::stable_sort(said.begin(), said.end(),
                         [](const SubtitleLine &a, const SubtitleLine &b) { return a.from < b.from; });
}

bool SubtitleTrack::has(std::string_view sound) const {
    return _bySound.count(std::string(sound)) != 0;
}

bool SubtitleTrack::window(const Playing &sound, const SubtitleLine &line, uint64_t now, uint64_t &from,
                           uint64_t &until, uint64_t &said) {
    from = sound.start + line.from;
    const uint64_t reading = subtitleReadingTime(line.text());
    // A span past the sound's end is never said.
    if (sound.end != 0 && sound.end <= from && line.to != 0)
        return false;
    if (sound.cut && sound.end <= from)
        return false;
    if (line.to == 0 && sound.end == 0) {
        // Still playing, for as long as it may be.
        said = from + reading;
        until = std::min(std::max(now + 1, said), from + std::max<uint64_t>(kUnended, reading));
        return true;
    }
    said = line.to == 0 ? sound.end : sound.start + line.to;
    if (sound.end != 0)
        said = std::min(said, sound.end);
    if (sound.cut) {
        until = said;
    } else {
        until = std::max(said + kAfterSound, from + reading);
    }
    return true;
}

void SubtitleTrack::forget(uint64_t now) {
    std::erase_if(_playing, [&](const Playing &sound) {
        for (const SubtitleLine &line : *sound.lines) {
            uint64_t from = 0;
            uint64_t until = 0;
            uint64_t said = 0;
            // Its end not known: kept for stopped(), for as long as it may be up.
            if ((sound.end == 0 && now < sound.start + 2 * kUnended) ||
                (window(sound, line, now, from, until, said) && until > now))
                return false;
        }
        return true;
    });
}

uint64_t SubtitleTrack::started(std::string_view sound, uint64_t now, uint32_t length) {
    const auto found = _bySound.find(std::string(sound));
    if (found == _bySound.end())
        return 0;
    std::lock_guard lock(_mutex);
    forget(now);
    Playing next;
    next.handle = _next++;
    next.start = now;
    next.end = length ? now + length : 0;
    next.lines = &found->second;
    _playing.push_back(next);
    // For a tool's run to say which lines were heard (a debug level of 1).
    log::debug(1, "subtitles: %s at %llu ms: %s", found->first.c_str(), static_cast<unsigned long long>(now),
               found->second.front().text().c_str());
    return next.handle;
}

void SubtitleTrack::stopped(uint64_t handle, uint64_t now) {
    if (handle == 0)
        return;
    std::lock_guard lock(_mutex);
    for (Playing &sound : _playing) {
        if (sound.handle != handle)
            continue;
        if (sound.end == 0)
            sound.end = std::max(now, sound.start);
        else if (!sound.cut && now + kEndTolerance < sound.end) {
            sound.end = std::max(now, sound.start);
            sound.cut = true;
        }
    }
    forget(now);
}

void SubtitleTrack::clear() {
    std::lock_guard lock(_mutex);
    _playing.clear();
}

void SubtitleTrack::stopAll(uint64_t now) {
    std::vector<uint64_t> handles;
    {
        std::lock_guard lock(_mutex);
        for (const Playing &sound : _playing)
            handles.push_back(sound.handle);
    }
    for (uint64_t handle : handles)
        stopped(handle, now);
}

std::vector<ShownSubtitle> SubtitleTrack::shown(uint64_t now) const {
    std::vector<ShownSubtitle> out;
    std::lock_guard lock(_mutex);
    for (const Playing &sound : _playing)
        for (const SubtitleLine &line : *sound.lines) {
            uint64_t from = 0;
            uint64_t until = 0;
            uint64_t said = 0;
            if (window(sound, line, now, from, until, said) && from <= now && now < until)
                out.push_back({line.text(), line.speaker, from, std::max(said, from + 1)});
        }
    std::stable_sort(out.begin(), out.end(),
                     [](const ShownSubtitle &a, const ShownSubtitle &b) { return a.from < b.from; });
    return out;
}

} // namespace reluva
