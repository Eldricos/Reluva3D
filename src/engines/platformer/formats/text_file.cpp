// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/text_file.h"

#include "common/save_replace.h"
#include "common/text.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <map>
#include <span>
#include <utility>

namespace reluva::platformer {

Error splitSections(std::string_view text, std::vector<TextSection> &out, size_t maxBytes) {
    out.clear();
    if (text.size() > maxBytes)
        return Error::fail("the file is too large");
    // A byte-order mark, as some editors on Windows start UTF-8 with, isn't part of the first line.
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);
    int number = 0;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string line = text::trim(text.substr(at, end - at));
        at = end + 1;
        ++number;
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[') {
            if (line.back() != ']' || line.size() < 3)
                return Error::fail(text::format("line %d: a section's name is in [brackets]", number));
            out.push_back({line.substr(1, line.size() - 2), {}, {}, number});
            continue;
        }
        if (out.empty())
            return Error::fail(text::format("line %d: outside any [section]", number));
        out.back().lines.push_back(line);
        out.back().lineNumbers.push_back(number);
    }
    return Error::success();
}

namespace {

// A file cut into its comments and the lines they come before.
struct CommentedLine {
    std::string text; // trimmed, to be matched
    std::string raw;  // as it was
    std::vector<std::string> before;
};

struct CommentedSection {
    std::string header; // the [name] line as it was
    std::string name;
    std::vector<std::string> before; // right before its header
    std::vector<CommentedLine> lines;
    std::vector<std::string> end; // after its last line
    int blanksBefore = 0;
};

struct CommentedFile {
    std::vector<std::string> top; // before the first section
    bool blankAfterTop = false;
    std::vector<CommentedSection> sections;
    int blanksAtEnd = 0;
};

bool isComment(std::string_view trimmed) {
    return !trimmed.empty() && (trimmed[0] == '#' || trimmed[0] == ';');
}

// Each comment line as it was but for a carriage return; the blank lines within a run of them kept.
CommentedFile splitComments(std::string_view text) {
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);
    CommentedFile file;
    std::vector<std::string> pending;
    int blanks = 0; // since the last line that wasn't
    const auto take = [&] {
        while (!pending.empty() && pending.back().empty())
            pending.pop_back();
        return std::exchange(pending, {});
    };
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view raw = text.substr(at, end - at);
        at = end + 1;
        if (raw.ends_with('\r'))
            raw.remove_suffix(1);
        const std::string line = text::trim(raw);
        if (line.empty()) {
            if (!pending.empty())
                pending.emplace_back();
            ++blanks;
            continue;
        }
        const int blanksBefore = std::exchange(blanks, 0);
        if (isComment(line)) {
            pending.emplace_back(raw);
            continue;
        }
        if (line.front() != '[') {
            // A line before any section, which only a file that doesn't read has, isn't kept.
            if (file.sections.empty())
                continue;
            file.sections.back().lines.push_back({line, std::string(raw), take()});
            continue;
        }
        std::vector<std::string> block = take();
        if (file.sections.empty()) {
            file.blankAfterTop = !block.empty() && blanksBefore > 0;
            file.top = std::move(block);
            block.clear();
        } else if (blanksBefore > 0) {
            // Comments a blank line away from a header end the section above it.
            file.sections.back().end = std::move(block);
            block.clear();
        } else if (const auto gap = std::find(block.rbegin(), block.rend(), std::string()); gap != block.rend()) {
            // A run of comments with a blank line in it: what's above the blank ends the section above.
            const auto split = gap.base() - 1;
            std::vector<std::string> &above = file.sections.back().end;
            above.assign(block.begin(), split);
            while (!above.empty() && above.back().empty())
                above.pop_back();
            block.erase(block.begin(), split + 1);
        }
        CommentedSection section;
        section.header = raw;
        section.name = line.size() >= 2 ? line.substr(1, line.size() - 2) : line;
        section.before = std::move(block);
        section.blanksBefore = blanksBefore;
        file.sections.push_back(std::move(section));
    }
    std::vector<std::string> rest = take();
    if (file.sections.empty())
        file.top.insert(file.top.end(), rest.begin(), rest.end());
    else
        file.sections.back().end = std::move(rest);
    file.blanksAtEnd = blanks;
    return file;
}

std::string firstWord(std::string_view line) {
    return std::string(line.substr(0, line.find_first_of(" \t")));
}

std::string objectId(std::string_view line) {
    std::vector<std::string> words;
    splitWords(line, words);
    for (const std::string &word : words)
        if (word.starts_with("id=") && word.size() > 3)
            return word.substr(3);
    return {};
}

std::string keyOf(const std::string &line) {
    std::string key;
    std::string value;
    return keyValue(line, key, value) ? key : line;
}

// For each of `now`'s lines, the one of `was` it is, or -1.
std::vector<int> matchLines(const std::vector<CommentedLine> &was, const std::vector<CommentedLine> &now,
                            LineKind kind) {
    std::vector<int> match(now.size(), -1);
    if (kind == LineKind::kRows) {
        if (was.size() == now.size())
            for (size_t i = 0; i < now.size(); ++i)
                match[i] = int(i);
        return match;
    }
    std::vector<bool> used(was.size(), false);
    // Matches the lines not matched yet by a name; `nth`: the first of a name to the first, the second to the
    // second, and so on. An empty name matches nothing.
    const auto pass = [&](std::string (*name)(const std::string &), bool nth) {
        const auto names = [&](const std::vector<CommentedLine> &lines, const auto &done) {
            std::vector<std::string> out(lines.size());
            std::map<std::string, int> seen;
            for (size_t i = 0; i < lines.size(); ++i) {
                if (done(i))
                    continue;
                out[i] = name(lines[i].text);
                if (nth && !out[i].empty())
                    out[i] += "\x1f" + std::to_string(seen[out[i]]++);
            }
            return out;
        };
        const std::vector<std::string> wasNames = names(was, [&](size_t i) { return bool(used[i]); });
        const std::vector<std::string> nowNames = names(now, [&](size_t i) { return match[i] >= 0; });
        std::map<std::string, std::vector<size_t>> unmatched;
        for (size_t i = was.size(); i-- > 0;)
            if (!wasNames[i].empty())
                unmatched[wasNames[i]].push_back(i);
        for (size_t j = 0; j < now.size(); ++j) {
            const auto found = nowNames[j].empty() ? unmatched.end() : unmatched.find(nowNames[j]);
            if (found == unmatched.end() || found->second.empty())
                continue;
            match[j] = int(found->second.back());
            used[found->second.back()] = true;
            found->second.pop_back();
        }
    };
    // The same text first: of lines alike by key or id, which a hand-made file can have, the one that is it.
    pass([](const std::string &line) { return line; }, true);
    if (kind == LineKind::kObjects) {
        pass(
            [](const std::string &line) {
                const std::string id = objectId(line);
                return id.empty() ? id : "id=" + id;
            },
            false);
        pass([](const std::string &line) { return firstWord(line); }, true);
    } else {
        pass(keyOf, true);
    }
    return match;
}

void addLines(std::string &out, const std::vector<std::string> &lines) {
    for (const std::string &line : lines)
        out += line + "\n";
}

} // namespace

std::string keepComments(std::string_view old, std::string_view written, SectionLines lines) {
    const CommentedFile was = splitComments(old);
    if (was.sections.empty() && was.top.empty())
        return std::string(written);
    const CommentedFile now = splitComments(written);
    std::string out;
    addLines(out, was.top);
    if (was.blankAfterTop && !now.sections.empty())
        out += "\n";
    std::vector<bool> taken(was.sections.size(), false);
    for (const CommentedSection &section : now.sections) {
        const CommentedSection *from = nullptr;
        for (size_t i = 0; i < was.sections.size() && !from; ++i)
            if (!taken[i] && was.sections[i].name == section.name) {
                from = &was.sections[i];
                taken[i] = true;
            }
        if (&section != &now.sections.front() || out.empty())
            out.append(size_t(section.blanksBefore), '\n');
        static const CommentedSection kNone;
        const CommentedSection &prior = from ? *from : kNone;
        const LineKind kind = lines ? lines(section.name) : LineKind::kKeys;
        addLines(out, prior.before);
        out += section.header + "\n";
        const std::vector<int> match = matchLines(prior.lines, section.lines, kind);
        if (kind == LineKind::kRows && prior.lines.size() != section.lines.size())
            for (const CommentedLine &line : prior.lines)
                addLines(out, line.before);
        for (size_t i = 0; i < section.lines.size(); ++i) {
            if (match[i] >= 0)
                addLines(out, prior.lines[size_t(match[i])].before);
            out += section.lines[i].raw + "\n";
        }
        addLines(out, prior.end);
    }
    out.append(size_t(now.blanksAtEnd), '\n');
    return out;
}

Error writeKeepingComments(const std::filesystem::path &path, std::string_view text, SectionLines lines,
                           const std::filesystem::path &from) {
    std::string old;
    if (!readText(from.empty() ? path : from, old))
        return writeText(path, text);
    return writeText(path, keepComments(old, text, lines));
}

void UnusedLines::addKey(const std::string &section, const std::string &line) {
    keys.push_back({section, line});
}

void UnusedLines::addSection(const TextSection &section) {
    sections.push_back({section.name, section.lines});
}

std::string UnusedLines::keysOf(const std::string &section) const {
    std::string out;
    for (const auto &[name, line] : keys)
        if (name == section)
            out += line + "\n";
    return out;
}

std::string UnusedLines::writeSections() const {
    std::string out;
    for (const auto &[name, lines] : sections) {
        out += "\n[" + name + "]\n";
        for (const std::string &line : lines)
            out += line + "\n";
    }
    return out;
}

bool keyValue(std::string_view line, std::string &key, std::string &value) {
    const size_t eq = line.find('=');
    if (eq == std::string_view::npos)
        return false;
    key = text::trim(line.substr(0, eq));
    value = text::trim(line.substr(eq + 1));
    return !key.empty();
}

bool splitWords(std::string_view line, std::vector<std::string> &out) {
    out.clear();
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
            ++i;
        if (i >= line.size())
            break;
        std::string word;
        bool quoted = false;
        while (i < line.size() && (quoted || (line[i] != ' ' && line[i] != '\t'))) {
            const char c = line[i++];
            if (c == '"') {
                quoted = !quoted;
            } else if (quoted && c == '\\' && i < line.size()) {
                const char e = line[i++];
                word += e == 'n' ? '\n' : e;
            } else {
                word += c;
            }
        }
        if (quoted)
            return false;
        out.push_back(std::move(word));
    }
    return true;
}

std::string quoteWord(std::string_view value) {
    const bool plain = !value.empty() && value.find_first_of(" \t\"\\\n=") == std::string_view::npos;
    if (plain)
        return std::string(value);
    std::string out = "\"";
    for (const char c : value) {
        if (c == '"' || c == '\\')
            out += '\\';
        if (c == '\n')
            out += "\\n";
        else
            out += c;
    }
    return out + "\"";
}

std::string nearestName(std::string_view name, const std::vector<std::string> &names, int most) {
    // Levenshtein distance, a row at a time.
    const auto distance = [](std::string_view a, std::string_view b) {
        std::vector<int> row(b.size() + 1);
        for (size_t j = 0; j <= b.size(); ++j)
            row[j] = int(j);
        for (size_t i = 1; i <= a.size(); ++i) {
            int diagonal = row[0];
            row[0] = int(i);
            for (size_t j = 1; j <= b.size(); ++j) {
                const int above = row[j];
                row[j] = std::min({row[j] + 1, row[j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
                diagonal = above;
            }
        }
        return row[b.size()];
    };
    std::string best;
    int bestDistance = most + 1;
    bool tied = false;
    for (const std::string &candidate : names) {
        const int d = distance(name, candidate);
        if (d < bestDistance) {
            best = candidate;
            bestDistance = d;
            tied = false;
        } else if (d == bestDistance) {
            tied = true;
        }
    }
    return tied ? std::string() : best;
}

bool parseNumber(std::string_view text, int &out, int min, int max) {
    long long value = 0;
    const char *end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, value);
    if (ec != std::errc() || ptr != end || text.empty() || value < min || value > max)
        return false;
    out = int(value);
    return true;
}

bool parseColor(std::string_view text, Color &out) {
    if (text.size() != 7 || text[0] != '#')
        return false;
    unsigned value = 0;
    const auto [ptr, ec] = std::from_chars(text.data() + 1, text.data() + 7, value, 16);
    if (ec != std::errc() || ptr != text.data() + 7)
        return false;
    out = {uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value)};
    return true;
}

std::string formatColor(Color c) {
    return text::format("#%02x%02x%02x", c.r, c.g, c.b);
}

bool readText(const std::filesystem::path &path, std::string &out, size_t maxBytes) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size > maxBytes)
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    out.assign(size_t(size), '\0');
    in.read(out.data(), std::streamsize(size));
    return bool(in) || size == 0;
}

Error writeText(const std::filesystem::path &path, std::string_view text) {
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t *>(text.data()), text.size());
    if (!replaceSaveFile(path, bytes))
        return Error::fail("can't write " + path.filename().string());
    return Error::success();
}

bool plainFileName(std::string_view name) {
    if (name.empty() || name.size() > 64 || name[0] == '.')
        return false;
    for (const char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
              c == '.'))
            return false;
    return name.find("..") == std::string_view::npos;
}

} // namespace reluva::platformer
