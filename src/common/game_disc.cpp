// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/game_disc.h"

#include "common/fs.h"

#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>

namespace reluva {

namespace stdfs = std::filesystem;

Error GameDiscFile::read(uint64_t at, void *out, size_t n) const {
    if (n > size || at > size - n)
        return Error::fail("Couldn't read " + path.string() + ": it ends early");
    if (track) {
        IsoTrackReader reader;
        if (Error err = reader.open(*track))
            return err;
        return reader.read(sector, at, out, n);
    }
    std::ifstream in(path, std::ios::binary);
    if (!in.seekg(std::streamoff(at)) || !in.read(static_cast<char *>(out), std::streamsize(n)))
        return Error::fail("Couldn't read " + path.string());
    return Error::success();
}

std::optional<GameDiscFile> GameDisc::find(std::string_view path) const {
    if (_image) {
        const IsoFile *file = _image->find(path);
        if (!file)
            return std::nullopt;
        return GameDiscFile{_image->track().file, file->size, _image->track(), file->sector};
    }
    const auto found = fs::findFile(_folder, path);
    if (!found)
        return std::nullopt;
    std::error_code ec;
    const auto size = stdfs::file_size(*found, ec);
    if (ec)
        return std::nullopt;
    return GameDiscFile{*found, size, std::nullopt, 0};
}

std::vector<GameDisc> gameDiscsIn(const stdfs::path &source, IsoImage::Names names, text::CodePage codePage) {
    std::vector<GameDisc> out;
    const auto addImage = [&](const stdfs::path &file) {
        auto image = std::make_shared<IsoImage>();
        if (image->openFile(file, names, codePage))
            return false;
        out.emplace_back(std::move(image));
        return true;
    };
    std::error_code ec;
    const bool isFolder = stdfs::is_directory(source, ec);
    const std::string extension = fs::toLower(source.extension().string());
    if (!isFolder && (extension == ".cue" || extension == ".iso") && addImage(source))
        return out;
    const stdfs::path folder = isFolder ? source : source.parent_path();
    if (!stdfs::is_directory(folder, ec))
        return out;
    out.emplace_back(folder);
    std::vector<stdfs::path> children;
    for (const auto &entry : stdfs::directory_iterator(folder, ec))
        if (entry.is_directory(ec))
            children.push_back(entry.path());
    std::stable_sort(children.begin(), children.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const stdfs::path &child : children)
        out.emplace_back(child);
    for (const stdfs::path &file : discImagesIn(folder))
        addImage(file);
    return out;
}

} // namespace reluva
