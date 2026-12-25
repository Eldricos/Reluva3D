// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/key.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "engines/odyssey/formats/resource_archive.h"
#include "engines/odyssey/formats/resource_type.h"

#include <cstring>
#include <optional>

namespace reluva::odyssey {

Error KeyFile::open(const std::filesystem::path &path) {
    std::vector<uint8_t> data;
    uint64_t size = 0;
    Error err = fileSize(path, size);
    if (!err)
        err = readFileRange(path, 0, size_t(size), data);
    if (!err)
        return parse(data, path.generic_string());
    *this = KeyFile();
    return err;
}

Error KeyFile::parse(const std::vector<uint8_t> &data, const std::string &name) {
    Error err = load(data, name);
    if (err)
        *this = KeyFile();
    return err;
}

Error KeyFile::load(const std::vector<uint8_t> &data, const std::string &name) {
    _bifs.clear();
    _resources.clear();
    auto bad = [&](const std::string &why) { return Error::fail(name + ": " + why); };

    if (data.size() < kKeyHeaderSize)
        return bad("too short for a key's header: " + std::to_string(data.size()) + " bytes of " +
                   std::to_string(kKeyHeaderSize));
    const uint8_t *h = data.data();
    // As the program checks them (0x40fae7, 0x40faf8).
    if (std::memcmp(h, "KEY ", 4) != 0)
        return bad("not a key: its signature is " + signatureText(h));
    if (std::memcmp(h + 4, "V1  ", 4) != 0)
        return bad("its version is " + signatureText(h + 4) + ", not \"V1  \"");
    const uint32_t bifCount = readLE32(h + 8);
    const uint32_t resourceCount = readLE32(h + 12);
    const uint32_t bifsAt = readLE32(h + 16);
    const uint32_t resourcesAt = readLE32(h + 20);
    _buildYear = readLE32(h + 24);
    _buildDay = readLE32(h + 28);

    if (uint64_t(bifsAt) + uint64_t(bifCount) * kKeyBIFSize > data.size())
        return bad("its BIF table runs past the end");
    if (uint64_t(resourcesAt) + uint64_t(resourceCount) * kKeyResourceSize > data.size())
        return bad("its resource table runs past the end");

    _bifs.reserve(bifCount);
    for (uint32_t i = 0; i < bifCount; ++i) {
        const uint8_t *p = &data[bifsAt + size_t(i) * kKeyBIFSize];
        BIF b;
        b.size = readLE32(p);
        const uint32_t nameAt = readLE32(p + 4);
        const uint16_t nameLength = readLE16(p + 8); // its NUL counted
        b.drives = readLE16(p + 10);
        if (uint64_t(nameAt) + nameLength > data.size())
            return bad("BIF " + std::to_string(i) + "'s name runs past the end");
        // data(), not [], as an empty name may start at the file's end.
        const char *s = reinterpret_cast<const char *>(data.data() + nameAt);
        b.name.assign(s, strnlen(s, nameLength));
        _bifs.push_back(std::move(b));
    }

    _resources.reserve(resourceCount);
    for (uint32_t i = 0; i < resourceCount; ++i) {
        const uint8_t *p = &data[resourcesAt + size_t(i) * kKeyResourceSize];
        Resource r;
        r.resref = readResRef(p);
        r.type = readLE16(p + 16);
        r.id = readLE32(p + 18);
        if (r.bif() >= bifCount)
            return bad(resourceName(r.resref, r.type) + "'s BIF, " + std::to_string(r.bif()) + ", is past the key's " +
                       std::to_string(bifCount));
        _resources.push_back(std::move(r));
    }
    return Error::success();
}

Error BIFFile::open(const std::filesystem::path &path) {
    Error err = load(path);
    if (err) {
        _resources.clear();
        _fixedResources = 0;
    }
    return err;
}

Error BIFFile::load(const std::filesystem::path &path) {
    _path = path;
    _resources.clear();
    auto bad = [&](const std::string &why) { return Error::fail(path.generic_string() + ": " + why); };

    uint64_t fileBytes = 0;
    if (Error err = fileSize(path, fileBytes))
        return err;
    if (fileBytes < kBIFHeaderSize)
        return bad("too short for a BIF's header: " + std::to_string(fileBytes) + " bytes of " +
                   std::to_string(kBIFHeaderSize));
    std::vector<uint8_t> header;
    if (Error err = readFileRange(path, 0, kBIFHeaderSize, header))
        return err;
    const uint8_t *h = header.data();
    // As the program checks them (0x40d785, 0x40d7a7).
    if (std::memcmp(h, "BIFF", 4) != 0)
        return bad("not a BIF: its signature is " + signatureText(h));
    if (std::memcmp(h + 4, "V1  ", 4) != 0)
        return bad("its version is " + signatureText(h + 4) + ", not \"V1  \"");
    const uint32_t count = readLE32(h + 8);
    _fixedResources = readLE32(h + 12);
    const uint32_t tableAt = readLE32(h + 16);

    if (uint64_t(tableAt) + uint64_t(count) * kBIFResourceSize > fileBytes)
        return bad("its resource table runs past the end");
    std::vector<uint8_t> table;
    if (Error err = readFileRange(path, tableAt, size_t(count) * kBIFResourceSize, table))
        return err;
    _resources.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = &table[size_t(i) * kBIFResourceSize];
        Resource r;
        r.id = readLE32(p);
        r.offset = readLE32(p + 4);
        r.size = readLE32(p + 8);
        r.type = readLE32(p + 12);
        if (uint64_t(r.offset) + r.size > fileBytes)
            return bad("resource " + std::to_string(i) + " runs past the end");
        _resources.push_back(r);
    }
    return Error::success();
}

Error BIFFile::read(size_t index, std::vector<uint8_t> &out) const {
    if (index >= _resources.size()) {
        out.clear();
        return Error::fail(_path.generic_string() + " has no resource " + std::to_string(index));
    }
    return readFileRange(_path, _resources[index].offset, _resources[index].size, out);
}

Error KeyArchive::open(const std::filesystem::path &keyPath) {
    _path = keyPath;
    _byKey.clear();
    {
        std::lock_guard<std::mutex> lock(_bifsMutex);
        _bifs.clear();
    }
    if (Error err = _key.open(keyPath))
        return err;
    const std::vector<KeyFile::Resource> &resources = _key.resources();
    _byKey.reserve(resources.size());
    for (size_t i = 0; i < resources.size(); ++i)
        _byKey.emplace(resourceKey(resources[i].resref, resources[i].type), i);
    std::lock_guard<std::mutex> lock(_bifsMutex);
    _bifs.resize(_key.bifs().size());
    return Error::success();
}

std::vector<std::string> KeyArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_byKey.size());
    const std::vector<KeyFile::Resource> &resources = _key.resources();
    for (size_t i = 0; i < resources.size(); ++i)
        // Not a second resource of a resref and type: find() never gives it.
        if (find(resources[i].resref, resources[i].type) == &resources[i])
            names.push_back(resourceName(resources[i].resref, resources[i].type));
    return names;
}

bool KeyArchive::has(std::string_view name) const {
    std::string resref;
    uint16_t type = 0;
    return parseResourceName(name, resref, type) && find(resref, type) != nullptr;
}

Error KeyArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    std::string resref;
    uint16_t type = 0;
    const KeyFile::Resource *r = parseResourceName(name, resref, type) ? find(resref, type) : nullptr;
    if (!r)
        return Error::fail(std::string(name) + " is not in " + describe());
    return read(*r, out);
}

const KeyFile::Resource *KeyArchive::find(std::string_view resref, uint16_t type) const {
    auto it = _byKey.find(resourceKey(resref, type));
    return it == _byKey.end() ? nullptr : &_key.resources()[it->second];
}

Error KeyArchive::locate(const KeyFile::Resource &resource, BIFFile::Resource &out) const {
    Error err;
    const BIFFile *b = bifFile(resource.bif(), err);
    if (!b)
        return err;
    if (resource.index() >= b->resources().size())
        return Error::fail(describe() + ": " + resourceName(resource.resref, resource.type) + "'s index, " +
                           std::to_string(resource.index()) + ", is past the " + std::to_string(b->resources().size()) +
                           " resources of " + _key.bifs()[resource.bif()].name);
    out = b->resources()[resource.index()];
    return Error::success();
}

Error KeyArchive::read(const KeyFile::Resource &resource, std::vector<uint8_t> &out) const {
    BIFFile::Resource entry;
    Error err = locate(resource, entry);
    const BIFFile *b = err ? nullptr : bifFile(resource.bif(), err);
    if (!b) {
        out.clear();
        return err;
    }
    return readFileRange(b->path(), entry.offset, entry.size, out);
}

std::filesystem::path KeyArchive::bifPath(size_t bif) const {
    std::string name = bif < _key.bifs().size() ? _key.bifs()[bif].name : std::string();
    for (char &c : name)
        if (c == '\\')
            c = '/';
    const std::filesystem::path folder = _path.parent_path();
    if (std::optional<std::filesystem::path> found = fs::findFile(folder, name))
        return *found;
    // Not a name that reaches out of the folder, with a "..".
    return fs::pathInside(folder, name).value_or(std::filesystem::path());
}

const BIFFile *KeyArchive::bifFile(size_t index, Error &err) const {
    std::lock_guard<std::mutex> lock(_bifsMutex);
    if (index >= _bifs.size()) {
        err = Error::fail(describe() + " has no BIF " + std::to_string(index));
        return nullptr;
    }
    if (!_bifs[index]) {
        const std::string &name = _key.bifs()[index].name;
        const std::filesystem::path path = bifPath(index);
        if (path.empty()) {
            err = Error::fail(describe() + ": its BIF " + name + " isn't a file in its folder");
            return nullptr;
        }
        auto b = std::make_unique<BIFFile>();
        if (Error e = b->open(path)) {
            err = Error::fail(describe() + ": its BIF " + name + ": " + e.message);
            return nullptr;
        }
        _bifs[index] = std::move(b);
    }
    return _bifs[index].get();
}

} // namespace reluva::odyssey
