// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/disc_drive.h"

#include <fstream>
#include <system_error>
#include <vector>

namespace reluva {

namespace {

namespace stdfs = std::filesystem;

// In the cache, beside the files' folder: what says the folder is ours to empty.
constexpr const char *kMarker = "reluva-disc.txt";
constexpr const char *kFiles = "files";
constexpr size_t kChunk = 64 * 1024;

} // namespace

Error DiscDrive::open(const stdfs::path &image, const stdfs::path &cache, IsoImage::Names names) {
    if (Error e = _image.openFile(image, names))
        return e;
    std::error_code ec;
    const stdfs::path marker = cache / kMarker;
    _folder = cache / kFiles;
    if (stdfs::exists(cache, ec) && !stdfs::is_empty(cache, ec) && !stdfs::exists(marker, ec))
        return Error::fail("Can't lay out a disc in " + cache.string() + ": it holds other files.");
    stdfs::remove_all(_folder, ec);
    stdfs::create_directories(_folder, ec);
    std::ofstream(marker, std::ios::trunc)
        << "The files of the disc " << image.string() << ", laid out by Reluva; emptied for the next disc.\n";
    _files.clear();
    _fetched.clear();
    _reader.reset();
    for (const IsoFile &f : _image.files()) {
        const stdfs::path at = _folder / stdfs::path(f.path);
        stdfs::create_directories(at.parent_path(), ec);
        // Its size without its bytes: sparse where the file system lets it.
        std::ofstream(at, std::ios::binary | std::ios::trunc);
        stdfs::resize_file(at, f.size, ec);
        if (ec)
            return Error::fail("Can't lay out " + f.path + " in " + _folder.string() + ": " + ec.message());
        _files[at.lexically_relative(_folder).generic_string()] = &f;
    }
    return {};
}

bool DiscDrive::fetch(const stdfs::path &host) const {
    const std::string relative = host.lexically_normal().lexically_relative(_folder).generic_string();
    const auto found = _files.find(relative);
    if (found == _files.end())
        return true;
    std::lock_guard lock(_mutex);
    if (_fetched.contains(relative))
        return true;
    if (!_reader) {
        _reader = std::make_unique<IsoTrackReader>();
        if (_reader->open(_image.track())) {
            _reader.reset();
            return false;
        }
    }
    const IsoFile &f = *found->second;
    if (!_reader->contains(f.sector, f.size))
        return false;
    std::fstream out(host, std::ios::binary | std::ios::in | std::ios::out);
    std::vector<uint8_t> chunk(kChunk);
    for (uint64_t at = 0; out && at < f.size; at += kChunk) {
        const size_t n = size_t(std::min<uint64_t>(kChunk, f.size - at));
        if (_reader->read(f.sector, at, chunk.data(), n))
            return false;
        out.write(reinterpret_cast<const char *>(chunk.data()), std::streamsize(n));
    }
    if (!out)
        return false;
    _fetched.insert(relative);
    return true;
}

size_t DiscDrive::fetched() const {
    std::lock_guard lock(_mutex);
    return _fetched.size();
}

} // namespace reluva
