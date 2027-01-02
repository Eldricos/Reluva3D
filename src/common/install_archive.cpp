// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/install_archive.h"

#include "common/installshield.h"
#include "common/installshield_z.h"
#include "common/ms_compress.h"
#include "common/setup_factory.h"
#include "common/text.h"
#include "common/wise.h"
#include "common/zip.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva {

namespace {

namespace stdfs = std::filesystem;

constexpr size_t kPiece = 1 << 20;

// The files of an archive by index, found by their names as Archive finds
// them; each kind reads its own by index.
class Listed : public InstallArchive {
public:
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        out.reserve(_entries.size());
        for (const Entry &e : _entries)
            out.push_back(e.name);
        return out;
    }
    bool has(std::string_view name) const override { return index(name).has_value(); }
    std::optional<uint64_t> size(std::string_view name) const override {
        const auto i = index(name);
        return i ? std::optional<uint64_t>(_entries[*i].size) : std::nullopt;
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto i = index(name);
        if (!i)
            return Error::fail("No " + std::string(name) + " in " + describe());
        return readAt(*i, out);
    }
    std::string describe() const override { return _path.generic_string(); }

protected:
    struct Entry {
        std::string name;
        uint64_t size = 0;
        size_t at = 0; // the kind's own index
    };
    explicit Listed(stdfs::path path) : _path(std::move(path)) {}
    // Only the first of a name is kept, as Archive's others do.
    void add(std::string name, uint64_t size, size_t at) {
        if (_byName.try_emplace(normalizeArchiveName(name), _entries.size()).second)
            _entries.push_back({std::move(name), size, at});
    }
    std::optional<size_t> index(std::string_view name) const {
        const auto found = _byName.find(normalizeArchiveName(name));
        return found == _byName.end() ? std::nullopt : std::optional<size_t>(found->second);
    }
    const Entry &entry(size_t i) const { return _entries[i]; }
    virtual Error readAt(size_t i, std::vector<uint8_t> &out) const = 0;

    stdfs::path _path;

private:
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName;
};

class FolderArchive : public Listed {
public:
    explicit FolderArchive(stdfs::path path) : Listed(std::move(path)) {}
    Error open() {
        std::error_code e;
        std::vector<stdfs::path> files;
        for (stdfs::recursive_directory_iterator it(_path, e), end; !e && it != end; it.increment(e))
            if (it->is_regular_file(e))
                files.push_back(it->path());
        if (e)
            return Error::fail("Can't list " + _path.string() + ": " + e.message());
        std::stable_sort(files.begin(), files.end());
        for (const stdfs::path &f : files) {
            _files.push_back(f);
            add(f.lexically_relative(_path).generic_string(), stdfs::file_size(f, e), _files.size() - 1);
        }
        return {};
    }
    const char *kind() const override { return "folder"; }
    Error copyTo(std::string_view name, std::ostream &out,
                 const std::function<bool(uint64_t)> &progress) const override {
        const auto i = index(name);
        if (!i)
            return Error::fail("No " + std::string(name) + " in " + describe());
        std::ifstream in(_files[entry(*i).at], std::ios::binary);
        if (!in)
            return Error::fail("Couldn't read " + _files[entry(*i).at].string());
        std::vector<char> piece(kPiece);
        uint64_t written = 0;
        while (in) {
            in.read(piece.data(), std::streamsize(piece.size()));
            const std::streamsize n = in.gcount();
            if (n <= 0)
                break;
            if (!out.write(piece.data(), n))
                return Error::fail("Couldn't write " + std::string(name));
            written += uint64_t(n);
            if (progress && !progress(written))
                return Error::fail("Stopped");
        }
        return in.bad() ? Error::fail("Couldn't read all of " + _files[entry(*i).at].string()) : Error::success();
    }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        std::ifstream in(_files[entry(i).at], std::ios::binary);
        if (!in)
            return Error::fail("Couldn't read " + _files[entry(i).at].string());
        out.assign(std::istreambuf_iterator<char>(in), {});
        return {};
    }

private:
    std::vector<stdfs::path> _files;
};

class ZipInstall : public Listed {
public:
    explicit ZipInstall(stdfs::path path) : Listed(std::move(path)) {}
    Error open() {
        if (Error e = _zip.open(_path))
            return e;
        for (size_t i = 0; i < _zip.entries().size(); ++i)
            add(_zip.entries()[i].name, _zip.entries()[i].size, i);
        return {};
    }
    const char *kind() const override { return "zip"; }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        return _zip.read(_zip.entries()[entry(i).at], out);
    }

private:
    ZipArchive _zip;
};

// Read in pieces off the image, as a large film may be.
class DiscInstall : public Listed {
public:
    explicit DiscInstall(stdfs::path path) : Listed(std::move(path)) {}
    Error open(IsoImage::Names names) {
        if (Error e = _image.openFile(_path, names))
            return e;
        for (size_t i = 0; i < _image.files().size(); ++i)
            add(_image.files()[i].path, _image.files()[i].size, i);
        return {};
    }
    const char *kind() const override { return "disc"; }
    Error copyTo(std::string_view name, std::ostream &out,
                 const std::function<bool(uint64_t)> &progress) const override {
        const auto i = index(name);
        if (!i)
            return Error::fail("No " + std::string(name) + " in " + describe());
        const IsoFile &f = _image.files()[entry(*i).at];
        IsoTrackReader reader;
        if (Error e = reader.open(_image.track()))
            return e;
        std::vector<char> piece(kPiece);
        for (uint64_t at = 0; at < f.size;) {
            const size_t n = size_t(std::min<uint64_t>(piece.size(), f.size - at));
            if (Error e = reader.read(f.sector, at, piece.data(), n))
                return e;
            if (!out.write(piece.data(), std::streamsize(n)))
                return Error::fail("Couldn't write " + std::string(name));
            at += n;
            if (progress && !progress(at))
                return Error::fail("Stopped");
        }
        return {};
    }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        const IsoFile &f = _image.files()[entry(i).at];
        return _image.readAll(f, out, f.size);
    }

private:
    IsoImage _image;
};

class CabinetInstall : public Listed {
public:
    explicit CabinetInstall(stdfs::path path) : Listed(std::move(path)) {}
    Error open() {
        if (Error e = readInstallShieldCabinet(_path, _cabinet))
            return e;
        for (size_t i = 0; i < _cabinet.files.size(); ++i)
            if (!_cabinet.files[i].path.empty())
                add(_cabinet.files[i].path, _cabinet.files[i].size, i);
        return {};
    }
    const char *kind() const override { return "installshield"; }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        return extractInstallShieldFile(_cabinet, entry(i).at, out);
    }

private:
    InstallShieldCabinet _cabinet;
};

class ZInstall : public Listed {
public:
    explicit ZInstall(stdfs::path path) : Listed(std::move(path)) {}
    Error open() {
        if (Error e = readInstallShieldZ(_path, _files))
            return e;
        for (size_t i = 0; i < _files.size(); ++i)
            add(_files[i].path, _files[i].size, i);
        return {};
    }
    const char *kind() const override { return "installshield-z"; }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        return extractInstallShieldZFile(_path, _files[entry(i).at], out);
    }

private:
    std::vector<InstallShieldZFile> _files;
};

// Its files keep no names: they're numbered in the installer's order, the
// first two its own script and screens.
class WiseInstall : public Listed {
public:
    explicit WiseInstall(stdfs::path path) : Listed(std::move(path)) {}
    Error open() {
        if (Error e = readWiseInstaller(_path, _streams))
            return e;
        for (size_t i = 0; i < _streams.size(); ++i) {
            std::string number = std::to_string(i + 1);
            number.insert(0, number.size() < 3 ? 3 - number.size() : 0, '0');
            add("stream" + number, _streams[i].size, i);
        }
        return {};
    }
    const char *kind() const override { return "wise"; }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        return extractWiseStream(_path, _streams[entry(i).at], out);
    }

private:
    std::vector<WiseStream> _streams;
};

// Unpacked whole as it's opened: the format gives its files no other way.
class SetupFactoryInstall : public Listed {
public:
    explicit SetupFactoryInstall(stdfs::path path, std::vector<SetupFactoryFile> files)
        : Listed(std::move(path)), _files(std::move(files)) {
        for (size_t i = 0; i < _files.size(); ++i)
            add(_files[i].path, _files[i].data.size(), i);
    }
    const char *kind() const override { return "setup-factory"; }

protected:
    Error readAt(size_t i, std::vector<uint8_t> &out) const override {
        out = _files[entry(i).at].data;
        return {};
    }

private:
    std::vector<SetupFactoryFile> _files;
};

// One file, under the name it had before it was packed.
class CompressedInstall : public Listed {
public:
    CompressedInstall(stdfs::path path, const std::vector<uint8_t> &file, std::vector<uint8_t> expanded)
        : Listed(std::move(path)), _expanded(std::move(expanded)) {
        add(expandedName(_path.filename().string(), file), _expanded.size(), 0);
    }
    const char *kind() const override { return "compress"; }

protected:
    Error readAt(size_t, std::vector<uint8_t> &out) const override {
        out = _expanded;
        return {};
    }

private:
    std::vector<uint8_t> _expanded;
};

std::vector<uint8_t> head(const stdfs::path &path, size_t n) {
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> out(n);
    in.read(reinterpret_cast<char *>(out.data()), std::streamsize(n));
    out.resize(size_t(in.gcount()));
    return out;
}

template<typename T, typename... Args>
Error tryOpen(std::unique_ptr<T> archive, std::unique_ptr<InstallArchive> &out, Args &&...args) {
    if (Error e = archive->open(std::forward<Args>(args)...))
        return e;
    out = std::move(archive);
    return {};
}

} // namespace

Error InstallArchive::copyTo(std::string_view name, std::ostream &out,
                             const std::function<bool(uint64_t)> &progress) const {
    std::vector<uint8_t> bytes;
    if (Error e = read(name, bytes))
        return e;
    if (!out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())))
        return Error::fail("Couldn't write " + std::string(name));
    if (progress && !progress(bytes.size()))
        return Error::fail("Stopped");
    return {};
}

Error openInstallArchive(const stdfs::path &path, std::unique_ptr<InstallArchive> &out,
                         const InstallArchiveOptions &options) {
    out.reset();
    std::error_code e;
    if (stdfs::is_directory(path, e))
        return tryOpen(std::make_unique<FolderArchive>(path), out);
    if (!stdfs::is_regular_file(path, e))
        return Error::fail("There's no " + path.string());
    const std::string extension = text::toLower(path.extension().string());
    if (extension == ".cue" || extension == ".iso")
        return tryOpen(std::make_unique<DiscInstall>(path), out, options.discNames);
    if (extension == ".hdr")
        return tryOpen(std::make_unique<CabinetInstall>(path), out);
    const std::vector<uint8_t> first = head(path, 16);
    if (first.size() >= 4 && first[0] == 'P' && first[1] == 'K' && first[2] == 3 && first[3] == 4)
        return tryOpen(std::make_unique<ZipInstall>(path), out);
    if (extension == ".z")
        return tryOpen(std::make_unique<ZInstall>(path), out);
    if (isCompressedFile(first)) {
        const uint64_t bytes = stdfs::file_size(path, e);
        if (bytes > options.wholeLimit)
            return Error::fail(path.string() + " is too large to unpack whole");
        const std::vector<uint8_t> file = head(path, size_t(bytes));
        std::vector<uint8_t> expanded;
        if (Error err = expandFile(file, expanded))
            return err;
        out = std::make_unique<CompressedInstall>(path, file, std::move(expanded));
        return {};
    }
    if (first.size() >= 2 && first[0] == 'M' && first[1] == 'Z') {
        if (!tryOpen(std::make_unique<WiseInstall>(path), out))
            return {};
        const uint64_t bytes = stdfs::file_size(path, e);
        if (bytes <= options.wholeLimit) {
            std::vector<SetupFactoryFile> files;
            if (!unpackSetupFactory(head(path, size_t(bytes)), files)) {
                out = std::make_unique<SetupFactoryInstall>(path, std::move(files));
                return {};
            }
        }
        return Error::fail(path.string() + " is a program, but not an installer Reluva reads");
    }
    return Error::fail(path.string() + " isn't an installer, an archive or a disc image Reluva reads");
}

} // namespace reluva
