// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/archive.h"

#include "common/fs.h"
#include "common/content_names.h"
#include "common/content_read.h"

#include <algorithm>
#include <fstream>
#include <map>

namespace reluva {

namespace {

class WholeReader : public ContentReader {
public:
    WholeReader(std::vector<uint8_t> bytes, ContentReadBudget budget) : _bytes(std::move(bytes)), _budget(budget) {}
    uint64_t size() const override { return _bytes.size(); }
    uint64_t position() const override { return _position; }
    uint64_t remainingBudget() const override { return _budget.total; }
    Error seek(uint64_t position) override {
        if (position > _bytes.size())
            return Error::fail("Seek past the end of an archive file");
        _position = position;
        return Error::success();
    }
    Error read(uint64_t length, std::vector<uint8_t> &out) override {
        if (length > _bytes.size() - _position || length > _budget.total || length > _budget.perRead)
            return Error::fail("Content read exceeds file range or budget");
        _budget.total -= length;
        const auto from = _bytes.begin() + static_cast<std::ptrdiff_t>(_position);
        out.assign(from, from + static_cast<std::ptrdiff_t>(length));
        _position += length;
        return Error::success();
    }

private:
    std::vector<uint8_t> _bytes;
    ContentReadBudget _budget;
    uint64_t _position = 0;
};

} // namespace

std::unique_ptr<ContentReader> memoryContentReader(std::vector<uint8_t> bytes, ContentReadBudget budget) {
    return std::make_unique<WholeReader>(std::move(bytes), budget);
}

std::string normalizeArchiveName(std::string_view name) {
    std::string out;
    out.reserve(name.size());
    for (char c : name) {
        if (c == '\\')
            c = '/';
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        if (c == '/' && (out.empty() || out.back() == '/'))
            continue; // leading or doubled separators
        out.push_back(c);
    }
    return out;
}

Error DirectoryArchive::open(const std::filesystem::path &dir, int maxDepth) {
    _dir = dir;
    _files.clear();
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return Error::fail("Not a folder: " + dir.string());
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (maxDepth >= 0 && it.depth() >= maxDepth && it->is_directory(ec))
            it.disable_recursion_pending();
        if (!it->is_regular_file(ec))
            continue;
        const std::string rel = it->path().lexically_relative(dir).generic_string();
        std::string key = normalizeArchiveName(rel);
        const std::string_view plain = fs::withoutIsoVersion(key);
        if (plain.size() != key.size())
            key = std::string(plain);
        _files.emplace(std::move(key), it->path());
    }
    if (ec)
        return Error::fail("Cannot list " + dir.string() + ": " + ec.message());
    return Error::success();
}

std::vector<std::string> DirectoryArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_files.size());
    for (const auto &[key, path] : _files)
        names.push_back(path.lexically_relative(_dir).generic_string());
    // In one order on every system (the map's is the library's own).
    std::stable_sort(names.begin(), names.end(),
                     [](const std::string &a, const std::string &b) { return fs::windowsNameLess(a, b); });
    return names;
}

bool DirectoryArchive::has(std::string_view name) const {
    return _files.count(normalizeArchiveName(name)) != 0;
}

Error DirectoryArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    auto it = _files.find(normalizeArchiveName(name));
    if (it == _files.end())
        return Error::fail(std::string(name) + " not found in " + _dir.string());
    std::ifstream in(it->second, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Cannot open " + it->second.string());
    const std::streamoff size = in.tellg();
    out.resize(static_cast<size_t>(size));
    in.seekg(0);
    if (size > 0 && !in.read(reinterpret_cast<char *>(out.data()), size))
        return Error::fail("Cannot read " + it->second.string());
    return Error::success();
}

Error DirectoryArchive::openReader(std::string_view name, ContentReadBudget budget,
                                   std::unique_ptr<ContentReader> &out) const {
    if (!validContentName(name))
        return Error::fail("Invalid bounded directory resource name");
    const auto it = _files.find(normalizeArchiveName(name));
    if (it == _files.end())
        return Error::fail("Missing bounded directory resource");
    return openContentReader(it->second, budget, out);
}

Error DirectoryArchive::readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                                  std::vector<uint8_t> &out) const {
    std::unique_ptr<ContentReader> reader;
    if (Error e = openReader(name, {limit, limit}, reader))
        return e;
    if (Error e = reader->seek(offset))
        return e;
    return reader->read(length, out);
}

void SearchSet::add(std::unique_ptr<Archive> archive, int priority) {
    for (const ViewAt &v : _views)
        if (v.priority > priority)
            archive = v.view(std::move(archive));
    // Before the first member of lower or equal priority: newest first
    // among equals.
    auto at =
        std::find_if(_members.begin(), _members.end(), [priority](const Member &m) { return m.priority <= priority; });
    _members.insert(at, Member{std::move(archive), priority});
}

Error SearchSet::addView(int priority, View view) {
    if (!view)
        return Error::fail("No view to add");
    if (auto top = topView(); top && *top > priority)
        return Error::fail("A view can't go below one already added");
    for (Member &m : _members)
        if (m.priority < priority)
            m.archive = view(std::move(m.archive));
    _views.push_back({std::move(view), priority});
    return Error::success();
}

std::optional<int> SearchSet::topView() const {
    if (_views.empty())
        return std::nullopt;
    return _views.back().priority;
}

const Archive *SearchSet::find(std::string_view name) const {
    for (const Member &m : _members)
        if (m.archive->has(name))
            return m.archive.get();
    return nullptr;
}

Error SearchSet::read(std::string_view name, std::vector<uint8_t> &out) const {
    if (const Archive *a = find(name))
        return a->read(name, out);
    return Error::fail(std::string(name) + " not found");
}

std::vector<std::string> SearchSet::list() const {
    std::map<std::string, std::string> names; // normalized -> spelling of the first archive
    for (const Member &m : _members)
        for (std::string &n : m.archive->list())
            names.try_emplace(normalizeArchiveName(n), std::move(n));
    std::vector<std::string> out;
    out.reserve(names.size());
    for (auto &[key, name] : names)
        out.push_back(std::move(name));
    return out;
}

std::vector<const Archive *> SearchSet::archives() const {
    std::vector<const Archive *> out;
    for (const Member &m : _members)
        out.push_back(m.archive.get());
    return out;
}

} // namespace reluva
