// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/import_source.h"

#include "common/fs.h"
#include "common/md5.h"

#include <algorithm>
#include <system_error>
#include <vector>

namespace reluva {

namespace {

namespace stdfs = std::filesystem;

uint64_t sizeOf(const stdfs::path &file) {
    std::error_code ec;
    const auto n = stdfs::file_size(file, ec);
    return ec ? 0 : uint64_t(n);
}

} // namespace

bool ImportSource::has(const std::string &path) const {
    return _image ? _image->find(path) != nullptr : fs::findFile(_folder, path).has_value();
}

std::optional<ImportPlan::File> ImportSource::file(const std::string &path, const std::string &to) const {
    if (_image) {
        const IsoFile *f = _image->find(path);
        if (!f)
            return std::nullopt;
        ImportPlan::File out{_image->track().file, to, f->size};
        out.disc = _image->track();
        out.discSector = f->sector;
        return out;
    }
    const auto found = fs::findFile(_folder, path);
    if (!found)
        return std::nullopt;
    return ImportPlan::File{*found, to, sizeOf(*found)};
}

std::shared_ptr<const InstallShieldCabinet> ImportSource::cabinet(const std::string &path) const {
    auto out = std::make_shared<InstallShieldCabinet>();
    if (_image)
        return readInstallShieldCabinet(*_image, path, *out) ? nullptr : out;
    const auto found = fs::findFile(_folder, path);
    return !found || readInstallShieldCabinet(*found, *out) ? nullptr : out;
}

ImportPlan::File cabinetFile(const std::shared_ptr<const InstallShieldCabinet> &cabinet, size_t index,
                             const std::string &to) {
    const InstallShieldFile &f = cabinet->files[index];
    return {cabinet->volumes[cabinet->files[f.data].volume].path, to, f.size, std::nullopt,
            CabinetEntry{cabinet, index}};
}

FileLookup ImportSource::lookup(const std::string &prefix) const {
    if (!_image)
        return folderLookup(prefix.empty() ? _folder : _folder / prefix);
    return [image = _image, prefix](const std::string &name) -> std::optional<FoundFile> {
        const IsoFile *f = image->find(prefix + name);
        if (!f)
            return std::nullopt;
        return FoundFile{f->size, [image, file = *f]() -> std::optional<std::string> {
                             IsoTrackReader reader;
                             std::vector<uint8_t> bytes(size_t(std::min<uint64_t>(file.size, kDetectionHashBytes)));
                             if (reader.open(image->track()) || reader.read(file.sector, 0, bytes.data(), bytes.size()))
                                 return std::nullopt;
                             Md5 md5;
                             md5.update(bytes.data(), bytes.size());
                             return md5.hexDigest();
                         }};
    };
}

void forEachImportSource(const stdfs::path &source, const std::function<bool(const ImportSource &)> &look,
                         IsoImage::Names names) {
    std::error_code ec;
    const stdfs::path folder = stdfs::is_directory(source, ec) ? source : source.parent_path();
    if (!stdfs::is_directory(folder, ec) || !look(ImportSource(folder)))
        return;
    std::vector<stdfs::path> children;
    for (const auto &entry : stdfs::directory_iterator(folder, ec))
        if (entry.is_directory(ec))
            children.push_back(entry.path());
    std::stable_sort(children.begin(), children.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const stdfs::path &child : children)
        if (!look(ImportSource(child)))
            return;
    for (const stdfs::path &file : discImagesIn(folder)) {
        auto image = std::make_shared<IsoImage>();
        if (!image->openFile(file, names) && !look(ImportSource(std::move(image))))
            return;
    }
}

} // namespace reluva
